/**
 * @class   vtkF3DPostprocessRenderPass
 * @brief   Render pass drawing the rendered textures onto the output framebuffer.
 *
 * vtkF3DPostprocessRenderPass draws a full screen quad sampling the color texture on the
 * framebuffer of the render state and perform sRGB conversion and optionally tone mapping.
 * The depth, normal and colormap textures are made available to the shader.
 * The final shader can be customized using the UserShader property.
 *
 * @sa
 * vtkRenderPass
 */

#ifndef vtkF3DPostprocessRenderPass_h
#define vtkF3DPostprocessRenderPass_h

#include <vtkRenderPass.h>
#include <vtkSmartPointer.h>
#include <vtkTimeStamp.h>

#include <map>
#include <memory>
#include <string>
#include <vector>

class vtkDiscretizableColorTransferFunction;
class vtkOpenGLQuadHelper;
class vtkOpenGLRenderWindow;
class vtkOpenGLUniforms;
class vtkTextureObject;

class vtkF3DPostprocessRenderPass : public vtkRenderPass
{
public:
  static vtkF3DPostprocessRenderPass* New();
  vtkTypeMacro(vtkF3DPostprocessRenderPass, vtkRenderPass);

  void Render(const vtkRenderState* s) override;

  void ReleaseGraphicsResources(vtkWindow* w) override;

  /**
   * Set whether the input color texture is in linear color space.
   */
  vtkSetMacro(ColorInputIsLinear, bool);

  /**
   * Set the resolution scale of the input textures, if above 1 the color is downsampled (SSAA).
   */
  vtkSetMacro(ResolutionScale, double);

  /**
   * Set the custom user shader for the postprocess pass.
   */
  vtkSetMacro(UserShader, std::string);

  /**
   * Set the values of the uniforms declared by the user shader, as strings keyed by uniform name.
   * Each value is a comma separated list of 1 to 4 floats, setting a float, vec2, vec3 or vec4.
   */
  void SetUserUniforms(const std::map<std::string, std::vector<float>>& uniforms);

  /**
   * Set whether to use tone mapping in the postprocess pass.
   */
  vtkSetMacro(UseToneMapping, bool);

  /**
   * Set the color texture to draw. Nothing is rendered without it.
   */
  vtkSetMacro(ColorTexture, vtkTextureObject*);

  /**
   * Set the optional depth texture.
   */
  vtkSetMacro(DepthTexture, vtkTextureObject*);

  /**
   * Set the optional normal texture.
   */
  vtkSetMacro(NormalTexture, vtkTextureObject*);

  /**
   * Set the optional color map available to the shader as a 256x1 RGB8 texture
   * If not set, the texture is a black to white ramp.
   */
  vtkSetSmartPointerMacro(ColorMap, vtkDiscretizableColorTransferFunction);

  /**
   * Return whether the postprocess pass is using the time variable in the shader.
   * Returns true if the shader isn't compiled yet.
   */
  bool IsUsingTime() const;

  vtkF3DPostprocessRenderPass(const vtkF3DPostprocessRenderPass&) = delete;
  void operator=(const vtkF3DPostprocessRenderPass&) = delete;

private:
  vtkF3DPostprocessRenderPass();
  ~vtkF3DPostprocessRenderPass() override;

  // the textures are owned by other passes
  vtkTextureObject* ColorTexture = nullptr;
  vtkTextureObject* DepthTexture = nullptr;
  vtkTextureObject* NormalTexture = nullptr;

  void UpdateColorMapTexture(vtkOpenGLRenderWindow* renWin);

  vtkSmartPointer<vtkDiscretizableColorTransferFunction> ColorMap;
  vtkSmartPointer<vtkTextureObject> ColorMapTexture;
  vtkTimeStamp ColorMapBuildTime;

  bool ColorInputIsLinear = true;
  bool UseToneMapping = false;
  std::string UserShader;
  vtkSmartPointer<vtkOpenGLUniforms> ParsedUserUniforms;
  double ResolutionScale = 1.0;

  std::shared_ptr<vtkOpenGLQuadHelper> QuadHelper;
};

#endif
