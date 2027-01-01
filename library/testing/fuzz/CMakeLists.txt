# libFuzzer provides main. Libraries are built with fuzzer-no-link so this binary can link
# -fsanitize=fuzzer without compiling them as fuzz executables.
add_executable(FuzzGLTF FuzzGLTF.cxx)
target_link_libraries(FuzzGLTF PRIVATE libf3d)
target_compile_options(FuzzGLTF PRIVATE -fsanitize=fuzzer,address -fno-omit-frame-pointer -g)
target_link_options(FuzzGLTF PRIVATE -fsanitize=fuzzer,address)
set_target_properties(FuzzGLTF PROPERTIES CXX_STANDARD 20)

set(f3d_fuzz_gltf_corpus "${CMAKE_CURRENT_BINARY_DIR}/corpus/gltf")
file(MAKE_DIRECTORY "${f3d_fuzz_gltf_corpus}")
configure_file(
  "${F3D_SOURCE_DIR}/testing/data/BoxAnimated.gltf"
  "${f3d_fuzz_gltf_corpus}/BoxAnimated.gltf"
  COPYONLY)
configure_file(
  "${F3D_SOURCE_DIR}/testing/data/SimpleSkin.gltf"
  "${f3d_fuzz_gltf_corpus}/SimpleSkin.gltf"
  COPYONLY)
configure_file(
  "${F3D_SOURCE_DIR}/testing/data/Cameras.gltf"
  "${f3d_fuzz_gltf_corpus}/Cameras.gltf"
  COPYONLY)
configure_file(
  "${F3D_SOURCE_DIR}/testing/data/SimpleMorph.gltf"
  "${f3d_fuzz_gltf_corpus}/SimpleMorph.gltf"
  COPYONLY)
configure_file(
  "${F3D_SOURCE_DIR}/testing/data/red_translucent_monkey.gltf"
  "${f3d_fuzz_gltf_corpus}/red_translucent_monkey.gltf"
  COPYONLY)
