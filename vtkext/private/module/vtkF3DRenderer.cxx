#include "vtkF3DRenderer.h"
#include "F3DCheckerBoard.h"
#include "F3DColoringInfoHandler.h"
#include "F3DDefaultHDRI.h"
#include "F3DLog.h"
#include "F3DUtils.h"
#include "vtkF3DCachedLUTTexture.h"
#include "vtkF3DCachedSpecularTexture.h"
#include "vtkF3DDisplayDepthRenderPass.h"
#include "vtkF3DInteractorStyle.h"
#include "vtkF3DOpenGLGridMapper.h"
#include "vtkF3DOverlayRenderPass.h"
#include "vtkF3DPointSplatMapper.h"
#include "vtkF3DPointSplatUtilsSDF.h"
#include "vtkF3DPolyDataMapper.h"
#include "vtkF3DRenderPass.h"
#include "vtkF3DSolidBackgroundPass.h"
#include "vtkF3DUserEvents.h"
#include "vtkF3DUserRenderPass.h"

#include <vtkActor.h>
#include <vtkActorCollection.h>
#include <vtkArrowSource.h>
#include <vtkAxesActor.h>
#include <vtkBoundingBox.h>
#include <vtkCamera.h>
#include <vtkCameraOrientationRepresentation.h>
#include <vtkCameraOrientationWidget.h>
#include <vtkCameraPass.h>
#include <vtkCellData.h>
#include <vtkConeSource.h>
#include <vtkCornerAnnotation.h>
#include <vtkCullerCollection.h>
#include <vtkCylinderSource.h>
#include <vtkDiscretizableColorTransferFunction.h>
#include <vtkFloatArray.h>
#include <vtkGridAxesActor3D.h>
#include <vtkHDRReader.h>
#include <vtkImageAppendComponents.h>
#include <vtkImageData.h>
#include <vtkImageReader2.h>
#include <vtkImageReader2Factory.h>
#include <vtkLight.h>
#include <vtkLightCollection.h>
#include <vtkLightRepresentation.h>
#include <vtkLightWidget.h>
#include <vtkLineSource.h>
#include <vtkMath.h>
#include <vtkMathUtilities.h>
#include <vtkMatrix4x4.h>
#include <vtkMultiBlockDataSet.h>
#include <vtkObjectFactory.h>
#include <vtkOpaquePass.h>
#include <vtkOpenGLFXAAPass.h>
#include <vtkOpenGLFramebufferObject.h>
#include <vtkOpenGLRenderWindow.h>
#include <vtkOpenGLRenderer.h>
#include <vtkOpenGLState.h>
#include <vtkOpenGLTexture.h>
#include <vtkOrientationMarkerWidget.h>
#include <vtkOutlineSource.h>
#include <vtkPBRLUTTexture.h>
#include <vtkPNGReader.h>
#include <vtkPiecewiseFunction.h>
#include <vtkPixelBufferObject.h>
#include <vtkPointData.h>
#include <vtkPolyData.h>
#include <vtkPolyDataMapper.h>
#include <vtkProperty.h>
#include <vtkRenderWindow.h>
#include <vtkRenderWindowInteractor.h>
#include <vtkSSAAPass.h>
#include <vtkScalarBarActor.h>
#include <vtkShaderProperty.h>
#include <vtkShadowMapBakerPass.h>
#include <vtkShadowMapPass.h>
#include <vtkSkybox.h>
#include <vtkSphericalHarmonics.h>
#include <vtkTable.h>
#include <vtkTextActor.h>
#include <vtkTextProperty.h>
#include <vtkTextureObject.h>
#include <vtkToneMappingPass.h>
#include <vtkTransform.h>
#include <vtkTransformFilter.h>
#include <vtkUniforms.h>
#include <vtkVersion.h>
#include <vtkVolumeProperty.h>
#include <vtkXMLImageDataReader.h>
#include <vtkXMLImageDataWriter.h>
#include <vtkXMLMultiBlockDataWriter.h>
#include <vtkXMLTableReader.h>
#include <vtkXMLTableWriter.h>
#include <vtk_glad.h>
#include <vtksys/FStream.hxx>
#include <vtksys/MD5.h>
#include <vtksys/SystemTools.hxx>

#if F3D_MODULE_UI
#include "F3DStyle.h"
#endif

#if VTK_VERSION_NUMBER >= VTK_VERSION_CHECK(9, 5, 20251016)
#include <vtkMemoryResourceStream.h>
#endif

#if F3D_MODULE_RAYTRACING
#include <vtkOSPRayRendererNode.h>
#endif

#if F3D_MODULE_OPENXR
#include <vtkOpenXRRenderWindow.h>
#endif

#include <array>
#include <cctype>
#include <chrono>
#include <cmath>
#include <numbers>
#include <sstream>
#include <vector>

namespace
{
// Placement of the horizontal scalar bar
constexpr double ScalarBarPositionX = 0.1;
constexpr double ScalarBarPositionY = 0.01;
constexpr double ScalarBarHeight = 0.07;

// The 6 faces of a bounding box, as indices of its 8 corners
constexpr int BoxFaces[6][4] = {
  { 0, 2, 6, 4 },
  { 1, 3, 7, 5 },
  { 0, 1, 5, 4 },
  { 2, 3, 7, 6 },
  { 0, 1, 3, 2 },
  { 4, 5, 7, 6 },
};
//----------------------------------------------------------------------------
// Compute the MD5 hash of an existing file on disk
std::string ComputeFileHash(const std::string& filepath)
{
  unsigned char digest[16];
  char md5Hash[33];
  md5Hash[32] = '\0';

  const std::size_t length = vtksys::SystemTools::FileLength(filepath);
  std::vector<char> buffer(length);

  vtksys::ifstream file;
  file.open(filepath.c_str(), std::ios_base::binary);
  file.read(buffer.data(), length);

  vtksysMD5* md5 = vtksysMD5_New();
  vtksysMD5_Initialize(md5);
  vtksysMD5_Append(
    md5, reinterpret_cast<const unsigned char*>(buffer.data()), static_cast<int>(length));
  vtksysMD5_Finalize(md5, digest);
  vtksysMD5_DigestToHex(digest, md5Hash);
  vtksysMD5_Delete(md5);

  return md5Hash;
}

//----------------------------------------------------------------------------
// Download texture from the GPU to a vtkImageData
vtkSmartPointer<vtkImageData> SaveTextureToImage(
  vtkTextureObject* tex, unsigned int target, unsigned int level, unsigned int size)
{
  const unsigned int nbFaces = tex->GetTarget() == GL_TEXTURE_CUBE_MAP ? 6 : 1;
  const int type = tex->GetVTKDataType();

  vtkNew<vtkImageData> img;
  img->SetDimensions(size, size, nbFaces);
  img->AllocateScalars(type, tex->GetComponents());

  tex->GetContext()->GetState()->PushFramebufferBindings();

  vtkNew<vtkOpenGLFramebufferObject> fbo;
  fbo->SetContext(tex->GetContext());
  fbo->Bind();

  for (unsigned int i = 0; i < nbFaces; i++)
  {
    fbo->RemoveColorAttachment(0);
    fbo->AddColorAttachment(0, tex, 0, target + i, level);
    fbo->ActivateReadBuffer(0);
    fbo->StartNonOrtho(size, size);

    glReadPixels(0, 0, size, size, tex->GetFormat(type, tex->GetComponents(), false),
      tex->GetDataType(type), img->GetScalarPointer(0, 0, i));
  }

  tex->GetContext()->GetState()->PopFramebufferBindings();

  return img;
}

//----------------------------------------------------------------------------
// TODO : add this function in a utils file for rendering in VTK directly
vtkSmartPointer<vtkTexture> GetTexture(const fs::path& filePath, bool isSRGB = false)
{
  vtkSmartPointer<vtkTexture> texture;
  const std::string fullPath = filePath.string();
  if (!fullPath.empty())
  {
    if (!vtksys::SystemTools::FileExists(fullPath))
    {
      F3DLog::Print(F3DLog::Severity::Warning, "Texture file does not exist " + fullPath);
    }
    else
    {
      auto reader = vtkSmartPointer<vtkImageReader2>::Take(
        vtkImageReader2Factory::CreateImageReader2(fullPath.c_str()));
      if (reader)
      {
        reader->SetFileName(fullPath.c_str());
        reader->Update();
        texture = vtkSmartPointer<vtkTexture>::New();
        texture->SetInputConnection(reader->GetOutputPort());
        if (isSRGB)
        {
          texture->UseSRGBColorSpaceOn();
        }
        texture->InterpolateOn();
        texture->SetColorModeToDirectScalars();
        return texture;
      }
      else
      {
        F3DLog::Print(F3DLog::Severity::Warning, "Cannot open texture file " + fullPath);
      }
    }
  }

  return texture;
}
//----------------------------------------------------------------------------
// Evaluate a plane against a point if the result is >= 0 it means "inside".
double EvaluatePlane(const double plane[4], const std::array<double, 3> point)
{
  return plane[0] * point[0] + plane[1] * point[1] + plane[2] * point[2] + plane[3];
}
//----------------------------------------------------------------------------
// Clip a bounding box against a plane and keep the part where EvaluatePlane >=0
std::vector<std::array<double, 3>> ClipBoundingBoxByPlane(
  const double plane[4], const std::vector<std::array<double, 3>>& points)
{
  std::vector<std::array<double, 3>> result;
  size_t pointsSize = points.size();

  for (size_t i = 0; i < pointsSize; i++)
  {
    std::array<double, 3> currPoint = points[i];
    std::array<double, 3> nextPoint = points[(i + 1) % pointsSize];

    const double dCurr = EvaluatePlane(plane, currPoint);
    const double dNext = EvaluatePlane(plane, nextPoint);

    const bool currInside = dCurr >= 0.0;
    const bool nextInside = dNext >= 0.0;
    if (currInside)
    {
      result.push_back(currPoint);
    }
    if (nextInside != currInside)
    {
      const double t = dCurr / (dCurr - dNext);
      result.push_back({ currPoint[0] + t * (nextPoint[0] - currPoint[0]),
        currPoint[1] + t * (nextPoint[1] - currPoint[1]),
        currPoint[2] + t * (nextPoint[2] - currPoint[2]) });
    }
  }
  return result;
}
}

//----------------------------------------------------------------------------
vtkStandardNewMacro(vtkF3DRenderer);

//----------------------------------------------------------------------------
vtkF3DRenderer::vtkF3DRenderer()
{
  this->Cullers->RemoveAllItems();
  this->AutomaticLightCreationOff();
  this->SetClippingRangeExpansion(0.99);

  // Create cached texture
  this->EnvMapLookupTable = vtkSmartPointer<vtkF3DCachedLUTTexture>::New();
  this->EnvMapPrefiltered = vtkSmartPointer<vtkF3DCachedSpecularTexture>::New();
  this->EnvMapPrefiltered->HalfPrecisionOff();

  this->SkyboxActor->SetProjection(vtkSkybox::Sphere);
  this->SkyboxActor->VisibilityOff();

#if VTK_VERSION_NUMBER >= VTK_VERSION_CHECK(9, 7, 20261016)
  vtkNew<vtkInformation> keys;
  keys->Set(vtkShadowMapBakerPass::OCCLUDER(), 0);
  keys->Set(vtkShadowMapPass::RECEIVER(), 0);
  this->SkyboxActor->SetPropertyKeys(keys);
#endif

  // Make sure an active camera is available on the renderer
  this->GetActiveCamera();
}

//----------------------------------------------------------------------------
vtkF3DRenderer::~vtkF3DRenderer() = default;

//----------------------------------------------------------------------------
void vtkF3DRenderer::ReleaseGraphicsResources(vtkWindow* w)
{
  if (this->Timer != 0)
  {
    glDeleteQueries(1, &this->Timer);
    this->Timer = 0;
  }

  this->UIActor->ReleaseGraphicsResources(w);
  this->FrameCapture->ReleaseGraphicsResources(w);

  this->Superclass::ReleaseGraphicsResources(w);
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::Initialize()
{
  this->OriginalLightIntensities.clear();
  this->RemoveAllViewProps();
  this->RemoveAllLights();

  this->ImporterTimeStamp = 0;
  this->ImporterUpdateTimeStamp = 0;

  this->AddViewProp(this->ScalarBarActor);
  this->AddActor(this->GridActor);
  this->AddActor(this->SkyboxActor);
  this->AddActor(this->UIActor);

#if !defined(F3D_USE_GLES)
  // Add the grid axes actor if already initialized
  if (this->GridAxesActor != nullptr)
  {
    this->AddActor(this->GridAxesActor);
  }
#endif

  this->GridConfigured = false;
  this->CheatSheetConfigured = false;
  this->ActorsPropertiesConfigured = false;
  this->RenderPassesConfigured = false;
  this->LightIntensitiesConfigured = false;
  this->TextActorsConfigured = false;
  this->MetaDataConfigured = false;
  this->HDRITextureConfigured = false;
  this->HDRILUTConfigured = false;
  this->HDRISphericalHarmonicsConfigured = false;
  this->HDRISpecularConfigured = false;
  this->HDRISkyboxConfigured = false;

  this->GridInfo = "";

  this->ScalarBarActor->VisibilityOff();

  this->ExpandingRangeSet = false;

  this->ColorTransferFunctionConfigured = false;
  this->OpacityTransferFunctionConfigured = false;
  this->ColoringMappersConfigured = false;
  this->ColoringPointSpritesMappersConfigured = false;
  this->VolumePropsAndMappersConfigured = false;
  this->ScalarBarActorConfigured = false;
  this->CheatSheetConfigured = false;
  this->ColoringConfigured = false;
  this->PointSpritesConfigured = false;
  this->NormalGlyphsConfigured = false;

  // create ImGui context if F3D_MODULE_UI is enabled
  this->UIActor->Initialize(vtkOpenGLRenderWindow::SafeDownCast(this->RenderWindow));

#if VTK_VERSION_NUMBER >= VTK_VERSION_CHECK(9, 5, 20251001)
  // create a window resize callback for axis
  vtkNew<vtkCallbackCommand> modernAxisWidgetResizeCallback;
  modernAxisWidgetResizeCallback->SetClientData(this);
  modernAxisWidgetResizeCallback->SetCallback(
    [](vtkObject* const, unsigned long, void* clientData, void*)
    {
      vtkF3DRenderer* self = static_cast<vtkF3DRenderer*>(clientData);
      self->UpdateAxisWidgetSize();
    });
  this->RenderWindow->AddObserver(vtkCommand::WindowResizeEvent, modernAxisWidgetResizeCallback);
#endif

#if VTK_VERSION_NUMBER >= VTK_VERSION_CHECK(9, 7, 20260729)
  // create a dpi changed callback to rebuild UI with proper size
  vtkNew<vtkCallbackCommand> dpiChangedCallback;
  dpiChangedCallback->SetClientData(this);
  dpiChangedCallback->SetCallback(
    [](vtkObject* const, unsigned long, void* clientData, void* callData)
    {
      // Unreachable in CI
      // LCOV_EXCL_START
      vtkF3DRenderer* self = static_cast<vtkF3DRenderer*>(clientData);
      self->TextActorsConfigured = false;
      self->ConfigureTextActors();
      F3DLog::Print(
        F3DLog::Severity::Debug, "DPI changed to " + std::to_string(*static_cast<int*>(callData)));
      // LCOV_EXCL_STOP
    });
  this->RenderWindow->AddObserver(vtkCommand::DPIChangedEvent, dpiChangedCallback);
#endif

  // camera only gets updated by openxr on the first render, so we have to create the bounding box
  // and align the scene on the first render as well.
  // OpenXR not tested yet
  // LCOV_EXCL_START
  vtkNew<vtkCallbackCommand> startEventCallback;
  startEventCallback->SetClientData(this);
  startEventCallback->SetCallback(
    [](vtkObject* const, unsigned long, void* clientData, void*)
    {
      vtkF3DRenderer* self = static_cast<vtkF3DRenderer*>(clientData);
      if (!self->UseXR)
      {
        return;
      }
      vtkCamera* cam = self->GetActiveCamera();
      const vtkBoundingBox bbox = self->CreateCameraFacingBoundingBox(cam, 1.0f, 0.5f);
      if (bbox.IsValid())
      {
        double bounds[6];
        bbox.GetBounds(bounds);

        vtkNew<vtkOutlineSource> outlineSource;
        outlineSource->SetBounds(bounds);

        vtkNew<vtkPolyDataMapper> outlineMapper;
        outlineMapper->SetInputConnection(outlineSource->GetOutputPort());

        self->XRBBoxActor->SetMapper(outlineMapper);
        std::apply([&](auto r, auto g, auto b)
          { self->XRBBoxActor->GetProperty()->SetColor(r, g, b); }, F3DStyle::GetF3DRed());
        self->XRBBoxActor->GetProperty()->SetLineWidth(2.0);
        self->XRBBoxActor->GetProperty()->LightingOff();
      }

      self->XrBoundingBoxConfigured = true;
      self->AlignSceneToBounds(bbox);

      self->AxesActorConfigured = false;
      self->GridConfigured = false;
      self->UpdateActors();
    });
  this->RenderWindow->AddObserver(vtkCommand::StartEvent, startEventCallback);
  // LCOV_EXCL_STOP
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::ApplyUpDirection(const std::array<double, 3>& up)
{
  std::array<double, 3> right = { 1, 0, 0 };
  if (std::abs(vtkMath::Dot(right.data(), up.data())) > 0.999)
  {
    right = { 0, 1, 0 };
  }

  std::array<double, 3> front;
  vtkMath::Cross(right.data(), up.data(), front.data());
  vtkMath::Normalize(front.data());

  std::array<double, 3> orthRight;
  vtkMath::Cross(up.data(), front.data(), orthRight.data());
  vtkMath::Normalize(orthRight.data());

  std::ranges::copy(up, this->UpDirection);
  std::ranges::copy(orthRight, this->RightDirection);

  this->SkyboxActor->SetFloorPlane(up[0], up[1], up[2], 0.0);
  this->SkyboxActor->SetFloorRight(front[0], front[1], front[2]);

  this->SetEnvironmentUp(this->UpDirection);
  this->SetEnvironmentRight(this->RightDirection);
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::InitializeUpDirection(const std::vector<double>& upVec)
{
  assert(upVec.size() == 3);

  this->SetPendingUpDirection(upVec);
  this->ConfigureUpDirection();

  double pos[3];
  vtkMath::Cross(this->UpDirection, this->RightDirection, pos);
  vtkMath::MultiplyScalar(pos, -1.0);

  vtkCamera* cam = this->GetActiveCamera();
  cam->SetFocalPoint(0.0, 0.0, 0.0);
  cam->SetPosition(pos);
  cam->SetViewUp(this->UpDirection);
  this->UpDirectionConfigured = true;
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetPendingUpDirection(const std::vector<double>& upVec)
{
  assert(upVec.size() == 3);

  std::array<double, 3> up = { upVec[0], upVec[1], upVec[2] };

  constexpr double e = 1e-8;
  if (std::abs(up[0]) < e && std::abs(up[1]) < e && std::abs(up[2]) < e)
  {
    up = { 0.0, 1.0, 0.0 };
  }

  vtkMath::Normalize(up.data());

  if (vtkMathUtilities::FuzzyCompare(up[0], this->PendingUpDirection[0]) &&
    vtkMathUtilities::FuzzyCompare(up[1], this->PendingUpDirection[1]) &&
    vtkMathUtilities::FuzzyCompare(up[2], this->PendingUpDirection[2]))
  {
    return;
  }

  std::ranges::copy(up, this->PendingUpDirection);
  this->UpDirectionConfigured = false;
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::ConfigureUpDirection()
{
  std::array<double, 3> newUp = { this->PendingUpDirection[0], this->PendingUpDirection[1],
    this->PendingUpDirection[2] };
  std::array<double, 3> oldUp = { this->UpDirection[0], this->UpDirection[1],
    this->UpDirection[2] };

  std::array<double, 3> axis;
  vtkMath::Cross(oldUp.data(), newUp.data(), axis.data());
  const double sinAngle = vtkMath::Normalize(axis.data());
  const double cosAngle = vtkMath::Dot(oldUp.data(), newUp.data());
  const double angle = std::atan2(sinAngle, cosAngle) * 180.0 / std::numbers::pi;

  vtkCamera* cam = this->GetActiveCamera();
  double foc[3];
  cam->GetFocalPoint(foc);

  vtkNew<vtkTransform> camTransform;
  camTransform->Translate(foc[0], foc[1], foc[2]);
  camTransform->RotateWXYZ(angle, axis.data());
  camTransform->Translate(-foc[0], -foc[1], -foc[2]);

  double pos[3];
  cam->GetPosition(pos);
  camTransform->TransformPoint(pos, pos);
  cam->SetPosition(pos);

  double viewUp[3];
  cam->GetViewUp(viewUp);
  camTransform->TransformVector(viewUp, viewUp);
  cam->SetViewUp(viewUp);

  this->ApplyUpDirection(newUp);

  this->GridConfigured = false;
  this->UpDirectionConfigured = true;
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::ConfigureRenderPasses()
{
  // clean up previous pass
  vtkRenderPass* pass = this->GetPass();
  if (pass)
  {
    pass->ReleaseGraphicsResources(this->RenderWindow);
  }

  vtkNew<vtkF3DRenderPass> newPass;
#if F3D_MODULE_RAYTRACING
  newPass->SetUseRaytracing(this->CurrentRenderingMode == RenderingMode::OSPRAY);
#endif
#if F3D_MODULE_ANARI
  newPass->SetUseAnari(this->CurrentRenderingMode == RenderingMode::ANARI);
  newPass->SetAnariLibrary(this->AnariLibrary);
#endif
  newPass->SetUseSSAOPass(this->UseSSAOPass);
  newPass->SetUseBlurBackground(this->UseBlurBackground);
  newPass->SetCircleOfConfusionRadius(this->CircleOfConfusionRadius);
  newPass->SetForceOpaqueBackground(this->HDRISkyboxVisible);
  newPass->SetArmatureVisible(this->ArmatureVisible);
  newPass->SetRenderReflection(this->GridVisible && this->GridReflection > 0.0);
  newPass->SetXRMode(this->UseXR);
  newPass->SetRenderShadows(this->UseShadows);
  newPass->SetShadowExponentialConstant(this->ShadowExponentialConstant);
  newPass->SetShadowResolution(this->ShadowResolution);

  double bounds[6];
  this->ComputeVisiblePropBounds(bounds);
  newPass->SetBounds(bounds);

  // Image post processing passes
  vtkSmartPointer<vtkRenderPass> renderingPass = newPass;

  if (this->DisplayDepth)
  {
    // discard vtkF3DRenderPass if displaying depth
    const vtkNew<vtkOpaquePass> opaqueP;
    vtkNew<vtkCameraPass> camP;
    vtkNew<vtkF3DDisplayDepthRenderPass> depthP;
    camP->SetDelegatePass(opaqueP);
    depthP->SetDelegatePass(camP);
    if (this->Coloring == vtkF3DRenderer::ColoringMode::SCIVIS)
    {
      this->ConfigureColoringAndVisibilities();
      depthP->SetColorMap(this->ColorTransferFunction);
    }
    renderingPass = depthP;
  }

  if (this->AntiAliasingModeEnabled == vtkF3DRenderer::AntiAliasingMode::SSAA)
  {
    vtkNew<vtkSSAAPass> ssaaP;
    ssaaP->SetColorFormat(vtkTextureObject::Float16);
    ssaaP->SetDelegatePass(renderingPass);
    renderingPass = ssaaP;
  }

  if (this->UseToneMappingPass)
  {
    vtkNew<vtkToneMappingPass> toneP;
    toneP->SetToneMappingType(vtkToneMappingPass::NeutralPBR);
    toneP->SetDelegatePass(renderingPass);
    renderingPass = toneP;
  }

  if (!this->HDRISkyboxVisible)
  {
    // if the background is transparent, we need to blend the result to the RGB background
    // before it goes through the next passes
    vtkNew<vtkF3DSolidBackgroundPass> bgPass;
    bgPass->SetDelegatePass(renderingPass);
    renderingPass = bgPass;
  }

  if (this->AntiAliasingModeEnabled == vtkF3DRenderer::AntiAliasingMode::FXAA)
  {
    vtkNew<vtkOpenGLFXAAPass> fxaaP;
    fxaaP->SetDelegatePass(renderingPass);
    renderingPass = fxaaP;
  }

  if (this->FinalShader.has_value())
  {
    // basic validation
    if (this->FinalShader.value().find("pixel") != std::string::npos)
    {
      vtkNew<vtkF3DUserRenderPass> userP;
      userP->SetUserShader(this->FinalShader.value().c_str());
      userP->SetDelegatePass(renderingPass);
      renderingPass = userP;
    }
    else
    {
      F3DLog::Print(
        F3DLog::Severity::Warning, "Final shader must define a function named \"pixel\"");
    }
  }

  if (!this->UseXR)
  {
    vtkNew<vtkF3DOverlayRenderPass> overlayP;
    overlayP->SetDelegatePass(renderingPass);
    renderingPass = overlayP;
  }

  this->SetPass(renderingPass);

#if F3D_MODULE_RAYTRACING
  vtkOSPRayRendererNode::SetRendererType("pathtracer", this);
  vtkOSPRayRendererNode::SetSamplesPerPixel(this->RaytracingSamples, this);
  vtkOSPRayRendererNode::SetEnableDenoiser(this->UseRaytracingDenoiser, this);
  vtkOSPRayRendererNode::SetDenoiserThreshold(0, this);
  vtkOSPRayRendererNode::SetCompositeOnGL(0, this);

  vtkOSPRayRendererNode::BackgroundMode mode = vtkOSPRayRendererNode::Backplate;
  if (this->GetUseImageBasedLighting())
  {
    mode = vtkOSPRayRendererNode::Both;
  }
  vtkOSPRayRendererNode::SetBackgroundMode(mode, this);
#else
  if ((this->CurrentRenderingMode == RenderingMode::OSPRAY) || this->UseRaytracingDenoiser)
  {
    F3DLog::Print(F3DLog::Severity::Warning,
      "Raytracing options can't be used if F3D has not been built with raytracing");
  }
#endif
  this->RenderPassesConfigured = true;
}

//----------------------------------------------------------------------------
std::string vtkF3DRenderer::GetSceneDescription()
{
  std::string descr;

  std::stringstream stream;

  // Bounding box
  double bounds[6];
  this->ComputeVisiblePropBounds(bounds);

  stream << "Scene bounding box: "                                //
         << bounds[0] << " \u2264 x \u2264 " << bounds[1] << ", " //
         << bounds[2] << " \u2264 y \u2264 " << bounds[3] << ", " //
         << bounds[4] << " \u2264 z \u2264 " << bounds[5] << "\n\n";

  // Camera Info
  vtkCamera* cam = this->GetActiveCamera();
  double position[3];
  double focal[3];
  double up[3];
  cam->GetPosition(position);
  cam->GetFocalPoint(focal);
  cam->GetViewUp(up);

  stream << "Camera position: " << position[0] << ", " << position[1] << ", " << position[2] << "\n"
         << "Camera focal point: " << focal[0] << ", " << focal[1] << ", " << focal[2] << "\n"
         << "Camera view up: " << up[0] << ", " << up[1] << ", " << up[2] << "\n"
         << "Camera view angle: " << cam->GetViewAngle() << "\n\n";
  descr += stream.str();

  // Grid Info
  if (this->GridVisible)
  {
    descr += this->GridInfo;
  }
  return descr;
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::UpdateAxisWidgetSize()
{
#if VTK_VERSION_NUMBER >= VTK_VERSION_CHECK(9, 5, 20251001)
  if (this->ModernAxisRepresentation)
  {
    const int* size = this->GetSize();
    // Maintain the axis widget size proportional (15%) to the shortest viewport dimension.
    const int widgetSize = static_cast<int>(std::min(size[0], size[1]) * 0.15);
    this->ModernAxisRepresentation->SetSize(widgetSize, widgetSize);
  }
#endif
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::ShowAxis(bool show)
{
  // Dynamic visible axis
  // XXX this could be handled in UpdateActors
  // but it is not needed as axis actor is not impacted by
  // by any other parameters and require special
  // care when destructing this renderer
  if (this->AxisVisible != show)
  {
#if VTK_VERSION_NUMBER >= VTK_VERSION_CHECK(9, 5, 20251001)
    this->ModernAxisWidget = nullptr;
    this->ModernAxisRepresentation = nullptr;
    this->AxesActorConfigured = false;
#else
    this->AxisWidget = nullptr;
#endif
    if (show)
    {
      // Needs https://gitlab.kitware.com/vtk/vtk/-/merge_requests/12489
#if VTK_VERSION_NUMBER >= VTK_VERSION_CHECK(9, 5, 20251001)
      this->ModernAxisWidget = vtkSmartPointer<vtkCameraOrientationWidget>::New();
      this->ModernAxisRepresentation = vtkSmartPointer<vtkCameraOrientationRepresentation>::New();
      this->ModernAxisRepresentation->SetRenderer(this);
      this->ModernAxisRepresentation->AnchorToLowerRight();
      this->ModernAxisRepresentation->ContainerVisibilityOn();
      this->ModernAxisRepresentation->GetPadding(this->ModernAxisBasePadding);

#if F3D_MODULE_UI
      auto containerProperty = this->ModernAxisRepresentation->GetContainerProperty();
      containerProperty->SetOpacity(this->ModernAxisBackdropOpacity);
      const auto [r, g, b] = F3DStyle::GetF3DBlack();
      containerProperty->SetColor(r, g, b);
#endif

      this->ModernAxisWidget->SetRepresentation(this->ModernAxisRepresentation);

      this->ModernAxisWidget->SetParentRenderer(this);
      this->ModernAxisWidget->SetKeyPressActivation(false);
      this->ModernAxisWidget->SetProcessEvents(false);
      this->ModernAxisWidget->On();

      this->UpdateAxisWidgetSize();
#else
      assert(this->RenderWindow->GetInteractor());
      vtkNew<vtkAxesActor> axes;
      this->AxisWidget = vtkSmartPointer<vtkOrientationMarkerWidget>::New();
      this->AxisWidget->SetOrientationMarker(axes);
      this->AxisWidget->SetInteractor(this->RenderWindow->GetInteractor());
      this->AxisWidget->SetViewport(0.85, 0.0, 1.0, 0.15);
      this->AxisWidget->On();
      this->AxisWidget->InteractiveOff();
      this->AxisWidget->SetKeyPressActivation(false);
#endif
    }

    this->AxisVisible = show;
    this->RenderPassesConfigured = false;
    this->CheatSheetConfigured = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::ConfigureAxesActor()
{
#if VTK_VERSION_NUMBER >= VTK_VERSION_CHECK(9, 5, 20251001)
  this->ModernAxisRepresentation->SetXAxisColor(this->ColorAxisX);
  this->ModernAxisRepresentation->SetYAxisColor(this->ColorAxisY);
  this->ModernAxisRepresentation->SetZAxisColor(this->ColorAxisZ);
  this->AxesActorConfigured = true;
#endif
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetGridAbsolute(bool absolute)
{
  if (this->GridAbsolute != absolute)
  {
    this->GridAbsolute = absolute;
    this->GridConfigured = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetGridUnitSquare(const std::optional<double>& unitSquare)
{
  if (this->GridUnitSquare != unitSquare)
  {
    this->GridUnitSquare = unitSquare;
    this->GridConfigured = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetGridScale(double scale)
{
  if (this->GridScale != scale)
  {
    this->GridScale = scale;
    this->GridConfigured = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetGridSubdivisions(int subdivisions)
{
  if (this->GridSubdivisions != subdivisions)
  {
    this->GridSubdivisions = subdivisions;
    this->GridConfigured = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetGridColor(const std::vector<double>& color)
{
  assert(color.size() == 3);

  if (this->GridColor[0] != color[0] || this->GridColor[1] != color[1] ||
    this->GridColor[2] != color[2])
  {
    this->GridColor[0] = color[0];
    this->GridColor[1] = color[1];
    this->GridColor[2] = color[2];
    this->GridConfigured = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetGridOpacity(const double opacity)
{
  if (this->GridOpacity != opacity)
  {
    this->GridOpacity = opacity;
    this->GridConfigured = false;
    this->RenderPassesConfigured = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetGridReflection(const double strength)
{
  if (this->GridReflection != strength)
  {
    this->GridReflection = strength;
    this->GridConfigured = false;
    this->RenderPassesConfigured = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetGridShadow(const double strength)
{
  if (this->GridShadow != strength)
  {
    this->GridShadow = strength;
    this->GridConfigured = false;
    this->RenderPassesConfigured = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetShadows(bool use)
{
  if (this->UseShadows != use)
  {
    this->UseShadows = use;
    this->RenderPassesConfigured = false;
    this->GridConfigured = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetShadowExponentialConstant(double constant)
{
  if (this->ShadowExponentialConstant != constant)
  {
    this->ShadowExponentialConstant = constant;
    this->RenderPassesConfigured = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetShadowResolution(int resolution)
{
  if (this->ShadowResolution != resolution)
  {
    this->ShadowResolution = resolution;
    this->RenderPassesConfigured = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetAxesColor(const std::vector<double>& colorXAxis,
  const std::vector<double>& colorYAxis, const std::vector<double>& colorZAxis)
{
  assert(colorXAxis.size() == 3 && colorYAxis.size() == 3 && colorZAxis.size() == 3);

  if (!std::ranges::equal(colorXAxis, this->ColorAxisX) ||
    !std::ranges::equal(colorYAxis, this->ColorAxisY) ||
    !std::ranges::equal(colorZAxis, this->ColorAxisZ))
  {
    std::ranges::copy(colorXAxis, this->ColorAxisX);
    std::ranges::copy(colorYAxis, this->ColorAxisY);
    std::ranges::copy(colorZAxis, this->ColorAxisZ);
    this->GridConfigured = false;
    this->AxesActorConfigured = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::ShowGrid(bool show)
{
  if (this->GridVisible != show)
  {
    this->GridVisible = show;
    this->RenderPassesConfigured = false;
    this->GridConfigured = false;
    this->CheatSheetConfigured = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::ConfigureGridUsingCurrentActors()
{
  // Configure grid using visible prop bounds and actors
  // Also initialize GridInfo
  bool show = this->GridVisible;
  if (show)
  {
    const double* up = this->GetEnvironmentUp();
    const double* right = this->GetEnvironmentRight();
    double front[3];
    vtkMath::Cross(right, up, front);

    vtkNew<vtkMatrix4x4> upMatrix;
    // clang-format off
    const double m[16] = {
      right[0], right[1], right[2], 0,
      up[0], up[1], up[2], 0,
      front[0], front[1], front[2], 0,
      0, 0, 0, 1,
    };
    // clang-format on
    upMatrix->DeepCopy(m);
    vtkNew<vtkMatrix4x4> upMatrixInv;
    upMatrixInv->DeepCopy(upMatrix);
    upMatrixInv->Transpose(); // matrix is orthonormal, no need to use `Invert()`

    const vtkBoundingBox bbox = this->ComputeVisiblePropOrientedBounds(upMatrix);

    if (!bbox.IsValid())
    {
      show = false;
    }
    else
    {
      const double diag = bbox.GetDiagonalLength();

      double tmpUnitSquare;
      if (this->GridUnitSquare.has_value())
      {
        tmpUnitSquare = this->GridUnitSquare.value();
      }
      else
      {
        tmpUnitSquare = pow(10.0, round(log10(diag * 0.1)));
      }

      double center[4] = { 0, 0, 0, 1 };
      bbox.GetCenter(center);

      double downShift = 0;
      if (this->GridAbsolute)
      {
        downShift += vtkMath::Dot(up, upMatrixInv->MultiplyDoublePoint(center));
      }
      else
      {
        // a small margin is added to the size to avoid z-fighting if large translucent
        // triangles are exactly aligned with the grid bounds
        constexpr double margin = 0.0001;
        downShift += bbox.GetLength(1) / 2 + margin;
      }

      double* gridPos = upMatrixInv->MultiplyDoublePoint(center);
      double delta[3];
      this->GetEnvironmentUp(delta);
      vtkMath::MultiplyScalar(delta, downShift);
      vtkMath::Subtract(gridPos, delta, gridPos);

      std::stringstream stream;
      stream << "Using grid unit square size = " << tmpUnitSquare << "\n"
             << "Grid origin set to [" << gridPos[0] << ", " << gridPos[1] << ", " << gridPos[2]
             << "]\n\n";
      this->GridInfo = stream.str();

      this->GridMapper->SetFadeDistance(diag);
      this->GridMapper->SetUnitSquare(tmpUnitSquare * this->GridScale);
      this->GridMapper->SetSubdivisions(this->GridSubdivisions);
      this->GridMapper->SetLineOpacity(this->GridOpacity);
      this->GridMapper->SetReflectionStrength(this->GridReflection);
      this->GridMapper->SetShadowStrength(this->UseShadows ? this->GridShadow : 0.0);

      if (this->GridAbsolute)
      {
        this->GridMapper->SetOriginOffset(-center[0], -center[1], -center[2]);
      }

      double orientation[3];
      vtkTransform::GetOrientation(orientation, upMatrixInv);
      this->GridActor->SetOrientation(orientation);
      this->GridActor->SetPosition(gridPos);

      this->GridActor->GetProperty()->SetColor(this->GridColor);

      const auto factor = [](const double* v, const double x, const double y, const double z)
      {
        const double ref[3] = { x, y, z };
        return std::abs(vtkMath::Dot(v, ref));
      };
      const double fX1 = factor(right, 1, 0, 0);
      const double fY1 = factor(right, 0, 1, 0);
      const double fZ1 = factor(right, 0, 0, 1);
      const double fX2 = factor(front, 1, 0, 0);
      const double fY2 = factor(front, 0, 1, 0);
      const double fZ2 = factor(front, 0, 0, 1);
      const double f1 = fX1 + fY1 + fZ1;
      const double f2 = fX2 + fY2 + fZ2;

      this->GridMapper->SetAxis1Color( //
        (this->ColorAxisX[0] * fX1 + this->ColorAxisY[0] * fY1 + this->ColorAxisZ[0] * fZ1) / f1,
        (this->ColorAxisX[1] * fX1 + this->ColorAxisY[1] * fY1 + this->ColorAxisZ[1] * fZ1) / f1,
        (this->ColorAxisX[2] * fX1 + this->ColorAxisY[2] * fY1 + this->ColorAxisZ[2] * fZ1) / f1,
        1);
      this->GridMapper->SetAxis2Color( //
        (this->ColorAxisX[0] * fX2 + this->ColorAxisY[0] * fY2 + this->ColorAxisZ[0] * fZ2) / f2,
        (this->ColorAxisX[1] * fX2 + this->ColorAxisY[1] * fY2 + this->ColorAxisZ[1] * fZ2) / f2,
        (this->ColorAxisX[2] * fX2 + this->ColorAxisY[2] * fY2 + this->ColorAxisZ[2] * fZ2) / f2,
        1);

#if VTK_VERSION_NUMBER >= VTK_VERSION_CHECK(9, 7, 20261016)
      vtkNew<vtkInformation> keys;
      keys->Set(vtkShadowMapBakerPass::OCCLUDER(), 0);
      keys->Set(vtkShadowMapPass::RECEIVER(), 1);
      this->GridActor->SetPropertyKeys(keys);
#endif

      this->GridActor->ForceTranslucentOn();
      this->GridActor->SetMapper(this->GridMapper);
      this->GridActor->UseBoundsOff();
      this->GridActor->PickableOff();
      this->GridConfigured = true;
    }
  }

  this->GridActor->SetVisibility(show);
  this->ResetCameraClippingRange();
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::ShowAxesGrid([[maybe_unused]] bool show)
{
  if (this->AxesGridVisible != show)
  {
    this->AxesGridVisible = show;
    this->RenderPassesConfigured = false;
    this->GridAxesConfigured = false;
    this->CheatSheetConfigured = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::ConfigureGridAxesUsingCurrentActors()
{
#ifdef F3D_USE_GLES
  if (this->AxesGridVisible)
  {
    F3DLog::Print(F3DLog::Severity::Warning, "Grid axes are not supported on OpenGL ES, ignoring.");
  }
#else
  bool show = this->AxesGridVisible;
  if (show)
  {
    const double* up = this->GetEnvironmentUp();
    const double* right = this->GetEnvironmentRight();
    double front[3];
    vtkMath::Cross(right, up, front);

    vtkNew<vtkMatrix4x4> upMatrix;
    // clang-format off
    const double m[16] = {
      right[0], right[1], right[2], 0,
      up[0], up[1], up[2], 0,
      front[0], front[1], front[2], 0,
      0, 0, 0, 1,
    };
    // clang-format on
    upMatrix->DeepCopy(m);
    vtkNew<vtkMatrix4x4> upMatrixInv;
    upMatrixInv->DeepCopy(upMatrix);
    upMatrixInv->Transpose();

    double orientation[3];
    vtkTransform::GetOrientation(orientation, upMatrixInv);
    const vtkBoundingBox bbox = this->ComputeVisiblePropOrientedBounds(upMatrix);

    if (!bbox.IsValid())
    {
      show = false;
    }
    else
    {
      if (this->GridAxesActor == nullptr)
      {
        this->GridAxesActor = vtkSmartPointer<vtkGridAxesActor3D>::New();
        this->GridAxesActor->SetUseBounds(false);
        this->AddActor(this->GridAxesActor);
      }

      this->GridAxesActor->SetOrientation(orientation);
      this->GridAxesActor->SetVisibility(true);

      double a, b, c, x, y, z;
      bbox.GetBounds(a, b, c, x, y, z);
      this->GridAxesActor->SetGridBounds(a, b, c, x, y, z);

      this->GridAxesActor->SetXTitle("X Axis");
      this->GridAxesActor->SetYTitle("Y Axis");
      this->GridAxesActor->SetZTitle("Z Axis");

      vtkNew<vtkProperty> property;
      // scaling must be applied to line width to keep it constant in screen space
      // the scaling is applied on both side of lines, which is why we multiply by 2
      property->SetLineWidth(1.0 + 2.0 * (this->GetScreenSpaceScaling() - 1.0));
      this->GridAxesActor->SetProperty(property);

      this->GridAxesConfigured = true;
    }
  }

  if (this->GridAxesActor != nullptr)
  {
    this->GridAxesActor->SetVisibility(show);
  }
#endif
}

//----------------------------------------------------------------------------
vtkBoundingBox vtkF3DRenderer::ComputeVisiblePropOrientedBounds(const vtkMatrix4x4* matrix)
{
  const auto isMatrixAxisAligned = [](const vtkMatrix4x4* m, const double tol = 1e-8)
  {
    for (size_t i = 0; i < 3; ++i)
    {
      size_t nonzerosI = 0;
      size_t nonzerosJ = 0;
      for (size_t j = 0; j < 3; ++j)
      {
        if (::abs(m->Element[i][j]) > tol)
        {
          nonzerosI++;
        }
        if (::abs(m->Element[j][i]) > tol)
        {
          nonzerosJ++;
        }
      }
      if (nonzerosI > 1 || nonzerosJ > 1)
      {
        return false;
      }
    }
    return true;
  };

  /* Use `PokeMatrix` around the call to `GetBounds()` to extend box.
   * Only gives the thightest bounds if the transformation is axis-aligned. */
  const auto extendBoxAxisAligned = [&](vtkProp3D* prop3d, vtkBoundingBox& box)
  {
    const vtkNew<vtkMatrix4x4> tmpMatrix;
    vtkMatrix4x4::Multiply4x4(matrix, prop3d->GetMatrix(), tmpMatrix);
    prop3d->PokeMatrix(tmpMatrix);

    box.AddBounds(prop3d->GetBounds());

    prop3d->PokeMatrix(nullptr);
  };

  /* Use custom logic to extend box.
   * Should give the tightest bounds even when non-axis-aligned.
   * Only implemented for `vtkPolyDataMapper`-based actors. */
  const auto extendBoxArbitrary = [&](vtkProp3D* prop3d, vtkBoundingBox& box)
  {
    vtkActor* actor = vtkActor::SafeDownCast(prop3d);
    if (actor)
    {
      vtkPolyDataMapper* polyMapper = vtkPolyDataMapper::SafeDownCast(actor->GetMapper());
      if (polyMapper)
      {
        vtkPolyData* polydata = polyMapper->GetInput();
        if (polydata)
        {
          vtkNew<vtkMatrix4x4> tmpMatrix;
          vtkMatrix4x4::Multiply4x4(matrix, actor->GetMatrix(), tmpMatrix);
          double p[4] = { 0, 0, 0, 1 };
          double q[4];
          for (vtkIdType i = 0; i < polydata->GetNumberOfPoints(); ++i)
          {
            polydata->GetPoint(i, p);
            tmpMatrix->MultiplyPoint(p, q);
            box.AddPoint(q);
          }
          return;
        }
      }
    }
    assert(false); /* custom bounds calculations not implemented for this `vtkProp3D` */
  };

  const bool isAxisAligned = isMatrixAxisAligned(matrix);
  vtkBoundingBox box;

  /* use `ComputeVisiblePropBounds()`'s logic to iterate `vtkProp3D`s contributing to the bounds */
  vtkProp* prop;
  vtkCollectionSimpleIterator pit;
  for (this->Props->InitTraversal(pit); (prop = this->Props->GetNextProp(pit));)
  {
    if (prop->GetVisibility() && prop->GetUseBounds())
    {
      const double* bounds = prop->GetBounds();
      if (bounds != nullptr && vtkMath::AreBoundsInitialized(bounds))
      {
        vtkProp3D* prop3d = vtkProp3D::SafeDownCast(prop);
        if (prop3d)
        {
          if (isAxisAligned)
          {
            extendBoxAxisAligned(prop3d, box);
          }
          else
          {
            extendBoxArbitrary(prop3d, box);
          }
        }
      }
    }
  }

  return box;
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetUseCache(bool useCache)
{
  if (this->UseCache != useCache)
  {
    this->UseCache = useCache;

    this->HasValidHDRIReader = false;
    this->HasValidHDRIHash = false;
    this->HasValidHDRITexture = false;
    this->HasValidHDRILUT = false;
    this->HasValidHDRISH = false;
    this->HasValidHDRISpec = false;

    this->HDRIReaderConfigured = false;
    this->HDRIHashConfigured = false;
    this->HDRITextureConfigured = false;
    this->HDRILUTConfigured = false;
    this->HDRISphericalHarmonicsConfigured = false;
    this->HDRISpecularConfigured = false;
  }
}

//----------------------------------------------------------------------------
// OpenXR not tested yet
// LCOV_EXCL_START
vtkBoundingBox vtkF3DRenderer::CreateCameraFacingBoundingBox(
  vtkCamera* camera, double scale, double distance)
{
  if (this->XrBoundingBoxConfigured)
  {
    return {};
  }

  double position[3];
  double focalPoint[3];

  camera->GetPosition(position);
  camera->GetFocalPoint(focalPoint);

  double forward[3] = { focalPoint[0] - position[0], 0.0f, focalPoint[2] - position[2] };
  vtkMath::Normalize(forward);

  double right[3];
  const double worldUp[3] = { 0.0, 1.0, 0.0 };
  vtkMath::Cross(worldUp, forward, right);
  vtkMath::Normalize(right);

  double up[3];
  vtkMath::Cross(forward, right, up);
  vtkMath::Normalize(up);

  const double center[3] = { position[0] + forward[0] * distance, position[1] - scale * 0.5,
    position[2] + forward[2] * distance };

  vtkBoundingBox bbox;
  const double halfScale = scale * 0.5;

  for (const double dx : { -halfScale, halfScale })
  {
    for (const double dy : { -halfScale, halfScale })
    {
      for (const double dz : { -halfScale, halfScale })
      {
        double point[3] = {
          center[0] + right[0] * dx + up[0] * dy + forward[0] * dz,
          center[1] + right[1] * dx + up[1] * dy + forward[1] * dz,
          center[2] + right[2] * dx + up[2] * dy + forward[2] * dz,
        };
        bbox.AddPoint(point);
      }
    }
  }

  return bbox;
}
// LCOV_EXCL_STOP

//----------------------------------------------------------------------------
// OpenXR not tested yet
// LCOV_EXCL_START
void vtkF3DRenderer::AlignSceneToBounds(const vtkBoundingBox& bounds)
{
  if (!bounds.IsValid() || !this->Importer)
  {
    return;
  }

  const double* up = this->GetEnvironmentUp();
  const double* right = this->GetEnvironmentRight();
  double front[3];
  vtkMath::Cross(right, up, front);

  vtkNew<vtkMatrix4x4> upMatrix;
  const double m[16] = {
    right[0], right[1], right[2],
    0, //
    up[0], up[1], up[2],
    0, //
    front[0], front[1], front[2],
    0, //
    0, 0, 0,
    1, //
  };
  upMatrix->DeepCopy(m);
  vtkNew<vtkMatrix4x4> upMatrixInv;
  upMatrixInv->DeepCopy(upMatrix);
  upMatrixInv->Transpose();

  double orientation[3];
  vtkTransform::GetOrientation(orientation, upMatrixInv);
  const vtkBoundingBox sourceBounds = this->ComputeVisiblePropOrientedBounds(upMatrix);

  if (!sourceBounds.IsValid())
  {
    return;
  }

  double sourceCenter[3];
  sourceBounds.GetCenter(sourceCenter);

  double targetCenter[3];
  bounds.GetCenter(targetCenter);

  const double sourceLengths[3] = {
    sourceBounds.GetLength(0),
    sourceBounds.GetLength(1),
    sourceBounds.GetLength(2),
  };
  const double targetLengths[3] = {
    bounds.GetLength(0),
    bounds.GetLength(1),
    bounds.GetLength(2),
  };

  double scale = 1.0;
  bool scaleInitialized = false;
  for (int i = 0; i < 3; ++i)
  {
    if (sourceLengths[i] <= 0.0)
    {
      continue;
    }

    const double ratio = targetLengths[i] / sourceLengths[i];
    if (!scaleInitialized)
    {
      scale = ratio;
      scaleInitialized = true;
    }
    else
    {
      scale = std::min(scale, ratio);
    }
  }

  vtkPropCollection* props = this->GetViewProps();
  props->InitTraversal();

  while (vtkProp* prop = props->GetNextProp())
  {
    vtkProp3D* prop3D = vtkProp3D::SafeDownCast(prop);
    if (!prop3D)
    {
      continue;
    }

    if (prop3D == this->GridActor || prop3D == this->XRBBoxActor || vtkSkybox::SafeDownCast(prop3D))
    {
      continue;
    }

    if (vtkGridAxesActor3D::SafeDownCast(prop3D))
    {
      continue;
    }

    prop3D->SetPosition(targetCenter[0], targetCenter[1], targetCenter[2]);
    prop3D->SetScale(scale, scale, scale);
  }
}
// LCOV_EXCL_STOP

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetHDRIFile(const std::optional<fs::path>& hdriFile)
{
  std::string hdriFileStr;
  if (hdriFile.has_value())
  {
    hdriFileStr = hdriFile.value().string();
  }

  // Check HDRI is different than current one
  if (this->HDRIFile != hdriFileStr)
  {
    this->HDRIFile = hdriFileStr;

    this->TextActorsConfigured = false;
    this->RenderPassesConfigured = false;

    this->HasValidHDRIReader = false;
    this->HasValidHDRIHash = false;
    this->HasValidHDRITexture = false;
    this->HasValidHDRISH = false;
    this->HasValidHDRISpec = false;

    this->HDRIReaderConfigured = false;
    this->HDRIHashConfigured = false;
    this->HDRITextureConfigured = false;
    this->HDRISphericalHarmonicsConfigured = false;
    this->HDRISpecularConfigured = false;
    this->HDRISkyboxConfigured = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetUseImageBasedLighting(bool use)
{
  if (use != this->GetUseImageBasedLighting())
  {
    this->Superclass::SetUseImageBasedLighting(use);

    this->HDRIReaderConfigured = false;
    this->HDRIHashConfigured = false;
    this->HDRITextureConfigured = false;
    this->HDRILUTConfigured = false;
    this->HDRISphericalHarmonicsConfigured = false;
    this->HDRISpecularConfigured = false;

    this->RenderPassesConfigured = false;
    this->CheatSheetConfigured = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetCachePath(const std::string& cachePath)
{
  if (this->CachePath != cachePath)
  {
    this->CachePath = cachePath;
    this->TextActorsConfigured = false;
    this->RenderPassesConfigured = false;

    this->HasValidHDRILUT = false;
    this->HasValidHDRISH = false;
    this->HasValidHDRISpec = false;

    this->HDRILUTConfigured = false;
    this->HDRISphericalHarmonicsConfigured = false;
    this->HDRISpecularConfigured = false;

    if (this->HasValidHDRIHash)
    {
      this->CreateCacheDirectory();
    }
  }
}

//----------------------------------------------------------------------------
bool vtkF3DRenderer::CheckForSHCache(std::string& path)
{
  if (!this->UseCache)
  {
    return false;
  }
  assert(this->HasValidHDRIHash);
  path = this->CachePath + "/" + this->HDRIHash + "/sh.vtt";
  return vtksys::SystemTools::FileExists(path, true);
}

//----------------------------------------------------------------------------
bool vtkF3DRenderer::CheckForSpecCache(std::string& path)
{
  if (!this->UseCache)
  {
    return false;
  }
  assert(this->HasValidHDRIHash);
  path = this->CachePath + "/" + this->HDRIHash + "/specular.vtm";
  return vtksys::SystemTools::FileExists(path, true);
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::ConfigureHDRI()
{
  if (!this->HDRIReaderConfigured)
  {
    this->ConfigureHDRIReader();
  }

  if (!this->HDRIHashConfigured)
  {
    this->ConfigureHDRIHash();
  }

  if (!this->HDRITextureConfigured)
  {
    this->ConfigureHDRITexture();
  }

  if (!this->HDRILUTConfigured)
  {
    this->ConfigureHDRILUT();
  }

  if (!this->HDRISphericalHarmonicsConfigured)
  {
    this->ConfigureHDRISphericalHarmonics();
  }

  if (!this->HDRISpecularConfigured)
  {
    this->ConfigureHDRISpecular();
  }

  if (!this->HDRISkyboxConfigured)
  {
    this->ConfigureHDRISkybox();
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::ConfigureHDRIReader()
{
  if (!this->HasValidHDRIReader && (this->HDRISkyboxVisible || this->GetUseImageBasedLighting()))
  {
    this->HDRIReader = nullptr;
    if (!this->HDRIFile.empty())
    {
      if (!vtksys::SystemTools::FileExists(this->HDRIFile, true))
      {
        F3DLog::Print(
          F3DLog::Severity::Warning, std::string("HDRI file does not exist ") + this->HDRIFile);
      }
      else
      {
        this->HDRIReader = vtkSmartPointer<vtkImageReader2>::Take(
          vtkImageReader2Factory::CreateImageReader2(this->HDRIFile.c_str()));
        if (this->HDRIReader)
        {
          this->HDRIReader->SetFileName(this->HDRIFile.c_str());
          const std::filesystem::path hdriPath(this->HDRIFile);
          this->UIActor->SetHDRIFileName(hdriPath.filename().string().c_str());
        }
        else
        {
          F3DLog::Print(F3DLog::Severity::Warning,
            std::string("Cannot open HDRI file ") + this->HDRIFile +
              std::string(". Using default HDRI"));
        }
      }
    }

    if (!this->HDRIReader)
    {
      // No HDRI set, use default
#if VTK_VERSION_NUMBER >= VTK_VERSION_CHECK(9, 5, 20251016)
      this->HDRIReader = vtkSmartPointer<vtkHDRReader>::New();
      vtkNew<vtkMemoryResourceStream> stream;
      stream->SetBuffer(F3DDefaultHDRI, sizeof(F3DDefaultHDRI));
      this->HDRIReader->SetStream(stream);
      this->HDRIHash = "default_hdr";
#else
      this->HDRIReader = vtkSmartPointer<vtkPNGReader>::New();
      this->HDRIReader->SetMemoryBuffer(F3DDefaultHDRI);
      this->HDRIReader->SetMemoryBufferLength(sizeof(F3DDefaultHDRI));
      this->HDRIHash = "default_png";
#endif

      // Handled HDRI hash here, no hash computation needed
      this->HasValidHDRIHash = true;
      this->CreateCacheDirectory();
      this->HDRIHashConfigured = true;
    }
    this->HasValidHDRIReader = true;
  }
  this->HDRIReaderConfigured = true;
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::ConfigureHDRIHash()
{
  if (!this->HasValidHDRIHash && this->GetUseImageBasedLighting() && this->HasValidHDRIReader)
  {
    // Compute HDRI MD5, here we know the HDRIFile is not empty
    this->HDRIHash = ::ComputeFileHash(this->HDRIFile);
    this->HasValidHDRIHash = true;
    this->CreateCacheDirectory();
    this->HDRIHashConfigured = true;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::ConfigureHDRITexture()
{
  if (!this->HasValidHDRITexture)
  {
    bool needHDRITexture = this->HDRISkyboxVisible || this->GetUseImageBasedLighting();

    if (this->HasValidHDRIHash)
    {
      std::string dummy;
      needHDRITexture = this->HDRISkyboxVisible ||
        (this->GetUseImageBasedLighting() &&
          (!this->CheckForSHCache(dummy) || !this->CheckForSpecCache(dummy) ||
            this->CurrentRenderingMode != RenderingMode::OPENGL));
    }

    if (needHDRITexture)
    {
      assert(this->HasValidHDRIReader);
      this->HDRIReader->Update();

      this->HDRITexture = vtkSmartPointer<vtkTexture>::New();
      this->HDRITexture->SetColorModeToDirectScalars();
      this->HDRITexture->MipmapOn();
      this->HDRITexture->InterpolateOn();

#ifdef F3D_USE_GLES
      // with OpenGL ES, we need to add an alpha channel because RGB32F is not filterable
      vtkImageData* rgb = this->HDRIReader->GetOutput();

      if (rgb->GetNumberOfScalarComponents() == 3 && rgb->GetScalarType() == VTK_FLOAT)
      {
        vtkNew<vtkImageData> alpha;
        alpha->SetDimensions(rgb->GetDimensions());
        alpha->AllocateScalars(VTK_FLOAT, 1);
        std::fill_n(
          static_cast<float*>(alpha->GetScalarPointer()), alpha->GetNumberOfPoints(), 1.0f);

        vtkNew<vtkImageAppendComponents> append;
        append->AddInputData(rgb);
        append->AddInputData(alpha);
        append->Update();
        this->HDRITexture->SetInputConnection(append->GetOutputPort());
      }
      else
      {
        this->HDRITexture->SetInputConnection(this->HDRIReader->GetOutputPort());
      }
#else
      this->HDRITexture->SetInputConnection(this->HDRIReader->GetOutputPort());
#endif

      // 8-bit textures are usually gamma-corrected
      if (this->HDRIReader->GetOutput() &&
        this->HDRIReader->GetOutput()->GetScalarType() == VTK_UNSIGNED_CHAR)
      {
        this->HDRITexture->UseSRGBColorSpaceOn();
      }
      this->HasValidHDRITexture = true;
    }
    else
    {
      // IBL without textures has been added in VTK in
      // https://gitlab.kitware.com/vtk/vtk/-/merge_requests/10454
      this->HDRITexture = nullptr;
      this->HasValidHDRITexture = false;
    }
  }

  if (this->GetUseImageBasedLighting())
  {
    this->SetEnvironmentTexture(this->HDRITexture);
  }
  else
  {
    this->SetEnvironmentTexture(nullptr);
  }

  this->HDRITextureConfigured = true;
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::ConfigureHDRILUT()
{
  if (this->GetUseImageBasedLighting() && !this->HasValidHDRILUT)
  {
    vtkF3DCachedLUTTexture* lut = vtkF3DCachedLUTTexture::SafeDownCast(this->EnvMapLookupTable);
    assert(lut);

    // Check LUT cache
    const std::string lutCachePath = this->CachePath + "/lut.vti";
    const bool lutCacheExists =
      this->UseCache && vtksys::SystemTools::FileExists(lutCachePath, true);
    if (lutCacheExists)
    {
      lut->SetFileName(lutCachePath.c_str());
      lut->UseCacheOn();
    }
    else
    {
      if (!lut->GetTextureObject() || !this->HasValidHDRILUT)
      {
        lut->UseCacheOff();
        lut->Load(this);
        lut->PostRender(this);
      }
      assert(lut->GetTextureObject());

      if (!this->CachePath.empty())
      {
        if (this->UseCache)
        {
          const vtkSmartPointer<vtkImageData> img =
            ::SaveTextureToImage(lut->GetTextureObject(), GL_TEXTURE_2D, 0, lut->GetLUTSize());
          assert(img);

          vtkNew<vtkXMLImageDataWriter> writer;
          writer->SetFileName(lutCachePath.c_str());
          writer->SetInputData(img);
          writer->Write();
        }
      }
      else
      {
        F3DLog::Print(F3DLog::Severity::Warning,
          "Cannot cache HDRI LUT texture as no cache path has been set.");
      }
    }
    this->HasValidHDRILUT = true;
  }
  this->HDRILUTConfigured = true;
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::ConfigureHDRISphericalHarmonics()
{
  if (this->GetUseImageBasedLighting() && !this->HasValidHDRISH)
  {
    // Check spherical harmonics cache
    std::string shCachePath;
    if (this->CheckForSHCache(shCachePath))
    {
      vtkNew<vtkXMLTableReader> reader;
      reader->SetFileName(shCachePath.c_str());
      reader->Update();

      this->SphericalHarmonics = vtkFloatArray::SafeDownCast(reader->GetOutput()->GetColumn(0));
    }
    else
    {
      if (!this->SphericalHarmonics ||
        this->HDRITexture->GetInput()->GetMTime() > this->SphericalHarmonics->GetMTime() ||
        !this->HasValidHDRISH)
      {
        vtkNew<vtkSphericalHarmonics> sh;
        sh->SetInputData(this->HDRITexture->GetInput());
        sh->Update();
        this->SphericalHarmonics = vtkFloatArray::SafeDownCast(
          vtkTable::SafeDownCast(sh->GetOutputDataObject(0))->GetColumn(0));
      }

      if (!this->CachePath.empty())
      {
        if (this->UseCache)
        {
          // Create spherical harmonics cache file
          vtkNew<vtkTable> table;
          table->AddColumn(this->SphericalHarmonics);

          vtkNew<vtkXMLTableWriter> writer;
          writer->SetInputData(table);
          writer->SetFileName(shCachePath.c_str());
          writer->Write();
        }
      }
      else
      {
        F3DLog::Print(F3DLog::Severity::Warning,
          "Cannot cache HDRI Spherical Harmonics as no cache path has been set.");
      }
    }
    this->HasValidHDRISH = true;
  }
  this->HDRISphericalHarmonicsConfigured = true;
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::ConfigureHDRISpecular()
{
  if (this->GetUseImageBasedLighting() && !this->HasValidHDRISpec)
  {
    vtkF3DCachedSpecularTexture* spec =
      vtkF3DCachedSpecularTexture::SafeDownCast(this->EnvMapPrefiltered);
    assert(spec);

    // Check specular cache
    std::string specCachePath;
    if (this->CheckForSpecCache(specCachePath))
    {
      spec->SetFileName(specCachePath.c_str());
      spec->UseCacheOn();
    }
    else
    {
      if (!spec->GetTextureObject() || !this->HasValidHDRISpec)
      {
        spec->UseCacheOff();
        spec->Load(this);
        spec->PostRender(this);
      }
      assert(spec->GetTextureObject());

      if (!this->CachePath.empty())
      {
        if (this->UseCache)
        {
          const unsigned int nbLevels = spec->GetPrefilterLevels();
          const unsigned int size = spec->GetPrefilterSize();

          vtkNew<vtkMultiBlockDataSet> mb;
          mb->SetNumberOfBlocks(nbLevels);

          for (unsigned int i = 0; i < nbLevels; i++)
          {
            const vtkSmartPointer<vtkImageData> img = ::SaveTextureToImage(
              spec->GetTextureObject(), GL_TEXTURE_CUBE_MAP_POSITIVE_X, i, size >> i);
            assert(img);
            mb->SetBlock(i, img);
          }

          vtkNew<vtkXMLMultiBlockDataWriter> writer;
          writer->SetCompressorTypeToNone();
          writer->SetDataModeToAppended();
          writer->EncodeAppendedDataOff();
          writer->SetHeaderTypeToUInt64();
          writer->SetFileName(specCachePath.c_str());
          writer->SetInputData(mb);
          writer->Write();
        }
      }
      else
      {
        F3DLog::Print(F3DLog::Severity::Warning,
          "Cannot cache HDRI Specular texture as no cache path has been set.");
      }
    }
    this->HasValidHDRISpec = true;
  }

  this->HDRISpecularConfigured = true;
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::ConfigureHDRISkybox()
{
  this->SkyboxActor->SetTexture(this->HDRITexture);
  this->SkyboxActor->SetVisibility(this->HDRISkyboxVisible);
  this->SkyboxActor->SetGammaCorrect(!this->UseBlurBackground);
  this->HDRISkyboxConfigured = true;
}

//----------------------------------------------------------------------------
double vtkF3DRenderer::GetDPIScale()
{
  std::string forceDpiStr;
  if (vtksys::SystemTools::GetEnv("CTEST_F3D_FORCE_DPI_SCALE", forceDpiStr))
  {
    try
    {
      return std::stod(forceDpiStr);
    }
    catch (const std::exception&)
    {
      // silently ignore invalid values
    }
  }

#ifdef __APPLE__
  constexpr int baseDPI = 72;
#else
  constexpr int baseDPI = 96;
#endif

  if (this->DPIAware && this->GetRenderWindow()->DetectDPI())
  {
    // In the CI, DetectDPI() returns 0, even if .Xresources contains Xft.dpi
    // xvfb seems to ignore it, so we cannot cover this line
    return static_cast<double>(this->GetRenderWindow()->GetDPI()) / baseDPI; // LCOV_EXCL_LINE
  }
  return 1.0;
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::ConfigureTextActors()
{
  // Font
  std::string fontFileStr;
  if (this->FontFile.has_value())
  {
    fontFileStr = this->FontFile.value().string();
  }

  if (!fontFileStr.empty())
  {
    if (vtksys::SystemTools::FileExists(fontFileStr, true))
    {
      this->UIActor->SetFontFile(fontFileStr);
    }
    else
    {
      F3DLog::Print(
        F3DLog::Severity::Warning, std::string("Cannot find \"") + fontFileStr + "\" font file.");
    }
  }

  this->UIActor->SetFontColor(this->FontColor);
  this->UIActor->SetFontScale(this->FontScale * this->GetDPIScale());

  this->TextActorsConfigured = true;
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetLineWidth(const std::optional<double>& lineWidth)
{
  if (this->LineWidth != lineWidth)
  {
    this->LineWidth = lineWidth;
    this->ActorsPropertiesConfigured = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetPointSize(const std::optional<double>& pointSize)
{
  if (this->PointSize != pointSize)
  {
    this->PointSize = pointSize;
    this->ActorsPropertiesConfigured = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetFontFile(const std::optional<fs::path>& fontFile)
{
  if (this->FontFile != fontFile)
  {
    this->FontFile = fontFile;
    this->TextActorsConfigured = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetFontScale(const double fontScale)
{
  if (this->FontScale != fontScale)
  {
    this->FontScale = fontScale;
    this->TextActorsConfigured = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetFontColor(const std::array<double, 3>& color)
{
  if (this->FontColor != color)
  {
    this->FontColor = color;
    this->TextActorsConfigured = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetDPIAware(bool enable)
{
  if (this->DPIAware != enable)
  {
    this->DPIAware = enable;
    this->TextActorsConfigured = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetBackdropColor(const std::array<double, 3>& color)
{
  this->UIActor->SetBackdropColor(color);
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetBackdropOpacity(const double backdropOpacity)
{
  this->UIActor->SetBackdropOpacity(backdropOpacity);
  // Adjust axis opacity to visually match ImGui background (VTK appears darker)
  this->ModernAxisBackdropOpacity = backdropOpacity - 0.3;
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetBackground(const double* color)
{
  this->Superclass::SetBackground(color);
  this->TextActorsConfigured = false;
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetLightIntensity(const double intensityFactor)
{
  if (this->LightIntensity != intensityFactor)
  {
    this->LightIntensity = intensityFactor;
    this->LightIntensitiesConfigured = false;
    this->CheatSheetConfigured = false;
    this->InvokeEvent(vtkF3DUserEvents::InvalidateHistoryEvent);
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetFilenameInfo(const std::string& info)
{
  this->UIActor->SetFileName(info);
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetDropZoneInfo(const std::string& info)
{
  this->UIActor->SetDropText(info);
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetDropZoneBinds(
  const std::vector<std::pair<std::string, std::string>>& dropZoneBinds)
{
  this->UIActor->SetDropBinds(dropZoneBinds);
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetBlendingMode(BlendingMode mode)
{
  if (this->BlendingModeEnabled != mode)
  {
    this->BlendingModeEnabled = mode;
    this->RenderPassesConfigured = false;
    this->CheatSheetConfigured = false;
  }
}

//----------------------------------------------------------------------------
vtkF3DRenderer::BlendingMode vtkF3DRenderer::GetBlendingMode() const
{
  return this->BlendingModeEnabled;
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetUseBlurBackground(bool use)
{
  if (this->UseBlurBackground != use)
  {
    this->UseBlurBackground = use;
    this->HDRISkyboxConfigured = false;
    this->RenderPassesConfigured = false;
    this->CheatSheetConfigured = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetBackfaceType(const std::optional<std::string>& backfaceType)
{
  if (this->BackfaceType != backfaceType)
  {
    this->BackfaceType = backfaceType;
    this->RenderPassesConfigured = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetBlurCircleOfConfusionRadius(double radius)
{
  if (this->CircleOfConfusionRadius != radius)
  {
    this->CircleOfConfusionRadius = radius;
    this->RenderPassesConfigured = false;
  }
}
//----------------------------------------------------------------------------
void vtkF3DRenderer::SetNormalGlyphScaleMultiplier(double multiplier)
{
  this->NormalGlyphScaleMultiplier = multiplier;
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetNormalGlyphColor(const std::array<double, 3>& color)
{
  if (this->NormalGlyphColor != color)
  {
    this->NormalGlyphColor = color;
    this->NormalGlyphsConfigured = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetNormalGlyphShape(const NormalGlyphShape& shape)
{
  if (this->GlyphShape != shape)
  {
    this->GlyphShape = shape;
    this->NormalGlyphsConfigured = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetUseSSAOPass(bool use)
{
  if (this->UseSSAOPass != use)
  {
    this->UseSSAOPass = use;
    this->RenderPassesConfigured = false;
    this->CheatSheetConfigured = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetFinalShader(const std::optional<std::string>& finalShader)
{
  if (this->FinalShader != finalShader)
  {
    this->FinalShader = finalShader;
    this->RenderPassesConfigured = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetAntiAliasingMode(AntiAliasingMode mode)
{
  if (this->AntiAliasingModeEnabled != mode)
  {
    this->AntiAliasingModeEnabled = mode;
    this->RenderPassesConfigured = false;
    this->CheatSheetConfigured = false;
    this->GridAxesConfigured = false;
  }
}

//----------------------------------------------------------------------------
vtkF3DRenderer::AntiAliasingMode vtkF3DRenderer::GetAntiAliasingMode() const
{
  return this->AntiAliasingModeEnabled;
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetUseToneMappingPass(bool use)
{
  if (this->UseToneMappingPass != use)
  {
    this->UseToneMappingPass = use;
    this->RenderPassesConfigured = false;
    this->CheatSheetConfigured = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetDisplayDepth(bool use)
{
  if (this->DisplayDepth != use)
  {
    this->DisplayDepth = use;
    this->RenderPassesConfigured = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetRenderingMode(RenderingMode mode)
{
  if (this->CurrentRenderingMode != mode)
  {
    this->CurrentRenderingMode = mode;
    this->RenderPassesConfigured = false;
    this->CheatSheetConfigured = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetAnariLibrary(const std::string& anariLibrary)
{
  if (this->AnariLibrary != anariLibrary)
  {
    this->AnariLibrary = anariLibrary;
    this->RenderPassesConfigured = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetRaytracingSamples(int samples)
{
  if (this->RaytracingSamples != samples)
  {
    this->RaytracingSamples = samples;
    this->RenderPassesConfigured = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetUseRaytracingDenoiser(bool use)
{
  if (this->UseRaytracingDenoiser != use)
  {
    this->UseRaytracingDenoiser = use;
    this->RenderPassesConfigured = false;
    this->CheatSheetConfigured = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::ShowTimer(bool show)
{
  if (this->TimerVisible != show)
  {
    this->TimerVisible = show;
    this->UIActor->SetFpsCounterVisibility(show);
    this->CheatSheetConfigured = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::ShowFilename(bool show)
{
  if (this->FilenameVisible != show)
  {
    this->FilenameVisible = show;
    this->UIActor->SetFileNameVisibility(show);
    this->CheatSheetConfigured = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::ShowMetaData(bool show)
{
  if (this->MetaDataVisible != show)
  {
    this->MetaDataVisible = show;
    this->UIActor->SetMetaDataVisibility(show);
    this->MetaDataConfigured = false;
    this->CheatSheetConfigured = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::ShowHDRIFilename(bool show)
{
  if (this->HDRIFilenameVisible != show)
  {
    this->HDRIFilenameVisible = show;
    this->UIActor->SetHDRIFileNameVisibility(show);
    this->CheatSheetConfigured = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::ConfigureMetaData()
{
  this->UIActor->SetMetaDataVisibility(this->MetaDataVisible);
  if (this->MetaDataVisible)
  {
    assert(this->Importer);
    this->UIActor->SetMetaData(this->Importer->GetMetaDataDescription());
  }
  this->MetaDataConfigured = true;
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetSceneHierarchyMaxWidth(const int maxWidth)
{
  this->UIActor->SetSceneHierarchyMaxWidth(maxWidth);
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::ShowSceneHierarchy(bool show)
{
  if (this->SceneHierarchyVisible != show)
  {
    this->SceneHierarchyVisible = show;
    this->UIActor->SetSceneHierarchyVisibility(show);
    this->CheatSheetConfigured = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::ShowCheatSheet(bool show)
{
  if (this->CheatSheetVisible != show)
  {
    this->CheatSheetVisible = show;
    this->UIActor->SetCheatSheetVisibility(show);
    this->CheatSheetConfigured = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::ShowConsole(bool show)
{
  if (this->ConsoleVisible != show)
  {
    this->ConsoleVisible = show;
    this->UIActor->SetConsoleVisibility(show);
    this->CheatSheetConfigured = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::ShowMinimalConsole(bool show)
{
  if (this->MinimalConsoleVisible != show)
  {
    this->MinimalConsoleVisible = show;
    this->UIActor->SetMinimalConsoleVisibility(show);
    this->CheatSheetConfigured = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::ConfigureCheatSheet(const std::vector<vtkF3DUIActor::CheatSheetGroup>& info)
{
  if (this->CheatSheetVisible)
  {
    this->UIActor->SetCheatSheet(info);
    this->CheatSheetConfigured = true;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::ShowDropZone(bool show)
{
  if (this->DropZoneVisible != show)
  {
    this->DropZoneVisible = show;
    this->UIActor->SetDropZoneVisibility(show);
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::ShowDropZoneLogo(bool show)
{
  if (this->DropZoneLogoVisible != show)
  {
    this->DropZoneLogoVisible = show;
    this->UIActor->SetDropZoneLogoVisibility(show);
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::ShowHDRISkybox(bool show)
{
  if (this->HDRISkyboxVisible != show)
  {
    this->HDRISkyboxVisible = show;

    this->HDRIReaderConfigured = false;
    this->HDRITextureConfigured = false;
    this->HDRISkyboxConfigured = false;
    this->RenderPassesConfigured = false;
    this->CheatSheetConfigured = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::ShowArmature(bool show)
{
  if (this->ArmatureVisible != show)
  {
    this->ArmatureVisible = show;
    this->RenderPassesConfigured = false;
    this->ActorsPropertiesConfigured = false;
    this->CheatSheetConfigured = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::ShowNotification(bool show)
{
  this->UIActor->SetNotificationVisibility(show);
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::ShowBindings(bool show)
{
  this->UIActor->SetBindingsVisibility(show);
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::ShowEdge(const std::optional<bool>& show)
{
  if (this->EdgeVisible != show)
  {
    this->EdgeVisible = show;
    this->ActorsPropertiesConfigured = false;
    this->CheatSheetConfigured = false;
    this->InvokeEvent(vtkF3DUserEvents::InvalidateHistoryEvent);
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetUseOrthographicProjection(const std::optional<bool>& use)
{
  // if the internal state is already the same as the target state there's nothing to do
  if (this->UseOrthographicProjection != use)
  {
    this->UseOrthographicProjection = use;

    // XXX This could be done in UpdateActors for coherency
    if (this->UseOrthographicProjection.has_value())
    {
      vtkCamera* camera = GetActiveCamera();
      const double angle = vtkMath::RadiansFromDegrees(camera->GetViewAngle());
      const double* position = camera->GetPosition();
      const double* focal = camera->GetFocalPoint();

      if (this->UseOrthographicProjection.value())
      {
        const double distance = std::sqrt(vtkMath::Distance2BetweenPoints(position, focal));
        const double parallelScale = distance * tan(angle / 2);
        camera->SetParallelScale(parallelScale);
      }
      else
      {
        const double distance = camera->GetParallelScale() / tan(angle / 2);
        double direction[3];
        vtkMath::Subtract(position, focal, direction);
        vtkMath::Normalize(direction);
        vtkMath::MultiplyScalar(direction, distance);
        double newPosition[3];
        vtkMath::Add(focal, direction, newPosition);
        camera->SetPosition(newPosition);
      }
      camera->SetParallelProjection(this->UseOrthographicProjection.value());
      this->ResetCameraClippingRange();
    }
    this->CheatSheetConfigured = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetInteractionStyle(const std::string& style)
{
  vtkRenderWindowInteractor* rwi =
    this->GetRenderWindow() ? this->GetRenderWindow()->GetInteractor() : nullptr;
  auto* interactorStyle =
    rwi ? vtkF3DInteractorStyle::SafeDownCast(rwi->GetInteractorStyle()) : nullptr;

  if (!interactorStyle)
  {
    return;
  }

  if (style == "2d")
  {
    interactorStyle->SetInteractionMode(vtkF3DInteractorStyle::TWO_D);
  }
  else if (style == "trackball")
  {
    interactorStyle->SetInteractionMode(vtkF3DInteractorStyle::TRACKBALL);
  }
  else if (style == "default")
  {
    interactorStyle->SetInteractionMode(vtkF3DInteractorStyle::DEFAULT);
  }
  else
  {
    F3DLog::Print(
      F3DLog::Severity::Warning, "Unrecognized interaction style \"" + style + "\", using default");
    interactorStyle->SetInteractionMode(vtkF3DInteractorStyle::DEFAULT);
  }
  this->CheatSheetConfigured = false;
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::UpdateActors()
{
  assert(this->Importer);

  // Handle importer changes
  // XXX: Importer only modify itself when adding a new importer,
  // not when updating at a time step
  const vtkMTimeType importerMTime = this->Importer->GetMTime();
  if (importerMTime > this->ImporterTimeStamp)
  {
    this->ActorsPropertiesConfigured = false;
    this->GridConfigured = false;
    this->MetaDataConfigured = false;
  }
  this->ImporterTimeStamp = importerMTime;

  // XXX: Handle animation update in importer, which may have an impact on the colormap
  // We assume animation change do not change the number of actors
  const vtkMTimeType importerUpdateMTime = this->Importer->GetUpdateMTime();

  if (this->AxesGridVisible && importerUpdateMTime > this->ImporterUpdateTimeStamp)
  {
    this->GridAxesConfigured = false;
  }

  if (this->UsingExpandingRange && (importerUpdateMTime > this->ImporterUpdateTimeStamp) &&
    (this->Coloring != vtkF3DRenderer::ColoringMode::MATERIAL ||
      (this->CurrentRenderingMode == RenderingMode::OPENGL && this->UseVolume)))
  {
    // XXX: This could be improved further to only configure mappers and actors
    // when the coloring range actually change
    this->ColorTransferFunctionConfigured = false;
    this->ColoringMappersConfigured = false;
    this->ColoringPointSpritesMappersConfigured = false;
    this->VolumePropsAndMappersConfigured = false;
    this->ScalarBarActorConfigured = false;
    this->ColoringConfigured = false;
    this->OpacityTransferFunctionConfigured = false;
  }
  this->ImporterUpdateTimeStamp = importerUpdateMTime;

  if (!this->ActorsPropertiesConfigured)
  {
    this->ConfigureActorsProperties();
  }

  if (!this->UpDirectionConfigured)
  {
    this->ConfigureUpDirection();
  }

  if (!this->PointSpritesConfigured)
  {
    this->ConfigurePointSprites();
  }

  if (!this->ColoringConfigured)
  {
    this->ConfigureColoringAndVisibilities();
  }

  // Lift the scalar bar above the animation progress bar (which sits at the
  // bottom edge) so the two bottom overlays do not overlap.
  if (this->ScalarBarActor->GetVisibility())
  {
    const int* size = this->GetSize();
    const double winHeight = (size && size[1] > 0) ? static_cast<double>(size[1]) : 1.0;
    const double progressPx = this->UIActor->GetAnimationProgressBarHeight();
    const double posY = ::ScalarBarPositionY + (progressPx > 0.0 ? progressPx / winHeight : 0.0);
    this->ScalarBarActor->SetPosition(::ScalarBarPositionX, posY);
  }

#if VTK_VERSION_NUMBER >= VTK_VERSION_CHECK(9, 5, 20251001)
  // Raise the axis widget by the progress bar height to clear the bar.
  if (this->ModernAxisRepresentation)
  {
    const int progressPx = static_cast<int>(this->UIActor->GetAnimationProgressBarHeight());
    this->ModernAxisRepresentation->SetPadding(
      this->ModernAxisBasePadding[0], this->ModernAxisBasePadding[1] + progressPx);
  }
#endif

  if (!this->NormalGlyphsConfigured)
  {
    this->ConfigureNormalGlyphs();
  }

  this->ConfigureHDRI();

  if (!this->MetaDataConfigured)
  {
    this->ConfigureMetaData();
  }

  if (!this->TextActorsConfigured)
  {
    this->ConfigureTextActors();
  }

  if (!this->GridAxesConfigured)
  {
    this->ConfigureGridAxesUsingCurrentActors();
  }

  if (!this->RenderPassesConfigured)
  {
    this->ConfigureRenderPasses();
  }

  if (!this->AxesActorConfigured && this->ModernAxisRepresentation)
  {
    this->ConfigureAxesActor();
  }

  // Grid need all actors setup to be configured correctly
  if (!this->GridConfigured)
  {
    this->ConfigureGridUsingCurrentActors();
  }
}

//----------------------------------------------------------------------------
bool vtkF3DRenderer::CaptureVideoFrame(std::byte* yPlane, std::byte* uPlane, std::byte* vPlane)
{
  // Use the final rendered texture as input for the frame capture
  vtkF3DOverlayRenderPass* overlayPass = vtkF3DOverlayRenderPass::SafeDownCast(this->GetPass());

  if (overlayPass == nullptr)
  {
    F3DLog::Print(
      F3DLog::Severity::Error, "Cannot capture video frame: renderer is not initialized");
    return false;
  }

  this->FrameCapture->SetInputTexture(overlayPass->GetColorTexture());
  this->FrameCapture->Capture(this, yPlane, uPlane, vPlane);
  return true;
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::Render()
{
  if (this->UseNormalGlyphs)
  {
    this->UpdateNormalGlyphsScale();
  }

  if (!this->TimerVisible)
  {
    this->Superclass::Render();
    return;
  }

  auto cpuStart = std::chrono::high_resolution_clock::now();
  if (this->Timer == 0)
  {
    glGenQueries(1, &this->Timer);
  }

  vtkInformation* info = this->GetInformation();
  const bool uiOnly = info->Get(vtkF3DRenderPass::RENDER_UI_ONLY());

#ifndef F3D_USE_GLES
  if (!uiOnly)
  {
    glBeginQuery(GL_TIME_ELAPSED, this->Timer);
  }
#endif

  this->Superclass::Render();

  auto cpuElapsed = std::chrono::high_resolution_clock::now() - cpuStart;

  if (!uiOnly)
  {
    // Get CPU frame time
    double elapsedTime =
      std::chrono::duration_cast<std::chrono::microseconds>(cpuElapsed).count() * 1e-6;

#ifndef F3D_USE_GLES
    glEndQuery(GL_TIME_ELAPSED);
    GLint elapsed;
    glGetQueryObjectiv(this->Timer, GL_QUERY_RESULT, &elapsed);

    // Frame time is the slower of the CPU and GPU times
    elapsedTime = std::max(elapsedTime, elapsed * 1e-9);
#endif

    this->UIActor->UpdateFpsValue(elapsedTime);
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::ResetCameraClippingRange()
{
  const bool gridUseBounds = this->GridActor->GetUseBounds();
  this->GridActor->SetUseBounds(!this->DisplayDepth);
  if (!this->UseXR)
  {
    // Adapted from `vtkRenderer::ResetCameraClippingRange(const double bounds[6])`
    // Copyright (c) Kitware, Inc.
    double vn[3], position[3], a, b, c, d;
    double range[2], aspect, planes[24];
    int i, j, k;

    this->GetActiveCameraAndResetIfCreated();
    if (this->ActiveCamera == nullptr)
    {
      vtkErrorMacro(<< "Trying to reset clipping range of non-existent camera");
    }
    else
    {
      if (!this->ActiveCamera->GetUseOffAxisProjection())
      {
        this->ActiveCamera->GetViewPlaneNormal(vn);
        this->ActiveCamera->GetPosition(position);
      }
      else
      {
        this->ActiveCamera->GetEyePosition(position);
        this->ActiveCamera->GetEyePlaneNormal(vn);
      }
      a = -vn[0];
      b = -vn[1];
      c = -vn[2];
      d = -(a * position[0] + b * position[1] + c * position[2]);

      aspect = this->GetTiledAspectRatio();
      this->ActiveCamera->GetFrustumPlanes(aspect, planes);

      double clipPlanes[5][4];
      for (int p = 0; p < 4; p++)
      {
        for (int q = 0; q < 4; q++)
        {
          clipPlanes[p][q] = planes[4 * p + q];
        }
      }

      clipPlanes[4][0] = a;
      clipPlanes[4][1] = b;
      clipPlanes[4][2] = c;
      clipPlanes[4][3] = d;

      range[0] = +VTK_DOUBLE_MAX;
      range[1] = -VTK_DOUBLE_MAX;

      vtkProp* prop;
      vtkCollectionSimpleIterator pit;
      for (this->Props->InitTraversal(pit); (prop = this->Props->GetNextProp(pit));)
      {
        if (!prop->GetVisibility() || !prop->GetUseBounds())
        {
          continue;
        }
        double* propBounds = prop->GetBounds();
        if (!propBounds || !vtkMath::AreBoundsInitialized(propBounds))
        {
          continue;
        }

        double expandedBounds[6] = { propBounds[0], propBounds[1], propBounds[2], propBounds[3],
          propBounds[4], propBounds[5] };

        this->ExpandBounds(expandedBounds, this->ActiveCamera->GetModelTransformMatrix());

        std::array<double, 3> corners[8];

        bool allOutside[4] = { true, true, true, true };
        bool allBehind = true;
        int n = 0;
        for (k = 0; k < 2; k++)
        {
          for (j = 0; j < 2; j++)
          {
            for (i = 0; i < 2; i++, n++)
            {
              corners[n] = { expandedBounds[i], expandedBounds[2 + j], expandedBounds[4 + k] };

              if (EvaluatePlane(clipPlanes[4], corners[n]) > 0)
              {
                allBehind = false;
              }
              for (int p = 0; p < 4; p++)
              {
                if (EvaluatePlane(clipPlanes[p], corners[n]) >= 0)
                {
                  allOutside[p] = false;
                }
              }
            }
          }
        }
        bool outside =
          allBehind || allOutside[0] || allOutside[1] || allOutside[2] || allOutside[3];
        if (outside)
        {
          continue;
        }

        double boxNear = VTK_DOUBLE_MAX;
        double boxFar = -VTK_DOUBLE_MAX;

        for (const auto& face : BoxFaces)
        {
          std::vector<std::array<double, 3>> polygon = { corners[face[0]], corners[face[1]],
            corners[face[2]], corners[face[3]] };
          for (int p = 0; p < 5 && !polygon.empty(); p++)
          {
            polygon = ClipBoundingBoxByPlane(clipPlanes[p], polygon);
          }
          for (const std::array<double, 3>& point : polygon)
          {
            const double depth = EvaluatePlane(clipPlanes[4], point);
            boxNear = std::min(boxNear, depth);
            boxFar = std::max(boxFar, depth);
          }
        }

        if (boxNear == VTK_DOUBLE_MAX)
        {
          continue;
        }

        if (position[0] >= expandedBounds[0] && position[0] <= expandedBounds[1] &&
          position[1] >= expandedBounds[2] && position[1] <= expandedBounds[3] &&
          position[2] >= expandedBounds[4] && position[2] <= expandedBounds[5])
        {
          boxNear = 0.0;
        }

        range[0] = std::min(range[0], boxNear);
        range[1] = std::max(range[1], boxFar);
      }

      if (range[0] == VTK_DOUBLE_MAX)
      {
        this->Superclass::ResetCameraClippingRange();
      }
      else
      {
        // do not let far - near be less than 0.1 of the window height
        // this is for cases such as 2D images which may have zero range
        double minGap = 0.0;
        if (this->ActiveCamera->GetParallelProjection())
        {
          minGap = 0.1 * this->ActiveCamera->GetParallelScale();
        }
        else if (this->ActiveCamera->GetUseOffAxisProjection())
        {
          double offAxisAdustment = this->ActiveCamera->GetOffAxisClippingAdjustment();
          range[0] -= offAxisAdustment;
          range[1] += offAxisAdustment;
        }
        else
        {
          double angle = vtkMath::RadiansFromDegrees(this->ActiveCamera->GetViewAngle());
          minGap = 0.2 * tan(angle / 2.0) * range[1];
        }
        if (range[1] - range[0] < minGap)
        {
          minGap = minGap - range[1] + range[0];
          range[1] += minGap / 2.0;
          range[0] -= minGap / 2.0;
        }

        // Do not let the range behind the camera throw off the calculation.
        range[0] = std::max(range[0], 0.0);

        // Give ourselves a little breathing room
        range[0] = 0.99 * range[0] - (range[1] - range[0]) * this->ClippingRangeExpansion;
        range[1] = 1.01 * range[1] + (range[1] - range[0]) * this->ClippingRangeExpansion;

        // Make sure near is not bigger than far
        range[0] = (range[0] >= range[1]) ? (0.01 * range[1]) : (range[0]);

        // Make sure near is at least some fraction of far - this prevents near
        // from being behind the camera or too close in front. How close is too
        // close depends on the resolution of the depth buffer
        if (!this->NearClippingPlaneTolerance)
        {
          this->NearClippingPlaneTolerance = 0.01;
          if (this->RenderWindow)
          {
            int ZBufferDepth = this->RenderWindow->GetDepthBufferSize();
            if (ZBufferDepth > 16)
            {
              this->NearClippingPlaneTolerance = 0.001;
            }
          }
        }

        // make sure the front clipping range is not too far from the far clippnig
        // range, this is to make sure that the zbuffer resolution is effectively
        // used
        range[0] = std::max(range[0], this->NearClippingPlaneTolerance * range[1]);

        this->ActiveCamera->SetClippingRange(range);
      }
    }
  }
  else
  {
#ifdef F3D_MODULE_OPENXR
    // Adapted from `vtkOpenXRRenderer::ResetCameraClippingRange()`
    // Copyright (c) Kitware, Inc.
    double bounds[6];

    this->ComputeVisiblePropBounds(bounds);

    this->GetActiveCameraAndResetIfCreated();
    if (this->ActiveCamera == nullptr)
    {
      vtkErrorMacro(<< "Trying to reset clipping range of non-existent camera");
      return;
    }

    vtkVRRenderWindow* win = static_cast<vtkVRRenderWindow*>(this->GetRenderWindow());
    double physicalScale = win->GetPhysicalScale();

    // reset the clipping range when we don't have any 3D visible props
    if (!vtkMath::AreBoundsInitialized(bounds))
    {
      // default to 0.2 to 10.0 meters in physical space if no data bounds
      this->ActiveCamera->SetClippingRange(0.2 * physicalScale, 10.0 * physicalScale);
      return;
    }

    this->ResetCameraClippingRange(bounds);
#else
    assert(false); // Unreachable
#endif
  }
  this->GridActor->SetUseBounds(gridUseBounds);
}

//---------------------------------------------------------------------------
void vtkF3DRenderer::ResetCameraClippingRange(const double bounds[6])
{
  if (!this->UseXR)
  {
    this->Superclass::ResetCameraClippingRange(bounds);
  }
  else
  {
#ifdef F3D_MODULE_OPENXR
    // adapted from `vtkF3DRenderer::ResetCameraClippingRange(const double bounds[6])`
    // Copyright (c) Kitware, Inc.
    this->GetActiveCameraAndResetIfCreated();
    if (this->ActiveCamera == nullptr)
    {
      vtkErrorMacro(<< "Trying to reset clipping range of non-existent camera");
      return;
    }

    double range[2];
    int i, j, k;
    vtkVRRenderWindow* win = static_cast<vtkVRRenderWindow*>(this->GetRenderWindow());
    double physicalScale = win->GetPhysicalScale();

    // reset the clipping range when we don't have any 3D visible props
    if (!vtkMath::AreBoundsInitialized(bounds))
    {
      // default to 0.2 to 10.0 meters in physical space if no data bounds
      this->ActiveCamera->SetClippingRange(0.2 * physicalScale, 10.0 * physicalScale);
      return;
    }

    double expandedBounds[6] = { bounds[0], bounds[1], bounds[2], bounds[3], bounds[4], bounds[5] };
    this->ExpandBounds(expandedBounds, this->ActiveCamera->GetModelTransformMatrix());

    double trans[3];
    win->GetPhysicalTranslation(trans);

    range[0] = 0.2; // 20 cm in front of HMD
    range[1] = 0.0;

    // Find the farthest bounding box vertex
    for (k = 0; k < 2; k++)
    {
      for (j = 0; j < 2; j++)
      {
        for (i = 0; i < 2; i++)
        {
          double fard = sqrt((expandedBounds[i] - trans[0]) * (expandedBounds[i] - trans[0]) +
            (expandedBounds[2 + j] - trans[1]) * (expandedBounds[2 + j] - trans[1]) +
            (expandedBounds[4 + k] - trans[2]) * (expandedBounds[4 + k] - trans[2]));
          range[1] = (fard > range[1]) ? fard : range[1];
        }
      }
    }

    range[1] /= physicalScale; // convert to physical scale
    range[1] += 3.0;           // add 3 meters for room to walk around

    // to see transmitters make sure far is at least 10 meters
    if (range[1] < 10.0)
    {
      range[1] = 10.0;
    }

    this->ActiveCamera->SetClippingRange(range[0] * physicalScale, range[1] * physicalScale);
#else
    assert(false); // Unreachable
#endif
  }
}

//----------------------------------------------------------------------------
int vtkF3DRenderer::UpdateLights()
{
  // Update light shaders
  const int lightCount = this->Superclass::UpdateLights();

  if (!this->LightIntensitiesConfigured)
  {
    vtkCollectionSimpleIterator it;
    vtkLightCollection* lc = this->GetLights();
    vtkLight* light = nullptr;
    for (lc->InitTraversal(it); (light = lc->GetNextLight(it));)
    {
      double originalIntensity;
      if (this->OriginalLightIntensities.count(light))
      {
        originalIntensity = this->OriginalLightIntensities[light];
      }
      else
      {
        originalIntensity = light->GetIntensity();
        this->OriginalLightIntensities[light] = originalIntensity;
      }

      light->SetIntensity(originalIntensity * this->LightIntensity);
    }

    this->LightIntensitiesConfigured = true;
  }

  this->UpdateLightRepresentations();

  // Push IBLIntensity to every actor's custom uniforms so the HDRI ambient
  // contribution (iblDiffuse + iblSpecular) scales with the same factor.
  // This runs every frame (not just when intensity changes) to ensure that newly
  // added actors always have the uniform set before their shader is compiled.
  // VTK's //VTK::CustomUniforms::Dec mechanism then declares the uniform in the
  // GLSL shader source. The actual GPU upload (glUniform1f) is already performed
  // each frame by VTK's SetCustomUniforms, so this dict update is negligible.
  // see https://github.com/f3d-app/f3d/issues/3312
  {
    vtkActorCollection* actors = this->GetActors();
    vtkCollectionSimpleIterator ait;
    vtkActor* actor;
    for (actors->InitTraversal(ait); (actor = actors->GetNextActor(ait));)
    {
      actor->GetShaderProperty()->GetFragmentCustomUniforms()->SetUniformf(
        "IBLIntensity", static_cast<float>(this->LightIntensity));
    }
  }

  return lightCount;
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::CreateCacheDirectory()
{
  assert(this->HasValidHDRIHash);

  if (!this->CachePath.empty() && this->UseCache)
  {
    // Cache folder for this HDRI
    const std::string currentCachePath = this->CachePath + "/" + this->HDRIHash;

    // Create the folder if it does not exists
    vtksys::SystemTools::MakeDirectory(currentCachePath);
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetImporter(vtkF3DMetaImporter* importer)
{
  this->Importer = importer;
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetRoughness(const std::optional<double>& roughness)
{
  if (this->Roughness != roughness)
  {
    this->Roughness = roughness;
    this->ActorsPropertiesConfigured = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetBaseIOR(const std::optional<double>& baseIOR)
{
  if (this->BaseIOR != baseIOR)
  {
    this->BaseIOR = baseIOR;
    this->ActorsPropertiesConfigured = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetOpacity(const std::optional<double>& opacity)
{
  if (this->Opacity != opacity)
  {
    this->Opacity = opacity;
    this->ActorsPropertiesConfigured = false;
    this->CheatSheetConfigured = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetMetallic(const std::optional<double>& metallic)
{
  if (this->Metallic != metallic)
  {
    this->Metallic = metallic;
    this->ActorsPropertiesConfigured = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetNormalScale(const std::optional<double>& normalScale)
{
  if (this->NormalScale != normalScale)
  {
    this->NormalScale = normalScale;
    this->ActorsPropertiesConfigured = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetSurfaceColor(const std::optional<std::vector<double>>& color)
{
  if (this->SurfaceColor != color)
  {
    this->SurfaceColor = color;
    this->ActorsPropertiesConfigured = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetEmissiveFactor(const std::optional<std::vector<double>>& factor)
{
  if (this->EmissiveFactor != factor)
  {
    this->EmissiveFactor = factor;
    this->ActorsPropertiesConfigured = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetTexturesTransform(const std::optional<std::vector<double>>& transform)
{
  if (this->TexturesTransform != transform)
  {
    this->TexturesTransform = transform;
    this->ActorsPropertiesConfigured = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetTextureMatCap(const std::optional<fs::path>& tex)
{
  if (this->TextureMatCap != tex)
  {
    this->TextureMatCap = tex;
    this->ActorsPropertiesConfigured = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetTextureBaseColor(const std::optional<fs::path>& tex)
{
  if (this->TextureBaseColor != tex)
  {
    this->TextureBaseColor = tex;
    this->ActorsPropertiesConfigured = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetTextureMaterial(const std::optional<fs::path>& tex)
{
  if (this->TextureMaterial != tex)
  {
    this->TextureMaterial = tex;
    this->ActorsPropertiesConfigured = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetTextureEmissive(const std::optional<fs::path>& tex)
{
  if (this->TextureEmissive != tex)
  {
    this->TextureEmissive = tex;
    this->ActorsPropertiesConfigured = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetTextureNormal(const std::optional<fs::path>& tex)
{
  if (this->TextureNormal != tex)
  {
    this->TextureNormal = tex;
    this->ActorsPropertiesConfigured = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetEnableCheckerBoard(bool enable)
{
  if (this->EnableCheckerBoard != enable)
  {
    this->EnableCheckerBoard = enable;
    this->ActorsPropertiesConfigured = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetUnlit(const std::optional<bool>& enable)
{
  if (this->Unlit != enable)
  {
    this->Unlit = enable;
    this->ActorsPropertiesConfigured = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetPointSpritesType(vtkF3DRenderer::SplatType type)
{
  if (this->PointSpritesType != type)
  {
    this->PointSpritesType = type;
    this->PointSpritesConfigured = false;
    this->CheatSheetConfigured = false;
    this->InvokeEvent(vtkF3DUserEvents::InvalidateHistoryEvent);
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetPointSpritesSize(bool absoluteScale, double size)
{
  if (this->PointSpritesAbsoluteScale != absoluteScale || this->PointSpritesSize != size)
  {
    this->PointSpritesSize = size;
    this->PointSpritesAbsoluteScale = absoluteScale;
    this->PointSpritesConfigured = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetPointSpritesUseInstancing(bool useInstancing)
{
  if (this->PointSpritesUseInstancing != useInstancing)
  {
    this->PointSpritesUseInstancing = useInstancing;
    this->PointSpritesConfigured = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::ConfigureActorsProperties()
{
  assert(this->Importer);

  const double* surfaceColor = nullptr;
  if (this->SurfaceColor.has_value())
  {
    assert(this->SurfaceColor->size() == 3);
    surfaceColor = this->SurfaceColor->data();
  }

  const double* emissiveFactor = nullptr;
  if (this->EmissiveFactor.has_value())
  {
    assert(this->EmissiveFactor->size() == 3);
    emissiveFactor = this->EmissiveFactor->data();
  }

  bool setBackfaceCulling = false;
  bool backfaceCulling = true;
  if (this->BackfaceType.has_value())
  {
    setBackfaceCulling = true;
    if (this->BackfaceType.value() == "visible")
    {
      backfaceCulling = false;
    }
    else if (this->BackfaceType.value() == "hidden")
    {
      backfaceCulling = true;
    }
    else
    {
      setBackfaceCulling = false;
      F3DLog::Print(F3DLog::Severity::Warning,
        this->BackfaceType.value() + " is not a valid backface type, assuming it is not set");
    }
  }

  for (const auto& coloring : this->Importer->GetColoringActorsAndMappers())
  {
    if (this->EdgeVisible.has_value())
    {
      coloring.Actor->GetProperty()->SetEdgeVisibility(this->EdgeVisible.value());
      coloring.OriginalActor->GetProperty()->SetEdgeVisibility(this->EdgeVisible.value());
    }

    if (this->LineWidth.has_value())
    {
      coloring.Actor->GetProperty()->SetLineWidth(this->LineWidth.value());
      coloring.OriginalActor->GetProperty()->SetLineWidth(this->LineWidth.value());
    }

    if (this->PointSize.has_value())
    {
      coloring.Actor->GetProperty()->SetPointSize(this->PointSize.value());
      coloring.OriginalActor->GetProperty()->SetPointSize(this->PointSize.value());
    }

    if (setBackfaceCulling)
    {
      coloring.Actor->GetProperty()->SetBackfaceCulling(backfaceCulling);
      coloring.OriginalActor->GetProperty()->SetBackfaceCulling(backfaceCulling);
    }

    if (surfaceColor)
    {
      double linearColor[3];
      linearColor[0] = std::pow(surfaceColor[0], 2.2);
      linearColor[1] = std::pow(surfaceColor[1], 2.2);
      linearColor[2] = std::pow(surfaceColor[2], 2.2);
      coloring.Actor->GetProperty()->SetColor(linearColor);
      coloring.OriginalActor->GetProperty()->SetColor(linearColor);
    }

    if (this->Opacity.has_value())
    {
      vtkInformation* info = coloring.OriginalActor->GetPropertyKeys();
      if (!info || !info->Has(vtkF3DImporter::ACTOR_IS_ARMATURE()))
      {
        coloring.Actor->GetProperty()->SetOpacity(this->Opacity.value());
        coloring.OriginalActor->GetProperty()->SetOpacity(this->Opacity.value());
      }
    }

    if (this->Roughness.has_value())
    {
      coloring.Actor->GetProperty()->SetRoughness(this->Roughness.value());
      coloring.OriginalActor->GetProperty()->SetRoughness(this->Roughness.value());
    }

    if (this->Metallic.has_value())
    {
      coloring.Actor->GetProperty()->SetMetallic(this->Metallic.value());
      coloring.OriginalActor->GetProperty()->SetMetallic(this->Metallic.value());
    }

    if (this->BaseIOR.has_value())
    {
      coloring.Actor->GetProperty()->SetBaseIOR(this->BaseIOR.value());
      coloring.OriginalActor->GetProperty()->SetBaseIOR(this->BaseIOR.value());
    }

    // Textures
    if (this->TexturesTransform.has_value())
    {
      const std::vector<double> texTransform = this->TexturesTransform.value();
      const double transform[] = {                              //
        texTransform[0], texTransform[1], texTransform[2], 0.0, //
        texTransform[3], texTransform[4], texTransform[5], 0.0, //
        texTransform[6], texTransform[7], texTransform[8], 0.0, //
        0.0, 0.0, 0.0, 1.0
      };

      this->ConfigureActorTextureTransform(coloring.OriginalActor, transform);
      this->ConfigureActorTextureTransform(coloring.Actor, transform);
    }

    if (this->TextureBaseColor.has_value())
    {
      auto colorTex = ::GetTexture(this->TextureBaseColor.value(), true);
      coloring.Actor->GetProperty()->SetBaseColorTexture(colorTex);
      coloring.OriginalActor->GetProperty()->SetBaseColorTexture(colorTex);

      // If the input texture is RGBA, flag the coloring.Actor as translucent
      if (colorTex && colorTex->GetImageDataInput(0)->GetNumberOfScalarComponents() == 4)
      {
        coloring.Actor->ForceTranslucentOn();
        coloring.OriginalActor->ForceTranslucentOn();
      }
    }

    if (this->TextureMaterial.has_value())
    {
      auto matTex = ::GetTexture(this->TextureMaterial.value());
      coloring.Actor->GetProperty()->SetORMTexture(matTex);
      coloring.OriginalActor->GetProperty()->SetORMTexture(matTex);
    }

    if (this->TextureEmissive.has_value())
    {
      auto emissTex = ::GetTexture(this->TextureEmissive.value(), true);
      coloring.Actor->GetProperty()->SetEmissiveTexture(emissTex);
      coloring.OriginalActor->GetProperty()->SetEmissiveTexture(emissTex);
    }

    if (emissiveFactor)
    {
      coloring.Actor->GetProperty()->SetEmissiveFactor(emissiveFactor);
      coloring.OriginalActor->GetProperty()->SetEmissiveFactor(emissiveFactor);
    }

    if (this->TextureNormal.has_value())
    {
      auto normTex = ::GetTexture(this->TextureNormal.value());
      coloring.Actor->GetProperty()->SetNormalTexture(normTex);
      coloring.OriginalActor->GetProperty()->SetNormalTexture(normTex);
    }

    if (this->NormalScale.has_value())
    {
      coloring.Actor->GetProperty()->SetNormalScale(this->NormalScale.value());
      coloring.OriginalActor->GetProperty()->SetNormalScale(this->NormalScale.value());
    }

    if (this->Unlit.has_value())
    {
      coloring.Actor->GetProperty()->SetLighting(!this->Unlit.value());
      coloring.OriginalActor->GetProperty()->SetLighting(!this->Unlit.value());
    }

    if (this->TextureMatCap.has_value())
    {
      auto matCapTex = ::GetTexture(this->TextureMatCap.value());
      coloring.Actor->GetProperty()->SetTexture("matcap", matCapTex);
      coloring.OriginalActor->GetProperty()->SetTexture("matcap", matCapTex);
    }

    if (this->EnableCheckerBoard)
    {
      vtkPolyData* polydata = vtkPolyData::SafeDownCast(coloring.Actor->GetMapper()->GetInput());
      const bool actorHasUV = polydata && polydata->GetPointData()->GetTCoords();

      if (actorHasUV)
      {
        if (!this->CheckerBoardReader)
        {
          this->CheckerBoardReader = vtkSmartPointer<vtkPNGReader>::New();
#if VTK_VERSION_NUMBER >= VTK_VERSION_CHECK(9, 5, 20251016)
          vtkNew<vtkMemoryResourceStream> stream;
          stream->SetBuffer(F3DCheckerBoard, sizeof(F3DCheckerBoard));
          this->CheckerBoardReader->SetStream(stream);
#else
          this->CheckerBoardReader->SetMemoryBuffer(F3DCheckerBoard);
          this->CheckerBoardReader->SetMemoryBufferLength(sizeof(F3DCheckerBoard));
#endif
        }

        if (!this->CheckerBoardTexture)
        {
          this->CheckerBoardReader->Update();
          this->CheckerBoardTexture = vtkSmartPointer<vtkTexture>::New();
          this->CheckerBoardTexture->SetInputConnection(this->CheckerBoardReader->GetOutputPort());
          this->CheckerBoardTexture->UseSRGBColorSpaceOn();
          this->CheckerBoardTexture->SetColorModeToDirectScalars();
        }

        assert(this->CheckerBoardTexture);
        coloring.Actor->GetProperty()->SetBaseColorTexture(this->CheckerBoardTexture);
        coloring.OriginalActor->GetProperty()->SetBaseColorTexture(this->CheckerBoardTexture);
        coloring.Actor->GetProperty()->SetMetallic(0.f);
        coloring.OriginalActor->GetProperty()->SetMetallic(0.f);
        coloring.Actor->GetProperty()->SetBaseIOR(1.f);
        coloring.OriginalActor->GetProperty()->SetBaseIOR(1.f);
        coloring.Actor->GetProperty()->SetNormalTexture(nullptr);
        coloring.OriginalActor->GetProperty()->SetNormalTexture(nullptr);
        coloring.Actor->GetProperty()->SetEmissiveTexture(nullptr);
        coloring.OriginalActor->GetProperty()->SetEmissiveTexture(nullptr);
      }
      else
      {
        F3DLog::Print(F3DLog::Severity::Warning,
          "Texture coordinates are required to display checkerboard texture.");
      }
    }

#if VTK_VERSION_NUMBER >= VTK_VERSION_CHECK(9, 7, 20261016)
    // exclude armature from shadows
    vtkInformation* info = coloring.OriginalActor->GetPropertyKeys();
    if (info && info->Has(vtkF3DImporter::ACTOR_IS_ARMATURE()))
    {
      coloring.OriginalActor->GetPropertyKeys()->Set(
        vtkShadowMapBakerPass::OCCLUDER(), this->ArmatureVisible);
      coloring.OriginalActor->GetPropertyKeys()->Set(vtkShadowMapPass::RECEIVER(), 0);
    }
#endif
  }

  for (const auto& sprites : this->Importer->GetPointSpritesActorsAndMappers())
  {
    if (surfaceColor)
    {
      double linearColor[3];
      linearColor[0] = std::pow(surfaceColor[0], 2.2);
      linearColor[1] = std::pow(surfaceColor[1], 2.2);
      linearColor[2] = std::pow(surfaceColor[2], 2.2);
      sprites.Actor->GetProperty()->SetColor(linearColor);
    }

    if (this->Opacity.has_value())
    {
      sprites.Actor->GetProperty()->SetOpacity(this->Opacity.value());
    }
  }

  this->ActorsPropertiesConfigured = true;
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::ConfigurePointSprites()
{
  if (this->GetBlendingMode() == vtkF3DRenderer::BlendingMode::SORT &&
    !vtkShader::IsComputeShaderSupported())
  {
    F3DLog::Print(F3DLog::Severity::Warning,
      "Compute shaders are not supported, gaussians are not sorted, resulting in blending "
      "artifacts");
  }

  const vtkBoundingBox& bbox = this->Importer->GetGeometryBoundingBox();

  double scaleFactor = 1.0;
  if (!this->PointSpritesAbsoluteScale && bbox.IsValid())
  {
    scaleFactor = this->PointSpritesSize * bbox.GetDiagonalLength() * 0.001;
  }

  for (const auto& sprites : this->Importer->GetPointSpritesActorsAndMappers())
  {
    vtkF3DPointSplatMapper* splatMapper = vtkF3DPointSplatMapper::SafeDownCast(sprites.Mapper);
    splatMapper->SetUseInstancing(this->PointSpritesUseInstancing);

    // in order to make sure the sprites are at least 1 pixel large we set a lowpass matrix
    // that will convolve the splat with another isotropic splat
    // the value 0.3 is coming from the Gaussian Splatting paper
    // ideally we should expose this as a parameter
    const int* viewport = this->GetSize();

    float lowPass[3] = { 0.3f / (viewport[0] * viewport[0]), 0.f,
      0.3f / (viewport[1] * viewport[1]) };

    // if the original mapper is a vtkF3DPointSplatMapper, we can configure it for instancing
    vtkF3DPointSplatMapper* originalSplatMapper =
      vtkF3DPointSplatMapper::SafeDownCast(sprites.OriginalActor->GetMapper());
    if (originalSplatMapper)
    {
      originalSplatMapper->SetUseInstancing(this->PointSpritesUseInstancing);
      originalSplatMapper->SetLowpassMatrix(lowPass);
    }

    // add SDF functions
    vtkShaderProperty* sp = sprites.Actor->GetShaderProperty();
    sp->ClearAllFragmentShaderReplacements();

    const std::string sdfFunctions = vtkF3DPointSplatUtilsSDF;
    sp->AddFragmentShaderReplacement(
      "//VTK::PositionVC::Dec\n", true, sdfFunctions + "//VTK::PositionVC::Dec\n", true);

    sprites.Mapper->EmissiveOff();
    sprites.Mapper->SetScaleFactor(scaleFactor);
    sprites.Mapper->SetLowpassMatrix(lowPass);

    vtkPolyData* polyData = vtkPolyData::SafeDownCast(sprites.Mapper->GetInput());
    const char* scaleArray = sprites.Mapper->GetScaleArray();
    const char* rotationArray = sprites.Mapper->GetRotationArray();
    if (polyData && (scaleArray || polyData->GetPointData()->HasArray("scale")) &&
      (rotationArray || polyData->GetPointData()->HasArray("rotation")))
    {
      sprites.Mapper->AnisotropicOn();

      if (!scaleArray)
      {
        sprites.Mapper->SetScaleArray("scale");
      }
      if (!rotationArray)
      {
        sprites.Mapper->SetRotationArray("rotation");
      }
    }
    else
    {
      sprites.Mapper->AnisotropicOff();
      sprites.Mapper->SetRotationArray(nullptr);
      sprites.Mapper->SetScaleArray(nullptr);
    }

    if (this->PointSpritesType == SplatType::GAUSSIAN)
    {
      sprites.Mapper->SetBoundScale(3.0);
      sprites.Mapper->SetSplatShaderCode(nullptr); // gaussian is the default VTK shader
      sprites.Actor->ForceTranslucentOn();
    }
    else if (this->PointSpritesType == SplatType::SPHERE)
    {
      sprites.Mapper->SetBoundScale(1.1);
      sprites.Mapper->SetSplatShaderCode(
        "//VTK::Color::Impl\n"
        "float dist = sdCircle(offsetVCVSOutput, 1.0);\n"
        "opacity = fill(dist);\n"
        // -dist is the cosine of the angle between the camera
        // direction (Z) and the normal of the "sphere"
        // so scaling with this value gives an approximation of the Lambertian diffuse
        "diffuseColor *= clamp(-dist, 0.0, 1.0);\n");

      sprites.Actor->ForceTranslucentOff();
    }
    else if (this->PointSpritesType == SplatType::CIRCLE)
    {
      sprites.Mapper->SetBoundScale(1.1);
      sprites.Mapper->SetSplatShaderCode(
        "//VTK::Color::Impl\n"
        "opacity = stroke(sdCircle(offsetVCVSOutput, 1.0), 2.0);\n");

      sprites.Actor->ForceTranslucentOff();
    }
    else if (this->PointSpritesType == SplatType::STD_DEV)
    {
      sprites.Mapper->SetBoundScale(3.1);
      sprites.Mapper->SetSplatShaderCode(
        "//VTK::Color::Impl\n"
        "opacity = fill(sdCircle(offsetVCVSOutput, 1.0));\n"
        "opacity += stroke(sdCircle(offsetVCVSOutput, 2.0), 2.0);\n"
        "opacity += stroke(sdCircle(offsetVCVSOutput, 3.0), 1.0);\n"
        "opacity = clamp(opacity, 0.0, 1.0);\n");

      sprites.Actor->ForceTranslucentOff();
    }
    else if (this->PointSpritesType == SplatType::BOUND)
    {
      sprites.Mapper->SetBoundScale(3.1);
      sprites.Mapper->SetSplatShaderCode(
        "//VTK::Color::Impl\n"
        "vec2 g = fwidth(offsetVCVSOutput);\n"
        "vec2 p = offsetVCVSOutput / g;\n"
        "opacity = strokePx(sdRoundBox(p, vec2(3.0) / g, 4.0), 2.0);\n");

      sprites.Actor->ForceTranslucentOff();
    }
    else if (this->PointSpritesType == SplatType::CROSS)
    {
      sprites.Mapper->SetBoundScale(1.1);
      sprites.Mapper->SetSplatShaderCode(
        "//VTK::Color::Impl\n"
        "vec2 g = fwidth(offsetVCVSOutput);\n"
        "vec2 p = offsetVCVSOutput / g;\n"
        "float d1 = sdSegment(p, vec2(0., -1.0) / g, vec2(0., 1.0) / g);\n"
        "float d2 = sdSegment(p, vec2(-1.0, 0.) / g, vec2(1.0, 0.) / g);\n"
        "const float thickness = 2.0;\n"
        "d1 = opShift(d1, thickness);\n"
        "d2 = opShift(d2, thickness);\n"
        "opacity = fillPx(opRoundMerge(d1, d2, thickness));\n");

      sprites.Actor->ForceTranslucentOff();
    }
  }

  this->PointSpritesConfigured = true;
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::ConfigureNormalGlyphs()
{
  const bool normalGlyphsVisible =
    (this->CurrentRenderingMode == RenderingMode::OPENGL) && this->UseNormalGlyphs;
  for (const auto& normalGlyph : this->Importer->GetNormalGlyphsActorsAndMappers())
  {
    if (normalGlyphsVisible && !normalGlyph.InputDataHasNormals)
    {
      F3DLog::Print(F3DLog::Severity::Warning,
        "Data does not contain any normals to display the normal glyphs with");
      continue;
    }

    if (this->LineWidth.has_value())
    {
      normalGlyph.Actor->GetProperty()->SetLineWidth(this->LineWidth.value());
    }

    vtkSmartPointer<vtkAlgorithm> glyphSource;

    switch (this->GlyphShape)
    {
      case NormalGlyphShape::ARROW:
        glyphSource = vtkSmartPointer<vtkArrowSource>::New();
        break;
      case NormalGlyphShape::CONE:
      {
        const vtkNew<vtkConeSource> coneSource;
        coneSource->SetRadius(0.1);
        coneSource->SetResolution(16);
        coneSource->SetCenter(0.5, 0.0, 0.0);
        glyphSource = coneSource;
        break;
      }
      break;
      case NormalGlyphShape::CYLINDER:
      {
        const vtkNew<vtkCylinderSource> cylinderSource;
        cylinderSource->SetRadius(0.1);
        cylinderSource->SetResolution(16);
        const vtkNew<vtkTransform> transformFilter;
        transformFilter->RotateZ(-90.0);
        transformFilter->Translate(0.0, 0.5, 0.0);
        const vtkNew<vtkTransformFilter> transformPolyDataFilter;
        transformPolyDataFilter->SetInputConnection(cylinderSource->GetOutputPort());
        transformPolyDataFilter->SetTransform(transformFilter);
        glyphSource = transformPolyDataFilter;
        break;
      }
      case NormalGlyphShape::LINE:
      {
        const vtkNew<vtkLineSource> lineSource;
        lineSource->SetPoint1(0.0, 0.0, 0.0);
        lineSource->SetPoint2(1.0, 0.0, 0.0);
        glyphSource = lineSource;
        break;
      }
    }

    normalGlyph.GlyphMapper->SetSourceConnection(glyphSource->GetOutputPort());

    this->UpdateNormalGlyphsScale();

    const double* normalGlyphColor = this->NormalGlyphColor.data();
    // default color (0.82, 0.82, 0.82) is (0.65, 0.65, 0.65) in linear space
    // which match the default generic importer surface color
    double linearColor[3];
    linearColor[0] = std::pow(normalGlyphColor[0], 2.2);
    linearColor[1] = std::pow(normalGlyphColor[1], 2.2);
    linearColor[2] = std::pow(normalGlyphColor[2], 2.2);
    normalGlyph.Actor->GetProperty()->SetColor(linearColor);
    normalGlyph.Actor->SetVisibility(normalGlyphsVisible);
  }

  this->NormalGlyphsConfigured = true;
}
//----------------------------------------------------------------------------
void vtkF3DRenderer::UpdateLightRepresentations()
{
  constexpr double maxConeAngle = 89.0;
  constexpr double pointLightConeAngle = 90.0;

  vtkCollectionSimpleIterator it;
  vtkLightCollection* lc = this->GetLights();
  vtkLight* light = nullptr;
  std::set<vtkLight*> visitedLights;
  for (lc->InitTraversal(it); (light = lc->GetNextLight(it));)
  {
    // ignore camera lights
    const int lightType = light->GetLightType();
    if (lightType == VTK_LIGHT_TYPE_CAMERA_LIGHT || lightType == VTK_LIGHT_TYPE_HEADLIGHT)
    {
      continue;
    }

    visitedLights.insert(light);

    auto& lightRep = this->LightRepresentations[light];

    if (lightRep.representation == nullptr)
    {
      lightRep.representation = vtkSmartPointer<vtkLightRepresentation>::New();
    }
    if (lightRep.widget == nullptr)
    {
      lightRep.widget = vtkSmartPointer<vtkLightWidget>::New();
      lightRep.widget->SetRepresentation(lightRep.representation);
      lightRep.widget->SetInteractor(this->RenderWindow->GetInteractor());
      lightRep.widget->SetProcessEvents(false);
    }

    lightRep.representation->SetLightPosition(light->GetTransformedPosition());
    lightRep.representation->SetFocalPoint(light->GetTransformedFocalPoint());
    if (light->GetPositional() && light->GetConeAngle() < maxConeAngle)
    {
      lightRep.representation->SetPositional(light->GetPositional());
      lightRep.representation->SetConeAngle(light->GetConeAngle());
    }
    else
    {
      lightRep.representation->SetPositional(false);
    }
    if (light->GetPositional() && light->GetConeAngle() == pointLightConeAngle)
    {
      lightRep.representation->SetFocalPoint(lightRep.representation->GetLightPosition());
    }
    lightRep.representation->SetLightColor(light->GetDiffuseColor());

    if (this->LightRepresentationVisible)
    {
      lightRep.widget->On();
    }
    else
    {
      lightRep.widget->Off();
    }
  }

  // remove unwanted light representations
  for (auto repItr = this->LightRepresentations.begin();
       repItr != this->LightRepresentations.end();)
  {
    if (visitedLights.count(repItr->first))
    {
      repItr++;
      continue;
    }

    // safely removing the widget and representation
    repItr->second.widget->Off();

    repItr = this->LightRepresentations.erase(repItr);
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::UpdateNormalGlyphsScale()
{
  const double normalGlyphScaleMultiplier = 0.15 * this->NormalGlyphScaleMultiplier;
  const auto getScale = [](vtkCamera* camera)
  {
    if (camera->GetParallelProjection())
    {
      return camera->GetParallelScale();
    }
    else
    {
      const double angle = vtkMath::RadiansFromDegrees(camera->GetViewAngle());
      const double distance = camera->GetDistance();
      return distance * std::tan(0.5 * angle);
    }
  };

  const double scaleFactor = getScale(this->GetActiveCamera()) * normalGlyphScaleMultiplier;

  for (const auto& normalGlyph : this->Importer->GetNormalGlyphsActorsAndMappers())
  {
    normalGlyph.GlyphMapper->SetScaleFactor(scaleFactor);
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::ShowScalarBar(bool show)
{
  if (this->ScalarBarVisible != show)
  {
    this->ScalarBarVisible = show;
    this->CheatSheetConfigured = false;
    this->ColoringConfigured = false;
  }
}

// ---------------------------------------------------------------------------
void vtkF3DRenderer::SetUseNormalGlyphs(bool use)
{
  if (this->UseNormalGlyphs != use)
  {
    this->CheatSheetConfigured = false;
    this->NormalGlyphsConfigured = false;
    this->UseNormalGlyphs = use;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetUsePointSprites(bool use)
{
  if (this->UsePointSprites != use)
  {
    this->UsePointSprites = use;
    this->CheatSheetConfigured = false;
    this->ColoringConfigured = false;
    this->PointSpritesConfigured = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetUseVolume(bool use)
{
  if (this->UseVolume != use)
  {
    this->UseVolume = use;
    this->CheatSheetConfigured = false;
    this->ColoringConfigured = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetUseInverseOpacityFunction(bool use)
{
  assert(this->Importer);

  if (this->UseInverseOpacityFunction != use)
  {
    this->UseInverseOpacityFunction = use;
    for (const auto& volume : this->Importer->GetVolumePropsAndMappers())
    {
      if (volume.Prop)
      {
        vtkPiecewiseFunction* pwf = volume.Prop->GetProperty()->GetScalarOpacity();
        double range[2];
        pwf->GetRange(range);

        pwf->RemoveAllPoints();

        vtkF3DRenderer::ConfigureOpacityTransferFunction(
          pwf, range, this->OpacityMap, this->UseInverseOpacityFunction);
      }
    }
    this->VolumePropsAndMappersConfigured = false;
    this->CheatSheetConfigured = false;
    this->ColoringConfigured = false;
    this->OpacityTransferFunctionConfigured = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetScalarBarRange(const std::optional<std::vector<double>>& range)
{
  if (this->UserScalarBarRange != range)
  {
    this->UserScalarBarRange = range;
    this->ColorTransferFunctionConfigured = false;
    this->ColoringMappersConfigured = false;
    this->ColoringPointSpritesMappersConfigured = false;
    this->VolumePropsAndMappersConfigured = false;
    this->ScalarBarActorConfigured = false;
    this->ColoringConfigured = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetColormap(const std::vector<double>& colormap)
{
  if (this->Colormap != colormap)
  {
    this->Colormap = colormap;

    this->ColorTransferFunctionConfigured = false;
    this->ColoringMappersConfigured = false;
    this->ColoringPointSpritesMappersConfigured = false;
    this->VolumePropsAndMappersConfigured = false;

    this->ScalarBarActorConfigured = false;
    this->ColoringConfigured = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetColormapDiscretization(std::optional<int> discretization)
{
  if (this->ColormapDiscretization != discretization)
  {
    this->ColormapDiscretization = discretization;

    this->ColorTransferFunctionConfigured = false;
    this->ColoringMappersConfigured = false;
    this->ColoringPointSpritesMappersConfigured = false;
    this->VolumePropsAndMappersConfigured = false;

    this->ScalarBarActorConfigured = false;
    this->ColoringConfigured = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetOpacityMap(const std::vector<double>& opacityMap)
{
  if (this->OpacityMap != opacityMap)
  {
    this->OpacityMap = opacityMap;

    this->OpacityTransferFunctionConfigured = false;
    this->VolumePropsAndMappersConfigured = false;
    this->ColoringConfigured = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetColoring(ColoringMode mode)
{
  if (mode != this->Coloring)
  {
    this->Coloring = mode;
    this->ColorTransferFunctionConfigured = false;
    this->OpacityTransferFunctionConfigured = false;
    this->ColoringMappersConfigured = false;
    this->ColoringPointSpritesMappersConfigured = false;
    this->VolumePropsAndMappersConfigured = false;
    this->ScalarBarActorConfigured = false;
    this->CheatSheetConfigured = false;
    this->ColoringConfigured = false;
    this->ExpandingRangeSet = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetDataFieldForColoring(const DataField& dataField)
{
  if (dataField != this->DataFieldForColoring)
  {
    this->DataFieldForColoring = dataField;
    this->ColorTransferFunctionConfigured = false;
    this->OpacityTransferFunctionConfigured = false;
    this->ColoringMappersConfigured = false;
    this->ColoringPointSpritesMappersConfigured = false;
    this->VolumePropsAndMappersConfigured = false;
    this->ScalarBarActorConfigured = false;
    this->CheatSheetConfigured = false;
    this->ColoringConfigured = false;
    this->ExpandingRangeSet = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetArrayNameForColoring(const std::optional<std::string>& arrayName)
{
  if (arrayName != this->ArrayNameForColoring)
  {
    this->ArrayNameForColoring = arrayName;
    this->ColorTransferFunctionConfigured = false;
    this->OpacityTransferFunctionConfigured = false;
    this->ColoringMappersConfigured = false;
    this->ColoringPointSpritesMappersConfigured = false;
    this->VolumePropsAndMappersConfigured = false;
    this->ScalarBarActorConfigured = false;
    this->CheatSheetConfigured = false;
    this->ColoringConfigured = false;
    this->ExpandingRangeSet = false;
  }
}

//----------------------------------------------------------------------------
std::optional<std::string> vtkF3DRenderer::GetArrayNameForColoring() const
{
  return this->ArrayNameForColoring;
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetArrayIsCellData(const std::optional<bool>& arrayIsCellData)
{
  if (arrayIsCellData != this->ArrayIsCellData)
  {
    this->ArrayIsCellData = arrayIsCellData;
    this->ColorTransferFunctionConfigured = false;
    this->OpacityTransferFunctionConfigured = false;
    this->ColoringMappersConfigured = false;
    this->ColoringPointSpritesMappersConfigured = false;
    this->VolumePropsAndMappersConfigured = false;
    this->ScalarBarActorConfigured = false;
    this->CheatSheetConfigured = false;
    this->ColoringConfigured = false;
    this->ExpandingRangeSet = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetComponentForColoring(const std::optional<int>& component)
{
  if (component != this->ComponentForColoring)
  {
    this->ComponentForColoring = component;
    this->ColorTransferFunctionConfigured = false;
    this->OpacityTransferFunctionConfigured = false;
    this->ColoringMappersConfigured = false;
    this->ColoringPointSpritesMappersConfigured = false;
    this->VolumePropsAndMappersConfigured = false;
    this->ScalarBarActorConfigured = false;
    this->CheatSheetConfigured = false;
    this->ColoringConfigured = false;
    this->ExpandingRangeSet = false;
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetXRMode(bool enable, bool showBbox)
{
  // OpenXR not tested yet
  // LCOV_EXCL_START
  if (enable != this->UseXR)
  {
    this->UseXR = enable;
    this->RenderPassesConfigured = false;
  }

  if (this->UseXR)
  {
    this->ClippingRangeExpansion = 0.05;

    if (showBbox)
    {
      this->AddActor(this->XRBBoxActor);
    }
    else
    {
      this->RemoveActor(this->XRBBoxActor);
    }
  }
  // LCOV_EXCL_STOP
}
//----------------------------------------------------------------------------
void vtkF3DRenderer::SetLightRepresentationVisibility(bool visible)
{
  // Make sure all lights are being tracked by a representation
  if (this->LightRepresentationVisible != visible)
  {
    this->LightRepresentationVisible = visible;
    this->UpdateLightRepresentations();
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::ConfigureColoringAndVisibilities()
{
  assert(this->Importer);

  // Recover coloring information and update handler
  F3DColoringInfoHandler& coloringHandler = this->Importer->GetColoringInfoHandler();

  const bool forcePoints = this->DataFieldForColoring == DataField::POINTS;
  const bool forceCells = this->DataFieldForColoring == DataField::CELLS;

  const auto info = coloringHandler.SetCurrentColoring(
    forcePoints, forceCells, this->ArrayIsCellData, this->ArrayNameForColoring, false);

  const bool hasColoring =
    info.has_value() && this->Coloring != vtkF3DRenderer::ColoringMode::MATERIAL;
  if (hasColoring && !this->ColorTransferFunctionConfigured)
  {
    if (this->Coloring == vtkF3DRenderer::ColoringMode::SCIVIS)
    {
      this->ConfigureRangeAndCTFForColoring(info.value());
    }
    this->ColorTransferFunctionConfigured = true;
  }

  // Handle surface geometry
  const bool geometriesVisible = (this->CurrentRenderingMode != RenderingMode::OPENGL) ||
    (!this->UseVolume && !this->UsePointSprites);
  for (const auto& coloring : this->Importer->GetColoringActorsAndMappers())
  {
    if (geometriesVisible &&
      !(coloring.OriginalActor->GetPropertyKeys() &&
        coloring.OriginalActor->GetPropertyKeys()->Has(vtkF3DMetaImporter::ACTOR_HIDDEN())))
    {
      bool visible = false;
      if (hasColoring)
      {
        // Rely on the previous state of scalar visibility to know if we should show the
        // coloring.Actor by default
        visible = coloring.Mapper->GetScalarVisibility();
        if (!this->ColoringMappersConfigured)
        {
          visible = vtkF3DRenderer::ConfigureMapperForColoring(coloring.Mapper, info.value().Name,
            this->Coloring == vtkF3DRenderer::ColoringMode::DIRECT, this->ComponentForColoring,
            this->ColorTransferFunction, this->ColorRange, info.value().IsCellData);
        }
      }
      coloring.Actor->SetVisibility(visible);
      coloring.OriginalActor->SetVisibility(!visible);
    }
    else
    {
      coloring.Actor->VisibilityOff();
      coloring.OriginalActor->VisibilityOff();
    }
  }
  if (geometriesVisible)
  {
    this->ColoringMappersConfigured = true;
  }

  // Handle point sprites
  const bool pointSpritesVisible = (this->CurrentRenderingMode == RenderingMode::OPENGL) &&
    !this->UseVolume && this->UsePointSprites;
  for (const auto& sprites : this->Importer->GetPointSpritesActorsAndMappers())
  {
    if (pointSpritesVisible &&
      !(sprites.OriginalActor->GetPropertyKeys() &&
        sprites.OriginalActor->GetPropertyKeys()->Has(vtkF3DMetaImporter::ACTOR_HIDDEN())))
    {
      sprites.Actor->VisibilityOn();
      if (hasColoring)
      {
        if (!this->ColoringPointSpritesMappersConfigured)
        {
          vtkF3DRenderer::ConfigureMapperForColoring(sprites.Mapper, info.value().Name,
            this->Coloring == vtkF3DRenderer::ColoringMode::DIRECT, this->ComponentForColoring,
            this->ColorTransferFunction, this->ColorRange, info.value().IsCellData);
        }
      }
      sprites.Mapper->SetScalarVisibility(hasColoring);
    }
    else
    {
      sprites.Actor->VisibilityOff();
    }
  }
  if (pointSpritesVisible)
  {
    this->ColoringPointSpritesMappersConfigured = true;
  }

  // Handle Volume prop
  const bool volumeVisible =
    (this->CurrentRenderingMode == RenderingMode::OPENGL) && this->UseVolume;
  const auto& volPropsAndMappers = this->Importer->GetVolumePropsAndMappers();
  for (const auto& volume : volPropsAndMappers)
  {
    if (volumeVisible &&
      !(volume.OriginalActor->GetPropertyKeys() &&
        volume.OriginalActor->GetPropertyKeys()->Has(vtkF3DMetaImporter::ACTOR_HIDDEN())))
    {
      bool visible = false;
      if (hasColoring)
      {
        // Initialize the visibility based on the mapper configuration
        visible = !std::string(volume.Mapper->GetArrayName()).empty();
        if (!this->VolumePropsAndMappersConfigured)
        {
          visible = vtkF3DRenderer::ConfigureVolumeForColoring(volume.Mapper, volume.Prop,
            info.value().Name, this->Coloring == vtkF3DRenderer::ColoringMode::DIRECT,
            this->ComponentForColoring, this->ColorTransferFunction, this->OpacityMap,
            this->ColorRange, this->OpacityTransferFunctionConfigured, info.value().IsCellData,
            this->UseInverseOpacityFunction);
          if (!visible)
          {
            F3DLog::Print(F3DLog::Severity::Warning,
              "Cannot find the array \"" + info.value().Name + "\" to display volume with");
          }
        }
      }
      else
      {
        F3DLog::Print(
          F3DLog::Severity::Warning, "Volume rendering in material color mode is invalid");
      }
      volume.Prop->SetVisibility(visible);
    }
    else
    {
      volume.Prop->VisibilityOff();
    }
  }
  if (volumeVisible)
  {
    if (!this->VolumePropsAndMappersConfigured && volPropsAndMappers.size() == 0 &&
      this->Importer->GetColoringActorsAndMappers().size() > 0)
    {
      F3DLog::Print(F3DLog::Severity::Error, "Cannot use volume with this data");
    }
    this->VolumePropsAndMappersConfigured = true;
  }

  // Handle scalar bar
  const bool barVisible =
    this->ScalarBarVisible && hasColoring && this->Coloring == vtkF3DRenderer::ColoringMode::SCIVIS;
  this->ScalarBarActor->SetVisibility(barVisible);
  if (barVisible && !this->ScalarBarActorConfigured)
  {
    vtkF3DRenderer::ConfigureScalarBarActorForColoring(
      this->ScalarBarActor, info.value().Name, this->ColorTransferFunction);
    this->ScalarBarActorConfigured = true;
  }

  this->RenderPassesConfigured = false;
  this->ColoringConfigured = true;
}

//----------------------------------------------------------------------------
std::string vtkF3DRenderer::GetColoringDescription()
{
  assert(this->Importer);

  std::stringstream stream;

  if (this->Coloring == vtkF3DRenderer::ColoringMode::MATERIAL)
  {
    return "Material";
  }

  auto info = this->Importer->GetColoringInfoHandler().GetCurrentColoringInfo();
  if (info.has_value())
  {
    stream << "Coloring using " << (info.value().IsCellData ? "cell" : "point") << " array named "
           << info.value().Name << ", " << vtkF3DRenderer::ComponentToString();
  }
  else
  {
    stream << "No coloring array";
  }
  return stream.str();
}

//----------------------------------------------------------------------------
bool vtkF3DRenderer::ConfigureMapperForColoring(vtkPolyDataMapper* mapper, const std::string& name,
  bool directColor, const std::optional<int>& component, vtkColorTransferFunction* ctf,
  double range[2], bool cellFlag)
{
  vtkDataSetAttributes* data = cellFlag
    ? static_cast<vtkDataSetAttributes*>(mapper->GetInput()->GetCellData())
    : static_cast<vtkDataSetAttributes*>(mapper->GetInput()->GetPointData());
  const vtkDataArray* array = data->GetArray(name.c_str());
  if (!array || (component.has_value() && (component.value() >= array->GetNumberOfComponents())))
  {
    mapper->ScalarVisibilityOff();
    return false;
  }

  mapper->SetColorModeToMapScalars();
  mapper->SelectColorArray(name.c_str());
  mapper->SetScalarMode(
    cellFlag ? VTK_SCALAR_MODE_USE_CELL_FIELD_DATA : VTK_SCALAR_MODE_USE_POINT_FIELD_DATA);
  mapper->ScalarVisibilityOn();

  if (directColor)
  {
    if (array->GetNumberOfComponents() > 4)
    {
      // comp > 4 is actually not supported and would fail with a vtk error
      F3DLog::Print(F3DLog::Severity::Warning,
        "Direct scalars rendering not supported by array with more than 4 components");
      return false;
    }
    else
    {
      mapper->SetColorModeToDirectScalars();
    }
  }
  else
  {
    mapper->SetColorModeToMapScalars();
    mapper->SetScalarRange(range);
    mapper->SetLookupTable(ctf);
  }
  return true;
}

//----------------------------------------------------------------------------
bool vtkF3DRenderer::ConfigureVolumeForColoring(vtkSmartVolumeMapper* mapper, vtkVolume* volume,
  const std::string& name, bool directColor, const std::optional<int>& component,
  vtkColorTransferFunction* ctf, const std::vector<double>& opacityMap, double range[2],
  bool& opacityTransferFunctionConfigured, bool cellFlag, bool inverseOpacityFlag)
{
  vtkDataSetAttributes* data = cellFlag
    ? static_cast<vtkDataSetAttributes*>(mapper->GetInput()->GetCellData())
    : static_cast<vtkDataSetAttributes*>(mapper->GetInput()->GetPointData());
  const vtkDataArray* array = data->GetArray(name.c_str());
  if (!array || (component.has_value() && (component.value() >= array->GetNumberOfComponents())))
  {
    // We rely on the selected scalar array to check if this mapper can be shown or not
    mapper->SelectScalarArray("");
    return false;
  }

  mapper->SetScalarMode(
    cellFlag ? VTK_SCALAR_MODE_USE_CELL_FIELD_DATA : VTK_SCALAR_MODE_USE_POINT_FIELD_DATA);
  mapper->SelectScalarArray(name.c_str());

  if (directColor)
  {
    if (array->GetNumberOfComponents() > 4)
    {
      // comp > 4 is actually not supported and would fail with a vtk error
      F3DLog::Print(F3DLog::Severity::Warning,
        "Direct scalars rendering not supported by array with more than 4 components");
      return false;
    }
    else
    {
      mapper->SetVectorMode(vtkSmartVolumeMapper::DISABLED);
    }
  }
  else if (!component.has_value())
  {
    mapper->SetVectorMode(vtkSmartVolumeMapper::MAGNITUDE);
  }
  else if (component.value() >= 0)
  {
    mapper->SetVectorMode(vtkSmartVolumeMapper::COMPONENT);
    mapper->SetVectorComponent(component.value());
  }

  vtkNew<vtkVolumeProperty> property;
  property->ShadeOff();
  property->SetInterpolationTypeToLinear();

  if (!directColor)
  {
    vtkPiecewiseFunction* otf = volume->GetProperty()->GetScalarOpacity();
    if (!opacityTransferFunctionConfigured)
    {
      otf->RemoveAllPoints();
      vtkF3DRenderer::ConfigureOpacityTransferFunction(otf, range, opacityMap, inverseOpacityFlag);
      opacityTransferFunctionConfigured = true;
    }

    property->SetColor(ctf);
    property->SetScalarOpacity(otf);
  }

  volume->SetProperty(property);
  return true;
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::ConfigureOpacityTransferFunction(vtkPiecewiseFunction* otf, double range[2],
  const std::vector<double>& opacityMap, bool inverseOpacityFlag)
{
  if (!otf)
  {
    return;
  }

  if (opacityMap.size() % 2 != 0 || opacityMap.empty())
  {
    F3DLog::Print(F3DLog::Severity::Warning,
      "Opacity map empty or with an odd number of elements, resetting to default linear opacity "
      "function");
    otf->AddPoint(range[0], inverseOpacityFlag ? 1.0 : 0.0);
    otf->AddPoint(range[1], inverseOpacityFlag ? 0.0 : 1.0);
  }
  else
  {
    for (size_t i = 0; i + 1 < opacityMap.size(); i += 2)
    {
      const double value = inverseOpacityFlag ? 1.0 - opacityMap[i + 1] : opacityMap[i + 1];
      otf->AddPoint(range[0] + (range[1] - range[0]) * opacityMap[i], value);
    }
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::ConfigureScalarBarActorForColoring(
  vtkScalarBarActor* scalarBar, std::string arrayName, vtkColorTransferFunction* ctf)
{
  if (this->DisplayDepth)
  {
    arrayName = "Depth";
  }
  else
  {
    arrayName += " (";
    arrayName += this->ComponentToString();
    arrayName += ")";
  }

  scalarBar->SetLookupTable(ctf);
  scalarBar->SetTitle(arrayName.c_str());
  scalarBar->SetNumberOfLabels(4);
  scalarBar->SetOrientationToHorizontal();
  scalarBar->SetWidth(0.8);
  scalarBar->SetHeight(::ScalarBarHeight);
  scalarBar->SetPosition(::ScalarBarPositionX, ::ScalarBarPositionY);
  scalarBar->SetMaximumNumberOfColors(512);
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::ConfigureRangeAndCTFForColoring(
  const F3DColoringInfoHandler::ColoringInfo& info)
{
  std::optional<int> componentIndex = this->ComponentForColoring;

  if (componentIndex.has_value() && (componentIndex.value() >= info.MaximumNumberOfComponents))
  {
    F3DLog::Print(F3DLog::Severity::Warning,
      std::string("Invalid component index: ") + std::to_string(componentIndex.value()));
    componentIndex.reset();
  }

  // Set range
  this->UsingExpandingRange = true;
  if (this->UserScalarBarRange.has_value())
  {
    if (this->UserScalarBarRange.value().size() == 2 &&
      this->UserScalarBarRange.value()[0] <= this->UserScalarBarRange.value()[1])
    {
      this->UsingExpandingRange = false;
      this->ColorRange[0] = this->UserScalarBarRange.value()[0];
      this->ColorRange[1] = this->UserScalarBarRange.value()[1];
    }
    else
    {
      F3DLog::Print(F3DLog::Severity::Warning,
        std::string("Invalid scalar range provided, using automatic range"));
    }
  }

  if (this->UsingExpandingRange)
  {
    double minRange;
    double maxRange;
    if (componentIndex.has_value())
    {
      minRange = info.ComponentRanges[componentIndex.value()][0];
      maxRange = info.ComponentRanges[componentIndex.value()][1];
    }
    else
    {
      minRange = this->DisplayDepth ? 0.0 : info.MagnitudeRange[0];
      maxRange = this->DisplayDepth ? 1.0 : info.MagnitudeRange[1];
    }
    if (this->ExpandingRangeSet)
    {
      // Only extend the range when already set
      this->ColorRange[0] = minRange < this->ColorRange[0] ? minRange : this->ColorRange[0];
      this->ColorRange[1] = maxRange > this->ColorRange[1] ? maxRange : this->ColorRange[1];
    }
    else
    {
      this->ColorRange[0] = minRange;
      this->ColorRange[1] = maxRange;
    }
    this->ExpandingRangeSet = true;
  }

  // Only adjust automatic ranges. Respect an explicit --coloring-range as-is.
  if (this->UsingExpandingRange)
  {
    constexpr double degenerateColoringRangeEpsilon = 1e-4;

    if (vtkMathUtilities::NearlyEqual(
          this->ColorRange[0], this->ColorRange[1], degenerateColoringRangeEpsilon))
    {
      this->ColorRange[0] -= degenerateColoringRangeEpsilon;
      this->ColorRange[1] += degenerateColoringRangeEpsilon;
    }
  }

  // Create lookup table
  this->ColorTransferFunction = vtkSmartPointer<vtkDiscretizableColorTransferFunction>::New();

  if (this->Colormap.size() > 0)
  {
    if (this->Colormap.size() % 4 == 0)
    {
      for (size_t i = 0; i < this->Colormap.size(); i += 4)
      {
        const double val = this->Colormap[i];
        const double r = this->Colormap[i + 1];
        const double g = this->Colormap[i + 2];
        const double b = this->Colormap[i + 3];
        this->ColorTransferFunction->AddRGBPoint(
          this->ColorRange[0] + val * (this->ColorRange[1] - this->ColorRange[0]), r, g, b);
      }
      if (this->ColormapDiscretization.has_value() && (this->ColormapDiscretization.value() > 0))
      {
        this->ColorTransferFunction->DiscretizeOn();
        this->ColorTransferFunction->SetNumberOfValues(this->ColormapDiscretization.value());
      }
      else
      {
        this->ColorTransferFunction->DiscretizeOff();
      }
    }
    else
    {
      F3DLog::Print(F3DLog::Severity::Warning,
        "Specified color map list count is not a multiple of 4, ignoring it.");
    }
  }

  if (this->ComponentForColoring.has_value())
  {
    this->ColorTransferFunction->SetVectorModeToComponent();
    this->ColorTransferFunction->SetVectorComponent(this->ComponentForColoring.value());
  }
  else
  {
    this->ColorTransferFunction->SetVectorModeToMagnitude();
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::CycleModeForColoring()
{
  ColoringMode nextColoring;
  if (this->Coloring == ColoringMode::MATERIAL)
  {
    nextColoring = ColoringMode::SCIVIS;
  }
  else if (this->Coloring == ColoringMode::SCIVIS)
  {
    nextColoring = ColoringMode::DIRECT;
  }
  else
  {
    nextColoring = ColoringMode::MATERIAL;
  }

  this->SetColoring(nextColoring);
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::ConfigureActorTextureTransform(vtkActor* actorBase, const double* matrix)
{
#if VTK_VERSION_NUMBER >= VTK_VERSION_CHECK(9, 5, 20250802)
  vtkInformationDoubleVectorKey* generalTextureTransformKey = vtkProp::GENERAL_TEXTURE_TRANSFORM();
#else
  vtkInformationDoubleVectorKey* generalTextureTransformKey = vtkProp::GeneralTextureTransform();
#endif

  vtkInformation* info = actorBase->GetPropertyKeys();
  if (info)
  {
    /**
     * The actor already has a property key dictionary
     * Check that the general texture transform exists and combine them together,
     * Otherwise set the property to our texture transform
     */

    double finalTransform[16] = {};
    for (int i = 0; i < 16; i++)
    {
      finalTransform[i] = matrix[i];
    }

    if (auto transformPtr = info->Get(generalTextureTransformKey))
    {
      // We need to create 4x4 vtk matrixes from the arrays
      vtkNew<vtkMatrix4x4> matTransform;
      matTransform->Multiply4x4(transformPtr, matrix, finalTransform);
    }
    info->Set(generalTextureTransformKey, finalTransform, 16);
  }
  else
  {
    /**
     * No dictionary found, add new dictionary with transform
     */
    vtkNew<vtkInformation> properties;
    properties->Set(generalTextureTransformKey, matrix, 16);
    actorBase->SetPropertyKeys(properties);
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::CycleArrayForColoring()
{
  assert(this->Importer);
  this->Importer->GetColoringInfoHandler().CycleColoringArray(
    this->DataFieldForColoring == DataField::POINTS,
    this->DataFieldForColoring == DataField::CELLS);
  auto info = this->Importer->GetColoringInfoHandler().GetCurrentColoringInfo();

  if (info.has_value())
  {
    this->SetArrayNameForColoring(info.value().Name);
    this->SetArrayIsCellData(info.value().IsCellData);
    if (this->ComponentForColoring >= info.value().MaximumNumberOfComponents)
    {
      // Cycle component if the current one is not valid
      this->CycleComponentForColoring();
    }
  }
  else
  {
    this->SetArrayNameForColoring(std::nullopt);
    this->SetArrayIsCellData(std::nullopt);
  }
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::CycleComponentForColoring()
{
  assert(this->Importer);

  auto info = this->Importer->GetColoringInfoHandler().GetCurrentColoringInfo();
  if (!info.has_value())
  {
    this->SetComponentForColoring(std::nullopt);
    return;
  }

  if (this->ComponentForColoring.has_value())
  {
    if (this->ComponentForColoring.value() >= info.value().MaximumNumberOfComponents - 1)
    {
      this->SetComponentForColoring(std::nullopt);
    }
    else
    {
      this->SetComponentForColoring(this->ComponentForColoring.value() + 1);
    }
  }
  else
  {
    this->SetComponentForColoring(0);
  }
}

//----------------------------------------------------------------------------
std::string vtkF3DRenderer::ComponentToString()
{
  assert(this->Importer);

  auto info = this->Importer->GetColoringInfoHandler().GetCurrentColoringInfo();
  if (!info.has_value())
  {
    return "No Array";
  }

  if (!this->ComponentForColoring.has_value() ||
    this->ComponentForColoring.value() >= info.value().MaximumNumberOfComponents)
  {
    return "Magnitude";
  }

  std::string componentName;
  if (this->ComponentForColoring.value() < static_cast<int>(info.value().ComponentNames.size()))
  {
    componentName = info.value().ComponentNames[this->ComponentForColoring.value()];
  }
  if (componentName.empty())
  {
    componentName = "Component #";
    componentName += std::to_string(this->ComponentForColoring.value());
  }
  return componentName;
}

//----------------------------------------------------------------------------
std::string vtkF3DRenderer::ArrayToString()
{
  assert(this->Importer);

  auto info = this->Importer->GetColoringInfoHandler().GetCurrentColoringInfo();
  if (!info.has_value())
  {
    return "No array";
  }

  // Unicode symbols represent a square for cell data and a dot for point data
  std::string arrayName = info.value().IsCellData ? "\uea72 " : "\uf4c3 ";
  arrayName += info.value().Name;

  return arrayName;
}

//----------------------------------------------------------------------------
bool vtkF3DRenderer::CheatSheetNeedsUpdate() const
{
  return this->CheatSheetVisible && !this->CheatSheetConfigured;
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetCheatSheetConfigured(bool flag)
{
  this->CheatSheetConfigured = flag;
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetUIDeltaTime(double time)
{
  this->UIActor->SetDeltaTime(time);
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetConsoleBadgeEnabled(bool enabled)
{
  this->UIActor->SetConsoleBadgeEnabled(enabled);
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::AddNotification(
  const std::string& desc, const std::string& value, const std::string& bind, double duration)
{
  this->UIActor->AddNotification(desc, value, bind, this->TotalTime, duration);
}

//----------------------------------------------------------------------------
vtkMatrix4x4* vtkF3DRenderer::GetGridMatrix() const
{
  return this->GridActor->GetMatrix();
}

//----------------------------------------------------------------------------
double vtkF3DRenderer::GetScreenSpaceScaling() const
{
  return this->AntiAliasingModeEnabled == vtkF3DRenderer::AntiAliasingMode::SSAA ? std::sqrt(5.0)
                                                                                 : 1.0;
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetAnimationProgressMode(vtkF3DUIActor::AnimationProgressBarMode mode)
{
  this->UIActor->SetAnimationProgressMode(mode);
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetAnimationProgress(const std::pair<double, double>& timeRange,
  const std::string& name, const std::vector<double>& keyFrames)
{
  this->UIActor->SetAnimationProgress(timeRange, name, keyFrames);
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetAnimationProgressColor(const std::array<double, 3>& color)
{
  this->UIActor->SetAnimationProgressColor(color);
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::SetAnimationSpeedFactor(double speedFactor)
{
  this->UIActor->SetAnimationSpeedFactor(speedFactor);
}

//----------------------------------------------------------------------------
void vtkF3DRenderer::UpdateAnimationTime(double currentTime)
{
  this->UIActor->UpdateAnimationTime(currentTime);
}
