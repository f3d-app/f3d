#ifndef F3D_WINDOW_C_API_H
#define F3D_WINDOW_C_API_H

#include "camera_c_api.h"
#include "export.h"
#include "image_c_api.h"
#include "types_c_api.h"
#include "video_c_api.h"

#ifdef __cplusplus
extern "C"
{
#endif

  /**
   * @brief Opaque handle to an f3d::window object.
   */
  typedef struct f3d_window_t f3d_window_t;

  /**
   * @brief Enumeration of supported window types.
   */
  typedef enum f3d_window_type_t
  {
    F3D_WINDOW_NONE,
    F3D_WINDOW_EXTERNAL,
    F3D_WINDOW_GLX,
    F3D_WINDOW_WGL,
    F3D_WINDOW_COCOA,
    F3D_WINDOW_EGL,
    F3D_WINDOW_OSMESA,
    F3D_WINDOW_WASM,
    F3D_WINDOW_UNKNOWN
  } f3d_window_type_t;

  /**
   * @brief Get the type of the window.
   *
   * @param window Window handle.
   * @return The window type.
   */
  F3D_EXPORT f3d_window_type_t f3d_window_get_type(f3d_window_t* window);

  /**
   * @brief Check if the window is offscreen.
   *
   * @param window Window handle.
   * @return 1 if offscreen, 0 otherwise.
   */
  F3D_EXPORT int f3d_window_is_offscreen(f3d_window_t* window);

  /**
   * @brief Get the camera provided by the window.
   *
   * @param window Window handle.
   * @return Camera handle.
   */
  F3D_EXPORT f3d_camera_t* f3d_window_get_camera(f3d_window_t* window);

  /**
   * @brief Perform a render of the window to the screen.
   *
   * All dynamic options are updated if needed.
   *
   * @param window Window handle.
   * @return 1 on success, 0 on failure.
   */
  F3D_EXPORT int f3d_window_render(f3d_window_t* window);

  /**
   * @brief Perform a render of the window to the screen and save the result in an image.
   *
   * The image is of ChannelType BYTE and 3 or 4 components (RGB or RGBA).
   * Set no_background to non-zero to have a transparent background.
   * The caller must free the returned image with f3d_image_destroy().
   *
   * @param window Window handle.
   * @param no_background If non-zero, renders with a transparent background.
   * @return Image handle containing the rendered result, or NULL on failure.
   */
  F3D_EXPORT f3d_image_t* f3d_window_render_to_image(f3d_window_t* window, int no_background);

  /**
   * @brief Set the size of the window.
   *
   * @param window Window handle.
   * @param width Window width in pixels.
   * @param height Window height in pixels.
   */
  F3D_EXPORT void f3d_window_set_size(f3d_window_t* window, int width, int height);

  /**
   * @brief Get the size of the window.
   *
   * If provided window is NULL, do nothing.
   * If provided width or height is NULL, the corresponding size is not written.
   *
   * @param window Window handle.
   * @param width Output pointer receiving the window width in pixels.
   * @param height Output pointer receiving the window height in pixels.
   */
  F3D_EXPORT void f3d_window_get_size(const f3d_window_t* window, int* width, int* height);

  /**
   * @brief Get the width of the window.
   *
   * @param window Window handle.
   * @return Window width in pixels.
   */
  F3D_EXPORT int f3d_window_get_width(const f3d_window_t* window);

  /**
   * @brief Get the height of the window.
   *
   * @param window Window handle.
   * @return Window height in pixels.
   */
  F3D_EXPORT int f3d_window_get_height(const f3d_window_t* window);

  /**
   * @brief Set the position of the window.
   *
   * @param window Window handle.
   * @param x X position in pixels.
   * @param y Y position in pixels.
   */
  F3D_EXPORT void f3d_window_set_position(f3d_window_t* window, int x, int y);

  /**
   * @brief Get the position of the window.
   *
   * If provided window is NULL, do nothing.
   * If provided x or y is NULL, the corresponding position is not written.
   *
   * @param window Window handle.
   * @param x Output pointer receiving the x position in pixels.
   * @param y Output pointer receiving the y position in pixels.
   */
  F3D_EXPORT void f3d_window_get_position(const f3d_window_t* window, int* x, int* y);

  /**
   * @brief Get the position of the left border of the window.
   *
   * @param window Window handle.
   * @return Left border position in pixels.
   */
  F3D_EXPORT int f3d_window_get_left(const f3d_window_t* window);

  /**
   * @brief Get the position of the top border of the window.
   *
   * @param window Window handle.
   * @return Top border position in pixels.
   */
  F3D_EXPORT int f3d_window_get_top(const f3d_window_t* window);

  /**
   * @brief Set the icon to be shown by a window manager.
   *
   * @param window Window handle.
   * @param icon Icon data as unsigned char array.
   * @param icon_size Size of icon data in bytes.
   */
  F3D_EXPORT void f3d_window_set_icon(
    f3d_window_t* window, const unsigned char* icon, size_t icon_size);

  /**
   * @brief Set the window name to be shown by a window manager.
   *
   * @param window Window handle.
   * @param window_name Window name string.
   */
  F3D_EXPORT void f3d_window_set_window_name(f3d_window_t* window, const char* window_name);

  /**
   * @brief Convert a point in display coordinate to world coordinate.
   *
   * @param window Window handle.
   * @param display_point Display coordinate point [x, y, z].
   * @param world_point Output world coordinate point [x, y, z].
   */
  F3D_EXPORT void f3d_window_get_world_from_display(
    const f3d_window_t* window, const f3d_point3_t display_point, f3d_point3_t world_point);

  /**
   * @brief Convert a point in world coordinate to display coordinate.
   *
   * @param window Window handle.
   * @param world_point World coordinate point [x, y, z].
   * @param display_point Output display coordinate point [x, y, z].
   */
  F3D_EXPORT void f3d_window_get_display_from_world(
    const f3d_window_t* window, const f3d_point3_t world_point, f3d_point3_t display_point);

  /**
   * @brief Get the DPI scale value of the window.
   *
   * Returns 1.0 on platforms where DPI scaling is not supported.
   *
   * @return DPI scale.
   */
  F3D_EXPORT double f3d_window_get_dpi_scale(f3d_window_t* window);

  /**
   * @brief Get the current video frame of the window.
   *
   * If the provided window is NULL, returns NULL.
   * The returned frame must be deleted with f3d_video_frame_destroy().
   *
   * @param window Window handle.
   * @return Video frame handle, or NULL on failure.
   */
  F3D_EXPORT f3d_video_frame_t* f3d_window_get_video_frame(f3d_window_t* window);

  /**
   * @brief Enable or disable the use of HDRI cache for the window.
   *
   * @param window Window handle.
   * @param use_hdri_cache non-zero to enable HDRI cache
   */
  F3D_EXPORT void f3d_window_set_use_hdri_cache(f3d_window_t* window, int use_hdri_cache);

  /**
   * @brief Set the values of the custom uniforms declared by the final shader.
   *
   * Each value is an array of 1 to 4 floats, setting a float, vec2, vec3 or vec4 uniform
   * respectively. Replaces any previously set uniforms.
   *
   * @param window Window handle.
   * @param names Array of uniform names.
   * @param values Array of uniform values, each being an array of floats.
   * @param sizes Array of the number of floats of each value.
   * @param count Number of uniforms.
   */
  F3D_EXPORT void f3d_window_set_shader_uniforms(f3d_window_t* window, const char** names,
    const float** values, const size_t* sizes, size_t count);

#ifdef __cplusplus
}
#endif

#endif // F3D_WINDOW_C_API_H
