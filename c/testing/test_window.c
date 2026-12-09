#include <engine_c_api.h>
#include <image_c_api.h>
#include <window_c_api.h>

#include <stdio.h>

int test_window()
{
  f3d_engine_t* engine = f3d_engine_create(1);
  if (!engine)
  {
    puts("[ERROR] Failed to create engine");
    return 1;
  }

  f3d_window_t* window = f3d_engine_get_window(engine);
  if (!window)
  {
    puts("[ERROR] Failed to get window");
    f3d_engine_destroy(engine);
    return 1;
  }

  f3d_window_set_use_hdri_cache(window, 1);

  const char* uniform_names[] = { "thickness", "outlineColor" };
  const float thickness[] = { 2.f };
  const float outline_color[] = { 0.f, 1.f, 0.f };
  const float* uniform_values[] = { thickness, outline_color };
  const size_t uniform_sizes[] = { 1, 3 };
  f3d_window_set_shader_uniforms(window, uniform_names, uniform_values, uniform_sizes, 2);
  f3d_window_set_shader_uniforms(window, NULL, NULL, NULL, 0);

  double dpi_scale = f3d_window_get_dpi_scale(window);
  if (dpi_scale < 1.0)
  {
    puts("[ERROR] DPI scale value unexpected");
    f3d_engine_destroy(engine);
    return 1;
  }

  f3d_window_type_t type = f3d_window_get_type(window);
  (void)type;

  int offscreen = f3d_window_is_offscreen(window);
  (void)offscreen;

  f3d_camera_t* camera = f3d_window_get_camera(window);
  (void)camera;

  f3d_window_render(window);

  f3d_image_t* img = f3d_window_render_to_image(window, 0);
  if (img)
  {
    f3d_image_destroy(img);
  }

  f3d_window_set_size(window, 800, 600);
  int width = f3d_window_get_width(window);
  int height = f3d_window_get_height(window);

  int sizeWidth = 0;
  int sizeHeight = 0;
  f3d_window_get_size(window, &sizeWidth, &sizeHeight);
  if (sizeWidth != width || sizeHeight != height)
  {
    puts("[ERROR] Window size does not match the window width/height");
    f3d_engine_destroy(engine);
    return 1;
  }

  f3d_window_set_position(window, 100, 100);
  f3d_window_render(window);
  // The window position depends on a window manager and is (0, 0) in headless CI, so only exercise
  // the binding and check the getter is stable rather than asserting a specific value.
  int posX = 0;
  int posY = 0;
  int posX2 = 0;
  int posY2 = 0;
  f3d_window_get_position(window, &posX, &posY);
  f3d_window_get_position(window, &posX2, &posY2);
  if (posX != posX2 || posY != posY2)
  {
    puts("[ERROR] Window position is not stable");
    f3d_engine_destroy(engine);
    return 1;
  }

  if (f3d_window_get_left(window) != posX || f3d_window_get_top(window) != posY)
  {
    puts("[ERROR] Window left/top do not match the window position");
    f3d_engine_destroy(engine);
    return 1;
  }

  unsigned char icon_data[] = { 0xFF, 0xFF, 0xFF, 0xFF };
  f3d_window_set_icon(window, icon_data, sizeof(icon_data));

  f3d_window_set_window_name(window, "Test Window");

  f3d_point3_t display_point = { 400.0, 300.0, 0.0 };
  f3d_point3_t world_point;
  f3d_window_get_world_from_display(window, display_point, world_point);

  f3d_point3_t test_world = { 0.0, 0.0, 0.0 };
  f3d_point3_t display_out;
  f3d_window_get_display_from_world(window, test_world, display_out);

  f3d_engine_destroy(engine);
  return 0;
}
