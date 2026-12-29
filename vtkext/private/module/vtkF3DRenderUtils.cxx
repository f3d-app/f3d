#include "vtkF3DRenderUtils.h"

#include <vtkOpenGLRenderer.h>
#include <vtkOpenGLState.h>
#include <vtkRenderState.h>
#include <vtk_glad.h>

#include <cmath>

namespace vtkF3DRenderUtils
{
void ComputeRenderSize(const vtkRenderState* s, double resolutionScale, int& width, int& height)
{
  int size[2];
  s->GetWindowSize(size);
  width = size[0];
  height = size[1];

  width = static_cast<int>(std::lround(width * resolutionScale));
  height = static_cast<int>(std::lround(height * resolutionScale));
}

void SetRenderOptions(vtkRenderer* ren, const RenderOptions& options)
{
  vtkOpenGLRenderer* oglRen = vtkOpenGLRenderer::SafeDownCast(ren);
  vtkOpenGLState* ostate = oglRen->GetState();

  // Set depth test mode
  switch (options.DepthTestMode)
  {
    case DepthTest::DepthTestNone:
      ostate->vtkglDisable(GL_DEPTH_TEST);
      break;
    case DepthTest::DepthTestLEqual:
      ostate->vtkglEnable(GL_DEPTH_TEST);
      ostate->vtkglDepthFunc(GL_LEQUAL);
      break;
  }

  // Set blend mode
  switch (options.BlendMode)
  {
    case Blend::BlendNone:
      ostate->vtkglDisable(GL_BLEND);
      break;
    case Blend::BlendStraight:
      ostate->vtkglEnable(GL_BLEND);
      ostate->vtkglBlendFuncSeparate(
        GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
      break;
    case Blend::BlendPremultiplied:
      ostate->vtkglEnable(GL_BLEND);
      ostate->vtkglBlendFuncSeparate(
        GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
      break;
  }

  // Must be set before clearing
  ostate->vtkglColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
  ostate->vtkglDepthMask(options.WriteDepth ? GL_TRUE : GL_FALSE);
  ostate->vtkglViewport(0, 0, options.Width, options.Height);
  ostate->vtkglDisable(GL_SCISSOR_TEST);
  ostate->vtkglDisable(GL_STENCIL_TEST);

  unsigned int clearMask = 0;

  if (options.ClearColor.has_value())
  {
    ostate->vtkglClearColor(options.ClearColor.value()[0], options.ClearColor.value()[1],
      options.ClearColor.value()[2], options.ClearColor.value()[3]);
    clearMask |= GL_COLOR_BUFFER_BIT;
  }
  if (options.ClearDepth.has_value())
  {
    ostate->vtkglClearDepth(options.ClearDepth.value());
    clearMask |= GL_DEPTH_BUFFER_BIT;
  }

  if (clearMask != 0)
  {
    ostate->vtkglClear(clearMask);
  }
}
}
