#include "vtkF3DPostprocessRenderPass.h"

#include "vtkF3DPostprocessFS.h"
#include "vtkF3DRenderPassUtils.h"
#include "vtkF3DRenderer.h"

#include <vtkCamera.h>
#include <vtkDiscretizableColorTransferFunction.h>
#include <vtkMatrix4x4.h>
#include <vtkNew.h>
#include <vtkObjectFactory.h>
#include <vtkOpenGLError.h>
#include <vtkOpenGLQuadHelper.h>
#include <vtkOpenGLRenderUtilities.h>
#include <vtkOpenGLRenderWindow.h>
#include <vtkOpenGLShaderCache.h>
#include <vtkOpenGLState.h>
#include <vtkRenderState.h>
#include <vtkRenderer.h>
#include <vtkShaderProgram.h>
#include <vtkTextureObject.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <sstream>

vtkStandardNewMacro(vtkF3DPostprocessRenderPass);

//------------------------------------------------------------------------------
vtkF3DPostprocessRenderPass::vtkF3DPostprocessRenderPass() = default;

//------------------------------------------------------------------------------
vtkF3DPostprocessRenderPass::~vtkF3DPostprocessRenderPass() = default;

//------------------------------------------------------------------------------
void vtkF3DPostprocessRenderPass::SetColorMap(vtkDiscretizableColorTransferFunction* colorMap)
{
  if (this->ColorMap != colorMap)
  {
    this->ColorMap = colorMap;
    this->Modified();
  }
}

//------------------------------------------------------------------------------
void vtkF3DPostprocessRenderPass::UpdateColorMapTexture(vtkOpenGLRenderWindow* renWin)
{
  if (!this->ColorMapTexture)
  {
    this->ColorMapTexture = vtkSmartPointer<vtkTextureObject>::New();
    this->ColorMapTexture->SetContext(renWin);
    this->ColorMapTexture->SetWrapS(vtkTextureObject::ClampToEdge);
    this->ColorMapTexture->SetWrapT(vtkTextureObject::ClampToEdge);
    this->ColorMapTexture->SetMinificationFilter(vtkTextureObject::Linear);
    this->ColorMapTexture->SetMagnificationFilter(vtkTextureObject::Linear);
    this->ColorMapTexture->SetFormat(GL_RGB);
    this->ColorMapTexture->SetInternalFormat(GL_RGB16F);
    this->ColorMapTexture->SetDataType(GL_FLOAT);
  }

  if (this->ColorMapTexture->GetHandle() &&
    (!this->ColorMap || this->ColorMapBuildTime.GetMTime() > this->ColorMap->GetMTime()))
  {
    return;
  }

  constexpr int tableSize = 256;
  std::array<float, tableSize * 3> table;
  if (this->ColorMap)
  {
    double range[2];
    this->ColorMap->GetRange(range);
    this->ColorMap->GetTable(range[0], range[1], tableSize, table.data());
  }
  else
  {
    for (int i = 0; i < tableSize; i++)
    {
      table[3 * i] = table[3 * i + 1] = table[3 * i + 2] = i / static_cast<float>(tableSize - 1);
    }
  }

  if (this->ColorInputIsLinear)
  {
    std::ranges::transform(table, table.begin(), [](float v) { return std::pow(v, 2.2f); });
  }

  this->ColorMapTexture->Create2DFromRaw(tableSize, 1, 3, VTK_FLOAT, table.data());
  this->ColorMapBuildTime.Modified();
}

//------------------------------------------------------------------------------
void vtkF3DPostprocessRenderPass::ReleaseGraphicsResources(vtkWindow* w)
{
  this->Superclass::ReleaseGraphicsResources(w);

  if (this->QuadHelper)
  {
    this->QuadHelper->ReleaseGraphicsResources(w);
    this->QuadHelper = nullptr;
  }

  if (this->ColorMapTexture)
  {
    this->ColorMapTexture->ReleaseGraphicsResources(w);
    this->ColorMapTexture = nullptr;
  }
}

//------------------------------------------------------------------------------
void vtkF3DPostprocessRenderPass::Render(const vtkRenderState* s)
{
  vtkOpenGLClearErrorMacro();

  this->NumberOfRenderedProps = 0;

  if (!this->ColorTexture)
  {
    vtkWarningMacro(<< " no color texture.");
    return;
  }

  vtkRenderer* r = s->GetRenderer();
  vtkOpenGLRenderWindow* renWin = static_cast<vtkOpenGLRenderWindow*>(r->GetRenderWindow());
  vtkF3DRenderer* ren = vtkF3DRenderer::SafeDownCast(r);

  if (!this->QuadHelper)
  {
    std::string fsShader = vtkF3DPostprocessFS;

    if (this->UseToneMapping)
    {
      vtkShaderProgram::Substitute(
        fsShader, "//#define ENABLE_TONEMAPPING", "#define ENABLE_TONEMAPPING");
    }

    if (!this->UserShader.empty())
    {
      vtkShaderProgram::Substitute(fsShader, "//VTK::User::Dec", this->UserShader);
    }
    else
    {
      constexpr std::string_view defaultFunction = "vec4 pixel(vec2 uv) { return sampleColor(); }";
      vtkShaderProgram::Substitute(fsShader, "//VTK::User::Dec", defaultFunction.data());
    }

    if (this->ResolutionScale > 1.0)
    {
      vtkShaderProgram::Substitute(
        fsShader, "//#define ENABLE_SSAA_DOWNSAMPLING", "#define ENABLE_SSAA_DOWNSAMPLING");
    }

    if (this->ColorInputIsLinear)
    {
      vtkShaderProgram::Substitute(
        fsShader, "//#define INPUT_IS_LINEAR", "#define INPUT_IS_LINEAR");
    }

    this->QuadHelper = std::make_shared<vtkOpenGLQuadHelper>(renWin,
      vtkOpenGLRenderUtilities::GetFullScreenQuadVertexShader().c_str(), fsShader.c_str(), "");
  }
  else
  {
    renWin->GetShaderCache()->ReadyShaderProgram(this->QuadHelper->Program);
  }

  if (!this->QuadHelper->Program || !this->QuadHelper->Program->GetCompiled())
  {
    vtkErrorMacro("Couldn't build the full screen shader program.");
    return;
  }

  this->ColorTexture->Activate();
  this->QuadHelper->Program->SetUniformi("source", this->ColorTexture->GetTextureUnit());

  if (this->DepthTexture)
  {
    this->DepthTexture->Activate();
    this->QuadHelper->Program->SetUniformi("depth", this->DepthTexture->GetTextureUnit());
  }

  if (this->NormalTexture)
  {
    this->NormalTexture->Activate();
    this->QuadHelper->Program->SetUniformi("normal", this->NormalTexture->GetTextureUnit());
  }

  this->UpdateColorMapTexture(renWin);
  this->ColorMapTexture->Activate();
  this->QuadHelper->Program->SetUniformi("colormap", this->ColorMapTexture->GetTextureUnit());

  auto projection =
    vtkSmartPointer<vtkMatrix4x4>::Take(r->GetActiveCamera()->GetProjectionTransformMatrix(r));
  const vtkNew<vtkMatrix4x4> invProjection;
  vtkMatrix4x4::Invert(projection, invProjection);
  this->QuadHelper->Program->SetUniformMatrix("matProjection", projection);
  this->QuadHelper->Program->SetUniformMatrix("matInvProjection", invProjection);

  this->QuadHelper->Program->SetUniform2i("resolution", renWin->GetSize());

  if (!ren)
  {
    this->QuadHelper->Program->SetUniformf("time", 0);
  }
  else
  {
    this->QuadHelper->Program->SetUniformf("time", ren->GetTotalTime());
  }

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

  vtkF3DRenderPassUtils::SetRenderOptions(
    vtkOpenGLRenderer::SafeDownCast(r), { .Width = size[0], .Height = size[1] });

  this->QuadHelper->Render();

  this->ColorTexture->Deactivate();
  this->ColorMapTexture->Deactivate();
  if (this->DepthTexture)
  {
    this->DepthTexture->Deactivate();
  }
  if (this->NormalTexture)
  {
    this->NormalTexture->Deactivate();
  }

  vtkOpenGLCheckErrorMacro("failed after Render");
}
