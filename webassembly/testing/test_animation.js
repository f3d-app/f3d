import utils from "./utils.js";

const settings = {
  runAfter: (Module) => {
    const anim = Module.engineInstance.getScene().getAnimation();

    utils.assert(anim.count() == 10, "There should be a single animation");

    const [start, end] = anim.getTimeRange();

    utils.assert(start === 0, "Start value should be 0");
    utils.assert(
      end === 0.7999999999999999,
      "End value should be 0.7999999999999999",
    );

    utils.assert(
      anim.getKeyFrames().length === 9,
      "KeyFrames length should be 9",
    );
    utils.assert(anim.getKeyFrames()[0] === 0, "First KeyFrame should be 0");
    utils.assert(
      anim.getKeyFrames()[8] === 0.7999999999999999,
      "First KeyFrame should be 0.7999999999999999",
    );

    utils.assert(anim.getName() == "stand", "getAnimationName returns name");
    utils.assert(anim.getName(1) == "dead", "getAnimationName returns name");

    // array comparison in JS is a little annoying so we just compare the 0th element
    utils.assert(
      anim.getNames()[0] == "stand",
      "getAnimationNames returns names",
    );

    // animations
    utils.assert(!anim.isPlaying(), "animation should not be playing");

    anim.start();
    utils.assert(anim.isPlaying(), "animation should be playing");
    anim.stop();
    utils.assert(!anim.isPlaying(), "animation should not be playing");

    anim.toggle(Module.AnimationDirection.FORWARD);
    utils.assert(anim.isPlaying(), "animation should be playing after toggle");
    anim.reset();
    utils.assert(
      !anim.isPlaying(),
      "animation should not be playing after reset",
    );

    // DEPRECATED
    anim.start(Module.AnimationDirection.FORWARD);
    utils.assert(
      anim.isPlaying() &&
        anim.getDirection() == Module.AnimationDirection.FORWARD,
      "animation should be playing forward",
    );
    anim.stop();
    utils.assert(!anim.isPlaying(), "animation should not be playing");

    anim.start(Module.AnimationDirection.BACKWARD);
    utils.assert(
      anim.isPlaying() &&
        anim.getDirection() == Module.AnimationDirection.BACKWARD,
      "animation should be playing backward",
    );
    anim.stop();

    anim.toggle(Module.AnimationDirection.FORWARD);
    utils.assert(
      anim.isPlaying() &&
        anim.getDirection() == Module.AnimationDirection.FORWARD,
      "animation should be playing forward",
    );
    anim.stop();

    anim.toggle(Module.AnimationDirection.BACKWARD);
    utils.assert(
      anim.isPlaying() &&
        anim.getDirection() == Module.AnimationDirection.BACKWARD,
      "animation should be playing backward",
    );
    anim.stop();
    anim.reset();

    utils.assert(
      anim.deltaTime == 0
      "animation delta time should be 0.0 by default",
    );
    anim.deltaTime = 0.1;
    anim.start().tick().tick();
    utils.assert(
      anim.currentTime == 0.2
      "animation current time should be 0.2 after two ticks",
    );
    anim.stop();

    // Must be at the end for the baseline
    anim.loadTime(0.5);
  },
};

utils.runRenderTest(settings, {
  data: "soldier_animations.mdl",
  baseline: "TestWasmAnimation.png",
});
