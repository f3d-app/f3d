/**
 * @class   vtkF3DFixColorSpacePass
 * @brief   Render pass making the actors output in the expected color space.
 *
 * vtkF3DFixColorSpacePass modifies the fragment shaders of the actors to output either in linear
 * or in sRGB color space.
 *
 * @sa
 * vtkF3DHookShaderRenderPass
 */

#ifndef vtkF3DFixColorSpacePass_h
#define vtkF3DFixColorSpacePass_h

#include "vtkF3DHookShaderRenderPass.h"

class vtkF3DFixColorSpacePass : public vtkF3DHookShaderRenderPass
{
public:
  static vtkF3DFixColorSpacePass* New();
  vtkTypeMacro(vtkF3DFixColorSpacePass, vtkF3DHookShaderRenderPass);

  /**
   * Set whether the output is expected to be in linear color space, sRGB otherwise.
   */
  vtkSetMacro(OutputIsLinearColorSpace, bool);

  /**
   * Apply the final gamma correction to the actors which are not lit and not PBR if the output is
   * not in linear color space.
   */
  bool PreReplaceShaderValues(std::string& vertexShader, std::string& geometryShader,
    std::string& fragmentShader, vtkAbstractMapper* mapper, vtkProp* prop) override;

  /**
   * Remove the final gamma correction from the fragment shader if the output is in linear color
   * space.
   */
  bool PostReplaceShaderValues(std::string& vertexShader, std::string& geometryShader,
    std::string& fragmentShader, vtkAbstractMapper* mapper, vtkProp* prop) override;

  vtkF3DFixColorSpacePass(const vtkF3DFixColorSpacePass&) = delete;
  void operator=(const vtkF3DFixColorSpacePass&) = delete;

protected:
  vtkF3DFixColorSpacePass() = default;
  ~vtkF3DFixColorSpacePass() override = default;

private:
  bool OutputIsLinearColorSpace = true;
};

#endif
