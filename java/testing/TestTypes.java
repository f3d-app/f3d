import app.f3d.F3D.*;

public class TestTypes {

  @FunctionalInterface
  private interface Comparison {
    boolean compare(double[] first, double[] second, double epsilon);
  }

  private static void testComparison(String name, double[] value, Comparison comparison) {
    if (!comparison.compare(value, value.clone(), 0.0)) {
      throw new RuntimeException(name + " identical values should compare equal");
    }
    for (int component = 0; component < value.length; component++) {
      double[] other = value.clone();
      other[component] += 0.0000005;
      if (!comparison.compare(value, other, 1e-6) || !comparison.compare(other, value, 1e-6) ||
          comparison.compare(value, other, 0.0)) {
        throw new RuntimeException(name + " comparison failed for component " + component);
      }
      other[component] = value[component] + 0.000002;
      if (comparison.compare(value, other, 1e-6)) {
        throw new RuntimeException(name + " difference exceeds tolerance at component " + component);
      }
    }
    double[] zero = new double[value.length];
    double[] boundary = zero.clone();
    boundary[value.length - 1] = 1e-6;
    if (!comparison.compare(zero, boundary, 1e-6)) {
      throw new RuntimeException(name + " values at the tolerance should compare equal");
    }
  }

  private static void expectIllegalArgument(Runnable test) {
    try {
      test.run();
      throw new RuntimeException("Expected IllegalArgumentException was not thrown");
    } catch (IllegalArgumentException expected) {
    }
  }

  public static void main(String[] args) {
    Types.LightType lightType = Types.LightType.SCENE_LIGHT;
    lightType.getValue();
    Types.LightType.fromValue(1);
    Types.LightType.fromValue(2);
    Types.LightType.fromValue(3);

    Types.LightState lightState = new Types.LightState();
    Types.LightState customLight = new Types.LightState(
      Types.LightType.CAMERA_LIGHT,
      new double[] { 1.0, 2.0, 3.0 },
      new double[] { 0.8, 0.8, 1.0 },
      new double[] { 0.0, 0.0, -1.0 },
      true,
      0.5,
      false,
      false
    );
    customLight.equals(lightState);

    Types.Colormap colormap = new Types.Colormap();
    Types.Colormap colormap2 = new Types.Colormap(new double[] { 0.0, 1.0, 0.0, 0.0 });

    double[] components = { 1.0, 0.5, 0.25 };
    testComparison("Color", components, Types::compareColor);
    testComparison("Direction", components, Types::compareDirection);
    expectIllegalArgument(() -> Types.compareColor(new double[2], components, 1e-6));
    expectIllegalArgument(() -> Types.compareDirection(components, new double[4], 1e-6));
    expectIllegalArgument(() -> Types.compareColor(null, components, 1e-6));
    expectIllegalArgument(() -> Types.compareDirection(components, null, 1e-6));

    Transform2D transform = new Transform2D();
    Transform2D transform2 = new Transform2D(new double[] { 1, 0, 0, 0, 1, 0, 0, 0, 1 });
    Transform2D.create(new double[] { 1.0, 1.0 }, new double[] { 0.0, 0.0 }, 45.0);

    if (!transform.compare(transform2, 0.0) || transform.compare(null, 1e-6)) {
      throw new RuntimeException("Transform comparison failed");
    }
    testComparison("Transform2D", transform.data,
        (a, b, epsilon) -> new Transform2D(a).compare(new Transform2D(b), epsilon));

    Transform2D invalid = new Transform2D();
    invalid.data = new double[8];
    expectIllegalArgument(() -> transform.compare(invalid, 1e-6));
    expectIllegalArgument(() -> invalid.compare(transform, 1e-6));

    invalid.data = null;
    expectIllegalArgument(() -> transform.compare(invalid, 1e-6));
    expectIllegalArgument(() -> invalid.compare(transform, 1e-6));

    Types.Mesh emptyMesh = new Types.Mesh();
    emptyMesh.isValid();

    float[] points = new float[] {
      0.0f, 0.0f, 0.0f,
      1.0f, 0.0f, 0.0f,
      0.0f, 1.0f, 0.0f
    };
    int[] faceSides = new int[] { 3 };
    int[] faceIndices = new int[] { 0, 1, 2 };

    Types.Mesh triangleMesh = new Types.Mesh(points, new float[0], new float[0], faceSides, faceIndices);
    triangleMesh.isValid();

    float[] normals = new float[] {
      0.0f, 0.0f, 1.0f,
      0.0f, 0.0f, 1.0f,
      0.0f, 0.0f, 1.0f
    };
    Types.Mesh meshWithNormals = new Types.Mesh(points, normals, new float[0], faceSides, faceIndices);
    meshWithNormals.isValid();

    Types.Mesh pointCloud = new Types.Mesh(points, new float[0], new float[0], new int[0], new int[0]);
    pointCloud.isValid();
  }
}
