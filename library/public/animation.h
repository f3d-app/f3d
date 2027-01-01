#ifndef f3d_animation_h
#define f3d_animation_h

#include "export.h"
#include "options.h"
#include "window.h"

namespace f3d
{
/**
 * @class   animation
 * @brief   abstract to handle animation control in the libf3d
 *
 * A class to control everything related to animation
 * in the libf3d. It recovers information from the currently loaded
 * files in the scene.
 */
class F3D_EXPORT animation
{
public:
  /**
   * Load files in the scene at provided time value if they contain any animation
   * Providing a time value outside of the current animation time range will clamp
   * to the closest value in the range.
   * Does not do anything if there is no animations.
   */
  virtual animation& loadTime(double timeValue) = 0;

  /**
   * Compute the time corresponding to provided frame
   * based on DeltaTime and speed factor and load it.
   */
  virtual animation& loadFrame(unsigned int frame) = 0;

  /**
   * Recover the time associated with provided keyFrame, then load it
   * Loads the last key frame if the provided key frame is above max.
   */
  virtual animation& loadKeyFrame(unsigned int keyFrame) = 0;

  /**
   * Get animation time range of currently added files in the scene.
   * Returns [0, 0] if there is no animations.
   */
  [[nodiscard]] virtual std::pair<double, double> getTimeRange() = 0;

  /**
   * Get animation key frame's time of currently added files.
   * Can be used in loadTime to request a specific key frame.
   * Returns empty vector if there is no animations.
   */
  [[nodiscard]] virtual std::vector<double> getKeyFrames() = 0;

  /**
   * Return the number of animations available in the currently loaded files.
   */
  [[nodiscard]] virtual unsigned int count() const = 0;

  /**
   * Return the animation name of a given animation index, if any.
   *
   * Specific animation (0..count): Returns the name of the animation at that index, or
   * or current animation name if no index is provided.
   *   - Returns the name of the current animation
   *   - Returns "Multi animations" if more than one animation is current
   *   - Returns "All animations" if all animations are current
   *   - Returns "No animations" if no animations are current
   * Fallback: Returns "No animation" for out-of-bounds requests.
   */
  [[nodiscard]] virtual std::string getName(std::optional<int> index = std::nullopt) const = 0;

  /**
   * Return all of the animation names, if any.
   * Returns a vector of length 0 if none.
   */
  [[nodiscard]] virtual std::vector<std::string> getNames() const = 0;

  /**
   * Enumeration of animation direction.
   * Deprecated, do not use.
   * TODO: How to properly deprecate ?
   */
  enum class Direction : std::uint8_t
  {
    FORWARD,
    BACKWARD
  };

  /**
   * Set the animation direction in the provided direction then
   * toggle (start if stopped or stop is started) the animation.
   * Deprecated, do not use.
   */
  F3D_DEPRECATED virtual animation& toggle(Direction direction) = 0;

  /**
   * toggle (start if stopped or stop is started) the animation.
   */
  virtual animation& toggle() = 0;

  /**
   * Set the animation direction in the provided direction then
   * start the animation if not already started.
   * Deprecated, do not use.
   */
  F3D_DEPRECATED virtual animation& start(Direction direction) = 0;

  /**
   * start the animation if not already started.
   */
  virtual animation& start() = 0;

  /**
   * Stop the animation if playing.
   */
  virtual animation& stop() = 0;

  /**
   * Reset the animation to original state, as it was before starting it.
   * Note that this does not trigger a render.
   */
  virtual animation& reset() = 0;

  /**
   * Advance the animation by the current deltaTime if the animation is playing
   */
  virtual animation& tick() = 0;

  /**
   * Return if the animation is currently playing or not
   */
  [[nodiscard]] virtual bool isPlaying() = 0;

  /**
   * Return Direction::BACKWARD if the scene.animation.mode is "backward"
   * else return Direction::FORWARD
   * Deprecated, do not use
   */
  [[nodiscard]] F3D_DEPRECATED virtual animation::Direction getDirection() = 0;

  /**
   * Get the current deltaTime used when advancing the animation or loading a frame
   * 0 by default.
   */
  [[nodiscard]] virtual double getDeltaTime() const = 0;

  /**
   * Set the deltaTime to use when advancing the animation or loading a frame
   * Note the interactor::start(deltaTime) and interactor::triggerEventLoop(deltaTime) also set this
   */
  virtual animation& setDeltaTime(double deltaTime) = 0;

  /**
   * Return the current animation time in seconds, if any
   */
  [[nodiscard]] virtual std::optional<double> getCurrentTime() const = 0;


  /**
   * Compute the number of frames based on DeltaTime and speed factor and returns it
   */
  [[nodiscard]] virtual unsigned int getNumberOfFrames() = 0;

protected:
  //! @cond
  animation() = default;
  virtual ~animation() = default;
  animation(const animation& opt) = delete;
  animation(animation&& opt) = delete;
  animation& operator=(const animation& opt) = delete;
  animation& operator=(animation&& opt) = delete;
  //! @endcond
};
}

#endif
