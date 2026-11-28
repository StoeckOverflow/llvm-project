# Dependent MemRef Matmul Experiment

This artifact compares the ScaIR-style dependent path against the standard MLIR
tensor-to-memref path for the same scalar matmul loop nest.

The dependent path is:

```text
dependent_tensor #types -> dependent_memref #memref boundary refinements -> LLVM dialect -> LLVM IR -> opt -O3
```

The baseline path is:

```text
tensor -> one-shot-bufferize -> memref -> LLVM dialect -> LLVM IR -> opt -O3
```

Run the comparison from the repository root. Baseline routes should use the
clean upstream/main worktree build; dependent routes should use this branch's
prototype build:

```sh
mlir/examples/dependent-memref-matmul/compare.py \
  --n 128 --k 128 --m 128 --repeats 10 \
  --baseline-mlir-opt ../llvm-project-main/build_mlir_baseline/bin/mlir-opt \
  --dependent-mlir-opt build/bin/mlir-opt
```


For a benchmark sweep, use:

```sh
mlir/examples/dependent-memref-matmul/run-benchmarks.py \
  --baseline-mlir-opt ../llvm-project-main/build_mlir_baseline/bin/mlir-opt \
  --dependent-mlir-opt build/bin/mlir-opt
```

The benchmark runner defaults to 30 repeats for each square size:

```text
128x128x128
256x256x256
512x512x512
```

For paper/artifact performance numbers, use the larger sweep:

```sh
mlir/examples/dependent-memref-matmul/run-benchmarks.py --paper \
  --baseline-mlir-opt ../llvm-project-main/build_mlir_baseline/bin/mlir-opt \
  --dependent-mlir-opt build/bin/mlir-opt
```

`--paper` runs 30 repeats for:

```text
512x512x512
1024x1024x1024
2048x2048x2048
4096x4096x4096
```

This can take a long time and should be run on a quiet machine. Use
`--paper --repeats 10` for a faster dry run. For non-paper sweeps, `--large`
adds the 1024 case to the default/custom size list.

Benchmark outputs are stored under:

```text
artifacts/benchmarks/
  summary.json
  summary.md
  size-512/results.json
  size-1024/results.json
  size-2048/results.json
  size-4096/results.json
```

Use `--skip-run` to collect lowering/code-size metrics without executing the
kernels.

Generate the two paper-facing plots from a benchmark summary with:

```sh
mlir/examples/dependent-memref-matmul/plot-benchmarks.py \
  mlir/examples/dependent-memref-matmul/artifacts/benchmarks/summary.json
```

The plotting script writes PDF and PNG files by default:

```text
artifacts/benchmarks/plots/
  performance-stacked.pdf
  performance-stacked.png
  llvm-line-count.pdf
  llvm-line-count.png
```

`performance-stacked` shows, for each matrix size, one dependent-memref bar
and one standard-memref bar. Each bar stacks two internal compiler timing costs
in milliseconds:

```text
MLIR passes        MLIR pass-manager timing for lowering to the LLVM dialect
LLVM opt passes    LLVM opt -O3 pass timing on the emitted LLVM IR
```

This default figure uses the pure memref structural routes: `direct-strided/`
for dependent memrefs and `baseline-strided/` for standard strided memrefs. It
therefore excludes tensor bufferization and kernel runtime. Tensor-route runtime
is still collected by `run-benchmarks.py` and can be plotted with
`--debug-plots` as smoke-check context.

`llvm-line-count` compares the optimized LLVM IR line count for the same pure
memref routes.

Use `--formats pdf` or `--formats svg png` to choose output formats. Add
`--debug-plots` to also generate the more detailed diagnostic plots for runtime,
compile-time, IR size, and descriptor-operation counts. The script requires
matplotlib and prints an installation hint if it is missing.

For artifact packaging, keep the scripts in the repository and include the
machine-generated benchmark directory in the artifact bundle:

```sh
tar -czf dependent-memref-matmul-benchmarks.tar.gz \
  mlir/examples/dependent-memref-matmul/artifacts/benchmarks
```

The scripts save generated artifacts under
`mlir/examples/dependent-memref-matmul/artifacts/`. `results.json` also records
which `mlir-opt` binary and pass pipeline was used for each route:

```text
dependent.llvm.mlir
dependent.ll
dependent.opt.ll
baseline.llvm.mlir
baseline.ll
baseline.opt.ll
baseline-strided/input.mlir
baseline-strided/baseline_matmul_strided.llvm.mlir
baseline-strided/baseline_matmul_strided.ll
baseline-strided/baseline_matmul_strided.opt.ll
direct-strided/input.mlir
direct-strided/dependent_matmul_strided.llvm.mlir
direct-strided/dependent_matmul_strided.ll
direct-strided/dependent_matmul_strided.opt.ll
results.json
```

The primary structural metric is descriptor traffic. The dependent lowering keeps
memrefs as bare `!llvm.ptr` values and emits no `llvm.insertvalue` or
`llvm.extractvalue` descriptor construction. `baseline-strided/` and
`direct-strided/` are structural artifacts for the fully dynamic-strided memref
case: `baseline-strided/` uses ordinary `memref.reinterpret_cast` views over flat
buffers, while `direct-strided/`
is generated from `dependent-strided-matmul.mlir` and uses dependent memref
refinements. They are not third and fourth benchmark routes.
The explicit reinterpret-cast memref route is covered as
a FileCheck regression test rather than a benchmark route. The standard baseline
intentionally uses standard memref descriptors.

`compare.py` reports both raw LLVM IR metrics and post-`opt -O3` metrics. The raw
metrics show the direct lowering shape; the optimized metrics are the fairer
place to compare generated code after both paths have seen the same LLVM
optimization pipeline.

Descriptor-operation counts are literal textual instruction counts in the saved
IR files. For example, `llvm_opt_ir_insertvalue` counts occurrences of the
substring `insertvalue` in `*.opt.ll`; it can differ from the raw LLVM dialect
counts because LLVM optimization may fold some descriptor extraction or
construction.

Timing fields are intentionally split:

```text
mlir_opt.wall_ms                  process wall time around mlir-opt
mlir_opt.pass_timing_total_ms     MLIR internal pass timing total
llvm_opt.wall_ms                  process wall time around LLVM opt -O3
llvm_opt.pass_timing_total_ms     LLVM internal pass timing total
run.median_ns                     median kernel execution time from the C harness
```

The `*.mlir-timing.txt` files contain MLIR pass timing JSON from
`-mlir-disable-threading -mlir-timing -mlir-timing-display=list
-mlir-output-format=json`. The `*.opt-timing.txt` files contain LLVM
`-time-passes` reports. Use the internal pass timing totals for paper-facing
compile-time comparisons and the wall fields as process-level sanity checks.

Small matrix runtimes are only smoke checks. Use larger matrices and more
repeats for performance claims.

## Stage metrics in the existing comparison

`compare.py` now writes `table.md` from the same `results.json` and saved IR.
Each route has a `stages` object with raw LLVM-dialect operations, operations
after `canonicalize,cse`, raw LLVM instructions, and optimized LLVM instructions.
Printed line counts remain available but are not labeled operation counts.
MLIR counts exclude module/function containers; LLVM counts include phi and
terminator instructions. Existing flat metric fields are preserved for plots.

Cleanup creates `<stem>.cleaned.llvm.mlir` using that route's MLIR executable.
The O3 results reuse the existing `<stem>.opt.ll`; cleanup is a separate branch,
not an extra predecessor of LLVM optimization. `stage_commands` and
`measurement_provenance` record commands, versions, hashes and revision state.
Use `--trace-unswitch` to save diagnostic loop-unswitch dumps outside the timed
runs. Build `mlir-refinement-benchmark` first or pass `--metrics-tool`.

`--skip-run` now emits and measures IR without compiling the C harness, so this
mode needs no `clang` executable. The shell scripts retain `--build-only` for
users who want a compiled harness without executing it; `--emit-only` stops
before native compilation.
