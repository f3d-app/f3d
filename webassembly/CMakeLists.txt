cmake_minimum_required(VERSION 3.17) # 3.17 required for CMP0099

add_executable(f3djs F3DEmscriptenBindings.cxx)

set_target_properties(f3djs PROPERTIES
  OUTPUT_NAME f3d
)

target_include_directories(f3djs PRIVATE $<BUILD_INTERFACE:${F3D_SOURCE_DIR}/library/private>)
target_link_libraries(f3djs PRIVATE libf3d embind)

target_link_options(f3djs PRIVATE
  "$<IF:$<CONFIG:Release>,-Oz,-O0>"
  "--emit-tsd=f3d.d.ts"
  "SHELL:-sASSERTIONS=1"
  "SHELL:-sEXPORT_NAME=f3d"
  "SHELL:-sMAXIMUM_MEMORY=4GB" # 4GB is the maximum with wasm 32-bits
  "SHELL:-sALLOW_MEMORY_GROWTH=1"
  "SHELL:-sEMULATE_FUNCTION_POINTER_CASTS=0"
  "SHELL:-sMODULARIZE=1"
  "SHELL:-sEXPORT_ES6=1"
  "SHELL:-sENVIRONMENT=web"
  "SHELL:-sTOTAL_MEMORY=256MB"
  "SHELL:-sSTACK_SIZE=1MB"
  "SHELL:-sWASM=1"
  "SHELL:-sFORCE_FILESYSTEM"
  "SHELL:-sEXPORTED_RUNTIME_METHODS=['getExceptionMessage','decrementExceptionRefcount','FS']"
  "SHELL:--post-js=${CMAKE_CURRENT_SOURCE_DIR}/f3d-utils.js"
)

# The tests rely on the presence of chromium
# Since we rely on Docker, we know it's there so testing is always enabled
# Moreover, we cannot use BUILD_TESTING since it enables testing in our VTK modules
# and breaks the configuration (we should fix that properly at some point)
enable_testing()
add_subdirectory(testing)
