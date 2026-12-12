# Center Dot

Center Dot is a small native Windows app that draws a click-through dot over the screen. It works with windowed and borderless-windowed games, not exclusive fullscreen.

## Usage

Run `CenterDot.exe`. Only one copy runs per Windows session; duplicate launches exit silently.

Right-click the Center Dot icon in the notification area to:

- Show or hide the dot. You can also press **Ctrl+H**.
- **Adjust dot** with the arrow keys. Press **Enter** or uncheck the menu item to stop adjusting.
- **Reset dot** to its default appearance and center it on the primary display.
- Open **Settings** to set the position, size, contour color and fill color. **Apply** updates the dot without closing Settings; **OK** applies and closes. **Cancel** discards only edits that have not been applied.
- Enable **Hide dot while holding the right mouse button** in Settings to hide the dot until you release the button. This is off by default and does not override a manual hide.
- **Exit** and save your settings.

## Portable settings

The app reads `centerdot.ini` next to `CenterDot.exe`, regardless of the working directory, and creates or updates it on normal exit. Keep that folder writable and copy the INI alongside the EXE to keep your settings when moving the app. You can reuse an existing Center Dot INI by copying it there while the app is closed.

## Build

### MinGW-w64 (recommended)

Use x64 MinGW-w64 GCC, CMake 3.20 or newer, and Ninja. With MSYS2, run this in the **UCRT64** shell to install the toolchain:

```sh
pacman -S --needed mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-ninja
```

Run these commands from the repository root:

```sh
cmake --preset mingw-release
cmake --build --preset mingw-release --parallel
ctest --preset mingw-release
```

Distribute `cmake-build-mingw/CenterDot.exe` on its own; no third-party runtime DLLs are needed.

### MSVC (fallback)

With Visual Studio's **Desktop development with C++** workload, the Windows SDK, and CMake 3.20 or newer:

```powershell
cmake -S . -B cmake-build-msvc -A x64
cmake --build cmake-build-msvc --config Release --parallel
ctest --test-dir cmake-build-msvc -C Release --output-on-failure
```

The fallback executable is `cmake-build-msvc/Release/CenterDot.exe`.

### GitHub Actions

The [Windows build workflow](.github/workflows/windows-build.yml) builds and tests MinGW on pushes and pull requests targeting `master` or `main`. Download the EXE from the run's `CenterDot-Windows-x64-MinGW` artifact. For the fallback, run the workflow manually with **Also build the MSVC fallback** checked.
