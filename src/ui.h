#pragma once

#include <windows.h>

#include "settings.h"

bool drawDot(HWND window, const Settings& settings);
bool editSettings(HINSTANCE instance, HWND owner, Settings& settings);
