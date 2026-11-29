# Nebularis

A real-time 2D SPH fluid simulation with a glass-style UI: set up scenes, color particles dynamically,
and record videos or CSV data.

## Download and run

Grab the latest build from the **Releases** page. Everything is inside one file; there is nothing else to install
(you only need a GPU with a Vulkan driver, which most machines already have).

| Platform | File | How to run |
|---|---|---|
| Windows | `Nebularis-<version>-windows-setup.exe` | Run the installer, or unzip `…-windows-x86_64.zip` and double-click `Nebularis.exe` |
| Linux | `Nebularis-<version>-x86_64.AppImage` | `chmod +x` it, then double-click or run it |
| Linux (folder) | `Nebularis-<version>-linux-x86_64.tar.gz` | Extract and run `./Nebularis` |

Video recording uses the `ffmpeg` bundled next to the app (falling back to one on your PATH).
Presets, `recordings/` and `data/` are saved next to the executable (next to the `.AppImage` file on Linux).

## Build from source

Needs CMake 3.20+, a C++20 compiler, the Vulkan headers and `glslc`, plus SDL3 (system package) for a normal build.

```
cmake -S source -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

Options:

- `-DNEBULARIS_STATIC=ON` builds SDL3 from source and links it and the C++ runtime statically (a self-contained exe).
- `-DNEBULARIS_PORTABLE=ON` targets a baseline x86-64 CPU instead of `-march=native`, so the binary runs on other machines.

Shaders and the UI font are compiled into the executable, so the binary has no files to keep next to it.

## Making a release

- **Automatically:** push a version tag (`git tag v1.0.0 && git push --tags`). The `release` GitHub Actions workflow builds
  the Linux AppImage and tar.gz and the Windows zip and installer (each with ffmpeg bundled) and attaches them to a GitHub Release.
- **Locally on Linux:** `source/packaging/make-linux-release.sh 1.0.0` writes the AppImage and tar.gz to `source/dist/`.

The bundled ffmpeg builds are GPL-licensed (they include x264); the license text ships in the download. Set
`SKIP_FFMPEG=1` when running the Linux script to leave ffmpeg out.
