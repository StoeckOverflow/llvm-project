set(LLVM_LINK_COMPONENTS Core IRReader Support)
add_mlir_tool(mlir-refinement-benchmark mlir-refinement-benchmark.cpp)
llvm_update_compile_flags(mlir-refinement-benchmark)
mlir_target_link_libraries(mlir-refinement-benchmark PRIVATE
  MLIRArithDialect MLIRFuncDialect MLIRLLVMDialect MLIRIR MLIRParser)
mlir_check_link_libraries(mlir-refinement-benchmark)
