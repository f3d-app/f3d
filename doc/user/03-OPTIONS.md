# Command-line options

Control F3D behavior from the command-line using the following options.
Option headings use command-line spelling and show the accepted value type, default value, and implicit value when those exist.
In the [configuration files](06-CONFIGURATION_FILE.md), use command-line option names without the leading `--`, or use the libf3d option names documented in the [libf3d options reference](../libf3d/03-OPTIONS.md).

## Application options

### `--input=<input file>` (_string_)

The input file or files to read, can also be provided as a positional argument. Support directories as well.
If `-` is specified instead of a filename, F3D streams the file from stdin and waits until a stream is provided.

### `--output=<png file>` (_string_)

Instead of showing a render view and render into it, _render directly into a png file_. When used with the `--reference` option, only outputs on failure. If `-` is specified instead of a filename, F3D streams the PNG file to stdout. You can also use [template variables](#filename-templating). When using the `{frame}` variable, F3D exports multiple animation frames (see [Export animation frames](05-ANIMATIONS.md#export-animation-frames)).

### `--output-video=<video file>` (_string_)

Instead of showing a render view and render to it, _render directly into a video file_. If `-` is specified instead of a filename, the video file is streamed to the stdout. The resulting file contains raw video frames and can be converted to a video container (e.g. MP4) using FFmpeg for example.

### `--no-background` (_bool_, default: `false`)

Use with `--output` or when taking a screenshot so the image has a transparent background. Minimal screenshots always use a transparent background.

### `--no-cache` (_bool_, default: `false`)

No [cache](#caches) is used (both reading and writing).
Cache is currently used to save and restore last window size and position.
It's also used to save and restore HDRI related information.

### `--offscreen` (_bool_, default: `false`)

Run application without showing the render view. Useful with [--command-script](#--command-script).

### `-h`, `--help`

Print _help_ and exit. Ignore `--verbose`.

### `--version`

Show _version_ information and exit. Ignore `--verbose`.

### `--list-readers`

List available _readers_ and exit. Ignore `--verbose`.

### `--force-reader=<reader>` (_string_)

Force a specific [reader](02-SUPPORTED_FORMATS.md) to be used, disregarding the file extension and file content.

### `--skip-content-check` (_bool_, default: `false`)

Select reader to read file without checking its header content, but only based on the file extension.

### `--list-bindings`

List available _bindings_ and exit. Ignore `--verbose`.

### `--list-rendering-backends`

List available _rendering backends_ and exit. Ignore `--verbose`.

### `--list-video-encoders`

List available _video encoders_ and exit. Ignore `--verbose`.

### `--video-encoder` (_string_)

Specify the encoder to use when using `--output-video`.
Use `--list-video-encoders` to list encoders available on your system.

### `--video-bitrate` (_double_, default: `5.0`)

Specify the video encoder bitrate in Mbps.
Higher means better quality but larger video stream.

### `--video-low-latency` (_bool_, default: `false`)

Specify if the video encoder should reduce latency by emitting packets as soon as possible.
Set this to true in case of real time streaming, otherwise leave it to false to have the best quality possible.

### `--config=<config file path/name/stem>` (_string_, default: `config`)

Specify the [configuration file](06-CONFIGURATION_FILE.md) to use. Supports absolute/relative path but also filename/filestem to search for in standard configuration file locations.

### `--no-config` (_bool_, default: `false`)

Do not read any configuration file and consider only the command-line options.

### `--no-render` (_bool_, default: `false`)

Do not render anything and quit just after loading the first file, use with `--verbose` to recover information about a file.

### `--load-statefile=<file path>` (_string_)

Restore the F3D state from a statefile right after starting, then continue running. F3D applies the statefile above configuration files but below command-line options. An explicit `--resolution` overrides the restored window size, and an explicit `--position` overrides the restored window position. If `-` is specified instead of a filename, F3D reads the statefile from the standard input. If the file does not exist, F3D skips it with a warning.

### `--save-statefile=<file path>` (_string_)

Save the F3D state to a statefile right after loading, then continue running. The saved state includes the options, camera, window size and all file groups, including the ones not currently loaded. Supports the same [template variables](#filename-templating) as `--output`. If `-` is specified instead of a filename, F3D writes the statefile to the standard output.

### `--statefile-filename=<file path>` (_string_, default: empty)

Default filename used by the `save_statefile` and `load_statefile` [commands](07-COMMANDS.md) when none is provided, resolved relative to the current working directory. Supports the same [template variables](#filename-templating) as `--output`. If `-` is specified instead of a filename, F3D writes the statefile to the standard output (save) or reads from the standard input (load). When left empty, the `save_statefile` and `load_statefile` commands fall back to a default filename; picking a file through a dialog is instead available with the dedicated `save_statefile_dialog` and `load_statefile_dialog` commands (requires a build with the `tinyfiledialogs` module).

### `--max-size=<size in MiB>` (_int_, default: `-1`)

Prevent F3D to load a file bigger than the provided size in Mib, leave empty for unlimited, useful for thumbnails.

### `--watch` (_bool_, default: `false`)

Watch current file and automatically reload it whenever it is modified on disk. Consider ensuring `--remove-empty-file-groups` is not enabled when using this option.

### `--frame-rate=<fps>` (_double_, default: `30.0`)

Frame rate used to refresh animation and other repeated tasks (watch, UI). Does not impact rendering frame rate.

### `--load-plugins=<paths or names>` (_string_)

List of plugins to load separated with a comma. Official plugins are `alembic`, `assimp`, `draco`, `hdf`, `occt`, `pdal`, `usd`, `vdb`, `webifc`. See the [plugin documentation](13-PLUGINS_AND_MODULES.md) for more info.

### `--plugins-path=<path>` (_string_)

Supplementary path to specify where to load plugins from, on top of [default paths](13-PLUGINS_AND_MODULES.md#supported-plugins).

### `--scan-plugins`

Scan standard directories for plugins and display their names. Results may be incomplete. See the [plugin documentation](13-PLUGINS_AND_MODULES.md) for more info.

### `--screenshot-filename=<png file>` (_string_, default: `{app}/{model}_{n}.png`)

Filename to save [screenshots](04-INTERACTIONS.md#take-screenshots) to. Can use [template variables](#filename-templating). Supports [relative screenshot paths](04-INTERACTIONS.md#take-screenshots).

### `--rendering-backend=<auto|egl|osmesa|glx|xr|wgl>` (_string_, default: `auto`)

Rendering backend to load, `auto` means to let F3D pick the correct one for you depending on your system capabilities. Use `egl` or `osmesa` to force headless rendering. Use `rendering-backend=xr` to specify F3D should use the xr rendering backend, referred in this doc as "XR mode".
See [rendering backends](12-DESKTOP_INTEGRATION.md#rendering-backends).

### `-r`, `--rendering-mode=<opengl|ospray|anari>` (_string_, default: `opengl`, implicit: `ospray`)

Select the rendering mode to use.
If OSPRay raytracing is used, requires OSPRay raytracing to be enabled in the linked VTK dependency.
If Anari is used, requires Anari to be enabled in the linked VTK dependency.

> [!NOTE]
> The `anari` rendering mode is experimental and not available in the binary release

#### compare

| OpenGL                                         | OSPRay raytracing                            |
| ---------------------------------------------- | -------------------------------------------- |
| ![raytracing off](./images/raytracing_off.png) | ![raytracing on](./images/raytracing_on.png) |

### `--anari-library=<name>` (_string_)

Select the Anari library to use.
If not specified, the library is selected from the value of the `ANARI_LIBRARY` environment variable.

### `-D`, `--define=<libf3d.option=value>` (_special_)

A repeatable option to set [libf3d](../libf3d/03-OPTIONS.md), [shader](11-FINAL_SHADER.md#custom-uniforms) and [reader](02-SUPPORTED_FORMATS.md#reader-options) option manually. May trigger unexpected behavior.

### `-R`, `--reset=<libf3d.option>` (_special_)

A repeatable option to reset [libf3d options](../libf3d/03-OPTIONS.md) manually. Useful when overidding option set in [configuration files](06-CONFIGURATION_FILE.md).

## General options

### `--verbose=<[debug|info|warning|error|quiet]>` (_string_, default: `info`, implicit: `debug`)

Set _verbose_ level to provide more information about the loaded data in the output. Error reporting during option parsing may ignore this flag.

### `--loading-progress` (_bool_, default: `false`)

Show a _progress bar_ when loading the file.

### `--animation-progress=<none|default|advanced>` (_string_, default: `none`, implicit: `default`)

Control the _progress bar_ shown when playing the animation. Use `none` (hidden), `default` (only the progress bar, which can be clicked or dragged to jump to a time) or `advanced` (the progress bar plus time range, animation name and current time labels, with a marker for each key frame).

### `--multi-file-mode=<single|all| dir>` (_string_, default: `single`)

When opening multiple files, select if F3D shows them all at once (`all`), one by one (`single`), or by directory (`dir`). F3D uses configuration files for all loaded files in the order they are provided.

### `--multi-file-regex=<regex>` (_string_)

Regular expression pattern to group files. Captured groups are replaced with `*` so that, for example, the pattern `part(\d+)` would group files `foo-part1.xyz` and `foo-part2.xyz` together as `foo-part*.xyz`.

### `--recursive-dir-add` (_bool_, default: `false`)

When opening a directory, choose if F3D adds files recursively. If not, F3D adds only the files in the provided directory.

### `--remove-empty-file-groups` (_bool_, default: `false`)

When loading a file group, if they results in an empty scene, remove the file group and load the next file group.

### `--up=<direction>` (_direction_, default: `+Y`)

Define the Up direction.

| +Y                                   | +Z                                   |
| ------------------------------------ | ------------------------------------ |
| ![up direction Y](./images/up_y.png) | ![up direction Z](./images/up_z.png) |

### `-x`, `--axis` (_bool_, default: `false`)

Show _axes_ as a trihedron in the scene.

#### compare

| OFF                                                                     | ON                               |
| ----------------------------------------------------------------------- | -------------------------------- |
| ![Damaged Helmet baseline render](./images/damaged_helmet_baseline.png) | ![axis on](./images/axis_on.png) |

### `--x-color` (_color_, default: `f3d_red`)

Set the X axis color in both widget and grid.

#### compare

| Default                                          | Yellow                                         |
| ------------------------------------------------ | ---------------------------------------------- |
| ![X color default](./images/x_color_default.png) | ![X color yellow](./images/x_color_yellow.png) |

### `--y-color` (_color_, default: `f3d_green`)

Set the Y axis color in both widget and grid.

#### compare

| Default                                          | Yellow                                         |
| ------------------------------------------------ | ---------------------------------------------- |
| ![X color default](./images/x_color_default.png) | ![Y color yellow](./images/y_color_yellow.png) |

### `--z-color` (_color_, default: `f3d_blue`)

Set the Z axis color in both widget and grid.

#### compare

| Default                                          | Yellow                                         |
| ------------------------------------------------ | ---------------------------------------------- |
| ![X color default](./images/x_color_default.png) | ![Z color yellow](./images/z_color_yellow.png) |

### `-g`, `--grid` (_bool_, default: `false`)

Show _a grid_ aligned with the horizontal (orthogonal to the Up direction) plane.

#### compare

| OFF                                                                     | ON                               |
| ----------------------------------------------------------------------- | -------------------------------- |
| ![Damaged Helmet baseline render](./images/damaged_helmet_baseline.png) | ![grid on](./images/grid_on.png) |

### `--grid-unit=<length>` (_double_)

Set the size of the _unit square_ for the grid. If not set (the default), F3D automatically computes a suitable value.

#### compare

| Auto                                                 | 2                                        |
| ---------------------------------------------------- | ---------------------------------------- |
| ![grid unit default](./images/grid_unit_default.png) | ![grid unit 2](./images/grid_unit_2.png) |

### `--grid-subdivisions=<count>` (_int_, default: `10`)

Set the number of subdivisions for the grid.

#### compare

| 10 (default)                                                         | 4                                                        |
| -------------------------------------------------------------------- | -------------------------------------------------------- |
| ![grid subdivisions default](./images/grid_subdivisions_default.png) | ![grid subdivisions 4](./images/grid_subdivisions_4.png) |

### `--grid-scale=<scale>` (_double_, default: `1.0`)

Set a multiplier for the grid scale

#### compare

| 10 (default)                                       | 4                                            |
| -------------------------------------------------- | -------------------------------------------- |
| ![grid scale default](./images/grid_scale_1_0.png) | ![grid scale 5](./images/grid_scale_5_0.png) |

### `--grid-color=<color>` (_color_, default: `0,0,0`)

Set the color grid lines.

#### compare

| Black (default)                                        | Cyan                                             |
| ------------------------------------------------------ | ------------------------------------------------ |
| ![grid color default](./images/grid_color_default.png) | ![grid color cyan](./images/grid_color_cyan.png) |

### `--grid-opacity=<opacity>` (_double_, default: `1`)

Set the opacity for grid lines. Can be set to `0` to show reflection only.

#### compare

| 100% (default)                                         | 0%                                                                 |
| ------------------------------------------------------ | ------------------------------------------------------------------ |
| ![grid reflection on](./images/grid_reflection_on.png) | ![grid reflection no lines](./images/grid_reflection_no_lines.png) |

### `--grid-reflection=<strength>` (_double_, default: `0`)

Set the reflection strength on the grid.

#### compare

| 0 (OFF)                                                  | 0.5                                                    |
| -------------------------------------------------------- | ------------------------------------------------------ |
| ![grid reflection off](./images/grid_reflection_off.png) | ![grid reflection on](./images/grid_reflection_on.png) |

### `--grid-absolute` (_bool_, default: `false`)

Position the grid at absolute origin instead of below the model. Forced to true if XR mode is enabled.

#### compare

| OFF                                                  | ON                                                 |
| ---------------------------------------------------- | -------------------------------------------------- |
| ![grid absolute off](./images/grid_absolute_off.png) | ![grid absolute on](./images/grid_absolute_on.png) |

### `--axes-grid` (_bool_, default: `false`)

Show _axes grid_ in the scene.

#### compare

| OFF                                                                     | ON                                         |
| ----------------------------------------------------------------------- | ------------------------------------------ |
| ![Damaged Helmet baseline render](./images/damaged_helmet_baseline.png) | ![axes grid on](./images/axes_grid_on.png) |

### `-e`, `--edges` (_bool_, default: `false`)

Show the _cell edges_.

#### compare

| OFF                                                                     | ON                                 |
| ----------------------------------------------------------------------- | ---------------------------------- |
| ![Damaged Helmet baseline render](./images/damaged_helmet_baseline.png) | ![edges on](./images/edges_on.png) |

### `--armature` (_bool_, default: `false`)

Show armature if present.

#### compare

| Disabled                                   | Enable                                   |
| ------------------------------------------ | ---------------------------------------- |
| ![armature off](./images/armature_off.png) | ![armature on](./images/armature_on.png) |

### `--camera-index=<idx>` (_int_)

Select the scene camera to use when available in the file. Automatically computed by default.

### `-k`, `--interaction-style=<default|trackball|2d|rotate_only>` (_string_, default: `default`)

Set the interaction style. `default` uses standard 3D interaction, `trackball` enables trackball interaction, `2d` enables 2D interaction mode (pan/zoom only, no rotation), `rotate_only` enables rotate only mode (no spin, pan, or dolly). In `2d` mode, the default camera zoom factor is `1.0` (no padding) instead of `0.9`.

### `--invert-zoom` (_bool_, default: `false`)

Invert zoom direction with right mouse click.

### `--animation-autoplay` (_bool_, default: `false`)

Automatically start animation.

### `--animation-indices=<idx1,idx2>` (_vector\<int\>_, default: `0`)

Select the animations to show.
Any negative value all animations.
The default scene always has at most one animation.

### `--animation-speed-factor=<ratio>` (_ratio_, default: `1`)

Set the animation speed factor to slow, speed up or even invert animation time.

### `--animation-time=<time>` (_double_)

Set the animation time to load.

### `--font-file=<font file>` (_path_)

Use the provided FreeType compatible font file to display text.
Can be useful to display non-ASCII filenames.

### `--font-scale=<ratio>` (_ratio_, default: `1.0`)

Scale fonts. Useful for HiDPI displays.

#### compare

| 1                                          | 2                                          |
| ------------------------------------------ | ------------------------------------------ |
| ![font scale 1](./images/font_scale_1.png) | ![font scale 2](./images/font_scale_2.png) |

### `--font-color=<color>` (_color_, default: `0.957,0.957,0.957`)

Set font color. Defaults to #F4F4F4(F3DWhite).

#### compare

| Default                                                | Red (1,0,0)                                    |
| ------------------------------------------------------ | ---------------------------------------------- |
| ![font color default](./images/font_color_default.png) | ![font color red](./images/font_color_red.png) |

### `--dpi-aware` (_bool_, default: `false`)

Scale the _font scale_ and _resolution_ by the display scaling factor.

### `--command-script=<command script>` (_script_)

Provide a script file containing a list of [commands](07-COMMANDS.md) to be executed sequentially.
Allows automation of multiple commands or pre-defined tasks.
Run before `--interaction-test-play`.

### `--backdrop-color=<color>` (_color_, default: `f3d_black`)

Set the color of the backdrop behind text information such as FPS Counter, Filename, Metadata, or Cheatsheet.

#### compare

| Default (black)                                                | Navy                                                     |
| -------------------------------------------------------------- | -------------------------------------------------------- |
| ![backdrop color default](./images/backdrop_color_default.png) | ![backdrop color navy](./images/backdrop_color_navy.png) |

### `--backdrop-opacity=<opacity>` (_double_, default: `0.9`)

Set the opacity of the backdrop behind text information such as FPS Counter, Filename, Metadata, or Cheatsheet.

#### compare

| Default (0.9)                                                      | 0.2                                                        |
| ------------------------------------------------------------------ | ---------------------------------------------------------- |
| ![backdrop opacity default](./images/backdrop_opacity_default.png) | ![backdrop opacity 0.2](./images/backdrop_opacity_0.2.png) |

## Material options

### `--normal-glyphs` (_bool_, default: `false`)

Display arrows that show vertex normals.

#### compare

| OFF                                                                     | ON                                                 |
| ----------------------------------------------------------------------- | -------------------------------------------------- |
| ![Damaged Helmet baseline render](./images/damaged_helmet_baseline.png) | ![normal glyphs on](./images/normal_glyphs_on.png) |

### `--normal-glyphs-scale` (_ratio_, default: `1.0`)

Adjusts the scales of normal glyphs.

#### compare

| 0.3                                                              | 0.7                                                              |
| ---------------------------------------------------------------- | ---------------------------------------------------------------- |
| ![normal glyphs scale 0.3](./images/normal_glyphs_scale_0.3.png) | ![normal glyphs scale 0.7](./images/normal_glyphs_scale_0.7.png) |

### `--normal-glyphs-color` (_color_, default: `0.82, 0.82, 0.82`)

Set the color of normal glyphs.

#### compare

| Default                                                       | Maroon                                                           |
| ------------------------------------------------------------- | ---------------------------------------------------------------- |
| ![normal glyphs default color](./images/normal_glyphs_on.png) | ![normal glyphs marron color](./images/normal_glyphs_maroon.png) |

### `--normal-glyphs-shape=<arrow|cone|cylinder|line>` (_string_, default: `arrow`)

Set the shape of normal glyphs.

#### compare

| Arrow                                                       | Cylinder                                                                   |
| ----------------------------------------------------------- | -------------------------------------------------------------------------- |
| ![normal glyphs arrow shape](./images/normal_glyphs_on.png) | ![normal glyphs cylinder shape](./images/normal_glyphs_shape_cylinder.png) |

### `-o`, `--point-sprites=<none|sphere|gaussian|circle|stddev|bound|cross>` (_string_, default: `none`, implicit: `sphere`)

Select _points sprites_ types to show instead of the geometry.

#### compare

| none                                                                    | sphere                                                     |
| ----------------------------------------------------------------------- | ---------------------------------------------------------- |
| ![Damaged Helmet baseline render](./images/damaged_helmet_baseline.png) | ![point sprites sphere](./images/point_sprites_sphere.png) |

### `--point-sprites-size=<size>` (_double_, default: `10.0`)

Set the _size_ of point sprites.

#### compare

| 5                                                          | 2                                                          |
| ---------------------------------------------------------- | ---------------------------------------------------------- |
| ![point sprites sphere](./images/point_sprites_sphere.png) | ![point sprites size 2](./images/point_sprites_size_2.png) |

### `--point-sprites-absolute-size` (_bool_, default: `false`)

Do not scale the point sprites size by the scene bounding box.

### `--point-size=<size>` (_double_)

Set the _size_ of points when showing vertices. Model-specified by default.

#### compare

| Default (10)                                 | 3                                          |
| -------------------------------------------- | ------------------------------------------ |
| ![point size 10](./images/point_size_10.png) | ![point size 3](./images/point_size_3.png) |

### `--line-width=<size>` (_double_)

Set the _width_ of lines when showing edges. Model-specified by default.

#### compare

| 1                                          | 4                                          |
| ------------------------------------------ | ------------------------------------------ |
| ![line width 1](./images/line_width_1.png) | ![line width 4](./images/line_width_4.png) |

### `--backface-type=<visible|hidden>` (_string_)

Set the Backface type. Model-specified by default.

#### compare: The quad on the right is pointing away from the camera.

| visible                                                      | hidden                                                     |
| ------------------------------------------------------------ | ---------------------------------------------------------- |
| ![backface type visible](./images/backface_type_visible.png) | ![backface type hidden](./images/backface_type_hidden.png) |

### `--color=<color>` (_color_)

Set a _color_ on the geometry. Multiplied with the base color texture when present.
Model-specified by default. Ignored if `--coloring-mode` is not `material`.

#### compare

| red                                  | blue                                   |
| ------------------------------------ | -------------------------------------- |
| ![color red](./images/color_red.png) | ![color blue](./images/color_blue.png) |

### `--opacity=<opacity>` (_double_)

Set _opacity_ on the geometry. Multiplied with the base color texture when present.
Model-specified by default. Usually used with `--blending`.

#### compare

| 1                                    | 0.2                                      |
| ------------------------------------ | ---------------------------------------- |
| ![opacity 1](./images/opacity_1.png) | ![opacity 0.2](./images/opacity_0.2.png) |

### `--roughness=<roughness>` (_double_)

Set the _roughness coefficient_ on the geometry (0.0-1.0). Multiplied with the material texture when present.
Model-specified by default.

#### compare

| 0.2                                          | 0.8                                          |
| -------------------------------------------- | -------------------------------------------- |
| ![roughness 0.2](./images/roughness_0.2.png) | ![roughness 0.8](./images/roughness_0.8.png) |

### `--metallic=<metallic>` (_double_)

Set the _metallic coefficient_ on the geometry (0.0-1.0). Multiplied with the material texture when present.
Model-specified by default.

#### compare

| 0                                      | 1                                      |
| -------------------------------------- | -------------------------------------- |
| ![metallic 0](./images/metallic_0.png) | ![metallic 1](./images/metallic_1.png) |

### `--base-ior=<base-ior>` (_double_)

Set the _index of refraction of the base layer_ (1.0-2.5). Model-specified by default.

#### compare

| 1.5 (default)                                      | 2.5                                        |
| -------------------------------------------------- | ------------------------------------------ |
| ![base IOR default](./images/base_ior_default.png) | ![base IOR 2.5](./images/base_ior_2.5.png) |

### `--hdri-file=<HDRI file>` (_path_)

Set the _HDRI_ image to use as ambient lighting and skybox.
Valid file format are `.hdr`, `.exr`, `.png`, `.jpg`, `.pnm`, `.tiff`, `.bmp`.
If not set, a default is provided.

### `-f`, `--hdri-ambient` (_bool_, default: `false`)

Light the scene using the _HDRI_ image as ambient lighting.
The environment act as a light source and is reflected on the material.

#### compare

| OFF                                                | ON                                               |
| -------------------------------------------------- | ------------------------------------------------ |
| ![HDRI ambient off](./images/hdri_ambient_off.png) | ![HDRI ambient on](./images/hdri_ambient_on.png) |

### `--texture-matcap=<texture file>` (_path_)

Set the texture file to control the material capture of the object. All other model options for surfaces are ignored if this is set. Must be in linear color space.
Model-specified by default.

#### compare

| OFF                                                                     | ON (skin.png)                        |
| ----------------------------------------------------------------------- | ------------------------------------ |
| ![Damaged Helmet baseline render](./images/damaged_helmet_baseline.png) | ![matcap on](./images/matcap_on.png) |

### `--texture-base-color=<texture file>` (_path_)

Set the texture file to control the color of the object. F3D multiplies this texture with the color and opacity options. Must be in sRGB color space.
Model-specified by default. Set an empty path to remove the model-specified texture.

#### compare

| OFF                                                            | ON                                                           |
| -------------------------------------------------------------- | ------------------------------------------------------------ |
| ![texture base color off](./images/texture_base_color_off.png) | ![texture base color on](./images/texture_base_color_on.png) |

### `--texture-material=<texture file>` (_path_)

Set the texture file to control the occlusion, roughness and metallic values of the object. F3D multiplies this texture with the roughness and metallic options, which have impactful default values. To obtain true results, use `--roughness=1` and `--metallic=1`. Must be in linear color space.
Model-specified by default. Set an empty path to remove the model-specified texture.

#### compare

| OFF                                                        | ON                                                       |
| ---------------------------------------------------------- | -------------------------------------------------------- |
| ![texture material off](./images/texture_material_off.png) | ![texture material on](./images/texture_material_on.png) |

### `--texture-emissive=<texture file>` (_path_)

Set the texture file to control the emitted light of the object. F3D multiplies this texture with the emissive factor. Must be in sRGB color space.
Model-specified by default. Set an empty path to remove the model-specified texture.

#### compare

| OFF                                                        | ON                                                       |
| ---------------------------------------------------------- | -------------------------------------------------------- |
| ![texture emissive off](./images/texture_emissive_off.png) | ![texture emissive on](./images/texture_emissive_on.png) |

### `--emissive-factor=<color>` (_color_)

Set the emissive factor. This value is multiplied with the emissive color when an emissive texture is present.
Model-specified by default.

#### compare

| OFF                                                                     | Red (2.0, 0.1, 0.1)                                      |
| ----------------------------------------------------------------------- | -------------------------------------------------------- |
| ![Damaged Helmet baseline render](./images/damaged_helmet_baseline.png) | ![emissive factor red](./images/emissive_factor_red.png) |

### `--texture-normal=<texture file>` (_path_)

Set the texture file to control the normal map of the object. Must be in sRGB color space.
Model-specified by default. Set an empty path to remove the model-specified texture.

#### compare

| OFF                                                    | ON                                                   |
| ------------------------------------------------------ | ---------------------------------------------------- |
| ![texture normal off](./images/texture_normal_off.png) | ![texture normal on](./images/texture_normal_on.png) |

### `--normal-scale=<factor>` (_double_)

Set the normal scale. This value affects the strength of the normal deviation from the normal texture.
Model-specified by default.

#### compare

| 1                                                                       | 2                                              |
| ----------------------------------------------------------------------- | ---------------------------------------------- |
| ![Damaged Helmet baseline render](./images/damaged_helmet_baseline.png) | ![normal scale 2](./images/normal_scale_2.png) |

### `--textures-transform=<transform2d>` (_transform2d_)

Set the 2d transform to use for all textures applied to the model.
The reader may set a default value depending on the file format. If a default value exists, F3D multiplies it by the provided transform.

#### compare

| None                                                                 | Rotated by 10˚                                                         |
| -------------------------------------------------------------------- | ---------------------------------------------------------------------- |
| ![texture transform default](./images/texture_transform_default.png) | ![texture transform rotation](./images/texture_transform_rotation.png) |

### `--checkerboard` (_bool_, default: `false`)

Override model's texture with a checkerboard texture. Anti-aliasing is recommended.

#### compare

| OFF                                                                     | ON                                               |
| ----------------------------------------------------------------------- | ------------------------------------------------ |
| ![Damaged Helmet baseline render](./images/damaged_helmet_baseline.png) | ![checkerboard on](./images/checkerboard_on.png) |

### `--unlit` (_bool_)

Override model's lighting configuration.
If the value is true, F3D applies no shading and the model is unlit.

#### compare

| OFF                                                                     | ON                                 |
| ----------------------------------------------------------------------- | ---------------------------------- |
| ![Damaged Helmet baseline render](./images/damaged_helmet_baseline.png) | ![unlit on](./images/unlit_on.png) |

## Window options

### `--background-color=<color>` (_color_, default: `0.2, 0.2, 0.2`)

Set the window _background color_.
Ignored if `--hdri-skybox` is enabled.

#### compare

| Default                                                            | Orange                                                           |
| ------------------------------------------------------------------ | ---------------------------------------------------------------- |
| ![background color default](./images/background_color_default.png) | ![background color orange](./images/background_color_orange.png) |

### `--resolution=<width,height>` (_vector\<double\>_, default: `1000, 600`)

Set the _window resolution_. When closing an interactive window, its resolution is remembered in a [cache file](#caches), and restored on the next start, unless it is set in a configuration file, a statefile or on the command-line. Rendering to a file with `--output` or `--reference` is unaffected. Ignored in XR mode.
To always start with the same window size, set it in a [configuration file](06-CONFIGURATION_FILE.md), eg: `"resolution": "1280,720"`. It is only applied on the first load.

### `--position=<x,y>` (_vector\<double\>_)

Set the _window position_ (top left corner), in pixels, starting from the top left of your screens. When closing an interactive window, its position is remembered in a [cache file](#caches), and restored on the next start, unless it is set in a configuration file, a statefile or on the command-line. Rendering to a file with `--output` or `--reference` is unaffected.
To always start with the same window position, set it in a [configuration file](06-CONFIGURATION_FILE.md), eg: `"position": "100,50"`. It is only applied on the first load.
To save and restore a whole session, including loaded files and the camera, use [statefiles](#statefiles).

### `-z`, `--fps` (_bool_, default: `false`)

Display the _FPS Counter_.

#### compare

| OFF                                                                     | ON                             |
| ----------------------------------------------------------------------- | ------------------------------ |
| ![Damaged Helmet baseline render](./images/damaged_helmet_baseline.png) | ![FPS on](./images/fps_on.png) |

### `-n`, `--filename` (_bool_, default: `false`)

Display the _Filename_ on top of the window.

#### compare

| OFF                                                                     | ON                                       |
| ----------------------------------------------------------------------- | ---------------------------------------- |
| ![Damaged Helmet baseline render](./images/damaged_helmet_baseline.png) | ![filename on](./images/filename_on.png) |

### `-m`, `--metadata` (_bool_, default: `false`)

Display the _Metadata_.

#### compare

| OFF                                                                     | ON                                       |
| ----------------------------------------------------------------------- | ---------------------------------------- |
| ![Damaged Helmet baseline render](./images/damaged_helmet_baseline.png) | ![metadata on](./images/metadata_on.png) |

### `--scene-hierarchy` (_bool_, default: `false`)

Display the _Scene hierarchy_ as a tree representing the internal structure of the model, with checkboxes allowing to hide or show individual parts.
By default the tree expands only enough to show nodes that have meaningful names, but you can fully expand all nodes manually.

#### compare

| OFF                                                                     | ON                                                     |
| ----------------------------------------------------------------------- | ------------------------------------------------------ |
| ![Damaged Helmet baseline render](./images/damaged_helmet_baseline.png) | ![scene hierarchy on](./images/scene_hierarchy_on.png) |

### `--notifications` (_bool_, default: `false`)

Display the _Notifications_ at the bottom left of the window.

### `--hdri-filename` (_bool_, default: `false`)

Display the _HDRI filename_.

#### compare

| OFF                                                                     | ON                                                 |
| ----------------------------------------------------------------------- | -------------------------------------------------- |
| ![Damaged Helmet baseline render](./images/damaged_helmet_baseline.png) | ![HDRI filename on](./images/hdri_filename_on.png) |

### `-j`, `--hdri-skybox` (_string_, default: `disabled`, implicit: `enabled`)

Define the HDRI skybox display mode.
If value is `disabled`, `--background-color` and `--no-background` are used.
If value is `enabled`, the skybox is visible.
If value is `blurred`, the skybox is visible and blurred.

#### compare

| enabled                                             | blurred                                           |
| --------------------------------------------------- | ------------------------------------------------- |
| ![HDRI skybox enabled](./images/hdri_skybox_on.png) | ![HDRI skybox blurred](./images/hdri_blur_on.png) |

### `--blur-coc` (_double_, default: `20`)

Blur circle of confusion radius.

#### compare

| 20 (default)                                                            | 50                                                            |
| ----------------------------------------------------------------------- | ------------------------------------------------------------- |
| ![HDRI blur circle of confusion default](./images/hdri_coc_default.png) | ![HDRI blur circle of confusion 50](./images/hdri_coc_50.png) |

### `--light-intensity` (_double_, default: `1.0`)

_Adjust the intensity_ of every light in the scene, including HDRI image-based lighting.

### `--light-representation` (_bool_, default: `false`, implicit: `true`)

Set visibility of light representations of every _scene_ light.
This option doesn't show representations for headlights and camera lights

#### compare

| 1 (default)                                          | 2                                                    |
| ---------------------------------------------------- | ---------------------------------------------------- |
| ![light intensity 1](./images/light_intensity_1.png) | ![light intensity 2](./images/light_intensity_2.png) |

## Scientific visualization options

### `-s`, `--coloring-mode` (_string_, default: `material`, implicit: `scivis`)

Specify the coloring mode.
_material_ means default file materials (textured or solid color)
_scivis_ and _direct_ mean the array specified with option `--coloring-array` will be used for coloring (or the first available if not set)
In the case of _scivis_, the array is mapped to a color using the colormap defined in `--colormap`
In the case of _direct_, it is assumed that the array defines colors directly as L, LA, RGB, RGBA values depending on the number of components.
Use <kbd>S</kbd> to cycle at runtime.

#### compare

| OFF                                                      | ON                                                     |
| -------------------------------------------------------- | ------------------------------------------------------ |
| ![scalar coloring off](./images/scalar_coloring_off.png) | ![scalar coloring on](./images/scalar_coloring_on.png) |

### `--coloring-array=<array_name>` (_string_)

The coloring array name to use when coloring.
Use with `--coloring-mode=scivis` or Use with `--coloring-mode=direct`.
Use <kbd>Y</kbd> to cycle at runtime.
Use `--verbose` to recover the usable array names.

#### compare

| Normals (Z)                                                   | Height                                                       |
| ------------------------------------------------------------- | ------------------------------------------------------------ |
| ![coloring array normals](./images/coloring_array_normal.png) | ![coloring array height](./images/coloring_array_height.png) |

### `-y`, `--coloring-component=<comp_index>` (_int_, implicit: `0`)

Specify the _component from the scalar_ array to color with.
If the option is not specified, uses the _magnitude_ of the array.
Use with `--coloring-mode=scivis`.
Use <kbd>Shift</kbd>+<kbd>Y</kbd> to cycle at runtime.

#### compare

| Normals (X)                                                | Normals (Y)                                                |
| ---------------------------------------------------------- | ---------------------------------------------------------- |
| ![coloring component X](./images/coloring_component_x.png) | ![coloring component Y](./images/coloring_component_y.png) |

### `--coloring-field` (_string_, default: `any`)

Specify that the scalar array field to color with (`any`, `points`, or `cells`).
Use with `--coloring-mode=scivis` or `--coloring-mode=direct`.
Use if a point array and a cell array have the same name or if you want to skip a field when cycling with <kbd>Y</kbd> at runtime.

#### compare

| points                                                       | cells                                                      |
| ------------------------------------------------------------ | ---------------------------------------------------------- |
| ![coloring by cells off](./images/coloring_by_cells_off.png) | ![coloring by cells on](./images/coloring_by_cells_on.png) |

### `--coloring-range=<min,max>` (_vector\<double\>_)

Set the _coloring range_. Automatically computed by default.
When automatically computed and minimum and maximum values are nearly equal, the object is colored with the mid value.
Use with `--coloring-mode=scivis`.

#### compare

| Auto                                                     | 40,200                                                |
| -------------------------------------------------------- | ----------------------------------------------------- |
| ![coloring range auto](./images/coloring_range_auto.png) | ![skull baseline render](./images/skull_baseline.png) |

### `-b`, `--coloring-scalar-bar` (_bool_, default: `false`)

Show _Scalar bar_ of the coloring by array.
Use with `--coloring-mode=scivis`.

#### compare

| OFF                                                   | ON                                           |
| ----------------------------------------------------- | -------------------------------------------- |
| ![skull baseline render](./images/skull_baseline.png) | ![scalar bar on](./images/scalar_bar_on.png) |

### `--colormap-file=<name>` (_string_)

Set a _colormap file for the coloring_.
See [color maps](10-COLOR_MAPS.md).
Use with `--coloring-mode=scivis`.

#### compare

| Default (inferno)                                     | Viridis                                             |
| ----------------------------------------------------- | --------------------------------------------------- |
| ![skull baseline render](./images/skull_baseline.png) | ![viridis color map](./images/colormap_viridis.png) |

### `--colormap=<colormap>` (_colormap_)

Set a _custom colormap for the coloring_.See [colormap parsing](08-PARSING.md#colormap) for details.
Ignored if `--colormap-file` option is specified.
Use with `--coloring-mode=scivis`.

### `--colormap-discretization=<colors>` (_int_)

Set the number of distinct colors from [1, N] used in the colormap. Any values outside the valid range result in smooth shading.
Use with `--coloring-mode=scivis`.

#### compare

| Default                                                                           | 8                                                                     |
| --------------------------------------------------------------------------------- | --------------------------------------------------------------------- |
| ![color map discretization default](./images/colormap_discretization_default.png) | ![color map discretization 8](./images/colormap_discretization_8.png) |

### `-v`, `--volume` (_bool_, default: `false`)

Enable _volume rendering_. It is only functional for 3D image data (VTKXMLVTI, DICOM, NRRD, MetaImage files) and displays nothing with other formats. It forces coloring.
Warn if not used with `--coloring-mode=scivis` or `--coloring-mode=scivis`.

#### compare

| OFF                                    | ON                                                    |
| -------------------------------------- | ----------------------------------------------------- |
| ![volume off](./images/volume_off.png) | ![skull baseline render](./images/skull_baseline.png) |

### `--volume-opacity-file=<name>` (_string_)

Set an _opacity map file for the coloring_.

#### compare

| Default (linear)                                               | Gaussian                                                         |
| -------------------------------------------------------------- | ---------------------------------------------------------------- |
| ![volume opacity default](./images/volume_opacity_default.png) | ![volume opacity gaussian](./images/volume_opacity_gaussian.png) |

### `--volume-opacity-map=<value, opacity>` (_vector\<double\>_, default: `0.0,0.0,1.0,1.0`)

Set a _custom opacity map for the coloring_.
Only used with volume rendering for now.
Ignored if `--volume-opacity-file` option is specified.

### `-i`, `--volume-inverse` (_bool_, default: `false`)

Inverse the linear opacity function used for volume rendering.

#### compare

| OFF                                                    | ON                                                   |
| ------------------------------------------------------ | ---------------------------------------------------- |
| ![volume inverse off](./images/volume_inverse_off.png) | ![volume inverse on](./images/volume_inverse_on.png) |

## Camera configuration options

### `--camera-position=<X,Y,Z>` (_vector\<double\>_)

Set the camera position, overrides `--camera-direction` and `--camera-zoom-factor`.

### `--camera-focal-point=<X,Y,Z>` (_vector\<double\>_)

Set the camera focal point.

### `--camera-view-up=<direction>` (_direction_)

Set the camera view up vector. Will be orthogonalized.

### `--camera-view-angle=<angle>` (_double_)

Set the camera view angle, a strictly positive value in degrees.

### `--camera-direction=<direction>` (_direction_)

Set the camera direction, looking at the focal point.

### `--camera-zoom-factor=<factor>` (_double_)

Set the camera zoom factor relative to the autozoom on data, a strictly positive value.

### `--camera-azimuth-angle=<angle>` (_double_, default: `0.0`)

Apply an azimuth transformation to the camera, in degrees, added after other camera options.

### `--camera-elevation-angle=<angle>` (_double_, default: `0.0`)

Apply an elevation transformation to the camera, in degrees, added after other camera options.

### `--camera-orthographic` (_bool_)

Set the camera to use the orthographic projection. Model-specified by default.

### `--camera-orbit=<seconds>` (_double_, default: `0.0`)

Orbit the camera around the scene following the animation time, the value is the time of one turn in seconds.
A positive value turns the camera counter-clockwise seen from above, a negative value clockwise, `0` disables the orbit.
The orbit is the first animation, "Camera Orbit", the animations of the file come after it, from index `1` of `--animation-indices`.
It lasts one turn, with five key frames, one every quarter turn, and turns the camera only when selected.
The orbit starts from the camera set by the other camera configuration options and turns it around its focal point, about the up direction, keeping its distance and height.
When the camera is moved with the mouse, the orbit goes on from the new camera.
Ignored when `--camera-index` is set.

## Raytracing options

### `--raytracing-samples=<samples>` (_int_, default: `5`)

Set the number of _samples per pixel_ when using raytracing.

#### compare

| 2                                                          | 6                                                          |
| ---------------------------------------------------------- | ---------------------------------------------------------- |
| ![raytracing samples 2](./images/raytracing_samples_2.png) | ![raytracing samples 6](./images/raytracing_samples_6.png) |

### `-d`, `--raytracing-denoise` (_bool_, default: `false`)

_Denoise_ the image when using raytracing.

#### compare

| OFF (2 samples)                                                | ON                                                           |
| -------------------------------------------------------------- | ------------------------------------------------------------ |
| ![raytracing denoise off](./images/raytracing_denoise_off.png) | ![raytracing denoise on](./images/raytracing_denoise_on.png) |

## PostFX (OpenGL) options

### `-p`, `--blending` (_string_, default: `none`, implicit: `ddp`)

Enable _translucency blending support_.
This is a technique used to correctly render translucent objects (`ddp`: dual depth peeling for quality, `sort`: for gaussians, `sort_cpu`: for gaussians, `stochastic`: fast).

> [!WARNING]
> `stochastic` is introducing a lot of noise with strong translucency.
> It works better when combined with temporal anti-aliasing (when using the `--anti-aliasing=taa` option)
> `sort` is only working for 3D gaussians and requires compute shaders support.
> Alternatively, `sort_cpu` gives the same result and works everywhere but it's much slower.

#### compare

| none                                       | ddp                                      |
| ------------------------------------------ | ---------------------------------------- |
| ![blending off](./images/blending_off.png) | ![blending on](./images/blending_on.png) |

### `-q`, `--ambient-occlusion` (_bool_, default: `false`)

Enable _ambient occlusion_. This is a technique used to improve the depth perception of the object.

#### compare

| OFF                                                          | ON                                                         |
| ------------------------------------------------------------ | ---------------------------------------------------------- |
| ![ambient occlusion off](./images/ambient_occlusion_off.png) | ![ambient occlusion on](./images/ambient_occlusion_on.png) |

### `--shadows` (_bool_, default: `false`)

Enable _shadows_. All lights from files cast shadows and only opaque objects are considered as occluder. Shadows are visible on the grid.

#### compare

| OFF                                      | ON                                     |
| ---------------------------------------- | -------------------------------------- |
| ![shadows off](./images/shadows_off.png) | ![shadows on](./images/shadows_on.png) |

### `-a`, `--anti-aliasing` (_string_, default: `none`, implicit: `fxaa`)

Anti-aliasing method (`fxaa`: fast, `ssaa`: quality, `taa`: balanced, `none`: no anti aliasing)

> [!WARNING]
> `taa` forces rendering of the scene at regular interval and introduces ghosting artifacts on animated scenes.
> It also doesn't work with offscreen rendering (when using the `--output` option)

#### compare: Notice how edges are smoother with SSAA.

| OFF                                                  | ON (SSAA)                                          |
| ---------------------------------------------------- | -------------------------------------------------- |
| ![anti-aliasing off](./images/anti_aliasing_off.png) | ![anti-aliasing on](./images/anti_aliasing_on.png) |

### `-t`, `--tone-mapping` (_bool_, default: `false`)

Enable neutral _Tone Mapping_. This technique maps colors properly to the monitor colors.

#### compare

| OFF                                                                     | ON                                               |
| ----------------------------------------------------------------------- | ------------------------------------------------ |
| ![Damaged Helmet baseline render](./images/damaged_helmet_baseline.png) | ![tone mapping on](./images/tone_mapping_on.png) |

### `--srgb-blending` (_bool_, default: `false`)

Blend colors in _sRGB_ color space instead of linear color space. Blending in linear color space is physically correct, while sRGB blending might be desirable for specific assets like gaussian splatting.

### `--final-shader` (_string_)

Add a final shader to the output image. See the [final shader documentation](11-FINAL_SHADER.md) for more details.
Ignored if `--final-shader-file` option is specified.

#### compare

| OFF                                                                     | ON (grayscale shader)                                |
| ----------------------------------------------------------------------- | ---------------------------------------------------- |
| ![Damaged Helmet baseline render](./images/damaged_helmet_baseline.png) | ![final shader gray](./images/final_shader_gray.png) |

### `--final-shader-file=<name>` (_string_)

Set a _final shader file_ to add to the output image. See the [final shader documentation](11-FINAL_SHADER.md) for more details.
Takes precedence over `--final-shader`.

### `--display-depth` (_bool_, default: `false`)

Display the depth buffer as a grayscale image or with a colormap if `--coloring-mode` is `scivis`.
Only opaque objects are displayed, the grid and translucent/volumetric objects are ignored.

#### compare

| OFF                                                  | ON                                                 |
| ---------------------------------------------------- | -------------------------------------------------- |
| ![display depth off](./images/display_depth_off.png) | ![display depth on](./images/display_depth_on.png) |

## Testing options

### `--reference=<png file>` (_string_)

Render and compare with the provided _reference image_, for testing purposes. Use with output option to generate new baselines and diff images.

### `--reference-threshold=<threshold>` (_double_, default: `0.04`)

Set the _comparison threshold_ to trigger a test failure or success. The default (0.04) correspond to almost visually identical images.

### `--interaction-test-record=<log file>` (_string_)

Path to an interaction log file to _record interaction events_ to.

### `--interaction-test-play=<log file>` (_string_)

Path to an interaction log file to _play interactions events_ from when loading a file.
Run after `--command-script`.

## Rendering options precedence

Some rendering options are not compatible between them, here is the precedence order if several are provided:

- Raytracing (`-r`)
- Volume (`-v`)
- Point Sprites (`-o`)

## Color space

All options of type _color_ must be expressed in [sRGB](https://en.wikipedia.org/wiki/SRGB) color space. They are converted internally in linear color space for physically correct rendering.

## Options syntax

To turn on/off boolean options, write `--option=true` and `--option=false`, eg `--point-sprites=false`.

If an option has an "implicit" value, use the option without specifying the value to use the implicit value.

The default corresponds to the value without any [configuration file](06-CONFIGURATION_FILE.md).

Prefer the `--option=value` syntax. The syntax `--option value` can have unintended effect with positional arguments.

The `-R` short option has a special syntax: `-Rlibf3d.option` but can also be used with `--reset=libf3d.option`

The `-D/--define` option has a special syntax: `-Dlibf3d.option=value` or `--define=libf3d.option=value`.

F3D parses all options according to their type, see the [parsing documentation](08-PARSING.md) for more details.

## Piping

F3D supports piping in and out for [most formats](02-SUPPORTED_FORMATS.md), using the `-` char, eg:

```bash
f3d - --output=- < path/to/file.glb > path/to/img.png
```

or, using [display](https://imagemagick.org/script/display.php#gsc.tab=0):

```bash
cat path/to/file.glb | f3d - --output=- | display
```

and even, using [build123d](https://github.com/gumyr/build123d):

`script.py`:

```python
import sys

from build123d import Box, Cylinder, export_brep

obj = Box(2, 2, 1) - Cylinder(0.5, 2)
export_brep(obj, sys.stdout.buffer)
```

```bash
python script.py | f3d - --output=- | display
```

F3D can also output animations to a video using piping with FFmpeg:

```
f3d path/to/file.glb --output-video=- | ffmpeg -f h264 -i - path/to/video.mp4
```

While piping is more common on Linux, F3D supports it perfectly on Windows and macOS as well.

With versions of VTK < v9.6.20260128, specifying the [reader](02-SUPPORTED_FORMATS.md) to use is required, like this:

```bash
cat path/to/file.glb | f3d - --force-reader=GLB --output=- | display
```

## Filename templating

The destination filename used by `--output`, to save screenshots using `--screenshot-filename`, or to save statefiles using `--save-statefile`/`--statefile-filename` can use the following template variables:

- `{app}`: application name (ie. `F3D`)
- `{version}`: application version (eg. `2.4.0`)
- `{version_full}`: full application version (eg. `2.4.0-abcdefgh`)
- `{model}`: current model filename without extension (eg. `foo` for `/home/user/foo.glb`)
- `{model.ext}`: current model filename with extension (eg. `foo.glb` for `/home/user/foo.glb`)
- `{model_ext}`: current model filename extension (eg. `glb` for `/home/user/foo.glb`)
- `{date}`: current date in YYYYMMDD format
- `{date:format}`: current date as per C++'s `std::put_time` format
- `{n}`: auto-incremented number to make filename unique (up to 1000000)
- `{n:2}`, `{n:3}`, ...: zero-padded auto-incremented number to make filename unique (up to 1000000)
- `{frame}`: frame number when outputting animation frames (see [Animations](05-ANIMATIONS.md))
- `{frame:4}`, `{frame:5}`, ...: zero-padded frame number when outputting animation frames
- escape variable names by doubling the braces (eg. use `{{model}}.png` to output `{model}.png` without the model name being substituted)

For example the screenshot filename is configured as `{app}/{model}_{n}.png` by default, meaning that, assuming the model `hello.glb` is being viewed,
consecutive screenshots are going to be saved as `F3D/hello_1.png`, `F3D/hello_2.png`, `F3D/hello_3.png`, ...

F3D replaces model related variables by `no_file` if no file is loaded and `multi_file` if multiple files are loaded using the `multi-file-mode` option.

When loading a statefile (`--load-statefile`/`load_statefile`), the `{n}` variable resolves to the most recent existing file, instead of the next available one used when saving. This means that, with the default `{n}` template, saving then loading a statefile round-trips to the same file.

## Caches

When using HDRI related options, F3D creates and uses a cache directory to store related data to speed up rendering.

F3D also stores the geometry of the last closed interactive window in a `cache.json` file, in the same directory, so it can restore that geometry on the next start, see `--resolution` and `--position`. Its `window` entry uses the same layout as in [statefiles](#statefiles):

```json
{
  "window": {
    "width": 1000,
    "height": 600,
    "left": 100,
    "top": 50
  }
}
```

You can safely remove these cache files, at the cost of recomputing the HDRI data on next use and losing the cached window geometry.

The cache directory location is as follows, in order, using the first defined environment variables:

- Windows: `%LOCALAPPDATA%\f3d`
- Linux: `${XDG_CACHE_HOME}/f3d`,`${HOME}/.cache/f3d`
- macOS: `${HOME}/Library/Caches/f3d`

## Statefiles

A statefile is a JSON file that captures a session to restore later, using `--save-statefile`/`--load-statefile`
or the `save_statefile`/`load_statefile` [commands](07-COMMANDS.md).

A libf3d statefile (`engine::dump`/`engine::load`) contains the added `files`, the `camera` and the `options`.
F3D stores file paths relatively to the statefile directory when possible, and resolves them on load.
Content added from memory (meshes, buffers) is not captured.

F3D adds a `file_groups` entry storing all file groups, including the ones not currently loaded,
so it can restore the whole navigation state. The library ignores this entry when loading a libf3d statefile.
