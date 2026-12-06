#include "vtkF3DDepthPrePass.h"

#include "vtkF3DRenderUtils.h"
#include "vtkF3DSkinningMorphingPass.h"

#include <vtkActor.h>
#include <vtkCameraPass.h>
#include <vtkMapper.h>
#include <vtkObjectFactory.h>
#include <vtkOpaquePass.h>
#include <vtkOpenGLError.h>
#include <vtkOpenGLFramebufferObject.h>
#include <vtkOpenGLRenderWindow.h>
#include <vtkOpenGLState.h>
#include <vtkPointGaussianMapper.h>
#include <vtkRenderState.h>
#include <vtkRenderer.h>
#include <vtkShaderProgram.h>
#include <vtkTextureObject.h>

vtkStandardNewMacro(vtkF3DDepthPrePass);

//------------------------------------------------------------------------------
vtkF3DDepthPrePass::vtkF3DDepthPrePass()
{
  this->NormalTexture = vtkSmartPointer<vtkTextureObject>::New();
  this->DepthTexture = vtkSmartPointer<vtkTextureObject>::New();
  this->FrameBufferObject = vtkSmartPointer<vtkOpenGLFramebufferObject>::New();

  // render opaque props only with skinning and morphing support
  const vtkNew<vtkOpaquePass> opaqueP;
  const vtkNew<vtkF3DSkinningMorphingPass> skinningMorphingP;
  skinningMorphingP->SetDelegatePass(opaqueP);

  this->DelegatePass = skinningMorphingP;
}

//------------------------------------------------------------------------------
vtkF3DDepthPrePass::~vtkF3DDepthPrePass() = default;

//------------------------------------------------------------------------------
void vtkF3DDepthPrePass::InitializeResources(vtkOpenGLRenderWindow* renWin, int width, int height)
{
  this->NormalTexture->SetContext(renWin);
  if (!this->NormalTexture->GetHandle())
  {
    this->NormalTexture->SetFormat(GL_RG);
    this->NormalTexture->SetInternalFormat(GL_RG8);
    this->NormalTexture->SetDataType(GL_UNSIGNED_BYTE);
    this->NormalTexture->SetMinificationFilter(vtkTextureObject::Nearest);
    this->NormalTexture->SetMagnificationFilter(vtkTextureObject::Nearest);
    this->NormalTexture->SetWrapS(vtkTextureObject::ClampToEdge);
    this->NormalTexture->SetWrapT(vtkTextureObject::ClampToEdge);
    this->NormalTexture->Allocate2D(width, height, 2, VTK_UNSIGNED_CHAR);
  }
  this->NormalTexture->Resize(width, height);

  this->DepthTexture->SetContext(renWin);
  if (!this->DepthTexture->GetHandle())
  {
#ifdef F3D_USE_GLES
    this->DepthTexture->AllocateDepth(width, height, vtkTextureObject::Fixed24);
#else
    this->DepthTexture->AllocateDepth(width, height, vtkTextureObject::Fixed32);
#endif
    this->DepthTexture->SetWrapS(vtkTextureObject::ClampToEdge);
    this->DepthTexture->SetWrapT(vtkTextureObject::ClampToEdge);
  }
  this->DepthTexture->Resize(width, height);

  this->FrameBufferObject->SetContext(renWin);
  this->FrameBufferObject->Bind();
  this->FrameBufferObject->AddColorAttachment(0, this->NormalTexture);
  this->FrameBufferObject->AddDepthAttachment(this->DepthTexture);
}

//------------------------------------------------------------------------------
void vtkF3DDepthPrePass::Render(const vtkRenderState* s)
{
  vtkOpenGLClearErrorMacro();

  this->NumberOfRenderedProps = 0;

  vtkRenderer* r = s->GetRenderer();
  vtkOpenGLRenderWindow* renWin = vtkOpenGLRenderWindow::SafeDownCast(r->GetRenderWindow());

  int width = 0;
  int height = 0;
  vtkF3DRenderUtils::ComputeRenderSize(s, this->ResolutionScale, width, height);

  this->InitializeResources(renWin, width, height);

  this->FrameBufferObject->StartNonOrtho(width, height);

  vtkF3DRenderUtils::SetRenderOptions(r,
    { .Width = width,
      .Height = height,
      .DepthTestMode = vtkF3DRenderUtils::DepthTest::DepthTestLEqual,
      .BlendMode = vtkF3DRenderUtils::Blend::BlendStraight,
      .ClearColor = std::array<float, 4>{ 0.0f, 0.0f, 0.0f, 0.0f },
      .ClearDepth = 1.f,
      .WriteDepth = true });

  this->PreRender(s);
  this->DelegatePass->Render(s);
  this->PostRender(s);

  this->NumberOfRenderedProps = this->DelegatePass->GetNumberOfRenderedProps();
}

//------------------------------------------------------------------------------
bool vtkF3DDepthPrePass::PreReplaceShaderValues(
  std::string&, std::string&, std::string& fragmentShader, vtkAbstractMapper*, vtkProp*)
{
  vtkShaderProgram::Substitute(
    fragmentShader, "//VTK::Light::Dec", "//VTK::OctahedralEncode::Dec", false);
  vtkShaderProgram::Substitute(
    fragmentShader, "//VTK::Light::Impl", "//VTK::OctahedralEncode::Impl", false);
  vtkShaderProgram::Substitute(fragmentShader, "//VTK::Edges::Dec", "", false);
  vtkShaderProgram::Substitute(fragmentShader, "//VTK::Edges::Impl", "", false);
  return true;
}

//------------------------------------------------------------------------------
bool vtkF3DDepthPrePass::PostReplaceShaderValues(
  std::string&, std::string&, std::string& fragmentShader, vtkAbstractMapper*, vtkProp*)
{
  constexpr std::string_view OCTAHEDRAL_ENCODE = R"#(
vec2 octahedralEncode(vec3 n)
{
  n /= (abs(n.x) + abs(n.y) + abs(n.z));
  vec2 e = n.xy;
  if (n.z < 0.0)
  {
    e = (1.0 - abs(e.yx)) * vec2(n.x >= 0.0 ? 1.0 : -1.0, n.y >= 0.0 ? 1.0 : -1.0);
  }
  return e * 0.5 + 0.5;
}
)#";

  vtkShaderProgram::Substitute(
    fragmentShader, "//VTK::OctahedralEncode::Dec", OCTAHEDRAL_ENCODE.data(), false);

  // check if normal is available in the fragment shader
  const bool hasNormal = fragmentShader.find("vec3 normalVCVSOutput") != std::string::npos;
  const std::string normal = hasNormal ? "normalize(normalVCVSOutput)" : "vec3(0.0, 0.0, 1.0)";

  vtkShaderProgram::Substitute(fragmentShader, "//VTK::OctahedralEncode::Impl",
    "gl_FragData[0] = vec4(octahedralEncode(" + normal + "), 0.0, opacity);", false);

  return true;
}

//------------------------------------------------------------------------------
void vtkF3DDepthPrePass::ReleaseGraphicsResources(vtkWindow* w)
{
  this->Superclass::ReleaseGraphicsResources(w);

  if (this->FrameBufferObject)
  {
    this->FrameBufferObject->ReleaseGraphicsResources(w);
  }
  if (this->NormalTexture)
  {
    this->NormalTexture->ReleaseGraphicsResources(w);
  }
  if (this->DepthTexture)
  {
    this->DepthTexture->ReleaseGraphicsResources(w);
  }
}
