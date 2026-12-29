#include "vtkF3DModulateAOPass.h"

#include <vtkObjectFactory.h>
#include <vtkRenderState.h>
#include <vtkShaderProgram.h>
#include <vtkTextureObject.h>

#include <cassert>

vtkStandardNewMacro(vtkF3DModulateAOPass);

// ----------------------------------------------------------------------------
void vtkF3DModulateAOPass::Render(const vtkRenderState* s)
{
  assert(this->AOTexture);
  assert(this->AOTexture->GetHandle());

  this->AOTexture->Activate();
  this->Superclass::Render(s);
  this->AOTexture->Deactivate();
}

// ----------------------------------------------------------------------------
bool vtkF3DModulateAOPass::PreReplaceShaderValues(
  std::string&, std::string&, std::string& fragmentShader, vtkAbstractMapper*, vtkProp*)
{
  vtkShaderProgram::Substitute(fragmentShader, "//VTK::Light::Dec",
    "//VTK::Light::Dec\n"
    "uniform sampler2D texAO;\n",
    false);

  vtkShaderProgram::Substitute(fragmentShader, "//VTK::Light::Impl",
    "//VTK::Light::Impl\n"
    "  gl_FragData[0].rgb *= texelFetch(texAO, ivec2(gl_FragCoord.xy), 0).r;",
    false);

  return true;
}

// ----------------------------------------------------------------------------
bool vtkF3DModulateAOPass::SetShaderParameters(
  vtkShaderProgram* program, vtkAbstractMapper*, vtkProp*, vtkOpenGLVertexArrayObject*)
{
  assert(this->AOTexture);
  assert(this->AOTexture->GetHandle());

  program->SetUniformi("texAO", this->AOTexture->GetTextureUnit());
  return true;
}
