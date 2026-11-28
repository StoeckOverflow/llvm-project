# Dependent MemRef Lowering Compile-Time Benchmark

This benchmark measures full MLIR lowering compile time for generated strided
memref contraction kernels. It compares two generated kernels with the same
loop-nest shape:

- `baseline_memref`: flat `memref<?xf32>` buffers reinterpreted into ranked,
  dynamic-strided views, then ordinary `memref.load` / `memref.store`, lowered
  through MLIR's native memref-to-LLVM pipeline.
- `memref`: ranked memref carriers with function-boundary `#types` and
  per-operation `#memref` refinements, checked by normal MLIR verification and
  dependent op verifiers, then lowered through the dependent memref-to-LLVM
  pipeline.

Each generated MLIR file contains exactly one `func.func`. The dependent kernels
intentionally do not attach loop-carried `#types`; this matches the paper kernel
shape and avoids measuring repeated full-rank loop annotations.

## Kernel Shape

For contraction rank `r`, each generated kernel uses:

```mlir
A : [a0, a1, ..., a{r-1}, k0, k1, ..., k{r-1}]
B : [k0, k1, ..., k{r-1}, b0, b1, ..., b{r-1}]
C : [a0, a1, ..., a{r-1}, b0, b1, ..., b{r-1}]
```

Thus `rank(A) = rank(B) = rank(C) = 2r`. The plot uses this actual memref rank
as the x-axis dimension count.

## Commands

Run from `mlir/examples/dependent-refinement-verification`. The baseline route
should use an upstream/main `mlir-opt`; the dependent route should use the
prototype `mlir-opt` from this branch. A convenient local setup is:

```bash
git worktree add ../../../../llvm-project-main main
cmake -S ../../../../llvm-project-main/llvm \
  -B ../../../../llvm-project-main/build_mlir_baseline \
  -G Ninja \
  -DLLVM_ENABLE_PROJECTS='mlir;clang' \
  -DLLVM_TARGETS_TO_BUILD=Native \
  -DCMAKE_BUILD_TYPE=Release \
  -DLLVM_ENABLE_ASSERTIONS=ON \
  -DLLVM_CCACHE_BUILD=ON \
  -DLLVM_BUILD_EXAMPLES=OFF \
  -DMLIR_ENABLE_BINDINGS_PYTHON=0
ninja -C ../../../../llvm-project-main/build_mlir_baseline mlir-opt
```

Then run the benchmark:

```bash
python3 generate.py \
  --out artifacts/runs/latest/generated_kernels \
  --ranks 2 4 8 16 32 64

python3 run-benchmarks.py \
  --generated artifacts/runs/latest/generated_kernels \
  --out artifacts/runs/latest \
  --baseline-mlir-opt ../../../../llvm-project-main/build_mlir_baseline/bin/mlir-opt \
  --dependent-mlir-opt ../../../build/bin/mlir-opt \
  --warmups 50 \
  --repetitions 1000

python3 plot.py \
  --input artifacts/runs/latest/summary.csv \
  --out artifacts/runs/latest/plots
```

The plotter emits one paper-facing figure:

```text
mlir-lowering-compile-time-vs-dimensions.pdf
mlir-lowering-compile-time-vs-dimensions.png
```

The figure has two point/line series, `MLIR` and
`MLIR with value-dependent types`, with program size
`[#tensor dimensions]` on the x-axis and median full MLIR
lowering compile time on the y-axis.

## Timing Method

For each generated file, the runner first performs shuffled warmup executions
that are not recorded. It then shuffles all measured route/rank/repetition jobs
so baseline and dependent runs are interleaved.

Each measured execution uses the route-specific full MLIR lowering command and
writes the transformed LLVM-dialect MLIR to `/dev/null` to avoid per-repetition
filesystem output noise. The benchmark parses MLIR's timing output in memory;
it does not archive one timing file per repetition.

To manually inspect MLIR's raw timing report for a baseline input, run:

```bash
../../../../llvm-project-main/build_mlir_baseline/bin/mlir-opt <baseline-input.mlir> \
  -pass-pipeline='builtin.module(func.func(convert-scf-to-cf,convert-arith-to-llvm),finalize-memref-to-llvm,convert-func-to-llvm,convert-cf-to-llvm,reconcile-unrealized-casts)' \
  -mlir-disable-threading \
  -mlir-timing \
  -mlir-timing-display=list \
  -o /dev/null
```

For a dependent input, run:

```bash
../../../build/bin/mlir-opt <dependent-input.mlir> \
  -pass-pipeline='builtin.module(func.func(convert-scf-to-cf,convert-arith-to-llvm),lower-dependent-memref-to-llvm,convert-func-to-llvm,convert-cf-to-llvm,reconcile-unrealized-casts)' \
  -mlir-disable-threading \
  -mlir-timing \
  -mlir-timing-display=list \
  -o /dev/null
```

The CSV summary reports the MLIR timing `Total` entry and median parser/output
buckets:

```text
median_total_ms
mean_total_ms
p25_total_ms
p75_total_ms
median_parser_ms
median_output_ms
median_rest_ms
```

The plotted value is `median_total_ms`. One lowered LLVM-dialect MLIR output is
also written per generated input under `lowered_kernels/` for artifact
inspection. One representative raw MLIR timing report per generated input is
written under `mlir_timing_outputs/`; each file starts with the exact command,
including the route-specific `mlir-opt` binary and full pass pipeline.

## Archive Layout

Use this layout for a dated artifact run:

```text
artifacts/archive/2026-09-09_18-09/
```

Produce it with:

```bash
python3 generate.py \
  --out artifacts/archive/2026-09-09_18-09/generated_kernels \
  --ranks 2 4 8 16 32 64

python3 run-benchmarks.py \
  --generated artifacts/archive/2026-09-09_18-09/generated_kernels \
  --out artifacts/archive/2026-09-09_18-09 \
  --baseline-mlir-opt ../../../../llvm-project-main/build_mlir_baseline/bin/mlir-opt \
  --dependent-mlir-opt ../../../build/bin/mlir-opt \
  --warmups 50 \
  --repetitions 1000

python3 plot.py \
  --input artifacts/archive/2026-09-09_18-09/summary.csv \
  --out artifacts/archive/2026-09-09_18-09/plots
```

The resulting artifact should contain:

```text
artifacts/archive/2026-09-09_18-09/generated_kernels/manifest.csv
artifacts/archive/2026-09-09_18-09/results.csv
artifacts/archive/2026-09-09_18-09/summary.csv
artifacts/archive/2026-09-09_18-09/lowered_kernels/
artifacts/archive/2026-09-09_18-09/mlir_timing_outputs/
artifacts/archive/2026-09-09_18-09/plots/mlir-lowering-compile-time-vs-dimensions.pdf
artifacts/archive/2026-09-09_18-09/plots/mlir-lowering-compile-time-vs-dimensions.png
artifacts/archive/2026-09-09_18-09/pass-timing-interpretation.md
artifacts/archive/2026-09-09_18-09/dependent-verification-coverage.md
```

## Cleanup and LLVM end-to-end extensions

`--include-canonicalization` measures four shuffled routes: each original route
and the same pipeline followed by `canonicalize`. CSE is deliberately not added:
canonicalization already removes descriptor insert/extract traffic in the
structural examples. Original two-route invocations retain their behavior.
The plotter includes all four series when present.

`--ranks 2 16 64` selects contraction ranks (actual carrier ranks 4, 32, 128).
`--llvm-end-to-end --llvm-bin <matching-build>/bin` instead measures complete
subprocess wall time for MLIR lowering, translation to LLVM IR and
`opt -passes='default<O3>' -S`. Intermediate MLIR and LLVM IR are written to
files; final optimized output goes to `/dev/null`. This includes subprocess
startup and intermediate I/O and must not be compared directly with MLIR's
internal timing. The mode uses the same shuffled warmup/repetition protocol.
It retains per-stage and total wall times in `llvm_results.csv`, median/IQR
summaries in `llvm_summary.csv`, and one set of raw/optimized LLVM IR and assembly
per route under `llvm/`. Assembly generation is outside the timed region.
`llvm_commands.json` records artifact commands. `run_config.json` records the
selected routes and timing conditions for either mode.

A manifest can optionally supply a `pipeline` column, allowing structural
experiments to reuse their original lowering pipelines. The canonicalized route
appends cleanup to that pipeline. Inputs and pipelines must be semantically
comparable; this runner does not establish equivalence or ABI compatibility.

Example from the repository root:

```sh
python3 mlir/examples/dependent-refinement-verification/generate.py \
  --out artifacts/rebuttal/generated --ranks 2 16 64

python3 mlir/examples/dependent-refinement-verification/run-benchmarks.py \
  --generated artifacts/rebuttal/generated \
  --out artifacts/rebuttal/llvm-timing \
  --mlir-opt build/bin/mlir-opt --include-canonicalization \
  --llvm-end-to-end --llvm-bin build/bin --ranks 2 16 64 \
  --warmups 10 --repetitions 100
```

Using one prototype binary controls the binary between routes but is not a
comparison against an unmodified upstream build. Route differences still
include different memory lowering and calling conventions. Cleanup overhead
within a route and end-to-end route differences answer different questions.

## Measurement modes

Despite this directory's historical name, its default experiment measures full
lowering. Different input IR, lowering passes and ABIs prevent interpreting that
comparison as isolated verification or dependency-maintenance overhead.

The same runner now offers four explicitly separate measurements:

| Mode | Workload | Timing |
|---|---|---|
| `lowering` (default) | Existing generated contraction kernels | MLIR internal timing |
| `end-to-end` | Same contraction kernels | Subprocess wall time through LLVM O3 |
| `verification` | Matched ordinary IR with optional function-boundary refinements | In-process whole-module verification |
| `bookkeeping` | Same matched annotation variants | Separate clone, RAUW and destruction timings |

`--llvm-end-to-end` remains a compatible alias for `--mode end-to-end`.
Existing lowering invocations, CSV fields and plots retain their behavior.
The isolated modes require no generated contraction manifest or upstream binary:

```sh
python3 mlir/examples/dependent-refinement-verification/run-benchmarks.py \
  --mode verification --out /tmp/refinement-measurements \
  --refinement-ranks 2 8 32 --values 1 16 64 \
  --warmups 50 --repetitions 1000

python3 mlir/examples/dependent-refinement-verification/run-benchmarks.py \
  --mode bookkeeping --out /tmp/refinement-measurements \
  --refinement-ranks 2 8 32 --values 1 16 64 \
  --warmups 50 --repetitions 1000
```

These modes write `verification/` and `bookkeeping/` beneath `--out`, each with
`samples.csv`, `summary.csv`, source snapshots and `run_config.json`. The runner
calls `generate.py` to save the exact inputs and a manifest in `generated/`. A mode's
output directory must be new to prevent accidental overwrites. Use
`--warmups 1 --repetitions 5` for smoke checks. `--refinement-ranks` means actual
tensor ranks; the existing `--ranks` option still means contraction ranks and is
not accepted for isolated modes. `--values` controls the total tensor arguments;
each size is measured with zero, one, and all arguments annotated (deduplicated
when there is only one argument).

Ordinary operations and uses are identical between annotation variants. The
existing `generate.py` creates these controlled fixtures; it does not strip
required properties from dependent operations. The C++ backend loads the files,
checks argument layout and property-reference counts, and measures them. The ablation exercises function-boundary
checks, not every dependent operation or loop contract, and remains separate
from application-level lowering results.

Parsing happens once outside verification timing. Clone/RAUW/destruction timing
excludes input preparation, output, and post-operation correctness checks.
Destruction timing includes ordinary module destruction as well as unlinking
property uses. Annotation variants are shuffled for every repetition; bookkeeping
actions are interleaved too. The runner shuffles problem sizes and records the
seed, machine/build settings, executable hash, raw samples, median/IQR and
absolute differences of medians against unannotated IR. These differences are
not paired confidence intervals. Small timings remain sensitive to clock and
allocator effects; run publication experiments on an idle machine.

The existing artifact `run-verification-benchmark.sh` runs all three MLIR timing
modes in one archive: default lowering at the root, then the two isolated
subdirectories. End-to-end timing remains an explicit opt-in measurement.

To inspect the controlled fixtures without running measurements:

```sh
python3 mlir/examples/dependent-refinement-verification/generate.py \
  --mode refinement --ranks 2 8 32 --values 1 16 64 --out /tmp/refinement-inputs
```

Here `--ranks` selects tensor rank; the generator's default `--mode contraction`
retains the original contraction-rank meaning. The runner generates its own
inputs automatically. The backend accepts repeated `--benchmark-input=FILE`
arguments in zero/one/all annotation order (zero/one for one tensor argument),
with matching `--rank` and `--values`. File loading and validation are outside
all timed regions. Shared `benchmark_common.py` handles captured commands,
provenance, CSV writing and quantiles; stage-specific reporting remains in
`structural_metrics.py`.
