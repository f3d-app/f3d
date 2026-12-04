## Tests that needs occt plugin
## This file is only added if occt is enabled
f3d_test(NAME TestSTEP DATA f3d.stp PLUGIN occt ARGS --up=+Z)
f3d_test(NAME TestIGES DATA f3d.igs PLUGIN occt ARGS --up=+Z)
f3d_test(NAME TestBREP DATA f3d.brep PLUGIN occt ARGS --up=+Z)
f3d_test(NAME TestBinaryBREP DATA f3d.bin.brep PLUGIN occt ARGS --up=+Z)
f3d_test(NAME TestSTEPDefines DATA cheese.stp PLUGIN occt ARGS -DSTEP.linear_deflection=0.5 -DSTEP.angular_deflection=0.9 -DSTEP.relative_deflection=1)
f3d_test(NAME TestIGESDefines DATA cheese.igs PLUGIN occt ARGS -DIGES.read_wire=0 --line-width=5 --up=+Z)
f3d_test(NAME TestBREPDefines DATA cheese.brep PLUGIN occt ARGS -DBREP.linear_deflection=100 --up=+Z)
f3d_test(NAME TestSTEPAssembly DATA two-parts-transform.stp PLUGIN occt ARGS --up=+Z)
f3d_test(NAME TestIGESSubfigure DATA subfigure-instances.igs PLUGIN occt ARGS --up=+Z --camera-direction=-1,1,-1)
f3d_test(NAME TestInvalidSTEP DATA invalid_truncated.stp PLUGIN occt ARGS --verbose REGEXP "failed to load scene" NO_BASELINE)
f3d_test(NAME TestInvalidBREP DATA invalid_truncated.brep PLUGIN occt ARGS --verbose REGEXP "failed to load scene" NO_BASELINE)
f3d_test(NAME TestFCStd DATA colored_visibility.FCStd PLUGIN occt ARGS --coloring-mode=direct --coloring-field=cells --up=+Z)
f3d_test(NAME TestFCStdFaceColors DATA face_colors.FCStd PLUGIN occt ARGS --coloring-mode=direct --coloring-field=cells -DFCStd.read_wire=0 --up=+Z --camera-direction=-1,1,-1 THRESHOLD 0.1) # Small rendering differences on macOS OSMesa
f3d_test(NAME TestFCStdLink DATA link.FCStd PLUGIN occt ARGS --coloring-mode=direct --coloring-field=cells --up=+Z)
f3d_test(NAME TestFCStdPartContainer DATA part_container.FCStd PLUGIN occt ARGS --up=+Z)
f3d_test(NAME TestFCStdHeadless DATA headless.FCStd PLUGIN occt ARGS --up=+Z)
f3d_test(NAME TestFCStdReadWire DATA colored_visibility.FCStd PLUGIN occt ARGS --coloring-mode=direct --coloring-field=cells -DFCStd.read_wire=1 --line-width=3 --up=+Z)
f3d_test(NAME TestFCStd1x DATA bracket_1x.FCStd PLUGIN occt ARGS --coloring-mode=direct --coloring-field=cells --up=+Z --camera-direction=-1,1,-1 -p THRESHOLD 0.06 SKIP_GLES) # fillet tessellation differs between OCCT versions, GLES doesn't support depth peeling
f3d_test(NAME TestFCStdTransparency DATA transparency.FCStd PLUGIN occt ARGS --coloring-mode=direct --coloring-field=cells --up=+Z --camera-direction=0,1,-0.3 -p SKIP_GLES) # GLES doesn't support depth peeling
f3d_test(NAME TestInvalidFCStd DATA invalid_content.FCStd PLUGIN occt ARGS --verbose REGEXP "failed to load scene" NO_BASELINE)
f3d_test(NAME TestFCStdPartDesign DATA partdesign_body.FCStd PLUGIN occt ARGS --coloring-mode=direct --coloring-field=cells -DFCStd.read_wire=0 --up=+Z --camera-direction=-1,1,-1 THRESHOLD 0.1) # Small rendering differences on macOS OSMesa
f3d_test(NAME TestFCStdMalformedGui DATA malformed_gui.FCStd PLUGIN occt ARGS --verbose REGEXP "Error parsing XML" NO_BASELINE)
f3d_test(NAME TestFCStdNoVersion DATA no_version.FCStd PLUGIN occt ARGS --verbose REGEXP "Unknown FreeCAD version" NO_BASELINE)
if(VTK_VERSION VERSION_GREATER_EQUAL 9.6.20260306)
  f3d_test(NAME TestFCStdSceneHierarchy DATA part_container.FCStd PLUGIN occt ARGS --scene-hierarchy --up=+Z UI)
endif()

if(VTK_VERSION VERSION_GREATER_EQUAL 9.5.20251223)
  f3d_test(NAME TestPipedSTEP DATA f3d.stp PLUGIN occt ARGS --up=+Z PIPED_READER STEP PIPED)
  f3d_test(NAME TestPipedBREP DATA f3d.brep PLUGIN occt ARGS --up=+Z PIPED_READER BREP PIPED)
  f3d_test(NAME TestPipedBinaryBREP DATA f3d.bin.brep PLUGIN occt ARGS --up=+Z PIPED_READER BREP PIPED)
endif()

if(F3D_PLUGIN_OCCT_COLORING_SUPPORT)
  set(_occt_xcaf_threshold 0.04)
  if (F3D_USE_GLES)
    set(_occt_xcaf_threshold 0.1) # Coincident topology is not as good on GLES
  endif()
  f3d_test(NAME TestXBF DATA f3d.xbf PLUGIN occt ARGS --up=+Z)
  f3d_test(NAME TestXBFDefines DATA cheese.xbf PLUGIN occt ARGS -DXBF.angular_deflection=1 -DXBF.relative_deflection=1 --up=+Z)
  f3d_test(NAME TestXCAFColors DATA xcaf-colors.stp PLUGIN occt ARGS --coloring-mode=direct --coloring-field=cells --up=+Z --line-width=3 --camera-direction=-1,-1,-1 THRESHOLD ${_occt_xcaf_threshold})
  f3d_test(NAME TestXCAFColorsXBF DATA xcaf-colors.xbf PLUGIN occt ARGS --coloring-mode=direct --coloring-field=cells --up=+Z --line-width=3 --camera-direction=-1,-1,-1 THRESHOLD ${_occt_xcaf_threshold})
  f3d_test(NAME TestInvalidXBF DATA invalid_truncated.xbf PLUGIN occt ARGS --verbose REGEXP "failed to load scene" NO_BASELINE)
  if(VTK_VERSION VERSION_GREATER_EQUAL 9.5.20251223)
    f3d_test(NAME TestPipedXBF DATA f3d.xbf PLUGIN occt ARGS --up=+Z PIPED_READER XBF PIPED)
  endif()

  # Needs https://gitlab.kitware.com/vtk/vtk/-/merge_requests/13818
  if(VTK_VERSION VERSION_GREATER_EQUAL 9.7.20261016 AND NOT F3D_MACOS_BUNDLE)
    file(COPY "${F3D_SOURCE_DIR}/plugins/occt/configs/config.d/" DESTINATION "${CMAKE_BINARY_DIR}/${f3d_resources_dir}/configs/config_build.d")
    # Needs https://gitlab.kitware.com/vtk/vtk/-/merge_requests/12489
    if(VTK_VERSION VERSION_GREATER_EQUAL 9.5.20251001)
      f3d_test(NAME TestDefaultConfigFileOCCT DATA f3d.stp CONFIG config_build LONG_TIMEOUT UI SKIP_GLES LABELS "plugin;occt")
    endif()

    file(COPY "${F3D_SOURCE_DIR}/plugins/occt/configs/thumbnail.d/" DESTINATION "${CMAKE_BINARY_DIR}/${f3d_resources_dir}/configs/thumbnail_build.d")
    f3d_test(NAME TestThumbnailConfigFileOCCT DATA f3d.stp CONFIG thumbnail_build LONG_TIMEOUT SKIP_GLES LABELS "plugin;occt")
  endif()
endif()
