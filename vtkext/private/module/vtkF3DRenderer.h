/**
 * @class   vtkF3DRenderer
 * @brief   A F3D dedicated renderer
 *
 * This renderers all the generic actors added by F3D which includes
 * UI, axis, grid, edges, timer, metadata and cheatsheet.
 * It also handles the different rendering passes, including
 * raytracing, ssao, anti-aliasing, tonemapping.
 */

#ifndef vtkF3DRenderer_h
#define vtkF3DRenderer_h

#include "F3DStyle.h"

#include "vtkF3DFrameCapture.h"
#include "vtkF3DMetaImporter.h"
#include "vtkF3DUIActor.h"

#include <vtkCallbackCommand.h>
#include <vtkLight.h>
#include <vtkOpenGLRenderer.h>
#include <vtkVersion.h>

#include <array>
#include <filesystem>
#include <map>
#include <optional>

namespace fs = std::filesystem;

class vtkCameraOrientationRepresentation;
class vtkCameraOrientationWidget;
class vtkColorTransferFunction;
class vtkCornerAnnotation;
class vtkDiscretizableColorTransferFunction;
class vtkF3DOpenGLGridMapper;
class vtkGridAxesActor3D;
class vtkImageReader2;
class vtkPNGReader;
class vtkOrientationMarkerWidget;
class vtkScalarBarActor;
class vtkSkybox;
class vtkTextActor;
class vtkLightRepresentation;
class vtkLightWidget;

class vtkF3DRenderer : public vtkOpenGLRenderer
{
public:
  static vtkF3DRenderer* New();
  vtkTypeMacro(vtkF3DRenderer, vtkOpenGLRenderer);

  /**
   * Enum listing possible anti aliasing modes.
   */
  enum class AntiAliasingMode : unsigned char
  {
    NONE,
    FXAA,
    SSAA,
    TAA
  };

  /**
   * Enum listing possible blending modes.
   */
  enum class BlendingMode : unsigned char
  {
    NONE,
    DUAL_DEPTH_PEELING,
    SORT,
    SORT_CPU,
    STOCHASTIC
  };

  /**
   * Enum listing possible splat types.
   */
  enum class SplatType : unsigned char
  {
    SPHERE,
    GAUSSIAN,
    CIRCLE,
    STD_DEV,
    BOUND,
    CROSS
  };

  /**
   * Enum listing possible coloring modes.
   */
  enum class ColoringMode : unsigned char
  {
    MATERIAL,
    SCIVIS,
    DIRECT
  };

  /**
   * Enum listing possible data fields modes.
   */
  enum class DataField : unsigned char
  {
    POINTS,
    CELLS,
    ANY
  };

  /**
   * Enum listing possible normal glyph shapes.
   */
  enum class NormalGlyphShape : unsigned char
  {
    ARROW,
    CONE,
    CYLINDER,
    LINE
  };

  /**
   * Enum listing possible rendering modes.
   */
  enum class RenderingMode : unsigned char
  {
    OPENGL,
    OSPRAY,
    ANARI
  };

  ///@{
  /**
   * Set visibility of different actors
   */
  void ShowAxis(bool show);
  void ShowGrid(bool show);
  void ShowAxesGrid(bool show);
  void ShowEdge(const std::optional<bool>& show);
  void ShowTimer(bool show);
  void ShowMetaData(bool show);
  void ShowFilename(bool show);
  void ShowHDRIFilename(bool show);
  void ShowCheatSheet(bool show);
  void ShowConsole(bool show);
  void ShowMinimalConsole(bool show);
  void ShowDropZone(bool show);
  void ShowDropZoneLogo(bool show);
  void ShowHDRISkybox(bool show);
  void ShowArmature(bool show);
  void ShowSceneHierarchy(bool show);
  void ShowNotification(bool show);
  void ShowBindings(bool show);
  ///@}

  using vtkOpenGLRenderer::SetBackground;
  ///@{
  /**
   * Set different actors parameters
   */
  void SetLineWidth(const std::optional<double>& lineWidth);
  void SetPointSize(const std::optional<double>& pointSize);
  void SetFontFile(const std::optional<fs::path>& fontFile);
  void SetFontScale(const double fontScale);
  void SetFontColor(const std::array<double, 3>& color);
  void SetDPIAware(bool enable);
  void SetHDRIFile(const std::optional<fs::path>& hdriFile);
  void SetUseImageBasedLighting(bool use) override;
  void SetBackground(const double* backgroundColor) override;
  void SetLightIntensity(const double intensity);
  void SetFilenameInfo(const std::string& info);
  void SetDropZoneInfo(const std::string& info);
  void SetDropZoneBinds(const std::vector<std::pair<std::string, std::string>>& dropZoneBinds);
  void SetGridAbsolute(bool absolute);
  void SetGridUnitSquare(const std::optional<double>& unitSquare);
  void SetGridSubdivisions(int subdivisions);
  void SetGridScale(double scale);
  void SetGridColor(const std::vector<double>& color);
  void SetGridOpacity(const double strength);
  void SetGridReflection(const double strength);
  void SetGridShadow(const double strength);
  void SetShadows(bool use);
  void SetShadowExponentialConstant(double constant);
  void SetShadowResolution(int resolution);
  void SetAxesColor(const std::vector<double>& colorXAxis, const std::vector<double>& colorYAxis,
    const std::vector<double>& colorZAxis);
  void SetSceneHierarchyMaxWidth(const int width);
  ///@}

  /**
   * Set the backdrop color on the underlying UI Actor
   */
  void SetBackdropColor(const std::array<double, 3>& color);

  /**
   * Set the backdrop opacity
   * Should be called before ShowAxis
   */
  void SetBackdropOpacity(const double backdropOpacity);

  ///@{
  /**
   * Set usages and configurations of different render passes
   */
  void SetRenderingMode(RenderingMode mode);
  void SetAnariLibrary(const std::string& anariLibrary);
  void SetUseRaytracingDenoiser(bool use);
  void SetBlendingMode(BlendingMode mode);
  BlendingMode GetBlendingMode() const;
  void SetUseSSAOPass(bool use);
  void SetAntiAliasingMode(AntiAliasingMode mode);
  AntiAliasingMode GetAntiAliasingMode() const;
  void SetUseToneMappingPass(bool use);
  void SetDisplayDepth(bool use);
  void SetUseBlurBackground(bool use);
  void SetBlurCircleOfConfusionRadius(double radius);
  void SetRaytracingSamples(int samples);
  void SetBackfaceType(const std::optional<std::string>& backfaceType);
  void SetFinalShader(const std::optional<std::string>& finalShader);
  void SetFinalShaderUniforms(const std::map<std::string, std::vector<float>>& uniforms);
  ///@}

  /**
   * Set SetUseOrthographicProjection
   */
  void SetUseOrthographicProjection(const std::optional<bool>& use);

  ///@{
  /**
   * Set/Get InvertZoom
   */
  vtkSetMacro(InvertZoom, bool);
  vtkGetMacro(InvertZoom, bool);
  ///@}

  ///@{
  /**
   * Set/Get SRGBBlending
   */
  void SetSRGBBlending(bool use);
  vtkGetMacro(SRGBBlending, bool);
  ///@}

  /**
   * Set the interaction style from a string.
   * Accepted values: "default", "trackball", "2d", "rotate_only".
   */
  void SetInteractionStyle(const std::string& style);

  /**
   * Reimplemented to configure:
   *  - ActorsProperties
   *  - Timer
   * before actual rendering, only when needed
   */
  void Render() override;

  /**
   * Reimplemented to account for grid actor and xr usage
   */
  void ResetCameraClippingRange() override;

  /**
   * Reset camera clipping range
   */
  void ResetCameraClippingRange(const double bounds[6]) override;

  /**
   * Set properties on each imported actors and also configure the coloring
   * Then update dedicated actors and logics according to the properties of this class:
   *  - HDRI
   *  - MetaData
   *  - Texts
   *  - RenderPasses
   *  - Grid
   */
  void UpdateActors();

  /**
   * Reimplemented to handle light creation when no lights are added
   * return the number of lights in the renderer.
   */
  int UpdateLights() override;

  /**
   * Updates all light representations
   */
  void UpdateLightRepresentations();

  /**
   * Initialize the renderer actors and flags.
   * Should be called after being added to a vtkRenderWindow.
   */
  void Initialize();

  /**
   * Initialize the camera position based on the given up direction, its orbit angle is zero again.
   */
  void InitializeUpDirection(const std::vector<double>& upVec);

  /**
   * Update the camera to the given angle in degrees on its orbit.
   * The camera is turned around its focal point, about the up direction, by the difference with
   * its previous angle. Positive turns it counter-clockwise seen from above.
   */
  void UpdateCameraOrbit(double angle);

  /**
   * Compute bounds of visible props as transformed by given matrix.
   */
  vtkBoundingBox ComputeVisiblePropOrientedBounds(const vtkMatrix4x4*);

  /**
   * Get the OpenGL skybox
   */
  vtkGetObjectMacro(SkyboxActor, vtkSkybox);

  /**
   * Return description about the current rendering status
   * Currently contains information about the camera and the grid if any
   * Returns a multiline string containing the scene description
   */
  std::string GetSceneDescription();

  /**
   * Get up vector
   */
  vtkGetVector3Macro(UpDirection, double);

  /**
   * Set/Get right vector
   */
  vtkGetVector3Macro(RightDirection, double);

  /**
   * Set cache path, only used by the HDRI logic
   */
  void SetCachePath(const std::string& cachePath);

  /**
   * Set whether to use the cache or not.
   */
  void SetUseCache(bool useCache);

  /**
   * Set the roughness on all actors
   */
  void SetRoughness(const std::optional<double>& roughness);

  /**
   * Set the index of refraction of the base layer on all actors
   */
  void SetBaseIOR(const std::optional<double>& baseIOR);

  /**
   * Set the surface color on all actors
   */
  void SetSurfaceColor(const std::optional<std::vector<double>>& color);

  /**
   * Set the emmissive factors on all actors
   */
  void SetEmissiveFactor(const std::optional<std::vector<double>>& factors);

  /**
   * Set the texture transform on all actors
   */
  void SetTexturesTransform(const std::optional<std::vector<double>>& transform);

  /**
   * Set the opacity on all actors
   */
  void SetOpacity(const std::optional<double>& opacity);

  /**
   * Set the metallic on all actors
   */
  void SetMetallic(const std::optional<double>& metallic);

  /**
   * Set the normal scale on all actors
   */
  void SetNormalScale(const std::optional<double>& normalScale);

  /**
   * Set the material capture texture on all actors.
   * This texture includes baked lighting effect,
   * so all other material textures are ignored.
   */
  void SetTextureMatCap(const std::optional<fs::path>& tex);

  /**
   * Set the base color texture on all actors
   */
  void SetTextureBaseColor(const std::optional<fs::path>& tex);

  /**
   * Set the material texture on all actors
   */
  void SetTextureMaterial(const std::optional<fs::path>& tex);

  /**
   * Set the emissive texture on all actors
   */
  void SetTextureEmissive(const std::optional<fs::path>& tex);

  /**
   * Set the normal texture on all actors
   */
  void SetTextureNormal(const std::optional<fs::path>& tex);

  /**
   * Set point sprites type
   */
  void SetPointSpritesType(SplatType type);

  /**
   * Set the point sprites size
   * If absoluteScale is false, the size is scaled by the scene bounding box
   */
  void SetPointSpritesSize(bool absoluteScale, double size);

  /**
   * Set point sprites instancing usage
   */
  void SetPointSpritesUseInstancing(bool useInstancing);

  /**
   * Set the visibility of the scalar bar.
   * It will only be shown when coloring and not shown
   * when using direct scalars rendering.
   */
  void ShowScalarBar(bool show);

  /**
   * Set the visibility of the normal glyphs actor.
   * Normal glyphs actor displays arrows depicting the direction of vertex normals.
   * It will only be shown if raytracing and Point Sprites rendering modes are disabled.
   */
  void SetUseNormalGlyphs(bool use);

  /**
   * Sets the GlyphScaleMultiplier
   */
  void SetNormalGlyphScaleMultiplier(double multiplier);

  /**
   * Sets the color of the normal glyphs
   */
  void SetNormalGlyphColor(const std::array<double, 3>& color);

  /**
   * Sets the shape of the normal glyphs
   */
  void SetNormalGlyphShape(const NormalGlyphShape& shape);

  /**
   * Set the visibility of the point sprites actor.
   * It will only be shown if raytracing and volume are not enabled
   */
  void SetUsePointSprites(bool use);

  /**
   * Set the visibility of the volume actor.
   * It will only be shown if the data is compatible with volume rendering
   * and raytracing is not enabled
   */
  void SetUseVolume(bool use);

  /**
   * Set the use of an inverted opacity function
   * for volume rendering..
   */
  void SetUseInverseOpacityFunction(bool use);

  /**
   * Set the range of the scalar bar
   * Setting an empty vector will use automatic range
   */
  void SetScalarBarRange(const std::optional<std::vector<double>>& range);

  /**
   * Set the colormap to use
   * Setting an empty vector will use default color map
   */
  void SetColormap(const std::vector<double>& colormap);

  /**
   * Set Colormap Discretization
   * Defaults to std::nullopt which is no discretization.
   */
  void SetColormapDiscretization(std::optional<int> discretization);

  /**
   * Set the opacity map to use
   * Setting an empty vector will use default opacity map
   */
  void SetOpacityMap(const std::vector<double>& opacityMap);

  /**
   * Set the meta importer to recover coloring information from
   */
  void SetImporter(vtkF3DMetaImporter* importer);

  /**
   * Get the meta importer
   */
  vtkF3DMetaImporter* GetMetaImporter()
  {
    return this->Importer;
  }

  /**
   * Mark the coloring as dirty for force update
   */
  void ForceUpdateColoring()
  {
    this->ColoringConfigured = false;
  }

  ///@{
  /**
   * Set/Get the coloring mode (MATERIAL, SCIVIS, DIRECT)
   */
  void SetColoring(ColoringMode mode);
  inline ColoringMode GetColoring() const
  {
    return this->Coloring;
  };
  ///@}

  /**
   * Set checkerboard mode
   */
  void SetEnableCheckerBoard(bool enable);

  /**
   * Set unlit mode, ignore all lights in the scene including HDRI
   */
  void SetUnlit(const std::optional<bool>& enable);

  ///@{
  /**
   * Set/Get if using point or cell data coloring (or all)
   */
  void SetDataFieldForColoring(const DataField& dataField);
  inline DataField GetDataFieldForColoring() const
  {
    return this->DataFieldForColoring;
  }
  ///@}

  ///@{
  /**
   * Set/Get the name of the array to use for coloring
   */
  void SetArrayNameForColoring(const std::optional<std::string>& arrayName);
  std::optional<std::string> GetArrayNameForColoring() const;
  ///@}

  ///@{
  /**
   * Set/Get the name of the component to use for coloring
   */
  void SetComponentForColoring(const std::optional<int>& component);
  inline std::optional<int> GetComponentForColoring() const
  {
    return this->ComponentForColoring;
  }
  ///@}

  /**
   * Set the pending up direction. Stores the direction and marks
   * the up vector as needing configuration.
   * Actual configuration (camera rotation, skybox, environment) happens in UpdateActors.
   */
  void SetPendingUpDirection(const std::vector<double>& upVec);

  /**
   * Get information about the current coloring
   * Returns a single line string containing the coloring description
   */
  virtual std::string GetColoringDescription();

  /**
   * Switch between coloring mode.
   */
  void CycleModeForColoring();

  /**
   * Cycle the current array for coloring, actually setting EnableColoring and ArrayNameForColoring
   * members. This loops back to not coloring if volume is not enabled. This can trigger
   * CycleComponentForColoring if current component is not valid.
   */
  void CycleArrayForColoring();

  /**
   * Cycle the component in used for rendering
   * looping back to direct scalars
   */
  void CycleComponentForColoring();

  /**
   * Return a string representation of the component index.
   * If component is not set, returns "Magnitude"
   * Otherwise if there is a component name defined in the current coloring information, display it.
   * Otherwise, use component #index as the default value.
   */
  std::string ComponentToString();

  /**
   * Return a string representation of the array name for coloring.
   * If array is not set, returns "OFF"
   * Otherwise if there is an array name defined in the current coloring information, display it.
   * Otherwise, use the array #index as the default value.
   */
  std::string ArrayToString();

  /**
   * Return true if the cheatsheet info is potentially
   * out of date since the last ConfigureCheatSheet call,
   * false otherwise.
   */
  bool CheatSheetNeedsUpdate() const;

  /**
   * Configure the cheatsheet data from the provided info
   * Should be called before Render() if CheatSheetInfoNeedsUpdate() returns true.
   */
  void ConfigureCheatSheet(const std::vector<vtkF3DUIActor::CheatSheetGroup>& info);

  /**
   * Configure Axes (X,Y,Z) colors on the widget
   */
  void ConfigureAxesActor();

  /**
   * Use this method to flag in the renderer that the cheatsheet needs to be updated
   * This is not required to call when using any of the setter of the renderer
   */
  void SetCheatSheetConfigured(bool flag);

  /**
   * Set the UI delta time (time between frame being rendered) in seconds
   */
  void SetUIDeltaTime(double time);

  //@{
  /**
   * Set/Get the total application time in seconds
   */
  vtkSetMacro(TotalTime, double);
  vtkGetMacro(TotalTime, double);
  //@}

  /**
   * Set console badge enabled status
   */
  void SetConsoleBadgeEnabled(bool enabled);

  /**
   * Add notification info to deque
   */
  void AddNotification(
    const std::string& desc, const std::string& value, const std::string& bind, double duration);

  /**
   * Get the grid actor's matrix
   */
  vtkMatrix4x4* GetGridMatrix() const;

  /**
   * Get screen-space scaling
   * The value returned can be used to scale screen space methods like line width
   * to keep a consistent size on screen when using SSAA anti-aliasing.
   */
  double GetScreenSpaceScaling() const;

  /**
   * Set the animation progress bar mode.
   * `NONE` hides the bar, `DEFAULT` shows the bar alone, `ADVANCED` adds
   * time/name labels around it.
   */
  void SetAnimationProgressMode(vtkF3DUIActor::AnimationProgressBarMode mode);

  /**
   * Set the time range, name and key frame times of the current animation.
   * Meant to be pushed when the loaded animation changes.
   */
  void SetAnimationProgress(const std::pair<double, double>& timeRange, const std::string& name,
    const std::vector<double>& keyFrames);

  /**
   * Set the animation progress bar fill color
   */
  void SetAnimationProgressColor(const std::array<double, 3>& color);

  /**
   * Set the animation playback speed factor, for display only, shown next to the animation name
   */
  void SetAnimationSpeedFactor(double speedFactor);

  /**
   * Update the current animation time, for display only, meant to be pushed every tick during
   * playback
   */
  void UpdateAnimationTime(double currentTime);

  /**
   * Get the DPI scale based on the current render window
   */
  double GetDPIScale();

  /**
   * Fill the provided buffers with Y, U, and V planes of the current rendered frame.
   * The buffers must be allocated with the correct size:
   * - Y plane: width * height bytes
   * - U plane: (width / 2) * (height / 2) bytes
   * - V plane: (width / 2) * (height / 2) bytes
   */
  void CaptureVideoFrame(std::byte* yPlane, std::byte* uPlane, std::byte* vPlane);

  /**
   * Set XR mode
   */
  void SetXRMode(bool enable, bool showBbox = false);

  /**
   * Changes the light representable visibility
   * if visible is true, Then all the representables will be turned on
   * else all representables will not be visible
   */
  void SetLightRepresentationVisibility(bool visible);

private:
  vtkF3DRenderer();
  ~vtkF3DRenderer() override;

  void ReleaseGraphicsResources(vtkWindow* w) override;

  /**
   * Configure meta data actor visibility and content
   */
  void ConfigureMetaData();

  /**
   * Configure text actors properties font file and color
   */
  void ConfigureTextActors();

  ///@{
  /**
   * Configure HDRI actor and related lighting textures
   */
  void ConfigureHDRI();
  void ConfigureHDRIReader();
  void ConfigureHDRIHash();
  void ConfigureHDRITexture();
  void ConfigureHDRILUT();
  void ConfigureHDRISphericalHarmonics();
  void ConfigureHDRISpecular();
  void ConfigureHDRISkybox();
  ///@}

  ///@{
  /**
   * Methods to check if certain HDRI caches are available
   */
  bool CheckForSpecCache(std::string& path);
  bool CheckForSHCache(std::string& path);
  ///@}

  /**
   * Apply the given up vector to the scene, computing an appropriate right vector.
   * Updates UpDirection, RightDirection, skybox floor, and environment orientation.
   */
  void ApplyUpDirection(const std::array<double, 3>& up);

  /**
   * Configure all actors properties
   */
  void ConfigureActorsProperties();

  /**
   * Configure the grid
   */
  void ConfigureGridUsingCurrentActors();

  /**
   * Configure the Grid Axes actor
   */
  void ConfigureGridAxesUsingCurrentActors();

  /**
   * Configure the different render passes
   */
  void ConfigureRenderPasses();

  /**
   * Rotate camera and apply up direction to scene.
   * Called from UpdateActors when UpDirectionConfigured is false.
   */
  void ConfigureUpDirection();

  /**
   * Create a cache directory if a HDRIHash is set
   */
  void CreateCacheDirectory();

  /**
   * Configure coloring and handle visibility for all actors
   */
  void ConfigureColoringAndVisibilities();

  /**
   * Convenience method for configuring a poly data mapper for coloring
   * Return true if mapper was configured for coloring, false otherwise.
   */
  static bool ConfigureMapperForColoring(vtkPolyDataMapper* mapper, const std::string& name,
    bool directColor, const std::optional<int>& component, vtkColorTransferFunction* ctf,
    double range[2], bool cellFlag = false);

  /**
   * Convenience method for configuring a volume mapper and volume prop for coloring
   * Return true if they were configured for coloring, false otherwise.
   */
  static bool ConfigureVolumeForColoring(vtkSmartVolumeMapper* mapper, vtkVolume* volume,
    const std::string& name, bool directColor, const std::optional<int>& component,
    vtkColorTransferFunction* ctf, const std::vector<double>& opacityMap, double range[2],
    bool& opacityTransferFunctionConfigured, bool cellFlag = false,
    bool inverseOpacityFlag = false);

  /**
   * Configure opacity transfer function for volume rendering
   */
  static void ConfigureOpacityTransferFunction(vtkPiecewiseFunction* otf, double range[2],
    const std::vector<double>& opacityMap, bool inverseOpacityFlag);

  /**
   * Convenience method for configuring a scalar bar actor for coloring
   */
  void ConfigureScalarBarActorForColoring(
    vtkScalarBarActor* scalarBar, std::string arrayName, vtkColorTransferFunction* ctf);

  /**
   * Configure internal range and color transfer function according to provided
   * coloring info
   */
  void ConfigureRangeAndCTFForColoring(const F3DColoringInfoHandler::ColoringInfo& info);

  /**
   * Convenience method to set texture transform in ConfigureActorsProperties()
   */
  void ConfigureActorTextureTransform(vtkActor* actorBase, const double* matrix);

  /**
   * Configure all properties of the point sprites mapper
   */
  void ConfigurePointSprites();

  /**
   * Configure Normal Glyphs for all actors
   */
  void ConfigureNormalGlyphs();

  /**
   * Updates the normal glyph scale aiming to keep a consistent screen size
   */
  void UpdateNormalGlyphsScale();

  /**
   * Updates the axis widget size based on the window size
   */
  void UpdateAxisWidgetSize();

  /**
   * Set whether the array used for coloring is cell data.
   */
  void SetArrayIsCellData(const std::optional<bool>& arrayIsCellData);

  /**
   * Create a camera-facing bounding box.
   */
  vtkBoundingBox CreateCameraFacingBoundingBox(vtkCamera* camera, double scale, double distance);

  /**
   * Align the scene to the given bounds.
   */
  void AlignSceneToBounds(const vtkBoundingBox& bounds);

  vtkSmartPointer<vtkOrientationMarkerWidget> AxisWidget;
  vtkSmartPointer<vtkCameraOrientationWidget> ModernAxisWidget;
  vtkSmartPointer<vtkCameraOrientationRepresentation> ModernAxisRepresentation;
#if VTK_VERSION_NUMBER >= VTK_VERSION_CHECK(9, 5, 20251001)
  int ModernAxisBasePadding[2] = { 0, 0 };
#endif
  double ModernAxisBackdropOpacity = 0.0;
  double TotalTime = 0.0;

  vtkSmartPointer<vtkGridAxesActor3D> GridAxesActor;

  struct LightRepresentationBundle
  {
    vtkSmartPointer<vtkLightRepresentation> representation;
    vtkSmartPointer<vtkLightWidget> widget;
  };
  std::map<vtkLight*, LightRepresentationBundle> LightRepresentations;

  vtkNew<vtkActor> GridActor;
  vtkNew<vtkF3DOpenGLGridMapper> GridMapper;
  vtkNew<vtkSkybox> SkyboxActor;
  vtkNew<vtkF3DUIActor> UIActor;
  vtkNew<vtkF3DFrameCapture> FrameCapture;

  unsigned int Timer = 0; // Timer OpenGL query

  bool CheatSheetConfigured = false;
  bool ActorsPropertiesConfigured = false;
  bool UpDirectionConfigured = false;
  bool GridConfigured = false;
  bool GridAxesConfigured = false;
  bool AxesActorConfigured = false;
  bool RenderPassesConfigured = false;
  bool LightIntensitiesConfigured = false;
  bool TextActorsConfigured = false;
  bool MetaDataConfigured = false;
  bool PointSpritesConfigured = false;
  bool HDRIReaderConfigured = false;
  bool HDRIHashConfigured = false;
  bool HDRITextureConfigured = false;
  bool HDRILUTConfigured = false;
  bool HDRISphericalHarmonicsConfigured = false;
  bool HDRISpecularConfigured = false;
  bool HDRISkyboxConfigured = false;
  bool XrBoundingBoxConfigured = false;

  bool LightRepresentationVisible = false;
  bool GridVisible = false;
  bool GridAbsolute = false;
  bool AxisVisible = false;
  bool AxesGridVisible = false;
  std::optional<bool> EdgeVisible;
  bool TimerVisible = false;
  bool FilenameVisible = false;
  bool MetaDataVisible = false;
  bool HDRIFilenameVisible = false;
  bool SceneHierarchyVisible = false;
  bool CheatSheetVisible = false;
  bool ConsoleVisible = false;
  bool MinimalConsoleVisible = false;
  bool DropZoneVisible = false;
  bool DropZoneLogoVisible = false;
  bool HDRISkyboxVisible = false;
  bool ArmatureVisible = false;
  RenderingMode CurrentRenderingMode = RenderingMode::OPENGL;
  std::string AnariLibrary = "environment";
  bool UseRaytracingDenoiser = false;
  AntiAliasingMode AntiAliasingModeEnabled = AntiAliasingMode::NONE;
  BlendingMode BlendingModeEnabled = BlendingMode::NONE;
  bool UseSSAOPass = false;
  bool UseToneMappingPass = false;
  bool DisplayDepth = false;
  bool UseBlurBackground = false;
  std::optional<bool> UseOrthographicProjection = false;
  bool InvertZoom = false;

  int RaytracingSamples = 0;
  double UpDirection[3] = { 0.0, 1.0, 0.0 };
  double RightDirection[3] = { 1.0, 0.0, 0.0 };
  double PendingUpDirection[3] = { 0.0, 1.0, 0.0 };
  double CameraOrbitAngle = 0.0;
  double CircleOfConfusionRadius = 20.0;
  std::optional<double> PointSize;
  std::optional<double> LineWidth;
  std::optional<double> GridUnitSquare;
  int GridSubdivisions = 10;
  double GridScale = 1.0;
  double GridColor[3] = { 0.0, 0.0, 0.0 };
  double GridOpacity = 1.0;
  double GridReflection = 0.0;
  double GridShadow = 0.4;
  bool UseShadows = true;
  double ShadowExponentialConstant = 25.0;
  int ShadowResolution = 1024;

  double ColorAxisX[3] = { 0.0, 0.0, 0.0 };
  double ColorAxisY[3] = { 0.0, 0.0, 0.0 };
  double ColorAxisZ[3] = { 0.0, 0.0, 0.0 };

  std::string HDRIFile;
  vtkSmartPointer<vtkImageReader2> HDRIReader;
  bool HasValidHDRIReader = false;
  std::string HDRIHash;
  bool HasValidHDRIHash = false;
  vtkSmartPointer<vtkTexture> HDRITexture;
  bool HasValidHDRITexture = false;
  bool HasValidHDRILUT = false;
  bool HasValidHDRISH = false;
  bool HasValidHDRISpec = false;

  std::optional<fs::path> FontFile;
  double FontScale = 1.0;
  std::array<double, 3> FontColor = { 1.0, 1.0, 1.0 };

  bool DPIAware = false;

  double LightIntensity = 1.0;
  std::map<vtkLight*, double> OriginalLightIntensities;

  std::string CurrentGridInfo;
  std::string GridInfo;

  std::string CachePath;
  bool UseCache = true;

  std::optional<std::string> BackfaceType;
  std::optional<std::string> FinalShader;
  std::map<std::string, std::vector<float>> FinalShaderUniforms;

  vtkF3DMetaImporter* Importer = nullptr;
  vtkMTimeType ImporterTimeStamp = 0;
  vtkMTimeType ImporterUpdateTimeStamp = 0;

  vtkNew<vtkScalarBarActor> ScalarBarActor;
  bool ScalarBarActorConfigured = false;

  bool ColoringMappersConfigured = false;
  bool ColoringPointSpritesMappersConfigured = false;
  bool VolumePropsAndMappersConfigured = false;
  bool ColoringConfigured = false;

  bool NormalGlyphsConfigured = false;

  std::optional<double> Opacity;
  std::optional<double> Roughness;
  std::optional<double> Metallic;
  std::optional<double> BaseIOR;
  std::optional<double> NormalScale;
  std::optional<std::vector<double>> SurfaceColor;
  std::optional<std::vector<double>> EmissiveFactor;
  std::optional<std::vector<double>> TexturesTransform;
  std::optional<fs::path> TextureMatCap;
  std::optional<fs::path> TextureBaseColor;
  std::optional<fs::path> TextureMaterial;
  std::optional<fs::path> TextureEmissive;
  std::optional<fs::path> TextureNormal;

  bool EnableCheckerBoard = false;
  vtkSmartPointer<vtkPNGReader> CheckerBoardReader;
  vtkSmartPointer<vtkTexture> CheckerBoardTexture;

  vtkSmartPointer<vtkDiscretizableColorTransferFunction> ColorTransferFunction;
  bool ExpandingRangeSet = false;
  bool UsingExpandingRange = true;
  double ColorRange[2] = { 0.0, 1.0 };
  bool ColorTransferFunctionConfigured = false;
  bool OpacityTransferFunctionConfigured = false;

  ColoringMode Coloring = ColoringMode::MATERIAL;
  DataField DataFieldForColoring = DataField::ANY;
  std::optional<int> ComponentForColoring;
  std::optional<std::string> ArrayNameForColoring;
  std::optional<bool> ArrayIsCellData;

  bool ScalarBarVisible = false;
  bool UseNormalGlyphs = false;
  double NormalGlyphScaleMultiplier = 1.0;
  std::array<double, 3> NormalGlyphColor = { 1.0, 1.0, 1.0 };
  NormalGlyphShape GlyphShape = NormalGlyphShape::ARROW;
  bool UsePointSprites = false;
  bool UseVolume = false;
  bool UseInverseOpacityFunction = false;

  std::optional<std::vector<double>> UserScalarBarRange;
  std::vector<double> Colormap;
  std::optional<int> ColormapDiscretization;

  std::vector<double> OpacityMap;

  SplatType PointSpritesType = SplatType::SPHERE;
  double PointSpritesSize = 10;
  bool PointSpritesAbsoluteScale = false;
  bool PointSpritesUseInstancing = false;

  bool SRGBBlending = false;

  std::optional<bool> Unlit;

  bool UseXR = false;
  vtkNew<vtkActor> XRBBoxActor;
};

#endif
