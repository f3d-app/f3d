#include "vtkF3DBakeAOPass.h"

#include "vtkF3DBakeAOFS.h"
#include "vtkF3DRenderPassUtils.h"

#include <vtkCamera.h>
#include <vtkMath.h>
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
#include <vtkRenderState.h>
#include <vtkRenderer.h>
#include <vtkShaderProgram.h>
#include <vtkTextureObject.h>

#include <random>

vtkStandardNewMacro(vtkF3DBakeAOPass);

//------------------------------------------------------------------------------
vtkF3DBakeAOPass::vtkF3DBakeAOPass()
{
  this->AOTexture = vtkSmartPointer<vtkTextureObject>::New();
}

//------------------------------------------------------------------------------
vtkF3DBakeAOPass::~vtkF3DBakeAOPass() = default;

//------------------------------------------------------------------------------
void vtkF3DBakeAOPass::ReleaseGraphicsResources(vtkWindow* w)
{
  this->Superclass::ReleaseGraphicsResources(w);

  if (this->AOQuadHelper)
  {
    this->AOQuadHelper->ReleaseGraphicsResources(w);
    this->AOQuadHelper = nullptr;
  }
  if (this->FrameBufferObject)
  {
    this->FrameBufferObject->ReleaseGraphicsResources(w);
  }
  if (this->AOTexture)
  {
    this->AOTexture->ReleaseGraphicsResources(w);
  }
}

//------------------------------------------------------------------------------
void vtkF3DBakeAOPass::ComputeKernel()
{
  std::uniform_real_distribution<float> randomFloats(0.0, 1.0);
  std::default_random_engine generator;

  this->Kernel.resize(3 * this->KernelSize);

  for (unsigned int i = 0; i < this->KernelSize; ++i)
  {
    float sample[3] = { randomFloats(generator) * 2.f - 1.f, randomFloats(generator) * 2.f - 1.f,
      randomFloats(generator) };

    // reject the sample if not in the hemisphere
    if (vtkMath::Norm(sample) > 1.0)
    {
      i--;
      continue;
    }

    // more samples closer to the point
    float scale = i / static_cast<float>(this->KernelSize);
    scale = 0.1f + 0.9f * scale * scale;
    vtkMath::MultiplyScalar(sample, scale);

    this->Kernel[3 * i] = sample[0];
    this->Kernel[3 * i + 1] = sample[1];
    this->Kernel[3 * i + 2] = sample[2];
  }
}

//------------------------------------------------------------------------------
void vtkF3DBakeAOPass::InitializeResources(vtkOpenGLRenderWindow* renWin, int width, int height)
{
  this->AOTexture->SetContext(renWin);
  if (!this->AOTexture->GetHandle())
  {
    this->AOTexture->SetFormat(GL_RED);
    this->AOTexture->SetInternalFormat(GL_R8);
    this->AOTexture->SetDataType(GL_UNSIGNED_BYTE);
    this->AOTexture->SetMinificationFilter(vtkTextureObject::Nearest);
    this->AOTexture->SetMagnificationFilter(vtkTextureObject::Nearest);
    this->AOTexture->SetWrapS(vtkTextureObject::ClampToEdge);
    this->AOTexture->SetWrapT(vtkTextureObject::ClampToEdge);
    this->AOTexture->Allocate2D(width, height, 1, VTK_UNSIGNED_CHAR);
  }
  this->AOTexture->Resize(width, height);

  if (!this->FrameBufferObject)
  {
    this->FrameBufferObject = vtkSmartPointer<vtkOpenGLFramebufferObject>::New();
    this->FrameBufferObject->SetContext(renWin);
    this->FrameBufferObject->Bind();
    this->FrameBufferObject->AddColorAttachment(0, this->AOTexture);
  }
  this->FrameBufferObject->SetContext(renWin);
}

//------------------------------------------------------------------------------
void vtkF3DBakeAOPass::Render(const vtkRenderState* s)
{
  vtkOpenGLClearErrorMacro();

  this->NumberOfRenderedProps = 0;

  vtkRenderer* r = s->GetRenderer();
  vtkOpenGLRenderWindow* renWin = vtkOpenGLRenderWindow::SafeDownCast(r->GetRenderWindow());

  const int width = this->DepthTexture->GetWidth();
  const int height = this->DepthTexture->GetHeight();

  this->InitializeResources(renWin, width, height);

  if (this->AOQuadHelper && this->ShaderBuildTime < this->GetMTime())
  {
    this->AOQuadHelper = nullptr;
  }

  if (!this->AOQuadHelper)
  {
    this->ComputeKernel();

    std::string aoShader = vtkF3DBakeAOFS;
    vtkShaderProgram::Substitute(aoShader, "//VTK::KernelSize::Decl",
      "#define KERNEL_SIZE " + std::to_string(this->KernelSize));

    this->AOQuadHelper = std::make_shared<vtkOpenGLQuadHelper>(renWin,
      vtkOpenGLRenderUtilities::GetFullScreenQuadVertexShader().c_str(), aoShader.c_str(), "");

    this->ShaderBuildTime.Modified();
  }

  vtkShaderProgram* aoProgram = this->AOQuadHelper->Program;
  if (!aoProgram || !aoProgram->GetCompiled())
  {
    vtkErrorMacro("Couldn't build the SSAO shader program.");
    return;
  }

  auto projection =
    vtkSmartPointer<vtkMatrix4x4>::Take(r->GetActiveCamera()->GetProjectionTransformMatrix(r));
  const vtkNew<vtkMatrix4x4> invProjection;
  vtkMatrix4x4::Invert(projection, invProjection);

  this->FrameBufferObject->StartNonOrtho(width, height);

  vtkF3DRenderPassUtils::SetRenderOptions(
    vtkOpenGLRenderer::SafeDownCast(r), { .Width = width, .Height = height });

  renWin->GetShaderCache()->ReadyShaderProgram(aoProgram);

  this->DepthTexture->Activate();
  this->NormalTexture->Activate();
  aoProgram->SetUniformi("texDepth", this->DepthTexture->GetTextureUnit());
  aoProgram->SetUniformi("texNormal", this->NormalTexture->GetTextureUnit());
  aoProgram->SetUniformi("texNoise", renWin->GetNoiseTextureUnit());
  aoProgram->SetUniform3fv("samples", this->KernelSize, this->Kernel.data());
  aoProgram->SetUniformf("kernelRadius", static_cast<float>(this->Radius));
  aoProgram->SetUniformf("kernelBias", static_cast<float>(this->Bias));
  aoProgram->SetUniformMatrix("matProjection", projection);
  aoProgram->SetUniformMatrix("matInvProjection", invProjection);

  this->AOQuadHelper->Render();

  this->NormalTexture->Deactivate();
  this->DepthTexture->Deactivate();
}
