# Center Dot

Center Dot is a small native Windows app that draws a click-through dot over the screen. It works with windowed and borderless-windowed games, not exclusive fullscreen.

## Usage

Run `CenterDot.exe`. Right-click the Center Dot icon in the notification area to:

- Show or hide the dot. You can also press **Ctrl+H**.
- **Adjust dot** with the arrow keys. Press **Enter** or uncheck the menu item to stop adjusting.
- **Reset dot** to its default appearance and center it on the primary display.
- Open **Settings** to set the position, size, contour color and fill color.
- **Exit** and save your settings.

## Portable settings

The app reads `centerdot.ini` next to `CenterDot.exe`, regardless of the working directory, and creates or updates it on normal exit. Keep that folder writable and copy the INI alongside the EXE to keep your settings when moving the app. You can reuse an existing Center Dot INI by copying it there while the app is closed.

## Build

On Windows, use CMake 3.20 or newer and a C++17 toolchain (MSVC with the Windows SDK, or MinGW-w64). No third-party runtime DLLs are needed to run the built EXE.

```powershell
cmake -S . -B cmake-build-win32
cmake --build cmake-build-win32 --config Release
ctest --test-dir cmake-build-win32 -C Release --output-on-failure
```

For MinGW-w64 with Ninja, configure with `-G Ninja -DCMAKE_CXX_COMPILER=g++ -DCMAKE_BUILD_TYPE=Release`. Distribute `CenterDot.exe` from the build directory (`Release/` for a multi-config build).
