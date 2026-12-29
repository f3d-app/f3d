/**
 * @class   vtkF3DTAAPass
 * @brief   Temporal Anti-Aliasing jittering pass
 *
 * This pass jitters the geometry rendered by its delegate pass by the given sub-pixel offset.
 * The accumulation of the jittered frames is done by vtkF3DPostprocessRenderPass.
 * Adapted from https://sugulee.wordpress.com/2021/06/21/temporal-anti-aliasingtaa-tutorial/
 */

#ifndef vtkF3DTAAPass_h
#define vtkF3DTAAPass_h

#include "vtkF3DHookShaderRenderPass.h"

class vtkF3DTAAPass : public vtkF3DHookShaderRenderPass
{
public:
  static vtkF3DTAAPass* New();
  vtkTypeMacro(vtkF3DTAAPass, vtkF3DHookShaderRenderPass);

  ///@{
  /**
   * Set the jitter offset
   */
  vtkSetVector2Macro(Jitter, float);
  ///@}

  /**
   * Modify shader code for jittering
   */
  bool PreReplaceShaderValues(std::string& vertexShader, std::string& geometryShader,
    std::string& fragmentShader, vtkAbstractMapper* mapper, vtkProp* prop) override;

  /**
   * Modify shader parameters for jittering
   */
  bool SetShaderParameters(vtkShaderProgram* program, vtkAbstractMapper* mapper, vtkProp* prop,
    vtkOpenGLVertexArrayObject* VAO = nullptr) override;

private:
  vtkF3DTAAPass() = default;
  ~vtkF3DTAAPass() override = default;

  float Jitter[2] = { 0.0f, 0.0f };
};
#endif
