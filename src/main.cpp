#include "ui.h"
#include "resource.h"

#include <commctrl.h>
#include <shellapi.h>
#include <windowsx.h>

#include <iterator>

namespace {
constexpr wchar_t kTitle[] = L"Center Dot";
constexpr wchar_t kWindowClass[] = L"CenterDot.Overlay";
constexpr UINT kTrayMessage = WM_APP + 1;
constexpr UINT kArrowMessage = WM_APP + 2;
constexpr UINT kTrayId = 1;
constexpr int kToggleHotkey = 1;

enum MenuCommand : UINT {
    kToggle = 2001,
    kAdjust,
    kReset,
    kSettings,
    kAbout,
    kExit,
};

void centerDot(Settings& settings) {
    RECT workArea{};
    if (!SystemParametersInfoW(SPI_GETWORKAREA, 0, &workArea, 0)) {
        workArea.right = GetSystemMetrics(SM_CXSCREEN);
        workArea.bottom = GetSystemMetrics(SM_CYSCREEN);
    }
    settings.x = workArea.left + (workArea.right - workArea.left) / 2 - settings.size / 2;
    settings.y = workArea.top + (workArea.bottom - workArea.top) / 2 - settings.size / 2;
}

bool onDisplay(const Settings& settings) {
    const RECT bounds{settings.x, settings.y, settings.x + settings.size, settings.y + settings.size};
    return MonitorFromRect(&bounds, MONITOR_DEFAULTTONULL) != nullptr;
}

// Only used while Adjust dot is active. Movement keys still reach the foreground app.
HWND adjustmentWindow = nullptr;

LRESULT CALLBACK adjustKeyboard(int code, WPARAM event, LPARAM data) {
    if (code == HC_ACTION && event == WM_KEYDOWN && adjustmentWindow) {
        const auto key = reinterpret_cast<const KBDLLHOOKSTRUCT*>(data)->vkCode;
        switch (key) {
        case VK_LEFT:
        case VK_RIGHT:
        case VK_UP:
        case VK_DOWN:
        case VK_RETURN:
            PostMessageW(adjustmentWindow, kArrowMessage, key, 0);
            break;
        }
    }
    return CallNextHookEx(nullptr, code, event, data);
}

int showError(const wchar_t* text) {
    MessageBoxW(nullptr, text, kTitle, MB_OK | MB_ICONERROR);
    return 1;
}

class CenterDot {
public:
    explicit CenterDot(HINSTANCE instance) : instance_(instance) {}
    int run();

private:
    static LRESULT CALLBACK windowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
    LRESULT onMessage(UINT message, WPARAM wParam, LPARAM lParam);
    NOTIFYICONDATAW trayData() const;
    void addTrayIcon();
    void notify(const wchar_t* text) const;
    void showMenu(POINT position);
    void onCommand(UINT command);
    void toggleVisibility();
    void syncVisibilityTracking();
    void refreshVisibility();
    void startAdjusting();
    void stopAdjusting();
    void moveDot(WPARAM key);
    bool applySettings(const Settings& settings);

    static constexpr UINT_PTR kRightButtonTimer = 1;
    static constexpr UINT kRightButtonPollIntervalMs = 15;

    HINSTANCE instance_;
    HWND window_ = nullptr;
    HICON icon_ = nullptr;
    HHOOK adjustmentHook_ = nullptr;
    UINT taskbarCreated_ = 0;
    bool hotkeyRegistered_ = false;
    bool trayVersion4_ = false;
    bool settingsOpen_ = false;
    bool visibleByUser_ = true;
    bool rightButtonTimerActive_ = false;
    Settings settings_;
    std::wstring settingsPath_;
};

int CenterDot::run() {
    settingsPath_ = portableSettingsPath();
    if (settingsPath_.empty()) {
        return showError(L"Could not locate the directory containing CenterDot.exe.");
    }
    bool hasPosition = false;
    settings_ = loadSettings(settingsPath_, hasPosition);
    if (!hasPosition || !onDisplay(settings_)) {
        centerDot(settings_);
    }

    const INITCOMMONCONTROLSEX controls{sizeof(INITCOMMONCONTROLSEX), ICC_BAR_CLASSES};
    if (!InitCommonControlsEx(&controls)) {
        return showError(L"Could not initialize Windows common controls.");
    }
    taskbarCreated_ = RegisterWindowMessageW(L"TaskbarCreated");
    icon_ = LoadIconW(instance_, MAKEINTRESOURCEW(IDI_CENTERDOT));
    WNDCLASSEXW windowClass{};
    windowClass.cbSize = sizeof(windowClass);
    windowClass.lpfnWndProc = windowProc;
    windowClass.hInstance = instance_;
    windowClass.hIcon = icon_;
    windowClass.hIconSm = icon_;
    windowClass.lpszClassName = kWindowClass;
    if (!RegisterClassExW(&windowClass) ||
        !CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_LAYERED | WS_EX_TRANSPARENT |
                             WS_EX_NOACTIVATE,
                         kWindowClass, kTitle, WS_POPUP, settings_.x, settings_.y,
                         settings_.size, settings_.size, nullptr, nullptr, instance_, this)) {
        return showError(L"Could not create the crosshair window.");
    }
    if (!drawDot(window_, settings_)) {
        DestroyWindow(window_);
        return showError(L"Could not draw the crosshair window.");
    }

    addTrayIcon(); // If Explorer is not ready, TaskbarCreated will retry.
    syncVisibilityTracking();
    hotkeyRegistered_ = RegisterHotKey(window_, kToggleHotkey, MOD_CONTROL | MOD_NOREPEAT, 'H') != FALSE;
    if (!hotkeyRegistered_) {
        notify(L"Ctrl+H is unavailable. Use the tray menu to show or hide the dot.");
    }

    MSG message{};
    BOOL result;
    while ((result = GetMessageW(&message, nullptr, 0, 0)) > 0) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    if (result == -1) {
        DestroyWindow(window_);
        return showError(L"The Windows message loop failed.");
    }
    if (!saveSettings(settingsPath_, settings_)) {
        const auto error = L"Could not save settings. Keep CenterDot.exe in a writable folder.\n\n" + settingsPath_;
        return showError(error.c_str());
    }
    return static_cast<int>(message.wParam);
}

LRESULT CALLBACK CenterDot::windowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    if (message == WM_NCCREATE) {
        auto* self = static_cast<CenterDot*>(reinterpret_cast<CREATESTRUCTW*>(lParam)->lpCreateParams);
        self->window_ = window;
        SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    }
    auto* self = reinterpret_cast<CenterDot*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    return self ? self->onMessage(message, wParam, lParam) : DefWindowProcW(window, message, wParam, lParam);
}

LRESULT CenterDot::onMessage(UINT message, WPARAM wParam, LPARAM lParam) {
    if (taskbarCreated_ && message == taskbarCreated_) {
        addTrayIcon();
        return 0;
    }
    switch (message) {
    case WM_NCHITTEST:
        return HTTRANSPARENT;
    case WM_MOUSEACTIVATE:
        return MA_NOACTIVATE;
    case WM_HOTKEY:
        if (wParam == kToggleHotkey) {
            toggleVisibility();
        }
        return 0;
    case kTrayMessage: {
        const UINT event = LOWORD(lParam);
        if ((trayVersion4_ && (event == WM_CONTEXTMENU || event == NIN_KEYSELECT)) ||
            (!trayVersion4_ && event == WM_RBUTTONUP)) {
            POINT position{GET_X_LPARAM(wParam), GET_Y_LPARAM(wParam)};
            if (!trayVersion4_ || (position.x == -1 && position.y == -1)) {
                GetCursorPos(&position);
            }
            showMenu(position);
        }
        return 0;
    }
    case WM_COMMAND:
        onCommand(LOWORD(wParam));
        return 0;
    case kArrowMessage:
        if (adjustmentHook_) {
            moveDot(wParam);
        }
        return 0;
    case WM_ENDSESSION:
        if (wParam) {
            saveSettings(settingsPath_, settings_);
        }
        return 0;
    case WM_TIMER:
        if (wParam == kRightButtonTimer && rightButtonTimerActive_) {
            refreshVisibility();
            return 0;
        }
        break;
    case WM_DESTROY: {
        if (rightButtonTimerActive_) {
            KillTimer(window_, kRightButtonTimer);
            rightButtonTimerActive_ = false;
        }
        stopAdjusting();
        if (hotkeyRegistered_) {
            UnregisterHotKey(window_, kToggleHotkey);
        }
        auto icon = trayData();
        Shell_NotifyIconW(NIM_DELETE, &icon);
        PostQuitMessage(0);
        return 0;
    }
    }
    return DefWindowProcW(window_, message, wParam, lParam);
}

NOTIFYICONDATAW CenterDot::trayData() const {
    NOTIFYICONDATAW icon{};
    icon.cbSize = sizeof(icon);
    icon.hWnd = window_;
    icon.uID = kTrayId;
    return icon;
}

void CenterDot::addTrayIcon() {
    auto icon = trayData();
    icon.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP | NIF_SHOWTIP;
    icon.uCallbackMessage = kTrayMessage;
    icon.hIcon = icon_;
    lstrcpynW(icon.szTip, kTitle, static_cast<int>(std::size(icon.szTip)));
    trayVersion4_ = false;
    if (Shell_NotifyIconW(NIM_ADD, &icon) || Shell_NotifyIconW(NIM_MODIFY, &icon)) {
        icon.uVersion = NOTIFYICON_VERSION_4;
        trayVersion4_ = Shell_NotifyIconW(NIM_SETVERSION, &icon) != FALSE;
    }
}

void CenterDot::notify(const wchar_t* text) const {
    auto icon = trayData();
    icon.uFlags = NIF_INFO;
    icon.dwInfoFlags = NIIF_INFO;
    lstrcpynW(icon.szInfoTitle, kTitle, static_cast<int>(std::size(icon.szInfoTitle)));
    lstrcpynW(icon.szInfo, text, static_cast<int>(std::size(icon.szInfo)));
    Shell_NotifyIconW(NIM_MODIFY, &icon);
}

void CenterDot::showMenu(POINT position) {
    if (settingsOpen_) {
        return;
    }
    const HMENU menu = CreatePopupMenu();
    if (!menu) {
        return;
    }
    AppendMenuW(menu, MF_STRING, kToggle, visibleByUser_ ? L"&Hide\tCtrl+H" : L"&Show\tCtrl+H");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING | (adjustmentHook_ ? MF_CHECKED : MF_UNCHECKED), kAdjust, L"&Adjust dot");
    AppendMenuW(menu, MF_STRING, kReset, L"&Reset dot");
    AppendMenuW(menu, MF_STRING, kSettings, L"&Settings...");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, kAbout, L"A&bout...");
    AppendMenuW(menu, MF_STRING, kExit, L"E&xit");
    SetForegroundWindow(window_);
    TrackPopupMenu(menu, TPM_RIGHTBUTTON, position.x, position.y, 0, window_, nullptr);
    PostMessageW(window_, WM_NULL, 0, 0);
    DestroyMenu(menu);
}

void CenterDot::onCommand(UINT command) {
    if (settingsOpen_) {
        return;
    }
    switch (command) {
    case kToggle:
        toggleVisibility();
        break;
    case kAdjust:
        if (adjustmentHook_) {
            stopAdjusting();
        } else {
            startAdjusting();
        }
        break;
    case kReset: {
        stopAdjusting();
        Settings defaults;
        defaults.hideWhileRightButtonDown = settings_.hideWhileRightButtonDown;
        centerDot(defaults);
        if (!applySettings(defaults)) {
            MessageBoxW(window_, L"Could not update the crosshair window.", kTitle, MB_OK | MB_ICONERROR);
        }
        break;
    }
    case kSettings: {
        stopAdjusting();
        settingsOpen_ = true;
        editSettings(instance_, window_, settings_, [this](const Settings& updated) {
            return applySettings(updated);
        });
        settingsOpen_ = false;
        break;
    }
    case kAbout:
        MessageBoxW(window_, L"Center Dot " CENTER_DOT_VERSION L"\n\n"
                    L"A crosshair overlay for Windows.\n\nCopyright (c) 2016 Atomkraftzwerg",
                    L"About Center Dot", MB_OK | MB_ICONINFORMATION);
        break;
    case kExit:
        DestroyWindow(window_);
        break;
    }
}

void CenterDot::toggleVisibility() {
    visibleByUser_ = !visibleByUser_;
    syncVisibilityTracking();
}

void CenterDot::syncVisibilityTracking() {
    // Poll only while the option can affect the dot, without intercepting mouse input.
    const bool needsTimer = visibleByUser_ && settings_.hideWhileRightButtonDown;
    if (needsTimer && !rightButtonTimerActive_) {
        rightButtonTimerActive_ = SetTimer(window_, kRightButtonTimer, kRightButtonPollIntervalMs, nullptr) != 0;
        if (!rightButtonTimerActive_) {
            notify(L"Could not start right-button tracking. The dot will not hide on right-button hold.");
        }
    } else if (!needsTimer && rightButtonTimerActive_) {
        KillTimer(window_, kRightButtonTimer);
        rightButtonTimerActive_ = false;
    }
    refreshVisibility();
}

void CenterDot::refreshVisibility() {
    const bool hiddenByRightButton = rightButtonTimerActive_ && (GetAsyncKeyState(VK_RBUTTON) & 0x8000) != 0;
    const bool shouldShow = visibleByUser_ && !hiddenByRightButton;
    if (shouldShow == (IsWindowVisible(window_) != FALSE)) {
        return;
    }
    if (shouldShow) {
        SetWindowPos(window_, HWND_TOPMOST, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
    } else {
        ShowWindow(window_, SW_HIDE);
    }
}

void CenterDot::startAdjusting() {
    adjustmentHook_ = SetWindowsHookExW(WH_KEYBOARD_LL, adjustKeyboard, instance_, 0);
    if (!adjustmentHook_) {
        MessageBoxW(window_, L"Could not start keyboard adjustment. Use Settings to position the dot.",
                    kTitle, MB_OK | MB_ICONWARNING);
        return;
    }
    adjustmentWindow = window_;
    notify(L"Use the arrow keys to move the dot. Press Enter to stop adjusting.");
}

void CenterDot::stopAdjusting() {
    adjustmentWindow = nullptr;
    if (adjustmentHook_) {
        UnhookWindowsHookEx(adjustmentHook_);
        adjustmentHook_ = nullptr;
    }
}

void CenterDot::moveDot(WPARAM key) {
    int x = settings_.x;
    int y = settings_.y;
    switch (key) {
    case VK_LEFT: --x; break;
    case VK_RIGHT: ++x; break;
    case VK_UP: --y; break;
    case VK_DOWN: ++y; break;
    case VK_RETURN: stopAdjusting(); return;
    default: return;
    }
    if (validCoordinate(x) && validCoordinate(y) &&
        SetWindowPos(window_, nullptr, x, y, 0, 0, SWP_NOACTIVATE | SWP_NOSIZE | SWP_NOZORDER)) {
        settings_.x = x;
        settings_.y = y;
    }
}

bool CenterDot::applySettings(const Settings& settings) {
    if (!drawDot(window_, settings)) {
        return false;
    }
    settings_ = settings;
    syncVisibilityTracking();
    return true;
}
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
    // Keep the session-local marker alive from startup through the final settings save.
    const HANDLE instanceMutex = CreateMutexExW(nullptr, L"Local\\CenterDot.Overlay.SingleInstance", 0, SYNCHRONIZE);
    if (!instanceMutex) {
        return 1;
    }
    // The overlay window also identifies older native builds without the mutex.
    if (GetLastError() == ERROR_ALREADY_EXISTS || FindWindowW(kWindowClass, kTitle)) {
        CloseHandle(instanceMutex);
        return 0;
    }

    const int exitCode = CenterDot(instance).run();
    CloseHandle(instanceMutex);
    return exitCode;
}
