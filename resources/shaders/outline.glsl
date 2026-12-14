/**
 * Outline based on edge detection using Sobel operator on depth and normals
 */

// thickness of the outline
uniform float thickness;

// depth-based edge detection threshold at facing angle
uniform float depthThreshold;

// scaling applied to depth-based edge detection at grazing angle
uniform float grazingDepthThresholdScale;

// normal-based edge detection threshold
uniform float normalThreshold;

// premultiplied-alpha outline color
uniform vec4 outlineColor;

// premultiplied-alpha background color
uniform vec4 bgColor;

vec4 pixel(vec2 uv)
{
  // Offset taps in normalized clip space
  vec2 uvOffset = thickness / vec2(resolution);
  vec2 tlUV = uv + vec2(-uvOffset.x, uvOffset.y);
  vec2 tcUV = uv + vec2(0.0, uvOffset.y);
  vec2 trUV = uv + uvOffset;
  vec2 mlUV = uv - vec2(uvOffset.x, 0.0);
  vec2 mrUV = uv + vec2(uvOffset.x, 0.0);
  vec2 blUV = uv - uvOffset;
  vec2 bcUV = uv - vec2(0.0, uvOffset.y);
  vec2 brUV = uv + vec2(uvOffset.x, -uvOffset.y);

  // 3x3 depth sampling
  float depthTL = sampleDepth(tlUV);
  float depthTC = sampleDepth(tcUV);
  float depthTR = sampleDepth(trUV);
  float depthML = sampleDepth(mlUV);
  float depthMR = sampleDepth(mrUV);
  float depthBL = sampleDepth(blUV);
  float depthBC = sampleDepth(bcUV);
  float depthBR = sampleDepth(brUV);

  // linear depth, in view space units
  float zTL = -viewPosition(tlUV, depthTL).z;
  float zTC = -viewPosition(tcUV, depthTC).z;
  float zTR = -viewPosition(trUV, depthTR).z;
  float zML = -viewPosition(mlUV, depthML).z;
  float zMR = -viewPosition(mrUV, depthMR).z;
  float zBL = -viewPosition(blUV, depthBL).z;
  float zBC = -viewPosition(bcUV, depthBC).z;
  float zBR = -viewPosition(brUV, depthBR).z;

  // Sobel operator on depth
  float depthGradientX = -zTL - 2.0 * zML - zBL + zTR + 2.0 * zMR + zBR;
  float depthGradientY = zTL + 2.0 * zTC + zTR - zBL - 2.0 * zBC - zBR;
  float edgeDepth = sqrt(depthGradientX * depthGradientX + depthGradientY * depthGradientY);

  // surfaces seen at a grazing angle have a large depth gradient, increase the threshold for them
  float depthCenter = sampleDepth(uv);
  vec3 center = viewPosition(uv, depthCenter);
  vec3 normalCenter = sampleNormal(uv);

  vec3 viewDir = normalize(center);
  float NdV = 1.0 - clamp(dot(normalCenter, -viewDir), 0.0, 1.0);
  float threshold = depthThreshold * -center.z * mix(1.0, grazingDepthThresholdScale, NdV);
  edgeDepth = edgeDepth > threshold ? 1.0 : 0.0;

  // normals are meaningless on the background
  float edgeNormal = 0.0;
  if (depthCenter < 1.0)
  {
    // 3x3 normals sampling
    vec3 nTL = sampleNormal(tlUV);
    vec3 nTC = sampleNormal(tcUV);
    vec3 nTR = sampleNormal(trUV);
    vec3 nML = sampleNormal(mlUV);
    vec3 nMR = sampleNormal(mrUV);
    vec3 nBL = sampleNormal(blUV);
    vec3 nBC = sampleNormal(bcUV);
    vec3 nBR = sampleNormal(brUV);

    // Sobel operator on normals
    vec3 normalGradientX = -nTL - 2.0 * nML - nBL + nTR + 2.0 * nMR + nBR;
    vec3 normalGradientY = nTL + 2.0 * nTC + nTR - nBL - 2.0 * nBC - nBR;
    edgeNormal = sqrt(dot(normalGradientX, normalGradientX) + dot(normalGradientY, normalGradientY));
    edgeNormal = edgeNormal > normalThreshold ? 1.0 : 0.0;
  }

  float edge = max(edgeDepth, edgeNormal);

  return alphaBlend(edge * linear(outlineColor), alphaBlend(linear(bgColor), sampleColor(uv)));
}
