#include "settings.h"

#include <windows.h>

#include <cerrno>
#include <cwchar>
#include <cwctype>
#include <iterator>

namespace {
constexpr wchar_t kSettingsSection[] = L"General";

std::wstring readValue(const std::wstring& path, const wchar_t* key) {
    wchar_t text[64]{};
    const DWORD count = GetPrivateProfileStringW(kSettingsSection, key, L"", text,
                                                  static_cast<DWORD>(std::size(text)), path.c_str());
    return count < std::size(text) - 1 ? std::wstring(text, count) : std::wstring{};
}

std::optional<Argb> parseColor(const std::wstring& text) {
    if ((text.size() != 7 && text.size() != 9) || text.front() != L'#') {
        return std::nullopt;
    }
    Argb color = 0;
    for (std::size_t i = 1; i < text.size(); ++i) {
        const wchar_t digit = text[i];
        color <<= 4;
        if (digit >= L'0' && digit <= L'9') {
            color |= static_cast<Argb>(digit - L'0');
        } else if (digit >= L'a' && digit <= L'f') {
            color |= static_cast<Argb>(digit - L'a' + 10);
        } else if (digit >= L'A' && digit <= L'F') {
            color |= static_cast<Argb>(digit - L'A' + 10);
        } else {
            return std::nullopt;
        }
    }
    return text.size() == 7 ? (0xff000000u | color) : color;
}
}

std::optional<int> parseInteger(const wchar_t* text) {
    wchar_t* end = nullptr;
    errno = 0;
    const long value = std::wcstol(text, &end, 10);
    if (end == text || errno == ERANGE || value < std::numeric_limits<int>::min() ||
        value > std::numeric_limits<int>::max()) {
        return std::nullopt;
    }
    while (std::iswspace(*end)) {
        ++end;
    }
    return *end == L'\0' ? std::optional<int>{static_cast<int>(value)} : std::nullopt;
}

std::wstring formatColor(Argb color) {
    wchar_t text[10]{};
    std::swprintf(text, std::size(text), L"#%08x", static_cast<unsigned>(color));
    return text;
}

std::wstring portableSettingsPath() {
    // The module path is absolute and does not depend on the launch directory.
    std::wstring executable(MAX_PATH, L'\0');
    for (;;) {
        const DWORD length = GetModuleFileNameW(nullptr, executable.data(),
                                                static_cast<DWORD>(executable.size()));
        if (!length) {
            return {};
        }
        if (length < executable.size()) {
            executable.resize(length);
            const auto separator = executable.find_last_of(L"\\/");
            return separator == std::wstring::npos ? std::wstring{}
                                                   : executable.substr(0, separator + 1) + L"centerdot.ini";
        }
        executable.resize(executable.size() * 2);
    }
}

Settings loadSettings(const std::wstring& path, bool& hasPosition) {
    Settings settings;
    hasPosition = false;
    if (path.empty()) {
        return settings;
    }

    const auto x = parseInteger(readValue(path, L"x").c_str());
    const auto y = parseInteger(readValue(path, L"y").c_str());
    if (x && y && validCoordinate(*x) && validCoordinate(*y)) {
        settings.x = *x;
        settings.y = *y;
        hasPosition = true;
    }
    const auto size = parseInteger(readValue(path, L"size").c_str());
    if (size && *size >= kMinDotSize && *size <= kMaxDotSize) {
        settings.size = *size;
    }
    settings.contourColor = parseColor(readValue(path, L"contourColor")).value_or(settings.contourColor);
    settings.fillColor = parseColor(readValue(path, L"fillColor")).value_or(settings.fillColor);
    settings.hideWhileRightButtonDown = parseInteger(readValue(path, L"hideWhileRightButtonDown").c_str()) == 1;
    return settings;
}

bool saveSettings(const std::wstring& path, const Settings& settings) {
    if (path.empty()) {
        return false;
    }
    const auto writeValue = [&](const wchar_t* key, const std::wstring& value) {
        return WritePrivateProfileStringW(kSettingsSection, key, value.c_str(), path.c_str()) != FALSE;
    };
    return writeValue(L"x", std::to_wstring(settings.x)) &&
           writeValue(L"y", std::to_wstring(settings.y)) &&
           writeValue(L"size", std::to_wstring(settings.size)) &&
           writeValue(L"contourColor", formatColor(settings.contourColor)) &&
           writeValue(L"fillColor", formatColor(settings.fillColor)) &&
           writeValue(L"hideWhileRightButtonDown", settings.hideWhileRightButtonDown ? L"1" : L"0");
}
