vec4 pixel(vec2 uv)
{
  return vec4(mapColor(sampleDepth()), 1.0);
}
