//===- mlir-refinement-benchmark.cpp - Artifact measurements --------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "mlir/Dialect/Arith/IR/Arith.h"
#include "mlir/Dialect/Func/IR/FuncOps.h"
#include "mlir/Dialect/LLVMIR/LLVMDialect.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/Verifier.h"
#include "mlir/Parser/Parser.h"
#include "llvm/ADT/STLExtras.h"
#include "llvm/IR/LLVMContext.h"
#include "llvm/IR/Module.h"
#include "llvm/IR/Operator.h"
#include "llvm/IRReader/IRReader.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/Support/InitLLVM.h"
#include "llvm/Support/JSON.h"
#include "llvm/Support/SourceMgr.h"
#include <algorithm>
#include <chrono>
#include <random>

using namespace mlir;
namespace {
llvm::cl::opt<std::string> input("input", llvm::cl::desc("IR file to count"));
llvm::cl::opt<std::string> format("input-format", llvm::cl::init("mlir"));
// Files are ordered by annotation density: zero, one, all (omit all if one).
llvm::cl::list<std::string> benchmarkInputs(
    "benchmark-input",
    llvm::cl::desc("Matched MLIR input; repeat in density order"));
llvm::cl::opt<unsigned> rank("rank", llvm::cl::init(8));
llvm::cl::opt<unsigned> values("values", llvm::cl::init(16));
llvm::cl::opt<unsigned> samples("samples", llvm::cl::init(1000));
llvm::cl::opt<unsigned> warmups("warmups", llvm::cl::init(50));
llvm::cl::opt<std::string> measurement("measurement", llvm::cl::init("all"));
llvm::cl::opt<unsigned> seed("seed", llvm::cl::init(42));

int countIR(MLIRContext &context) {
  llvm::json::Object counts;
  llvm::json::Object opcodes;
  int64_t total = 0, blocks = 0;
  if (format == "llvm") {
    llvm::LLVMContext llvmContext;
    llvm::SMDiagnostic diagnostic;
    auto module = llvm::parseIRFile(input, diagnostic, llvmContext);
    if (!module) {
      diagnostic.print("mlir-refinement-benchmark", llvm::errs());
      return 1;
    }
    llvm::json::Array functions;
    int64_t nuw = 0, nsw = 0, inbounds = 0;
    for (auto &function : *module) {
      if (!function.isDeclaration())
        functions.push_back(llvm::json::Object{
            {"name", function.getName().str()},
            {"arguments", static_cast<int64_t>(function.arg_size())}});
      for (auto &block : function) {
        ++blocks;
        for (auto &instruction : block) {
          ++total;
          if (auto *binary = llvm::dyn_cast<llvm::OverflowingBinaryOperator>(
                  &instruction)) {
            nuw += binary->hasNoUnsignedWrap();
            nsw += binary->hasNoSignedWrap();
          }
          if (auto *gep = llvm::dyn_cast<llvm::GEPOperator>(&instruction))
            inbounds += gep->isInBounds();
          StringRef name = instruction.getOpcodeName();
          opcodes[name] = opcodes.getInteger(name).value_or(0) + 1;
        }
      }
    }
    counts["functions"] = std::move(functions);
    counts["nuw"] = nuw;
    counts["nsw"] = nsw;
    counts["inbounds"] = inbounds;
    counts["instructions"] = total;
    counts["blocks"] = blocks;
  } else if (format == "mlir") {
    auto module = parseSourceFile<ModuleOp>(input, &context);
    if (!module)
      return 1;
    module->walk([&](Operation *op) {
      // Count operations in bodies, including terminators; exclude containers.
      if (isa<ModuleOp, func::FuncOp, LLVM::LLVMFuncOp>(op))
        return;
      ++total;
      StringRef name = op->getName().getStringRef();
      opcodes[name] = opcodes.getInteger(name).value_or(0) + 1;
    });
    counts["operations"] = total;
  } else {
    llvm::errs() << "input-format must be mlir or llvm\n";
    return 1;
  }
  counts["opcodes"] = std::move(opcodes);
  llvm::outs() << llvm::json::Value(std::move(counts)) << "\n";
  return 0;
}
} // namespace

int main(int argc, char **argv) {
  llvm::InitLLVM init(argc, argv);
  llvm::cl::ParseCommandLineOptions(argc, argv);
  DialectRegistry registry;
  registry.insert<arith::ArithDialect, func::FuncDialect, LLVM::LLVMDialect>();
  MLIRContext context(registry, MLIRContext::Threading::DISABLED);
  if (!input.empty())
    return countIR(context);
  if (!rank || !values || !samples) {
    llvm::errs() << "rank, values and samples must be positive\n";
    return 1;
  }
  if (measurement != "all" && measurement != "verification" &&
      measurement != "bookkeeping") {
    llvm::errs() << "measurement must be all, verification or bookkeeping\n";
    return 1;
  }
  SmallVector<unsigned> densities{0, 1};
  if (values > 1)
    densities.push_back(values);
  if (benchmarkInputs.size() != densities.size()) {
    llvm::errs() << "provide one --benchmark-input per annotation density "
                    "(zero, one, all)\n";
    return 1;
  }
  SmallVector<OwningOpRef<ModuleOp>> modules;
  for (auto [density, path] : llvm::zip(densities, benchmarkInputs)) {
    auto module = parseSourceFile<ModuleOp>(path, &context);
    if (!module || failed(verify(*module)))
      return 1;
    // Validate the argument layout before constructing RAUW pairs.
    auto functions = module->getOps<func::FuncOp>();
    if (!llvm::hasSingleElement(functions)) {
      llvm::errs() << "benchmark input must contain exactly one function\n";
      return 1;
    }
    auto function = *functions.begin();
    if (function.isExternal() ||
        function.getNumArguments() != 2 * rank + values) {
      llvm::errs()
          << "benchmark input argument layout does not match rank/values\n";
      return 1;
    }
    for (unsigned i = 0; i < function.getNumArguments(); ++i) {
      Type type = function.getArgument(i).getType();
      auto tensor = dyn_cast<RankedTensorType>(type);
      if (i < 2 * rank ? !type.isIndex()
                       : (!tensor || tensor.getRank() != rank)) {
        llvm::errs() << "benchmark input argument types do not match rank\n";
        return 1;
      }
    }
    unsigned references = 0;
    module->walk([&](Operation *op) {
      op->walkSSAUses([&](SSAUse use) { references += use.isProperty(); });
    });
    if (references != rank * density) {
      llvm::errs() << "unexpected number of registered property references\n";
      return 1;
    }
    modules.push_back(std::move(module));
  }
  struct Job {
    unsigned variant, action;
  };
  SmallVector<Job> jobs;
  for (unsigned variant = 0; variant < densities.size(); ++variant)
    for (unsigned action = 0; action < 4; ++action) {
      if ((measurement == "verification" && action != 0) ||
          (measurement == "bookkeeping" && action == 0))
        continue;
      jobs.push_back({variant, action});
    }
  std::mt19937 random(seed);
  const char *actions[] = {"verify", "clone", "rauw", "destroy"};
  llvm::outs()
      << "rank,values,annotated_values,property_references,action,sample,ns\n";
  for (unsigned round = 0; round < warmups + samples; ++round) {
    std::shuffle(jobs.begin(), jobs.end(), random);
    for (Job job : jobs) {
      // Cloning inputs and looking up arguments are outside the timed region.
      OwningOpRef<ModuleOp> work;
      if (job.action >= 2)
        work = cast<ModuleOp>(modules[job.variant]->clone());
      SmallVector<std::pair<Value, Value>> replacements;
      if (job.action == 2) {
        auto function = *work->getOps<func::FuncOp>().begin();
        for (unsigned d = 0; d < rank; ++d)
          replacements.emplace_back(function.getArgument(2 * d),
                                    function.getArgument(2 * d + 1));
      }
      bool valid = true;
      auto begin = std::chrono::steady_clock::now();
      switch (job.action) {
      case 0:
        valid = succeeded(verify(*modules[job.variant]));
        break;
      case 1:
        work = cast<ModuleOp>(modules[job.variant]->clone());
        break;
      case 2:
        for (auto [from, to] : replacements)
          from.replaceAllUsesWith(to);
        break;
      case 3:
        work = nullptr;
        break;
      }
      auto end = std::chrono::steady_clock::now();
      // Verification, use-list checks, output and remaining destruction are not
      // charged to clone/RAUW. Destruction is charged only in its own action.
      if (!valid || (work && failed(verify(*work))))
        return 1;
      for (auto [from, to] : replacements)
        if (!from.all_use_empty()) {
          llvm::errs() << "RAUW left live references\n";
          return 1;
        }
      if (round >= warmups)
        llvm::outs() << rank << ',' << values << ',' << densities[job.variant]
                     << ',' << rank * densities[job.variant] << ','
                     << actions[job.action] << ',' << round - warmups << ','
                     << std::chrono::duration_cast<std::chrono::nanoseconds>(
                            end - begin)
                            .count()
                     << '\n';
    }
  }
}
