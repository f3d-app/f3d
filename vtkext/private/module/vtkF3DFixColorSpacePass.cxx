#include "vtkF3DFixColorSpacePass.h"

#include <vtkActor.h>
#include <vtkObjectFactory.h>
#include <vtkOpenGLPointGaussianMapperHelper.h>
#include <vtkPolyDataMapper.h>
#include <vtkProperty.h>
#include <vtkShaderProgram.h>
#include <vtkVersion.h>

vtkStandardNewMacro(vtkF3DFixColorSpacePass);

// ----------------------------------------------------------------------------
bool vtkF3DFixColorSpacePass::PreReplaceShaderValues(
  std::string&, std::string&, std::string& fragmentShader, vtkAbstractMapper* mapper, vtkProp* prop)
{
  const vtkPolyDataMapper* polyMapper = vtkPolyDataMapper::SafeDownCast(mapper);
  vtkActor* actor = vtkActor::SafeDownCast(prop);

  if (!this->OutputIsLinearColorSpace && polyMapper && actor &&
    !actor->GetProperty()->GetLighting() && actor->GetProperty()->GetInterpolation() != VTK_PBR)
  {
    // apply final gamma-correction
    const std::string customGamma =
      "//VTK::TCoord::Impl\n"
      "gl_FragData[0] = vec4(pow(gl_FragData[0].rgb, vec3(1.0/2.2)), gl_FragData[0].a);\n";

    vtkShaderProgram::Substitute(fragmentShader, "//VTK::TCoord::Impl", customGamma);
  }
  return true;
}

// ----------------------------------------------------------------------------
bool vtkF3DFixColorSpacePass::PostReplaceShaderValues(
  std::string&, std::string&, std::string& fragmentShader, vtkAbstractMapper*, vtkProp* prop)
{
  // Remove gamma correction if output is expected to be in linear color space
  if (this->OutputIsLinearColorSpace)
  {
    // polydata mapper: remove gamma correction
    vtkShaderProgram::Substitute(
      fragmentShader, "gl_FragData[0].rgb = pow(gl_FragData[0].rgb, vec3(1.0/2.2));", "");

#ifdef F3D_USE_GLES
    // Low-mem polydata mapper
    vtkShaderProgram::Substitute(
      fragmentShader, "gl_FragData[0].rgb = pow(gl_FragData[0].rgb, vec3(1.0 / 2.2));", "");
#endif

    // volume mapper: add conversion to linear
    vtkShaderProgram::Substitute(fragmentShader, "gl_FragData[0] = g_fragColor;",
      "gl_FragData[0] = g_fragColor;\n"
      "  gl_FragData[0].rgb = pow(gl_FragData[0].rgb, vec3(2.2));");

    // point mapper and other non-PBR actors: add conversion to linear
    vtkActor* actor = vtkActor::SafeDownCast(prop);
    if (actor && actor->GetProperty()->GetInterpolation() != VTK_PBR)
    {
      vtkShaderProgram::Substitute(fragmentShader,
        "gl_FragData[0] = vec4(ambientColor + diffuseColor, opacity);",
        "gl_FragData[0] = vec4(ambientColor + diffuseColor, opacity);\n"
        "  gl_FragData[0].rgb = pow(gl_FragData[0].rgb, vec3(2.2));");
    }

    // https://gitlab.kitware.com/vtk/vtk/-/merge_requests/13116
#if VTK_VERSION_NUMBER < VTK_VERSION_CHECK(9, 5, 20260410)
    // Required for VTK 9.5, remove gamma correction from color variable
    vtkShaderProgram::Substitute(fragmentShader, "color = pow(color, vec3(1.0/2.2));", "");

    // Required for VTK 9.5, add conversion to linear for the final fragment color
    vtkShaderProgram::Substitute(fragmentShader,
      "gl_FragData[0] = vec4(ambientColor + diffuse + specular, opacity);",
      "gl_FragData[0] = vec4(ambientColor + diffuse + specular, opacity);\n"
      "  gl_FragData[0].rgb = pow(gl_FragData[0].rgb, vec3(2.2));");
#endif
  }
  return true;
}
