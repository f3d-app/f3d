#include "vtkF3DFixColorSpacePass.h"

#include <vtkActor.h>
#include <vtkObjectFactory.h>
#include <vtkPolyDataMapper.h>
#include <vtkProperty.h>
#include <vtkShaderProgram.h>

vtkStandardNewMacro(vtkF3DFixColorSpacePass);

// ----------------------------------------------------------------------------
bool vtkF3DFixColorSpacePass::PreReplaceShaderValues(
  std::string&, std::string&, std::string& fragmentShader, vtkAbstractMapper* mapper, vtkProp* prop)
{
  const vtkPolyDataMapper* polyMapper = vtkPolyDataMapper::SafeDownCast(mapper);
  vtkActor* actor = vtkActor::SafeDownCast(prop);

  if (polyMapper && actor && !actor->GetProperty()->GetLighting() &&
    actor->GetProperty()->GetInterpolation() != VTK_PBR)
  {
    // apply final gamma-correction
    const std::string customGamma =
      "//VTK::TCoord::Impl\n"
      "gl_FragData[0] = vec4(pow(gl_FragData[0].rgb, vec3(1.0/2.2)), gl_FragData[0].a);\n";

    vtkShaderProgram::Substitute(fragmentShader, "//VTK::TCoord::Impl", customGamma);
  }
  return true;
}
