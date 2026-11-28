// RUN: mlir-opt %s -pass-pipeline='builtin.module(func.func(test-dependent-tensor-dce-local-dims))' | FileCheck %s
// RUN: mlir-opt %s -canonicalize -cse | FileCheck %s --check-prefix=CLEAN

func.func private @effect() -> index

func.func @property_only() {
  %n = arith.constant 7 : index
  %t = dependent_tensor.make () #tensor<[%n], f32> : tensor<?xf32>
  return
}
// CHECK-LABEL: func.func @property_only
// CHECK: arith.constant
// CHECK: dependent_tensor.make
// CLEAN-LABEL: func.func @property_only
// CLEAN-NEXT: return

func.func @mixed() -> index {
  %n = arith.constant 8 : index
  %t = dependent_tensor.make () #tensor<[%n], f32> : tensor<?xf32>
  return %n : index
}
// CHECK-LABEL: func.func @mixed
// CHECK: arith.constant

func.func @unused_and_effectful() {
  %n = arith.constant 9 : index
  %v = func.call @effect() : () -> index
  return
}
// CHECK-LABEL: func.func @unused_and_effectful
// CHECK-NOT: arith.constant
// CHECK: call @effect
// CLEAN-LABEL: func.func @unused_and_effectful
// CLEAN-NOT: arith.constant
// CLEAN: call @effect
