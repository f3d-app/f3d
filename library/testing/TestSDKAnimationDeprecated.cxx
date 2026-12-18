#include "PseudoUnitTest.h"
#include "TestSDKHelpers.h"

#include <engine.h>
#include <interactor.h>
#include <scene.h>

// Hide deprecation warnings
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
#elif defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
#elif defined(_MSC_VER)
#pragma(warning(push))
#pragma(warning(disable : 4996))
#endif

using namespace std::string_literals;

int TestSDKAnimationDeprecated([[maybe_unused]] int argc, char* argv[])
{
  PseudoUnitTest test;
  const std::string renderingBackend = std::string(argv[4]);
  f3d::engine eng = TestSDKHelpers::CreateOffscreenEngine(renderingBackend);
  f3d::scene& sce = eng.getScene();
  f3d::animation& anim = sce.getAnimation();
  f3d::interactor& inter = eng.getInteractor();

  test("animations count for empty scene", anim.count() == 0);

  test("getName returns for empty scene", anim.getName(), "No animation"s);

  test("getNames returns 0 len vec for empty scene", anim.getNames().size() == 0);

  sce.add(std::string(argv[1]) + "/data/soldier_animations.mdl");

  test("animations count", anim.count() == 10);

  anim.loadTime(0.5);
  test("recover timeRange", anim.getTimeRange() == std::make_pair(0.0, 0.7999999999999999));

  anim.start();
  test("isPlaying after start", anim.isPlaying());
  test("isPlaying forward after start", anim.getDirection() == f3d::animation::Direction::FORWARD);

  anim.toggle();
  test("isPlaying after toggle off", !anim.isPlaying());

  anim.toggle();
  test("isPlaying after toggle on", anim.isPlaying());
  test("isPlaying forward toggle on", anim.getDirection() == f3d::animation::Direction::FORWARD);

  f3d::interactor& interRef = inter.triggerEventLoop(0.1);
  test("triggerEventLoop returns self", &interRef == &inter);

  anim.stop();
  test("isPlaying after stop", !anim.isPlaying());

  test("getName returns name at index", anim.getName(0), "stand"s);

  test("getName returns for out of range", anim.getName(9999), "No animation"s);

  test("getName returns current name", anim.getName(), "stand"s);

  test("getNames returns names", anim.getNames(),
    std::vector<std::string>{
      "stand", "dead", "dead_right", "reload", "hit", "down", "stumble", "run", "shoot", "walk" });

  auto keyFrames = anim.getKeyFrames();
  test("check key frames size", static_cast<int>(keyFrames.size()), 9);
  test("check first key frames", keyFrames[0], 0.0);
  test("check last key frames", keyFrames[8], 0.7999999999999999);

  anim.start(f3d::animation::Direction::FORWARD);
  test("isPlaying forward after forward start",
    anim.getDirection() == f3d::animation::Direction::FORWARD);
  anim.stop();

  anim.start(f3d::animation::Direction::BACKWARD);
  test("isPlaying backward after backward start",
    anim.getDirection() == f3d::animation::Direction::BACKWARD);
  anim.stop();

  anim.toggle(f3d::animation::Direction::FORWARD);
  test("isPlaying forward after forward toggle on",
    anim.getDirection() == f3d::animation::Direction::FORWARD);
  anim.stop();

  anim.toggle(f3d::animation::Direction::BACKWARD);
  test("isPlaying backward after backward toggle on",
    anim.getDirection() == f3d::animation::Direction::BACKWARD);
  anim.stop();

  return test.result();
}

// Pop back deprecation warnings
#if defined(__clang__)
#pragma clang diagnostic pop
#elif defined(__GNUC__)
#pragma GCC diagnostic pop
#elif defined(_MSC_VER)
#pragma warning(pop, 0)
#endif
