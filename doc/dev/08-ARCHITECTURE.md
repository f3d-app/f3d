# Architecture

F3D is structured in different parts, interacting with each others and with F3D dependencies.
This architecture is reflected by the directories organisation.

- **application**: the code of the F3D application itself, see below
- cmake: cmake macros and functions, used by the CMake build system
- doc: this very documentation
- examples: examples usage of the libf3d and plugin framework in C++, C, python, java and javascript
- external: dependencies that are included directly in the code
- **library**: the [libf3d](../libf3d/01-OVERVIEW.md) itself, see below
- **plugins**: all the [plugins](../libf3d/06-PLUGINS.md) providing different readers, see below
- resources: all non code, non doc, like icon, configs and such
- testing: all testing related resources, does not contain the test themselves
- **vtkext**: extensions to VTK and related tests, see below
- c: [c bindings](../libf3d/04-LANGUAGE_BINDINGS.md#c) and tests
- python: [python bindings](../libf3d/04-LANGUAGE_BINDINGS.md#python) and tests
- java: [java bindings](../libf3d/04-LANGUAGE_BINDINGS.md#java) and tests
- webassembly: [webassembly/javascript bindings](../libf3d/04-LANGUAGE_BINDINGS.md#javascript) and tests
- winshellext: shell extension for Windows, provide [thumbnails for Windows](../user/12-DESKTOP_INTEGRATION.md#windows)

Here is diagram explaining how some of these parts interact together:

```
   ┌────────────────┐        ┌───────────────┐
   │                │        │               │
   │  application   │◄──uses─┤  winshellext  │
   │                │        │               │ ┌──────────┐
   └───────┬────────┘        └───────────────┘ │          │
           │                              ┌────┤  python  │
           │                              │    │          │
           │                              │    └──────────┘
       depends on                         │    ┌──────────┐
           │                              │    │          │
           │                              ├────┤   java   │
           │         ┌───────────┐        │    │          │
           └────────►│           │        │    └──────────┘
                     │  library  │◄─wraps─┤    ┌──────────┐
      ┌───loads──────┤           │        │    │          │
      │              └─────┬─────┘        ├────┤   wasm   │
      ▼                    │              │    │          │
┌───────────┐              │              │    └──────────┘
│           │          depends on         │    ┌──────────┐
│  plugins  │              │              │    │          │
│           │              ▼              └────┤    c     │
└─────┬─────┘     ┌──────────────────┐         │          │
      │           │      vtkext      │         └──────────┘
      │           ├────────┬─────────┤
     depends─on──►│ public │ private │
                  └────────┴─────────┘
```

## vtkext

`vtkext` contains two [VTK modules](https://docs.vtk.org/en/latest/api/cmake/ModuleSystem.html) that are used extensively in the libf3d. The public one is used in the plugins.

`public` is a VTK module that contains classes and utilities that can be installed as part of the `plugin_sdk` and used by plugins, including externals plugins. `vtkF3DImporter` is a class
that is specifically made for plugin developers to inherit their importers from. The documentation of this module can be found [here](https://f3d.app/docs/next/category/vtkext-api-reference).

`private` is a VTK module that contains many classes and utilities used by the libf3d to provide all features of F3D, especially the rendering, interactions and UI.
A notable class is `vtkF3DRenderer` that is responsible to actually add the different actors in the 3D scene.

Each of these modules also contains [tests](06-TESTING.md#vtkextensions-layer) in the `Testing` directory.

## plugins

`plugins` contains [libf3d plugins](../libf3d/06-PLUGINS.md) that are provided by default in the F3D packages. Each of these plugins correspond to a specific dependency and are named accordingly. Each of these plugins provide access to specific readers for specific formats. Without plugins, F3D and the libf3d would not be able to open any file. These plugins can be loaded statically or dynamically, which makes the dependencies truly optional if needed.

## library

`library` contains the code of the libf3d. It is a C++ library with a very limited API surface and larger, private, implementation.
Most classes in the libf3d are split in two. A public part that contains mostly the public API, and a private part, suffixed "\_impl", that implements that public API
and also contains hidden methods used to communicate between classes, especially in regards to VTK symbols.

Logically, it is structured in 3 parts, `public` which contains the public API header files and are all installed, `private` which contains the implementation classes headers files and `src` that contains the source files of all the classes, public and private.

There is also a dedicated `testing` directory which contains the [unit and functional testing](06-TESTING.md#library-layer) of the libf3d.

It also contains the `options.json` file, which is the file used to generate all [options](../libf3d/03-OPTIONS.md) code.

## application

`application` contains the code of the F3D application itself. It relies of course on the libf3d to implement all the applicative logic.
The most important class in the `F3DStarter` which contains most of the top logic on the application. `F3DOptionsTools` is also notable as it handles most of
the command line options logic.

There is also a dedicated `testing` directory which contains all of the [applicative testing](06-TESTING.md#application-layer) of the F3D application as well as many functional testing of the libf3d.

## Rendering pipeline

Here's a raw overview of the rendering pipeline:

```mermaid
flowchart TB
    Prepass["Depth prepass"]

    subgraph Delegates["Bake passes"]
        direction LR
        Shadow["Shadow"]
        Reflection["Reflection"]
        AO["AO"]
        Blur["Blur"]
    end

    subgraph Framebuffer["Main framebuffer"]
        direction TB
        Background
        Main["Lighting pass (PBR)"]
        DepthPeeling
        Top["Always on top"]
        Background --- Main --- DepthPeeling -.- Top
    end

    Top --> Postprocess --> ColorGrading --- FXAA -.- TwoD --- UI

    FXAA["FXAA"]
    TwoD["2D"]
    UI["UI"]

    subgraph Postprocess["Post process"]
        SSAA["SSAA downsampling"]
        TAA["TAA"]
        FinalShader["Final shader"]
    end

    subgraph ColorGrading["Color grading"]
        ToneMapping["Tone mapping"]
    end

    Prepass depth1@--o Framebuffer
    Blur -.-> Background

    Prepass depth2@--> AO
    Prepass normal1@--> AO

    Prepass normal2@--> Postprocess
    Prepass depth3@--> Postprocess
    Shadow -.-> Main
    Reflection -.-> Main
    AO -.-> Main

    classDef optional stroke-dasharray: 5 5
    class Shadow,Reflection,AO,Blur,FXAA,TAA,ToneMapping,SSAA,FinalShader,DepthPeeling optional

    classDef depth stroke:#e67e22
    class depth1,depth2,depth3 depth

    classDef normal stroke:#27ae60
    class normal1,normal2 normal
```

- A dashed node/edge means it's optional.
- A directional arrow means the result is passed as texture input.
- A simple line means it's sequential.
- A circle edge means the result is attached to the framebuffer and reused.
- An orange line indicates a depth buffer.
- A green line indicated octohedrally encoded normals.

## Other f3d-app repositories

Although almost everything is contained in the [f3d-app/f3d](https://github.com/f3d-app/f3d) repository, other repositories in the [f3d-app](https://github.com/f3d-app) organisation are handling certains specific tasks in the F3D ecosystem.

- The [f3d-superbuild](https://github.com/f3d-app/f3d-superbuild) handles the packaging and the creation of the binaries provided in the [releases page](https://github.com/f3d-app/f3d/releases).
- [f3d-website](https://github.com/f3d-app/f3d-website) contains the website generated from our documentation and deployed [here](https://f3d.app) as well as our [webviewer](https://f3d.app/viewer).
- A collection of actions: [sccache-setup](https://github.com/f3d-app/sccache-setup-action), [lfs-data-cache](https://github.com/f3d-app/lfs-data-cache-action) and [install-mesa-windows](https://github.com/f3d-app/install-mesa-windows-action) used by the CI of F3D
- A collection of [docker files](https://github.com/f3d-app/f3d-docker-images) used for generating docker images used by the CI of F3D
