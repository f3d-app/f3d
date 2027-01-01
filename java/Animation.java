package app.f3d.F3D;

import java.util.List;

public class Animation {

    public Animation(long nativeAddress) {
        mNativeAddress = nativeAddress;
    }

    public enum Direction {
        FORWARD,
        BACKWARD
    }

    /**
     * Load files in the scene at provided time value if they contain any animation.
     *
     * @param timeValue time value to load
     * @return this animation for method chaining
     */
    public native Animation loadTime(double timeValue);

    /**
     * Get animation time range of files currently in the scene.
     *
     * @return array of 2 doubles [min_time, max_time]
     */
    public native double[] getTimeRange();

    /**
     * Get animation key frame's time of files currently in the scene.
     *
     * @return list of double
     */
    public native double[] getKeyFrames();

    /**
     * Return the number of animations available in the files currently in the scene.
     *
     * @return number of available animations
     */
    public native int count();

    /**
     * Get the current animation name, if any.
     *
     * @return animation names or string error
     */
    public native String getCurrentName();

    /**
     * Get the animation name of a given animation index, if any.
     *
     * @param index animation index
     * @return animation name or string error
     */
    public native String getName(int index);

    /**
     * Get all of the animation names, if any.
     *
     * @return list of animation names
     */
    public native List<String> getNames();

    /**
     * toggle animation.
     *
     * @return this animation for method chaining
     */
    public native Animation toggle();

    /**
     * start animation.
     *
     * @return this animation for method chaining
     */
    public native Animation start();

    /**
     * Stop animation.
     *
     * @return this animation for method chaining
     */
    public native Animation stop();

    /**
     * reset animation.
     *
     * @return this animation for method chaining
     */
    public native Animation reset();

    /**
     * Check if animation is playing.
     *
     * @return true if playing, false otherwise
     */
    public native boolean isPlaying();

    /**
     * Get the animation delta time.
     *
     * @return animation delta time
     */
    public native double getDeltaTime();

    /**
     * Set the animation delta time.
     *
     * @param deltaTime delta time value to set
     * @return this animation for method chaining
     */
    public native Animation setDeltaTime(double deltaTime);

    /**
     * Tick animation once.
     *
     * @return this animation for method chaining
     */
    public native Animation tick();

    /**
     * Get the animation current time.
     *
     * @return animation current time or 0.0 if animation is not started
     */
    public native double getCurrentTime();

    /**
     * Toggle animation state.
     *
     * @deprecated use toggle() instead.
     * @param direction animation direction
     * @return this animation for method chaining
     */
    @Deprecated
    public native Animation toggle(Direction direction);

    /**
     * Start animation.
     *
     * @deprecated use start() instead.
     * @param direction animation direction
     * @return this animation for method chaining
     */
    @Deprecated
    public native Animation start(Direction direction);

    /**
     * Get the current animation direction.
     *
     * @deprecated use scene.animation.mode instead
     * @return animation direction
     */
    @Deprecated
    public native Direction getDirection();

    private long mNativeAddress;
}
