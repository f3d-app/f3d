list(APPEND pyf3dTests_list
     test_animation.py
     test_camera.py
     test_interactor.py
     test_interactor_start.py
     test_image.py
     test_image_compare.py
     test_log.py
     test_options.py
     test_scene.py
     test_scene_buffer.py
     test_types.py
     test_utils.py
     test_video.py
     test_window.py
)

if(NOT F3D_MACOS_BUNDLE)
  list(APPEND pyf3dTests_list
       test_engine.py
  )
endif()

if(VTK_VERSION VERSION_GREATER_EQUAL 9.5.20251110)
  list(APPEND pyf3dTests_list
       test_scene_zero_copy.py
  )
endif()

list(APPEND pyf3dTestsNoRender_list
     test_options.py
     test_engine.py
     test_types.py
     test_utils.py
)

set(pyf3d_test_env "PYTHONPATH=${CMAKE_BINARY_DIR}$<${F3D_MULTI_CONFIG_GENERATOR}:/$<CONFIG>>")

# Content validation needs proper CanReadFile support
if(VTK_VERSION VERSION_GREATER_EQUAL 9.6.20260128)
  list(APPEND pyf3dTests_list
       test_image_stream.py
  )
  list(APPEND pyf3d_test_env "F3D_TESTING_CONTENT_CHECK=1")
endif()

# Image clipboard SIGBUS in clip on the macOS CI, see #3791
if(F3D_MODULE_CLIP AND NOT APPLE AND NOT F3D_TESTING_FORCE_RENDERING_BACKEND MATCHES "osmesa|egl")
  list(APPEND pyf3dTests_list
       test_image_clipboard.py
  )
endif()

# Add all the ADD_TEST for each test
foreach(test ${pyf3dTests_list})
  get_filename_component (TName ${test} NAME_WE)
  add_test(NAME libf3d_bindings_py::${TName} COMMAND ${Python_EXECUTABLE} -m pytest ${CMAKE_CURRENT_LIST_DIR}/${test})
  set_tests_properties(libf3d_bindings_py::${TName} PROPERTIES
    LABELS "libf3d;bindings;python"
    ENVIRONMENT "${pyf3d_test_env}"
    FAIL_REGULAR_EXPRESSION "[^X]FAILURES"
    TIMEOUT 180
  )
  if (NOT F3D_TESTING_ENABLE_RENDERING_TESTS AND NOT ${test} IN_LIST pyf3dTestsNoRender_list)
    set_tests_properties(libf3d_bindings_py::${TName} PROPERTIES DISABLED ON)
  endif ()
endforeach()
