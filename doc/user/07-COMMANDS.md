# Commands

F3D provides access to commands through [interactive console](#interactive-console), [command script](#command-script---command-script) and [bindings configuration](06-CONFIGURATION_FILE.md#bindings).
Use commands to trigger specific behavior that may not be available otherwise.
Commands are different from command-line options. Command-line options configure F3D at startup, while commands change or query state after F3D is running.

Commands have the following syntax:

`action [args]`

## libf3d commands

libf3d commands manipulate libf3d options.
libf3d option names use dotted namespaces such as `scene.up_direction`, which differ from command-line option names such as `--up`.
See the [libf3d options reference](../libf3d/03-OPTIONS.md).

`set option.name values`: A command to set a libf3d option, eg: `set scene.up_direction +Z` or `set render.hdri.file "/path/to/file with spaces.png"`

`toggle option.name`: A command to toggle a boolean libf3d option, eg: `toggle ui.scalar_bar`.

`reset option.name`: A command to reset a libf3d option to its default values, eg: `reset render.background.blur_coc`.

`clear`: A command to clear console. No argument.

`print option.name`: A command to print the value of an libf3d option, eg: `print scene.up_direction`.

`set_reader_option ReaderName.option_name value`: A specific command to set a [reader option](02-SUPPORTED_FORMATS.md#reader-options), eg: `set_reader_option QuakeMDL.skin_index 1`

`increase option.name`: A command to increase a libf3d option according to its range domain, if it has one, eg: `increase render.light.intensity`.

`decrease option.name`: A command to decrease a libf3d option according to its range domain, if it has one, eg: `decrease render.light.intensity`.

`cycle option.name`: A command to cycle a libf3d option according to its enumeration domain, if it has one, eg: `cycle render.effect.blending.mode`.

`cycle_animation`: A specific command to cycle `scene.animation.indices` option using model information. No argument.

`cycle_coloring mode/array/component`: A specific command to manipulate coloring options using model information.
Supports `mode`, `array` or `component` arguments, see [cycle coloring interactions](04-INTERACTIONS.md#cycle-coloring).
eg: `cycle_coloring array`.

`roll_camera value`: A specific command to roll the camera on its side, takes an angle in degrees as an argument.
eg: `roll_camera 120`.

`zoom_camera value`: A specific command to zoom the view relatively to current zoom, takes a factor as an argument.
eg: `zoom_camera 1.5`.

`elevation_camera value`: A specific command to tilt the camera up or down, takes an angle in degrees as an argument.
eg: `elevation_camera 120`.

`azimuth_camera value`: A specific command to tilt the camera right or left, takes an angle in degrees as an argument.
eg: `azimuth_camera 120`.

`set_camera_look_at position focal up`: A specific command to set the camera at the given position looking in focal direction, takes two 3D points and a direction as arguments. Does nothing in 2d.
eg: `set_camera_look_at 10,10,10 0,0,0 1,1,1`

`print_scene_info`: A specific command to print information about the scene. No argument.

`print_coloring_info`: A specific command to print information about coloring settings. No argument.

`print_mesh_info`: A specific command to print information from the mesh reader. No argument.

`print_options_info`: A specific command to print libf3d options that have a value. No argument.

`print_config_info`: A specific command to print config file information. No argument.

`set_camera front/top/right/back/bottom/left/isometric`: A specific command to position the camera in the specified location relative to the model.
Supports `front`, `top`, `right`, `back`, `bottom`, `left`, `isometric` arguments. eg: `set_camera top`.

`toggle_volume_rendering`: A specific command to toggle `model.volume.enable` and print coloring information. No argument.

`stop_interactor`: A specific command to stop the interactor hence quitting the application. No argument.

`reset_camera`: A specific command to reset the camera to its original location. No argument.

`set_resolution`: A specific command to set the window resolution. eg: `set_resolution 300,900`.

`toggle_animation`: A specific command to start/stop the animation. No argument.

`toggle_animation_backward`: A specific command to start/stop the animation backward. No argument.

`jump_to_frame`: A specific command to load an animation at a specific frame, takes a frame index as argument.
eg:

- `jump_to_frame 0` jump to frame 0.
- `jump_to_frame 1` jump to frame 1.
- `jump_to_frame 10` jump to frame 10.
- `jump_to_frame -1` jump to last frame.
- `jump_to_frame -2` jump to second last frame.

`jump_to_frame_relative`: A specific command to move the animation by a number of frames relative to the current frame, takes a frame offset as argument.
eg:

- `jump_to_frame_relative 1` jump to next frame.
- `jump_to_frame_relative -1` jump to previous frame.

`jump_to_key_frame`: A specific command to load an animation at a specific key frame, takes a key frame index as argument.
When jumping to a key frame, libf3d adjusts the target key frame index to stay within the total number of available key frames, avoiding invalid key frame access.
eg:

- `jump_to_key_frame 0` jump to animation start frame.
- `jump_to_key_frame 1` jump to key frame 1.
- `jump_to_key_frame 10` jump to key frame 10.

`jump_to_key_frame_relative`: A specific command to move the animation by a number of key frames relative to the current key frame, takes a key frame offset as argument.
When jumping between key frames, libf3d adjusts the target key frame index to stay within the total number of available key frames, avoiding invalid key frame access.
eg:

- `jump_to_key_frame_relative 0` jump to closest key frame.
- `jump_to_key_frame_relative 1` jump to next key frame.
- `jump_to_key_frame_relative -1` jump to previous key frame.
- `jump_to_key_frame_relative 10` jump 10 key frames ahead.

The jump_to_key_frame* commands are currently supported only by the following readers :

- `vtkF3DGLTFImporter`
- `vtkF3DQuakeMDLImporter`

You can follow the issue below to track the progress of animation support for other readers:
[F3D Issue – Improve Animation System #2637](https://github.com/f3d-app/f3d/issues/2637#:~:text=Access%20to%20timesteps)

`jump_to_time`: A specific command to load an animation at a specific time, takes a time in seconds as argument.
eg:

- `jump_to_time 2.5` jump to time 2.5 seconds.

`jump_to_time_relative`: A specific command to move the animation by a number of seconds relative to the current time, takes a time offset as argument.
eg:

- `jump_to_time_relative 0.5` jump 0.5 seconds forward.
- `jump_to_time_relative -0.5` jump 0.5 seconds backward.

`cycle_verbose_level`: A specific command to cycle between the verbose levels (`Debug`, `Info`, `Warning`, `Error`, `Quiet`).

`add_files [path/to/file1] [path/to/file2]`: A specific command to add files to the scene (overridden by an F3D specific command, see below). Takes one or more files as arguments.
eg: `add_files /path/to/dragon.vtu`.

`save_statefile [path/to/file]`: A specific command to save the current state into the provided statefile (overridden by an F3D specific command, see below). Takes a file as argument.
eg: `save_statefile /path/to/state.json`.

`load_statefile [path/to/file]`: A specific command to restore the state from the provided statefile (overridden by an F3D specific command, see below). Takes a file as argument.
eg: `load_statefile /path/to/state.json`.

`save_statefile_to_clipboard`: A specific command to save the current state into the system clipboard (overridden by an F3D specific command, see below). Requires a build with the `clip` module. No argument.

`load_statefile_from_clipboard`: A specific command to restore the state from the system clipboard (overridden by an F3D specific command, see below). Requires a build with the `clip` module. No argument.

`alias [alias_name] [command]`: A specific command to create an alias for a command. Takes an alias name and a command as arguments.
eg: `alias myrotate roll_camera 90`.

`help action`: A specific command to print help about a specific command action. eg: `help set_camera`.

## F3D commands

F3D provides a few more commands.

`toggle_axis_lock direction`: A specific command to lock camera rotation to one direction, or unlock it if already locked to that direction. Takes one direction as argument.
Direction components are compared with an absolute tolerance of `1e-6`.
Providing a different direction replaces the current lock.
eg: `toggle_axis_lock +X`.

`exit`: A specific command to quit F3D. No argument.

`load_previous_file_group [keep_camera]`: A specific command to load the previous file or file group. Camera state is kept if `keep_camera` is true (default: false).

`load_next_file_group [keep_camera]`: A specific command to load the next file or file group. Camera state is kept if `keep_camera` is true (default: false).

`reload_current_file_group`: A specific command to reload the current file or file group. No argument.

`add_current_directories`: A specific command to add all files from the current file or file group directories. No argument.

`take_screenshot [filename]`: A specific command to [take a screenshot](04-INTERACTIONS.md#take-screenshots). If filename is not specified,
rely on the `--screenshot-filename` CLI option. eg: `take_screenshot path/to/file.png`.

`take_screenshot_to_clipboard`: A specific command to copy a screenshot to the clipboard. Requires a build with the `clip` module. No argument.

`take_minimal_screenshot [filename]`: A specific command to [take a minimal screenshot](04-INTERACTIONS.md#take-screenshots). If filename is not specified,
rely on the `--screenshot-filename` CLI option. eg: `take_minimal_screenshot path/to/file.png`.

`take_minimal_screenshot_to_clipboard`: A specific command to copy a minimal screenshot to the clipboard. Requires a build with the `clip` module. No argument.

`add_files [path/to/file1] [path/to/file2]`: A specific command to add files to the scene according to the current grouping logic. Takes one or more files as arguments.
eg: `add_files /path/to/dragon.vtu`.

`set_hdri [path/to/hdri]`: A specific command to set and use an HDRI image. Takes a HDRI file as an argument.
eg: `set_hdri /path/to/file.hdr`.

`add_files_or_set_hdri [path/to/file1] [path/to/file2]`: A specific command that processes each file and uses either `set_hdri` if the provided file uses a recognised HDR extension, or `add_files` otherwise. Takes one or more files as arguments.
eg: `add_files_or_set_hdri /path/to/dragon.vtu /path/to/file.hdr`.

`remove_current_file_group`: A specific command to remove current file group and load the next file group if any. No argument.

`remove_file_groups`: A specific command to remove all files. No argument.

`open_file_dialog`: A specific command to open a file dialog to select a file to load. No argument.

`save_statefile [filename]`: A specific command to save the current state into a statefile, including all file groups (also the ones not currently loaded). If filename is not specified, rely on the `--statefile-filename` CLI option, or a default filename when it is empty too. Use `-` for the standard output. eg: `save_statefile path/to/state.json`.

`save_statefile_dialog`: A specific command to save the current state into a statefile picked with a file dialog. Requires a build with the `tinyfiledialogs` module. No argument.

`load_statefile [filename]`: A specific command to restore the state from a statefile, restoring all saved file groups and reloading the current one. If filename is not specified, rely on the `--statefile-filename` CLI option, or a default filename when it is empty too. Use `-` for the standard input. Does nothing but warn if the file does not exist. eg: `load_statefile path/to/state.json`.

`load_statefile_dialog`: A specific command to restore the state from a statefile picked with a file dialog. Requires a build with the `tinyfiledialogs` module. No argument.

`save_statefile_to_clipboard`: A specific command to save the current state into the system clipboard. Requires a build with the `clip` module. No argument.

`load_statefile_from_clipboard`: A specific command to restore the state from the system clipboard, reloading the saved files. Requires a build with the `clip` module. No argument.

## Domains

Some [libf3d options](../libf3d/03-OPTIONS.md) define a domain, which is the expected set of values for the option.

A range domain uses `increase` and `decrease` commands. It has inclusive minimum and maximum values, as well as an increment.
`increase` and `decrease` use the increment to increase or decrease and cap at maximum or minimum respectively.

An enum domain uses the `cycle` command. It lists possible values of the option.
`cycle` iterates over the different possible values and loops when reaching the end.

Use an index domain through both `cycle` and `increase`/`decrease` commands.
For `increase`/`decrease`, it behaves like a range domain [0, max] with an increment of 1.
For `cycle`, it behaves like an enum domain containing all possible values between 0 and max.

## Command script (`--command-script`)

F3D can execute commands from a script file using the `--command-script` [CLI option](03-OPTIONS.md). You can automate a sequence of commands by listing them in a plain text file, eg: `f3d --command-script path/to/command_script.txt`.

Example Command Script, with commands separated by new lines and comments supported:

```text
# A comment
roll_camera 90
toggle ui.scalar_bar
print_scene_info # Another comment
increase render.light.intensity
```

## Interactive console

If F3D is built with `F3D_MODULE_UI` support, pressing <kbd>Esc</kbd> opens the console. Type any command in the input field and press <kbd>Enter</kbd> to trigger the command instantly.

Press <kbd>Tab</kbd> to autocomplete the command and display suggestions.

Press <kbd>&uarr;</kbd> and <kbd>&darr;</kbd> to navigate through the command history.

Press <kbd>Esc</kbd> to close the console.

## Command syntax

Command syntax is similar to bash: commands are split by token before processing.

- Tokens are spaces separated, eg: `set scene.up_direction +Z`.
- Tokens can also be quoted to support spaces inside, eg: `set render.hdri.file "/path/to/file with spaces.png"`.
- Supported quotes are `` `'" ``, eg: `set render.hdri.file '/path/to/file with spaces.png'`.
- Put one type of quote inside another, eg: `set render.hdri.file "/path/to/file'with'quotes.png"`.
- Escape quotes and spaces with `\`, eg: `set render.hdri.file /path/to/file\ with\ spaces\ and\ \'quotes\".png`.
- Use `#` for comments. F3D ignores any character after it. Use `\#` to add it verbatim.

> [!NOTE]
> Comments are only supported in command script. In interactive console, `#` and all characters after are handled
> as standard character.

- Escape `\` with another `\`, eg: `set render.hdri.file C:\\path\\to\\windows\\file.png`.
- Escaping any other character has no effect, eg: `set scene.up_direction +\Z` is the same as `+Z`.
- Unfinished quoted section is invalid, eg: `set scene.up_direction "+Z`
- An escape at the end is also invalid, eg: `set scene.up_direction +Z\`
- Option values follow the [option parsing rules](08-PARSING.md).
