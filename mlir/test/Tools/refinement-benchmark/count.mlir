// RUN: mlir-refinement-benchmark --input=%s | FileCheck %s
// RUN: mlir-opt %s -convert-arith-to-llvm -convert-func-to-llvm -reconcile-unrealized-casts | mlir-translate -mlir-to-llvmir > %t.ll
// RUN: mlir-refinement-benchmark --input=%t.ll --input-format=llvm | FileCheck %s --check-prefix=LLVM
// CHECK: "operations":2
// LLVM-DAG: "instructions":2
// LLVM-DAG: "name":"add"
module {
  func.func @add(%a: i32, %b: i32) -> i32 {
    %sum = arith.addi %a, %b : i32
    return %sum : i32
  }
}
