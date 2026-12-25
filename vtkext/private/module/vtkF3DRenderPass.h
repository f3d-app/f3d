/**
 * @class   vtkF3DRenderPass
 * @brief   Implement the basic render passes.
 *
 * vtkF3DRenderPass implements the render pass chain of F3D.
 * It first runs a depth pre-pass writing the normals and depth of opaque actors.
 * Then the main props are rendered in a color texture with optional effects.
 * Finally, post-processing effects are applied to the rendered image.
 *
 * @sa
 * vtkOpenGLRenderPass
 */

#ifndef vtkF3DRenderPass_h
#define vtkF3DRenderPass_h

#include <vtkDiscretizableColorTransferFunction.h>
#include <vtkOpenGLQuadHelper.h>
#include <vtkOpenGLRenderPass.h>
#include <vtkSmartPointer.h>
#include <vtkTimeStamp.h>

#include <map>
#include <memory>
#include <string>
#include <vector>

class vtkActor;
class vtkF3DBakeAOPass;
class vtkF3DColorGradingPass;
class vtkF3DDepthPrePass;
class vtkF3DPostprocessRenderPass;
class vtkF3DReflectionRenderPass;
class vtkF3DRenderer;
class vtkF3DTAAPass;
class vtkSequencePass;
class vtkDefaultPass;
class vtkOpenGLFXAAPass;
class vtkTextureObject;
class vtkOpenGLFramebufferObject;
class vtkOpenGLRenderWindow;
class vtkRenderer;
class vtkCamera;
class vtkInformationIntegerKey;
class vtkAbstractMapper;
class vtkPolyData;
class vtkMatrix4x4;
class vtkProp;
class vtkShadowMapBakerPass;

class vtkF3DRenderPass : public vtkOpenGLRenderPass
{
public:
  static vtkF3DRenderPass* New();
  vtkTypeMacro(vtkF3DRenderPass, vtkOpenGLRenderPass);
  void PrintSelf(ostream& os, vtkIndent indent) override;

  void Render(const vtkRenderState* s) override;

  vtkSetMacro(ArmatureVisible, bool);
  vtkSetMacro(UseRaytracing, bool);
  vtkSetMacro(UseAnari, bool);
  vtkSetMacro(UseAOPass, bool);
  vtkSetMacro(UseBlurBackground, bool);
  vtkSetMacro(UseToneMappingPass, bool);
  vtkSetMacro(SRGBBlending, bool);
  vtkSetMacro(UserShader, std::string);
  vtkSetSmartPointerMacro(ColorMap, vtkDiscretizableColorTransferFunction);
  vtkSetMacro(ForceOpaqueBackground, bool);
  vtkSetVector6Macro(Bounds, double);
  vtkSetMacro(CircleOfConfusionRadius, double);
  vtkSetMacro(RenderReflection, bool);
  vtkSetMacro(XRMode, bool);
  vtkSetMacro(RenderShadows, bool);
  vtkSetMacro(ShadowExponentialConstant, double);
  vtkSetMacro(ShadowResolution, int);
  vtkSetMacro(AnariLibrary, std::string);

  /**
   * Set uniforms used in the postprocess pass
   */
  void SetUserUniforms(const std::map<std::string, std::vector<float>>& uniforms)
  {
    if (this->UserUniforms != uniforms)
    {
      this->UserUniforms = uniforms;
      this->Modified();
    }
  }

  /**
   * Modify shader code for matcap and IBL intensity
   */
  bool PreReplaceShaderValues(std::string& vertexShader, std::string& geometryShader,
    std::string& fragmentShader, vtkAbstractMapper* mapper, vtkProp* prop) override;
  bool PostReplaceShaderValues(std::string& vertexShader, std::string& geometryShader,
    std::string& fragmentShader, vtkAbstractMapper* mapper, vtkProp* prop) override;

  vtkF3DRenderPass(const vtkF3DRenderPass&) = delete;
  void operator=(const vtkF3DRenderPass&) = delete;

  static vtkInformationIntegerKey* RENDER_UI_ONLY();

  /**
   * Return whether the current TAA history has reached its sample limit.
   */
  bool IsTAAComplete() const;

protected:
  vtkF3DRenderPass() = default;
  ~vtkF3DRenderPass() override = default;

  void ReleaseGraphicsResources(vtkWindow* w) override;

  void Initialize(const vtkRenderState* s);

  /**
   * Split the props of the render state in background, main and on top props, discarding the
   * others, and configure the mappers of the main props.
   */
  void FilterProps(const vtkRenderState* s);

  /**
   * Advance to the next TAA sub-pixel jitter of the Halton sequence, for a render size of
   * width x height, and set it on the TAA passes.
   * This is also used to rotate the noise of the AO bake.
   */
  void UpdateJitter(int width, int height);

  /**
   * Advance the Halton sequence in the given direction, 0 or 1, and return the new value.
   */
  template<int direction>
  float NextHaltonValue();

  /**
   * Create the sequence of passes rendering the lit props (opaque, translucent and volumetric).
   * If modulateSSAO is true, the opaque props are modulated by the ambient occlusion baked by
   * BakeAOPass.
   */
  vtkSmartPointer<vtkSequencePass> CreatePropsSequence(
    vtkF3DRenderer* renderer, bool useDualDepthPeeling, bool modulateSSAO, bool renderShadows);

  bool ArmatureVisible = false;
  bool UseRaytracing = false;
  bool UseAnari = false;
  std::string AnariLibrary = "environment";
  bool UseAOPass = false;
  bool UseBlurBackground = false;
  bool UseToneMappingPass = false;
  bool SRGBBlending = true;
  std::string UserShader;
  std::map<std::string, std::vector<float>> UserUniforms;
  vtkSmartPointer<vtkDiscretizableColorTransferFunction> ColorMap;
  bool ForceOpaqueBackground = false;
  bool RenderReflection = false;
  bool XRMode = false;
  bool RenderShadows = false;
  double ShadowExponentialConstant = 25.0;
  int ShadowResolution = 1024;

  double CircleOfConfusionRadius = 20.0;

  vtkSmartPointer<vtkDefaultPass> OverlayPass;
  vtkSmartPointer<vtkF3DPostprocessRenderPass> PostprocessPass;
  vtkSmartPointer<vtkF3DColorGradingPass> ColorGradingPass;
  vtkSmartPointer<vtkF3DDepthPrePass> DepthPrePass;

  // Bake passes
  vtkSmartPointer<vtkF3DBakeAOPass> BakeAOPass;
  vtkSmartPointer<vtkF3DReflectionRenderPass> BakeReflectionPass;
  vtkSmartPointer<vtkShadowMapBakerPass> BakeShadowPass;

  // pass rendering the main props into the framebuffer, it is expected to handle the camera
  vtkSmartPointer<vtkRenderPass> PropsPass;
  vtkSmartPointer<vtkRenderPass> BackgroundPass;
  vtkSmartPointer<vtkRenderPass> OnTopPass;

  // jitter the props and the depth pre-pass for TAA, null if TAA is not used
  vtkSmartPointer<vtkF3DTAAPass> TAAPass;
  vtkSmartPointer<vtkF3DTAAPass> TAADepthPass;

  // owned
  vtkSmartPointer<vtkTextureObject> ColorTexture;
  vtkSmartPointer<vtkTextureObject> OnTopDepthTexture;
  vtkSmartPointer<vtkOpenGLFramebufferObject> FrameBufferObject;

  // Filtered props
  std::vector<vtkProp*> BackgroundProps;
  std::vector<vtkProp*> MainProps;
  std::vector<vtkProp*> MainOnTopProps;
  std::vector<vtkProp*> OverlayProps;

  double ResolutionScale = 1.0;
  vtkSmartPointer<vtkOpenGLFXAAPass> FXAAPass;

  double Bounds[6] = {};

  vtkMTimeType InitializeTime = 0;

  int HaltonNumerator[2] = { 0, 0 };
  int HaltonDenominator[2] = { 1, 1 };
};

#endif
