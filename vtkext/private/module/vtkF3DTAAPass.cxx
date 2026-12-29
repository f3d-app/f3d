#include "vtkF3DTAAPass.h"

#include <vtkObjectFactory.h>
#include <vtkPolyDataMapper.h>
#include <vtkShaderProgram.h>

vtkStandardNewMacro(vtkF3DTAAPass);

//------------------------------------------------------------------------------
bool vtkF3DTAAPass::PreReplaceShaderValues(std::string& vertexShader,
  std::string& vtkNotUsed(geometryShader), std::string& vtkNotUsed(fragmentShader),
  vtkAbstractMapper* mapper, vtkProp* vtkNotUsed(prop))
{
  if (vtkPolyDataMapper::SafeDownCast(mapper) != nullptr)
  {
    vtkShaderProgram::Substitute(
      vertexShader, "//VTK::Clip::Dec", "uniform vec2 jitter;\n//VTK::Clip::Dec", false);
    vtkShaderProgram::Substitute(vertexShader, "//VTK::CustomEnd::Impl",
      "//VTK::CustomEnd::Impl\n"
      "gl_Position.xy += jitter * gl_Position.w;\n",
      false);
  }
  return true;
}

//------------------------------------------------------------------------------
bool vtkF3DTAAPass::SetShaderParameters(vtkShaderProgram* program,
  vtkAbstractMapper* vtkNotUsed(mapper), vtkProp* vtkNotUsed(prop),
  vtkOpenGLVertexArrayObject* vtkNotUsed(VAO))
{
  program->SetUniform2f("jitter", this->Jitter);
  return true;
}
