/**
 * @class   vtkF3DColorGradingPass
 * @brief   Render pass applying tone mapping and sRGB conversion
 *
 * vtkF3DColorGradingPass draws a full screen quad sampling the color texture.
 * It optionally applies tone mapping, converts the color to sRGB (if needed)
 * and blends it with the background color
 *
 * @sa
 * vtkRenderPass
 */

#ifndef vtkF3DColorGradingPass_h
#define vtkF3DColorGradingPass_h

#include <vtkRenderPass.h>

#include <memory>

class vtkOpenGLQuadHelper;
class vtkTextureObject;

class vtkF3DColorGradingPass : public vtkRenderPass
{
public:
  static vtkF3DColorGradingPass* New();
  vtkTypeMacro(vtkF3DColorGradingPass, vtkRenderPass);

  /**
   * Render the full screen quad
   */
  void Render(const vtkRenderState* s) override;

  /**
   * Release graphics resources associated with the full screen quad
   */
  void ReleaseGraphicsResources(vtkWindow* w) override;

  /**
   * Set the color texture to draw
   */
  vtkSetMacro(ColorTexture, vtkTextureObject*);

  /**
   * Set whether to use tone mapping
   */
  vtkSetMacro(UseToneMapping, bool);

  /**
   * Set whether the input color texture is in linear color space
   */
  vtkSetMacro(ColorInputIsLinear, bool);

  vtkF3DColorGradingPass(const vtkF3DColorGradingPass&) = delete;
  void operator=(const vtkF3DColorGradingPass&) = delete;

private:
  vtkF3DColorGradingPass();
  ~vtkF3DColorGradingPass() override;

  vtkTextureObject* ColorTexture = nullptr;
  bool UseToneMapping = false;
  bool ColorInputIsLinear = true;

  std::shared_ptr<vtkOpenGLQuadHelper> QuadHelper;
};

#endif
