package app.f3d.F3D;

import java.util.Map;

public class Window {

    public enum Type {
        NONE,
        EXTERNAL,
        GLX,
        WGL,
        COCOA,
        EGL,
        OSMESA,
        WASM,
        UNKNOWN
    }

    Window(long nativeAddress) {
        mNativeAddress = nativeAddress;
        mCamera = new Camera(nativeAddress);
    }

    /**
     * Get the type of the window.
     *
     * @return window type
     */
    public native Type getType();

    /**
     * Check if the window is offscreen.
     *
     * @return true if offscreen, false otherwise
     */
    public native boolean isOffscreen();

    /**
     * Get the camera provided by the window.
     *
     * @return camera instance
     */
    public Camera getCamera() {
        return mCamera;
    }

    /**
     * Perform a render of the window to the screen.
     * All dynamic options are updated if needed.
     *
     * @return true on success, false otherwise
     */
    public native boolean render();

    /**
     * Perform a render of the window to the screen and save the result in an image.
     * Set noBackground to true to have a transparent background.
     *
     * @param noBackground if true, background will be transparent
     * @return resulting image
     */
    public native Image renderToImage(boolean noBackground);

    /**
     * Perform a render of the window to the screen and save the result in an image.
     *
     * @return resulting image
     */
    public Image renderToImage() {
        return renderToImage(false);
    }

    /**
     * Get the current video frame of the window.
     *
     * @return video frame
     */
    public native VideoFrame getVideoFrame();

    /**
     * Set the size of the window.
     *
     * @param width window width
     * @param height window height
     * @return this window for method chaining
     */
    public native Window setSize(int width, int height);

    /**
     * Get the size of the window as an array {width, height}.
     *
     * @return window size as {width, height}
     */
    public native int[] getSize();

    /**
     * Get the width of the window.
     *
     * @return window width
     */
    public native int getWidth();

    /**
     * Get the height of the window.
     *
     * @return window height
     */
    public native int getHeight();

    /**
     * Set the position of the window.
     *
     * @param x x position
     * @param y y position
     * @return this window for method chaining
     */
    public native Window setPosition(int x, int y);

    /**
     * Get the position of the window as an array {x, y}.
     *
     * @return window position as {x, y}
     */
    public native int[] getPosition();

    /**
     * Get the position of the left border of the window.
     *
     * @return window left border position
     */
    public native int getLeft();

    /**
     * Get the position of the top border of the window.
     *
     * @return window top border position
     */
    public native int getTop();

    /**
     * Set the icon to be shown by a window manager.
     *
     * @param icon icon data as byte array
     * @return this window for method chaining
     */
    public native Window setIcon(byte[] icon);

    /**
     * Set the window name to be shown by a window manager.
     *
     * @param windowName window name
     * @return this window for method chaining
     */
    public native Window setWindowName(String windowName);

    /**
     * Convert a point in display coordinate to world coordinate.
     *
     * @param displayPoint array of 3 doubles [x, y, z] in display coordinates
     * @return array of 3 doubles [x, y, z] in world coordinates
     */
    public native double[] getWorldFromDisplay(double[] displayPoint);

    /**
     * Convert a point in world coordinate to display coordinate.
     *
     * @param worldPoint array of 3 doubles [x, y, z] in world coordinates
     * @return array of 3 doubles [x, y, z] in display coordinates
     */
    public native double[] getDisplayFromWorld(double[] worldPoint);

    /**
    * Get the DPI scale value of the window.
    * Returns 1.0 on platforms where DPI scaling is not supported.
    * 
    * @return DPI scale.
    */
    public native double getDPIScale();

    /**
     * Enable or disable the use of HDRI cache for the window.
     *
     * @param useHDRICache true to enable HDRI cache, false to disable
     * @return this window for method chaining
     */
    public native Window setUseHDRICache(boolean useHDRICache);

    /**
     * Set the values of the custom uniforms declared by the final shader.
     * Each value is an array of 1 to 4 floats, setting a float, vec2, vec3 or vec4
     * uniform respectively. Replaces any previously set uniforms.
     *
     * @param uniforms map of uniform name to value
     * @return this window for method chaining
     */
    public Window setShaderUniforms(Map<String, float[]> uniforms) {
        String[] names = uniforms.keySet().toArray(new String[0]);
        float[][] values = new float[names.length][];
        for (int i = 0; i < names.length; i++) {
            values[i] = uniforms.get(names[i]);
        }
        return setShaderUniformsNative(names, values);
    }

    private native Window setShaderUniformsNative(String[] names, float[][] values);

    private long mNativeAddress;
    private Camera mCamera;
}
