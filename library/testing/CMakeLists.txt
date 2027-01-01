list(APPEND libf3dSDKTests_list
     TestPseudoUnitTest.cxx
     TestSDKAnimation.cxx
     TestSDKAnimationTick.cxx
     TestSDKAnimationJump.cxx
     TestSDKAnimationDeprecated.cxx
     TestSDKCamera.cxx
     TestSDKCompareWithFile.cxx
     TestSDKDynamicLightIntensity.cxx
     TestSDKDynamicUpDirection.cxx
     TestSDKEngine.cxx
     TestSDKEngineExceptions.cxx
     TestSDKEngineRecreation.cxx
     TestSDKImage.cxx
     TestSDKInteractorCommand.cxx
     TestSDKInteractorDropFullScene.cxx
     TestSDKLog.cxx
     TestSDKMultiColoring.cxx
     TestSDKOptions.cxx
     TestSDKOptionsDomains.cxx
     TestSDKOptionsIO.cxx
     TestSDKRenderAndInteract.cxx
     TestSDKRenderFinalShader.cxx
     TestSDKScene.cxx
     TestSDKSceneFromBuffer.cxx
     TestSDKSceneFromBufferSupported.cxx
     TestSDKSceneFromMemory.cxx
     TestSDKStatefile.cxx
     TestSDKStatefileCamera.cxx
     TestSDKUtils.cxx
     TestSDKWindowAuto.cxx
     TestTestSDKHelpers.cxx
)

# OSMesa and EGL do not support clipboard operations.
# Image clipboard SIGBUS in clip on the macOS CI, see #3791
if(F3D_MODULE_CLIP AND NOT APPLE AND NOT F3D_TESTING_FORCE_RENDERING_BACKEND MATCHES "osmesa|egl")
  list(APPEND libf3dSDKTests_list
    TestSDKImageClipboard.cxx
    )
endif()

if(F3D_MODULE_FFMPEG)
  list(APPEND libf3dSDKTests_list
    TestSDKVideo.cxx
    )
endif()

# Default HDRI
if(VTK_VERSION VERSION_GREATER_EQUAL 9.5.20251001 AND NOT F3D_USE_GLES)
  list(APPEND libf3dSDKTests_list
    TestSDKWindowNoCache.cxx
    )
endif()

# Shadows
if(VTK_VERSION VERSION_GREATER_EQUAL 9.7.20261016)
  list(APPEND libf3dSDKTests_list
    TestSDKSceneLights.cxx
    )
endif()

# Tests having UI widgets
if(F3D_MODULE_UI)
  list(APPEND libf3dSDKTests_list
    TestSDKConsole.cxx
    TestSDKDropZone.cxx
    TestSDKDropZoneNoLogo.cxx
    TestSDKDropZoneMinSize.cxx
    TestSDKDynamicBackgroundColor.cxx
    TestSDKDynamicFontFile.cxx
    TestSDKDynamicHDRI.cxx
    TestSDKDynamicProperties.cxx
    TestSDKInteractorDocumentation.cxx
    TestSDKMultiOptions.cxx
    TestSDKNotification.cxx
    TestSDKStartInteractor.cxx
    TestSDKTriggerInteractions.cxx
    TestSDKUI.cxx
    )

  # Needs https://gitlab.kitware.com/vtk/vtk/-/merge_requests/12489
  # The test uses depth peeling which is not supported by GLES
  if(VTK_VERSION VERSION_GREATER_EQUAL 9.5.20251001 AND NOT F3D_USE_GLES)
    list(APPEND libf3dSDKTests_list
      TestSDKInteractorCallBack.cxx
      )
  endif()

  # Needs stride arrays
  # https://gitlab.kitware.com/vtk/vtk/-/merge_requests/12411
  if(VTK_VERSION VERSION_GREATER_EQUAL 9.6.20251110)
    list(APPEND libf3dSDKTests_list
      TestSDKSceneFromMemoryZeroCopy.cxx
      TestSDKSceneFromMemoryZeroCopyExceptions.cxx
      )
  endif()
endif()

# Invalid header detection need proper CanReadFile support
# Merge with TestSDKScene.cxx when VTK v9.6 support is dropped.
if(VTK_VERSION VERSION_GREATER_EQUAL 9.6.20260128)
  list(APPEND libf3dSDKTests_list
    TestSDKSceneInvalidHeader.cxx
    TestSDKImageStream.cxx
    )
endif()

if(VTK_VERSION VERSION_GREATER_EQUAL 9.7.20260828)
  list(APPEND libf3dSDKTests_list
    TestSDKBindingRepeat.cxx
    )
endif()

# Configure the log file for dropfile test
configure_file("${F3D_SOURCE_DIR}/testing/recordings/TestSDKInteractorCallBack.log.in"
               "${CMAKE_BINARY_DIR}/TestSDKInteractorCallBack.log") # Dragon.vtu; S
configure_file("${F3D_SOURCE_DIR}/testing/recordings/TestSDKInteractorDropFullScene.log.in"
               "${CMAKE_BINARY_DIR}/TestSDKInteractorDropFullScene.log") # world.obj; S

set(libf3dSDKTests_link_libs "")
set(libf3dSDKTests_include_dirs "")

# External window tests
if (NOT F3D_USE_GLES)
  option(F3D_TESTING_ENABLE_EXTERNAL_GLFW "Test external GLFW" OFF)
  option(F3D_TESTING_ENABLE_EXTERNAL_QT "Test external QT" OFF)

  if(F3D_TESTING_ENABLE_EXTERNAL_GLFW)
    find_package(glfw3 REQUIRED)
    list(APPEND libf3dSDKTests_list TestSDKExternalWindowGLFW.cxx)
    list(APPEND libf3dSDKTests_link_libs glfw)
  endif()
  if(F3D_TESTING_ENABLE_EXTERNAL_QT)
    # Needs https://gitlab.kitware.com/vtk/vtk/-/merge_requests/12489
    if(VTK_VERSION VERSION_GREATER_EQUAL 9.5.20251001)
      find_package(Qt6 REQUIRED COMPONENTS Widgets OpenGLWidgets)
      list(APPEND libf3dSDKTests_list TestSDKExternalWindowQT.cxx)
      list(APPEND libf3dSDKTests_link_libs Qt6::Widgets Qt6::OpenGLWidgets)
    endif()
  endif()
  if(F3D_TESTING_ENABLE_OSMESA_TESTS)
    if (NOT APPLE OR VTK_VERSION VERSION_GREATER_EQUAL 9.7.20260706)
      find_library(OSMesa_LIB OSMesa REQUIRED)
      find_path(OSMesa_INCLUDE_DIR GL/osmesa.h REQUIRED)
      list(APPEND libf3dSDKTests_list TestSDKExternalWindowOSMesa.cxx)
      list(APPEND libf3dSDKTests_link_libs "${OSMesa_LIB}")
      list(APPEND libf3dSDKTests_include_dirs "${OSMesa_INCLUDE_DIR}")
    endif()
  endif()
  if(F3D_TESTING_ENABLE_GLX_TESTS)
    find_package(OpenGL COMPONENTS GLX REQUIRED)
    find_library(X11_LIB X11 REQUIRED)
    list(APPEND libf3dSDKTests_list TestSDKExternalWindowGLX.cxx)
    list(APPEND libf3dSDKTests_link_libs OpenGL::GLX "${X11_LIB}")
  endif()
  if(F3D_TESTING_ENABLE_EGL_TESTS)
    find_package(OpenGL COMPONENTS EGL REQUIRED)
    list(APPEND libf3dSDKTests_list TestSDKExternalWindowEGL.cxx)
    list(APPEND libf3dSDKTests_link_libs OpenGL::EGL)
  endif()
  if(F3D_TESTING_ENABLE_WGL_TESTS)
    find_package(OpenGL COMPONENTS OpenGL REQUIRED)
    list(APPEND libf3dSDKTests_list TestSDKExternalWindowWGL.cxx)
    list(APPEND libf3dSDKTests_link_libs OpenGL::GL)
  endif()
  if(APPLE)
    find_library(COCOA_LIBRARY Cocoa)
    find_library(OpenGL_LIBRARY OpenGL)
    list(APPEND libf3dSDKTests_list TestSDKExternalWindowCOCOA.mm)
    list(APPEND libf3dSDKTests_link_libs "${COCOA_LIBRARY}" "${OpenGL_LIBRARY}")
  endif()
endif()

# create the testing file and list of tests
# CMake variables are set to work around this issue:
# https://gitlab.kitware.com/cmake/cmake/-/issues/21049
set(CMAKE_TESTDRIVER_BEFORE_TESTMAIN "f3d::engine::autoloadPlugins();")
set(CMAKE_TESTDRIVER_AFTER_TESTMAIN "")
set(CMAKE_TESTDRIVER_ARGVC_FUNCTION "")
create_test_sourcelist(_libf3dSDKTests libf3dSDKTests.cxx ${libf3dSDKTests_list} EXTRA_INCLUDE engine.h)

# add the executable
add_executable(libf3dSDKTests ${_libf3dSDKTests})
set_target_properties(libf3dSDKTests PROPERTIES
  CXX_VISIBILITY_PRESET hidden
  )

target_compile_definitions(libf3dSDKTests PRIVATE GL_SILENCE_DEPRECATION)

if (F3D_USE_GLES)
  target_compile_definitions(libf3dSDKTests PRIVATE F3D_USE_GLES)
endif()

if (F3D_MODULE_EXR)
  target_compile_definitions(libf3dSDKTests PRIVATE F3D_MODULE_EXR)
endif ()

if (F3D_MODULE_WEBP)
  target_compile_definitions(libf3dSDKTests PRIVATE F3D_MODULE_WEBP)
endif ()

if (F3D_MODULE_CLIP)
  target_compile_definitions(libf3dSDKTests PRIVATE F3D_MODULE_CLIP)
endif ()

if (MSVC)
  target_compile_options(libf3dSDKTests PRIVATE /utf-8)
endif()

# List tests that do not require rendering
list(APPEND libf3dSDKTestsNoRender_list
     TestSDKEngineExceptions
     TestSDKLog
     TestSDKOptions
     TestSDKOptionsIO
     TestSDKScene
     TestSDKStatefile)

# Add all the ADD_TEST for each test
foreach (test ${libf3dSDKTests_list})
  get_filename_component (TName ${test} NAME_WE)
  add_test (NAME libf3d::${TName} COMMAND libf3dSDKTests ${TName} "${F3D_SOURCE_DIR}/testing/" "${CMAKE_BINARY_DIR}/Testing/Temporary/" "${CMAKE_LIBRARY_OUTPUT_DIRECTORY}" "${F3D_TESTING_FORCE_RENDERING_BACKEND}")
  set_tests_properties(libf3d::${TName} PROPERTIES
    LABELS "libf3d"
    TIMEOUT 60
  )
  if (NOT F3D_TESTING_ENABLE_RENDERING_TESTS AND NOT ${TName} IN_LIST libf3dSDKTestsNoRender_list)
    set_tests_properties(libf3d::${TName} PROPERTIES DISABLED ON)
  endif ()
endforeach ()

# Specific test properties to check
# CTest can't check colored output as it contains special chars
set_tests_properties(libf3d::TestSDKLog PROPERTIES PASS_REGULAR_EXPRESSION
"\
Test Info\nTest Warning\nTest Error\n\
Test Forward\nTest Info\nTest Warning\nTest Error\n\
Test Warning\nTest Error\nTest Error\n\
Test Print Debug\nTest Print Info\nTest Print Warning\nTest Print Error\n\
Test Debug Coloring")

if(F3D_MODULE_UI)
  set_tests_properties(libf3d::TestSDKDynamicHDRI PROPERTIES TIMEOUT 120)
  set_tests_properties(libf3d::TestSDKTriggerInteractions PROPERTIES TIMEOUT 120)
  if(NOT F3D_TESTING_ENABLE_LONG_TIMEOUT_TESTS)
    set_tests_properties(libf3d::TestSDKDynamicHDRI PROPERTIES DISABLED ON)
    set_tests_properties(libf3d::TestSDKTriggerInteractions PROPERTIES DISABLED ON)
  endif()
  if(VTK_VERSION VERSION_LESS 9.5.20251001 AND NOT APPLE)
    set_tests_properties(libf3d::TestSDKDynamicHDRI PROPERTIES DISABLED ON)
  endif()
  set_tests_properties(libf3d::TestSDKDynamicHDRI PROPERTIES LABELS "libf3d;hdri")
endif()

# Needs https://gitlab.kitware.com/vtk/vtk/-/merge_requests/12489
if(VTK_VERSION VERSION_GREATER_EQUAL 9.5.20251001 AND NOT F3D_USE_GLES)
  if(F3D_MODULE_UI)
    set_tests_properties(libf3d::TestSDKInteractorCallBack PROPERTIES TIMEOUT 120)
    if(NOT F3D_TESTING_ENABLE_LONG_TIMEOUT_TESTS)
      set_tests_properties(libf3d::TestSDKInteractorCallBack PROPERTIES DISABLED ON)
    endif()
  endif()
  set_tests_properties(libf3d::TestSDKWindowNoCache PROPERTIES TIMEOUT 120)
  if(NOT F3D_TESTING_ENABLE_LONG_TIMEOUT_TESTS)
    set_tests_properties(libf3d::TestSDKWindowNoCache PROPERTIES DISABLED ON)
  endif()
endif()

set_tests_properties(libf3d::TestSDKUtils PROPERTIES ENVIRONMENT "F3D_TEST_ENV_STANDARD=TestEnv;F3D_TEST_ENV_EXTENDED=TestËnv;F3D_TEST_ENV_UTF8=🤔;")

target_include_directories(libf3dSDKTests PRIVATE ${libf3dSDKTests_include_dirs} $<BUILD_INTERFACE:${F3D_SOURCE_DIR}/library/private>)
target_link_libraries(libf3dSDKTests libf3d ${libf3dSDKTests_link_libs})
target_compile_options(libf3dSDKTests PUBLIC ${f3d_compile_options_public} PRIVATE ${f3d_compile_options_private})
target_link_options(libf3dSDKTests PUBLIC ${f3d_link_options_public})

# make sure the libf3d API is compatible with the right C++ standard
set_target_properties(libf3dSDKTests PROPERTIES CXX_STANDARD 20)
