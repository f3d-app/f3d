## Interaction Tests

f3d_test(NAME TestInteractionPostFX DATA cow.vtp INTERACTION LONG_TIMEOUT) #PQAAAAT
f3d_test(NAME TestInteractionTimer DATA cow.vtp NO_BASELINE INTERACTION UI LONG_TIMEOUT) #Z
f3d_test(NAME TestInteractionTrackball DATA cow.vtp ARGS --interaction-style=trackball INTERACTION LONG_TIMEOUT) #Mouse movements;
f3d_test(NAME TestInteractionTrackballBind DATA cow.vtp INTERACTION LONG_TIMEOUT) #K#Mouse movements;
f3d_test(NAME TestInteractionCycleModeToScivis DATA dragon.vtu INTERACTION) #S
f3d_test(NAME TestInteractionCycleModeToDirect DATA dragon.vtu INTERACTION) #SS
f3d_test(NAME TestInteractionCycleModeBackToMaterial DATA dragon.vtu INTERACTION) #SSS
f3d_test(NAME TestInteractionCycleCompX DATA dragon.vtu INTERACTION) #S SHIFT+Y
f3d_test(NAME TestInteractionCycleCompBackToMag DATA dragon.vtu INTERACTION) #S SHIFT+Y SHIFT+Y SHIFT+Y SHIFT+Y
f3d_test(NAME TestInteractionCycleCompNoArray DATA suzanne.stl INTERACTION) #S SHIFT+Y
f3d_test(NAME TestInteractionCycleArrays DATA dragon.vtu INTERACTION) #SY
f3d_test(NAME TestInteractionCycleArraysPointsField DATA waveletArrays.vti ARGS --coloring-field=points INTERACTION) #SY
f3d_test(NAME TestInteractionCycleArraysCellsField DATA waveletArrays.vti ARGS --coloring-field=cells INTERACTION) #SY
f3d_test(NAME TestInteractionCycleArraysSameName DATA waveletSameName.vti INTERACTION) #SYYY
f3d_test(NAME TestInteractionCycleBlending DATA suzanne.ply ARGS --opacity=0.8 INTERACTION LONG_TIMEOUT SKIP_GLES) #PPPPP # Cycle to ddp
f3d_test(NAME TestInteractionVolumeCycle DATA waveletArrays.vti ARGS INTERACTION) #VSS
f3d_test(NAME TestInteractionVolumeAfterColoring DATA waveletArrays.vti ARGS INTERACTION) #SYV
f3d_test(NAME TestInteractionCorrectCameraForVolumeSwitch ARGS --no-config -v DATA dragon.vtu INTERACTION UI) #v
f3d_test(NAME TestInteractionMultiFileVolume DATA multi ARGS -b --multi-file-mode=all INTERACTION LONG_TIMEOUT) #SYV
f3d_test(NAME TestInteractionPointCloud DATA pointsCloud.vtp ARGS --point-sprites-size=20 INTERACTION) #O
f3d_test(NAME TestInteractionDirectory DATA mb INTERACTION ARGS --coloring-mode=scivis) #Down;Down;Down;Up;F5;
f3d_test(NAME TestInteractionDirectoryLoop DATA mb/recursive INTERACTION ARGS --coloring-mode=scivis --filename UI) #Up;Up;Up;Up;Up;
f3d_test(NAME TestInteractionDirectoryEmpty DATA mb INTERACTION NO_DATA_FORCE_RENDER UI) #Down;Down;Down;
f3d_test(NAME TestInteractionDirectoryEmptyVerbose DATA mb ARGS --verbose NO_BASELINE INTERACTION REGEXP "is of an unknown format") #Down;Down;Down;HMCSY
f3d_test(NAME TestInteractionCycleScalarsCompCheck DATA dragon.vtu ARGS -b --coloring-component=2 INTERACTION) #S
f3d_test(NAME TestInteractionTAA DATA suzanne.ply ARGS --anti-aliasing=taa INTERACTION) #Render;Render...
f3d_test(NAME TestInteractionSSAOTAA DATA suzanne.ply ARGS --anti-aliasing=taa -q INTERACTION) #Render;Render...
f3d_test(NAME TestInteractionTAAMiddleClick DATA suzanne.ply ARGS --anti-aliasing=taa INTERACTION) #Render;Render...;MiddleClick;Render;Render...
f3d_test(NAME TestInteractionTextureCheckerBoardTAA DATA WaterBottle.glb ARGS --checkerboard --anti-aliasing=taa INTERACTION) #Render;Render...

if (VTK_VERSION VERSION_GREATER_EQUAL 9.7.20261213)
  f3d_test(NAME TestInteractionTAANormalGlyphs DATA suzanne.ply ARGS --normal-glyphs --anti-aliasing=taa INTERACTION) #Render;Render...
endif()

f3d_test(NAME TestInteractionTAAResetEdges DATA suzanne.ply ARGS --anti-aliasing=taa INTERACTION SKIP_GLES) # Edge rendering is different on GLES #Render;Render...;E;Render;Render...
f3d_test(NAME TestInteractionTAAResetLightIntensity DATA suzanne.ply ARGS --anti-aliasing=taa INTERACTION) #Render;Render...;L;L;L;L;L;Render;Render...
f3d_test(NAME TestInteractionTAASkinning DATA RiggedFigure.glb ARGS --anti-aliasing=taa INTERACTION) #Render;Render...
f3d_test(NAME TestInteractionTAAFinalShader DATA cow.vtp ARGS --final-shader-file=outline -Dshader.thickness=1 -Dshader.depthThreshold=0.01 -Dshader.grazingDepthThresholdScale=10 -Dshader.normalThreshold=5 -Dshader.outlineColor=0,1,0,1 --anti-aliasing=taa INTERACTION) #Render;Render...
f3d_test(NAME TestInteractionCycleVerbose DATA dragon.vtu ARGS --verbose -s NO_BASELINE INTERACTION REGEXP "Material") #SSSSYC
f3d_test(NAME TestInteractionCycleVerboseLevelsUsingBinding DATA dragon.vtu ARGS --verbose=info NO_BASELINE INTERACTION REGEXP "Verbose level changed to: Debug") #Shift+V;Shift+V;Shift+V;Shift+V;Shift+V
f3d_test(NAME TestInteractionVerboseLevelPreservedOnReload DATA dragon.vtu NO_BASELINE INTERACTION REGEXP "Material") #Shift+V;Shift+V;Shift+V;Shift+V;F5
f3d_test(NAME TestInteractionLightIntensity DATA dragon.vtu INTERACTION) # Shift + L * 50; L * 5
f3d_test(NAME TestInteractionMultiFileColoring DATA mb/recursive ARGS -b --multi-file-mode=all INTERACTION) #SYY
f3d_test(NAME TestInteractionOpacity DATA dragon.vtu INTERACTION) # Shift+P * 21; Ctrl+P * 5
f3d_test(NAME TestInteractionReload DATA dragon.vtu ARGS -e INTERACTION) #F5;
f3d_test(NAME TestInteractionLoadParentDirectory DATA multi/dragon.vtu ARGS --filename INTERACTION UI) #CTRL+SHIFT+R;
f3d_test(NAME TestInteractionEmptyLoadParentDirectory INTERACTION NO_BASELINE REGEXP "No files loaded, no rendering performed") #CTRL+SHIFT+R;
f3d_test(NAME TestInteractionMultiFileLoadParentDirectory DATA mb/mb_0_0.vtu ARGS --multi-file-mode=all --filename INTERACTION UI) #CTRL+SHIFT+R;
f3d_test(NAME TestInteractionInvertZoom DATA suzanne.ply ARGS --invert-zoom INTERACTION)
f3d_test(NAME TestInteractionSimpleExit DATA cow.vtp REGEXP "Interactor has been stopped" INTERACTION NO_BASELINE) #CTRL+Q
f3d_test(NAME TestInteractionNotifications DATA cow.vtp ARGS --notifications INTERACTION UI) #E;
f3d_test(NAME TestInteractionNotificationsUpdate DATA cow.vtp ARGS --notifications INTERACTION UI) #E;E;Up;Up
f3d_test(NAME TestInteractionNotificationsBindings DATA cow.vtp ARGS --notifications -Dui.notifications.show_bindings=ON INTERACTION UI) #E;
f3d_test(NAME TestInteractionNotificationsBindingsModifier DATA cow.vtp ARGS --notifications -Dui.notifications.show_bindings=ON RESOLUTION 400,300 INTERACTION UI) #SHIFT+L;
f3d_test(NAME TestInteractionSelectLog DATA f3d.glb SCRIPT INTERACTION UI THRESHOLD 0.06) #Esc;Select text
f3d_test(NAME TestInteractionHoverCopyLog DATA f3d.glb INTERACTION UI) #Mouse move to copy log button
f3d_test(NAME TestInteractionHoverCopyLogDPI DATA f3d.glb ARGS --dpi-aware DPI_SCALE 1.5 INTERACTION UI) #Mouse move to copy log button
f3d_test(NAME TestInteractionClickCopyLog DATA f3d.glb ARGS -Dfoo INTERACTION UI) #Mouse move to copy log button;Click # -Dfoo is used to add a random log line to copy

# TAA requires instancing mapper for point sprites
# https://gitlab.kitware.com/vtk/vtk/-/merge_requests/12634
if (VTK_VERSION VERSION_GREATER_EQUAL 9.5.20251120)
  f3d_test(NAME TestInteractionTAAResetSprites DATA suzanne.ply ARGS --anti-aliasing=taa --blending=stochastic INTERACTION) #Render;Render...;O;Render;Render...
endif()

# OSMesa and EGL do not support clipboard operations, so we skip the copy-paste test for these backends.
if (F3D_MODULE_CLIP AND NOT F3D_TESTING_FORCE_RENDERING_BACKEND MATCHES "osmesa|egl")
  f3d_test(NAME TestInteractionCopyPaste DATA f3d.glb SCRIPT INTERACTION UI THRESHOLD 0.06) #Esc;Select text;CTRL+C;CTRL+V in input;Enter
endif()

# Test reflection strength change to validate shader recompilation
f3d_test(NAME TestInteractionGridReflectionChanged DATA suzanne.ply ARGS -g INTERACTION UI) #Escape;"set render.grid.reflection=0.8";Escape

# Test shadow change to validate shader recompilation
# Needs https://gitlab.kitware.com/vtk/vtk/-/merge_requests/13818
if(VTK_VERSION VERSION_GREATER_EQUAL 9.7.20261016)
  f3d_test(NAME TestInteractionShadowsChanged DATA suzanne.ply ARGS -g --verbose INTERACTION UI) #Escape;"toggle render.shadows.enable";Escape
endif()

# Needs https://gitlab.kitware.com/vtk/vtk/-/merge_requests/12987
if(VTK_VERSION VERSION_GREATER_EQUAL 9.6.20260306)
  f3d_test(NAME TestInteractionNotificationsAndSceneHierarchy DATA vtk-dasm-test.glb ARGS --notifications INTERACTION UI) #H;E
endif()

# Needs https://gitlab.kitware.com/vtk/vtk/-/merge_requests/12489
if(VTK_VERSION VERSION_GREATER_EQUAL 9.5.20251001)
  f3d_test(NAME TestInteractionActors DATA cow.vtp INTERACTION UI) #EXGMN
endif()

f3d_test(NAME TestInteractionPointCloudTAA DATA pointsCloud.vtp ARGS --anti-aliasing=taa -o --point-sprites-size=20 INTERACTION) #Render;Render...

# Random values are different on GLES so the result is different, but still converges
# It's not a bug but we should find a solution to have the exact same result
f3d_test(NAME TestInteractionStochasticTAA DATA alpha.glb ARGS --anti-aliasing=taa --blending=stochastic INTERACTION SKIP_GLES) #Render;Render...
f3d_test(NAME TestInteractionGaussianStochasticTAA DATA small.splat ARGS --coloring-mode=direct --point-sprites=gaussian --point-sprites-absolute-size --point-sprites-size=1 --blending=stochastic --srgb-blending --anti-aliasing=taa --camera-position=-1.65,-0.06,1.96 --camera-focal-point=-1.65,1.24,1.96 --camera-view-up=0.9954,0,0.0955 INTERACTION LONG_TIMEOUT SKIP_GLES) #Render;Render...
f3d_test(NAME TestInteractionAndCLIBlending ARGS --blending DATA suzanne.stl alpha.glb INTERACTION SKIP_GLES) #PP;Down

f3d_test(NAME TestInteractionConfigFileAndCommand DATA multi ARGS -o CONFIG ${F3D_SOURCE_DIR}/testing/configs/complex.json INTERACTION UI LONG_TIMEOUT) #OX;Down;N;Down;Down;Down

# Axes grid actor not working with GLES
if(VTK_VERSION VERSION_GREATER_EQUAL 9.6.20260612)
  f3d_test(NAME TestInteractionAxesGridToggle INTERACTION DATA suzanne.ply THRESHOLD 0.08 SKIP_GLES) #Shift+x
  f3d_test(NAME TestInteractionAxesGridFileSwitch INTERACTION DATA backface.vtp cow.vtp ARGS --axes-grid THRESHOLD 0.08 SKIP_GLES) #Down
endif()

if (F3D_MODULE_TINYFILEDIALOGS)
  f3d_test(NAME TestInteractionFileOpen INTERACTION NO_BASELINE ENV CTEST_OPEN_DIALOG_FILE=${F3D_SOURCE_DIR}/testing/data/cow.vtp)
endif ()

if(F3D_MODULE_DMON)
  f3d_test(NAME TestInteractionVerboseWatchUnwatch ARGS --watch --verbose DATA cow.vtp multi/dragon.vtu NO_BASELINE INTERACTION REGEXP "Stopped watching") #Down
endif()

## Config
f3d_test(NAME TestInteractionConfigFileMulti DATA multi CONFIG ${F3D_SOURCE_DIR}/testing/configs/complex.json INTERACTION UI) #SY;Down;XG;Down;N;Down;Down

# Needs https://gitlab.kitware.com/vtk/vtk/-/merge_requests/12489
if(VTK_VERSION VERSION_GREATER_EQUAL 9.5.20251001)
  f3d_test(NAME TestInteractionConfigFileNoColorBar DATA multi CONFIG ${F3D_SOURCE_DIR}/testing/configs/complex.json INTERACTION UI) #Down;Down;Up
  f3d_test(NAME TestInteractionConfigFileBindings DATA dragon.vtu CONFIG ${F3D_SOURCE_DIR}/testing/configs/bindings.json INTERACTION UI) #Ctrl+Shift+O;Ctrl+O;Shift+O;O;3
  f3d_test(NAME TestInteractionConfigFileImperative DATA dragon.vtu suzanne.stl ARGS --edges CONFIG ${F3D_SOURCE_DIR}/testing/configs/imperative.json INTERACTION UI) #E;Down
  f3d_test(NAME TestInteractionConfigFileImperativeNoData CONFIG ${F3D_SOURCE_DIR}/testing/configs/imperative.json INTERACTION NO_DATA_FORCE_RENDER UI) #X;F5
  f3d_test(NAME TestInteractionConfigFileOptional DATA zombie.mdl f3d.glb CONFIG ${F3D_SOURCE_DIR}/testing/configs/complex.json INTERACTION UI) #Down
endif()

## 2D Mode
f3d_test(NAME TestInteraction2DPan DATA cow.vtp ARGS --interaction-style=2d INTERACTION) #LeftMouse;MouseMovements
f3d_test(NAME TestInteraction2DZoom DATA cow.vtp ARGS --interaction-style=2d INTERACTION) #RightMouse;MouseMovements
f3d_test(NAME TestInteraction2DCycle DATA cow.vtp INTERACTION) #K;K;LeftMouse;MouseMovements

## Rotate only mode
f3d_test(NAME TestInteractionRotateOnly DATA cow.vtp ARGS --interaction-style=rotate_only INTERACTION) #LeftMouse;Left and Up MouseMovements
f3d_test(NAME TestInteractionRotateOnlyBind DATA cow.vtp INTERACTION) #K;K;K;LeftMouse;Right MouseMovements

## Camera
f3d_test(NAME TestInteractionResetCamera DATA dragon.vtu INTERACTION LONG_TIMEOUT) #MouseMovements;Return;
f3d_test(NAME TestInteractionResetCameraWithCameraIndex DATA CameraAnimated.glb ARGS --camera-index=0 INTERACTION) #MouseMovements;Return;
f3d_test(NAME TestInteractionCameraUpdate DATA dragon.vtu INTERACTION) #MouseWheel;MouseWheel;MouseWheel;S
f3d_test(NAME TestInteractionFocalPointPickingDefault DATA dragon.vtu INTERACTION LONG_TIMEOUT)
f3d_test(NAME TestInteractionFocalPointPickingShift DATA dragon.vtu INTERACTION LONG_TIMEOUT)
f3d_test(NAME TestInteractionFocalPointPickingPoints DATA pointsCloud.vtp INTERACTION THRESHOLD 0.05) # Threshold needed because sometime a point does not appear

# Needs https://gitlab.kitware.com/vtk/vtk/-/merge_requests/12489
if(VTK_VERSION VERSION_GREATER_EQUAL 9.5.20251001)
  f3d_test(NAME TestInteractionDragRotateVertical DATA offset-flat-box.glb ARGS -g -x --up=y INTERACTION UI) # Drag down, should look straight down and avoid gimbal lock
endif()

f3d_test(NAME TestInteractionVerticalDragRotate DATA dragon.vtu ARGS --up=y INTERACTION LONG_TIMEOUT) # 7 (top-view); left click and drag
f3d_test(NAME TestInteractionInitUpVectorOption DATA dragon.vtu ARGS --up=-Y INTERACTION LONG_TIMEOUT) #Small drag left, camera should maintain orientation
f3d_test(NAME TestInteractionDynamicUpDirection DATA dragon.vtu INTERACTION) # Ctrl+Z
f3d_test(NAME TestInteractionCameraHotkeys DATA cow.vtp INTERACTION)
f3d_test(NAME TestInteractionZoomToMouse DATA cow.vtp INTERACTION)
f3d_test(NAME TestInteractionOrthographicProjection DATA cow.vtp INTERACTION) #5;5
f3d_test(NAME TestInteractionZoomToggleOrthographicProjection DATA cow.vtp INTERACTION) #MouseWheel;5;Mousewheelx6;5
f3d_test(NAME TestInteractionRotateCameraMinus90 DATA f3d.glb INTERACTION)
f3d_test(NAME TestInteractionRotateCamera90 DATA f3d.glb INTERACTION)
f3d_test(NAME TestInteractionRollCameraRotation DATA f3d.glb ARGS -g INTERACTION) #1;4;LeftMouse;MouseMovements
f3d_test(NAME TestInteractionElevationCameraRotation DATA f3d.glb ARGS -g INTERACTION THRESHOLD 0.08) #8;8;2 # Threshold is needed because camera seems to move slightly differently sometimes
f3d_test(NAME TestInteractionPanWithShift DATA f3d.glb INTERACTION) #Shift;LeftMouse;MouseMovements

# Test camera preserving/resetting when switching files in interaction mode
f3d_test(NAME TestInteractionSwitchFileNoCameraKeeping DATA cow.vtp cowlow.vtp INTERACTION)
f3d_test(NAME TestInteractionSwitchFilePrevCameraKeeping DATA cow.vtp cowlow.vtp INTERACTION)
f3d_test(NAME TestInteractionSwitchFileNextCameraKeeping DATA cow.vtp cowlow.vtp INTERACTION)

## Progress
f3d_test(NAME TestProgress DATA cow.vtp ARGS --loading-progress NO_BASELINE)
f3d_test(NAME TestProgressScene DATA WaterBottle.glb ARGS --loading-progress NO_BASELINE)
f3d_test(NAME TestInteractionProgressReload DATA cow.vtp ARGS --loading-progress NO_BASELINE INTERACTION) #Up;Up;Up;Up

## Animation
f3d_test(NAME TestInteractionAnimationNotStopped DATA InterpolationTest.glb NO_BASELINE INTERACTION) #Space;
f3d_test(NAME TestInteractionAnimationCycleAnimation DATA InterpolationTest.glb INTERACTION) #WWWWWWWWWWWW;Space;Space;
f3d_test(NAME TestInteractionCycleAnimationNoAnimation DATA cow.vtp INTERACTION NO_BASELINE) #W
f3d_test(NAME TestInteractionCycleAnimationOneAnimation DATA f3d.glb ARGS --verbose INTERACTION NO_BASELINE REGEXP "Current animation is: No animation") #W
f3d_test(NAME TestInteractionAnimationCycleAnimationSingle DATA soldier_animations.mdl INTERACTION) #WWWWWWWWWWWW;Space;Space;

# Test interactive animation and speed factor
f3d_test(NAME TestInteractionAnimation DATA f3d.glb ARGS --animation-progress INTERACTION UI) #Space;Wait;Space;
f3d_test(NAME TestInteractionAnimationFast DATA f3d.glb ARGS --animation-progress --animation-speed-factor=1.5 INTERACTION UI) #Space;Wait;Space;
f3d_test(NAME TestInteractionAnimationSlow DATA f3d.glb ARGS --animation-progress --animation-speed-factor=0.5 INTERACTION UI) #Space;Wait;Space;
f3d_test(NAME TestInteractionAnimationFrameRate DATA f3d.glb ARGS --animation-progress --frame-rate=1 INTERACTION UI) #Space;Wait;Space;
f3d_test(NAME TestInteractionAnimationCameraMovement DATA CameraAnimated.glb ARGS --camera-index=0 --animation-progress INTERACTION UI) #Space;MouseMovement;Space;
f3d_test(NAME TestInteractionAnimationInvert DATA f3d.glb ARGS --animation-speed-factor=-1 --animation-progress INTERACTION UI) #Space;Wait;Space;
f3d_test(NAME TestInteractionAnimationBackward DATA f3d.glb ARGS --animation-progress INTERACTION UI) #Ctrl+Shift+Space;Wait
f3d_test(NAME TestInteractionCLIAnimationBackward DATA f3d.glb ARGS --animation-mode=backward --animation-autoplay --animation-progress INTERACTION UI) #Wait
f3d_test(NAME TestInteractionAnimationPingPong DATA f3d.glb ARGS --animation-progress --animation-speed-factor=4 INTERACTION UI) #Ctrl+Space;Wait
f3d_test(NAME TestInteractionCLIAnimationPingPong DATA f3d.glb ARGS --animation-mode=ping_pong --animation-autoplay --animation-progress --animation-speed-factor=4 INTERACTION UI) #Wait
f3d_test(NAME TestInteractionAnimationNumberOfLoops DATA soldier_animations.mdl ARGS --animation-number-of-loops=1 --animation-autoplay --animation-progress --animation-speed-factor=2 --animation-indices=1 INTERACTION UI) #Wait

f3d_test(NAME TestInteractionAnimationProgressBarJumpToKeyFrame DATA soldier_animations.mdl ARGS --animation-indices=2 --animation-progress=advanced INTERACTION UI) #Left click on a key frame marker
f3d_test(NAME TestInteractionAnimationProgressBarJumpToTime DATA soldier_animations.mdl ARGS --animation-indices=2 --animation-progress=advanced INTERACTION UI) #Left click between key frame markers
f3d_test(NAME TestInteractionAnimationProgressBarHover DATA soldier_animations.mdl ARGS --animation-indices=2 --animation-progress=advanced INTERACTION UI) #Hover mouse over the progress bar
f3d_test(NAME TestInteractionAnimationProgressBarHoverLeave DATA soldier_animations.mdl ARGS --animation-indices=2 --animation-progress=advanced INTERACTION UI) #Hover then leave the window, the tooltip must disappear
f3d_test(NAME TestInteractionAnimationProgressBarNotifications DATA soldier_animations.mdl ARGS --animation-indices=2 --notifications --animation-progress=advanced INTERACTION UI) #Space twice then hover the first key frame
if(VTK_VERSION VERSION_GREATER_EQUAL 9.5.20251001)
  f3d_test(NAME TestInteractionAnimationProgressBarSnapClick DATA f3d.glb ARGS --animation-progress=advanced INTERACTION UI) #Left click 1.2px from a key frame marker, within 1/4 of the 6.1px key frame spacing, must land on the key frame
  f3d_test(NAME TestInteractionAnimationProgressBarSnapRelative DATA f3d.glb ARGS --animation-progress=advanced INTERACTION UI) #Left click 1.8px from a key frame marker, farther than 1/4 of the 6.1px key frame spacing, must not snap
  f3d_test(NAME TestInteractionAnimationProgressBarAxis DATA soldier_animations.mdl ARGS --animation-indices=2 -x --animation-progress=advanced INTERACTION UI) #Hover the last key frame
endif()

## Cheatsheet
f3d_test(NAME TestInteractionCheatsheetWhiteBG DATA cow.vtp ARGS --background-color=1,1,1 INTERACTION UI) #F1
f3d_test(NAME TestInteractionCheatsheetBlackBG DATA cow.vtp ARGS --background-color=0,0,0 INTERACTION UI) #F1
f3d_test(NAME TestInteractionCheatsheetScalars DATA dragon.vtu ARGS --coloring-mode=direct INTERACTION UI LONG_TIMEOUT) #F1;SSS
f3d_test(NAME TestInteractionCheatsheetScalarsNoArray DATA dragon.vtu ARGS --coloring-mode=scivis INTERACTION UI RESOLUTION 500,300) #F1
f3d_test(NAME TestInteractionCheatsheetAnimationName DATA InterpolationTest.glb ARGS --animation-indices=6 INTERACTION UI) #F1;WWW
f3d_test(NAME TestInteractionCheatsheetConfigFile DATA dragon.vtu CONFIG ${F3D_SOURCE_DIR}/testing/configs/bindings.json INTERACTION UI) #F1;ScrollDown
f3d_test(NAME TestInteractionCheatsheetMultiModifierBinding DATA dragon.vtu RESOLUTION 1200,300 CONFIG ${F3D_SOURCE_DIR}/testing/configs/bindings.json INTERACTION UI) #F1;ScrollDown
f3d_test(NAME TestInteractionCheatsheetCycle DATA cow.vtp RESOLUTION 800,300 INTERACTION UI LONG_TIMEOUT SKIP_GLES) #F1;AAPO

# Clip interaction is visible in the bottom part of the cheatsheet
if(F3D_MODULE_CLIP)
  f3d_test(NAME TestInteractionCheatsheetOpacity DATA cow.vtp INTERACTION UI ARGS --opacity=0.5 RESOLUTION 300,700) #F1;ScrollDown
  f3d_test(NAME TestInteractionNoModelScrollWheel RESOLUTION 1000,600 NO_DATA_FORCE_RENDER LONG_TIMEOUT INTERACTION UI) #F1;ScrollDown

  # This test depends on the width of the cheatsheet, making it pretty unstable when changing names
  f3d_test(NAME TestInteractionNoModelScrollBar RESOLUTION 1000,600 NO_DATA_FORCE_RENDER LONG_TIMEOUT INTERACTION UI) #F1;GrabScrollbarToBottom
endif()

# Needs https://gitlab.kitware.com/vtk/vtk/-/merge_requests/12489
if(VTK_VERSION VERSION_GREATER_EQUAL 9.5.20251001)
  f3d_test(NAME TestInteractionCheatsheetNoFile INTERACTION UI NO_DATA_FORCE_RENDER) #F1;XM
endif()

if(F3D_MODULE_RAYTRACING)
  f3d_test(NAME TestInteractionCheatsheetCentered DATA cow.vtp RESOLUTION 500,1500 INTERACTION UI LONG_TIMEOUT) #F1
endif()

## Scene Hierarchy
# Needs https://gitlab.kitware.com/vtk/vtk/-/merge_requests/12987
if(VTK_VERSION VERSION_GREATER_EQUAL 9.6.20260306)
  f3d_test(NAME TestInteractionSceneHierarchy DATA BoxAnimated.gltf INTERACTION UI) #H;Resize widget;Click checkbox
  f3d_test(NAME TestInteractionSceneHierarchyManyClick DATA cow.vtp INTERACTION UI) #H;Click checkbox;Click checkbox;Click checkbox
  f3d_test(NAME TestInteractionSceneHierarchyVolume DATA tensors.vti ARGS -s INTERACTION UI) #H;V;Click checkbox
  f3d_test(NAME TestInteractionSceneHierarchyAndCheatsheet DATA cow.vtp RESOLUTION 1200,200 INTERACTION UI) #H;F1
  f3d_test(NAME TestInteractionSceneHierarchyCollapsed DATA vtk-dasm-test.glb INTERACTION UI) #H;Resize widget;Click checkbox
  f3d_test(NAME TestInteractionSceneHierarchyScroll DATA vtk-dasm-test.glb INTERACTION UI) #H;Scroll to bottom
  f3d_test(NAME TestInteractionSceneHierarchyResizeLeft DATA vtk-dasm-test.glb INTERACTION UI) #H;Resize widget from left border multiple times
endif()

## Console
f3d_test(NAME TestInteractionConsoleOpen DATA f3d.glb INTERACTION UI) #Escape
f3d_test(NAME TestInteractionConsoleOpenExit DATA f3d.glb REGEXP "Interactor has been stopped" INTERACTION NO_BASELINE UI) #Escape;exit;Return
f3d_test(NAME TestInteractionConsoleOpenWarningKeyboard DATA f3d.glb ARGS --position=0 INTERACTION UI) #Escape
f3d_test(NAME TestInteractionConsoleOpenWarningClick DATA f3d.glb ARGS --position=0 INTERACTION UI) #Click badge
f3d_test(NAME TestInteractionConsoleToggleGrid DATA f3d.glb INTERACTION UI) #Escape;toggle render.grid.enable;Return;Escape
f3d_test(NAME TestInteractionConsoleInvalidCommand DATA f3d.glb INTERACTION UI) #Escape;foo;Return
f3d_test(NAME TestInteractionConsoleInvalidOption DATA f3d.glb INTERACTION UI) #Escape;toggle foo;Return
f3d_test(NAME TestInteractionConsoleClear DATA dragon.vtu INTERACTION UI) #Escape;e;Escape;printt;BackSpace;_scee;Left;n;Right;_info;Return;clear;Return
f3d_test(NAME TestInteractionConsoleTypingSceneInfo RESOLUTION 400,300 DATA f3d.glb INTERACTION UI) #Escape;e;Escape;printt;BackSpace;_scee;Left;Right;_info;Return
f3d_test(NAME TestInteractionConsoleReload DATA f3d.glb INTERACTION UI) #Escape;reload_current_file_group;Return
f3d_test(NAME TestInteractionConsoleLoadNext DATA f3d.glb cow.vtp INTERACTION UI) #Escape;load_next_file_group;Return
f3d_test(NAME TestInteractionConsoleRender ARGS -s --coloring-field=cells DATA waveletMaterial.vti INTERACTION UI) #Escape;toggle_volume_rendering;Return
f3d_test(NAME TestInteractionConsoleCamera DATA f3d.glb INTERACTION UI) #Escape;set_camera top;Return
f3d_test(NAME TestInteractionConsoleScrollbar DATA f3d.glb INTERACTION UI) #Escape;a;Enter;Grab scrollbar
f3d_test(NAME TestInteractionConsoleEmptyCommand DATA f3d.glb INTERACTION UI) #Escape;Enter
f3d_test(NAME TestInteractionConsoleOverCheatSheet DATA f3d.glb INTERACTION UI) #h;Escape;Enter
f3d_test(NAME TestInteractionConsoleAutoComplete DATA BoxAnimated.gltf INTERACTION UI) #Escape;Tab;to;Tab;Tab;_a;Tab;Enter
f3d_test(NAME TestInteractionConsoleAutoCompleteNoMatch DATA BoxAnimated.gltf INTERACTION UI) #Escape;zz;Tab
f3d_test(NAME TestInteractionConsoleAutoCompleteCandidates DATA BoxAnimated.gltf INTERACTION UI) #Escape;Tab;to;Tab
f3d_test(NAME TestInteractionConsoleAutoCompleteHide DATA BoxAnimated.gltf INTERACTION UI) #Escape;Tab;to;Tab;Esc;Esc;Esc
f3d_test(NAME TestInteractionConsoleAutoCompleteToggleOptions DATA cow.vtp INTERACTION UI) #Escape;to;Tab;space;r;Tab;s;Tab;o;Tab;Enter
f3d_test(NAME TestInteractionConsoleAutoCompleteSetOptions ARGS --point-sprites=gaussian DATA cow.vtp INTERACTION UI RESOLUTION 400,300) #Escape;se;Tab;space;m;Tab;p;Tab;t;Tab;Tab;s;p;Tab;Enter
f3d_test(NAME TestInteractionConsoleAutoCompleteSetDisplayCompl DATA cow.vtp INTERACTION UI RESOLUTION 400,300) #Escape;se;Tab;space;m;Tab;p;Tab;t;Tab;Tab;Tab
f3d_test(NAME TestInteractionConsoleAutoCompleteReaderOptions DATA BoxAnimated.gltf INTERACTION UI) #Escape;set_rea;Tab;Q;Tab;Enter
f3d_test(NAME TestInteractionConsoleAutoCompleteColoring DATA BoxAnimated.gltf ARGS -s INTERACTION UI) #Escape;cy;Tab;;c;Tab;a;Tab;Enter
f3d_test(NAME TestInteractionConsoleAutoCompleteCamera DATA BoxAnimated.gltf INTERACTION UI) #Escape;se;Tab;_c;Tab;i;Tab;Enter
f3d_test(NAME TestInteractionConsoleAutoCompleteHelp DATA BoxAnimated.gltf INTERACTION UI) #Escape;h;Tab;h;Tab;Enter
f3d_test(NAME TestInteractionConsoleAutoCompleteTokenizeError DATA BoxAnimated.gltf INTERACTION UI NO_BASELINE REGEXP "unable to tokenize") #Escape;";Tab;
f3d_test(NAME TestInteractionConsoleAutoCompleteScroll DATA BoxAnimated.gltf INTERACTION UI LONG_TIMEOUT) #Escape;print_options_info;Enter;print_;Tab;
f3d_test(NAME TestInteractionConsoleHistory DATA BoxAnimated.gltf INTERACTION UI) #Escape;ro;Tab;45;Enter;set_c;Tab;top;Enter;Up;Up;Enter;Up;Up;Up;Up;Down;Down;Down;Down
f3d_test(NAME TestInteractionConsoleHistoryEmpty DATA BoxAnimated.gltf INTERACTION UI) #Escape;Up;Down
f3d_test(NAME TestInteractionConsoleHistoryHide DATA BoxAnimated.gltf INTERACTION UI) #Escape;a;Enter;b;Enter;Up;Escape;Escape;Escape;Up

file(COPY "${F3D_SOURCE_DIR}/testing/data/cow.vtp" DESTINATION "${CMAKE_BINARY_DIR}/Testing/data/") # Capital T, to avoid confusion on Windows and in-sources build
# First file (`.d`) doesn't exist and is there to test multi args
f3d_test(NAME TestInteractionConsoleAutoCompleteFilesystem INTERACTION UI) #Escape;ad;Tab;_f;Tab; ;.;Tab;d ..;Tab;T;Tab;i;Tab;d;Tab;Tab;Enter;Esc
if(WIN32 OR APPLE)
  f3d_test(NAME TestInteractionConsoleAutoCompleteDirCaseInsensitiveUppercaseF INTERACTION UI NO_DATA_FORCE_RENDER WORKING_DIR ${F3D_SOURCE_DIR}/testing/data/AutoCompletion) #Escape;add_files F;Tab
  f3d_test(NAME TestInteractionConsoleAutoCompleteDirCaseInsensitiveLowercaseF INTERACTION UI NO_DATA_FORCE_RENDER WORKING_DIR ${F3D_SOURCE_DIR}/testing/data/AutoCompletion) #Escape;add_files f;Tab
else()
  f3d_test(NAME TestInteractionConsoleAutoCompleteDirCaseSensitive INTERACTION UI NO_DATA_FORCE_RENDER WORKING_DIR ${F3D_SOURCE_DIR}/testing/data/AutoCompletion) #Escape;add_files F;Tab
endif()

if(NOT WIN32)
  # Does not work on windows as it uses hard coded slash
  f3d_test(NAME TestInteractionConsoleAutoCompleteFilesystemError INTERACTION UI NO_BASELINE LONG_TIMEOUT REGEXP "File name too long") #Escape;ad;Tab;_f;Tab; ;Tab;300*a/a;Tab;Esc
endif()

f3d_test(NAME TestInteractionMinimalConsoleOpen DATA f3d.glb INTERACTION UI) #Colon
f3d_test(NAME TestInteractionMinimalConsoleEscape DATA f3d.glb INTERACTION UI) #Colon;Escape
f3d_test(NAME TestInteractionMinimalConsoleReturn DATA f3d.glb INTERACTION UI) #Colon;Return
f3d_test(NAME TestInteractionMinimalConsoleValidCommand DATA f3d.glb INTERACTION UI) #Colon;set_camera top;Return
f3d_test(NAME TestInteractionMinimalConsoleInvalidCommand DATA f3d.glb INTERACTION UI) #Colon;foo;Return
f3d_test(NAME TestInteractionMinimalConsoleResize DATA f3d.glb INTERACTION UI) #Colon;foo;Return;Colon
f3d_test(NAME TestInteractionMinimalConsoleBadgeRemains DATA f3d.glb INTERACTION UI) #Colon;foo;Return;Colon;Escape
f3d_test(NAME TestInteractionMinimalConsoleOverCheatSheet DATA f3d.glb INTERACTION UI) #h;:
f3d_test(NAME TestInteractionMinimalConsoleOverCheatSheetAndFilename DATA f3d.glb INTERACTION UI) #h;n;:

## HDRI
f3d_test(NAME TestInteractionHDRIReload DATA suzanne.ply HDRI shanghai_bund_1k.hdr INTERACTION THRESHOLD 0.07) #Up

# Needs https://gitlab.kitware.com/vtk/vtk/-/merge_requests/12489
if(VTK_VERSION VERSION_GREATER_EQUAL 9.5.20251001)
  f3d_test(NAME TestInteractionHDRIMove DATA suzanne.ply HDRI shanghai_bund_1k.hdr INTERACTION THRESHOLD 0.06) #Shift+MouseRight;
  f3d_test(NAME TestInteractionHDRIChange DATA multi HDRI shanghai_bund_1k.hdr CONFIG ${F3D_SOURCE_DIR}/testing/configs/complex.json INTERACTION UI THRESHOLD 0.08) #Up # Threshold needed for IBL change after 9.6
endif()

f3d_test(NAME TestInteractionHDRICache DATA suzanne.ply HDRI shanghai_bund_1k.hdr INTERACTION DEPENDS TestHDRI THRESHOLD 0.07) #FFFFJJJJJJ
f3d_test(NAME TestInteractionHDRIRemoveSkybox DATA suzanne.ply HDRI shanghai_bund_1k.hdr INTERACTION THRESHOLD 0.06) #JJ
f3d_test(NAME TestInteractionHDRIRemoveAmbient DATA suzanne.ply HDRI shanghai_bund_1k.hdr INTERACTION) #F
f3d_test(NAME TestInteractionHDRIRemoveBoth DATA suzanne.ply HDRI shanghai_bund_1k.hdr INTERACTION) #FJJ
f3d_test(NAME TestInteractionHDRICycleBlur DATA suzanne.ply HDRI shanghai_bund_1k.hdr INTERACTION THRESHOLD 0.07) #FJ
f3d_test(NAME TestInteractionHDRILoop DATA suzanne.ply HDRI shanghai_bund_1k.hdr INTERACTION THRESHOLD 0.07) #FJFJJ
f3d_test(NAME TestInteractionHDRIFullFromNone DATA suzanne.ply ARGS --hdri-file=${F3D_SOURCE_DIR}/testing/data/shanghai_bund_1k.hdr LONG_TIMEOUT INTERACTION THRESHOLD 0.07) #FJ

# Needs https://gitlab.kitware.com/vtk/vtk/-/merge_requests/12489
if(VTK_VERSION VERSION_GREATER_EQUAL 9.5.20251001)
  # Interaction HDRI tests
  f3d_test(NAME TestInteractionDropHDRI INTERACTION_CONFIGURE LONG_TIMEOUT UI THRESHOLD 0.05) #X;DropEvent dragon.vtu;DropEvent shanghai.hdr;
  f3d_test(NAME TestInteractionDropHDRIInvert INTERACTION_CONFIGURE LONG_TIMEOUT UI THRESHOLD 0.05) #X;DropEvent shanghai.hdr;DropEvent dragon.vtu;
  f3d_test(NAME TestInteractionDropHDRIMulti INTERACTION_CONFIGURE LONG_TIMEOUT UI  THRESHOLD 0.05) #X;DropEvent dragon.vtu shanghai.hdr;
endif()

if(F3D_MODULE_RAYTRACING)
  f3d_test(NAME TestInteractionHDRIRaytracingRemoveSkybox DATA suzanne.ply HDRI shanghai_bund_1k.hdr ARGS -rd --raytracing-samples=4 INTERACTION) #JJ
  f3d_test(NAME TestInteractionHDRIRaytracingRemoveAmbient DATA suzanne.ply HDRI shanghai_bund_1k.hdr ARGS -rd --raytracing-samples=4 INTERACTION) #F
  f3d_test(NAME TestInteractionHDRIRaytracingRemoveBoth DATA suzanne.ply HDRI shanghai_bund_1k.hdr ARGS -rd --raytracing-samples=4 INTERACTION) #FJJ
  f3d_test(NAME TestInteractionHDRIRaytracingLoop DATA suzanne.ply HDRI shanghai_bund_1k.hdr ARGS -rd --raytracing-samples=4 INTERACTION) #FJFJJ
  f3d_test(NAME TestInteractionHDRIRaytracingFullFromNone DATA suzanne.ply ARGS --hdri-file=${F3D_SOURCE_DIR}/testing/data/shanghai_bund_1k.hdr -rd --raytracing-samples=4 INTERACTION LONG_TIMEOUT) #FJ
endif()

## Drops
f3d_test(NAME TestInteractionEmptyDrop INTERACTION REGEXP "Drop event without any provided files.") #DropEvent Empty;

# Needs https://gitlab.kitware.com/vtk/vtk/-/merge_requests/12489
if(VTK_VERSION VERSION_GREATER_EQUAL 9.5.20251001)
  f3d_test(NAME TestInteractionDropFiles ARGS -n INTERACTION_CONFIGURE UI) #X;DropEvent cow.vtp;DropEvent dragon.vtu suzanne.stl;
  f3d_test(NAME TestInteractionDropSameFiles ARGS -x INTERACTION_CONFIGURE UI) #DropEvent cow.vtp;#DropEvent dragon.vtu;#DropEvent cow.vtp#DropEvent cow.vtp;

  # Test interactive animation and dropping HDRI
  f3d_test(NAME TestInteractionAnimationDropHDRI DATA InterpolationTest.glb ARGS --animation-indices=-1 --animation-progress INTERACTION_CONFIGURE LONG_TIMEOUT THRESHOLD 0.07) #Space;DropEvent shanghai.hdr;Space;
endif()
f3d_test(NAME TestInteractionMultiFileDrop ARGS --multi-file-mode=all -e INTERACTION_CONFIGURE THRESHOLD 0.07) #DropEvent mb_1_0.vtp mb_2_0.vtp

# A proper test for this is not possible because of the double quotes
f3d_test(NAME TestInteractionDropFileWithQuotes ARGS -n INTERACTION REGEXP "\"'`Quotes\"'`.stl does not exist" NO_BASELINE) #X;DropEvent "'`Quotes"'`.stl";

if(WIN32)
  # Needs https://gitlab.kitware.com/vtk/vtk/-/merge_requests/12489
  if(VTK_VERSION VERSION_GREATER_EQUAL 9.5.20251001)
    # Windows specific drop test, using backslashes
    f3d_test(NAME TestInteractionDropFileBackslashes ARGS -n INTERACTION_CONFIGURE) #X;DropEvent path\to\cow.vtp;
  endif()
endif()

# Test modified drops, this test rendering is impacted by https://github.com/f3d-app/f3d/issues/1558
# Empty drop is for coverage
f3d_test(NAME TestInteractionDropHDRIModifiers ARGS --coloring-mode=direct INTERACTION_CONFIGURE LONG_TIMEOUT) #CTRL+DropEvent f3d.tif;SHIFT+DropEvent;SHIFT+DropEvent palermo.tif;SYYYY

if(F3D_MODULE_EXR)
  # Needs https://gitlab.kitware.com/vtk/vtk/-/merge_requests/12489
  if(VTK_VERSION VERSION_GREATER_EQUAL 9.5.20251001)
    f3d_test(NAME TestInteractionDropHDRIExr INTERACTION_CONFIGURE LONG_TIMEOUT) #X;DropEvent small_rural_road.exr;DropEvent dragon.vtu;
  endif()
endif()
