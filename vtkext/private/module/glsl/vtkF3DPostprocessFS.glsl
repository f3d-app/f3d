//VTK::System::Dec

//VTK::Output::Dec

//#define INPUT_IS_LINEAR
//#define ENABLE_TONEMAPPING
//#define ENABLE_SSAA_DOWNSAMPLING

in vec2 texCoord;

uniform sampler2D source;
uniform sampler2D depth;
uniform sampler2D normal;
uniform sampler2D colormap;

uniform ivec2 resolution;
uniform float time;

uniform mat4 matProjection;
uniform mat4 matInvProjection;

uniform vec3 backgroundColor;

#ifdef ENABLE_SSAA_DOWNSAMPLING
float upscaling = 2.0;
#else
float upscaling = 1.0;
#endif

// Convert a color with premultiplied alpha to straight alpha
vec4 straightAlpha(vec4 color)
{
  if (color.a > 1e-6)
    return vec4(color.rgb / color.a, color.a);
  return vec4(0.0);
}

// Alpha blend the 'over' color on top of the 'behind' color
vec4 alphaBlend(vec4 over, vec4 behind)
{
  return over + behind * (1.0 - over.a);
}

// Convert a color from sRGB to linear space
vec4 linear(vec4 color)
{
  return vec4(pow(color.rgb, vec3(2.2)), color.a);
}

// Convert a color from sRGB to linear space
vec3 linear(vec3 color)
{
  return pow(color, vec3(2.2));
}

// Convert a color from linear to sRGB space
vec4 sRGB(vec4 color)
{
  return vec4(pow(color.rgb, vec3(1.0/2.2)), color.a);
}

// Convert a color from linear to sRGB space
vec3 sRGB(vec3 color)
{
  return pow(color, vec3(1.0/2.2));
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

// Decode an octahedral encoded normal vector
vec3 octahedralDecode(vec2 e)
{
  e = e * 2.0 - 1.0;
  vec3 n = vec3(e, 1.0 - abs(e.x) - abs(e.y));
  if (n.z < 0.0)
  {
    n.xy = (1.0 - abs(n.yx)) * vec2(n.x >= 0.0 ? 1.0 : -1.0, n.y >= 0.0 ? 1.0 : -1.0);
  }
  return normalize(n);
}

// Convenient function to sample the color at the given UV coordinates
vec4 sampleColor(vec2 uv)
{
  return texture(source, uv);
}

// Convenient function to sample the color at the current fragment's UV coordinates
vec4 sampleColor()
{
  return sampleColor(texCoord);
}

// Convenient function to sample the normal at the given UV coordinates
vec3 sampleNormal(vec2 uv)
{
  return octahedralDecode(texture(normal, uv).xy);
}

// Convenient function to sample the normal at the current fragment's UV coordinates
vec3 sampleNormal()
{
  return sampleNormal(texCoord);
}

// Convenient function to sample the depth at the given UV coordinates
float sampleDepth(vec2 uv)
{
  return texture(depth, uv).r;
}

// Convenient function to sample the depth at the current fragment's UV coordinates
float sampleDepth()
{
  return sampleDepth(texCoord);
}

// Convenient function to map a value to a color using the colormap
vec3 mapColor(float value)
{
  return texture(colormap, vec2(value, 0.5)).rgb;
}

// Compute the view space position from the UV coordinates and depth value
vec3 viewPosition(vec2 uv, float d)
{
  vec4 view = matInvProjection * vec4(vec3(uv, d) * 2.0 - 1.0, 1.0);
  return view.xyz / view.w;
}

// Compute the view space position at the current fragment's UV coordinates
vec3 viewPosition()
{
  return viewPosition(texCoord, sampleDepth());
}

//VTK::User::Dec

void main()
{
#ifdef ENABLE_SSAA_DOWNSAMPLING
  // Tent downsampling using source texture bilinear filtering
  vec2 offset = 0.375 / vec2(resolution);

  vec4 color = 0.25 * (pixel(texCoord + vec2(-offset.x, -offset.y)) +
                       pixel(texCoord + vec2( offset.x, -offset.y)) +
                       pixel(texCoord + vec2(-offset.x,  offset.y)) +
                       pixel(texCoord + vec2( offset.x,  offset.y)));
#else
  vec4 color = pixel(texCoord);
#endif

  color = straightAlpha(color);

#ifndef INPUT_IS_LINEAR
  color = linear(color);
#endif

#ifdef ENABLE_TONEMAPPING
  color.rgb = tonemap(color.rgb);
#endif

#ifdef INPUT_IS_LINEAR
  // Blend with the (linear) background, then convert, the alpha is preserved
  color.rgb = color.rgb * color.a + backgroundColor * (1.0 - color.a);
  gl_FragData[0] = sRGB(color);
#else
  // Blend with the (sRGB) background, the alpha is preserved
  color = sRGB(color);
  color.rgb = color.rgb * color.a + backgroundColor * (1.0 - color.a);
  gl_FragData[0] = color;
#endif
}
