#include "settings.h"

#include <windows.h>

#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace fs = std::filesystem;

namespace {
constexpr wchar_t kTestIni[] = L"centerdot-\u6d4b\u8bd5.ini";

struct ScratchDirectory {
    fs::path path = fs::temp_directory_path() /
        (L"centerdot-test-" + std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(GetTickCount64()));

    ScratchDirectory() {
        if (!fs::create_directory(path)) {
            throw std::runtime_error("Could not create scratch directory");
        }
    }
    ~ScratchDirectory() {
        std::error_code ignored;
        fs::remove(path / kTestIni, ignored);
        fs::remove(path, ignored);
    }
};

void check(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}
}

int main() try {
    const ScratchDirectory scratch;
    const auto cwd = fs::current_path();
    const fs::path portablePath = portableSettingsPath();
    fs::current_path(scratch.path);
    const fs::path pathFromOtherDirectory = portableSettingsPath();
    fs::current_path(cwd);
    check(portablePath.is_absolute() && portablePath.filename() == L"centerdot.ini" &&
          portablePath == pathFromOtherDirectory && portablePath.parent_path() != scratch.path,
          "Portable path changed with the working directory");

    const auto path = (scratch.path / kTestIni).native();
    bool hasPosition = true;
    const auto defaults = loadSettings(path, hasPosition);
    check(!hasPosition && !fs::exists(path) && defaults.size == 5 &&
          defaults.contourColor == 0xff000000 && defaults.fillColor == 0xffffffff &&
          !defaults.hideWhileRightButtonDown,
          "Missing INI did not use defaults");

    Settings changed{-24, 700, 20, 0xbd123456, 0xff11aa22, true};
    check(saveSettings(path, changed) && fs::exists(path), "Could not create portable INI at a Unicode path");
    const auto restored = loadSettings(path, hasPosition);
    check(hasPosition && restored.x == changed.x && restored.y == changed.y && restored.size == changed.size &&
          restored.contourColor == changed.contourColor && restored.fillColor == changed.fillColor &&
          restored.hideWhileRightButtonDown,
          "Portable INI did not preserve position, size, colors and right-button hiding");

    changed.hideWhileRightButtonDown = false;
    check(saveSettings(path, changed) && !loadSettings(path, hasPosition).hideWhileRightButtonDown,
          "Disabling right-button hiding did not persist");

    {
        std::ofstream ini(scratch.path / kTestIni, std::ios::binary | std::ios::trunc);
        ini << "[General]\nx=350\ny=240\nsize=7\ncontourColor=#ff101010\nfillColor=#ABCDEF\n";
        ini.close();
        check(ini.good(), "Could not write legacy-format INI");
    }
    const auto legacy = loadSettings(path, hasPosition);
    check(hasPosition && legacy.x == 350 && legacy.y == 240 && legacy.size == 7 &&
          legacy.contourColor == 0xff101010 && legacy.fillColor == 0xffabcdef && !legacy.hideWhileRightButtonDown,
          "Existing Center Dot INI format did not load");

    {
        std::ofstream ini(scratch.path / kTestIni, std::ios::binary | std::ios::trunc);
        ini << "[General]\nx=44junk\ny=1\nsize=200\ncontourColor=#nothex!\nfillColor=#88112233\n"
               "hideWhileRightButtonDown=2\n";
        ini.close();
        check(ini.good(), "Could not write invalid-value fixture");
    }
    const auto invalid = loadSettings(path, hasPosition);
    check(!hasPosition && invalid.size == defaults.size && invalid.contourColor == defaults.contourColor &&
          invalid.fillColor == 0x88112233 && !invalid.hideWhileRightButtonDown,
          "Invalid values did not fall back independently");
    check(!saveSettings((scratch.path / L"absent" / kTestIni).native(), changed),
          "Save did not report an inaccessible path");
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
