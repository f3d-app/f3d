/**
 * Utilities shared by the render passes of F3D.
 */

#ifndef vtkF3DRenderUtils_h
#define vtkF3DRenderUtils_h

#include <array>
#include <optional>

class vtkRenderer;
class vtkRenderState;

namespace vtkF3DRenderUtils
{
/**
 * Compute the size of the framebuffers of a render pass, which is the size of the renderer,
 * scaled by the resolution scale used for supersampling.
 */
void ComputeRenderSize(const vtkRenderState* s, double resolutionScale, int& width, int& height);

/**
 * Depth test modes for render passes.
 * TODO: reverse-z will be implemented later
 * https://github.com/f3d-app/f3d/issues/2986
 */
enum class DepthTest : unsigned char
{
  DepthTestNone,
  DepthTestLEqual
};

/**
 * Blend modes for render passes.
 * Define the fragment output blending behavior.
 * The resulting surface is always premultiplied alpha.
 */
enum class Blend : unsigned char
{
  BlendNone,
  BlendStraight,
  BlendPremultiplied
};

/**
 * Options for configuring the rendering state in a render pass.
 */
struct RenderOptions
{
  int Width = -1;
  int Height = -1;
  DepthTest DepthTestMode = DepthTest::DepthTestNone;
  Blend BlendMode = Blend::BlendNone;
  std::optional<std::array<float, 4>> ClearColor = std::nullopt;
  std::optional<float> ClearDepth = std::nullopt;
  bool WriteDepth = false;
};

/**
 * Set the rendering options for the given OpenGL renderer.
 */
void SetRenderOptions(vtkRenderer* ren, const RenderOptions& options);

}

#endif
