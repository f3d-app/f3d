/**
 * @class   vtkF3DModulateAOPass
 * @brief   Render pass modulating the color of props by the baked ambient occlusion.
 *
 * vtkF3DModulateAOPass modifies the fragment shaders of the props rendered by its delegate pass
 * to multiply the final fragment color by the ambient occlusion texture.
 *
 * @sa
 * vtkF3DHookShaderRenderPass vtkF3DBakeSSAOPass
 */

#ifndef vtkF3DModulateAOPass_h
#define vtkF3DModulateAOPass_h

#include "vtkF3DHookShaderRenderPass.h"

class vtkTextureObject;

class vtkF3DModulateAOPass : public vtkF3DHookShaderRenderPass
{
public:
  static vtkF3DModulateAOPass* New();
  vtkTypeMacro(vtkF3DModulateAOPass, vtkF3DHookShaderRenderPass);

  /**
   * Make the ambient occlusion texture available to the shaders, then render the delegate pass.
   */
  void Render(const vtkRenderState* s) override;

  /**
   * Set the ambient occlusion texture.
   */
  void SetAOTexture(vtkTextureObject* texture)
  {
    this->AOTexture = texture;
  }

  /**
   * Multiply the final color by the ambient occlusion.
   */
  bool PostReplaceShaderValues(std::string& vertexShader, std::string& geometryShader,
    std::string& fragmentShader, vtkAbstractMapper* mapper, vtkProp* prop) override;

  /**
   * Bind the ambient occlusion texture.
   */
  bool SetShaderParameters(vtkShaderProgram* program, vtkAbstractMapper* mapper, vtkProp* prop,
    vtkOpenGLVertexArrayObject* VAO = nullptr) override;

  vtkF3DModulateAOPass(const vtkF3DModulateAOPass&) = delete;
  void operator=(const vtkF3DModulateAOPass&) = delete;

protected:
  vtkF3DModulateAOPass() = default;
  ~vtkF3DModulateAOPass() override = default;

  vtkTextureObject* AOTexture = nullptr;
};

#endif
