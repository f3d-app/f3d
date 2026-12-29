import utils from "./utils.js";

function testCompare(name, makeValue, values) {
  const value = makeValue(values);
  const identical = makeValue(values);
  utils.assert(value.compare(identical, 0.0), name + " identical values");
  identical.delete();

  for (let component = 0; component < values.length; component++) {
    const other = [...values];
    other[component] += 0.0000005;
    const near = makeValue(other);
    utils.assert(value.compare(near, 1e-6), name + " within tolerance");
    utils.assert(near.compare(value, 1e-6), name + " symmetry");
    utils.assert(!value.compare(near, 0.0), name + " zero tolerance");
    near.delete();

    other[component] = values[component] + 0.000002;
    const different = makeValue(other);
    utils.assert(!value.compare(different, 1e-6), name + " outside tolerance");
    different.delete();
  }

  const zeros = new Array(values.length).fill(0);
  const zero = makeValue(zeros);
  zeros[zeros.length - 1] = 1e-6;
  const boundary = makeValue(zeros);
  utils.assert(zero.compare(boundary, 1e-6), name + " at tolerance");
  value.delete();
  zero.delete();
  boundary.delete();
}

const settings = {
  run: (Module) => {
    const values = [1.0, 0.5, 0.25];
    testCompare("Color", (v) => new Module.Color(...v), values);
    testCompare("Direction", (v) => new Module.Direction(...v), values);
    testCompare(
      "Transform2D",
      (v) => new Module.Transform2D(v),
      [1, 0, 0, 0, 1, 0, 0, 0, 1],
    );

    const direction = new Module.Direction(...values);
    utils.assert(
      utils.numArrayEquals([direction.x, direction.y, direction.z], values),
      "Direction components",
    );
    direction.delete();

    const matrix = [0, 1, 2, 3, 4, 5, 6, 7, 8];
    const transform = new Module.Transform2D(matrix);
    utils.assert(
      utils.numArrayEquals(transform.data, matrix),
      "Matrix entries",
    );
    transform.delete();
  },
};

utils.runBasicTest(settings);
