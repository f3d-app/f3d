/**
 * @class   vtkF3DInteractorStyle
 * @brief   custom interactor style based on default trackball camera
 */

#ifndef vtkF3DInteractorStyle_h
#define vtkF3DInteractorStyle_h

#include <vtkCommand.h>
#include <vtkInteractorStyleTrackballCamera.h>

class vtkF3DInteractorStyle : public vtkInteractorStyleTrackballCamera
{
public:
  static vtkF3DInteractorStyle* New();
  vtkTypeMacro(vtkF3DInteractorStyle, vtkInteractorStyleTrackballCamera);

  /**
   * Interaction mode determining how mouse movements are mapped to camera actions.
   */
  enum InteractionMode
  {
    DEFAULT = 0,
    TRACKBALL = 1,
    TWO_D = 2,
    ROTATE_ONLY = 3
  };

  /**
   * Set the interaction mode.
   */
  vtkSetMacro(InteractionMode, int);

  ///@{
  /**
   * Disable default Grab/Release Focus.
   */
  void OnLeftButtonDown() override;
  void OnLeftButtonUp() override;
  void OnMiddleButtonDown() override;
  void OnMiddleButtonUp() override;
  void OnRightButtonDown() override;
  void OnRightButtonUp() override;
  ///@}

  ///@{
  /**
   * Defer mouse wheel rendering when DeferWheelRender is on.
   */
  void OnMouseWheelForward() override;
  void OnMouseWheelBackward() override;
  ///@}

  ///@{
  /**
   * Defer wheel renders to the event loop.
   */
  vtkSetMacro(DeferWheelRender, bool);
  vtkGetMacro(DeferWheelRender, bool);
  ///@}

  /**
   * Handle key presses
   */
  void OnKeyPress() override;

  /**
   * Disable base class features
   */
  void OnChar() override
  {
  }

  /**
   * Disable base class features
   */
  void OnTimer() override
  {
  }

  /**
   * Handle drop files
   */
  void OnDropFiles(vtkStringArray* files) override;

  /**
   * Overridden for turntable mode
   */
  void Rotate() override;

  ///@{
  /**
   * Overridden to support being disabled
   */
  void Spin() override;
  void Pan() override;
  void Dolly() override;
  ///@}

  /**
   * Dolly the renderer's camera to a specific point
   */
  static void DollyToPosition(double fact, int* position, vtkRenderer* renderer);

  /**
   * Overridden to rotate the skybox as well
   */
  void EnvironmentRotate() override;

  ///@{
  /**
   * Set/Get is camera movement are disabled
   */
  vtkSetMacro(CameraMovementDisabled, bool);
  vtkGetMacro(CameraMovementDisabled, bool);
  ///@}

  /**
   * Update the renderer as needed, especially
   * the camera clipping range
   */
  void UpdateRendererAfterInteraction();

  /**
   * Reimplemented to always return the first
   * renderer as this is the only one used
   * for interaction. This is needed for performance
   * reasons.
   */
  void FindPokedRenderer(int vtkNotUsed(x), int vtkNotUsed(y));

  /**
   * Reset temporary up vector to renderer's up direction to support rolled camera interaction.
   */
  void ResetTemporaryUp();

  /**
   * Set temporary up vector to support rolled camera interaction.
   */
  void SetTemporaryUp(const double* tempUp);

protected:
  /**
   * Overridden to support being disabled
   */
  void Dolly(double factor) override;

  /**
   * Decrement `TemporaryUpFactor` by `factorDelta`
   * and use it to interpolate `output` between `TemporaryUp` and `target`.
   */
  void InterpolateTemporaryUp(const double factorDelta, const double* target, double* output);

private:
  void OnMouseWheel(bool forward);

  /**
   * Temporary up vector to support rolled camera interaction
   */
  double TemporaryUp[3] = { 0, 0, 0 };

  /**
   * Interpolation state for `TemporaryUp`
   */
  double TemporaryUpFactor = 1.0;

  int InteractionMode = DEFAULT;
  bool CameraMovementDisabled = false;
  bool DeferWheelRender = false;
};

#endif
