#include "window_impl.h"

#include "camera_impl.h"
#include "engine.h"
#include "interactor.h"
#include "log.h"
#include "macros.h"
#include "options.h"
#include "utils.h"
#include "video_frame_ffmpeg.h"

#include "F3DStyle.h"
#include "vtkF3DExternalRenderWindow.h"

#include "vtkF3DGenericImporter.h"
#include "vtkF3DNoRenderWindow.h"
#include "vtkF3DRenderer.h"

#include <vtkCamera.h>
#include <vtkF3DRenderPass.h>
#include <vtkImageData.h>
#include <vtkImageExport.h>
#include <vtkInformation.h>
#include <vtkPNGReader.h>
#include <vtkPointGaussianMapper.h>
#include <vtkRenderWindowInteractor.h>
#include <vtkRendererCollection.h>
#include <vtkRenderingOpenGLConfigure.h>
#include <vtkVersion.h>
#include <vtkWindowToImageFilter.h>

#ifdef __EMSCRIPTEN__
#include <vtkWebAssemblyOpenGLRenderWindow.h>
#endif

#ifdef VTK_USE_X
#include <vtkF3DGLXRenderWindow.h>
#endif

#ifdef _WIN32
#include <vtkF3DWGLRenderWindow.h>
#endif

#ifdef VTK_OPENGL_HAS_EGL
#include <vtkF3DEGLRenderWindow.h>
#endif

#if VTK_VERSION_NUMBER >= VTK_VERSION_CHECK(9, 5, 20251016)
#include <vtkMemoryResourceStream.h>
#endif

#if F3D_MODULE_OPENXR
#include <vtkOpenXRCamera.h>
#include <vtkOpenXRRenderWindow.h>
#include <vtkOpenXRRenderer.h>
#endif

#include <vtkOSOpenGLRenderWindow.h>

#ifdef __APPLE__
#include <vtkCocoaRenderWindow.h>
#endif

#include <sstream>

namespace fs = std::filesystem;

namespace f3d::detail
{
class window_impl::internals
{
public:
  explicit internals(const options& options)
    : Options(options)
  {
  }

  static context::fptr SymbolLoader(void* userptr, const char* name)
  {
    assert(userptr != nullptr);
    auto* fn = static_cast<context::function*>(userptr);
    assert(fn != nullptr);
    return (*fn)(name);
  }

  static vtkSmartPointer<vtkRenderWindow> AutoBackendWindow()
  {
    // Override VTK logic
#ifdef _WIN32
    vtkSmartPointer<vtkOpenGLRenderWindow> wglRenWin =
      vtkSmartPointer<vtkF3DWGLRenderWindow>::New();
    if (!wglRenWin->SupportsOpenGL())
    {
      // Can happen when a remote desktop is used, in that case we fallback on OSMesa
      return vtkSmartPointer<vtkOSOpenGLRenderWindow>::New();
    }
    else
    {
      return wglRenWin;
    }
#elif defined(__linux__) || defined(__FreeBSD__)
#if defined(VTK_USE_X)
    // try GLX
    vtkSmartPointer<vtkRenderWindow> glxRenWin = vtkSmartPointer<vtkF3DGLXRenderWindow>::New();
    if (glxRenWin)
    {
      return glxRenWin;
    }
#endif
#if defined(VTK_OPENGL_HAS_EGL)
    // try EGL
    vtkSmartPointer<vtkRenderWindow> eglRenWin = vtkSmartPointer<vtkF3DEGLRenderWindow>::New();
    if (eglRenWin)
    {
      return eglRenWin;
    }
#endif

    // OSMesa
    const vtkSmartPointer<vtkRenderWindow> osmesaRenWin =
      vtkSmartPointer<vtkOSOpenGLRenderWindow>::New();
    osmesaRenWin->Initialize();
    return osmesaRenWin->GetInitialized() ? osmesaRenWin : nullptr;
#else
    // fallback on VTK logic for other systems
    return vtkSmartPointer<vtkRenderWindow>::New();
#endif
  }

  std::unique_ptr<camera_impl> Camera;
  vtkSmartPointer<vtkRenderWindow> RenWin;
  vtkNew<vtkF3DRenderer> Renderer;
  const options& Options;
  interactor_impl* Interactor = nullptr;
  fs::path CachePath;
  fs::path ResourcesPath{};
  context::function GetProcAddress;
#if VTK_VERSION_NUMBER < VTK_VERSION_CHECK(9, 7, 20260724)
  bool PositionWarningEmitted = false;
#endif
};

//----------------------------------------------------------------------------
window_impl::window_impl(const options& options, const std::optional<Type>& type, bool offscreen,
  const context::function& getProcAddress, [[maybe_unused]] std::string_view id)
  : Internals(std::make_unique<window_impl::internals>(options))
{
  this->Internals->GetProcAddress = getProcAddress;
  if (type == Type::NONE)
  {
    this->Internals->RenWin = vtkSmartPointer<vtkF3DNoRenderWindow>::New();
  }
  else if (type == Type::EXTERNAL)
  {
    this->Internals->RenWin = vtkSmartPointer<vtkF3DExternalRenderWindow>::New();
  }
  else if (type == Type::EGL)
  {
#if defined(VTK_OPENGL_HAS_EGL)
    this->Internals->RenWin = vtkSmartPointer<vtkF3DEGLRenderWindow>::New();
#else
    assert(false); // Unreachable
#endif
  }
  else if (type == Type::OSMESA)
  {
    this->Internals->RenWin = vtkSmartPointer<vtkOSOpenGLRenderWindow>::New();
  }
  else if (type == Type::GLX)
  {
#if defined(VTK_USE_X)
    this->Internals->RenWin = vtkSmartPointer<vtkF3DGLXRenderWindow>::New();
#else
    assert(false); // Unreachable
#endif
  }
  else if (type == Type::WGL)
  {
#ifdef _WIN32
    this->Internals->RenWin = vtkSmartPointer<vtkF3DWGLRenderWindow>::New();
#else
    assert(false); // Unreachable
#endif
  }
  else if (type == Type::COCOA)
  {
#ifdef __APPLE__
    this->Internals->RenWin = vtkSmartPointer<vtkCocoaRenderWindow>::New();
#else
    assert(false); // Unreachable
#endif
  }
  else if (type == Type::WASM)
  {
#ifdef __EMSCRIPTEN__
    auto wasmRenWin = vtkSmartPointer<vtkWebAssemblyOpenGLRenderWindow>::New();
    wasmRenWin->SetCanvasSelector(id.empty() ? "#canvas" : id.data());
    this->Internals->RenWin = wasmRenWin;
#endif
  }
  else if (type == Type::XR)
  {
    // LCOV_EXCL_START OpenXR not tested yet
#ifdef F3D_MODULE_OPENXR
    this->Internals->RenWin = vtkSmartPointer<vtkOpenXRRenderWindow>::New();
#else
    throw engine::no_window_exception(
      "Cannot create a window of type XR as F3D_MODULE_OPENXR is not enabled");
#endif
    // LCOV_EXCL_STOP
  }
  else if (!type.has_value())
  {
    this->Internals->RenWin = internals::AutoBackendWindow();
  }

  // WASM is not handled explicitly
  // as there is no helper method to create it in engine
  if (this->Internals->RenWin == nullptr)
  {
    throw engine::no_window_exception("Cannot create a window");
  }

  vtkOpenGLRenderWindow* oglRenWin = vtkOpenGLRenderWindow::SafeDownCast(this->Internals->RenWin);
  if (oglRenWin)
  {
    if (this->Internals->GetProcAddress)
    {
      oglRenWin->SetOpenGLSymbolLoader(&internals::SymbolLoader, &this->Internals->GetProcAddress);
    }
  }

  this->Internals->RenWin->EnableTranslucentSurfaceOn();
  this->Internals->RenWin->SetMultiSamples(0); // Disable hardware antialiasing
  this->Internals->RenWin->SetOffScreenRendering(offscreen);
  this->Internals->RenWin->SetWindowName("f3d");

  if (type == Type::XR)
  {
#ifdef F3D_MODULE_OPENXR
    // LCOV_EXCL_START OpenXR not tested yet
    vtkOpenXRRenderWindow* xrRenWin = vtkOpenXRRenderWindow::SafeDownCast(this->Internals->RenWin);
    xrRenWin->vtkOpenGLRenderWindow::AddRenderer(this->Internals->Renderer);
    vtkNew<vtkOpenXRCamera> xrCamera;
    this->Internals->Renderer->SetActiveCamera(xrCamera);
    // LCOV_EXCL_STOP
#endif
  }
  else
  {
    this->Internals->RenWin->AddRenderer(this->Internals->Renderer);
  }

  this->Internals->Camera = std::make_unique<detail::camera_impl>();
  this->Internals->Camera->SetVTKRenderer(this->Internals->Renderer);

  this->Internals->Renderer->SetConsoleBadgeEnabled(
    !offscreen || utils::getEnv("CTEST_F3D_CONSOLE_BADGE").has_value());

  this->Initialize();

  log::debug("VTK window class type is ", this->Internals->RenWin->GetClassName());
}

//----------------------------------------------------------------------------
void window_impl::Initialize()
{
  this->Internals->Renderer->Initialize();
}

//----------------------------------------------------------------------------
void window_impl::InitializeUpDirection()
{
  this->Internals->Renderer->InitializeUpDirection(this->Internals->Options.scene.up_direction);
}

//----------------------------------------------------------------------------
window_impl::Type window_impl::getType()
{
  if (this->Internals->RenWin->IsA("vtkOSOpenGLRenderWindow"))
  {
    return Type::OSMESA;
  }

#ifdef VTK_USE_X
  if (this->Internals->RenWin->IsA("vtkF3DGLXRenderWindow"))
  {
    return Type::GLX;
  }
#endif

#ifdef _WIN32
  if (this->Internals->RenWin->IsA("vtkF3DWGLRenderWindow"))
  {
    return Type::WGL;
  }
#endif

#ifdef __APPLE__
  if (this->Internals->RenWin->IsA("vtkCocoaRenderWindow"))
  {
    return Type::COCOA;
  }
#endif

#ifdef VTK_OPENGL_HAS_EGL
  if (this->Internals->RenWin->IsA("vtkF3DEGLRenderWindow"))
  {
    return Type::EGL;
  }
#endif
#ifdef __EMSCRIPTEN__
  if (this->Internals->RenWin->IsA("vtkWebAssemblyOpenGLRenderWindow"))
  {
    return Type::WASM;
  }
#endif

  if (this->Internals->RenWin->IsA("vtkF3DNoRenderWindow"))
  {
    return Type::NONE;
  }

#ifdef F3D_MODULE_OPENXR
  if (this->Internals->RenWin->IsA("vtkOpenXRRenderWindow"))
  {
    return Type::XR;
  }
#endif

  return Type::UNKNOWN;
}

//----------------------------------------------------------------------------
bool window_impl::isOffscreen()
{
  return !this->Internals->RenWin->GetShowWindow();
}

//----------------------------------------------------------------------------
double window_impl::getDPIScale()
{
  this->Internals->Renderer->SetDPIAware(this->Internals->Options.ui.dpi_aware);
  return this->Internals->Renderer->GetDPIScale();
}

//----------------------------------------------------------------------------
camera& window_impl::getCamera()
{
  return *this->Internals->Camera;
}

//----------------------------------------------------------------------------
int window_impl::getWidth() const
{
  return this->Internals->RenWin->GetSize()[0];
}

//----------------------------------------------------------------------------
int window_impl::getHeight() const
{
  return this->Internals->RenWin->GetSize()[1];
}

//----------------------------------------------------------------------------
window& window_impl::setSize(int width, int height)
{
  assert(this->Internals->RenWin->GetInteractor() != nullptr);
  this->Internals->RenWin->GetInteractor()->UpdateSize(width, height);
  return *this;
}

//----------------------------------------------------------------------------
std::pair<int, int> window_impl::getSize() const
{
  const int* size = this->Internals->RenWin->GetSize();
  return { size[0], size[1] };
}

//----------------------------------------------------------------------------
window& window_impl::setPosition(int x, int y)
{
#ifdef __APPLE__
  if (this->Internals->RenWin->IsA("vtkCocoaRenderWindow"))
  {
    // vtkCocoaRenderWindow has a different behavior than other render windows
    // https://gitlab.kitware.com/vtk/vtk/-/issues/18681
    const int* screenSize = this->Internals->RenWin->GetScreenSize();
    const int* winSize = this->Internals->RenWin->GetSize();
    this->Internals->RenWin->SetPosition(x, screenSize[1] - winSize[1] - y);
    return *this;
  }
#endif
  this->Internals->RenWin->SetPosition(x, y);
  return *this;
}

//----------------------------------------------------------------------------
std::pair<int, int> window_impl::getPosition() const
{
#if VTK_VERSION_NUMBER < VTK_VERSION_CHECK(9, 7, 20260724)
  // Warn once if the render window is an X11 window predating the VTK fix that made
  // vtkXOpenGLRenderWindow::GetPosition() reliable (VTK 9.7.20260724), in which case the reported
  // position may be inaccurate.
  if (!this->Internals->PositionWarningEmitted &&
    this->Internals->RenWin->IsA("vtkXOpenGLRenderWindow"))
  {
    log::debug("Window position may be inaccurate with VTK older than 9.7.20260724, "
               "consider updating VTK.");
    this->Internals->PositionWarningEmitted = true;
  }
#endif
  const int* pos = this->Internals->RenWin->GetPosition();
#ifdef __APPLE__
  if (this->Internals->RenWin->IsA("vtkCocoaRenderWindow"))
  {
    // vtkCocoaRenderWindow positions are expressed from the bottom left of the screen, convert
    // back to a top left origin, mirroring what setPosition does
    const int* screenSize = this->Internals->RenWin->GetScreenSize();
    const int* winSize = this->Internals->RenWin->GetSize();
    return { pos[0], screenSize[1] - winSize[1] - pos[1] };
  }
#endif
  return { pos[0], pos[1] };
}

//----------------------------------------------------------------------------
int window_impl::getLeft() const
{
  return this->getPosition().first;
}

//----------------------------------------------------------------------------
int window_impl::getTop() const
{
  return this->getPosition().second;
}

//----------------------------------------------------------------------------
window& window_impl::setIcon(const unsigned char* icon, size_t iconSize)
{
  // XXX This code requires that the interactor has already been set on the render window
  vtkNew<vtkPNGReader> iconReader;
#if VTK_VERSION_NUMBER >= VTK_VERSION_CHECK(9, 5, 20251016)
  vtkNew<vtkMemoryResourceStream> stream;
  stream->SetBuffer(icon, iconSize);
  iconReader->SetStream(stream);
#else
  iconReader->SetMemoryBuffer(icon);
  iconReader->SetMemoryBufferLength(iconSize);
#endif
  iconReader->Update();
  this->Internals->RenWin->SetIcon(iconReader->GetOutput());
  return *this;
}

//----------------------------------------------------------------------------
window& window_impl::setWindowName(std::string_view windowName)
{
  this->Internals->RenWin->SetWindowName(windowName.data());
  return *this;
}

//----------------------------------------------------------------------------
point3_t window_impl::getWorldFromDisplay(const point3_t& displayPoint) const
{
  point3_t out = { 0.0, 0.0, 0.0 };
  double worldPt[4];
  this->Internals->Renderer->SetDisplayPoint(displayPoint.data());
  this->Internals->Renderer->DisplayToWorld();
  this->Internals->Renderer->GetWorldPoint(worldPt);

  constexpr double homogeneousThreshold = 1e-7;
  if (worldPt[3] > homogeneousThreshold)
  {
    out[0] = worldPt[0] / worldPt[3];
    out[1] = worldPt[1] / worldPt[3];
    out[2] = worldPt[2] / worldPt[3];
  }
  return out;
}

//----------------------------------------------------------------------------
point3_t window_impl::getDisplayFromWorld(const point3_t& worldPoint) const
{
  point3_t out;
  this->Internals->Renderer->SetWorldPoint(worldPoint[0], worldPoint[1], worldPoint[2], 1.0);
  this->Internals->Renderer->WorldToDisplay();
  this->Internals->Renderer->GetDisplayPoint(out.data());
  return out;
}

//----------------------------------------------------------------------------
window_impl::~window_impl()
{
  if (this->Internals->Interactor)
  {
    // The axis widget should be disabled before calling the renderer destructor
    // As there is a register loop if not
    this->Internals->Renderer->ShowAxis(false);
  }
}

//----------------------------------------------------------------------------
void window_impl::UpdateActorsVisibility()
{
  vtkF3DRenderer* renderer = this->Internals->Renderer;
  renderer->ForceUpdateColoring();
}

//----------------------------------------------------------------------------
void window_impl::UpdateDynamicOptions()
{
  vtkF3DRenderer* renderer = this->Internals->Renderer;

  if (this->Internals->RenWin->IsA("vtkF3DNoRenderWindow"))
  {
    // With a NONE window type, only update the actors to get accurate bounding box information
    renderer->UpdateActors();
    return;
  }

  // Set the cache path if not already
  renderer->SetCachePath(this->Internals->CachePath.string());

  // Make sure lights are created before we take options into account
  renderer->UpdateLights();

  const options& opt = this->Internals->Options;

  // Update pending up direction if changed
  renderer->SetPendingUpDirection(opt.scene.up_direction);

  vtkF3DRenderer::NormalGlyphShape glyphShapeType = vtkF3DRenderer::NormalGlyphShape::ARROW;
  if (opt.model.normal_glyphs.shape == "arrow")
  {
    glyphShapeType = vtkF3DRenderer::NormalGlyphShape::ARROW;
  }
  else if (opt.model.normal_glyphs.shape == "cone")
  {
    glyphShapeType = vtkF3DRenderer::NormalGlyphShape::CONE;
  }
  else if (opt.model.normal_glyphs.shape == "cylinder")
  {
    glyphShapeType = vtkF3DRenderer::NormalGlyphShape::CYLINDER;
  }
  else if (opt.model.normal_glyphs.shape == "line")
  {
    glyphShapeType = vtkF3DRenderer::NormalGlyphShape::LINE;
  }
  else
  {
    log::warn(opt.model.normal_glyphs.shape,
      R"( is an invalid normal glyphs shape. Valid types are: "arrow", "cone", "cylinder", "line")");
  }

  renderer->SetUseNormalGlyphs(opt.model.normal_glyphs.enable);
  renderer->SetNormalGlyphShape(glyphShapeType);
  renderer->SetNormalGlyphScaleMultiplier(opt.model.normal_glyphs.scale);
  renderer->SetNormalGlyphColor(opt.model.normal_glyphs.color);

  // XXX: model.point_sprites.type only has an effect on geometry scene
  // but we set it here for practical reasons
  vtkF3DRenderer::SplatType splatType = vtkF3DRenderer::SplatType::SPHERE;

  bool enablePointSprites = true;
  if (opt.model.point_sprites.type == "gaussian")
  {
    splatType = vtkF3DRenderer::SplatType::GAUSSIAN;
  }
  else if (opt.model.point_sprites.type == "sphere")
  {
    splatType = vtkF3DRenderer::SplatType::SPHERE;
  }
  else if (opt.model.point_sprites.type == "circle")
  {
    splatType = vtkF3DRenderer::SplatType::CIRCLE;
  }
  else if (opt.model.point_sprites.type == "stddev")
  {
    splatType = vtkF3DRenderer::SplatType::STD_DEV;
  }
  else if (opt.model.point_sprites.type == "bound")
  {
    splatType = vtkF3DRenderer::SplatType::BOUND;
  }
  else if (opt.model.point_sprites.type == "cross")
  {
    splatType = vtkF3DRenderer::SplatType::CROSS;
  }
  else if (opt.model.point_sprites.type == "none")
  {
    enablePointSprites = false;
  }
  else
  {
    enablePointSprites = false;
    log::warn(opt.model.point_sprites.type,
      R"( is an invalid point sprites type. Valid types are: "none", "sphere", "gaussian", "circle", "stddev", "bound", "cross")");
  }

  renderer->SetUsePointSprites(enablePointSprites);
  if (enablePointSprites)
  {
    renderer->SetPointSpritesType(splatType);
    renderer->SetPointSpritesSize(
      opt.model.point_sprites.absolute_size, opt.model.point_sprites.size);
  }

  renderer->SetPointSpritesUseInstancing(
    opt.render.effect.blending.mode != "sort" && opt.render.effect.blending.mode != "sort_cpu");
  renderer->SetLineWidth(opt.render.line_width);
  renderer->SetPointSize(opt.render.point_size);
  renderer->ShowEdge(opt.render.show_edges);
  renderer->ShowTimer(opt.ui.fps);
  renderer->ShowFilename(opt.ui.filename);
  renderer->SetFilenameInfo(opt.ui.filename_info);
  renderer->ShowMetaData(opt.ui.metadata);
  renderer->ShowHDRIFilename(opt.ui.hdri_filename);
  renderer->ShowSceneHierarchy(opt.ui.scene_hierarchy.enable);
  renderer->SetSceneHierarchyMaxWidth(opt.ui.scene_hierarchy.max_width);
  renderer->ShowCheatSheet(opt.ui.cheatsheet);
  renderer->ShowConsole(opt.ui.console);
  renderer->ShowMinimalConsole(opt.ui.minimal_console);
  renderer->ShowDropZone(opt.ui.drop_zone.enable);
  renderer->ShowDropZoneLogo(opt.ui.drop_zone.show_logo);
  renderer->SetBackdropColor(opt.ui.backdrop.color);
  renderer->SetBackdropOpacity(opt.ui.backdrop.opacity);
  renderer->ShowNotification(opt.ui.notifications.enable);
  renderer->ShowBindings(opt.ui.notifications.show_bindings);
  renderer->SetLightRepresentationVisibility(opt.render.light.representation);

  if (this->Internals->Interactor)
  {
    renderer->SetAxesColor(opt.ui.x_color, opt.ui.y_color, opt.ui.z_color);
    renderer->ShowAxis(opt.ui.axis);
    renderer->SetInvertZoom(opt.interactor.invert_zoom);
    renderer->SetInteractionStyle(opt.interactor.style);

#if F3D_MODULE_UI
    const std::string bindsStr = opt.ui.drop_zone.custom_binds;
    std::vector<std::pair<std::string, std::string>> dropZoneBinds;

    for (const std::string& token : utils::tokenize(bindsStr))
    {
      if (!token.empty())
      {
        try
        {
          auto bind = interaction_bind_t::parse(token);
          auto docPair = this->Internals->Interactor->getBindingDocumentation(bind);
          dropZoneBinds.push_back({ docPair.first, bind.format() });
        }
        catch (const interactor_impl::does_not_exists_exception&)
        {
          // skip non-existent binds
          log::warn("Bind ", token, " does not exist and will be ignored.");
        }
      }
    }
    renderer->SetDropZoneBinds(dropZoneBinds);
#endif
  }

  renderer->ShowArmature(opt.render.armature.enable);

  if (opt.render.mode == "ospray")
  {
    renderer->SetRenderingMode(vtkF3DRenderer::RenderingMode::OSPRAY);
  }
  else if (opt.render.mode == "anari")
  {
    renderer->SetRenderingMode(vtkF3DRenderer::RenderingMode::ANARI);

    // "environment" is a magic keyword in Anari to specify that ANARI_LIBRARY should be taken from
    // the environment variable.
    renderer->SetAnariLibrary(
      opt.render.anari_library.has_value() ? opt.render.anari_library.value() : "environment");
  }
  else
  {
    if (opt.render.mode != "opengl")
    {
      log::warn("'render.mode' is set to an unknown value: ", opt.render.mode,
        ". Valid modes are: 'opengl', 'ospray', 'anari'");
    }
    renderer->SetRenderingMode(vtkF3DRenderer::RenderingMode::OPENGL);
  }

  renderer->SetRaytracingSamples(opt.render.raytracing.samples);
  renderer->SetUseRaytracingDenoiser(opt.render.raytracing.denoise);

  vtkF3DRenderer::AntiAliasingMode aaMode = vtkF3DRenderer::AntiAliasingMode::NONE;
  if (opt.render.effect.antialiasing.mode == "fxaa")
  {
    aaMode = vtkF3DRenderer::AntiAliasingMode::FXAA;
  }
  else if (opt.render.effect.antialiasing.mode == "ssaa")
  {
    aaMode = vtkF3DRenderer::AntiAliasingMode::SSAA;
  }
  else if (opt.render.effect.antialiasing.mode == "taa")
  {
    aaMode = vtkF3DRenderer::AntiAliasingMode::TAA;
  }
  else if (opt.render.effect.antialiasing.mode == "none")
  {
    aaMode = vtkF3DRenderer::AntiAliasingMode::NONE;
  }
  else
  {
    log::warn(opt.render.effect.antialiasing.mode,
      R"( is an invalid antialiasing mode. Valid modes are: "none", "fxaa", "ssaa", "taa")");
  }

  vtkF3DRenderer::BlendingMode blendMode = vtkF3DRenderer::BlendingMode::NONE;
  if (opt.render.effect.blending.mode == "ddp")
  {
    blendMode = vtkF3DRenderer::BlendingMode::DUAL_DEPTH_PEELING;
  }
  else if (opt.render.effect.blending.mode == "sort")
  {
    blendMode = vtkF3DRenderer::BlendingMode::SORT;
  }
  else if (opt.render.effect.blending.mode == "sort_cpu")
  {
    blendMode = vtkF3DRenderer::BlendingMode::SORT_CPU;
  }
  else if (opt.render.effect.blending.mode == "stochastic")
  {
    blendMode = vtkF3DRenderer::BlendingMode::STOCHASTIC;
  }
  else if (opt.render.effect.blending.mode == "none")
  {
    blendMode = vtkF3DRenderer::BlendingMode::NONE;
  }
  else
  {
    log::warn(opt.render.effect.blending.mode,
      R"( is an invalid blending mode. Valid modes are: "none", "ddp", "sort", "sort_cpu", "stochastic")");
  }

  vtkF3DRenderer::BackfaceCullingType backfaceType = vtkF3DRenderer::BackfaceCullingType::DEFAULT;
  if (opt.render.backface_type == "visible")
  {
    backfaceType = vtkF3DRenderer::BackfaceCullingType::VISIBLE;
  }
  else if (opt.render.backface_type == "hidden")
  {
    backfaceType = vtkF3DRenderer::BackfaceCullingType::HIDDEN;
  }
  else if (opt.render.backface_type != "default")
  {
    log::warn(opt.render.backface_type,
      R"( is an invalid backface type. Valid modes are: "default", "visible", "hidden")");
  }

  renderer->SetUseSSAOPass(opt.render.effect.ambient_occlusion);
  renderer->SetAntiAliasingMode(aaMode);
  renderer->SetUseToneMappingPass(opt.render.effect.tone_mapping);
  renderer->SetDisplayDepth(opt.render.effect.display_depth);
  renderer->SetSRGBBlending(opt.render.effect.srgb_blending);
  renderer->SetBlendingMode(blendMode);
  renderer->SetBackfaceType(backfaceType);
  renderer->SetFinalShader(opt.render.effect.final_shader);

  renderer->SetBackground(opt.render.background.color.data());
  renderer->SetUseBlurBackground(opt.render.background.skybox == "blurred");
  renderer->SetBlurCircleOfConfusionRadius(opt.render.background.blur_coc);
  renderer->SetLightIntensity(opt.render.light.intensity);

  renderer->SetHDRIFile(opt.render.hdri.file);
  renderer->SetUseImageBasedLighting(opt.render.hdri.ambient);
  renderer->ShowHDRISkybox(opt.render.background.skybox != "disabled");

  renderer->SetFontFile(opt.ui.font_file);
  renderer->SetFontScale(opt.ui.scale);
  renderer->SetFontColor(opt.ui.font_color);
  renderer->SetAnimationProgressColor(opt.ui.animation_progress_color);
  renderer->SetAnimationSpeedFactor(opt.scene.animation.speed_factor);
  vtkF3DUIActor::AnimationProgressBarMode animationProgressMode =
    vtkF3DUIActor::AnimationProgressBarMode::NONE;
  if (opt.ui.animation_progress == "default")
  {
    animationProgressMode = vtkF3DUIActor::AnimationProgressBarMode::DEFAULT;
  }
  else if (opt.ui.animation_progress == "advanced")
  {
    animationProgressMode = vtkF3DUIActor::AnimationProgressBarMode::ADVANCED;
  }
  else if (opt.ui.animation_progress != "none")
  {
    log::warn(opt.ui.animation_progress,
      R"( is an invalid animation progress mode. Valid modes are: "none", "default", "advanced". Falling back to "none".)");
  }
  renderer->SetAnimationProgressMode(animationProgressMode);
  renderer->SetDPIAware(opt.ui.dpi_aware);

  renderer->SetGridUnitSquare(opt.render.grid.unit);
  renderer->SetGridSubdivisions(opt.render.grid.subdivisions);
  renderer->SetGridScale(opt.render.grid.scale);
  renderer->SetGridAbsolute(opt.render.grid.absolute);
  renderer->SetGridOpacity(opt.render.grid.opacity);
  renderer->SetGridAbsolute(this->getType() == Type::XR
      ? true
      : opt.render.grid.absolute); // In XR mode, the grid is absolute
  renderer->SetGridReflection(opt.render.grid.reflection);
  renderer->SetGridShadow(opt.render.grid.shadow);
  renderer->SetShadows(opt.render.shadows.enable);
  renderer->SetShadowExponentialConstant(opt.render.shadows.exponential_constant);
  renderer->SetShadowResolution(opt.render.shadows.resolution);
  renderer->ShowGrid(opt.render.grid.enable);
  renderer->SetGridColor(opt.render.grid.color);

  renderer->ShowAxesGrid(opt.render.axes_grid.enable);

  if (!opt.scene.camera.index.has_value())
  {
    renderer->SetUseOrthographicProjection(opt.scene.camera.orthographic);
  }

  renderer->SetSurfaceColor(opt.model.color.rgb);
  renderer->SetOpacity(opt.model.color.opacity);
  renderer->SetTextureBaseColor(opt.model.color.texture);
  renderer->SetTexturesTransform(opt.model.textures_transform);
  renderer->SetRoughness(opt.model.material.roughness);
  renderer->SetMetallic(opt.model.material.metallic);
  renderer->SetBaseIOR(opt.model.material.base_ior);
  renderer->SetTextureMaterial(opt.model.material.texture);
  renderer->SetTextureEmissive(opt.model.emissive.texture);
  renderer->SetEmissiveFactor(opt.model.emissive.factor);
  renderer->SetTextureNormal(opt.model.normal.texture);
  renderer->SetNormalScale(opt.model.normal.scale);
  renderer->SetTextureMatCap(opt.model.matcap.texture);
  renderer->SetEnableCheckerBoard(opt.model.checkerboard.enable);
  renderer->SetUnlit(opt.model.unlit);

  if (opt.model.coloring == "scivis")
  {
    renderer->SetColoring(vtkF3DRenderer::ColoringMode::SCIVIS);
  }
  else if (opt.model.coloring == "material")
  {
    renderer->SetColoring(vtkF3DRenderer::ColoringMode::MATERIAL);
  }
  else if (opt.model.coloring == "direct")
  {
    renderer->SetColoring(vtkF3DRenderer::ColoringMode::DIRECT);
  }
  else
  {
    log::warn("Unknown coloring mode: \"", opt.model.coloring, R"(" using "material" as fallback)");
    renderer->SetColoring(vtkF3DRenderer::ColoringMode::MATERIAL);
  }

  if (opt.model.scivis.field == "points")
  {
    renderer->SetDataFieldForColoring(vtkF3DRenderer::DataField::POINTS);
  }
  else if (opt.model.scivis.field == "cells")
  {
    renderer->SetDataFieldForColoring(vtkF3DRenderer::DataField::CELLS);
  }
  else if (opt.model.scivis.field == "any")
  {
    renderer->SetDataFieldForColoring(vtkF3DRenderer::DataField::ANY);
  }
  else
  {
    log::warn("Unknown scivis field: \"", opt.model.scivis.field, R"(" using "any" as fallback)");
    renderer->SetDataFieldForColoring(vtkF3DRenderer::DataField::ANY);
  }

  renderer->SetArrayNameForColoring(opt.model.scivis.array_name);
  renderer->SetComponentForColoring(opt.model.scivis.component);

  renderer->SetScalarBarRange(opt.model.scivis.range);
  renderer->SetColormap(opt.model.scivis.colormap);
  renderer->SetColormapDiscretization(opt.model.scivis.discretization);
  renderer->SetOpacityMap(opt.model.scivis.opacity_map);
  renderer->ShowScalarBar(opt.ui.scalar_bar);

  renderer->SetUseVolume(opt.model.volume.enable);
  renderer->SetUseInverseOpacityFunction(opt.model.volume.inverse);

  renderer->SetXRMode(this->getType() == Type::XR);

  renderer->UpdateActors();

  // Update the cheatsheet if needed
  if (this->Internals->Interactor && renderer->CheatSheetNeedsUpdate())
  {
    std::vector<vtkF3DUIActor::CheatSheetGroup> cheatsheet;
    for (const std::string& group : this->Internals->Interactor->getBindGroups())
    {
      std::vector<vtkF3DUIActor::CheatSheetTuple> groupList;
      for (const interaction_bind_t& bind : this->Internals->Interactor->getBindsForGroup(group))
      {
        auto [doc, val] = this->Internals->Interactor->getBindingDocumentation(bind);
        const f3d::interactor::BindingType type = this->Internals->Interactor->getBindingType(bind);
        if (!doc.empty())
        {
          groupList.emplace_back(
            std::make_tuple(bind.format(), doc, val, vtkF3DUIActor::CheatSheetBindingType(type)));
        }
      }
      cheatsheet.emplace_back(std::make_pair(group, std::move(groupList)));
    }
    renderer->ConfigureCheatSheet(cheatsheet);
  }
}

//----------------------------------------------------------------------------
void window_impl::PrintSceneDescription(log::VerboseLevel level)
{
  log::print(level, this->Internals->Renderer->GetSceneDescription());
}

//----------------------------------------------------------------------------
void window_impl::PrintColoringDescription(log::VerboseLevel level)
{
  const std::string descr = this->Internals->Renderer->GetColoringDescription();
  if (!descr.empty())
  {
    log::print(level, descr);
  }
}

//----------------------------------------------------------------------------
vtkRenderWindow* window_impl::GetRenderWindow()
{
  return this->Internals->RenWin;
}

//----------------------------------------------------------------------------
bool window_impl::render()
{
  this->UpdateDynamicOptions();
  const options& opt = this->Internals->Options;
  if ((!opt.scene.camera.index.has_value()) && (!this->Internals->Camera->GetSuccessfullyReset()))
  {
    // Camera wasn't successfully reset last time, it could be a chance that update of dynamic
    // options will enable successful reset of camera
    this->Internals->Camera->resetToBounds();
  }
  this->Internals->RenWin->Render();
  return true;
}

//----------------------------------------------------------------------------
image window_impl::renderToImage(bool noBackground)
{
  this->render();

  vtkNew<vtkWindowToImageFilter> rtW2if;
  rtW2if->SetInput(this->Internals->RenWin);

  if (noBackground)
  {
    // we need to set the background to black to avoid blending issues with translucent
    // objects when saving to file with no background
    this->Internals->Renderer->SetBackground(0, 0, 0);
    rtW2if->SetInputBufferTypeToRGBA();
  }

  vtkNew<vtkImageExport> exporter;
  exporter->SetInputConnection(rtW2if->GetOutputPort());
  exporter->ImageLowerLeftOn();

  const int* dims = exporter->GetDataDimensions();
  const int cmp = exporter->GetDataNumberOfScalarComponents();

  image output(dims[0], dims[1], cmp);
  exporter->Export(output.getContent());

  return output;
}

//----------------------------------------------------------------------------
std::shared_ptr<video_frame> window_impl::getVideoFrame()
{
#ifdef F3D_MODULE_FFMPEG
  const std::shared_ptr<video_frame_ffmpeg> frame =
    std::make_shared<video_frame_ffmpeg>(this->getWidth(), this->getHeight());

  this->Internals->Renderer->CaptureVideoFrame(
    frame->GetYPlane(), frame->GetUPlane(), frame->GetVPlane());

  return std::static_pointer_cast<video_frame>(frame);
#else
  throw video_frame::invalid_frame_exception(
    "Video frame capture is not supported, please build f3d with FFMPEG support");
#endif
}

//----------------------------------------------------------------------------
window& window_impl::setUseHDRICache(bool use)
{
  this->Internals->Renderer->SetUseCache(use);
  return *this;
}

//----------------------------------------------------------------------------
window& window_impl::setShaderUniforms(const std::map<std::string, std::vector<float>>& uniforms)
{
  this->Internals->Renderer->SetFinalShaderUniforms(uniforms);
  return *this;
}

//----------------------------------------------------------------------------
void window_impl::SetImporter(vtkF3DMetaImporter* importer)
{
  this->Internals->Renderer->SetImporter(importer);
}

//----------------------------------------------------------------------------
void window_impl::SetCachePath(const fs::path& cachePath)
{
  try
  {
    if (cachePath.empty())
    {
      throw engine::cache_exception("Provided cache path is empty");
    }

    // create directories if they do not exist
    fs::create_directories(cachePath);
  }
  catch (const fs::filesystem_error& ex)
  {
    throw engine::cache_exception(std::string("Could not use cache: ") + ex.what());
  }

  this->Internals->CachePath = cachePath;
}

//----------------------------------------------------------------------------
fs::path window_impl::GetCachePath() const
{
  return this->Internals->CachePath;
}

//----------------------------------------------------------------------------
void window_impl::SetResourcesPath(const fs::path& resourcesPath)
{
  try
  {
    if (resourcesPath.empty())
    {
      throw engine::resource_exception("Provided resources path is empty");
    }

    // create directories if they do not exist
    fs::create_directories(resourcesPath);

    this->Internals->ResourcesPath = resourcesPath;

    if (this->getType() == Type::XR)
    {
#if F3D_MODULE_OPENXR
      fs::path xrActionsManifestsFolder = this->Internals->ResourcesPath / "xr_actions_manifests";
      if (!fs::exists(xrActionsManifestsFolder))
      {
        throw engine::resource_exception(
          "XR actions manifests folder does not exist: " + xrActionsManifestsFolder.string());
      }
      std::string manifestsDir = xrActionsManifestsFolder.string() + fs::path::preferred_separator;
      this->Internals->Interactor->SetXRResourcesDirectory(manifestsDir);
#endif
    }
  }
  // LCOV_EXCL_START OpenXR not tested yet
  catch (const fs::filesystem_error& ex)
  {
    throw engine::resource_exception(std::string("Could not use resources: ") + ex.what());
  }
  // LCOV_EXCL_STOP
}

//----------------------------------------------------------------------------
std::filesystem::path window_impl::GetResourcesPath() const
{
  return this->Internals->ResourcesPath;
}

//----------------------------------------------------------------------------
void window_impl::SetInteractor(interactor_impl* interactor)
{
  this->Internals->Interactor = interactor;
}

//----------------------------------------------------------------------------
void window_impl::RenderUIOnly()
{
#if F3D_MODULE_UI
  // Do only a partial render of the UI
  vtkRenderWindow* renWin = this->Internals->RenWin;
  vtkRenderer* ren = renWin->GetRenderers()->GetFirstRenderer();
  vtkInformation* info = ren->GetInformation();

  info->Set(vtkF3DRenderPass::RENDER_UI_ONLY(), 1);
  renWin->Render();
  info->Remove(vtkF3DRenderPass::RENDER_UI_ONLY());
#endif
}

//----------------------------------------------------------------------------
vtkF3DRenderer* window_impl::GetRenderer() const
{
  return this->Internals->Renderer;
}
}
