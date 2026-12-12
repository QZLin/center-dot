#include "ui.h"
#include "resource.h"

#include <commctrl.h>
#include <commdlg.h>

#include <iterator>

namespace {
struct DialogData {
    Settings draft;
    const SettingsApplier& apply;
    COLORREF customColors[16]{};
};

std::optional<int> readCoordinate(HWND dialog, int id) {
    wchar_t text[32]{};
    GetDlgItemTextW(dialog, id, text, static_cast<int>(std::size(text)));
    const auto coordinate = parseInteger(text);
    return coordinate && validCoordinate(*coordinate) ? coordinate : std::nullopt;
}

void setCoordinate(HWND dialog, int id, int value) {
    SetDlgItemTextW(dialog, id, std::to_wstring(value).c_str());
}

void nudge(HWND dialog, int id, int delta) {
    if (const auto coordinate = readCoordinate(dialog, id)) {
        const int moved = *coordinate + delta;
        if (validCoordinate(moved)) {
            setCoordinate(dialog, id, moved);
        }
    }
}

int getSize(HWND dialog) {
    return static_cast<int>(SendDlgItemMessageW(dialog, IDC_DOT_SIZE, TBM_GETPOS, 0, 0));
}

void showSize(HWND dialog) {
    const auto label = std::to_wstring(getSize(dialog)) + L" px";
    SetDlgItemTextW(dialog, IDC_DOT_SIZE_VALUE, label.c_str());
}

void chooseColor(HWND dialog, int id, DialogData& data) {
    auto& color = id == IDC_CONTOUR ? data.draft.contourColor : data.draft.fillColor;
    CHOOSECOLORW picker{};
    picker.lStructSize = sizeof(picker);
    picker.hwndOwner = dialog;
    picker.rgbResult = RGB(color >> 16, color >> 8, color);
    picker.lpCustColors = data.customColors;
    picker.Flags = CC_RGBINIT | CC_FULLOPEN;
    if (ChooseColorW(&picker)) {
        color = 0xff000000u | (static_cast<Argb>(GetRValue(picker.rgbResult)) << 16) |
                (static_cast<Argb>(GetGValue(picker.rgbResult)) << 8) | GetBValue(picker.rgbResult);
        SetDlgItemTextW(dialog, id, formatColor(color).c_str());
    }
}

INT_PTR CALLBACK settingsProc(HWND dialog, UINT message, WPARAM wParam, LPARAM lParam) {
    if (message == WM_INITDIALOG) {
        auto* data = reinterpret_cast<DialogData*>(lParam);
        SetWindowLongPtrW(dialog, DWLP_USER, lParam);
        const auto& settings = data->draft;
        SendDlgItemMessageW(dialog, IDC_POSITION_X, EM_SETLIMITTEXT, 15, 0);
        SendDlgItemMessageW(dialog, IDC_POSITION_Y, EM_SETLIMITTEXT, 15, 0);
        setCoordinate(dialog, IDC_POSITION_X, settings.x + settings.size / 2);
        setCoordinate(dialog, IDC_POSITION_Y, settings.y + settings.size / 2);
        SendDlgItemMessageW(dialog, IDC_DOT_SIZE, TBM_SETRANGE, TRUE, MAKELPARAM(kMinDotSize, kMaxDotSize));
        SendDlgItemMessageW(dialog, IDC_DOT_SIZE, TBM_SETPOS, TRUE, settings.size);
        showSize(dialog);
        SetDlgItemTextW(dialog, IDC_CONTOUR, formatColor(settings.contourColor).c_str());
        SetDlgItemTextW(dialog, IDC_FILL, formatColor(settings.fillColor).c_str());
        CheckDlgButton(dialog, IDC_HIDE_WHILE_RBUTTON,
                       settings.hideWhileRightButtonDown ? BST_CHECKED : BST_UNCHECKED);
        return TRUE;
    }
    auto* data = reinterpret_cast<DialogData*>(GetWindowLongPtrW(dialog, DWLP_USER));
    if (!data) {
        return FALSE;
    }
    if (message == WM_HSCROLL && reinterpret_cast<HWND>(lParam) == GetDlgItem(dialog, IDC_DOT_SIZE)) {
        showSize(dialog);
        return TRUE;
    }
    if (message != WM_COMMAND) {
        return FALSE;
    }
    const int id = LOWORD(wParam);
    switch (id) {
    case IDOK:
    case IDC_APPLY_SETTINGS: {
        const auto x = readCoordinate(dialog, IDC_POSITION_X);
        const auto y = readCoordinate(dialog, IDC_POSITION_Y);
        const int size = getSize(dialog);
        if (!x || !y || !validCoordinate(*x - size / 2) || !validCoordinate(*y - size / 2)) {
            MessageBoxW(dialog, L"Enter valid whole-number screen coordinates for X and Y.",
                        L"Center Dot Settings", MB_OK | MB_ICONWARNING);
            return TRUE;
        }
        data->draft.size = size;
        data->draft.x = *x - size / 2;
        data->draft.y = *y - size / 2;
        data->draft.hideWhileRightButtonDown = IsDlgButtonChecked(dialog, IDC_HIDE_WHILE_RBUTTON) == BST_CHECKED;
        if (!data->apply(data->draft)) {
            MessageBoxW(dialog, L"Could not update the crosshair window.", L"Center Dot Settings", MB_OK | MB_ICONERROR);
        } else if (id == IDOK) {
            EndDialog(dialog, IDOK);
        }
        return TRUE;
    }
    case IDCANCEL:
        EndDialog(dialog, IDCANCEL);
        return TRUE;
    case IDC_UP: nudge(dialog, IDC_POSITION_Y, -1); return TRUE;
    case IDC_DOWN: nudge(dialog, IDC_POSITION_Y, 1); return TRUE;
    case IDC_LEFT: nudge(dialog, IDC_POSITION_X, -1); return TRUE;
    case IDC_RIGHT: nudge(dialog, IDC_POSITION_X, 1); return TRUE;
    case IDC_CONTOUR:
    case IDC_FILL:
        chooseColor(dialog, id, *data);
        return TRUE;
    default:
        return FALSE;
    }
}
}

void editSettings(HINSTANCE instance, HWND owner, const Settings& settings, const SettingsApplier& apply) {
    DialogData data{settings, apply};
    const auto result = DialogBoxParamW(instance, MAKEINTRESOURCEW(IDD_SETTINGS), owner,
                                       settingsProc, reinterpret_cast<LPARAM>(&data));
    if (result == -1) {
        MessageBoxW(owner, L"Could not open the settings dialog.", L"Center Dot", MB_OK | MB_ICONERROR);
    }
}
