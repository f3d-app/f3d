#include <engine_c_api.h>
#include <image_c_api.h>
#include <window_c_api.h>

#include <stdio.h>

int test_image_clipboard()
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

  f3d_image_t* img = f3d_window_render_to_image(window, 0);
  if (!img)
  {
    puts("[ERROR] Failed to render image");
    f3d_engine_destroy(engine);
    return 1;
  }

  if (!f3d_image_to_clipboard(img))
  {
    puts("[ERROR] Failed to copy image to clipboard");
    f3d_image_destroy(img);
    f3d_engine_destroy(engine);
    return 1;
  }

  f3d_image_t* from_clipboard = f3d_image_from_clipboard();
  if (!from_clipboard)
  {
    puts("[ERROR] Failed to read image from clipboard");
    f3d_image_destroy(img);
    f3d_engine_destroy(engine);
    return 1;
  }

  if (!f3d_image_equals(img, from_clipboard))
  {
    puts("[ERROR] Clipboard image does not match the rendered image");
    f3d_image_destroy(from_clipboard);
    f3d_image_destroy(img);
    f3d_engine_destroy(engine);
    return 1;
  }

  f3d_image_destroy(from_clipboard);
  f3d_image_destroy(img);
  f3d_engine_destroy(engine);
  return 0;
}
