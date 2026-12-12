#pragma once

#include <windows.h>

#include <functional>

#include "settings.h"

using SettingsApplier = std::function<bool(const Settings&)>;

bool drawDot(HWND window, const Settings& settings);
void editSettings(HINSTANCE instance, HWND owner, const Settings& settings, const SettingsApplier& apply);
