# Final shaders

Specify a final full screen shader with the option `--final-shader`.
F3D executes it as the last shader in the rendering pipeline.

Pass the shader code directly as a single code line.
On Linux with bash, you can pass the content of a shader file using the following command:

```bash
f3d model.obj --final-shader "$(cat final.glsl)"
```

For other operating systems and shells, adapt the command.

## Shader files

It is possible to specify a shader file using the `--final-shader-file` option.
The value of the option can be an absolute path to an image file, a relative path, a filename or a filestem.
If it is not an absolute path, these directories are used to find the file (in this order):

- Linux: `${XDG_CONFIG_HOME}/f3d/shaders`, `~/.config/f3d/shaders`, `/etc/f3d/shaders`, `/usr/share/f3d/shaders`, `[install_dir]/share/f3d/shaders`
- Windows: `%APPDATA%\f3d\shaders`, `[install_dir]\share\f3d\configs\shaders`
- macOS: `${XDG_CONFIG_HOME}/f3d/shaders`, `~/.config/f3d/shaders`, `/usr/local/etc/f3d/shaders`, `f3d.app/Contents/Resources/configs/shaders`

The first existing file found is used.
If it is a filestem, `.glsl` is automatically appended when searching the file.

If `--final-shader-file` is specified, `--final-shader` is ignored.

```bash
f3d model.obj --final-shader-file=negative
```

## Predefined shaders

| Name     | Description                                          | Parameters                        |
| -------- | ---------------------------------------------------- | --------------------------------- |
| negative | Inverts the colors of the image                      | None                              |
| depth    | Show the depth of the image                          | [Yes](#depth-shader-parameters)   |
| outline  | Detect edges of the image based on depth and normals | [Yes](#outline-shader-parameters) |

### Depth shader parameters

- `depthRange` (type `vec2`): depth range expressed in view space units, must be set to two non-zero positive values with the second value greater than the first one
- `outOfRangeColor` (type `vec4`): premultiplied alpha background color, defaults to fully transparent

### Outline shader parameters

- `thickness` (type `float`): thickness of the outline, must be set to a whole non-zero positive number
- `depthThreshold` (type `float`): depth-based edge detection threshold at facing angle, must be set to a small positive value (eg: `0.01`)
- `grazingDepthThresholdScale` (type `float`): scaling applied to depth-based edge detection at grazing angle, must be set to a value above 1 (eg: `10`)
- `normalThreshold` (type `float`): normal-based edge detection threshold, must be set to a small positive value (eg: `0.3`)
- `outlineColor` (type `vec4`): premultiplied alpha color of the outline, defaults to fully transparent
- `bgColor` (type `vec4`): premultiplied alpha background color, defaults to fully transparent

For example, in order to get only a black outline over a white background, use the following command:

```
f3d model.stp --final-shader-file=outline --anti-aliasing=ssaa -Dshader.bgColor=1,1,1,1 -Dshader.outlineColor=0,0,0,1 -Dshader.thickness=2 -Dshader.normalThreshold=1 -Dshader.depthThreshold=0.001 -Dshader.grazingDepthThresholdScale=200
```

## Requirements

Implement the function `vec4 pixel(vec2 uv)`.
The value `uv` ranges from 0 to 1 in both directions. `(0,0)` is the bottom left corner, and `(1,1)` is the upper right corner.
The first component is the horizontal direction.

## Uniforms

Access these uniforms:

- `source` (type: `sampler2d`): texture of the color image of the current render, with premultiplied alpha (bilinear filtering).
- `depth` (type: `sampler2d`): texture of the depth (nearest filtering).
- `normal` (type: `sampler2d`): texture of the view-space normal octohedrally encoded (nearest filtering).
- `colormap` (type: `sampler2d`): texture of the color map (bilinear filtering).
- `history` (type: `sampler2d`): texture of the final image of the previous render, with premultiplied alpha (bilinear filtering).
- `resolution` (type: `ivec2`): resolution of the texture `source`.
- `time` (type: `float`): time in seconds elapsed since the start of the engine.
- `matProjection` (type `mat4`): camera projection matrix.
- `matInvProjection` (type `mat4`): inverse camera projection matrix.

`source`, `colormap` and `history` color space in linear, unless `--srgb-blending` is specified.

### Custom uniforms

Declare your own uniforms in the shader and set them from the command line or a configuration file with the `shader.` prefix, eg: `-Dshader.thickness=2`.
Supported types are `float`, `vec2`, `vec3` and `vec4`, the type being deduced from the number of comma separated values, eg: `-Dshader.color=0,1,0` sets a `vec3`.
A value that cannot be parsed is ignored with a warning, the number of values must match the type declared in the shader.

## Convenience functions

While you can use the uniform values directly, it's recommended to use the following functions:

- `vec4 sampleColor(vec2 uv)`: returns the color at given location
- `vec3 sampleNormal(vec2 uv)`: returns the decoded view-space normal at given location
- `float sampleDepth(vec2 uv)`: returns the depth at given location
- `vec4 sampleHistory(vec2 uv)`: returns the final color of the previous render at given location
- `vec3 mapColor(float value)`: returns the color associated to the given value in [0;1] range
- `vec3 viewPosition(vec2 uv, float d)`: returns the view-space position at given location and depth
- `vec4 linear(vec4 color)`: converts the sRGB color to linear color
- `vec4 sRGB(vec4 color)`: converts the linear color to sRGB color
- `vec4 straightAlpha(vec4 color)`: divides RGB values by alpha (if not null)
- `vec4 alphaBlend(vec4 over, vec4 behind)`: alpha-blend the two premultiplied alpha colors

## Color space and translucency

All colors are expressed in linear color space, including the value returned by `pixel`, except if `--srgb-blending` is specified.
`source` texture and the value returned by `pixel` are premultiplied alpha.

## Examples

These three shader examples illustrate how an implementation looks.

### Negative

```glsl
vec4 pixel(vec2 uv)
{
    vec3 value = sampleColor(uv).rgb;
    return vec4(vec3(1.0) - value, 1.0);
}
```

### Vignette

```glsl
vec4 pixel(vec2 uv)
{
    float l = clamp(1.0 - 2.0 * length(uv - 0.5), 0.0, 1.0);
    return vec4(l * sampleColor(uv).rgb, 1.0);
}
```

### Box blur

```glsl
vec4 pixel(vec2 uv)
{
    const float radius = 0.03;
    const int samples = 20;
    const float step = radius / float(samples);

    vec3 sum = vec3(0);

    for (int i = -samples; i <= samples; i++)
    {
        for (int j = -samples; j <= samples; j++)
        {
            sum += sampleColor(uv + vec2(i, j) * step).rgb;
        }
    }

    float d = 1.0 + 2.0 * float(samples);
    sum /= d * d;

    return vec4(sum, 1.0);
}
```

### Oscillating colors

```glsl
vec4 pixel(vec2 uv)
{
    return vec4(sampleColor(uv).rgb * (0.5 + 0.5*cos(time+uv.xyx+vec3(0,2,4))), 1.0)
}
```
