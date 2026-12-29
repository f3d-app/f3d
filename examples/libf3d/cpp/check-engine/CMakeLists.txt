cmake_minimum_required(VERSION 3.10)

project(check-engine)

find_package(f3d REQUIRED COMPONENTS library)

# Check correctness of variables returned by f3dConfig.cmake
function(check_variable_defined f3d_var)
  if(NOT DEFINED ${f3d_var})
    message(FATAL_ERROR "${f3d_var} is not defined")
  endif()
  message(STATUS "${f3d_var} is set to ${${f3d_var}}")
endfunction()

# Modules
check_variable_defined(f3d_MODULE_ANARI)
check_variable_defined(f3d_MODULE_CLIP)
check_variable_defined(f3d_MODULE_DMON)
check_variable_defined(f3d_MODULE_EXR)
check_variable_defined(f3d_MODULE_FFMPEG)
check_variable_defined(f3d_MODULE_MESHOPT)
check_variable_defined(f3d_MODULE_OPENXR)
check_variable_defined(f3d_MODULE_RAYTRACING)
check_variable_defined(f3d_MODULE_TINYFILEDIALOGS)
check_variable_defined(f3d_MODULE_UI)
check_variable_defined(f3d_MODULE_WEBP)

# Bindings
check_variable_defined(f3d_BINDINGS_C)
check_variable_defined(f3d_BINDINGS_PYTHON)
check_variable_defined(f3d_BINDINGS_JAVA)

add_executable(check-engine main.cxx)
target_link_libraries(check-engine f3d::libf3d)
set_target_properties(check-engine PROPERTIES CXX_STANDARD 17)
