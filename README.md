# Tung's Maze

A cross-platform SDL2 port of the original C ASCII-rendered 3D maze game.

## Current port

- SDL2 window, keyboard, relative mouse look, resize handling, and frame timing.
- SDL2_ttf with a bundled fixed-width DejaVu font for the ASCII display.
- SDL2_mixer MP3 playback; ambience receives a live 5-bit/sample-hold effect, while the jumpscare stays uncrushed.
- Original maze generation, player movement/collision, enemy BFS pathfinding, difficulty levels, OBJ model rendering, rotating star exit, win/death states, and respawn behavior are retained.
- No X11, process-spawning audio player, or POSIX-only string/file routines are required.

## Required game assets

Copy these files from your original game into `assets/`:

```text
assets/Tung.obj
assets/ambience.mp3
assets/jumpscare.mp3
```

`DejaVuSansMono.ttf` and its license are already included. If `Tung.obj` is missing, the game uses the built-in cube fallback. If either MP3 is missing or cannot be decoded, the game still runs without that sound.

> The C source upload did not include `Tung.obj`, `ambience.mp3`, or `jumpscare.mp3`, so they are not present in this source package. Add them before creating a public release.

## Dependencies

- SDL2
- SDL2_ttf
- SDL2_mixer built with MP3 decoding support (the CI recipe enables `mpg123` on Windows; Linux/macOS builds install `mpg123`).
- CMake 3.21 or newer and a C11 compiler.

### Ubuntu / Debian

```bash
sudo apt update
sudo apt install build-essential cmake pkg-config \
  libsdl2-dev libsdl2-ttf-dev libsdl2-mixer-dev libmpg123-dev
```

### macOS (Homebrew)

```bash
brew install cmake sdl2 sdl2_ttf sdl2_mixer mpg123
```

### Windows

Install Visual Studio 2022 with the Desktop development with C++ workload, CMake, and vcpkg. Then:

```powershell
vcpkg install sdl2:x64-windows sdl2-ttf:x64-windows "sdl2-mixer[mpg123]:x64-windows"
```

## Build locally

### Linux / macOS

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

### Windows (vcpkg)

```powershell
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release `
  -DCMAKE_TOOLCHAIN_FILE="$env:VCPKG_INSTALLATION_ROOT/scripts/buildsystems/vcpkg.cmake" `
  -DVCPKG_TARGET_TRIPLET=x64-windows
cmake --build build --config Release
```

The executable and a copy of `assets/` are placed together by the build. Use `build/TungsMaze` on Linux/macOS, or `build/Release/TungsMaze.exe` with Visual Studio generators on Windows (the exact output directory depends on the generator).

Controls:

- `W`, `A`, `S`, `D`: move
- Mouse: look (relative mouse mode)
- `1`, `2`, `3`: Easy, Normal, Hard
- `R`: reset the player position
- `Space`: respawn after dying
- `Q` or `Esc`: quit

## Cross-platform releases

Push a version tag to trigger `.github/workflows/release.yml`:

```bash
git tag v1.0.0
git push origin v1.0.0
```

The workflow builds Windows x64, macOS, and Linux x86_64 packages, then attaches them to a GitHub Release. The Linux package is an AppImage, the macOS package is a `.app` inside a ZIP, and Windows is a portable ZIP containing the executable and runtime DLLs.

If `Tung.obj` is stored with Git LFS, ensure it is tracked in `assets/` and included in the repository before tagging. The release workflow checks out LFS objects.

## Notes before publishing

- The macOS build is an unsigned app bundle. Without Apple Developer ID signing and notarization, macOS may show a security warning; users can still open it through Finder's Open command.
- Make sure you have the rights to redistribute the OBJ model, audio, and font assets.
- No project license was included in the uploaded C source. Choose and add a license before inviting external contributions; do not assume the DejaVu font license also licenses the game code.
# tung-smaze
