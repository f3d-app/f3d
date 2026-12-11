# libFuzzer provides main. Libraries are built with fuzzer-no-link so this binary can link
# -fsanitize=fuzzer without compiling them as fuzz executables.
add_executable(FuzzGLTF FuzzGLTF.cxx)
target_link_libraries(FuzzGLTF PRIVATE libf3d)
target_compile_options(FuzzGLTF PRIVATE -fsanitize=fuzzer,address -fno-omit-frame-pointer -g)
target_link_options(FuzzGLTF PRIVATE -fsanitize=fuzzer,address)
set_target_properties(FuzzGLTF PROPERTIES CXX_STANDARD 20)

set(f3d_fuzz_gltf_corpus "${CMAKE_CURRENT_BINARY_DIR}/corpus")
file(MAKE_DIRECTORY "${f3d_fuzz_gltf_corpus}")
configure_file(
  "${F3D_SOURCE_DIR}/testing/data/BoxAnimated.gltf"
  "${f3d_fuzz_gltf_corpus}/BoxAnimated.gltf"
  COPYONLY)
configure_file(
  "${CMAKE_CURRENT_SOURCE_DIR}/gltf.dict"
  "${CMAKE_CURRENT_BINARY_DIR}/gltf.dict"
  COPYONLY)
