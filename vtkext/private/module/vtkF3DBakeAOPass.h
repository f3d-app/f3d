/**
 * @class   vtkF3DBakeAOPass
 * @brief   Render pass baking the screen space ambient occlusion from the depth pre-pass buffers.
 *
 * vtkF3DBakeAOPass computes the screen space ambient occlusion (SSAO) from the depth texture and
 * the octahedrally encoded view space normal texture written by vtkF3DDepthPrePass.
 * It is meant to be consumed by vtkF3DModulateSSAOPass.
 *
 * Adapted from VTK vtkSSAOPass
 * Copyright (c) Ken Martin, Will Schroeder, Bill Lorensen
 * BSD-3-Clause
 *
 * @sa
 * vtkF3DDepthPrePass vtkF3DModulateSSAOPass
 */

#ifndef vtkF3DBakeAOPass_h
#define vtkF3DBakeAOPass_h

#include <vtkRenderPass.h>
#include <vtkSmartPointer.h>
#include <vtkTimeStamp.h>

#include <memory>
#include <vector>

class vtkOpenGLFramebufferObject;
class vtkOpenGLQuadHelper;
class vtkOpenGLRenderWindow;
class vtkTextureObject;

class vtkF3DBakeAOPass : public vtkRenderPass
{
public:
  static vtkF3DBakeAOPass* New();
  vtkTypeMacro(vtkF3DBakeAOPass, vtkRenderPass);

  /**
   * Render the ambient occlusion texture.
   */
  void Render(const vtkRenderState* s) override;

  /**
   * Release resources.
   */
  void ReleaseGraphicsResources(vtkWindow* w) override;

  /**
   * Set the depth texture, as written by vtkF3DDepthPrePass.
   */
  vtkSetMacro(DepthTexture, vtkTextureObject*);

  /**
   * Set the octahedrally encoded view space normals, as written by vtkF3DDepthPrePass.
   */
  vtkSetMacro(NormalTexture, vtkTextureObject*);

  /**
   * Get the resulting AO texture.
   */
  vtkGetMacro(AOTexture, vtkTextureObject*);

  /**
   * Set/Get the radius of the sampling hemisphere, in world units.
   * Default is 0.5.
   */
  vtkSetMacro(Radius, double);

  /**
   * Set/Get the bias used when comparing the depth of the samples, in world units.
   * Default is 0.01.
   */
  vtkSetMacro(Bias, double);

  /**
   * Set/Get the number of samples per pixel.
   * Default is 64.
   */
  vtkSetClampMacro(KernelSize, unsigned int, 1, 128);

  /**
   * Set the offset added to the noise rotation, used for temporal denoising
   * when TAA is used.
   */
  vtkSetMacro(NoiseOffset, float);

  vtkF3DBakeAOPass(const vtkF3DBakeAOPass&) = delete;
  void operator=(const vtkF3DBakeAOPass&) = delete;

private:
  vtkF3DBakeAOPass();
  ~vtkF3DBakeAOPass() override;

  void InitializeResources(vtkOpenGLRenderWindow* renWin, int width, int height);
  void ComputeKernel();

  // the input textures are owned by the depth pre-pass
  vtkTextureObject* DepthTexture = nullptr;
  vtkTextureObject* NormalTexture = nullptr;

  vtkNew<vtkTextureObject> AOTexture;
  vtkSmartPointer<vtkOpenGLFramebufferObject> FrameBufferObject;

  std::shared_ptr<vtkOpenGLQuadHelper> AOQuadHelper;

  std::vector<float> Kernel;
  unsigned int KernelSize = 64;
  double Radius = 0.5;
  double Bias = 0.01;
  float NoiseOffset = 0.f;
};

#endif
