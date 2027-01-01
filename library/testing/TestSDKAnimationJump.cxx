#include "PseudoUnitTest.h"
#include "TestSDKHelpers.h"

#include <engine.h>
#include <interactor.h>
#include <scene.h>

using namespace std::string_literals;

int TestSDKAnimationJump([[maybe_unused]] int argc, char* argv[])
{
  PseudoUnitTest test;
  const std::string renderingBackend = std::string(argv[4]);
  f3d::engine eng = TestSDKHelpers::CreateOffscreenEngine(renderingBackend);
  f3d::options& opt = eng.getOptions();
  f3d::scene& sce = eng.getScene();
  f3d::animation& anim = sce.getAnimation();

  // load an animated file
  sce.add(std::string(argv[1]) + "/data/soldier_animations.mdl");

  // configure the animation
  opt.scene.animation.indices = { 1 };
  opt.scene.animation.speed_factor = 1.1;
  anim.setDeltaTime(0.3);
  test("Number of frames", anim.getNumberOfFrames(), 4u);

  // load first frame
  anim.loadFrame(0);
  test("currentTime after loading first frame", anim.getCurrentTime().value(), approx(0.0));

  // load middle frame
  anim.loadFrame(2);
  test("currentTime after loading middle frame", anim.getCurrentTime().value(), approx(0.66));

  // load last frame
  anim.loadFrame(3);
  test("currentTime after loading last frame", anim.getCurrentTime().value(), approx(0.99));

  // load last frame
  anim.loadFrame(3);
  test("currentTime after loading last frame", anim.getCurrentTime().value(), approx(0.99));

  // load after last frame
  anim.loadFrame(10);
  test("currentTime after loading after last frame", anim.getCurrentTime().value(), approx(1.0));

  // load first key frame
  anim.loadKeyFrame(0);
  test("currentTime after loading first key frame", anim.getCurrentTime().value(), approx(0.0));

  // load middle key frame
  anim.loadKeyFrame(5);
  test("currentTime after loading middle key frame", anim.getCurrentTime().value(), approx(0.5));

  // load last key frame
  anim.loadKeyFrame(10);
  test("currentTime after loading last key frame", anim.getCurrentTime().value(), approx(1.0));

  // load adter last key frame
  anim.loadKeyFrame(20);
  test("currentTime after loading after last key frame", anim.getCurrentTime().value(), approx(1.0));

  return test.result();
}
