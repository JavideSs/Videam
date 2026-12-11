# Videam

Videam is a desktop application for composing video, audio, and subtitle streams from media files.

![screen](demo.png)

---

## Features
- Preview a composition and export it to Matroska using stream copy.
- Reorder source files and composition tracks.
- Set default tracks and edit track titles and languages.
- Save and reopen projects.

---

## Build

The provided CMake preset targets Windows with MSYS2 UCRT64.

### Requirements
- [MSYS2](https://www.msys2.org/) UCRT64 with GCC, CMake 3.25 or newer, Ninja, pkgconf, and gettext tools.
- [vcpkg](https://github.com/microsoft/vcpkg), with `VCPKG_ROOT` set to its installation directory.

Set `VCPKG_ROOT` once in PowerShell, replacing the path with your vcpkg installation directory:

```powershell
[Environment]::SetEnvironmentVariable("VCPKG_ROOT", "C:\path\to\vcpkg", "User")
```

Start the MSYS2 UCRT64 terminal:

```powershell
& "C:\msys64\msys2_shell.cmd" -defterm -here -no-start -ucrt64
```

Install the MSYS2 tools:

```sh
pacman -S --needed \
    mingw-w64-ucrt-x86_64-toolchain \
    mingw-w64-ucrt-x86_64-cmake \
    mingw-w64-ucrt-x86_64-ninja \
    mingw-w64-ucrt-x86_64-pkgconf \
    mingw-w64-ucrt-x86_64-gettext-tools
```

Configure and build. CMake uses `vcpkg.json` to install FFmpeg and wxWidgets automatically:

```sh
cmake --fresh --preset windows-gcc
cmake --build --preset windows-gcc
```

Run the application:

```sh
./build/windows-gcc/Videam.exe
```

---

## Feedback

Your feedback is most welcomed by filling a
[new issue](https://github.com/JavideSs/Videam/issues/new).

---

Author:  
Javier Mellado Sánchez  
2026
