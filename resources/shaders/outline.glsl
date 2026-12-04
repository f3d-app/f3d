uniform float thickness = 3.0;
uniform float depthThreshold = 0.01;
uniform float grazingDepthThresholdScale = 10.0;
uniform float normalThreshold = 0.3;

vec4 pixel(vec2 uv)
{
  // Offset each diagonal tap in normalized clip space, expressed as UV space.
  vec2 uvOffset = thickness * 0.5 / vec2(resolution);
  vec2 bottomLeftUV = uv - uvOffset;
  vec2 topRightUV = uv + uvOffset;
  vec2 bottomRightUV = uv + vec2(uvOffset.x, -uvOffset.y);
  vec2 topLeftUV = uv + vec2(-uvOffset.x, uvOffset.y);

  float depth0 = sampleDepth(bottomLeftUV);
  float depth1 = sampleDepth(topRightUV);
  float depth2 = sampleDepth(bottomRightUV);
  float depth3 = sampleDepth(topLeftUV);

  // linear depth, in view space units
  vec3 center = viewPosition();
  float z0 = -viewPosition(bottomLeftUV, depth0).z;
  float z1 = -viewPosition(topRightUV, depth1).z;
  float z2 = -viewPosition(bottomRightUV, depth2).z;
  float z3 = -viewPosition(topLeftUV, depth3).z;

  float depthDiff0 = z1 - z0;
  float depthDiff1 = z3 - z2;
  float edgeDepth = sqrt(depthDiff0 * depthDiff0 + depthDiff1 * depthDiff1);

  vec3 normalCenter = sampleNormal();

  // surfaces seen at a grazing angle have a large depth gradient, increase the threshold for them
  vec3 viewDir = normalize(center);
  float NdV = 1.0 - clamp(dot(normalCenter, -viewDir), 0.0, 1.0);
  float threshold = depthThreshold * -center.z * mix(1.0, grazingDepthThresholdScale, NdV);
  edgeDepth = edgeDepth > threshold ? 1.0 : 0.0;

  // normals are meaningless on the background
  float edgeNormal = 0.0;
  if (max(max(depth0, depth1), max(depth2, depth3)) < 1.0)
  {
    vec3 normal0 = sampleNormal(bottomLeftUV);
    vec3 normal1 = sampleNormal(topRightUV);
    vec3 normal2 = sampleNormal(bottomRightUV);
    vec3 normal3 = sampleNormal(topLeftUV);

    vec3 normalDiff0 = normal1 - normal0;
    vec3 normalDiff1 = normal3 - normal2;
    edgeNormal = sqrt(dot(normalDiff0, normalDiff0) + dot(normalDiff1, normalDiff1));
    edgeNormal = edgeNormal > normalThreshold ? 1.0 : 0.0;
  }

  float edge = max(edgeDepth, edgeNormal);

  // blue edge over the model
  return alphaBlend(vec4(0.0, 0.0, 1.0 * edge, edge), sampleColor());

  // ikea style
  //return vec4(vec3(1.0 - edge), 1.0);
}
