#include "vtkF3DPostprocessRenderPass.h"

#include "F3DLog.h"
#include "vtkF3DPostprocessFS.h"
#include "vtkF3DRenderUtils.h"
#include "vtkF3DRenderer.h"

#include <vtkCamera.h>
#include <vtkDiscretizableColorTransferFunction.h>
#include <vtkMatrix4x4.h>
#include <vtkNew.h>
#include <vtkObjectFactory.h>
#include <vtkOpenGLError.h>
#include <vtkOpenGLFramebufferObject.h>
#include <vtkOpenGLQuadHelper.h>
#include <vtkOpenGLRenderUtilities.h>
#include <vtkOpenGLRenderWindow.h>
#include <vtkOpenGLShaderCache.h>
#include <vtkOpenGLState.h>
#include <vtkOpenGLUniforms.h>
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
void vtkF3DPostprocessRenderPass::SetUserUniforms(
  const std::map<std::string, std::vector<float>>& uniforms)
{
  this->ParsedUserUniforms = vtkSmartPointer<vtkOpenGLUniforms>::New();
  for (const auto& [name, values] : uniforms)
  {
    switch (values.size())
    {
      case 1:
        this->ParsedUserUniforms->SetUniformf(name.c_str(), values[0]);
        break;
      case 2:
        this->ParsedUserUniforms->SetUniform2f(name.c_str(), values.data());
        break;
      case 3:
        this->ParsedUserUniforms->SetUniform3f(name.c_str(), values.data());
        break;
      case 4:
      default:
        this->ParsedUserUniforms->SetUniform4f(name.c_str(), values.data());
        break;
    }
  }
  this->Modified();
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

  if (this->FrameBufferObject)
  {
    this->FrameBufferObject->ReleaseGraphicsResources(w);
    this->FrameBufferObject = nullptr;
  }

  if (this->HistoryTexture)
  {
    this->HistoryTexture->ReleaseGraphicsResources(w);
    this->HistoryTexture = nullptr;
    this->ResetIterations();
  }

  if (this->ResultTexture)
  {
    this->ResultTexture->ReleaseGraphicsResources(w);
    this->ResultTexture = nullptr;
  }

  if (this->ColorMapTexture)
  {
    this->ColorMapTexture->ReleaseGraphicsResources(w);
    this->ColorMapTexture = nullptr;
  }
}

//------------------------------------------------------------------------------
vtkTextureObject* vtkF3DPostprocessRenderPass::GetOutputTexture() const
{
  // Return the texture containing the result of the postprocess pass
  return this->HistoryTexture;
}

//------------------------------------------------------------------------------
bool vtkF3DPostprocessRenderPass::IsUsingTime() const
{
  if (this->QuadHelper && this->QuadHelper->Program)
  {
    return this->QuadHelper->Program->IsUniformUsed("time");
  }
  return true;
}

//------------------------------------------------------------------------------
void vtkF3DPostprocessRenderPass::Render(const vtkRenderState* s)
{
  vtkOpenGLClearErrorMacro();

  this->NumberOfRenderedProps = 0;

  assert(this->ColorTexture);

  vtkRenderer* r = s->GetRenderer();
  vtkOpenGLRenderWindow* renWin = static_cast<vtkOpenGLRenderWindow*>(r->GetRenderWindow());
  vtkF3DRenderer* ren = vtkF3DRenderer::SafeDownCast(r);

  if (!this->QuadHelper)
  {
    std::string fsShader = vtkF3DPostprocessFS;

    if (this->UseTAA)
    {
      vtkShaderProgram::Substitute(
        fsShader, "//VTK::Defines::Dec", "//VTK::Defines::Dec\n#define ENABLE_TAA");
    }

    if (!this->UserShader.empty())
    {
      vtkShaderProgram::Substitute(fsShader, "//VTK::User::Dec", this->UserShader);
    }
    else
    {
      constexpr std::string_view defaultFunction =
        "vec4 pixel(vec2 uv) { return sampleColor(uv); }";
      vtkShaderProgram::Substitute(fsShader, "//VTK::User::Dec", defaultFunction.data());
    }

    if (this->ResolutionScale > 1.0)
    {
      vtkShaderProgram::Substitute(
        fsShader, "//VTK::Defines::Dec", "//VTK::Defines::Dec\n#define ENABLE_SSAA_DOWNSAMPLING");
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

  const int* size = renWin->GetSize();
  this->InitializeResources(renWin, size[0], size[1]);

  this->ColorTexture->Activate();
  this->QuadHelper->Program->SetUniformi("source", this->ColorTexture->GetTextureUnit());

  this->HistoryTexture->Activate();
  this->QuadHelper->Program->SetUniformi("history", this->HistoryTexture->GetTextureUnit());

  if (this->UseTAA)
  {
    const float taaFactor = this->HistoryIteration / (this->HistoryIteration + 1.0f);
    this->QuadHelper->Program->SetUniformf("taaFactor", taaFactor);
  }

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

  this->QuadHelper->Program->SetUniformf("time", ren ? ren->GetTotalTime() : 0);

  if (this->ParsedUserUniforms)
  {
    this->ParsedUserUniforms->SetUniforms(this->QuadHelper->Program);
  }

  // The result and history textures are swapped each time so the attachment is updated
  this->FrameBufferObject->Bind();
  this->FrameBufferObject->AddColorAttachment(0, this->ResultTexture);
  this->FrameBufferObject->StartNonOrtho(size[0], size[1]);

  vtkF3DRenderUtils::SetRenderOptions(r, { .Width = size[0], .Height = size[1] });

  this->QuadHelper->Render();

  this->ColorTexture->Deactivate();
  this->ColorMapTexture->Deactivate();
  this->HistoryTexture->Deactivate();
  if (this->DepthTexture)
  {
    this->DepthTexture->Deactivate();
  }
  if (this->NormalTexture)
  {
    this->NormalTexture->Deactivate();
  }

  std::swap(this->HistoryTexture, this->ResultTexture);
  this->HistoryIteration = std::min(this->HistoryIteration + 1, MaxHistoryIterations);

  vtkOpenGLCheckErrorMacro("failed after Render");
}

//------------------------------------------------------------------------------
void vtkF3DPostprocessRenderPass::InitializeResources(
  vtkOpenGLRenderWindow* renWin, int width, int height)
{
  const auto prepareTexture = [&](vtkSmartPointer<vtkTextureObject>& texture)
  {
    if (!texture)
    {
      texture = vtkSmartPointer<vtkTextureObject>::New();
      texture->SetContext(renWin);
      texture->SetFormat(GL_RGBA);
      texture->SetInternalFormat(GL_RGBA16F);
      texture->SetDataType(GL_FLOAT);
      texture->SetMinificationFilter(vtkTextureObject::Linear);
      texture->SetMagnificationFilter(vtkTextureObject::Linear);
      texture->SetWrapS(vtkTextureObject::ClampToEdge);
      texture->SetWrapT(vtkTextureObject::ClampToEdge);
      texture->Allocate2D(width, height, 4, VTK_FLOAT);
      this->ResetIterations();
    }
    texture->Resize(width, height);
  };

  prepareTexture(this->ResultTexture);
  prepareTexture(this->HistoryTexture);

  if (!this->FrameBufferObject)
  {
    this->FrameBufferObject = vtkSmartPointer<vtkOpenGLFramebufferObject>::New();
    this->FrameBufferObject->SetContext(renWin);
  }
}
