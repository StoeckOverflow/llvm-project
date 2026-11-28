# Dependent MemRef Conv2D Structural Experiment

This artifact mirrors the matmul structural experiment for a Conv2D-shaped loop
nest. It is dry-run only: the scripts generate LLVM dialect, LLVM IR, optimized
LLVM IR, and descriptor-plumbing metrics, but they do not build or run a C
harness.

Routes:

```text
baseline
  tensor Conv2D -> one-shot-bufferize -> standard memref descriptors -> LLVM

dependent
  dependent tensor Conv2D -> dependent memref refinements -> descriptor-free LLVM

baseline-strided
  flat memref buffers -> memref.reinterpret_cast views -> standard memref descriptors -> LLVM

direct-strided
  ranked memref carriers + #memref refinements -> descriptor-free LLVM
```

Run from the repository root. Baseline routes should use the clean
upstream/main worktree build; dependent routes should use this branch's
prototype build:

```sh
mlir/examples/dependent-memref-conv2d/compare.py \
  --out mlir/examples/dependent-memref-conv2d/artifacts/archive/2026-09-09_18-09 \
  --baseline-mlir-opt ../llvm-project-main/build_mlir_baseline/bin/mlir-opt \
  --dependent-mlir-opt build/bin/mlir-opt
```

The primary structural metrics are generated LLVM-dialect MLIR line count,
`llvm.insertvalue` count, and `llvm.extractvalue` count. Each route also records
compile-time measurements. `results.json` records the `mlir-opt` binary and
pass pipeline used for each route:

```text
mlir_opt.wall_ms                  process wall time around mlir-opt
mlir_opt.pass_timing_total_ms     MLIR internal pass timing total
llvm_opt.wall_ms                  process wall time around LLVM opt -O3
llvm_opt.pass_timing_total_ms     LLVM internal pass timing total
```

The `*.mlir-timing.txt` files contain MLIR pass timing JSON from
`-mlir-disable-threading -mlir-timing -mlir-timing-display=list
-mlir-output-format=json`. The `*.opt-timing.txt` files contain LLVM
`-time-passes` reports.

## Matched-stride rebuttal input

`matched-baseline-strided-conv2d.mlir` is an additional ordinary-memref baseline
accepting the explicit strides used by `dependent-strided-conv2d.mlir`, including
the dynamic unit stride. It uses flat rank-zero buffer arguments and logical
carrier ranks 6/4/4. Lower it with `MEMREF_PIPELINE` from `compare.py`; compare
with the dependent input using `DIRECT_DEPENDENT_PIPELINE`. The comparison script retains the original paper inputs and adds this as the
`matched_baseline_strided` route. This controls stride
computation but does not equalize lowered ABIs or address-arithmetic flags.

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

The table separates original structural inputs from the matched-stride comparison.
The latter compares `matched_baseline_strided` with the existing `direct_strided`
route; it does not silently replace the original baseline. ABI and arithmetic
flags remain different, so equal counts alone do not imply semantic equivalence.
