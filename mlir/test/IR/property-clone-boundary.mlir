// RUN: mlir-opt %s -test-dependent-tensor-clone-func-boundary | FileCheck %s
// Generic Operation::clone must remap the owner's references to its own region
// arguments after those region arguments have been cloned. Verification also
// rejects a clone that still refers to the original function's arguments.
func.func @clone_func_boundary_source(%n: index, %t: tensor<?xf32>) -> tensor<?xf32>
    #types[%t : #tensor<[%n], f32>] -> #tensor<[%n], f32> {
  return %t : tensor<?xf32>
}
// CHECK-LABEL: func.func @clone_func_boundary_source(
// CHECK-SAME: #types[%arg1 : #tensor<[%arg0], f32>] -> #tensor<[%arg0], f32>
// CHECK-LABEL: func.func @clone_func_boundary_source_clone(
// CHECK-SAME: #types[%arg1 : #tensor<[%arg0], f32>] -> #tensor<[%arg0], f32>
// CHECK: return %arg1
