# CatHub

Installs CatEngine versions and opens your projects with the right one. It's a program of its own
(C++, Dear ImGui, GLFW), separate from the engine, for Linux and Windows.

## Installing (Linux)

```
./install.sh deps      # the system packages (asks for sudo)
./install.sh           # builds it; installs a `cathub` command and a desktop entry
```

Without a checkout: `curl -fsSL https://raw.githubusercontent.com/Anythingsoup01/CatHub/main/install.sh | bash`.
`./install.sh update`, `reinstall`, `status` and `uninstall` do what they say; `--help` lists the options.

## Building

```
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/CatHub
```

GLFW and yaml-cpp come from the system when it has them, else they're fetched; Dear ImGui and
nativefiledialog-extended are always fetched. It needs git and CMake at run time, plus what
CatEngine needs to build (see its `install.sh`).

## What it does

- **Installs** (engines):
  - Lists the releases, which are the tags of
    [CatEngine-CPP](https://github.com/Anythingsoup01/CatEngine-CPP).
  - Installs a release, or a branch, by cloning it with its submodules and building it.
  - Can also list an engine you build yourself.
  - Shows each version's `Features.yaml`: its version, its script and build-platform API numbers,
    and every feature it has. A feature is either listed or it isn't, and listed means it works.
- **Install names**: you can install one version more than once, each install with its own build
  platforms. Each install's name is also its folder's: `<version>[-<label>]`, such as `0.1.0`,
  `0.1.0-quest` or `main-local`. The version is the tag without its `v`; the label is yours, in
  lowercase letters, digits, dots and dashes. Names never repeat.
- **Build platforms** (CatBuild-Linux, CatBuild-Android...):
  - You pick them as you install an engine. CatHub grabs each one and builds it against that
    engine, into `<engine>/build/BuildPlatforms/<Name>`.
  - The engine's `Features.yaml` says which ref of each platform works with that version.
  - Each install's page lets you add, update or remove a platform, and flag whether it is
    **Visible**. The editor's Build panel (File > Build) shows only the visible ones. CatHub keeps
    the flags in `BuildPlatforms.yaml` in that folder.
- **Projects**:
  - Makes a new project with `CatEditor --new-project <folder> <name>`, or adds one you have.
  - New projects start from a template: **2D**, **3D** (a lit scene with physics) or **VR Ready**
    (the Vulkan renderer and an XR Rig; engines before XR was built in add the OpenXR package for
    it). Engines older than templates
    (no `Editor.ProjectTemplates` in their `Features.yaml`) make their own default.
  - Opens a project with `CatEditor <Project.catproj>`, run from the engine's folder.
  - Picks the engine itself unless you choose one: the engine whose version saved the project (its
    `.catproj` keeps an `EngineVersion`), else the newest engine.

## Where it keeps things

| | Linux | Windows |
|---|---|---|
| Settings (`Hub.yaml`, window layout) | `~/.config/CatHub` | `%APPDATA%\CatHub` |
| Installed engines | `~/.local/share/CatHub/Engines/<version>` | `%APPDATA%\CatHub\Engines\<version>` |
