/**
 * View space depth
 */

// depth range (min,max) in view space units 
uniform vec2 depthRange;

// out of range color
uniform vec4 outOfRangeColor;

vec4 pixel(vec2 uv)
{
  float clipDepth = sampleDepth(uv);

  if (clipDepth == 1.0)
  {
    return outOfRangeColor;
  }

  float viewSpaceDepth = -viewPosition(uv, clipDepth).z;
  float scaledDepth = (viewSpaceDepth - depthRange.x) / (depthRange.y - depthRange.x);

  return vec4(mapColor(scaledDepth), 1.0);
}
