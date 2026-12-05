<h1 align="center"><img src="images/readme/jasperengine-header.svg" alt="JasperEngine" height="140"></h1>

<p align="center">
  <strong>Make 2D and 3D games in a Unity-style editor, script them in Lua or C++,<br> and ship them to desktop, mobile and the web.</strong>
</p>

<p align="center">
  <a href="https://github.com/Arakuma-Studio/JasperEngine/actions/workflows/ci.yml?query=branch%3Amain+event%3Apush"><img alt="CI" src="https://github.com/Arakuma-Studio/JasperEngine/actions/workflows/ci.yml/badge.svg?branch=main&event=push"></a>
  <a href="../LICENSE"><img alt="License: MIT" src="https://img.shields.io/badge/license-MIT-blue.svg"></a>
  <a href="#platforms"><img alt="Platforms: Windows, Linux, macOS, Android, iOS, Web" src="https://img.shields.io/badge/platforms-Windows%20%7C%20Linux%20%7C%20macOS%20%7C%20Android%20%7C%20iOS%20%7C%20Web-informational.svg"></a>
  <a href="mcp/README.md"><img alt="MCP server for AI agents" src="https://img.shields.io/badge/AI%20agents-MCP%20server-8a5cf6.svg"></a>
  <a href="https://namespace.so/github-actions/?utm_source=oss&utm_campaign=jasperengine"><img alt="CI powered by Namespace" src="https://namespace.so/oss/badge.svg"></a>
</p>

<p align="center">
  <a href="#why-jasperengine">Why JasperEngine</a> ·
  <a href="#features">Features</a> ·
  <a href="#getting-started">Getting started</a> ·
  <a href="#documentation">Documentation</a> ·
  <a href="#contributing">Contributing</a> ·
  <a href="README-jasperengine.es.md">Español</a>
</p>

<p align="center">
  <img src="images/readme/hero.webp" alt="The JasperEngine editor: Hierarchy, Scene view, Inspector, Project and Console around a lit 3D scene" width="100%">
</p>

<p align="center">
  <a href="https://github.com/Arakuma-Studio/JasperEngine/releases?q=nightly&expanded=true"><img alt="Download the latest nightly build" src="https://img.shields.io/github/v/release/Arakuma-Studio/JasperEngine?include_prereleases&sort=date&display_name=tag&filter=nightly-*&label=Download&style=for-the-badge&color=2ea44f"></a>
  <br>
  <sub>Windows (.zip) · macOS (.dmg, signed and notarized) · Linux (.AppImage or .zip)</sub>
</p>

> [!NOTE]
> JasperEngine is in active development. The downloads are nightly builds of `main`, previews rather than stable releases. Formats are versioned and migrated, so projects keep opening as the engine moves.

## Why JasperEngine

- **Feels like Unity.** Hierarchy, Inspector, Project, Console, Scene and Game views, Prefabs, the menus and the shortcuts you already know, with undo on every edit. Names follow Unity's, and [a glossary](unity-glossary.md) maps the rest.
- **One engine for 2D and 3D.** Sprites, tilemaps and 2D lights with normal maps, or PBR meshes, terrain and cascaded shadows: one editor and one runtime for both.
- **Lua or C++, your choice.** Both get Unity's MonoBehaviour lifecycle, coroutines and collision callbacks. Lua needs no compile step; C++ compiles into the game.
- **Runs everywhere.** Six export targets on five graphics backends through [sokol-gfx](https://github.com/floooh/sokol): no compute shaders, no SSBOs, nothing a phone or a browser lacks.
- **Mobile and web first.** Features are budgeted for phones and WebGL2 before desktops, and a feature that is off costs nothing on the CPU or the GPU.
- **Ready for AI agents.** The editor is an [MCP server](mcp/README.md) with 340+ tools: an agent builds scenes, writes scripts, plays the game and takes screenshots in the real editor.

## Features

<table>
  <tr>
    <td width="50%"><img src="images/readme/animator.webp" alt="A humanoid running in the Scene view above the Animator window's state graph"><br><sub><b>Animator Controllers</b>: states, blend trees and layers, on any humanoid</sub></td>
    <td width="50%"><img src="images/readme/title-designer.webp" alt="The Title Designer window with a chrome title and a lens flare"><br><sub><b>Title Designer</b>: metal, bevels, glows and lens flares, baked to textures</sub></td>
  </tr>
  <tr>
    <td width="50%"><img src="images/readme/html-ui.webp" alt="A game's main menu written in HTML and CSS"><br><sub><b>Game UI in HTML and CSS</b>, wired in Lua, drawn by the engine itself</sub></td>
    <td width="50%"><img src="images/readme/code-editor.webp" alt="The built-in code editor with the Lua script behind that menu"><br><sub><b>Lua and C++</b> in the built-in code editor: here, the script behind that menu</sub></td>
  </tr>
  <tr>
    <td colspan="2"><img src="images/readme/lights-2d.webp" alt="Three coloured 2D lights on a normal-mapped brick wall"><br><sub><b>2D lights and normal maps</b>: each brick catches the light from its side</sub></td>
  </tr>
</table>

| Area | Highlights |
| --- | --- |
| **Editor** | Unity-style panels and Prefab variants · [Animation window](animation-clips.md) and [Animator](animator.md) · [Particle Effect](editor/particle-effect.md), [Visual Effect Designer](editor/visual-effect-designer.md), [Procedural Material](editor/procedural-material.md) and [Title Designer](editor/title-designer.md) windows · [Profiler](profiling.md) · [Git and Subversion](editor/version-control.md) built in · [hot reload](hot-reload.md) of files changed outside the editor |
| **Rendering** | PBR with cascaded and soft [shadows](rendering/shadows.md) · [baked lighting](baked-lighting.md) with animated light effects · sky IBL, SSAO, [SSR and reflection probes](rendering/reflections.md) · height and volumetric fog, volumetric clouds · a mobile-first [post-processing](mcp/guide/post-processing.md) stack · [40+ ready-made shaders](shaders/README.md) and custom ones · mesh [LOD](lod.md) with cross-fade |
| **2D** | [Sprites](sprites.md) and [Aseprite](aseprite.md) import · [tilemaps](tilemaps.md): rectangle, isometric, hex, autotiling · 2D lights, normal maps and shadow casters · a [pixel-perfect camera](pixel-art.md) |
| **World building** | [Terrain](terrain.md) with sculpting, clipmap LOD, grass and trees · [voxel volumes](voxels.md) for caves and digging · [splines](mcp/guide/splines.md) for roads, walls and rivers · [navigation](navigation.md): navmeshes, crowds, grid A* |
| **Animation** | [Animation Clips](animation-clips.md), also from glTF and FBX models · Animator state machines, layers and Avatar Masks · humanoid retargeting · [pose-to-pose animation](pose-animation.md) · [GPU crowds](vertex-animation.md) with vertex animation · lattice deformers · tweens |
| **Physics** | [Box2D and Jolt](mcp/guide/physics.md) · Unity's Rigidbody fields, joints and collision callbacks · ragdolls · placing objects with physics in the editor |
| **UI** | [HTML and CSS UI](mcp/guide/html-ui.md) with flexbox, grid and Lua · a [Unity-style component UI](mcp/guide/ui.md) with Canvas Scaler · multi-touch and on-screen sticks · [safe areas](mcp/guide/safe-area.md) |
| **Audio and video** | [Audio Mixer](mcp/guide/audio.md) with effects and snapshots · 3D sound · a built-in library of CC0 sounds · a [Video Player](mcp/guide/video.md) (WebM AV1 everywhere, MP4 through the platform) |
| **Scripting** | [Lua 5.4](mcp/guide/lua-api.md) and [C++](mcp/guide/cpp-scripting.md) · coroutines, timers, `PlayerPrefs`, JSON, saves · [HTTP](mcp/guide/networking.md) · [native calls](mcp/guide/native-bridge.md) to Java, Kotlin, Swift, Objective-C and JavaScript |
| **Export** | One Build Settings window for every target · a [prebuilt player](shipping.md) that needs no compiler, or a compiled CMake project |
| **Tooling and AI agents** | [MCP server](mcp/README.md) and [tool reference](mcp/TOOLS.md) · every tool from a shell with [`jasperengine-editor call`](mcp/cli.md) · headless runs · an on-device [debug console](mcp/guide/debugging.md) |

The full list, with what each feature does, is in **[docs/features.md](features.md)**.

## Platforms

| | Windows | Linux | macOS | Android | iOS | Web |
| --- | :---: | :---: | :---: | :---: | :---: | :---: |
| **Editor** | ✓ | ✓ | ✓ | | | |
| **Games** | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ |
| **Graphics** | D3D11, OpenGL, Vulkan | OpenGL, GLES3, Vulkan | Metal, OpenGL, Vulkan | GLES3 | Metal | WebGL2 |

## Getting started

[Download the editor](https://github.com/Arakuma-Studio/JasperEngine/releases?q=nightly&expanded=true) from the latest nightly and open it:

- **Windows:** unzip and run `jasperengine-editor.exe`. The build is not code-signed yet, so SmartScreen may ask you to confirm.
- **macOS:** open the `.dmg` and drag JasperEngine to Applications.
- **Linux:** make the `.AppImage` executable and run it, or unzip the `.zip`.

Or build it from source. On Linux, Docker is all the build needs. Build the editor, then open it:

```bash
tools/build.sh linux
build/linux/editor-install/bin/jasperengine-editor
```

The Project Hub creates a project from a template (3D, 2D, 2D Pixel Art, UI). A script is a Lua table with Unity's lifecycle:

```lua
-- Mover.lua: arrow keys, WASD or a gamepad stick move the GameObject
local Mover = {
    properties = {
        { name = "speed", displayName = "Speed", type = "float", default = 5.0 },
    }
}

function Mover:init()
    self.go = GameObject(self.scene, self.entity)
    RegisterEngineEvent(self, "onUpdate")
end

function Mover:onUpdate()
    local move = Input.getVector("Horizontal", "Vertical")
    local p = self.go.position
    self.go.position = Vector3(p.x + move.x * self.speed * Time.deltaTime, p.y,
                               p.z - move.y * self.speed * Time.deltaTime)
end

return Mover
```

<details>
<summary><b>More build targets, and building without Docker</b></summary>

`tools/build.sh` builds inside the images under `docker/` and writes to `build/<target>/`:

```bash
tools/build.sh linux        # the editor and the engine sample project
tools/build.sh web          # the engine sample project, Emscripten
tools/build.sh android      # the engine sample project as an APK
tools/build.sh unit-tests   # the engine and editor unit tests
tools/build.sh shell linux  # a shell inside the Linux build image
```

Without Docker, every platform needs a C++20 compiler (GCC 11, Clang 16, Apple Clang 15 from Xcode 15 or MSVC 19.30 from Visual Studio 2022, or newer), CMake 3.27 or newer and Python 3. `CMakePresets.json` and `engine/CMakePresets.json` hold the standard configurations for IDEs.

**Linux** (Ubuntu 26.04; on 22.04 get CMake from apt.kitware.com, see `docker/linux.Dockerfile`):

```bash
sudo apt-get install -y --no-install-recommends \
  build-essential cmake git ninja-build pkg-config python3 \
  libx11-dev libxcursor-dev libxi-dev libxrandr-dev \
  libgl1-mesa-dev libwayland-dev wayland-protocols \
  libdbus-1-dev

cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --target jasperengine-editor
./build/jasperengine-editor
```

**macOS** (Xcode Command Line Tools):

```bash
brew install cmake ninja
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --target jasperengine-editor
open build/JasperEngine.app
```

**Windows** (Visual Studio 2022 or newer with *Desktop development with C++* and *C++ CMake tools for Windows*), from a Developer PowerShell:

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --target jasperengine-editor jasperengine-editor-cmd
build\Release\jasperengine-editor.exe
```

`jasperengine-editor-cmd` is the console build of the editor, for command-line automation; it is not in the default build. C++ scripts played inside the editor must be built with an MSVC-compatible toolchain of the same architecture.

**Vulkan editor** (Windows or Linux): install the Vulkan SDK and add `-DGRAPHIC_BACKEND=vulkan` to the configure command, in a separate build directory. OpenGL is the default editor backend on Windows and Linux; macOS uses Metal.

`cmake --install build --prefix dist` makes a redistributable install tree on any platform.

</details>

## Documentation

- **[Features](features.md)**: everything the engine does, in one list.
- **[Shipping games](shipping.md)**: Build Settings, the prebuilt player and each platform.
- **[Lua API](mcp/guide/lua-api.md)** and **[C++ scripting](mcp/guide/cpp-scripting.md)**: the scripting references.
- **[Unity glossary](unity-glossary.md)**: Unity's names and their JasperEngine equivalents.
- **[MCP server](mcp/README.md)**: connecting Claude Code, Codex, Cursor or any MCP client to the editor.
- **[Keyboard shortcuts](editor/keyboard-shortcuts.md)**: every editor shortcut.
- **[Testing](testing.md)**: every test suite, and how CI runs them.

## Contributing

Bug reports and pull requests are welcome. Read [CONTRIBUTING.md](CONTRIBUTING.md) first, then [AGENTS.md](AGENTS.md), the rules every engine contributor follows, human or agent. Report bugs in the [issue tracker](https://github.com/Arakuma-Studio/JasperEngine/issues), with the steps, the platform and the graphics backend.

## Credits and license

JasperEngine is based on [Doriax](https://github.com/doriaxengine/doriax) by Eduardo Doria and contributors. See [NOTICE.md](../NOTICE.md) for the fork and every bundled library.

**CI sponsor:** CI runs on [Namespace](https://namespace.so).

JasperEngine is released under the [MIT License](../LICENSE). Bundled third-party libraries keep their own licenses.
