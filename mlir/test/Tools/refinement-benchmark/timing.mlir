// RUN: %python %S/../../../examples/dependent-refinement-verification/generate.py --mode refinement --ranks 2 --values 3 --out %t.inputs
// RUN: mlir-refinement-benchmark --measurement=verification --rank=2 --values=3 --benchmark-input=%t.inputs/refinement-r2-v3-a0.mlir --benchmark-input=%t.inputs/refinement-r2-v3-a1.mlir --benchmark-input=%t.inputs/refinement-r2-v3-a3.mlir --samples=1 --warmups=0 | FileCheck %s --check-prefix=VERIFY --implicit-check-not=,clone, --implicit-check-not=,rauw, --implicit-check-not=,destroy,
// RUN: mlir-refinement-benchmark --measurement=bookkeeping --rank=2 --values=3 --benchmark-input=%t.inputs/refinement-r2-v3-a0.mlir --benchmark-input=%t.inputs/refinement-r2-v3-a1.mlir --benchmark-input=%t.inputs/refinement-r2-v3-a3.mlir --samples=1 --warmups=0 | FileCheck %s --check-prefix=BOOK --implicit-check-not=,verify,
// VERIFY: ,verify,0,
// BOOK-DAG: ,clone,0,
// BOOK-DAG: ,rauw,0,
// BOOK-DAG: ,destroy,0,
// RUN: mlir-refinement-benchmark --rank=2 --values=3 --benchmark-input=%t.inputs/refinement-r2-v3-a0.mlir --benchmark-input=%t.inputs/refinement-r2-v3-a1.mlir --benchmark-input=%t.inputs/refinement-r2-v3-a3.mlir --samples=1 --warmups=1 | FileCheck %s
// RUN: not mlir-refinement-benchmark --rank=0 2>&1 | FileCheck %s --check-prefix=INVALID
// CHECK: rank,values,annotated_values,property_references,action,sample,ns
// CHECK-DAG: 2,3,0,0,verify,0,{{[0-9]+}}
// CHECK-DAG: 2,3,1,2,verify,0,{{[0-9]+}}
// CHECK-DAG: 2,3,3,6,verify,0,{{[0-9]+}}
// CHECK-DAG: 2,3,0,0,clone,0,{{[0-9]+}}
// CHECK-DAG: 2,3,1,2,clone,0,{{[0-9]+}}
// CHECK-DAG: 2,3,3,6,clone,0,{{[0-9]+}}
// CHECK-DAG: 2,3,0,0,rauw,0,{{[0-9]+}}
// CHECK-DAG: 2,3,1,2,rauw,0,{{[0-9]+}}
// CHECK-DAG: 2,3,3,6,rauw,0,{{[0-9]+}}
// CHECK-DAG: 2,3,0,0,destroy,0,{{[0-9]+}}
// CHECK-DAG: 2,3,1,2,destroy,0,{{[0-9]+}}
// CHECK-DAG: 2,3,3,6,destroy,0,{{[0-9]+}}
// INVALID: rank, values and samples must be positive
// RUN: not mlir-refinement-benchmark --rank=2 --values=3 2>&1 | FileCheck %s --check-prefix=MISSING
// MISSING: provide one --benchmark-input per annotation density
// RUN: not mlir-refinement-benchmark --rank=3 --values=3 --benchmark-input=%t.inputs/refinement-r2-v3-a0.mlir --benchmark-input=%t.inputs/refinement-r2-v3-a1.mlir --benchmark-input=%t.inputs/refinement-r2-v3-a3.mlir 2>&1 | FileCheck %s --check-prefix=LAYOUT
// LAYOUT: benchmark input argument layout does not match rank/values
// RUN: not mlir-refinement-benchmark --rank=2 --values=3 --benchmark-input=%t.inputs/refinement-r2-v3-a0.mlir --benchmark-input=%t.inputs/refinement-r2-v3-a0.mlir --benchmark-input=%t.inputs/refinement-r2-v3-a0.mlir 2>&1 | FileCheck %s --check-prefix=REFERENCES
// REFERENCES: unexpected number of registered property references
