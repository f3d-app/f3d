#include "PseudoUnitTest.h"
#include "TestSDKHelpers.h"

#include <engine.h>
#include <interactor.h>
#include <scene.h>

using namespace std::string_literals;

int TestSDKAnimationTick([[maybe_unused]] int argc, char* argv[])
{
  PseudoUnitTest test;
  const std::string renderingBackend = std::string(argv[4]);
  f3d::engine eng = TestSDKHelpers::CreateOffscreenEngine(renderingBackend);
  f3d::options& opt = eng.getOptions();
  f3d::scene& sce = eng.getScene();
  f3d::animation& anim = sce.getAnimation();
  f3d::interactor& inter = eng.getInteractor();

  //  f3d::log::setVerboseLevel(f3d::log::VerboseLevel::DEBUG); // All print should print except
  //  QUIET

  // load an animated file
  sce.add(std::string(argv[1]) + "/data/soldier_animations.mdl");

  // configure the animation
  opt.scene.animation.indices = { 1 };
  opt.scene.animation.speed_factor = 1.1;
  opt.scene.animation.number_of_loops = 2;
  anim.setDeltaTime(0.6);

  // Forward starting and tick
  anim.start().tick();
  test("currentTime after one tick", anim.getCurrentTime().value(), approx(0.0));

  // First proper tick
  anim.tick();
  test("currentTime after two tick", anim.getCurrentTime().value(), approx(0.66));

  // Loop over
  anim.tick();
  test("currentTime after three tick", anim.getCurrentTime().value(), approx(0.32));

  anim.tick();
  test("currentTime after four tick", anim.getCurrentTime().value(), approx(0.98));
  test("isPlaying before the end of loop", anim.isPlaying());

  anim.tick();
  test("currentTime after reset by end of loop", anim.getCurrentTime() == std::nullopt);
  test("isPlaying after reset by end of loop", !anim.isPlaying());

  // Start backward
  opt.scene.animation.mode = "backward";
  opt.scene.animation.speed_factor = 0.5;
  anim.setDeltaTime(0.4);

  anim.start().tick();
  test("currentTime backward after one tick", anim.getCurrentTime().value(), approx(1.0));

  // Tick backwards: 0.8, 0.6, 0.4, 0.2, 0.0, -0.2 -> 0.8, 0.6, 0.4
  anim.tick().tick().tick().tick().tick().tick().tick().tick();
  test("currentTime backward after some ticks", anim.getCurrentTime().value(), approx(0.4));

  // Switch to ping_pong, without stopping, time start going up again
  opt.scene.animation.mode = "ping_pong";
  anim.tick();
  test("currentTime ping_pong after one tick", anim.getCurrentTime().value(), approx(0.6));

  // force time manually
  // this reset nLoop
  anim.loadTime(0.75);
  test("currentTime after loadTime", anim.getCurrentTime().value(), approx(0.75));

  // Keep ticking to start ping ponging back
  // 0.95, 1.15 -> 0.85
  anim.tick().tick();
  test("currentTime ping_pong after two ticks into ping ponging", anim.getCurrentTime().value(),
    approx(0.85));

  // Keep ticking into the second loop
  // 0.65, 0.45, 0.25, 0.05, -0.15 -> 0.15, 0.35,
  anim.tick().tick().tick().tick().tick().tick();
  test("currentTime ping_pong after some ticks into second loop", anim.getCurrentTime().value(),
    approx(0.35));

  // Keep tick into another ping pong
  // 0.55, 0.75, 0.95, 1,15 -> 0.85
  anim.tick().tick().tick().tick();
  test("currentTime ping_pong after more ticks into ping ponging", anim.getCurrentTime().value(),
    approx(0.85));

  // manual stop
  anim.stop();
  test("currentTime ping_pong after stop", anim.getCurrentTime().value(), approx(0.85));
  test("isPlaying ping_pong after stop", !anim.isPlaying());

  return test.result();
}
