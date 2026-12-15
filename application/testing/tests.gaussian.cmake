## Gaussian Splatting tests, using only native plugin
# Tests that require sort (GPU and CPU) are skipped on GLES because the mapper relies on geometry shaders, which are not supported in GLES.

f3d_test(NAME Test3DGaussiansSplattingStochastic DATA small.splat ARGS --coloring-mode=direct --up=-Y --point-sprites-absolute-size --point-sprites-size=1 --point-sprites=gaussian --blending=stochastic --camera-position=-3.6,0.5,-4.2 SKIP_GLES)

# Needs splat sorting with compute shaders
if(NOT APPLE) # MacOS does not support compute shaders
  f3d_test(NAME Test3DGaussiansSplatting DATA small.splat ARGS --coloring-mode=direct --up=-Y --point-sprites-absolute-size --point-sprites-size=1 --point-sprites=gaussian --blending=sort --srgb-blending --camera-position=-3.6,0.5,-4.2 SKIP_GLES)
  # Needs https://gitlab.kitware.com/vtk/vtk/-/merge_requests/12489
  if(VTK_VERSION VERSION_GREATER_EQUAL 9.5.20251001)
    f3d_test(NAME TestDefaultConfigFileSPLAT DATA small.splat CONFIG config_build LONG_TIMEOUT UI SKIP_GLES)
  endif()
  f3d_test(NAME TestThumbnailConfigFileSPLAT DATA small.splat CONFIG thumbnail_build LONG_TIMEOUT SKIP_GLES)

  f3d_test(NAME TestKSPLATLevel0Degree1 DATA white_rose_l0_sh1.ksplat ARGS --coloring-mode=direct --up=-Y --point-sprites-absolute-size --point-sprites-size=1 --point-sprites=gaussian --blending=sort SKIP_GLES)
  f3d_test(NAME TestKSPLATLevel2Degree2 DATA white_rose_l2_sh2.ksplat ARGS --coloring-mode=direct --up=-Y --point-sprites-absolute-size --point-sprites-size=1 --point-sprites=gaussian --blending=sort SKIP_GLES)
  if(VTK_VERSION VERSION_GREATER_EQUAL 9.5.20251001)
    f3d_test(NAME TestDefaultConfigFileKSPLAT DATA white_rose_l2_sh2.ksplat CONFIG config_build LONG_TIMEOUT UI SKIP_GLES)
  endif()
  f3d_test(NAME TestThumbnailConfigFileKSPLAT DATA white_rose_l2_sh2.ksplat CONFIG thumbnail_build LONG_TIMEOUT SKIP_GLES)

  f3d_test(NAME Test3DGSPLY DATA bonsai_small.ply ARGS --coloring-mode=direct --up=-Y --point-sprites-absolute-size --point-sprites-size=1 --point-sprites=gaussian --blending=sort --camera-position=-2.6,0.5,-3.2 SKIP_GLES)
  f3d_test(NAME Test3DGSPLYNoSH DATA bonsai_small_no_sh.ply ARGS --coloring-mode=direct --up=-Y --point-sprites-absolute-size --point-sprites-size=1 --point-sprites=gaussian --blending=sort --camera-position=-2.6,0.5,-3.2 SKIP_GLES)
  f3d_test(NAME Test3DGSPLYHDRI DATA bonsai_small.ply HDRI shanghai_bund_1k.hdr ARGS --coloring-mode=direct --up=-Y --point-sprites-absolute-size --point-sprites-size=1 --point-sprites=gaussian --blending=sort --camera-position=-2.6,0.5,-3.2 SKIP_GLES)
  f3d_test(NAME TestInteractionPointSpritesCycle DATA bonsai_small.ply ARGS --coloring-mode=direct --point-sprites-absolute-size --up=-Y --blending=sort --camera-position=-2.6,0.5,-3.2 INTERACTION SKIP_GLES) #OOOOO

  f3d_test(NAME TestSPZDegree0 DATA hornedlizard_small_d0.spz ARGS --coloring-mode=direct --point-sprites-absolute-size --point-sprites-size=1 --point-sprites=gaussian --blending=sort --camera-position=-3.6,0.5,4.2 SKIP_GLES)
  f3d_test(NAME TestInvalidSH DATA invalid_spherical_harmonics.vtp ARGS -o --coloring-mode=direct --verbose REGEXP "Spherical harmonics array is not valid" NO_BASELINE)

  f3d_test(NAME TestSPZDegree1 DATA hornedlizard_small_d1.spz ARGS --coloring-mode=direct --point-sprites-absolute-size --point-sprites-size=1 --point-sprites=gaussian --blending=sort --camera-position=-3.6,0.5,4.2 SKIP_GLES)
  f3d_test(NAME TestSPZDegree2 DATA hornedlizard_small_d2.spz ARGS --coloring-mode=direct --point-sprites-absolute-size --point-sprites-size=1 --point-sprites=gaussian --blending=sort --camera-position=-3.6,0.5,4.2 SKIP_GLES)
  f3d_test(NAME TestSPZDegree3 DATA hornedlizard_small_d3.spz ARGS --coloring-mode=direct --point-sprites-absolute-size --point-sprites-size=1 --point-sprites=gaussian --blending=sort --camera-position=-3.6,0.5,4.2 SKIP_GLES)
  f3d_test(NAME TestSPZDegree1Stochastic DATA hornedlizard_small_d1.spz ARGS --coloring-mode=direct --point-sprites-absolute-size --point-sprites-size=1 --point-sprites=gaussian --blending=stochastic --camera-position=-3.6,0.5,4.2 SKIP_GLES) # Test instancing with spherical harmonics

  # Needs https://gitlab.kitware.com/vtk/vtk/-/merge_requests/12489
  if(VTK_VERSION VERSION_GREATER_EQUAL 9.5.20251001)
    f3d_test(NAME TestDefaultConfigFileSPZ DATA hornedlizard_small_d3.spz CONFIG config_build LONG_TIMEOUT UI SKIP_GLES)
  endif()
  f3d_test(NAME TestThumbnailConfigFileSPZ DATA hornedlizard_small_d3.spz CONFIG thumbnail_build LONG_TIMEOUT SKIP_GLES)
  f3d_test(NAME TestSPZVersion3 DATA bonsai.spz ARGS --coloring-mode=direct --up=-Y --point-sprites-absolute-size --point-sprites-size=1 --point-sprites=gaussian --blending=sort --camera-position=-2.6,0.5,-3.2 SKIP_GLES)
  f3d_test(NAME TestInvalidSPZTruncated DATA invalid_spz_gzip_truncated.spz ARGS -o --coloring-mode=direct --verbose REGEXP "Invalid GZIP file" NO_BASELINE)
  f3d_test(NAME TestInvalidSPZMagic DATA invalid_spz_magic.spz ARGS -o --coloring-mode=direct --verbose REGEXP "Incompatible SPZ header" NO_BASELINE)
  f3d_test(NAME TestInvalidSPZVersion DATA invalid_spz_version.spz ARGS -o --coloring-mode=direct --verbose REGEXP "Incompatible SPZ version. Only 2 and 3 are supported" NO_BASELINE)

  if(F3D_MODULE_WEBP)
    f3d_test(NAME TestSOGGaussian DATA tiny.sog ARGS --coloring-mode=direct --point-sprites-absolute-size --point-sprites-size=1 --point-sprites=gaussian --blending=sort SKIP_GLES)
    f3d_test(NAME TestSOGSH DATA tiny_sh.sog ARGS --coloring-mode=direct --point-sprites-absolute-size --point-sprites-size=1 --point-sprites=gaussian --blending=sort SKIP_GLES)
    if(VTK_VERSION VERSION_GREATER_EQUAL 9.5.20251001)
      f3d_test(NAME TestDefaultConfigFileSOG DATA tiny_sh.sog CONFIG config_build LONG_TIMEOUT UI SKIP_GLES)
    endif()
    f3d_test(NAME TestThumbnailConfigFileSOG DATA tiny_sh.sog CONFIG thumbnail_build LONG_TIMEOUT SKIP_GLES)
  endif()
endif()
