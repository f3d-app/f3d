list(APPEND f3d_c_api_tests_list
  test_animation.c
  test_camera.c
  test_context.c
  test_engine.c
  test_image.c
  test_interactor.c
  test_log.c
  test_options.c
  test_scene.c
  test_scene_buffer.c
  test_types.c
  test_utils.c
  test_window.c
)

if(F3D_MODULE_FFMPEG)
  list(APPEND f3d_c_api_tests_list
    test_video.c
  )
endif()

# Zero-copy mesh_view C API (f3d_scene_add_mesh_view). Needs strided arrays
# https://gitlab.kitware.com/vtk/vtk/-/merge_requests/12411
if(VTK_VERSION VERSION_GREATER_EQUAL 9.6.20251110)
  list(APPEND f3d_c_api_tests_list
    test_scene_mesh_view.c
    )
endif()

if(VTK_VERSION VERSION_GREATER_EQUAL 9.6.20260128)
  list(APPEND f3d_c_api_tests_list
    test_image_stream.c
    )
endif()

# Image clipboard SIGBUS in clip on the macOS CI, see #3791
if(F3D_MODULE_CLIP AND NOT APPLE AND NOT F3D_TESTING_FORCE_RENDERING_BACKEND MATCHES "osmesa|egl")
  list(APPEND f3d_c_api_tests_list
    test_image_clipboard.c
    )
endif()

set(CMAKE_TESTDRIVER_EXTRA_INCLUDES "")
set(CMAKE_TESTDRIVER_ARGVC_FUNCTION "")
set(CMAKE_TESTDRIVER_BEFORE_TESTMAIN "")
set(CMAKE_TESTDRIVER_AFTER_TESTMAIN "")
create_test_sourcelist(_f3d_c_api_driver_src f3d_c_api_tests.c ${f3d_c_api_tests_list})

# add the executable
add_executable(f3d_c_api_tests ${_f3d_c_api_driver_src})

target_include_directories(f3d_c_api_tests PRIVATE $<BUILD_INTERFACE:${F3D_SOURCE_DIR}/library/private>)
target_link_libraries(f3d_c_api_tests PRIVATE c_api)
target_compile_definitions(f3d_c_api_tests PRIVATE F3D_TESTING_DATA_DIR="${F3D_SOURCE_DIR}/testing/data/")
target_compile_definitions(f3d_c_api_tests PRIVATE F3D_TESTING_TEMP_DIR="${CMAKE_BINARY_DIR}/Testing/Temporary/")
set_target_properties(f3d_c_api_tests PROPERTIES CXX_STANDARD 20)

# Content validation (unsupported content detection) needs proper CanReadFile support from VTK streams
if(VTK_VERSION VERSION_GREATER_EQUAL 9.6.20260128)
  target_compile_definitions(f3d_c_api_tests PRIVATE F3D_TESTING_CONTENT_CHECK=1)
endif()

# Add all the ADD_TEST for each test
foreach (test ${f3d_c_api_tests_list})
  get_filename_component (TName ${test} NAME_WE)
  add_test(NAME libf3d_bindings_c::${TName} COMMAND f3d_c_api_tests ${TName} "${F3D_SOURCE_DIR}/testing/" "${CMAKE_BINARY_DIR}/Testing/Temporary/" "${CMAKE_LIBRARY_OUTPUT_DIRECTORY}")
  set_tests_properties(libf3d_bindings_c::${TName} PROPERTIES
    LABELS "libf3d;bindings;c"
    TIMEOUT 30
  )
endforeach ()
