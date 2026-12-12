import utils from "./utils.js";

const settings = {
  runBefore: (Module) => {
    const options = Module.engineInstance.getOptions();

    // background must be set to black for proper blending with transparent canvas
    options.setAsString("render.background.color", "#000000");

    // setup coloring
    options.setAsString("model.scivis.array_name", "Colors");
    options.setAsString("model.coloring", "direct");
    options.setAsString("model.scivis.field", "cells");

    // make it look nice
    options.setAsString("render.effect.antialiasing.mode", "fxaa");
    options.toggle("render.effect.tone_mapping");
    options.toggle("render.effect.ambient_occlusion");
    options.toggle("render.hdri.ambient");

    // display widgets
    options.toggle("ui.axis");
    options.toggle("render.grid.enable");

    // default to +Z
    options.setAsString("scene.up_direction", "+Z");
  },

  runAfter: (Module) => {
    // check that space conversion works
    const window = Module.engineInstance.getWindow();
    window.setUseHDRICache(true);
    window.setShaderUniforms({ thickness: [2], outlineColor: [0, 1, 0] });
    window.setShaderUniforms({});

    const ptWorld = window.getWorldFromDisplay([0, 0, 0]);

    utils.assert(
      !utils.numArrayEquals(ptWorld, [0, 0, 0], 0.001),
      "point has no been transformed",
    );

    const ptDisplay = window.getDisplayFromWorld(ptWorld);

    utils.assert(
      utils.numArrayEquals(ptDisplay, [0, 0, 0], 0.001),
      "point has no been restored to original value",
    );

    utils.assert(
      utils.numArrayEquals(window.size, [window.width, window.height], 0),
      "size should return {width, height}",
    );

    Module.engineInstance.cachePath = "/tmp";

    utils.assert(
      window.getDPIScale() >= 1.0,
      "DPI scale value unexpected: " + window.getDPIScale(),
    );
    utils.assert(
      Module.engineInstance.cachePath === "/tmp",
      "cachePath should return the path it was set to",
    );
  },
};

utils.runRenderTest(settings, {
  data: "f3d.vtp",
  baseline: "TestWasmOptions.png",
});
