#include "vtkF3DRenderPass.h"

#include "F3DLog.h"
#include "vtkF3DBakeAOPass.h"
#include "vtkF3DColorGradingPass.h"
#include "vtkF3DDepthPrePass.h"
#include "vtkF3DExternalRenderPass.h"
#include "vtkF3DFixColorSpacePass.h"
#include "vtkF3DHexagonalBokehBlurPass.h"
#include "vtkF3DImporter.h"
#include "vtkF3DModulateAOPass.h"
#include "vtkF3DOpenGLGridMapper.h"
#include "vtkF3DPolyDataMapper.h"
#include "vtkF3DPostprocessRenderPass.h"
#include "vtkF3DReflectionRenderPass.h"
#include "vtkF3DRenderUtils.h"
#include "vtkF3DRenderer.h"
#include "vtkF3DSkinningMorphingPass.h"
#include "vtkF3DStochasticTransparentPass.h"
#include "vtkF3DTAAPass.h"
#include "vtkF3DUserEvents.h"

#include <vtkActor.h>
#include <vtkBoundingBox.h>
#include <vtkCamera.h>
#include <vtkCameraPass.h>
#include <vtkDefaultPass.h>
#include <vtkDualDepthPeelingPass.h>
#include <vtkInformation.h>
#include <vtkInformationIntegerKey.h>
#include <vtkInteractorObserver.h>
#include <vtkLightsPass.h>
#include <vtkMatrix4x4.h>
#include <vtkObjectFactory.h>
#include <vtkOpaquePass.h>
#include <vtkOpenGLError.h>
#include <vtkOpenGLFXAAPass.h>
#include <vtkOpenGLFramebufferObject.h>
#include <vtkOpenGLRenderUtilities.h>
#include <vtkOpenGLRenderWindow.h>
#include <vtkOpenGLShaderCache.h>
#include <vtkOpenGLState.h>
#include <vtkOpenGLVertexBufferObjectGroup.h>
#include <vtkPointData.h>
#include <vtkPolyData.h>
#include <vtkPolyDataMapper.h>
#include <vtkProp.h>
#include <vtkProp3D.h>
#include <vtkProperty.h>
#include <vtkRenderPassCollection.h>
#include <vtkRenderState.h>
#include <vtkRenderWindow.h>
#include <vtkRenderWindowInteractor.h>
#include <vtkRenderer.h>
#include <vtkSequencePass.h>
#include <vtkShaderProgram.h>
#include <vtkShadowMapBakerPass.h>
#include <vtkShadowMapPass.h>
#include <vtkSkybox.h>
#include <vtkTextureObject.h>
#include <vtkTranslucentPass.h>
#include <vtkVersion.h>
#include <vtkVolumetricPass.h>

#include <sstream>

vtkStandardNewMacro(vtkF3DRenderPass);

vtkInformationKeyMacro(vtkF3DRenderPass, RENDER_UI_ONLY, Integer);

// ----------------------------------------------------------------------------
void vtkF3DRenderPass::PrintSelf(ostream& os, vtkIndent indent)
{
  this->Superclass::PrintSelf(os, indent);
  os << indent << "UseRaytracing: " << this->UseRaytracing << "\n";
  os << indent << "UseAnari: " << this->UseAnari << "\n";
  os << indent << "UseAOPass: " << this->UseAOPass << "\n";
  os << indent << "UseBlurBackground: " << this->UseBlurBackground << "\n";
  os << indent << "UseToneMappingPass: " << this->UseToneMappingPass << "\n";
  os << indent << "ForceOpaqueBackground: " << this->ForceOpaqueBackground << "\n";
}

// ----------------------------------------------------------------------------
void vtkF3DRenderPass::ReleaseGraphicsResources(vtkWindow* w)
{
  if (this->PostprocessPass)
  {
    this->PostprocessPass->ReleaseGraphicsResources(w);
  }
  if (this->ColorGradingPass)
  {
    this->ColorGradingPass->ReleaseGraphicsResources(w);
  }
  if (this->DepthPrePass)
  {
    this->DepthPrePass->ReleaseGraphicsResources(w);
  }
  if (this->BakeAOPass)
  {
    this->BakeAOPass->ReleaseGraphicsResources(w);
  }
  if (this->BakeReflectionPass)
  {
    this->BakeReflectionPass->ReleaseGraphicsResources(w);
  }
  if (this->FXAAPass)
  {
    this->FXAAPass->ReleaseGraphicsResources(w);
  }

  this->FrameBufferObject = nullptr;
  if (this->ColorTexture)
  {
    this->ColorTexture->ReleaseGraphicsResources(w);
  }
  if (this->PropsPass)
  {
    this->PropsPass->ReleaseGraphicsResources(w);
  }
  if (this->OnTopDepthTexture)
  {
    this->OnTopDepthTexture->ReleaseGraphicsResources(w);
    this->OnTopDepthTexture = nullptr;
  }
  if (this->BackgroundPass)
  {
    this->BackgroundPass->ReleaseGraphicsResources(w);
    this->BackgroundPass = nullptr;
  }
  if (this->OnTopPass)
  {
    this->OnTopPass->ReleaseGraphicsResources(w);
  }
}

// ----------------------------------------------------------------------------
vtkSmartPointer<vtkSequencePass> vtkF3DRenderPass::CreatePropsSequence(vtkF3DRenderer* renderer,
  bool useDualDepthPeeling, bool modulateAO, [[maybe_unused]] bool renderShadows)
{
  const vtkNew<vtkLightsPass> lightsP;
  const vtkNew<vtkTranslucentPass> translucentP;
  const vtkNew<vtkVolumetricPass> volumeP;

  // the props rendering passes, wrapped below in the passes modifying their shaders
  vtkNew<vtkRenderPassCollection> collection;

  // opaque passes
  vtkSmartPointer<vtkRenderPass> opaqueP = vtkSmartPointer<vtkOpaquePass>::New();

  if (modulateAO)
  {
    vtkNew<vtkF3DModulateAOPass> modulateAOP;
    modulateAOP->SetAOTexture(this->BakeAOPass->GetAOTexture());
    modulateAOP->SetDelegatePass(opaqueP);
    opaqueP = modulateAOP;
  }

  collection->AddItem(opaqueP);

  // translucent and volumic
  if (useDualDepthPeeling)
  {
#ifndef F3D_USE_GLES
    vtkNew<vtkDualDepthPeelingPass> ddpP;
    ddpP->SetTranslucentPass(translucentP);
    ddpP->SetVolumetricPass(volumeP);
    collection->AddItem(ddpP);
#endif
  }
  else if (renderer && renderer->GetBlendingMode() == vtkF3DRenderer::BlendingMode::STOCHASTIC)
  {
    vtkNew<vtkF3DStochasticTransparentPass> stochasticP;
    stochasticP->SetTranslucentPass(translucentP);
    stochasticP->SetVolumetricPass(volumeP);
    collection->AddItem(stochasticP);
  }
  else
  {
    collection->AddItem(translucentP);
    collection->AddItem(volumeP);
  }

  vtkNew<vtkSequencePass> propsSequence;
  propsSequence->SetPasses(collection);

  vtkSmartPointer<vtkRenderPass> shaderHooks;

  const vtkNew<vtkF3DSkinningMorphingPass> skinningMorphingP;
  shaderHooks = skinningMorphingP;

  const vtkNew<vtkF3DFixColorSpacePass> fixColorSpaceP;
  fixColorSpaceP->SetOutputIsLinearColorSpace(!this->SRGBBlending);
  fixColorSpaceP->SetDelegatePass(propsSequence);
  skinningMorphingP->SetDelegatePass(fixColorSpaceP);

#if VTK_VERSION_NUMBER >= VTK_VERSION_CHECK(9, 7, 20261016)
  if (renderShadows)
  {
    const vtkNew<vtkShadowMapPass> shadowP;
    shadowP->SetShadowMapBakerPass(this->BakeShadowPass);
    shadowP->SetDelegatePass(skinningMorphingP);
    shaderHooks = shadowP;
  }
#endif

  vtkNew<vtkRenderPassCollection> mainCollection;
  mainCollection->AddItem(lightsP);
  mainCollection->AddItem(shaderHooks);

  auto sequence = vtkSmartPointer<vtkSequencePass>::New();
  sequence->SetPasses(mainCollection);
  return sequence;
}

// ----------------------------------------------------------------------------
void vtkF3DRenderPass::Initialize(const vtkRenderState* s)
{
  if (this->InitializeTime == this->MTime)
  {
    // already initialized
    return;
  }

  vtkOpenGLRenderer* glRenderer = vtkOpenGLRenderer::SafeDownCast(s->GetRenderer());
  vtkF3DRenderer* renderer = vtkF3DRenderer::SafeDownCast(glRenderer);
  vtkOpenGLRenderWindow* glRenderWindow =
    vtkOpenGLRenderWindow::SafeDownCast(glRenderer->GetRenderWindow());

  this->ReleaseGraphicsResources(glRenderWindow);

  // depth pre-pass, write normals and depth of opaque actors, it owns the depth texture
  this->DepthPrePass = vtkSmartPointer<vtkF3DDepthPrePass>::New();

  // overlay pass
  this->OverlayPass = vtkSmartPointer<vtkDefaultPass>::New();

  // background
  if (this->UseBlurBackground)
  {
    vtkNew<vtkF3DHexagonalBokehBlurPass> blurP;
    blurP->SetCircleOfConfusionRadius(this->CircleOfConfusionRadius);
    this->BackgroundPass = blurP;
  }
  else
  {
    this->BackgroundPass = vtkSmartPointer<vtkOpaquePass>::New();
  }

  // the passes below are only created when not using an external renderer
  this->BakeAOPass = nullptr;
  this->BakeReflectionPass = nullptr;
  this->TAAPass = nullptr;
  this->TAADepthPass = nullptr;

  const vtkNew<vtkOpaquePass> onTopOpaqueP;
  vtkNew<vtkF3DFixColorSpacePass> onTopFixColorSpaceP;
  onTopFixColorSpaceP->SetOutputIsLinearColorSpace(!this->SRGBBlending);
  onTopFixColorSpaceP->SetDelegatePass(onTopOpaqueP);
  this->OnTopPass = onTopFixColorSpaceP;

  if (!this->ColorTexture)
  {
    this->ColorTexture = vtkSmartPointer<vtkTextureObject>::New();
  }

  vtkSmartPointer<vtkF3DExternalRenderPass> externalP;
  if (this->UseRaytracing &&
    vtkF3DExternalRenderPass::IsBackendAvailable(vtkF3DExternalRenderPass::Backend::OSPRAY))
  {
    externalP = vtkSmartPointer<vtkF3DExternalRenderPass>::New();
    externalP->SetBackend(vtkF3DExternalRenderPass::Backend::OSPRAY);
  }
  else if (this->UseAnari &&
    vtkF3DExternalRenderPass::IsBackendAvailable(vtkF3DExternalRenderPass::Backend::ANARI))
  {
    externalP = vtkSmartPointer<vtkF3DExternalRenderPass>::New();
    externalP->SetBackend(vtkF3DExternalRenderPass::Backend::ANARI);
    externalP->SetAnariLibrary(this->AnariLibrary);
  }

  if (externalP)
  {
    externalP->SetResolutionScale(this->ResolutionScale);
    // the main pass target is in linear color space only without sRGB blending
    externalP->SetOutputColorIsLinear(!this->SRGBBlending);
    this->PropsPass = externalP;
  }
  else
  {
    // AO is baked from the depth pre-pass buffers
    const vtkBoundingBox bbox(this->Bounds);
    if (this->UseAOPass && bbox.IsValid())
    {
      this->BakeAOPass = vtkSmartPointer<vtkF3DBakeAOPass>::New();
      this->BakeAOPass->SetRadius(0.1 * bbox.GetDiagonalLength());
      this->BakeAOPass->SetBias(0.001 * bbox.GetDiagonalLength());
      this->BakeAOPass->SetKernelSize(64);
    }

    // NOLINTNEXTLINE(misc-const-correctness) not const on GLES
    bool useDualDepthPeeling =
      renderer && renderer->GetBlendingMode() == vtkF3DRenderer::BlendingMode::DUAL_DEPTH_PEELING;
#ifdef F3D_USE_GLES
    if (useDualDepthPeeling)
    {
      F3DLog::Print(F3DLog::Severity::Warning,
        std::string("Dual depth peeling is not supported on GLES. Ignored."));
      useDualDepthPeeling = false;
    }
#endif

#if VTK_VERSION_NUMBER >= VTK_VERSION_CHECK(9, 7, 20261016)
    if (this->RenderShadows)
    {
      vtkNew<vtkF3DSkinningMorphingPass> skinningMorphingP;
      skinningMorphingP->SetDelegatePass(vtkSmartPointer<vtkOpaquePass>::New());

      vtkNew<vtkCameraPass> camP;
      camP->SetDelegatePass(skinningMorphingP);

      // shadows
      const vtkNew<vtkShadowMapBakerPass> shadowBakeP;
      shadowBakeP->SetExponentialConstant(this->ShadowExponentialConstant);
      shadowBakeP->SetResolution(this->ShadowResolution);
      shadowBakeP->SetDelegatePass(camP);
      this->BakeShadowPass = shadowBakeP;
    }
#endif

    const vtkSmartPointer<vtkSequencePass> sequence = this->CreatePropsSequence(
      renderer, useDualDepthPeeling, this->BakeAOPass != nullptr, this->RenderShadows);

    // TAA
    if (renderer && renderer->GetAntiAliasingMode() == vtkF3DRenderer::AntiAliasingMode::TAA)
    {
      this->TAAPass = vtkSmartPointer<vtkF3DTAAPass>::New();
      this->TAAPass->SetDelegatePass(sequence);
      this->PropsPass = this->TAAPass;

      // the depth pre-pass is jittered like the props to be reused as their depth buffer
      this->TAADepthPass = vtkSmartPointer<vtkF3DTAAPass>::New();
      this->TAADepthPass->SetDelegatePass(this->DepthPrePass);
    }
    else
    {
      this->PropsPass = sequence;
    }

    // reflection baking pass, same as main pass but with reflected camera
    this->BakeReflectionPass = vtkSmartPointer<vtkF3DReflectionRenderPass>::New();

    // the ambient occlusion is baked for the main camera, it does not apply to the reflection
    this->BakeReflectionPass->SetDelegatePass(
      this->CreatePropsSequence(renderer, useDualDepthPeeling, false, false));

    vtkProp* const* props = s->GetPropArray();
    for (int i = 0; i < s->GetPropArrayCount(); i++)
    {
      vtkActor* actor = vtkActor::SafeDownCast(props[i]);
      if (actor)
      {
        vtkF3DOpenGLGridMapper* gridMapper =
          vtkF3DOpenGLGridMapper::SafeDownCast(actor->GetMapper());
        if (gridMapper)
        {
          gridMapper->SetReflectionColorTexture(this->BakeReflectionPass->GetColorTexture());
          gridMapper->SetReflectionDepthTexture(this->BakeReflectionPass->GetDepthTexture());
        }
      }
    }
  }

  // post-process pass
  this->PostprocessPass = vtkSmartPointer<vtkF3DPostprocessRenderPass>::New();
  this->ColorGradingPass = vtkSmartPointer<vtkF3DColorGradingPass>::New();
  this->FXAAPass = nullptr;

  // FXAA wraps the color grading pass only, before the overlay
  if (renderer && renderer->GetAntiAliasingMode() == vtkF3DRenderer::AntiAliasingMode::FXAA)
  {
    this->FXAAPass = vtkSmartPointer<vtkOpenGLFXAAPass>::New();
  }

  const double scale = renderer ? renderer->GetScreenSpaceScaling() : 1.0;
  this->DepthPrePass->SetResolutionScale(scale);
  this->ResolutionScale = scale;
  if (this->BakeReflectionPass)
  {
    this->BakeReflectionPass->SetResolutionScale(scale);
  }
  this->PostprocessPass->SetResolutionScale(scale);

  this->PostprocessPass->SetUserShader(this->UserShader);
  this->PostprocessPass->SetUserUniforms(this->UserUniforms);
  this->PostprocessPass->SetColorMap(this->ColorMap);
  this->PostprocessPass->SetColorInputIsLinear(!this->SRGBBlending);

  this->ColorGradingPass->SetUseToneMapping(this->UseToneMappingPass);
  this->ColorGradingPass->SetColorInputIsLinear(!this->SRGBBlending);

  if (renderer && renderer->GetAntiAliasingMode() == vtkF3DRenderer::AntiAliasingMode::TAA)
  {
    this->PostprocessPass->SetUseTAA(true);

    glRenderer->GetRenderWindow()->AddObserver(vtkCommand::WindowResizeEvent, this->PostprocessPass,
      &vtkF3DPostprocessRenderPass::ResetIterations);
    glRenderer->GetRenderWindow()->GetInteractor()->GetInteractorStyle()->AddObserver(
      vtkCommand::InteractionEvent, this->PostprocessPass,
      &vtkF3DPostprocessRenderPass::ResetIterations);
    glRenderer->AddObserver(vtkF3DUserEvents::InvalidateHistoryEvent, this->PostprocessPass,
      &vtkF3DPostprocessRenderPass::ResetIterations);
  }

  if (this->FXAAPass)
  {
    this->FXAAPass->SetDelegatePass(this->ColorGradingPass);
  }

  this->InitializeTime = this->GetMTime();
}

// ----------------------------------------------------------------------------
bool vtkF3DRenderPass::PreReplaceShaderValues(
  std::string&, std::string&, std::string& fragmentShader, vtkAbstractMapper* mapper, vtkProp* prop)
{
  vtkPolyDataMapper* polyMapper = vtkPolyDataMapper::SafeDownCast(mapper);
  vtkActor* actor = vtkActor::SafeDownCast(prop);

  if (!polyMapper || !actor)
  {
    return true;
  }

  vtkPolyData* polyData =
    polyMapper->GetNumberOfInputPorts() > 0 ? polyMapper->GetInput() : nullptr;

  if (polyData && polyData->GetPointData()->GetNormals() != nullptr) // check if we have normals
  {
    auto textures = actor->GetProperty()->GetAllTextures();
    auto fn = [](const std::pair<std::string, vtkTexture*>& tex) { return tex.first == "matcap"; };
    const bool hasMatcap = std::ranges::find_if(textures, fn) != textures.end();

    if (hasMatcap)
    {
      // disable PBR light, just sample matcap and set final color to gamma-corrected ambient color

      const std::string customColor =
        "  //VTK::Color::Impl\n"
#ifdef F3D_USE_GLES
        "  vec2 uv = vec2(vertexNormalVCVS.xy) * 0.5 + vec2(0.5,0.5);\n"
#else
        "  vec2 uv = vec2(normalVCVSOutput.xy) * 0.5 + vec2(0.5,0.5);\n"
#endif
        "  diffuseColor = vec3(0.0);\n"
        "  ambientColor = texture(matcap, uv).rgb;\n";

      vtkShaderProgram::Substitute(fragmentShader, "  //VTK::Color::Impl", customColor);

      std::string customLight;

      if (this->SRGBBlending)
      {
        customLight = "gl_FragData[0] = vec4(pow(ambientColor, vec3(1.0/2.2)), 1.0);\n";
      }
      else
      {
        customLight = "gl_FragData[0] = vec4(ambientColor, 1.0);\n";
      }

      vtkShaderProgram::Substitute(fragmentShader, "//VTK::Light::Impl", customLight);

      // disable default behavior of VTK with textures to avoid blending with itself
      vtkShaderProgram::Substitute(fragmentShader, "//VTK::TCoord::Impl", "");
    }
  }

  return true;
}

// ----------------------------------------------------------------------------
bool vtkF3DRenderPass::PostReplaceShaderValues([[maybe_unused]] std::string& vertexShader,
  std::string&, std::string& fragmentShader, [[maybe_unused]] vtkAbstractMapper* mapper,
  [[maybe_unused]] vtkProp* prop)
{
  // Scale the HDRI image-based lighting (diffuse + specular) by IBLIntensity so it
  // follows render.light.intensity just like explicit lights do.
  // The IBLIntensity uniform is declared automatically via VTK's //VTK::CustomUniforms::Dec
  // mechanism: vtkF3DRenderer::UpdateLights calls SetUniformf("IBLIntensity", ...) on every
  // actor each frame so the declaration is always present when the shader is compiled.
  // This substitution lives here (in the render pass, not the mapper) so it applies to
  // both the standard OpenGL mapper and the GLES mapper used for web and Android.
  // see https://github.com/f3d-app/f3d/issues/3312
  if (fragmentShader.find("iblDiffuse") != std::string::npos)
  {
    vtkShaderProgram::Substitute(fragmentShader, "vec3 color = iblDiffuse + iblSpecular;",
      "vec3 color = (iblDiffuse + iblSpecular) * IBLIntensity;");
  }
  return true;
}

// ----------------------------------------------------------------------------
void vtkF3DRenderPass::FilterProps(const vtkRenderState* s)
{
  this->BackgroundProps.clear();
  this->MainOnTopProps.clear();
  this->MainProps.clear();
  this->OverlayProps.clear();

  vtkProp* const* props = s->GetPropArray();
  for (int i = 0; i < s->GetPropArrayCount(); i++)
  {
    vtkProp* prop = props[i];
    if (vtkSkybox::SafeDownCast(prop))
    {
      this->BackgroundProps.push_back(prop);
    }
    else if (vtkProp3D::SafeDownCast(prop))
    {
      // armature
      vtkInformation* info = prop->GetPropertyKeys();
      if (info && info->Has(vtkF3DImporter::ACTOR_IS_ARMATURE()))
      {
        if (this->ArmatureVisible)
        {
          this->MainOnTopProps.push_back(prop);
        }
      }
      else
      {
        vtkActor* actor = vtkActor::SafeDownCast(prop);

        if (actor)
        {
          vtkPolyDataMapper* polyMapper = vtkPolyDataMapper::SafeDownCast(actor->GetMapper());
          if (polyMapper)
          {
#if F3D_MODULE_RAYTRACING
            // Enable linear colorspace conversion during raytracing on PBR actors.
            if (auto* mapper = vtkF3DPolyDataMapper::SafeDownCast(polyMapper))
            {
              mapper->SetUseLinearColorSpace(
                this->UseRaytracing && actor->GetProperty()->GetInterpolation() == VTK_PBR);
            }
#endif
            polyMapper->SetVBOShiftScaleMethod(
              vtkPolyDataMapper::ShiftScaleMethodType::DISABLE_SHIFT_SCALE);

            vtkPolyData* input =
              polyMapper->GetNumberOfInputPorts() > 0 ? polyMapper->GetInput() : nullptr;

            // skip rendering if no point
            if (input && input->GetNumberOfPoints() == 0)
            {
              continue;
            }
          }
        }

        this->MainProps.push_back(prop);
      }
    }
    else
    {
      this->OverlayProps.push_back(prop);
    }
  }
}

// ----------------------------------------------------------------------------
bool vtkF3DRenderPass::IsTAAComplete() const
{
  return this->PostprocessPass && this->PostprocessPass->IsTAAComplete();
}

// ----------------------------------------------------------------------------
void vtkF3DRenderPass::UpdateJitter(int width, int height)
{
  // Explicit renders can still occur after accumulation has finished.
  if (this->IsTAAComplete())
  {
    this->TAAPass->SetJitter(0.0f, 0.0f);
    this->TAADepthPass->SetJitter(0.0f, 0.0f);
    return;
  }

  const float haltonX = this->NextHaltonValue<0>();
  const float haltonY = this->NextHaltonValue<1>();
  const float jitter[2] = { ((haltonX - 0.5f) / width) * 2.0f, ((haltonY - 0.5f) / height) * 2.0f };
  this->TAAPass->SetJitter(jitter);
  this->TAADepthPass->SetJitter(jitter);

  if (this->BakeAOPass)
  {
    this->BakeAOPass->SetNoiseOffset(haltonX);
  }
}

// ----------------------------------------------------------------------------
template<int direction>
float vtkF3DRenderPass::NextHaltonValue()
{
  static_assert(direction == 0 || direction == 1);

  constexpr int base = 2 + direction;
  int& numerator = this->HaltonNumerator[direction];
  int& denominator = this->HaltonDenominator[direction];

  const int difference = denominator - numerator;
  if (difference == 1)
  {
    numerator = 1;
    denominator *= base;
  }
  else
  {
    int quotient = denominator / base;
    while (difference <= quotient && quotient > 0)
    {
      quotient = quotient / base;
    }

    numerator = (base + 1) * quotient - difference;
  }

  return static_cast<float>(numerator) / static_cast<float>(denominator);
}

// ----------------------------------------------------------------------------
void vtkF3DRenderPass::Render(const vtkRenderState* s)
{
  this->NumberOfRenderedProps = 0;

  this->PreRender(s);

  this->Initialize(s);

  vtkOpenGLRenderWindow* renWin =
    vtkOpenGLRenderWindow::SafeDownCast(s->GetRenderer()->GetRenderWindow());
  vtkOpenGLState* ostate = renWin->GetState();
  vtkRenderer* r = s->GetRenderer();
  vtkOpenGLRenderer* glRenderer = vtkOpenGLRenderer::SafeDownCast(r);
  const vtkF3DRenderer* renderer = vtkF3DRenderer::SafeDownCast(r);

  vtkInformation* info = r->GetInformation();
  const bool uiOnly = info->Has(vtkF3DRenderPass::RENDER_UI_ONLY());

  ostate->PushFramebufferBindings();

  if (!uiOnly)
  {
    // prefilter the props to avoid looping several times on them
    this->FilterProps(s);

    int width = 0;
    int height = 0;
    vtkF3DRenderUtils::ComputeRenderSize(s, this->ResolutionScale, width, height);

    // the depth pre-pass must be the first pass to run
    vtkRenderState sPrePass(r);
    sPrePass.SetPropArrayAndCount(this->MainProps.data(), static_cast<int>(this->MainProps.size()));
    sPrePass.SetFrameBuffer(s->GetFrameBuffer());
    if (this->TAAPass)
    {
      this->UpdateJitter(width, height);
      this->TAADepthPass->Render(&sPrePass);
    }
    else
    {
      this->DepthPrePass->Render(&sPrePass);
    }

    // Bake passes: AO, reflection, shadows
    if (!(this->UseRaytracing || this->UseAnari))
    {
      if (this->BakeAOPass)
      {
        this->BakeAOPass->SetDepthTexture(this->DepthPrePass->GetDepthTexture());
        this->BakeAOPass->SetNormalTexture(this->DepthPrePass->GetNormalTexture());
        this->BakeAOPass->Render(s);
      }

      if (this->RenderReflection && renderer && !(this->UseRaytracing || this->UseAnari))
      {
        this->BakeReflectionPass->SetReflectionMatrix(renderer->GetGridMatrix());
        this->BakeReflectionPass->Render(s);
      }

#if VTK_VERSION_NUMBER >= VTK_VERSION_CHECK(9, 7, 20261016)
      if (this->RenderShadows && !(this->UseRaytracing || this->UseAnari))
      {
        this->BakeShadowPass->Render(s);
      }
#endif
    }

    // prepare the main framebuffer and color texture
    // the depth texture is reused from the depth pre-pass
    this->ColorTexture->SetContext(renWin);
    if (!this->ColorTexture->GetHandle())
    {
      this->ColorTexture->SetInternalFormat(GL_RGBA16F);
      this->ColorTexture->SetDataType(GL_FLOAT);
      this->ColorTexture->SetMinificationFilter(vtkTextureObject::Linear);
      this->ColorTexture->SetMagnificationFilter(vtkTextureObject::Linear);
      this->ColorTexture->SetWrapS(vtkTextureObject::ClampToEdge);
      this->ColorTexture->SetWrapT(vtkTextureObject::ClampToEdge);
      this->ColorTexture->Create2D(width, height, 4, VTK_UNSIGNED_CHAR, false);
    }
    this->ColorTexture->Resize(width, height);

    if (!this->FrameBufferObject)
    {
      this->FrameBufferObject = vtkSmartPointer<vtkOpenGLFramebufferObject>::New();
      this->FrameBufferObject->SetContext(renWin);
      this->FrameBufferObject->Bind();
      this->FrameBufferObject->AddColorAttachment(0, this->ColorTexture);
      this->FrameBufferObject->AddDepthAttachment(this->DepthPrePass->GetDepthTexture());
    }
    this->FrameBufferObject->SetContext(renWin);

    this->FrameBufferObject->StartNonOrtho(width, height);

    vtkRenderState s2(s->GetRenderer());
    s2.SetFrameBuffer(this->FrameBufferObject);

    vtkF3DRenderUtils::RenderOptions bgOptions = { .Width = width,
      .Height = height,
      .DepthTestMode = vtkF3DRenderUtils::DepthTest::DepthTestLEqual };
    if (this->BackgroundProps.empty())
    {
      // if there's no skybox, clearing the background with a transparent color
      bgOptions.ClearColor = std::array<float, 4>{ 0.0f, 0.0f, 0.0f, 0.0f };
    }
    vtkF3DRenderUtils::SetRenderOptions(r, bgOptions);

    // render skybox
    // must be run first for proper compositing with the main translucent props
    s2.SetPropArrayAndCount(
      this->BackgroundProps.data(), static_cast<int>(this->BackgroundProps.size()));
    this->BackgroundPass->Render(&s2);
    this->NumberOfRenderedProps += this->BackgroundPass->GetNumberOfRenderedProps();

    vtkF3DRenderUtils::SetRenderOptions(r,
      { .Width = width,
        .Height = height,
        .DepthTestMode = vtkF3DRenderUtils::DepthTest::DepthTestLEqual,
        .BlendMode = vtkF3DRenderUtils::Blend::BlendStraight });

    // render main props
    s2.SetPropArrayAndCount(this->MainProps.data(), static_cast<int>(this->MainProps.size()));
    this->PropsPass->Render(&s2);
    this->NumberOfRenderedProps += this->PropsPass->GetNumberOfRenderedProps();

    // render "on top" props, depth tested between themselves only
    if (!this->MainOnTopProps.empty())
    {
      // lazy allocation, only needed with on top props
      if (!this->OnTopDepthTexture)
      {
        this->OnTopDepthTexture = vtkSmartPointer<vtkTextureObject>::New();
        this->OnTopDepthTexture->SetContext(renWin);
        this->OnTopDepthTexture->AllocateDepth(width, height, vtkTextureObject::Fixed24);
      }
      this->OnTopDepthTexture->Resize(width, height);

      // swap the depth buffer so the main one is not modified
      this->FrameBufferObject->AddDepthAttachment(this->OnTopDepthTexture);

      vtkF3DRenderUtils::SetRenderOptions(r,
        { .Width = width,
          .Height = height,
          .DepthTestMode = vtkF3DRenderUtils::DepthTest::DepthTestLEqual,
          .BlendMode = vtkF3DRenderUtils::Blend::BlendStraight,
          .ClearDepth = 1.f,
          .WriteDepth = true });

      vtkRenderState onTopState(r);
      onTopState.SetFrameBuffer(this->FrameBufferObject);
      onTopState.SetPropArrayAndCount(
        this->MainOnTopProps.data(), static_cast<int>(this->MainOnTopProps.size()));
      this->OnTopPass->Render(&onTopState);
      this->NumberOfRenderedProps += this->OnTopPass->GetNumberOfRenderedProps();

      // restore the main depth buffer
      this->FrameBufferObject->AddDepthAttachment(this->DepthPrePass->GetDepthTexture());
    }
  }

  // Post-process pass is always run if time is used
  if (!uiOnly || this->PostprocessPass->IsUsingTime())
  {
    this->PostprocessPass->SetColorTexture(this->ColorTexture);
    this->PostprocessPass->SetDepthTexture(this->DepthPrePass->GetDepthTexture());
    this->PostprocessPass->SetNormalTexture(this->DepthPrePass->GetNormalTexture());
    this->PostprocessPass->Render(s);
  }

  // FXAA requires the default framebuffer to be bound
  ostate->PopFramebufferBindings();

  // Color grading pass is always run to draw the last post-process output
  this->ColorGradingPass->SetColorTexture(this->PostprocessPass->GetOutputTexture());

  if (this->FXAAPass)
  {
    this->FXAAPass->Render(s);
  }
  else
  {
    this->ColorGradingPass->Render(s);
  }

  int size[2];
  s->GetWindowSize(size);

  vtkF3DRenderUtils::SetRenderOptions(glRenderer,
    { .Width = size[0], .Height = size[1], .BlendMode = vtkF3DRenderUtils::Blend::BlendStraight });

  vtkRenderState overlayState(r);
  overlayState.SetPropArrayAndCount(
    this->OverlayProps.data(), static_cast<int>(this->OverlayProps.size()));
  overlayState.SetFrameBuffer(s->GetFrameBuffer());
  this->OverlayPass->Render(&overlayState);

  this->PostRender(s);
}
