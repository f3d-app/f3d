/**
 * @class   animation_impl
 * @brief   A concrete implementation of animation
 *
 * A concrete implementation of animation that hides the private API
 * See animation.h for the class documentation
 */

#ifndef f3d_animation_impl_h
#define f3d_animation_impl_h

#include "animation.h"
#include "window_impl.h"

#include <vtkDoubleArray.h>
#include <vtkNew.h>
#include <vtkSmartPointer.h>

#include <chrono>
#include <optional>
#include <set>

namespace f3d
{

namespace detail
{

class animation_impl : public animation
{
public:
  ///@{
  /**
   * Documented public API
   */
  animation_impl(options& options, window_impl& window);
  ~animation_impl() override;
  animation& loadTime(double timeValue) override;
  std::pair<double, double> getTimeRange() override;
  std::vector<double> getKeyFrames() override;
  unsigned int count() const override;
  std::string getName(std::optional<int> index = std::nullopt) const override;
  std::vector<std::string> getNames() const override;
  animation& toggle(Direction direction) override;
  animation& toggle() override;
  animation& reset() override;
  animation& start(Direction direction) override;
  animation& start() override;
  animation& stop() override;
  bool isPlaying() override;
  animation::Direction getDirection() override;
  animation& tick() override;
  double getDeltaTime() const override;
  animation& setDeltaTime(double deltaTime) override;
  std::optional<double> getCurrentTime() const override;
  ///@}

  /**
   * Implementation only API
   * Set the interactor to use in the animation_manager, should be set before initializing if any
   */
  void SetInteractor(interactor_impl* interactor);

  /**
   * Implementation only API
   * Set the importer to use in the animation_manager, must be set before initializing
   */
  void SetImporter(vtkF3DMetaImporter* importer);

  /**
   * Implementation only API
   * Initialize the animation, required before playing the animation.
   * Can be used to reset animation to the initial state.
   * Importer must be set before use.
   * Interactor should be set before use if any.
   * Also start the animation when using autoplay option
   */
  void Initialize();

  /**
   * Implementation only API
   * Uninitialize the animation to a no-animation state.
   */
  void Uninitialize();

  /**
   * Implementation only API
   * Cycle onto and play the next available animation
   * This modifies the scene.animation.index option
   */
  void CycleAnimation();

  /**
   * Implementation only API
   * Load animation at provided time value
   */
  bool LoadAtTime(double timeValue);

  /**
   * Implementation only API
   * Compute the time corresponding to provided frame
   * based on DeltaTime and speed factor.
   */
  void LoadFrame(int frame);

  /**
   * Implementation only API
   * Recover the time associated with provided keyFrame, then load it
   * Loads the last key frame if the provided key frame is above max.
   */
  void LoadKeyFrame(unsigned int keyFrame);

  /**
   * Implementation only API
   * Load animation at provided frame value
   * based on current delta time and speed factor.
   * Forces the resulting value in range [0, maxFrame].
   * When relative, starts from current frame.
   */
  void JumpToFrame(int frame, bool relative);

  /**
   * Implementation only API
   * Load animation at provided key frame value if any.
   * Forces the resulting value in range [0, maxKeyFrame].
   * When relative, starts from the closest lower key frame.
   */
  void JumpToKeyFrame(int keyFrame, bool relative);

  /**
   * Implementation only API
   * Helper to compute the number of frames based on DeltaTime and speed factpr
   */
  unsigned int GetNumberOfFrames() const;

private:
  /**
   * Prepare time range and internal members for animation indices from options
   * Return early if already prepared for the current subset of animation in the options
   */
  void PrepareForAnimationIndices();

  /**
   * Push the current animation's time range and name to the UI actor.
   */
  void PushAnimationProgress();

private:
  class internals;
  std::unique_ptr<internals> Internals;
};
}
}

#endif
