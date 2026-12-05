#include "PseudoUnitTest.h"
#include "TestSDKHelpers.h"

#include <engine.h>
#include <image.h>
#include <scene.h>
#include <window.h>

int TestSDKImageClipboard([[maybe_unused]] int argc, char* argv[])
{
  PseudoUnitTest test;

  const std::string renderingBackend = std::string(argv[4]);
  f3d::engine eng = TestSDKHelpers::CreateOffscreenEngine(renderingBackend);
  eng.getScene().add(std::string(argv[1]) + "data/cow.vtp");
  eng.getWindow().setSize(300, 300);

  const f3d::image rendered = eng.getWindow().renderToImage();
  rendered.toClipboard();

  const f3d::image fromClipboard = f3d::image::fromClipboard();

  test("clipboard image matches the rendered image", rendered == fromClipboard);

  f3d::image gray(1, 1, 1, f3d::image::ChannelType::BYTE);
  test.expect<f3d::image::clipboard_exception>(
    "clipboard rejects a one channel image", [&]() { gray.toClipboard(); });
  f3d::image floats(1, 1, 3, f3d::image::ChannelType::FLOAT);
  test.expect<f3d::image::clipboard_exception>(
    "clipboard rejects a float image", [&]() { floats.toClipboard(); });

  return test.result();
}
