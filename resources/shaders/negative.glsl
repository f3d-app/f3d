vec4 pixel(vec2 uv)
{
  return vec4(vec3(1.0) - sampleColor(uv).rgb, 1.0);
}
