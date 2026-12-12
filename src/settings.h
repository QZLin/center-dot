#pragma once

#include <cstdint>
#include <limits>
#include <optional>
#include <string>

using Argb = std::uint32_t;

inline constexpr int kMinDotSize = 3;
inline constexpr int kMaxDotSize = 20;

struct Settings {
    // Window top-left in screen pixels, as stored in the INI file.
    int x = 0;
    int y = 0;
    int size = 5;
    Argb contourColor = 0xff000000;
    Argb fillColor = 0xffffffff;
    bool hideWhileRightButtonDown = false;
};

constexpr bool validCoordinate(int value) {
    // Leave room for the window edges and position adjustments.
    return value >= std::numeric_limits<int>::min() + kMaxDotSize &&
           value <= std::numeric_limits<int>::max() - kMaxDotSize;
}

std::wstring portableSettingsPath();
Settings loadSettings(const std::wstring& path, bool& hasPosition);
bool saveSettings(const std::wstring& path, const Settings& settings);
std::optional<int> parseInteger(const wchar_t* text);
std::wstring formatColor(Argb color);
