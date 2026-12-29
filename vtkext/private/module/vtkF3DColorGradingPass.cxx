#include "vtkF3DColorGradingPass.h"

#include "vtkF3DColorGradingFS.h"
#include "vtkF3DRenderUtils.h"

#include <vtkObjectFactory.h>
#include <vtkOpenGLQuadHelper.h>
#include <vtkOpenGLRenderUtilities.h>
#include <vtkOpenGLRenderWindow.h>
#include <vtkOpenGLShaderCache.h>
#include <vtkRenderState.h>
#include <vtkRenderer.h>
#include <vtkShaderProgram.h>
#include <vtkTextureObject.h>

#include <array>

vtkStandardNewMacro(vtkF3DColorGradingPass);

//------------------------------------------------------------------------------
vtkF3DColorGradingPass::vtkF3DColorGradingPass() = default;

//------------------------------------------------------------------------------
vtkF3DColorGradingPass::~vtkF3DColorGradingPass() = default;

//------------------------------------------------------------------------------
void vtkF3DColorGradingPass::ReleaseGraphicsResources(vtkWindow* w)
{
  this->Superclass::ReleaseGraphicsResources(w);

  if (this->QuadHelper)
  {
    this->QuadHelper->ReleaseGraphicsResources(w);
    this->QuadHelper = nullptr;
  }
}

//------------------------------------------------------------------------------
void vtkF3DColorGradingPass::Render(const vtkRenderState* s)
{
  this->NumberOfRenderedProps = 0;

  if (!this->ColorTexture)
  {
    return;
  }

  vtkRenderer* r = s->GetRenderer();
  vtkOpenGLRenderWindow* renWin = static_cast<vtkOpenGLRenderWindow*>(r->GetRenderWindow());

  if (!this->QuadHelper)
  {
    std::string fsShader = vtkF3DColorGradingFS;

    if (this->UseToneMapping)
    {
      vtkShaderProgram::Substitute(
        fsShader, "//VTK::Defines::Dec", "//VTK::Defines::Dec\n#define ENABLE_TONEMAPPING");
    }

    if (this->ColorInputIsLinear)
    {
      vtkShaderProgram::Substitute(
        fsShader, "//VTK::Defines::Dec", "//VTK::Defines::Dec\n#define INPUT_IS_LINEAR");
    }

    this->QuadHelper = std::make_shared<vtkOpenGLQuadHelper>(renWin,
      vtkOpenGLRenderUtilities::GetFullScreenQuadVertexShader().c_str(), fsShader.c_str(), "");
  }
  else
  {
    renWin->GetShaderCache()->ReadyShaderProgram(this->QuadHelper->Program);
  }

  this->ColorTexture->Activate();
  this->QuadHelper->Program->SetUniformi("source", this->ColorTexture->GetTextureUnit());

  std::array<double, 3> bgColor;
  r->GetBackground(bgColor.data());

  if (this->ColorInputIsLinear)
  {
    std::array<float, 3> linearBgColor;
    std::ranges::transform(bgColor, linearBgColor.begin(),
      [](double c) { return std::pow(static_cast<float>(c), 2.2f); });

    this->QuadHelper->Program->SetUniform3f("backgroundColor", linearBgColor.data());
  }
  else
  {
    this->QuadHelper->Program->SetUniform3f("backgroundColor", bgColor.data());
  }

  const int* size = renWin->GetSize();
  vtkF3DRenderUtils::SetRenderOptions(r, { .Width = size[0], .Height = size[1] });

  this->QuadHelper->Render();

  this->ColorTexture->Deactivate();
}
