//VTK::System::Dec

//VTK::Output::Dec

//VTK::Defines::Dec

in vec2 texCoord;

uniform sampler2D source;

uniform vec3 backgroundColor;

// Convert a color with premultiplied alpha to straight alpha
vec4 straightAlpha(vec4 color)
{
  if (color.a > 1e-6)
    return vec4(color.rgb / color.a, color.a);
  return vec4(0.0);
}

// Convert a color from sRGB to linear space
vec4 linear(vec4 color)
{
  return vec4(pow(color.rgb, vec3(2.2)), color.a);
}

// Convert a color from linear to sRGB space
vec4 sRGB(vec4 color)
{
  return vec4(pow(color.rgb, vec3(1.0/2.2)), color.a);
}

// Khronos neutral tonemapping function
vec3 tonemap(vec3 color)
{
  const float startCompression = 0.8 - 0.04;
  const float desaturation = 0.15;
  float x = min(color.r, min(color.g, color.b));
  float offset = x < 0.08 ? x - 6.25 * x * x : 0.04;
  vec3 toned = color - vec3(offset);
  float peak = max(toned.r, max(toned.g, toned.b));
  if (peak >= startCompression)
  {
    const float d = 1. - startCompression;
    float newPeak = 1. - d * d / (peak + d - startCompression);
    toned *= newPeak / peak;
    float g = 1. - 1. / (desaturation * (peak - newPeak) + 1.);
    toned = mix(toned, newPeak * vec3(1, 1, 1), g);
  }
  return toned;
}

void main()
{
  // The source is premultiplied alpha
  vec4 color = texture(source, texCoord);

#ifdef INPUT_IS_LINEAR

#ifdef ENABLE_TONEMAPPING
  color = straightAlpha(color);
  color.rgb = tonemap(color.rgb) * color.a;
#endif
  // Blend with the (linear) background, then convert, the alpha is preserved
  color.rgb = color.rgb + backgroundColor * (1.0 - color.a);
  gl_FragData[0] = sRGB(color);

#else

#ifdef ENABLE_TONEMAPPING
  color = linear(straightAlpha(color));
  color.rgb = tonemap(color.rgb) * color.a;
  color = sRGB(color);
#endif
  // Blend with the (sRGB) background, the alpha is preserved
  color.rgb = color.rgb + backgroundColor * (1.0 - color.a);
  gl_FragData[0] = color;

#endif
}
