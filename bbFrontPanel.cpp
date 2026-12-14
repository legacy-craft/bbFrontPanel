// bbFrontPanel.cpp - Solaris CDE Front Panel layout for Windows 64-bit & bbLean
// Copyright (C) 2026 bbFrontPanel Contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// Compile with MinGW-w64:
//   x86_64-w64-mingw32-g++ -O2 -Wall -Wextra -std=c++17 -DUNICODE -D_UNICODE bbFrontPanel.cpp -o bbFrontPanel.exe -mwindows -static -static-libgcc -static-libstdc++ -lgdi32 -lshell32 -lpsapi -lcomdlg32 -lgdiplus -lole32 -luuid -lcomctl32

#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#ifndef WINVER
#define WINVER 0x0601
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif

#include <windows.h>
#include <ole2.h>
#include <shellapi.h>
#include <shlobj.h>
#include <objbase.h>
#include <psapi.h>
#include <commdlg.h>
#include <commctrl.h>
#include <gdiplus.h>

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwctype>
#include <sstream>
#include <string>
#include <vector>

#ifdef _MSC_VER
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "psapi.lib")
#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "uuid.lib")
#pragma comment(lib, "comctl32.lib")
#endif

// ---------------------------------------------------------------------------
// Blackbox for Windows (bbLean) Message Constants
// ---------------------------------------------------------------------------
static constexpr UINT BB_REGISTERMESSAGE   = 10001;
static constexpr UINT BB_UNREGISTERMESSAGE = 10002;
static constexpr UINT BB_RECONFIGURE       = 10103;
static constexpr UINT BB_SETSTYLE          = 10104;
static constexpr UINT BB_EXITTYPE          = 10105;
static constexpr UINT BB_DESKTOPINFO       = 10501;
static constexpr UINT BB_SWITCHTON         = 10503;
static constexpr UINT BB_WORKSPACE         = 10505;
static constexpr UINT BB_REDRAWGUI         = 10881;
static constexpr UINT BB_BROADCAST         = 10901;

static constexpr WPARAM BBWS_SWITCHTODESK  = 4;
static constexpr WPARAM BBWS_TOGGLESTICKY  = 12;
static constexpr WPARAM BBWS_MAKESTICKY    = 14;
static constexpr WPARAM BBWS_ISSTICKY      = 16;

// Context menu command IDs
enum {
    IDM_RELOAD_THEME = 1001,
    IDM_ADD_ICON_LEFT,
    IDM_DEL_ICON_LEFT,
    IDM_ADD_ICON_RIGHT,
    IDM_DEL_ICON_RIGHT,
    IDM_TOGGLE_CDE_THEME,
    IDM_TOGGLE_BB_STICKY,
    IDM_SHOW_WINDOW_SYSMENU,
    IDM_MINIMIZE_PANEL,
    IDM_RESET_POS,
    IDM_SAVE_STATE,
    IDM_RESTORE_SAVED_STATE,
    IDM_RESTORE_PANEL,
    IDM_EXIT_PANEL,

    // Main panel slot context menu (Solaris CDE fppopcon)
    IDM_SLOT_TOGGLE_SUBPANEL = 1101,
    IDM_SLOT_MOVE_LEFT,
    IDM_SLOT_MOVE_RIGHT,
    IDM_SLOT_ADD_ICON,
    IDM_SLOT_DELETE_ICON,
    IDM_SLOT_SET_PROGRAM,
    IDM_SLOT_RENAME,
    IDM_SLOT_CLEAR_ICON,

    // Workspace button & Switch Position 3 context menu (Solaris CDE fppopwk1 / fpswitcon)
    IDM_WS_RENAME = 1201,
    IDM_SWITCH3_SET,
    IDM_SWITCH3_RENAME,
    IDM_SWITCH3_CLEAR,

    // Subpanel item & header context menu (Solaris CDE sp.menu / fpcopymain)
    IDM_SUB_PROMOTE = 2001,
    IDM_SUB_RENAME,
    IDM_SUB_MOVE_UP,
    IDM_SUB_MOVE_DOWN,
    IDM_SUB_REMOVE,
    IDM_SUB_CLOSE
};

// Timer IDs & single-instance restore message
enum {
    TIMER_CLOCK      = 1,
    TIMER_ACTIVITY   = 2,
    TIMER_BB_CHECK   = 3
};
static constexpr UINT WM_APP_RESTORE_PANEL = WM_APP + 42;
static constexpr UINT WM_APP_DROP_PATHS    = WM_APP + 43;

// Layout geometry (Compact 32x32 CDE Front Panel proportions)
static constexpr int PANEL_HEIGHT       = 64;
static constexpr int HANDLE_WIDTH       = 14;
static constexpr int SLOT_WIDTH         = 42;
static constexpr int SLOT_GAP           = 2;
static constexpr int MAX_SLOTS_PER_SIDE = 12;
static constexpr int SUBPANEL_WIDTH     = 204;
static constexpr int SUBPANEL_TITLE_H   = 20;
static constexpr int SUBPANEL_INSTALL_H = 34;
static constexpr int SUBPANEL_ITEM_H    = 38;

// ---------------------------------------------------------------------------
// Data Structures
// ---------------------------------------------------------------------------
struct LaunchItem {
    std::wstring label;
    std::wstring path;
    HICON hIcon32 = nullptr;
    HICON hIcon16 = nullptr;
};

struct MainSlot {
    LaunchItem primary;
    bool hasSubpanel = false;
    std::vector<LaunchItem> subItems;
    RECT arrowRect{};
    RECT iconRect{};
    HWND hwndSub = nullptr;
    int subHoverItem = -2; // -3 = close [-], -1 = Install Icon, >=0 = item index
};

enum BBTexType {
    BB_TEX_HORIZONTAL = 0,
    BB_TEX_VERTICAL,
    BB_TEX_DIAGONAL,
    BB_TEX_CROSSDIAGONAL,
    BB_TEX_PIPECROSS,
    BB_TEX_ELLIPTIC,
    BB_TEX_RECTANGLE,
    BB_TEX_PYRAMID,
    BB_TEX_SOLID
};

struct SurfaceStyle {
    COLORREF color = RGB(174, 178, 195);
    COLORREF colorTo = RGB(174, 178, 195);
    int texType = BB_TEX_SOLID;
    bool gradient = false;
    bool horizontal = false;
    bool sunken = false;
    bool flat = false;
    bool interlaced = false;
    bool bevel2 = false;
    bool parentRelative = false;
};

struct ThemePalette {
    SurfaceStyle panel;
    SurfaceStyle well;
    SurfaceStyle button;
    SurfaceStyle buttonPressed;

    SurfaceStyle iconTray;
    SurfaceStyle clockSurf;
    SurfaceStyle switchWell;
    SurfaceStyle wsNormal;
    SurfaceStyle activeWs;

    // Popup/menu surfaces (subpanels & calendar popup)
    SurfaceStyle menuTitle;
    SurfaceStyle menuFrame;
    SurfaceStyle menuHilite;

    COLORREF panelText = RGB(18, 20, 26);
    COLORREF buttonPicColor = RGB(166, 170, 188);
    COLORREF trayText = RGB(18, 20, 26);
    COLORREF wsNormalText = RGB(18, 20, 26);
    COLORREF activeWsText = RGB(18, 20, 26);
    COLORREF activeWsOutline = RGB(70, 74, 86);
    COLORREF borderColor = RGB(93, 96, 105);
    COLORREF calBannerBg = RGB(148, 152, 170);
    COLORREF calBannerText = RGB(18, 20, 26);
    COLORREF calPageBg = RGB(246, 247, 250);
    COLORREF calPageText = RGB(20, 22, 30);
    COLORREF clockFaceBg = RGB(188, 192, 206);
    COLORREF clockHands = RGB(20, 22, 28);
    COLORREF ledOn = RGB(236, 212, 54);
    COLORREF ledOff = RGB(126, 132, 128);
    COLORREF menuTitleText = RGB(18, 20, 26);
    COLORREF menuFrameText = RGB(18, 20, 26);
    COLORREF menuHiliteText = RGB(255, 255, 255);

    std::wstring fontName = L"Segoe UI";
    bool usingBBLean = false;
    bool is070 = false;
};

enum class HitZone {
    None = 0,
    LeftHandle,
    RightHandle,
    WinMenuBtn,
    MinimizeBtn,
    ClockWidget,
    CalendarWidget,
    LockBtn,
    SwitchBlank,
    ExitBtn,
    WsBtn,
    SlotIcon,
    SlotArrow
};

struct HitTarget {
    HitZone zone = HitZone::None;
    int side = 0;   // 0 = left, 1 = right
    int index = -1; // slot index or workspace index

    bool operator==(const HitTarget& o) const {
        return zone == o.zone && side == o.side && index == o.index;
    }
    bool operator!=(const HitTarget& o) const { return !(*this == o); }
};

// Cross-process DesktopInfo mirror (exact x64 layout from bbLean BBApi.h)
struct BBDesktopInfo64 {
    char name[32];
    uint8_t isCurrent;
    uint8_t pad1[3];
    int32_t number;
    int32_t ScreensX;
    int32_t pad2;
    uint64_t deskNamesPtr;
};

struct BBStringNode64 {
    uint64_t nextPtr;
    char str[64];
};

struct AppState {
    HINSTANCE hInst = nullptr;
    HWND hwndMain = nullptr;
    HWND hwndCal = nullptr;
    HWND hwndTip = nullptr;
    std::wstring tooltipBuf;

    HWND hBB = nullptr;
    bool bbRegistered = false;
    bool stickyCheckedForBB = false;
    std::wstring bbRcPath;
    FILETIME bbRcLastWrite{};
    bool hasBbRcTime = false;
    std::wstring bbStylePath;
    FILETIME bbStyleLastWrite{};
    bool hasBbStyleTime = false;

    ThemePalette theme{};

    int posX = -1;
    int posY = -1;
    bool anchorBottomCenter = true;
    int panelWidth = 675;
    int activeWorkspace = 0; // 0..3
    bool useCdeColors = true;
    std::wstring wsNames[4] = { L"One", L"Two", L"Three", L"Four" };
    std::wstring customWsNames[4] = { L"One", L"Two", L"Three", L"Four" };

    std::vector<MainSlot> leftSlots;
    std::vector<MainSlot> rightSlots;
    LaunchItem switchPos3; // Optional custom control for Switch Position 3 (Blank by default)

    int subContextSide = -1;
    int subContextSlot = -1;
    int subContextItem = -1;

    int ctxSlotSide = -1;
    int ctxSlotIndex = -1;
    int ctxWsIndex = -1;

    HitTarget hoverTarget{};
    HitTarget pressedTarget{};
    bool trackingMouse = false;
    bool activityBusy = false;

    RECT winMenuBtnRect{};
    RECT minBtnRect{};
    RECT leftTrayRect{};
    RECT rightTrayRect{};
    RECT clockHeaderRect{};
    RECT calHeaderRect{};
    RECT clockRect{};
    RECT calendarRect{};
    RECT switchRect{};
    RECT lockRect{};
    RECT switchBlankRect{};
    RECT activityRect{};
    RECT exitRect{};
    RECT wsRects[4]{};

    // Calendar popup state
    int calViewYear = 2026;
    int calViewMonth = 1;
    RECT calPrevRect{};
    RECT calNextRect{};

    std::wstring exeDir;
    std::wstring iniPath;
    std::wstring savedIniPath;

    HFONT hFontMain = nullptr;
    HFONT hFontSmall = nullptr;
    HFONT hFontBold = nullptr;
    HFONT hFontCalDay = nullptr;
};

// ---------------------------------------------------------------------------
// Dynamic Advapi32 Registry Helpers (no extra -ladvapi32 linker flag needed)
// ---------------------------------------------------------------------------
typedef LONG (WINAPI* PFN_RegOpenKeyExW)(HKEY, LPCWSTR, DWORD, REGSAM, PHKEY);
typedef LONG (WINAPI* PFN_RegQueryValueExW)(HKEY, LPCWSTR, LPDWORD, LPDWORD, LPBYTE, LPDWORD);
typedef LONG (WINAPI* PFN_RegCloseKey)(HKEY);

static std::wstring g_dndLogPath;

static void InitDndLogPath(const std::wstring& iniPath) {
    if (iniPath.size() >= 4 && _wcsicmp(iniPath.c_str() + iniPath.size() - 4, L".ini") == 0) {
        g_dndLogPath = iniPath.substr(0, iniPath.size() - 4) + L".log";
    } else {
        g_dndLogPath = iniPath + L".log";
    }
    HANDLE h = CreateFileW(g_dndLogPath.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr,
                           CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
}

static void DndLog(const wchar_t* fmt, ...) {
    if (g_dndLogPath.empty()) return;
    wchar_t wbuf[1024]{};
    va_list ap;
    va_start(ap, fmt);
    _vsnwprintf(wbuf, 1023, fmt, ap);
    va_end(ap);

    SYSTEMTIME st{};
    GetLocalTime(&st);
    wchar_t lineBuf[1200]{};
    _snwprintf(lineBuf, 1199, L"[%02u:%02u:%02u.%03u] %s\r\n",
               static_cast<unsigned>(st.wHour), static_cast<unsigned>(st.wMinute),
               static_cast<unsigned>(st.wSecond), static_cast<unsigned>(st.wMilliseconds),
               wbuf);

    int utf8Len = WideCharToMultiByte(CP_UTF8, 0, lineBuf, -1, nullptr, 0, nullptr, nullptr);
    if (utf8Len <= 1) return;
    std::string utf8(static_cast<size_t>(utf8Len - 1), '\0');
    WideCharToMultiByte(CP_UTF8, 0, lineBuf, -1, &utf8[0], utf8Len - 1, nullptr, nullptr);

    HANDLE h = CreateFileW(g_dndLogPath.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ, nullptr,
                           OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h != INVALID_HANDLE_VALUE) {
        DWORD written = 0;
        WriteFile(h, utf8.data(), static_cast<DWORD>(utf8.size()), &written, nullptr);
        CloseHandle(h);
    }
}

template <typename Fn>
static void LoadProc(HMODULE mod, const char* name, Fn& out) {
    FARPROC p = mod ? GetProcAddress(mod, name) : nullptr;
    std::memcpy(&out, &p, sizeof(out));
}

struct RegApi {
    HMODULE hMod = nullptr;
    PFN_RegOpenKeyExW openKey = nullptr;
    PFN_RegQueryValueExW queryVal = nullptr;
    PFN_RegCloseKey closeKey = nullptr;

    RegApi() {
        hMod = LoadLibraryW(L"advapi32.dll");
        if (hMod) {
            LoadProc(hMod, "RegOpenKeyExW", openKey);
            LoadProc(hMod, "RegQueryValueExW", queryVal);
            LoadProc(hMod, "RegCloseKey", closeKey);
        }
    }
    ~RegApi() {
        if (hMod) FreeLibrary(hMod);
    }
    bool valid() const { return openKey && queryVal && closeKey; }
};

static bool ReadRegDword(HKEY root, const wchar_t* subKey, const wchar_t* valueName, DWORD& out) {
    static RegApi reg;
    if (!reg.valid()) return false;
    HKEY hk = nullptr;
    if (reg.openKey(root, subKey, 0, KEY_READ, &hk) != ERROR_SUCCESS) return false;
    DWORD type = 0, cb = sizeof(DWORD);
    LONG rc = reg.queryVal(hk, valueName, nullptr, &type, reinterpret_cast<LPBYTE>(&out), &cb);
    reg.closeKey(hk);
    return (rc == ERROR_SUCCESS && type == REG_DWORD);
}

static bool ReadRegBinary(HKEY root, const wchar_t* subKey, const wchar_t* valueName, std::vector<BYTE>& out) {
    static RegApi reg;
    if (!reg.valid()) return false;
    HKEY hk = nullptr;
    if (reg.openKey(root, subKey, 0, KEY_READ, &hk) != ERROR_SUCCESS) return false;
    DWORD type = 0, cb = 0;
    if (reg.queryVal(hk, valueName, nullptr, &type, nullptr, &cb) != ERROR_SUCCESS || cb == 0) {
        reg.closeKey(hk);
        return false;
    }
    out.resize(cb);
    LONG rc = reg.queryVal(hk, valueName, nullptr, &type, out.data(), &cb);
    reg.closeKey(hk);
    if (rc != ERROR_SUCCESS || (type != REG_BINARY && type != REG_NONE)) {
        out.clear();
        return false;
    }
    out.resize(cb);
    return true;
}

// ---------------------------------------------------------------------------
// String & Color Helpers
// ---------------------------------------------------------------------------
static std::string TrimA(const std::string& s) {
    size_t start = 0;
    while (start < s.size() && (static_cast<unsigned char>(s[start]) <= ' ' || s[start] == '"')) ++start;
    size_t end = s.size();
    while (end > start && (static_cast<unsigned char>(s[end - 1]) <= ' ' || s[end - 1] == '"')) --end;
    return s.substr(start, end - start);
}

static std::string ToLowerA(std::string s) {
    for (char& c : s) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    return s;
}

static std::wstring ToLowerW(std::wstring s) {
    for (wchar_t& c : s) c = towlower(c);
    return s;
}

static std::wstring Utf8OrAnsiToWide(const std::string& str) {
    if (str.empty()) return L"";
    int len = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, str.c_str(), static_cast<int>(str.size()), nullptr, 0);
    UINT cp = CP_UTF8;
    if (len == 0) {
        cp = CP_ACP;
        len = MultiByteToWideChar(cp, 0, str.c_str(), static_cast<int>(str.size()), nullptr, 0);
    }
    if (len <= 0) return L"";
    std::wstring out(static_cast<size_t>(len), L'\0');
    MultiByteToWideChar(cp, 0, str.c_str(), static_cast<int>(str.size()), &out[0], len);
    return out;
}

static std::string WideToCodePage(const std::wstring& wstr, UINT cp) {
    if (wstr.empty()) return "";
    int len = WideCharToMultiByte(cp, 0, wstr.c_str(), static_cast<int>(wstr.size()), nullptr, 0, nullptr, nullptr);
    if (len <= 0) return "";
    std::string out(static_cast<size_t>(len), '\0');
    WideCharToMultiByte(cp, 0, wstr.c_str(), static_cast<int>(wstr.size()), &out[0], len, nullptr, nullptr);
    return out;
}

static COLORREF ScaleColor(COLORREF c, double factor) {
    int r = static_cast<int>(std::lround(GetRValue(c) * factor));
    int g = static_cast<int>(std::lround(GetGValue(c) * factor));
    int b = static_cast<int>(std::lround(GetBValue(c) * factor));
    return RGB(std::max(0, std::min(255, r)), std::max(0, std::min(255, g)), std::max(0, std::min(255, b)));
}

static COLORREF MixColor(COLORREF a, COLORREF b, double t) {
    int r = static_cast<int>(std::lround(GetRValue(a) * (1.0 - t) + GetRValue(b) * t));
    int g = static_cast<int>(std::lround(GetGValue(a) * (1.0 - t) + GetGValue(b) * t));
    int bl = static_cast<int>(std::lround(GetBValue(a) * (1.0 - t) + GetBValue(b) * t));
    return RGB(std::max(0, std::min(255, r)), std::max(0, std::min(255, g)), std::max(0, std::min(255, bl)));
}

static int ColorLuminance(COLORREF c) {
    return (GetRValue(c) * 299 + GetGValue(c) * 587 + GetBValue(c) * 114) / 1000;
}

static bool ParseBlackboxColor(const std::string& raw, COLORREF& out) {
    std::string s = ToLowerA(TrimA(raw));
    if (s.empty()) return false;

    if (s[0] == '#') {
        std::string hex = s.substr(1);
        if (hex.size() == 6) {
            unsigned int val = 0;
            if (std::sscanf(hex.c_str(), "%x", &val) == 1) {
                out = RGB((val >> 16) & 0xFF, (val >> 8) & 0xFF, val & 0xFF);
                return true;
            }
        } else if (hex.size() == 3) {
            unsigned int r = 0, g = 0, b = 0;
            if (std::sscanf(hex.c_str(), "%1x%1x%1x", &r, &g, &b) == 3) {
                out = RGB(r * 17, g * 17, b * 17);
                return true;
            }
        }
    } else if (s.rfind("rgb:", 0) == 0) {
        std::string rest = s.substr(4);
        std::vector<std::string> parts;
        std::stringstream ss(rest);
        std::string item;
        while (std::getline(ss, item, '/')) {
            parts.push_back(TrimA(item));
        }
        if (parts.size() == 3) {
            unsigned int vals[3]{};
            for (int i = 0; i < 3; ++i) {
                if (parts[i].empty()) return false;
                if (std::sscanf(parts[i].c_str(), "%x", &vals[i]) != 1) return false;
                if (parts[i].size() == 1) vals[i] *= 17;
                if (parts[i].size() > 2) vals[i] >>= 8;
                vals[i] = std::min(255u, vals[i]);
            }
            out = RGB(vals[0], vals[1], vals[2]);
            return true;
        }
    }
    return false;
}

static void ParseSurfaceFlags(const std::string& raw, SurfaceStyle& st) {
    std::string low = ToLowerA(raw);
    st.parentRelative = (low.find("parentrelative") != std::string::npos);
    st.interlaced = (low.find("interlaced") != std::string::npos);
    st.bevel2 = (low.find("bevel2") != std::string::npos);
    st.sunken = (low.find("sunken") != std::string::npos);
    st.flat = (low.find("flat") != std::string::npos);
    if (low.find("raised") != std::string::npos) {
        st.sunken = false;
        st.flat = false;
    }

    if (st.parentRelative) {
        st.gradient = false;
        st.texType = BB_TEX_SOLID;
        return;
    }

    bool hasGrad = (low.find("gradient") != std::string::npos);
    if (low.find("crossdiagonal") != std::string::npos) {
        st.texType = BB_TEX_CROSSDIAGONAL;
        st.gradient = true;
    } else if (low.find("diagonal") != std::string::npos) {
        st.texType = BB_TEX_DIAGONAL;
        st.gradient = true;
    } else if (low.find("pipecross") != std::string::npos) {
        st.texType = BB_TEX_PIPECROSS;
        st.gradient = true;
    } else if (low.find("elliptic") != std::string::npos) {
        st.texType = BB_TEX_ELLIPTIC;
        st.gradient = true;
    } else if (low.find("rectangle") != std::string::npos) {
        st.texType = BB_TEX_RECTANGLE;
        st.gradient = true;
    } else if (low.find("pyramid") != std::string::npos) {
        st.texType = BB_TEX_PYRAMID;
        st.gradient = true;
    } else if (low.find("horizontal") != std::string::npos) {
        st.texType = BB_TEX_HORIZONTAL;
        st.horizontal = true;
        st.gradient = true;
    } else if (low.find("vertical") != std::string::npos) {
        st.texType = BB_TEX_VERTICAL;
        st.horizontal = false;
        st.gradient = true;
    } else if (hasGrad) {
        st.texType = BB_TEX_VERTICAL;
        st.horizontal = false;
        st.gradient = true;
    } else {
        st.texType = BB_TEX_SOLID;
        st.gradient = false;
    }
}

// ---------------------------------------------------------------------------
// Pure-GDI Surface, BImage Gradient & Bevel Drawing Helpers
// ---------------------------------------------------------------------------
static void FillSolidRect(HDC hdc, const RECT& rc, COLORREF color) {
    HBRUSH br = CreateSolidBrush(color);
    FillRect(hdc, &rc, br);
    DeleteObject(br);
}

static void FillBlackboxSurface(HDC hdc, const RECT& rc, const SurfaceStyle& st, bool is070) {
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;
    if (w <= 0 || h <= 0) return;

    COLORREF c1 = st.color;
    COLORREF c2 = st.colorTo;

    if (!st.gradient && !st.interlaced) {
        FillSolidRect(hdc, rc, c1);
        return;
    }
    if (st.gradient && c1 == c2 && !st.interlaced) {
        FillSolidRect(hdc, rc, c1);
        return;
    }

    if (!is070 && st.sunken && st.gradient && st.texType != BB_TEX_SOLID) {
        std::swap(c1, c2);
    }

    std::vector<DWORD> pixels(static_cast<size_t>(w) * static_cast<size_t>(h));
    const double dw = (w > 1) ? static_cast<double>(w - 1) : 1.0;
    const double dh = (h > 1) ? static_cast<double>(h - 1) : 1.0;

    for (int y = 0; y < h; ++y) {
        double v = static_cast<double>(y) / dh;
        for (int x = 0; x < w; ++x) {
            double u = static_cast<double>(x) / dw;
            double t = 0.0;
            switch (st.texType) {
                case BB_TEX_HORIZONTAL:    t = u; break;
                case BB_TEX_VERTICAL:      t = v; break;
                case BB_TEX_DIAGONAL:      t = 0.5 * (u + v); break;
                case BB_TEX_CROSSDIAGONAL: t = 0.5 * (u + (1.0 - v)); break;
                case BB_TEX_PIPECROSS:     t = std::min(std::abs(2.0 * u - 1.0), std::abs(2.0 * v - 1.0)); break;
                case BB_TEX_RECTANGLE:     t = std::max(std::abs(2.0 * u - 1.0), std::abs(2.0 * v - 1.0)); break;
                case BB_TEX_PYRAMID:       t = 0.5 * (std::abs(2.0 * u - 1.0) + std::abs(2.0 * v - 1.0)); break;
                case BB_TEX_ELLIPTIC: {
                    double dx = 2.0 * u - 1.0;
                    double dy = 2.0 * v - 1.0;
                    t = std::min(1.0, std::sqrt(dx * dx + dy * dy));
                    break;
                }
                case BB_TEX_SOLID:
                default:                   t = 0.0; break;
            }
            COLORREF col = (st.texType == BB_TEX_SOLID) ? c1 : MixColor(c1, c2, t);
            if (st.interlaced) {
                if (st.texType == BB_TEX_SOLID && c1 != c2) {
                    col = (y & 1) ? c2 : c1;
                } else {
                    col = (y & 1) ? ScaleColor(col, 0.88) : MixColor(col, RGB(255, 255, 255), 0.04);
                }
            }
            pixels[static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x)] =
                (static_cast<DWORD>(GetRValue(col)) << 16) |
                (static_cast<DWORD>(GetGValue(col)) << 8)  |
                static_cast<DWORD>(GetBValue(col));
        }
    }

    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = w;
    bmi.bmiHeader.biHeight = -h;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    SetDIBitsToDevice(hdc, rc.left, rc.top, static_cast<DWORD>(w), static_cast<DWORD>(h),
                      0, 0, 0, static_cast<UINT>(h), pixels.data(), &bmi, DIB_RGB_COLORS);
}

static void DrawBorderRect(HDC hdc, const RECT& rc, COLORREF color) {
    if (rc.right <= rc.left || rc.bottom <= rc.top) return;
    HPEN pen = CreatePen(PS_SOLID, 1, color);
    HGDIOBJ oldPen = SelectObject(hdc, pen);
    HGDIOBJ oldBr = SelectObject(hdc, GetStockObject(NULL_BRUSH));
    Rectangle(hdc, rc.left, rc.top, rc.right, rc.bottom);
    SelectObject(hdc, oldBr);
    SelectObject(hdc, oldPen);
    DeleteObject(pen);
}

static void DrawBevelEdge(HDC hdc, const RECT& rc, bool raised, COLORREF baseColor) {
    if (rc.right - rc.left < 2 || rc.bottom - rc.top < 2) return;
    COLORREF light = MixColor(baseColor, RGB(255, 255, 255), 0.30);
    COLORREF dark  = MixColor(baseColor, RGB(0, 0, 0), 0.35);
    COLORREF tl = raised ? light : dark;
    COLORREF br = raised ? dark : light;

    HPEN pTL = CreatePen(PS_SOLID, 1, tl);
    HPEN pBR = CreatePen(PS_SOLID, 1, br);
    HGDIOBJ oldPen = SelectObject(hdc, pTL);

    MoveToEx(hdc, rc.left, rc.bottom - 1, nullptr);
    LineTo(hdc, rc.left, rc.top);
    LineTo(hdc, rc.right - 1, rc.top);

    SelectObject(hdc, pBR);
    MoveToEx(hdc, rc.right - 1, rc.top, nullptr);
    LineTo(hdc, rc.right - 1, rc.bottom - 1);
    LineTo(hdc, rc.left, rc.bottom - 1);

    SelectObject(hdc, oldPen);
    DeleteObject(pTL);
    DeleteObject(pBR);
}

static void DrawStyledSurface(HDC hdc, const RECT& rc, const SurfaceStyle& st,
                              COLORREF borderCol, bool forcePressed = false, bool drawBorder = true,
                              bool is070 = false) {
    if (!st.parentRelative) {
        FillBlackboxSurface(hdc, rc, st, is070);
    }

    if (drawBorder) {
        DrawBorderRect(hdc, rc, borderCol);
    }

    if (!st.flat || forcePressed) {
        RECT inner = drawBorder
            ? RECT{ rc.left + 1, rc.top + 1, rc.right - 1, rc.bottom - 1 }
            : rc;
        COLORREF mid = MixColor(st.color, st.colorTo, 0.5);
        bool raised = !(st.sunken || forcePressed);
        DrawBevelEdge(hdc, inner, raised, mid);
        if (st.bevel2 && !forcePressed && (inner.right - inner.left > 4) && (inner.bottom - inner.top > 4)) {
            RECT inner2 = { inner.left + 1, inner.top + 1, inner.right - 1, inner.bottom - 1 };
            DrawBevelEdge(hdc, inner2, raised, mid);
        }
    }
}

// ---------------------------------------------------------------------------
// Theme Management: Native Windows Theme & bbLean Style Reader
// ---------------------------------------------------------------------------
static SurfaceStyle MakeSolidSurf(COLORREF c, bool sunken, bool flat) {
    SurfaceStyle s{};
    s.color = c;
    s.colorTo = c;
    s.texType = BB_TEX_SOLID;
    s.gradient = false;
    s.sunken = sunken;
    s.flat = flat;
    return s;
}

static void InitPermanentCdeGrey(ThemePalette& t) {
    t.panel = MakeSolidSurf(RGB(174, 178, 195), false, false);
    t.well = MakeSolidSurf(RGB(154, 158, 176), true, false);
    t.button = MakeSolidSurf(RGB(174, 178, 195), false, false);
    t.buttonPressed = MakeSolidSurf(RGB(148, 152, 170), true, false);
    t.menuFrame = t.panel;
    t.menuTitle = t.well;
    t.menuHilite = t.buttonPressed;
    t.clockSurf = t.panel;
    t.clockSurf.parentRelative = true;

    t.panelText = RGB(18, 20, 26);
    t.buttonPicColor = RGB(166, 170, 188);
    t.trayText = RGB(18, 20, 26);
    t.borderColor = RGB(93, 96, 105);
    t.calPageBg = RGB(240, 242, 246);
    t.calPageText = RGB(20, 22, 30);
    t.clockFaceBg = RGB(188, 192, 206);
    t.clockHands = RGB(24, 26, 32);
    t.ledOn = RGB(236, 212, 54);
    t.ledOff = RGB(126, 132, 128);
    t.menuTitleText = RGB(18, 20, 26);
    t.menuFrameText = RGB(18, 20, 26);
    t.menuHiliteText = RGB(18, 20, 26);
    t.is070 = false;
}

static COLORREF AutoContrastText(COLORREF bg) {
    return (ColorLuminance(bg) > 136) ? RGB(16, 18, 24) : RGB(246, 248, 252);
}

static ThemePalette BuildCdeClassicTheme() {
    ThemePalette t{};
    t.usingBBLean = false;
    InitPermanentCdeGrey(t);

    t.fontName = L"Segoe UI";

    // Authentic Solaris CDE monochrome neutral grey icon tray per Oracle guide
    COLORREF cdeGreyTray = RGB(174, 178, 195);
    t.iconTray = MakeSolidSurf(cdeGreyTray, true, true);
    t.trayText = RGB(18, 20, 26);

    // Switch well: darker sunken neutral grey groove
    COLORREF wellC = RGB(148, 152, 170);
    t.switchWell = MakeSolidSurf(wellC, true, false);

    // Workspace buttons: beveled neutral grey with dark labels
    COLORREF wsBtn = RGB(174, 178, 195);
    t.wsNormal = MakeSolidSurf(wsBtn, false, false);
    t.wsNormalText = RGB(18, 20, 26);

    // Active workspace: darker sunken neutral grey with dark outline
    COLORREF wsActive = RGB(138, 142, 160);
    t.activeWs = MakeSolidSurf(wsActive, true, false);
    t.activeWsText = RGB(18, 20, 26);
    t.activeWsOutline = RGB(70, 74, 86);

    // Calendar widget
    t.calBannerBg = RGB(148, 152, 170);
    t.calBannerText = RGB(18, 20, 26);
    t.calPageBg = RGB(246, 247, 250);
    t.calPageText = RGB(20, 22, 30);

    // Clock widget
    t.clockFaceBg = RGB(188, 192, 206);
    t.clockHands = RGB(20, 22, 28);
    t.menuTitle = MakeSolidSurf(t.calBannerBg, false, false);
    t.menuFrame = t.panel;
    t.menuHilite = t.activeWs;
    t.menuHiliteText = t.activeWsText;
    return t;
}

static ThemePalette BuildWindowsTheme() {
    ThemePalette t{};
    t.usingBBLean = false;
    InitPermanentCdeGrey(t);

    DWORD accentAbgr = 0;
    bool hasAccent = ReadRegDword(HKEY_CURRENT_USER,
        L"Software\\Microsoft\\Windows\\DWM", L"AccentColor", accentAbgr);
    COLORREF cdeSlate = RGB(106, 136, 168);
    COLORREF accent = hasAccent
        ? RGB(accentAbgr & 0xFF, (accentAbgr >> 8) & 0xFF, (accentAbgr >> 16) & 0xFF)
        : cdeSlate;

    NONCLIENTMETRICSW ncm{};
    ncm.cbSize = sizeof(ncm);
    if (SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0) && ncm.lfMessageFont.lfFaceName[0]) {
        t.fontName = ncm.lfMessageFont.lfFaceName;
    } else {
        t.fontName = L"Segoe UI";
    }

    COLORREF trayC = MixColor(t.panel.color, accent, 0.25);
    t.iconTray = MakeSolidSurf(trayC, true, true);
    t.trayText = AutoContrastText(trayC);

    COLORREF wsBase = MixColor(t.panel.color, accent, 0.35);
    t.switchWell = MakeSolidSurf(ScaleColor(t.panel.color, 0.90), true, false);
    t.wsNormal = MakeSolidSurf(wsBase, false, false);
    t.wsNormalText = AutoContrastText(t.wsNormal.color);

    COLORREF wsAct = MixColor(wsBase, RGB(24, 34, 48), 0.18);
    if (std::abs(ColorLuminance(wsAct) - ColorLuminance(t.wsNormal.color)) < 20) {
        wsAct = (ColorLuminance(t.wsNormal.color) > 128) ? ScaleColor(t.wsNormal.color, 0.74) : MixColor(t.wsNormal.color, RGB(230, 238, 248), 0.28);
    }
    t.activeWs = MakeSolidSurf(wsAct, true, false);
    t.activeWs.colorTo = ScaleColor(wsAct, 0.90);
    t.activeWs.gradient = true;
    t.activeWs.texType = BB_TEX_VERTICAL;
    t.activeWsText = AutoContrastText(t.activeWs.color);
    t.activeWsOutline = accent;

    t.calBannerBg = accent;
    t.calBannerText = AutoContrastText(t.calBannerBg);
    t.clockFaceBg = MixColor(trayC, RGB(224, 228, 238), 0.35);
    t.clockHands = AutoContrastText(t.clockFaceBg);
    t.menuTitle = MakeSolidSurf(t.calBannerBg, false, false);
    t.menuTitleText = t.calBannerText;
    t.menuFrame = t.panel;
    t.menuHilite = t.activeWs;
    t.menuHiliteText = t.activeWsText;
    return t;
}

static std::wstring ResolveBBPath(const std::wstring& bbDir, const std::string& rawPath) {
    std::wstring p = Utf8OrAnsiToWide(TrimA(rawPath));
    wchar_t expanded[MAX_PATH * 2]{};
    DWORD expLen = ExpandEnvironmentStringsW(p.c_str(), expanded, MAX_PATH * 2);
    if (expLen > 0 && expLen < MAX_PATH * 2) {
        p = expanded;
    }
    for (wchar_t& ch : p) {
        if (ch == L'/') ch = L'\\';
    }
    const std::wstring token = L"$Blackbox$";
    if (p.size() >= token.size() && _wcsnicmp(p.c_str(), token.c_str(), token.size()) == 0) {
        std::wstring rest = p.substr(token.size());
        if (!rest.empty() && rest[0] == L'\\') rest.erase(0, 1);
        p = bbDir + L"\\" + rest;
    } else if (p.size() >= 2 && p[1] != L':' && p[0] != L'\\') {
        p = bbDir + L"\\" + p;
    }
    return p;
}

static std::wstring ExtractFontNameFromStyle(const std::string& rawFont) {
    std::string s = TrimA(rawFont);
    if (s.empty()) return L"Tahoma";
    if (s[0] == '-') {
        std::vector<std::string> parts;
        std::stringstream ss(s);
        std::string item;
        while (std::getline(ss, item, '-')) {
            parts.push_back(item);
        }
        if (parts.size() > 2 && !parts[2].empty() && parts[2] != "*") {
            std::string fam = ToLowerA(parts[2]);
            if (fam == "helvetica") return L"Arial";
            if (fam == "fixed" || fam == "courier") return L"Consolas";
            return Utf8OrAnsiToWide(parts[2]);
        }
        return L"Tahoma";
    }
    size_t cut = s.find_first_of("/,:");
    if (cut != std::string::npos) s = TrimA(s.substr(0, cut));
    return Utf8OrAnsiToWide(s);
}

static bool ReadFileBytes(const std::wstring& path, std::string& contentOut) {
    HANDLE hFile = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                               nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hFile == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER size{};
    if (!GetFileSizeEx(hFile, &size) || size.QuadPart <= 0 || size.QuadPart > 4 * 1024 * 1024) {
        CloseHandle(hFile);
        return false;
    }
    contentOut.resize(static_cast<size_t>(size.QuadPart));
    DWORD bytesRead = 0;
    BOOL ok = ReadFile(hFile, &contentOut[0], static_cast<DWORD>(size.QuadPart), &bytesRead, nullptr);
    CloseHandle(hFile);
    if (!ok) return false;
    contentOut.resize(bytesRead);
    return true;
}

static bool WriteFileBytes(const std::wstring& path, const std::string& content) {
    HANDLE hFile = CreateFileW(path.c_str(), GENERIC_WRITE, FILE_SHARE_READ,
                               nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hFile == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    BOOL ok = content.empty()
        ? TRUE
        : WriteFile(hFile, content.data(), static_cast<DWORD>(content.size()), &written, nullptr);
    CloseHandle(hFile);
    return ok && written == content.size();
}

// bbLean cross-process packet per BBSendData.h
struct BBSendDataHeader {
    WPARAM wParam;
    BYTE lParam_data[1];
};

static bool SendBBData(HWND hBB, HWND hwndSelf, UINT bbMsg, WPARAM wParam, const void* data, int dataSize) {
    if (!hBB || !IsWindow(hBB)) return false;
    if (data && dataSize < 0) {
        dataSize = static_cast<int>(std::strlen(static_cast<const char*>(data)) + 1);
    }
    size_t hdrSize = offsetof(BBSendDataHeader, lParam_data);
    size_t payloadSize = (data && dataSize > 0) ? static_cast<size_t>(dataSize) : 0;
    std::vector<BYTE> packet(hdrSize + payloadSize, 0);
    auto* pHdr = reinterpret_cast<BBSendDataHeader*>(packet.data());
    pHdr->wParam = wParam;
    if (payloadSize > 0) {
        std::memcpy(pHdr->lParam_data, data, payloadSize);
    }

    COPYDATASTRUCT cds{};
    cds.dwData = bbMsg;
    cds.cbData = static_cast<DWORD>(packet.size());
    cds.lpData = packet.data();

    DWORD_PTR res = 0;
    LRESULT ok = SendMessageTimeoutW(hBB, WM_COPYDATA, reinterpret_cast<WPARAM>(hwndSelf),
                                     reinterpret_cast<LPARAM>(&cds),
                                     SMTO_ABORTIFHUNG | SMTO_NORMAL, 400, &res);
    return (ok != 0);
}

static bool SendBBBroam(HWND hBB, HWND hwndSelf, const char* broam) {
    if (!hBB || !IsWindow(hBB) || !broam || !*broam) return false;
    return SendBBData(hBB, hwndSelf, BB_BROADCAST, 0, broam, -1);
}

static void RegisterBBMessages(AppState* app, bool add) {
    if (!app || !app->hBB || !IsWindow(app->hBB) || !app->hwndMain) return;
    static const UINT msgs[] = {
        BB_RECONFIGURE,
        BB_SETSTYLE,
        BB_EXITTYPE,
        BB_DESKTOPINFO,
        BB_REDRAWGUI,
        0
    };
    SendBBData(app->hBB, app->hwndMain,
               add ? BB_REGISTERMESSAGE : BB_UNREGISTERMESSAGE,
               reinterpret_cast<WPARAM>(app->hwndMain),
               msgs, sizeof(msgs));
}

static bool GetBBLeanRcPath(HWND hBB, std::wstring& outDir, std::wstring& outRcPath) {
    if (!hBB || !IsWindow(hBB)) return false;

    DWORD pid = 0;
    GetWindowThreadProcessId(hBB, &pid);
    if (!pid) return false;

    HANDLE hProc = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, pid);
    if (!hProc) return false;

    wchar_t bbExePath[MAX_PATH]{};
    DWORD len = GetModuleFileNameExW(hProc, nullptr, bbExePath, MAX_PATH);
    CloseHandle(hProc);
    if (len == 0) return false;

    std::wstring bbPath(bbExePath);
    size_t slash = bbPath.find_last_of(L"\\/");
    if (slash == std::wstring::npos) return false;
    outDir = bbPath.substr(0, slash);
    outRcPath = outDir + L"\\blackbox.rc";
    return true;
}

static void ParseWorkspaceNamesList(const std::string& raw, std::wstring outNames[4]) {
    std::stringstream ss(raw);
    std::string item;
    int idx = 0;
    while (std::getline(ss, item, ',') && idx < 4) {
        std::string t = TrimA(item);
        if (!t.empty()) {
            outNames[idx] = Utf8OrAnsiToWide(t);
        }
        ++idx;
    }
}

static bool IsWorkspaceNamesKey(const std::string& keyLower) {
    if (keyLower == "session.screen0.workspacenames" ||
        keyLower == "workspacenames" ||
        keyLower == "session.workspacenames" ||
        keyLower == "session.screen0.workspaces.names") {
        return true;
    }
    const std::string suf1 = ".workspacenames";
    if (keyLower.size() > suf1.size() &&
        keyLower.compare(keyLower.size() - suf1.size(), suf1.size(), suf1) == 0) {
        return true;
    }
    const std::string suf2 = ".workspaces.names";
    if (keyLower.size() > suf2.size() &&
        keyLower.compare(keyLower.size() - suf2.size(), suf2.size(), suf2) == 0) {
        return true;
    }
    return false;
}

static bool ReadBBLeanWorkspaceNamesFromRcText(const std::string& rcContent, std::wstring outNames[4]) {
    std::istringstream rcStream(rcContent);
    std::string line;
    bool firstLine = true;
    while (std::getline(rcStream, line)) {
        if (firstLine) {
            firstLine = false;
            if (line.size() >= 3 &&
                static_cast<unsigned char>(line[0]) == 0xEF &&
                static_cast<unsigned char>(line[1]) == 0xBB &&
                static_cast<unsigned char>(line[2]) == 0xBF) {
                line.erase(0, 3);
            }
        }
        std::string clean = TrimA(line);
        if (clean.empty() || clean[0] == '!' || clean[0] == '#' || clean[0] == ';') continue;
        size_t colon = clean.find(':');
        if (colon == std::string::npos) continue;
        std::string key = ToLowerA(TrimA(clean.substr(0, colon)));
        if (IsWorkspaceNamesKey(key)) {
            std::string val = TrimA(clean.substr(colon + 1));
            if (!val.empty()) {
                ParseWorkspaceNamesList(val, outNames);
                return true;
            }
        }
    }
    return false;
}

static std::wstring FormatWorkspaceButtonName(const std::wstring& raw, int index) {
    if (raw.empty()) {
        static const wchar_t* defNames[4] = { L"One", L"Two", L"Three", L"Four" };
        return (index >= 0 && index < 4) ? defNames[index] : L"WS";
    }
    return raw;
}

static bool ReadBBLeanWorkspaceNamesFromDir(const std::wstring& bbDir, const std::string& primaryRcContent,
                                             std::wstring outNames[4]) {
    outNames[0] = L"One";
    outNames[1] = L"Two";
    outNames[2] = L"Three";
    outNames[3] = L"Four";

    if (!primaryRcContent.empty() && ReadBBLeanWorkspaceNamesFromRcText(primaryRcContent, outNames)) {
        return true;
    }
    static const wchar_t* extraFiles[3] = { L"\\extensions.rc", L"\\bblean.rc", L"\\bbLean.rc" };
    for (const wchar_t* fname : extraFiles) {
        std::string extra;
        if (ReadFileBytes(bbDir + fname, extra) && ReadBBLeanWorkspaceNamesFromRcText(extra, outNames)) {
            return true;
        }
    }
    return false;
}

static void SyncBBLeanWorkspaceNamesFromRc(AppState* app, bool force) {
    if (!app || !app->hBB || !IsWindow(app->hBB)) return;
    std::wstring bbDir, rcPath;
    if (!GetBBLeanRcPath(app->hBB, bbDir, rcPath)) return;
    app->bbRcPath = rcPath;

    WIN32_FILE_ATTRIBUTE_DATA fad{};
    if (!GetFileAttributesExW(app->bbRcPath.c_str(), GetFileExInfoStandard, &fad)) return;
    if (!force && app->hasBbRcTime && CompareFileTime(&fad.ftLastWriteTime, &app->bbRcLastWrite) == 0) {
        return;
    }

    std::string rcContent;
    if (!ReadFileBytes(app->bbRcPath, rcContent)) return;
    app->bbRcLastWrite = fad.ftLastWriteTime;
    app->hasBbRcTime = true;

    std::wstring nextNames[4];
    ReadBBLeanWorkspaceNamesFromDir(bbDir, rcContent, nextNames);

    bool changed = false;
    for (int i = 0; i < 4; ++i) {
        if (app->wsNames[i] != nextNames[i]) {
            app->wsNames[i] = nextNames[i];
            changed = true;
        }
    }
    if (changed && app->hwndMain) {
        InvalidateRect(app->hwndMain, &app->switchRect, FALSE);
    }
}

static void WriteBBLeanWorkspaceNamesToRc(AppState* app) {
    if (!app || !app->hBB || !IsWindow(app->hBB)) return;
    if (app->bbRcPath.empty()) {
        std::wstring bbDir;
        if (!GetBBLeanRcPath(app->hBB, bbDir, app->bbRcPath)) return;
    }

    std::string rcContent;
    if (!ReadFileBytes(app->bbRcPath, rcContent)) return;

    std::string nl = (rcContent.find("\r\n") != std::string::npos) ? "\r\n" : "\n";
    bool endsWithNewline = (!rcContent.empty() && rcContent.back() == '\n');
    bool isUtf8 = (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS,
                                       rcContent.data(), static_cast<int>(rcContent.size()),
                                       nullptr, 0) > 0);
    UINT outCp = isUtf8 ? CP_UTF8 : CP_ACP;

    std::vector<std::string> lines;
    {
        std::istringstream iss(rcContent);
        std::string ln;
        while (std::getline(iss, ln)) {
            if (!ln.empty() && ln.back() == '\r') ln.pop_back();
            lines.push_back(ln);
        }
    }

    bool replaced = false;
    for (std::string& ln : lines) {
        std::string clean = TrimA(ln);
        if (clean.empty() || clean[0] == '!' || clean[0] == '#' || clean[0] == ';') continue;
        size_t colon = clean.find(':');
        if (colon == std::string::npos) continue;
        std::string keyLower = ToLowerA(TrimA(clean.substr(0, colon)));
        if (IsWorkspaceNamesKey(keyLower)) {
            std::vector<std::string> extras;
            std::string existingVal = TrimA(clean.substr(colon + 1));
            std::stringstream vs(existingVal);
            std::string item;
            int idx = 0;
            while (std::getline(vs, item, ',')) {
                if (idx >= 4) extras.push_back(TrimA(item));
                ++idx;
            }

            std::string newVal;
            for (int i = 0; i < 4; ++i) {
                if (i > 0) newVal += ", ";
                std::wstring safe = app->wsNames[i];
                for (wchar_t& ch : safe) {
                    if (ch == L',') ch = L' ';
                }
                newVal += WideToCodePage(safe, outCp);
            }
            for (const auto& ex : extras) {
                newVal += ", " + ex;
            }

            size_t rawColon = ln.find(':');
            std::string keyOrig = (rawColon != std::string::npos) ? ln.substr(0, rawColon) : "session.screen0.workspaceNames";
            ln = keyOrig + ": " + newVal;
            replaced = true;
            break;
        }
    }

    if (!replaced) {
        std::string newVal;
        for (int i = 0; i < 4; ++i) {
            if (i > 0) newVal += ", ";
            std::wstring safe = app->wsNames[i];
            for (wchar_t& ch : safe) {
                if (ch == L',') ch = L' ';
            }
            newVal += WideToCodePage(safe, outCp);
        }
        lines.push_back("session.screen0.workspaceNames: " + newVal);
    }

    std::string rebuilt;
    rebuilt.reserve(rcContent.size() + 128);
    for (size_t i = 0; i < lines.size(); ++i) {
        rebuilt += lines[i];
        if (i + 1 < lines.size() || endsWithNewline) {
            rebuilt += nl;
        }
    }

    if (WriteFileBytes(app->bbRcPath, rebuilt)) {
        WIN32_FILE_ATTRIBUTE_DATA fad{};
        if (GetFileAttributesExW(app->bbRcPath.c_str(), GetFileExInfoStandard, &fad)) {
            app->bbRcLastWrite = fad.ftLastWriteTime;
            app->hasBbRcTime = true;
        }
        SendBBBroam(app->hBB, app->hwndMain, "@BBCore.Reconfigure");
    }
}

struct ParsedBBItem {
    SurfaceStyle surf{};
    COLORREF textColor = RGB(18, 20, 26);
    COLORREF picColor = RGB(18, 20, 26);
    bool hasSurf = false;
    bool hasColor = false;
    bool hasColorTo = false;
    bool hasText = false;
    bool hasPic = false;
};

static bool MatchBBItemProperty(const std::string& key, const std::string& prefix,
                                const std::string& val, ParsedBBItem& dst) {
    if (key == prefix || key == prefix + ".appearance") {
        ParseSurfaceFlags(val, dst.surf);
        dst.hasSurf = true;
        return true;
    }
    if (key == prefix + ".color" || key == prefix + ".color1") {
        COLORREF c = 0;
        if (ParseBlackboxColor(val, c)) { dst.surf.color = c; dst.hasColor = true; }
        return true;
    }
    if (key == prefix + ".colorto" || key == prefix + ".color2") {
        COLORREF c = 0;
        if (ParseBlackboxColor(val, c)) { dst.surf.colorTo = c; dst.hasColorTo = true; }
        return true;
    }
    if (key == prefix + ".textcolor") {
        COLORREF c = 0;
        if (ParseBlackboxColor(val, c)) { dst.textColor = c; dst.hasText = true; }
        return true;
    }
    if (key == prefix + ".piccolor") {
        COLORREF c = 0;
        if (ParseBlackboxColor(val, c)) { dst.picColor = c; dst.hasPic = true; }
        return true;
    }
    return false;
}

static void FinalizeBBItem(ParsedBBItem& item, const ParsedBBItem& parent, bool forceTextFromParent) {
    if (item.surf.parentRelative || (!item.hasColor && !item.hasSurf)) {
        if (item.surf.parentRelative) {
            SurfaceStyle base = parent.surf;
            base.parentRelative = true;
            base.sunken = item.hasSurf ? item.surf.sunken : base.sunken;
            base.flat = item.hasSurf ? item.surf.flat : base.flat;
            base.bevel2 = item.hasSurf ? item.surf.bevel2 : base.bevel2;
            item.surf = base;
            item.hasColor = parent.hasColor;
            item.hasColorTo = parent.hasColorTo;
        } else {
            item.surf = parent.surf;
            item.hasColor = parent.hasColor;
            item.hasColorTo = parent.hasColorTo;
        }
    } else {
        if (!item.hasColor) {
            item.surf.color = parent.surf.color;
            item.surf.colorTo = parent.surf.colorTo;
        } else if (!item.hasColorTo) {
            item.surf.colorTo = item.surf.color;
        }
    }
    if (!item.hasText) {
        item.textColor = (forceTextFromParent || item.surf.parentRelative)
            ? parent.textColor
            : AutoContrastText(MixColor(item.surf.color, item.surf.colorTo, 0.5));
    }
    if (!item.hasPic) {
        item.picColor = item.hasText ? item.textColor : (parent.hasPic ? parent.picColor : item.textColor);
    }
}

static bool ReadBBLeanStyle(HWND hBB, AppState* app, ThemePalette& out) {
    std::wstring bbDir, rcPath;
    if (!GetBBLeanRcPath(hBB, bbDir, rcPath)) return false;
    app->bbRcPath = rcPath;

    std::string rcContent;
    if (!ReadFileBytes(rcPath, rcContent)) return false;

    WIN32_FILE_ATTRIBUTE_DATA fad{};
    if (GetFileAttributesExW(rcPath.c_str(), GetFileExInfoStandard, &fad)) {
        app->bbRcLastWrite = fad.ftLastWriteTime;
        app->hasBbRcTime = true;
    }

    std::string styleRel;
    std::istringstream rcStream(rcContent);
    std::string line;
    bool firstLine = true;
    while (std::getline(rcStream, line)) {
        if (firstLine) {
            firstLine = false;
            if (line.size() >= 3 &&
                static_cast<unsigned char>(line[0]) == 0xEF &&
                static_cast<unsigned char>(line[1]) == 0xBB &&
                static_cast<unsigned char>(line[2]) == 0xBF) {
                line.erase(0, 3);
            }
        }
        std::string clean = TrimA(line);
        if (clean.empty() || clean[0] == '!' || clean[0] == '#' || clean[0] == ';') continue;
        size_t colon = clean.find(':');
        if (colon == std::string::npos) continue;
        std::string key = ToLowerA(TrimA(clean.substr(0, colon)));
        std::string val = TrimA(clean.substr(colon + 1));
        if (key == "session.stylefile" || key == "session.screen0.stylefile") {
            styleRel = val;
            break;
        }
    }

    std::wstring parsedNames[4];
    ReadBBLeanWorkspaceNamesFromDir(bbDir, rcContent, parsedNames);
    for (int i = 0; i < 4; ++i) {
        app->wsNames[i] = parsedNames[i];
    }
    if (styleRel.empty()) return false;

    std::wstring stylePath = ResolveBBPath(bbDir, styleRel);
    std::string styleContent;
    if (!ReadFileBytes(stylePath, styleContent)) return false;

    app->bbStylePath = stylePath;
    WIN32_FILE_ATTRIBUTE_DATA sfad{};
    if (GetFileAttributesExW(stylePath.c_str(), GetFileExInfoStandard, &sfad)) {
        app->bbStyleLastWrite = sfad.ftLastWriteTime;
        app->hasBbStyleTime = true;
    }

    ParsedBBItem toolbar{}, tbLabel{}, tbWinLabel{}, tbClock{}, tbBtn{}, tbBtnP{};
    ParsedBBItem menuTitle{}, menuFrame{}, menuHilite{};
    ParsedBBItem winTitleFocus{}, winLabelFocus{};
    COLORREF globalBorder = RGB(48, 48, 48);
    COLORREF wildcardText = RGB(240, 240, 240);
    COLORREF wildcardPic = RGB(240, 240, 240);
    bool hasGlobalBorder = false, hasWildcardText = false, hasWildcardPic = false;
    bool is070 = false;
    std::wstring fontName;

    std::istringstream styleStream(styleContent);
    firstLine = true;
    while (std::getline(styleStream, line)) {
        if (firstLine) {
            firstLine = false;
            if (line.size() >= 3 &&
                static_cast<unsigned char>(line[0]) == 0xEF &&
                static_cast<unsigned char>(line[1]) == 0xBB &&
                static_cast<unsigned char>(line[2]) == 0xBF) {
                line.erase(0, 3);
            }
        }
        std::string clean = TrimA(line);
        if (clean.empty() || clean[0] == '!' || clean[0] == '#' || clean[0] == ';') continue;
        size_t colon = clean.find(':');
        if (colon == std::string::npos) continue;
        std::string key = ToLowerA(TrimA(clean.substr(0, colon)));
        std::string val = TrimA(clean.substr(colon + 1));

        if (key.find("appearance") != std::string::npos) {
            is070 = true;
        }

        if (MatchBBItemProperty(key, "toolbar", val, toolbar)) continue;
        if (MatchBBItemProperty(key, "toolbar.label", val, tbLabel)) continue;
        if (MatchBBItemProperty(key, "toolbar.windowlabel", val, tbWinLabel)) continue;
        if (MatchBBItemProperty(key, "toolbar.clock", val, tbClock)) continue;
        if (MatchBBItemProperty(key, "toolbar.button", val, tbBtn)) continue;
        if (MatchBBItemProperty(key, "toolbar.button.pressed", val, tbBtnP)) continue;
        if (MatchBBItemProperty(key, "menu.title", val, menuTitle)) continue;
        if (MatchBBItemProperty(key, "menu.frame", val, menuFrame)) continue;
        if (MatchBBItemProperty(key, "menu.hilite", val, menuHilite)) continue;
        if (MatchBBItemProperty(key, "window.title.focus", val, winTitleFocus)) continue;
        if (MatchBBItemProperty(key, "window.label.focus", val, winLabelFocus)) continue;

        COLORREF c = 0;
        if (key == "bordercolor" || key == "toolbar.bordercolor" || key == "menu.frame.bordercolor") {
            if (ParseBlackboxColor(val, c) && (!hasGlobalBorder || key == "bordercolor")) {
                globalBorder = c;
                hasGlobalBorder = true;
            }
        } else if (key == "*textcolor" || key == "*.textcolor") {
            if (ParseBlackboxColor(val, c)) { wildcardText = c; hasWildcardText = true; }
        } else if (key == "*piccolor" || key == "*.piccolor") {
            if (ParseBlackboxColor(val, c)) { wildcardPic = c; hasWildcardPic = true; }
        } else if (key == "toolbar.font" || key == "menu.frame.font" || key == "*font" || key == "*.font") {
            std::wstring fn = ExtractFontNameFromStyle(val);
            if (!fn.empty() && (fontName.empty() || key == "toolbar.font")) {
                fontName = fn;
            }
        }
    }

    if (!toolbar.hasColor && !tbLabel.hasColor && !tbBtn.hasColor && !menuFrame.hasColor && !winTitleFocus.hasColor) {
        return false;
    }

    // Resolve root toolbar surface cleanly
    if (!toolbar.hasColor) {
        if (tbLabel.hasColor) toolbar = tbLabel;
        else if (winTitleFocus.hasColor) toolbar = winTitleFocus;
        else if (menuFrame.hasColor) toolbar = menuFrame;
        else toolbar = tbBtn;
    }
    if (!toolbar.hasColorTo) toolbar.surf.colorTo = toolbar.surf.color;
    toolbar.surf.parentRelative = false;
    if (!toolbar.hasText) {
        toolbar.textColor = hasWildcardText
            ? wildcardText
            : AutoContrastText(MixColor(toolbar.surf.color, toolbar.surf.colorTo, 0.5));
    }
    if (!toolbar.hasPic) {
        toolbar.picColor = hasWildcardPic ? wildcardPic : toolbar.textColor;
    }

    // Resolve all bbLean StyleStruct items with proper ParentRelative inheritance
    FinalizeBBItem(tbLabel, toolbar, true);
    FinalizeBBItem(tbWinLabel, tbLabel.hasColor ? tbLabel : toolbar, true);
    FinalizeBBItem(tbClock, tbLabel.hasColor ? tbLabel : toolbar, true);
    FinalizeBBItem(tbBtn, toolbar, false);

    if (!tbBtnP.hasColor && !tbBtnP.surf.parentRelative) {
        if (tbWinLabel.hasColor && !tbWinLabel.surf.parentRelative) {
            tbBtnP = tbWinLabel;
            tbBtnP.surf.sunken = true;
            tbBtnP.surf.flat = false;
        } else if (winLabelFocus.hasColor) {
            tbBtnP = winLabelFocus;
            tbBtnP.surf.sunken = true;
            tbBtnP.surf.flat = false;
        } else {
            tbBtnP = tbBtn;
            tbBtnP.surf.color = ScaleColor(tbBtn.surf.color, 0.78);
            tbBtnP.surf.colorTo = ScaleColor(tbBtn.surf.colorTo, 0.78);
            tbBtnP.surf.sunken = true;
            tbBtnP.surf.flat = false;
        }
    } else {
        FinalizeBBItem(tbBtnP, toolbar, false);
    }

    if (!menuFrame.hasColor) menuFrame = toolbar;
    else if (!menuFrame.hasColorTo) menuFrame.surf.colorTo = menuFrame.surf.color;
    menuFrame.surf.parentRelative = false;
    if (!menuFrame.hasText) {
        menuFrame.textColor = hasWildcardText
            ? wildcardText
            : AutoContrastText(MixColor(menuFrame.surf.color, menuFrame.surf.colorTo, 0.5));
    }

    if (!menuTitle.hasColor) menuTitle = tbWinLabel.hasColor ? tbWinLabel : tbBtnP;
    FinalizeBBItem(menuTitle, menuFrame, false);

    if (!menuHilite.hasColor) {
        menuHilite = tbBtnP;
    } else {
        FinalizeBBItem(menuHilite, menuFrame, false);
    }

    ThemePalette bb{};
    bb.usingBBLean = true;
    bb.is070 = is070;
    bb.fontName = fontName.empty() ? L"Tahoma" : fontName;

    COLORREF panelMid = MixColor(toolbar.surf.color, toolbar.surf.colorTo, 0.5);
    bb.borderColor = hasGlobalBorder ? globalBorder : ScaleColor(panelMid, 0.45);

    // 100% bbLean-styled panels, handles, tabs, trays, wells, buttons, clock, calendar & subpanels (zero hardcoded grey)
    bb.panel = toolbar.surf;
    bb.panelText = toolbar.textColor;

    bb.button = tbBtn.surf;
    bb.buttonPressed = tbBtnP.surf;
    bb.buttonPicColor = tbBtn.hasPic ? tbBtn.picColor : (tbBtn.hasText ? tbBtn.textColor : bb.panelText);

    bb.well = tbLabel.surf;
    if (bb.well.parentRelative) {
        bb.well.color = ScaleColor(toolbar.surf.color, 0.88);
        bb.well.colorTo = ScaleColor(toolbar.surf.colorTo, 0.88);
        bb.well.parentRelative = false;
    }
    bb.well.sunken = true;

    bb.iconTray = tbLabel.surf;
    if (!bb.iconTray.parentRelative) {
        bb.iconTray.flat = true;
    }
    COLORREF trayMid = MixColor(bb.iconTray.color, bb.iconTray.colorTo, 0.5);
    bb.trayText = (std::abs(ColorLuminance(tbLabel.textColor) - ColorLuminance(trayMid)) >= 65)
        ? tbLabel.textColor
        : AutoContrastText(trayMid);

    bb.clockSurf = tbClock.surf;

    // Switch grid recessed gutter and bbLean workspace buttons
    bb.switchWell = bb.well;
    bb.switchWell.sunken = true;
    bb.switchWell.flat = false;

    bb.wsNormal = tbBtn.surf;
    bb.wsNormalText = (std::abs(ColorLuminance(tbBtn.textColor) - ColorLuminance(MixColor(bb.wsNormal.color, bb.wsNormal.colorTo, 0.5))) >= 65)
        ? tbBtn.textColor
        : AutoContrastText(MixColor(bb.wsNormal.color, bb.wsNormal.colorTo, 0.5));

    bb.activeWs = tbBtnP.surf;
    bb.activeWs.sunken = true;
    bb.activeWs.flat = false;
    COLORREF wsNormMid = MixColor(bb.wsNormal.color, bb.wsNormal.colorTo, 0.5);
    COLORREF wsActMid = MixColor(bb.activeWs.color, bb.activeWs.colorTo, 0.5);
    if (std::abs(ColorLuminance(wsActMid) - ColorLuminance(wsNormMid)) < 22) {
        bool lightNorm = (ColorLuminance(wsNormMid) > 128);
        bb.activeWs.color = lightNorm ? ScaleColor(bb.wsNormal.color, 0.72) : MixColor(bb.wsNormal.color, RGB(230, 238, 248), 0.34);
        bb.activeWs.colorTo = ScaleColor(bb.activeWs.color, 0.88);
        bb.activeWs.parentRelative = false;
    }
    wsActMid = MixColor(bb.activeWs.color, bb.activeWs.colorTo, 0.5);
    bb.activeWsText = (tbBtnP.hasText && std::abs(ColorLuminance(tbBtnP.textColor) - ColorLuminance(wsActMid)) >= 65)
        ? tbBtnP.textColor
        : AutoContrastText(wsActMid);
    bb.activeWsOutline = winLabelFocus.hasColor
        ? winLabelFocus.surf.color
        : (tbWinLabel.hasColor ? tbWinLabel.surf.color : MixColor(wsActMid, bb.activeWsText, 0.45));
    if (std::abs(ColorLuminance(bb.activeWsOutline) - ColorLuminance(wsActMid)) < 32) {
        bb.activeWsOutline = MixColor(wsActMid, bb.activeWsText, 0.55);
    }

    // Calendar widget & popup from bbLean menu.* style
    bb.menuTitle = menuTitle.surf;
    bb.menuTitleText = menuTitle.textColor;
    bb.menuFrame = menuFrame.surf;
    bb.menuFrameText = menuFrame.textColor;
    bb.menuHilite = menuHilite.surf;
    bb.menuHiliteText = menuHilite.textColor;

    bb.calBannerBg = MixColor(menuTitle.surf.color, menuTitle.surf.colorTo, 0.5);
    bb.calBannerText = AutoContrastText(bb.calBannerBg);
    bb.calPageBg = MixColor(menuFrame.surf.color, menuFrame.surf.colorTo, 0.5);
    bb.calPageText = AutoContrastText(bb.calPageBg);

    COLORREF clkMid = MixColor(bb.clockSurf.color, bb.clockSurf.colorTo, 0.5);
    bb.clockFaceBg = (ColorLuminance(clkMid) > 128)
        ? MixColor(clkMid, RGB(255, 255, 255), 0.25)
        : MixColor(clkMid, RGB(255, 255, 255), 0.14);
    bb.clockHands = AutoContrastText(bb.clockFaceBg);

    bb.ledOff = ScaleColor(panelMid, 0.55);
    bb.ledOn = (ColorLuminance(menuHilite.surf.color) > 140)
        ? menuHilite.surf.color
        : RGB(236, 212, 54);

    out = bb;
    return true;
}

static void RebuildFonts(AppState* app) {
    if (app->hFontMain) DeleteObject(app->hFontMain);
    if (app->hFontSmall) DeleteObject(app->hFontSmall);
    if (app->hFontBold) DeleteObject(app->hFontBold);
    if (app->hFontCalDay) DeleteObject(app->hFontCalDay);

    const wchar_t* face = app->theme.fontName.empty() ? L"Segoe UI" : app->theme.fontName.c_str();
    app->hFontMain = CreateFontW(-11, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                 DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                 CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, face);
    app->hFontSmall = CreateFontW(-9, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                                  DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                  CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, face);
    app->hFontBold = CreateFontW(-10, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                                 DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                 CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, face);
    app->hFontCalDay = CreateFontW(-17, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                                   DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                   CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, face);
}

static void RefreshTheme(AppState* app) {
    ThemePalette next{};
    bool bbLoaded = false;
    if (app->hBB && IsWindow(app->hBB)) {
        ThemePalette bbTheme{};
        if (ReadBBLeanStyle(app->hBB, app, bbTheme)) {
            next = bbTheme;
            bbLoaded = true;
        }
    }
    if (!bbLoaded) {
        next = app->useCdeColors ? BuildCdeClassicTheme() : BuildWindowsTheme();
        for (int i = 0; i < 4; ++i) {
            app->wsNames[i] = app->customWsNames[i];
        }
    }
    app->theme = next;
    RebuildFonts(app);
    if (app->hwndMain) InvalidateRect(app->hwndMain, nullptr, FALSE);
    for (const auto& s : app->leftSlots) {
        if (s.hwndSub && IsWindowVisible(s.hwndSub)) InvalidateRect(s.hwndSub, nullptr, FALSE);
    }
    for (const auto& s : app->rightSlots) {
        if (s.hwndSub && IsWindowVisible(s.hwndSub)) InvalidateRect(s.hwndSub, nullptr, FALSE);
    }
    if (app->hwndCal && IsWindowVisible(app->hwndCal)) InvalidateRect(app->hwndCal, nullptr, FALSE);
}

// ---------------------------------------------------------------------------
// Icon Extraction & Hybrid Windows / WSLg Launching
// ---------------------------------------------------------------------------
typedef UINT (WINAPI* PFN_PrivateExtractIconsW)(LPCWSTR, int, int, int, HICON*, UINT*, UINT, UINT);

static std::wstring NormalizePath(const std::wstring& p) {
    std::wstring low = ToLowerW(p);
    if (low == L"control.exe printers" || low == L"control printers" || low == L"control.exe /printers") {
        return L"explorer.exe shell:PrintersFolder";
    }
    return p;
}

static HICON LoadImageFileGdiplus(const std::wstring& path, int desiredSize) {
    if (path.empty()) return nullptr;
    Gdiplus::Bitmap* bitmap = Gdiplus::Bitmap::FromFile(path.c_str());
    if (!bitmap || bitmap->GetLastStatus() != Gdiplus::Ok) {
        if (bitmap) delete bitmap;
        return nullptr;
    }
    Gdiplus::Bitmap* scaledBitmap = new Gdiplus::Bitmap(desiredSize, desiredSize, PixelFormat32bppARGB);
    Gdiplus::Graphics g(scaledBitmap);
    g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
    g.Clear(Gdiplus::Color(0, 0, 0, 0));
    g.DrawImage(bitmap, 0, 0, desiredSize, desiredSize);
    HICON hIcon = nullptr;
    scaledBitmap->GetHICON(&hIcon);
    delete scaledBitmap;
    delete bitmap;
    return hIcon;
}

struct DesktopEntryInfo {
    std::wstring name;
    std::wstring exec;
    std::wstring icon;
    bool terminal = false;
};

static std::wstring DeriveLabelFromPath(const std::wstring& path);
static bool ParseWslUncPath(const std::wstring& path, std::wstring& distroOut, std::wstring& linuxPathOut);
static bool ParseWslDesktopFile(const std::wstring& desktopPath, DesktopEntryInfo& info);
static HICON LoadScaledIcon(const std::wstring& path, int desiredSize, int depth = 0);

static std::wstring GetWslUncRoot(const std::wstring& path, const std::wstring& distro) {
    std::wstring low = ToLowerW(path);
    if (low.rfind(L"\\\\wsl$\\", 0) == 0) {
        return L"\\\\wsl$\\" + distro;
    }
    return L"\\\\wsl.localhost\\" + distro;
}

static bool FindWslDesktopForBinary(const std::wstring& uncRoot, const std::wstring& binName, DesktopEntryInfo& dei) {
    static const std::vector<std::wstring> appDirs = {
        L"\\usr\\share\\applications\\",
        L"\\usr\\local\\share\\applications\\"
    };
    for (const auto& dir : appDirs) {
        std::wstring testDesk = uncRoot + dir + binName + L".desktop";
        if (ParseWslDesktopFile(testDesk, dei)) {
            return true;
        }
    }
    return false;
}

static HICON LoadIconByFileOrGdiplus(const std::wstring& filePath, int desiredSize) {
    if (filePath.empty()) return nullptr;
    std::wstring low = ToLowerW(filePath);
    if (low.size() >= 4 && low.rfind(L".ico") == low.size() - 4) {
        HICON hIc = static_cast<HICON>(LoadImageW(nullptr, filePath.c_str(), IMAGE_ICON,
                                                  desiredSize, desiredSize, LR_LOADFROMFILE));
        if (hIc) return hIc;
    }
    return LoadImageFileGdiplus(filePath, desiredSize);
}

static HICON ResolveWslIcon(const std::wstring& path, int desiredSize) {
    std::wstring distro, linuxPath;
    if (!ParseWslUncPath(path, distro, linuxPath)) return nullptr;

    std::wstring uncRoot = GetWslUncRoot(path, distro);
    DesktopEntryInfo dei{};
    bool foundDei = false;

    std::wstring lowPath = ToLowerW(path);
    if (lowPath.size() >= 8 && lowPath.rfind(L".desktop") == lowPath.size() - 8) {
        foundDei = ParseWslDesktopFile(path, dei);
    } else {
        size_t lastSlash = linuxPath.find_last_of(L'/');
        if (lastSlash != std::wstring::npos) {
            std::wstring binName = linuxPath.substr(lastSlash + 1);
            foundDei = FindWslDesktopForBinary(uncRoot, binName, dei);
        }
    }

    if (foundDei && !dei.icon.empty()) {
        std::wstring iconSpec = dei.icon;
        if (iconSpec[0] == L'/') {
            std::wstring winUnc = uncRoot;
            for (wchar_t ch : iconSpec) winUnc.push_back(ch == L'/' ? L'\\' : ch);
            if (HICON hIc = LoadIconByFileOrGdiplus(winUnc, desiredSize)) return hIc;
            if (HICON hIc = LoadIconByFileOrGdiplus(winUnc + L".png", desiredSize)) return hIc;
            if (HICON hIc = LoadIconByFileOrGdiplus(winUnc + L".ico", desiredSize)) return hIc;
        } else {
            std::wstring baseDir = uncRoot + L"\\usr\\share\\";
            static const std::vector<std::wstring> subDirs = {
                L"pixmaps\\",
                L"icons\\hicolor\\48x48\\apps\\",
                L"icons\\hicolor\\64x64\\apps\\",
                L"icons\\hicolor\\128x128\\apps\\",
                L"icons\\hicolor\\32x32\\apps\\",
                L"icons\\hicolor\\256x256\\apps\\",
                L"icons\\Adwaita\\48x48\\apps\\",
                L"icons\\breeze\\apps\\48\\",
                L"icons\\gnome\\48x48\\apps\\"
            };
            static const std::vector<std::wstring> exts = { L".png", L".ico", L".bmp", L".jpg", L"" };
            for (const auto& sub : subDirs) {
                for (const auto& ext : exts) {
                    std::wstring fullUnc = baseDir + sub + iconSpec + ext;
                    if (HICON hIc = LoadIconByFileOrGdiplus(fullUnc, desiredSize)) return hIc;
                }
            }
        }
    }

    wchar_t sysDir[MAX_PATH]{};
    GetSystemDirectoryW(sysDir, MAX_PATH);
    std::wstring wslExe = std::wstring(sysDir) + L"\\wsl.exe";
    SHFILEINFOW sfi{};
    UINT flags = SHGFI_ICON | ((desiredSize <= 16) ? SHGFI_SMALLICON : SHGFI_LARGEICON);
    if (SHGetFileInfoW(wslExe.c_str(), 0, &sfi, sizeof(sfi), flags) && sfi.hIcon) {
        return sfi.hIcon;
    }
    return nullptr;
}

static HICON ExtractFromModuleIndex(const std::wstring& modPath, int iconIndex, int desiredSize) {
    static PFN_PrivateExtractIconsW pExtract = nullptr;
    static bool searched = false;
    if (!searched) {
        searched = true;
        LoadProc(GetModuleHandleW(L"user32.dll"), "PrivateExtractIconsW", pExtract);
    }
    if (pExtract) {
        HICON hIcon = nullptr;
        UINT id = 0;
        UINT count = pExtract(modPath.c_str(), iconIndex, desiredSize, desiredSize, &hIcon, &id, 1, 0);
        if (count >= 1 && hIcon) return hIcon;
    }
    return ExtractIconW(nullptr, modPath.c_str(), static_cast<UINT>(iconIndex));
}

static bool TryResolveWslFromArgs(const std::wstring& args, const std::wstring& lnkPath, int desiredSize, HICON& outIcon) {
    // Parse -d <distro> if present (typical for WSLg Start Menu .lnk shortcuts)
    std::wstring distro;
    std::wstring lowArgs = ToLowerW(args);
    size_t dPos = lowArgs.find(L"-d ");
    if (dPos == std::wstring::npos) dPos = lowArgs.find(L"--distribution ");
    if (dPos != std::wstring::npos) {
        size_t valStart = args.find(L' ', dPos);
        if (valStart != std::wstring::npos) {
            while (valStart < args.size() && args[valStart] == L' ') ++valStart;
            if (valStart < args.size()) {
                if (args[valStart] == L'"') {
                    size_t endQ = args.find(L'"', valStart + 1);
                    if (endQ != std::wstring::npos) distro = args.substr(valStart + 1, endQ - valStart - 1);
                } else {
                    size_t endS = args.find(L' ', valStart);
                    distro = (endS == std::wstring::npos) ? args.substr(valStart) : args.substr(valStart, endS - valStart);
                }
            }
        }
    }
    if (distro.empty()) return false;

    // Try binary/command after " -- "
    std::wstring appName;
    size_t sepPos = args.find(L" -- ");
    if (sepPos != std::wstring::npos) {
        std::wstring cmdPart = args.substr(sepPos + 4);
        size_t i = 0;
        while (i < cmdPart.size() && (cmdPart[i] == L' ' || cmdPart[i] == L'"')) ++i;
        size_t endTok = i;
        while (endTok < cmdPart.size() && cmdPart[endTok] != L' ' && cmdPart[endTok] != L'"') ++endTok;
        if (endTok > i) {
            std::wstring tok = cmdPart.substr(i, endTok - i);
            size_t sl = tok.find_last_of(L'/');
            appName = (sl == std::wstring::npos) ? tok : tok.substr(sl + 1);
        }
    }
    if (appName.empty()) {
        appName = DeriveLabelFromPath(lnkPath);
    }
    if (!appName.empty()) {
        std::wstring deskPath = L"\\\\wsl.localhost\\" + distro + L"\\usr\\share\\applications\\" + appName + L".desktop";
        outIcon = ResolveWslIcon(deskPath, desiredSize);
        if (outIcon) return true;
        std::wstring lowName = ToLowerW(appName);
        if (lowName != appName) {
            deskPath = L"\\\\wsl.localhost\\" + distro + L"\\usr\\share\\applications\\" + lowName + L".desktop";
            outIcon = ResolveWslIcon(deskPath, desiredSize);
            if (outIcon) return true;
        }
    }
    return false;
}

static HICON LoadShortcutIcon(const std::wstring& lnkPath, int desiredSize, int depth) {
    if (depth >= 3) return nullptr;

    HICON hIcon = nullptr;
    IShellLinkW* pShellLink = nullptr;
    if (SUCCEEDED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER,
                                   IID_IShellLinkW, reinterpret_cast<void**>(&pShellLink)))) {
        IPersistFile* pPersistFile = nullptr;
        if (SUCCEEDED(pShellLink->QueryInterface(IID_IPersistFile, reinterpret_cast<void**>(&pPersistFile)))) {
            if (SUCCEEDED(pPersistFile->Load(lnkPath.c_str(), STGM_READ))) {
                wchar_t iconPath[MAX_PATH]{};
                int iconIndex = 0;
                if (SUCCEEDED(pShellLink->GetIconLocation(iconPath, MAX_PATH, &iconIndex)) && iconPath[0] != L'\0') {
                    wchar_t expanded[MAX_PATH]{};
                    ExpandEnvironmentStringsW(iconPath, expanded, MAX_PATH);
                    std::wstring expStr(expanded);
                    std::wstring expLow = ToLowerW(expStr);
                    bool isGenericWslHost = (expLow.find(L"wslg.exe") != std::wstring::npos ||
                                             expLow.find(L"wsl.exe") != std::wstring::npos);
                    if (!isGenericWslHost) {
                        if (expLow.size() >= 4 && expLow.rfind(L".ico") == expLow.size() - 4) {
                            hIcon = static_cast<HICON>(LoadImageW(nullptr, expanded, IMAGE_ICON,
                                                                  desiredSize, desiredSize, LR_LOADFROMFILE));
                        } else if (expLow.size() >= 4 &&
                                   (expLow.rfind(L".png") == expLow.size() - 4 ||
                                    expLow.rfind(L".bmp") == expLow.size() - 4 ||
                                    expLow.rfind(L".jpg") == expLow.size() - 4)) {
                            hIcon = LoadImageFileGdiplus(expStr, desiredSize);
                        }
                        if (!hIcon) {
                            hIcon = ExtractFromModuleIndex(expStr, iconIndex, desiredSize);
                        }
                    }
                }
                if (!hIcon) {
                    wchar_t target[MAX_PATH]{};
                    wchar_t args[1024]{};
                    pShellLink->GetArguments(args, 1024);
                    if (SUCCEEDED(pShellLink->GetPath(target, MAX_PATH, nullptr, SLGP_UNCPRIORITY)) && target[0] != L'\0') {
                        std::wstring tgtLow = ToLowerW(target);
                        if (tgtLow.find(L"wslg.exe") != std::wstring::npos || tgtLow.find(L"wsl.exe") != std::wstring::npos) {
                            HICON hWsl = nullptr;
                            if (TryResolveWslFromArgs(args, lnkPath, desiredSize, hWsl) && hWsl) {
                                hIcon = hWsl;
                            }
                        }
                        if (!hIcon) {
                            hIcon = LoadScaledIcon(target, desiredSize, depth + 1);
                        }
                    }
                }
            }
            pPersistFile->Release();
        }
        pShellLink->Release();
    }
    return hIcon;
}

static HICON LoadScaledIcon(const std::wstring& path, int desiredSize, int depth) {
    if (path.empty()) return nullptr;

    std::wstring low = ToLowerW(path);
    if (low.rfind(L"explorer.exe ", 0) == 0) {
        wchar_t winDir[MAX_PATH]{};
        GetWindowsDirectoryW(winDir, MAX_PATH);
        wchar_t sysDir[MAX_PATH]{};
        GetSystemDirectoryW(sysDir, MAX_PATH);
        if (low.find(L"printersfolder") != std::wstring::npos) {
            return ExtractFromModuleIndex(std::wstring(sysDir) + L"\\shell32.dll", 16, desiredSize);
        }
        return ExtractFromModuleIndex(std::wstring(winDir) + L"\\explorer.exe", 0, desiredSize);
    }

    if (low == L"mailto:" || low.rfind(L"mailto:", 0) == 0 || low.find(L"://") != std::wstring::npos) {
        wchar_t sysDir[MAX_PATH]{};
        GetSystemDirectoryW(sysDir, MAX_PATH);
        return ExtractFromModuleIndex(std::wstring(sysDir) + L"\\shell32.dll", 15, desiredSize);
    }

    if (low.size() >= 4 &&
        (low.compare(low.size() - 4, 4, L".exe") == 0 ||
         low.compare(low.size() - 4, 4, L".ico") == 0 ||
         low.compare(low.size() - 4, 4, L".dll") == 0)) {
        if (low.compare(low.size() - 4, 4, L".ico") == 0) {
            HICON hIc = static_cast<HICON>(LoadImageW(nullptr, path.c_str(), IMAGE_ICON,
                                                      desiredSize, desiredSize, LR_LOADFROMFILE));
            if (hIc) return hIc;
        }
        HICON hIc = ExtractFromModuleIndex(path, 0, desiredSize);
        if (hIc) return hIc;
    }

    if (low.size() >= 4 && low.rfind(L".lnk") == low.size() - 4) {
        HICON hLnkIc = LoadShortcutIcon(path, desiredSize, depth);
        if (hLnkIc) return hLnkIc;
    }

    if (low.rfind(L"\\\\wsl.localhost\\", 0) == 0 || low.rfind(L"\\\\wsl$\\", 0) == 0) {
        HICON hWslIc = ResolveWslIcon(path, desiredSize);
        if (hWslIc) return hWslIc;
    }

    SHFILEINFOW sfi{};
    UINT flags = SHGFI_ICON | ((desiredSize <= 16) ? SHGFI_SMALLICON : SHGFI_LARGEICON);
    if (SHGetFileInfoW(path.c_str(), 0, &sfi, sizeof(sfi), flags) && sfi.hIcon) {
        return sfi.hIcon;
    }

    return nullptr;
}

static void FreeLaunchItemIcons(LaunchItem& item) {
    if (item.hIcon32) { DestroyIcon(item.hIcon32); item.hIcon32 = nullptr; }
    if (item.hIcon16) { DestroyIcon(item.hIcon16); item.hIcon16 = nullptr; }
}

static void FreeSlotIcons(MainSlot& slot) {
    FreeLaunchItemIcons(slot.primary);
    for (auto& sub : slot.subItems) {
        FreeLaunchItemIcons(sub);
    }
}

static void PopulateItemIcons(LaunchItem& item) {
    FreeLaunchItemIcons(item);
    item.hIcon32 = LoadScaledIcon(item.path, 32);
    item.hIcon16 = LoadScaledIcon(item.path, 16);
}

static MainSlot* GetSlotPtr(AppState* app, int side, int index) {
    if (!app) return nullptr;
    auto& vec = (side == 0) ? app->leftSlots : app->rightSlots;
    if (index < 0 || index >= static_cast<int>(vec.size())) return nullptr;
    return &vec[static_cast<size_t>(index)];
}

static bool IsSubpanelOpen(const MainSlot& slot) {
    return slot.hwndSub != nullptr && IsWindowVisible(slot.hwndSub);
}

static MainSlot* FindSlotBySubHwnd(AppState* app, HWND hwndSub, int* outSide = nullptr, int* outIdx = nullptr) {
    if (!app || !hwndSub) return nullptr;
    for (size_t i = 0; i < app->leftSlots.size(); ++i) {
        if (app->leftSlots[i].hwndSub == hwndSub) {
            if (outSide) *outSide = 0;
            if (outIdx) *outIdx = static_cast<int>(i);
            return &app->leftSlots[i];
        }
    }
    for (size_t i = 0; i < app->rightSlots.size(); ++i) {
        if (app->rightSlots[i].hwndSub == hwndSub) {
            if (outSide) *outSide = 1;
            if (outIdx) *outIdx = static_cast<int>(i);
            return &app->rightSlots[i];
        }
    }
    return nullptr;
}

static void OpenOrUpdateSubpanel(AppState* app, int side, int slotIdx);
static void CloseSlotSubpanel(AppState* app, MainSlot* slot);
static void CloseAllSubpanels(AppState* app);
static void RepositionOpenSubpanels(AppState* app);
static void ComputeLayout(AppState* app);
static void EnablePanelDropTarget(AppState* app, HWND hwnd, bool isSubpanel);
static void DisablePanelDropTarget(HWND hwnd);

static void EnsurePrimaryAtSubZero(MainSlot* slot, bool moveToFront) {
    if (!slot || !slot->hasSubpanel || slot->primary.path.empty()) return;
    std::wstring primLow = ToLowerW(slot->primary.path);
    int foundIdx = -1;
    for (size_t i = 0; i < slot->subItems.size(); ++i) {
        if (ToLowerW(slot->subItems[i].path) == primLow) {
            foundIdx = static_cast<int>(i);
            break;
        }
    }
    if (foundIdx == -1) {
        LaunchItem topCopy{};
        topCopy.label = slot->primary.label;
        topCopy.path = slot->primary.path;
        PopulateItemIcons(topCopy);
        slot->subItems.insert(slot->subItems.begin(), topCopy);
    } else if (moveToFront && foundIdx > 0) {
        LaunchItem moved = slot->subItems[static_cast<size_t>(foundIdx)];
        slot->subItems.erase(slot->subItems.begin() + foundIdx);
        slot->subItems.insert(slot->subItems.begin(), moved);
    }
}

static std::wstring DeriveLabelFromPath(const std::wstring& path) {
    std::wstring clean = path;
    while (!clean.empty() && (clean.back() == L'\\' || clean.back() == L'/')) clean.pop_back();
    size_t slash = clean.find_last_of(L"\\/");
    std::wstring name = (slash == std::wstring::npos) ? clean : clean.substr(slash + 1);
    size_t dot = name.find_last_of(L'.');
    if (dot != std::wstring::npos && dot > 0) {
        std::wstring ext = ToLowerW(name.substr(dot));
        if (ext == L".exe" || ext == L".lnk" || ext == L".bat" || ext == L".cmd" || ext == L".sh" || ext == L".desktop") {
            name = name.substr(0, dot);
        }
    }
    static const std::vector<std::wstring> distroSuffixes = {
        L" (archlinux)", L" (ubuntu)", L" (debian)", L" (fedora)",
        L" (manjaro)", L" (opensuse)", L" (mint)", L" (alpine)"
    };
    for (const auto& suffix : distroSuffixes) {
        if (name.size() >= suffix.size() &&
            ToLowerW(name.substr(name.size() - suffix.size())) == ToLowerW(suffix)) {
            name = name.substr(0, name.size() - suffix.size());
            break;
        }
    }
    return name.empty() ? L"App" : name;
}

static std::wstring DeriveLabelForItem(const std::wstring& path) {
    std::wstring distro, linuxPath;
    if (ParseWslUncPath(path, distro, linuxPath)) {
        std::wstring low = ToLowerW(path);
        if (low.size() >= 8 && low.rfind(L".desktop") == low.size() - 8) {
            DesktopEntryInfo dei{};
            if (ParseWslDesktopFile(path, dei) && !dei.name.empty()) {
                return dei.name;
            }
        } else {
            size_t lastSlash = linuxPath.find_last_of(L'/');
            if (lastSlash != std::wstring::npos) {
                std::wstring binName = linuxPath.substr(lastSlash + 1);
                DesktopEntryInfo dei{};
                if (FindWslDesktopForBinary(GetWslUncRoot(path, distro), binName, dei) && !dei.name.empty()) {
                    return dei.name;
                }
            }
        }
    }
    return DeriveLabelFromPath(path);
}

static bool ParseWslUncPath(const std::wstring& path, std::wstring& distroOut, std::wstring& linuxPathOut) {
    std::wstring low = ToLowerW(path);
    size_t prefixLen = 0;
    if (low.rfind(L"\\\\wsl.localhost\\", 0) == 0) {
        prefixLen = wcslen(L"\\\\wsl.localhost\\");
    } else if (low.rfind(L"\\\\wsl$\\", 0) == 0) {
        prefixLen = wcslen(L"\\\\wsl$\\");
    } else {
        return false;
    }

    std::wstring rest = path.substr(prefixLen);
    size_t sep = rest.find_first_of(L"\\/");
    if (sep == std::wstring::npos) return false;

    distroOut = rest.substr(0, sep);
    linuxPathOut = L"/" + rest.substr(sep + 1);
    for (wchar_t& ch : linuxPathOut) {
        if (ch == L'\\') ch = L'/';
    }
    return !distroOut.empty();
}

static void TriggerActivityLed(AppState* app) {
    app->activityBusy = true;
    if (app->hwndMain) {
        InvalidateRect(app->hwndMain, &app->activityRect, FALSE);
        SetTimer(app->hwndMain, TIMER_ACTIVITY, 650, nullptr);
    }
}

static bool ParseWslDesktopFile(const std::wstring& desktopPath, DesktopEntryInfo& info) {
    std::string content;
    if (!ReadFileBytes(desktopPath, content)) return false;

    std::istringstream iss(content);
    std::string line;
    bool inDesktopEntry = true;
    bool seenGroup = false;
    while (std::getline(iss, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        std::string trim = TrimA(line);
        if (trim.empty() || trim[0] == '#' || trim[0] == ';') continue;
        if (trim.front() == '[' && trim.back() == ']') {
            seenGroup = true;
            inDesktopEntry = (ToLowerA(trim) == "[desktop entry]");
            continue;
        }
        if (seenGroup && !inDesktopEntry) continue;

        if (trim.rfind("Name=", 0) == 0 && info.name.empty()) {
            info.name = Utf8OrAnsiToWide(TrimA(trim.substr(5)));
        } else if (trim.rfind("Exec=", 0) == 0 && info.exec.empty()) {
            std::string ex = TrimA(trim.substr(5));
            static const std::vector<std::string> codes = {
                "%f", "%F", "%u", "%U", "%i", "%c", "%k", "@@", "%d", "%D", "%n", "%N", "%v", "%m"
            };
            for (const auto& code : codes) {
                size_t pos = 0;
                while ((pos = ex.find(code, pos)) != std::string::npos) {
                    ex.erase(pos, code.size());
                }
            }
            size_t pct = 0;
            while ((pct = ex.find("%%", pct)) != std::string::npos) {
                ex.replace(pct, 2, "%");
                ++pct;
            }
            info.exec = Utf8OrAnsiToWide(TrimA(ex));
        } else if (trim.rfind("Icon=", 0) == 0 && info.icon.empty()) {
            info.icon = Utf8OrAnsiToWide(TrimA(trim.substr(5)));
        } else if (trim.rfind("Terminal=", 0) == 0) {
            std::string val = ToLowerA(TrimA(trim.substr(9)));
            info.terminal = (val == "true" || val == "1");
        }
    }
    return !info.exec.empty() || !info.name.empty() || !info.icon.empty();
}

static std::wstring QuoteWinArg(const std::wstring& s) {
    std::wstring out = L"\"";
    unsigned backslashes = 0;
    for (wchar_t ch : s) {
        if (ch == L'\\') {
            ++backslashes;
        } else if (ch == L'"') {
            out.append(backslashes * 2 + 1, L'\\');
            out.push_back(L'"');
            backslashes = 0;
        } else {
            out.append(backslashes, L'\\');
            backslashes = 0;
            out.push_back(ch);
        }
    }
    out.append(backslashes * 2, L'\\');
    out.push_back(L'"');
    return out;
}

static std::wstring ShellSingleQuoteLinux(const std::wstring& s) {
    std::wstring out = L"'";
    for (wchar_t ch : s) {
        if (ch == L'\'') {
            out += L"'\\''";
        } else {
            out.push_back(ch);
        }
    }
    out.push_back(L'\'');
    return out;
}

static std::wstring FindWslgExePath() {
    wchar_t sysDir[MAX_PATH]{};
    GetSystemDirectoryW(sysDir, MAX_PATH);
    std::wstring sysWslg = std::wstring(sysDir) + L"\\wslg.exe";
    if (GetFileAttributesW(sysWslg.c_str()) != INVALID_FILE_ATTRIBUTES) {
        return sysWslg;
    }
    wchar_t progFiles[MAX_PATH]{};
    if (GetEnvironmentVariableW(L"ProgramFiles", progFiles, MAX_PATH) > 0) {
        std::wstring pfWslg = std::wstring(progFiles) + L"\\WSL\\wslg.exe";
        if (GetFileAttributesW(pfWslg.c_str()) != INVALID_FILE_ATTRIBUTES) {
            return pfWslg;
        }
    }
    wchar_t localApp[MAX_PATH]{};
    if (GetEnvironmentVariableW(L"LOCALAPPDATA", localApp, MAX_PATH) > 0) {
        std::wstring appWslg = std::wstring(localApp) + L"\\Microsoft\\WindowsApps\\wslg.exe";
        if (GetFileAttributesW(appWslg.c_str()) != INVALID_FILE_ATTRIBUTES) {
            return appWslg;
        }
    }
    return L"";
}

static void LaunchTarget(AppState* app, const LaunchItem& item) {
    if (item.path.empty()) return;
    TriggerActivityLed(app);

    std::wstring distro, linuxPath;
    if (ParseWslUncPath(item.path, distro, linuxPath)) {
        std::wstring cmdToRun;
        bool isTerminal = false;

        std::wstring lowPath = ToLowerW(item.path);
        if (lowPath.size() >= 8 && lowPath.rfind(L".desktop") == lowPath.size() - 8) {
            DesktopEntryInfo dei{};
            if (ParseWslDesktopFile(item.path, dei) && !dei.exec.empty()) {
                cmdToRun = dei.exec;
                isTerminal = dei.terminal;
            }
        }
        if (cmdToRun.empty()) {
            cmdToRun = ShellSingleQuoteLinux(linuxPath);
        }

        std::wstring wslgExe = isTerminal ? std::wstring() : FindWslgExePath();
        std::wstring exeName = wslgExe.empty() ? L"wsl.exe" : QuoteWinArg(wslgExe);
        std::wstring cmdLine = exeName + L" -d " + QuoteWinArg(distro) + L" --cd \"~\" -- /bin/sh -c " + QuoteWinArg(cmdToRun);

        STARTUPINFOW si{};
        si.cb = sizeof(si);
        si.dwFlags = STARTF_USESHOWWINDOW;
        si.wShowWindow = isTerminal ? SW_SHOWNORMAL : SW_HIDE;
        DWORD createFlags = (!isTerminal && wslgExe.empty()) ? CREATE_NO_WINDOW : 0;

        PROCESS_INFORMATION pi{};
        std::vector<wchar_t> modCmd(cmdLine.begin(), cmdLine.end());
        modCmd.push_back(L'\0');
        CreateProcessW(nullptr, modCmd.data(), nullptr, nullptr, FALSE, createFlags, nullptr, nullptr, &si, &pi);
        if (pi.hProcess) {
            CloseHandle(pi.hProcess);
            CloseHandle(pi.hThread);
        }
        return;
    }

    std::wstring low = ToLowerW(item.path);
    if (low.rfind(L"explorer.exe ", 0) == 0) {
        std::wstring args = item.path.substr(13);
        while (!args.empty() && args.front() == L' ') args.erase(args.begin());
        ShellExecuteW(app->hwndMain, L"open", L"explorer.exe",
                      args.empty() ? nullptr : args.c_str(), nullptr, SW_SHOWNORMAL);
        return;
    }

    std::wstring workDir;
    size_t slash = item.path.find_last_of(L"\\/");
    if (slash != std::wstring::npos) {
        if (low.size() < 4 || low.rfind(L".lnk") != low.size() - 4) {
            workDir = item.path.substr(0, slash);
        }
    }
    ShellExecuteW(app->hwndMain, nullptr, item.path.c_str(), nullptr,
                  workDir.empty() ? nullptr : workDir.c_str(), SW_SHOWNORMAL);
}

// ---------------------------------------------------------------------------
// INI Configuration Persistence (bbFrontPanel.ini)
// ---------------------------------------------------------------------------
static void LoadDefaultsIfEmpty(AppState* app) {
    app->leftSlots.clear();
    app->rightSlots.clear();

    app->leftSlots.resize(3);
    app->rightSlots.resize(5);

    app->leftSlots[0].primary.label = L"Files";
    app->leftSlots[0].primary.path = L"explorer.exe shell:MyComputerFolder";
    app->leftSlots[0].hasSubpanel = true;
    PopulateItemIcons(app->leftSlots[0].primary);

    app->leftSlots[1].primary.label = L"Editor";
    app->leftSlots[1].primary.path = L"C:\\Windows\\System32\\notepad.exe";
    app->leftSlots[1].hasSubpanel = true;
    PopulateItemIcons(app->leftSlots[1].primary);

    app->leftSlots[2].primary.label = L"Control";
    app->leftSlots[2].primary.path = L"C:\\Windows\\System32\\control.exe";
    PopulateItemIcons(app->leftSlots[2].primary);

    app->rightSlots[0].primary.label = L"Printers";
    app->rightSlots[0].primary.path = L"explorer.exe shell:PrintersFolder";
    PopulateItemIcons(app->rightSlots[0].primary);

    app->rightSlots[1].primary.label = L"Terminal";
    app->rightSlots[1].primary.path = L"C:\\Windows\\System32\\cmd.exe";
    PopulateItemIcons(app->rightSlots[1].primary);

    app->rightSlots[2].primary.label = L"Tasks";
    app->rightSlots[2].primary.path = L"C:\\Windows\\System32\\taskmgr.exe";
    PopulateItemIcons(app->rightSlots[2].primary);

    app->rightSlots[3].primary.label = L"Paint";
    app->rightSlots[3].primary.path = L"C:\\Windows\\System32\\mspaint.exe";
    PopulateItemIcons(app->rightSlots[3].primary);

    app->rightSlots[4].primary.label = L"Mail";
    app->rightSlots[4].primary.path = L"mailto:";
    PopulateItemIcons(app->rightSlots[4].primary);
}

static void SaveSlotIniSection(const wchar_t* ini, const wchar_t* sec, const MainSlot& slot) {
    wchar_t buf[64]{};
    WritePrivateProfileStringW(sec, nullptr, nullptr, ini);

    WritePrivateProfileStringW(sec, L"Label", slot.primary.label.c_str(), ini);
    WritePrivateProfileStringW(sec, L"Path", slot.primary.path.c_str(), ini);
    WritePrivateProfileStringW(sec, L"HasSubpanel", slot.hasSubpanel ? L"1" : L"0", ini);

    int count = static_cast<int>(slot.subItems.size());
    _snwprintf(buf, 64, L"%d", count);
    WritePrivateProfileStringW(sec, L"SubCount", buf, ini);

    for (int j = 0; j < count; ++j) {
        wchar_t kLabel[32]{}, kPath[32]{};
        _snwprintf(kLabel, 32, L"Sub%d_Label", j);
        _snwprintf(kPath, 32, L"Sub%d_Path", j);
        WritePrivateProfileStringW(sec, kLabel, slot.subItems[j].label.c_str(), ini);
        WritePrivateProfileStringW(sec, kPath, slot.subItems[j].path.c_str(), ini);
    }
}

static void LoadSlotIniSection(const wchar_t* ini, const wchar_t* sec, MainSlot& slot) {
    wchar_t strBuf[2048]{};
    GetPrivateProfileStringW(sec, L"Label", L"", strBuf, 2048, ini);
    slot.primary.label = strBuf;
    GetPrivateProfileStringW(sec, L"Path", L"", strBuf, 2048, ini);
    slot.primary.path = NormalizePath(strBuf);
    int defaultHasSub = slot.primary.path.empty() ? 0 : 1;
    slot.hasSubpanel = (GetPrivateProfileIntW(sec, L"HasSubpanel", defaultHasSub, ini) != 0);
    if (!slot.primary.path.empty()) {
        PopulateItemIcons(slot.primary);
    }

    int count = GetPrivateProfileIntW(sec, L"SubCount", 0, ini);
    slot.subItems.clear();
    for (int j = 0; j < count && j < 32; ++j) {
        wchar_t kLabel[32]{}, kPath[32]{};
        _snwprintf(kLabel, 32, L"Sub%d_Label", j);
        _snwprintf(kPath, 32, L"Sub%d_Path", j);

        LaunchItem sub{};
        GetPrivateProfileStringW(sec, kLabel, L"", strBuf, 2048, ini);
        sub.label = strBuf;
        GetPrivateProfileStringW(sec, kPath, L"", strBuf, 2048, ini);
        sub.path = NormalizePath(strBuf);
        if (!sub.path.empty()) {
            if (sub.label.empty()) sub.label = DeriveLabelFromPath(sub.path);
            PopulateItemIcons(sub);
            slot.subItems.push_back(sub);
        }
    }
    if (slot.hasSubpanel && !slot.primary.path.empty() && slot.subItems.empty()) {
        EnsurePrimaryAtSubZero(&slot, true);
    }
}

static void SaveConfigToPath(AppState* app, const wchar_t* ini) {
    wchar_t buf[64]{};

    _snwprintf(buf, 64, L"%d", app->posX);
    WritePrivateProfileStringW(L"Window", L"PosX", buf, ini);
    _snwprintf(buf, 64, L"%d", app->posY);
    WritePrivateProfileStringW(L"Window", L"PosY", buf, ini);
    WritePrivateProfileStringW(L"Window", L"AnchorBottomCenter", app->anchorBottomCenter ? L"1" : L"0", ini);
    WritePrivateProfileStringW(L"Window", L"UseCdeColors", app->useCdeColors ? L"1" : L"0", ini);
    _snwprintf(buf, 64, L"%d", app->activeWorkspace);
    WritePrivateProfileStringW(L"Window", L"ActiveWorkspace", buf, ini);
    _snwprintf(buf, 64, L"%d", static_cast<int>(app->leftSlots.size()));
    WritePrivateProfileStringW(L"Window", L"LeftCount", buf, ini);
    _snwprintf(buf, 64, L"%d", static_cast<int>(app->rightSlots.size()));
    WritePrivateProfileStringW(L"Window", L"RightCount", buf, ini);

    for (int i = 0; i < 4; ++i) {
        wchar_t key[32]{};
        _snwprintf(key, 32, L"WsName%d", i);
        WritePrivateProfileStringW(L"Window", key, app->customWsNames[i].c_str(), ini);
    }
    WritePrivateProfileStringW(L"Window", L"SwitchPos3_Label", app->switchPos3.label.c_str(), ini);
    WritePrivateProfileStringW(L"Window", L"SwitchPos3_Path", app->switchPos3.path.c_str(), ini);

    for (size_t s = 0; s < app->leftSlots.size(); ++s) {
        wchar_t sec[32]{};
        _snwprintf(sec, 32, L"LeftSlot%d", static_cast<int>(s));
        SaveSlotIniSection(ini, sec, app->leftSlots[s]);
    }
    for (int s = static_cast<int>(app->leftSlots.size()); s < MAX_SLOTS_PER_SIDE; ++s) {
        wchar_t sec[32]{};
        _snwprintf(sec, 32, L"LeftSlot%d", s);
        WritePrivateProfileStringW(sec, nullptr, nullptr, ini);
    }
    for (size_t s = 0; s < app->rightSlots.size(); ++s) {
        wchar_t sec[32]{};
        _snwprintf(sec, 32, L"RightSlot%d", static_cast<int>(s));
        SaveSlotIniSection(ini, sec, app->rightSlots[s]);
    }
    for (int s = static_cast<int>(app->rightSlots.size()); s < MAX_SLOTS_PER_SIDE; ++s) {
        wchar_t sec[32]{};
        _snwprintf(sec, 32, L"RightSlot%d", s);
        WritePrivateProfileStringW(sec, nullptr, nullptr, ini);
    }
}

static void SaveConfig(AppState* app) {
    SaveConfigToPath(app, app->iniPath.c_str());
}

static bool LoadConfigFromPath(AppState* app, const wchar_t* ini) {
    DWORD attrs = GetFileAttributesW(ini);
    if (attrs == INVALID_FILE_ATTRIBUTES) return false;

    for (auto& s : app->leftSlots) {
        if (s.hwndSub) {
            DisablePanelDropTarget(s.hwndSub);
            DestroyWindow(s.hwndSub);
            s.hwndSub = nullptr;
        }
        FreeSlotIcons(s);
    }
    for (auto& s : app->rightSlots) {
        if (s.hwndSub) {
            DisablePanelDropTarget(s.hwndSub);
            DestroyWindow(s.hwndSub);
            s.hwndSub = nullptr;
        }
        FreeSlotIcons(s);
    }
    app->leftSlots.clear();
    app->rightSlots.clear();
    FreeLaunchItemIcons(app->switchPos3);
    app->switchPos3.label.clear();
    app->switchPos3.path.clear();

    app->posX = GetPrivateProfileIntW(L"Window", L"PosX", -1, ini);
    app->posY = GetPrivateProfileIntW(L"Window", L"PosY", -1, ini);
    int defAnchor = (app->posX < 0 || app->posY < 0) ? 1 : 0;
    app->anchorBottomCenter = (GetPrivateProfileIntW(L"Window", L"AnchorBottomCenter", defAnchor, ini) != 0);
    app->useCdeColors = (GetPrivateProfileIntW(L"Window", L"UseCdeColors", 1, ini) != 0);
    app->activeWorkspace = std::max(0, std::min(3, static_cast<int>(
        GetPrivateProfileIntW(L"Window", L"ActiveWorkspace", 0, ini))));

    wchar_t wsBuf[128]{};
    static const wchar_t* defWs[4] = { L"One", L"Two", L"Three", L"Four" };
    for (int i = 0; i < 4; ++i) {
        wchar_t key[32]{};
        _snwprintf(key, 32, L"WsName%d", i);
        GetPrivateProfileStringW(L"Window", key, defWs[i], wsBuf, 128, ini);
        app->customWsNames[i] = (wsBuf[0] != L'\0') ? wsBuf : defWs[i];
        app->wsNames[i] = app->customWsNames[i];
    }

    wchar_t spBuf[2048]{};
    GetPrivateProfileStringW(L"Window", L"SwitchPos3_Label", L"", spBuf, 2048, ini);
    app->switchPos3.label = spBuf;
    GetPrivateProfileStringW(L"Window", L"SwitchPos3_Path", L"", spBuf, 2048, ini);
    app->switchPos3.path = spBuf;
    if (!app->switchPos3.path.empty()) {
        if (app->switchPos3.label.empty()) app->switchPos3.label = DeriveLabelFromPath(app->switchPos3.path);
        PopulateItemIcons(app->switchPos3);
    }

    int leftCount = GetPrivateProfileIntW(L"Window", L"LeftCount", -1, ini);
    int rightCount = GetPrivateProfileIntW(L"Window", L"RightCount", -1, ini);

    if (leftCount >= 0 && rightCount >= 0) {
        leftCount = std::min(MAX_SLOTS_PER_SIDE, leftCount);
        rightCount = std::min(MAX_SLOTS_PER_SIDE, rightCount);
        app->leftSlots.resize(static_cast<size_t>(leftCount));
        app->rightSlots.resize(static_cast<size_t>(rightCount));
        for (int s = 0; s < leftCount; ++s) {
            wchar_t sec[32]{};
            _snwprintf(sec, 32, L"LeftSlot%d", s);
            LoadSlotIniSection(ini, sec, app->leftSlots[static_cast<size_t>(s)]);
        }
        for (int s = 0; s < rightCount; ++s) {
            wchar_t sec[32]{};
            _snwprintf(sec, 32, L"RightSlot%d", s);
            LoadSlotIniSection(ini, sec, app->rightSlots[static_cast<size_t>(s)]);
        }
    } else {
        // Backward compatibility with legacy Slot0..Slot7 INI files
        app->leftSlots.resize(3);
        app->rightSlots.resize(5);
        for (int s = 0; s < 3; ++s) {
            wchar_t sec[32]{};
            _snwprintf(sec, 32, L"Slot%d", s);
            LoadSlotIniSection(ini, sec, app->leftSlots[static_cast<size_t>(s)]);
        }
        for (int s = 0; s < 5; ++s) {
            wchar_t sec[32]{};
            _snwprintf(sec, 32, L"Slot%d", s + 3);
            LoadSlotIniSection(ini, sec, app->rightSlots[static_cast<size_t>(s)]);
        }
        for (auto& s : app->leftSlots) {
            if (s.primary.label == L"Files" && ToLowerW(s.primary.path).find(L"explorer.exe") != std::wstring::npos) {
                FreeLaunchItemIcons(s.primary);
                s.primary.label.clear();
                s.primary.path.clear();
            }
        }
    }
    return true;
}

static void LoadConfig(AppState* app) {
    if (!LoadConfigFromPath(app, app->iniPath.c_str())) {
        LoadDefaultsIfEmpty(app);
        SaveConfig(app);
    }
}

// ---------------------------------------------------------------------------
// bbLean Integration & Native Windows Virtual Desktops
// ---------------------------------------------------------------------------
static bool QueryWindowsCurrentVirtualDesktop(int& indexOut, int& totalOut) {
    std::vector<BYTE> ids, cur;
    if (!ReadRegBinary(HKEY_CURRENT_USER,
        L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\VirtualDesktops",
        L"VirtualDesktopIDs", ids)) {
        return false;
    }
    if (!ReadRegBinary(HKEY_CURRENT_USER,
        L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\VirtualDesktops",
        L"CurrentVirtualDesktop", cur)) {
        return false;
    }
    if (cur.size() != 16 || ids.size() < 16 || (ids.size() % 16) != 0) return false;

    int count = static_cast<int>(ids.size() / 16);
    totalOut = count;
    for (int i = 0; i < count; ++i) {
        if (std::memcmp(ids.data() + i * 16, cur.data(), 16) == 0) {
            indexOut = i;
            return true;
        }
    }
    return false;
}

static void SimulateWinCtrlArrow(bool rightArrow, int steps) {
    for (int i = 0; i < steps; ++i) {
        INPUT inputs[6]{};
        WORD vkArrow = rightArrow ? VK_RIGHT : VK_LEFT;

        inputs[0].type = INPUT_KEYBOARD; inputs[0].ki.wVk = VK_LWIN;
        inputs[1].type = INPUT_KEYBOARD; inputs[1].ki.wVk = VK_LCONTROL;
        inputs[2].type = INPUT_KEYBOARD; inputs[2].ki.wVk = vkArrow;

        inputs[3].type = INPUT_KEYBOARD; inputs[3].ki.wVk = vkArrow;     inputs[3].ki.dwFlags = KEYEVENTF_KEYUP;
        inputs[4].type = INPUT_KEYBOARD; inputs[4].ki.wVk = VK_LCONTROL; inputs[4].ki.dwFlags = KEYEVENTF_KEYUP;
        inputs[5].type = INPUT_KEYBOARD; inputs[5].ki.wVk = VK_LWIN;     inputs[5].ki.dwFlags = KEYEVENTF_KEYUP;

        SendInput(6, inputs, sizeof(INPUT));
        Sleep(25);
    }
}

static void SwitchWorkspace(AppState* app, int targetIdx) {
    if (targetIdx < 0 || targetIdx > 3) return;
    TriggerActivityLed(app);

    if (app->hBB && IsWindow(app->hBB)) {
        DWORD_PTR msgRes = 0;
        LRESULT ok = SendMessageTimeoutW(
            app->hBB, BB_WORKSPACE, BBWS_SWITCHTODESK,
            static_cast<LPARAM>(targetIdx),
            SMTO_ABORTIFHUNG | SMTO_NORMAL, 250, &msgRes);
        if (!ok) {
            SendMessageTimeoutW(
                app->hBB, BB_SWITCHTON, 0,
                static_cast<LPARAM>(targetIdx),
                SMTO_ABORTIFHUNG | SMTO_NORMAL, 250, &msgRes);
        }

        char broamCmd[64]{};
        std::snprintf(broamCmd, sizeof(broamCmd), "@BBCore.SwitchToWorkspace %d", targetIdx + 1);
        SendBBBroam(app->hBB, app->hwndMain, broamCmd);

        app->activeWorkspace = targetIdx;
    } else {
        int realCur = app->activeWorkspace;
        int totalWinDesks = 4;
        if (QueryWindowsCurrentVirtualDesktop(realCur, totalWinDesks)) {
            app->activeWorkspace = std::min(3, realCur);
        }
        int delta = targetIdx - realCur;
        if (delta > 0) SimulateWinCtrlArrow(true, delta);
        else if (delta < 0) SimulateWinCtrlArrow(false, -delta);
        app->activeWorkspace = targetIdx;
    }

    SaveConfig(app);
    if (app->hwndMain) InvalidateRect(app->hwndMain, &app->switchRect, FALSE);
}

static void EnsureBBLeanStickyEntry(AppState* app) {
    if (!app || !app->hBB || !IsWindow(app->hBB) || app->stickyCheckedForBB) return;
    app->stickyCheckedForBB = true;

    std::wstring bbDir, rcPath;
    if (!GetBBLeanRcPath(app->hBB, bbDir, rcPath)) return;

    std::wstring stickyPath = bbDir + L"\\StickyWindows.ini";
    std::string content;
    ReadFileBytes(stickyPath, content);

    bool hasEntry = false;
    std::istringstream iss(content);
    std::string line;
    while (std::getline(iss, line)) {
        std::string clean = ToLowerA(TrimA(line));
        if (clean.empty() || clean[0] == '!' || clean[0] == '#' || clean[0] == ';') continue;
        if (clean == "bbfrontpanel.exe" || clean == "bbfrontpanelclass" || clean == "bbfrontpanel") {
            hasEntry = true;
            break;
        }
    }

    if (!hasEntry) {
        std::string nl = (content.find("\r\n") != std::string::npos || content.empty()) ? "\r\n" : "\n";
        std::string updated = content;
        if (!updated.empty() && updated.back() != '\n') {
            updated += nl;
        }
        updated += "bbFrontPanel.exe" + nl;
        if (WriteFileBytes(stickyPath, updated)) {
            SendBBBroam(app->hBB, app->hwndMain, "@BBCore.Reconfigure");
        }
    }
}

static void SyncBBLeanConnection(AppState* app) {
    HWND found = FindWindowW(L"BlackboxClass", nullptr);
    if (found && IsWindow(found)) {
        if (!app->bbRegistered || app->hBB != found) {
            app->hBB = found;
            app->bbRegistered = true;
            app->stickyCheckedForBB = false;
            RegisterBBMessages(app, true);
            EnsureBBLeanStickyEntry(app);
            if (app->hwndMain) {
                PostMessageW(app->hBB, BB_WORKSPACE, BBWS_MAKESTICKY, reinterpret_cast<LPARAM>(app->hwndMain));
            }
            RefreshTheme(app);
        } else {
            bool rcChanged = false;
            if (!app->bbRcPath.empty()) {
                WIN32_FILE_ATTRIBUTE_DATA fad{};
                if (GetFileAttributesExW(app->bbRcPath.c_str(), GetFileExInfoStandard, &fad)) {
                    if (!app->hasBbRcTime || CompareFileTime(&fad.ftLastWriteTime, &app->bbRcLastWrite) != 0) {
                        rcChanged = true;
                    }
                }
            }
            if (!rcChanged && !app->bbStylePath.empty()) {
                WIN32_FILE_ATTRIBUTE_DATA sfad{};
                if (GetFileAttributesExW(app->bbStylePath.c_str(), GetFileExInfoStandard, &sfad)) {
                    if (!app->hasBbStyleTime || CompareFileTime(&sfad.ftLastWriteTime, &app->bbStyleLastWrite) != 0) {
                        rcChanged = true;
                    }
                }
            }
            if (rcChanged) {
                RefreshTheme(app);
            } else {
                SyncBBLeanWorkspaceNamesFromRc(app, false);
            }
        }
    } else {
        if (app->bbRegistered) {
            app->hBB = nullptr;
            app->bbRegistered = false;
            app->stickyCheckedForBB = false;
            app->bbRcPath.clear();
            app->hasBbRcTime = false;
            app->bbStylePath.clear();
            app->hasBbStyleTime = false;
            RefreshTheme(app);
        } else {
            // Sync active Windows Virtual Desktop indicator when running standalone
            int realCur = 0, total = 0;
            if (QueryWindowsCurrentVirtualDesktop(realCur, total)) {
                int clamped = realCur % 4;
                if (clamped != app->activeWorkspace) {
                    app->activeWorkspace = clamped;
                    if (app->hwndMain) InvalidateRect(app->hwndMain, &app->switchRect, FALSE);
                }
            }
        }
    }
}

static bool ReadRemoteBBStringNode(HANDLE hProc, uint64_t remotePtr, uint64_t& nextPtrOut, std::string& strOut) {
    if (!hProc || remotePtr == 0) return false;
    SIZE_T br = 0;
    if (!ReadProcessMemory(hProc, reinterpret_cast<LPCVOID>(remotePtr), &nextPtrOut, sizeof(nextPtrOut), &br) ||
        br < sizeof(nextPtrOut)) {
        return false;
    }
    uint64_t strAddr = remotePtr + offsetof(BBStringNode64, str);
    size_t maxChunk = static_cast<size_t>(4096 - (strAddr & 0xFFFULL));
    size_t toRead = std::min<size_t>(63, std::max<size_t>(1, maxChunk));
    char buf[64]{};
    if (!ReadProcessMemory(hProc, reinterpret_cast<LPCVOID>(strAddr), buf, toRead, &br) || br == 0) {
        return false;
    }
    buf[std::min<size_t>(63, br)] = '\0';
    strOut = buf;
    return true;
}

static void HandleBBDesktopInfo(AppState* app, LPARAM lParam) {
    if (lParam >= 0 && lParam < 16) {
        app->activeWorkspace = static_cast<int>(lParam) % 4;
        SyncBBLeanWorkspaceNamesFromRc(app, false);
        if (app->hwndMain) InvalidateRect(app->hwndMain, &app->switchRect, FALSE);
        return;
    }
    if (!app->hBB || !IsWindow(app->hBB) || lParam == 0) return;

    DWORD pid = 0;
    GetWindowThreadProcessId(app->hBB, &pid);
    if (!pid) return;

    HANDLE hProc = OpenProcess(PROCESS_VM_READ, FALSE, pid);
    if (!hProc) return;

    BBDesktopInfo64 info{};
    SIZE_T bytesRead = 0;
    if (ReadProcessMemory(hProc, reinterpret_cast<LPCVOID>(lParam), &info, sizeof(info), &bytesRead) &&
        bytesRead >= offsetof(BBDesktopInfo64, deskNamesPtr)) {
        if (info.isCurrent != 0 && info.number >= 0) {
            app->activeWorkspace = info.number % 4;
            if (info.name[0] != '\0' && app->activeWorkspace < 4) {
                app->wsNames[app->activeWorkspace] = Utf8OrAnsiToWide(info.name);
            }
            bool gotList = false;
            if (bytesRead >= sizeof(BBDesktopInfo64) && info.deskNamesPtr != 0) {
                uint64_t nodePtr = info.deskNamesPtr;
                for (int i = 0; i < 4 && nodePtr != 0; ++i) {
                    uint64_t nextPtr = 0;
                    std::string nodeStr;
                    if (!ReadRemoteBBStringNode(hProc, nodePtr, nextPtr, nodeStr)) break;
                    if (!nodeStr.empty()) {
                        app->wsNames[i] = Utf8OrAnsiToWide(nodeStr);
                        gotList = true;
                    }
                    nodePtr = nextPtr;
                }
            }
            if (!gotList) {
                SyncBBLeanWorkspaceNamesFromRc(app, false);
            }
            if (app->hwndMain) InvalidateRect(app->hwndMain, &app->switchRect, FALSE);
        }
    }
    CloseHandle(hProc);
}

// ---------------------------------------------------------------------------
// Layout Computation
// ---------------------------------------------------------------------------
static void ClearTipTools(HWND hwndTip) {
    if (!hwndTip) return;
    for (;;) {
        LRESULT cnt = SendMessageW(hwndTip, TTM_GETTOOLCOUNT, 0, 0);
        if (cnt <= 0) break;
        wchar_t textBuf[128]{};
        TOOLINFOW ti{};
        ti.cbSize = sizeof(ti);
        ti.lpszText = textBuf;
        if (!SendMessageW(hwndTip, TTM_ENUMTOOLSW, 0, reinterpret_cast<LPARAM>(&ti))) break;
        SendMessageW(hwndTip, TTM_DELTOOLW, 0, reinterpret_cast<LPARAM>(&ti));
    }
}

static void AddTipTool(HWND hwndTip, HWND hwndMain, UINT_PTR id, const RECT& rc) {
    if (!hwndTip || !hwndMain || IsRectEmpty(&rc)) return;
    TOOLINFOW ti{};
    ti.cbSize = sizeof(ti);
    ti.uFlags = TTF_SUBCLASS;
    ti.hwnd = hwndMain;
    ti.uId = id;
    ti.rect = rc;
    ti.lpszText = LPSTR_TEXTCALLBACKW;
    SendMessageW(hwndTip, TTM_ADDTOOLW, 0, reinterpret_cast<LPARAM>(&ti));
}

static void SyncPanelTooltips(AppState* app) {
    if (!app || !app->hwndTip || !app->hwndMain) return;
    ClearTipTools(app->hwndTip);

    UINT_PTR id = 1;
    AddTipTool(app->hwndTip, app->hwndMain, id++, app->winMenuBtnRect);
    AddTipTool(app->hwndTip, app->hwndMain, id++, app->minBtnRect);
    AddTipTool(app->hwndTip, app->hwndMain, id++, app->clockRect);
    AddTipTool(app->hwndTip, app->hwndMain, id++, app->calendarRect);
    AddTipTool(app->hwndTip, app->hwndMain, id++, app->lockRect);
    AddTipTool(app->hwndTip, app->hwndMain, id++, app->switchBlankRect);
    AddTipTool(app->hwndTip, app->hwndMain, id++, app->exitRect);
    for (int i = 0; i < 4; ++i) {
        AddTipTool(app->hwndTip, app->hwndMain, id++, app->wsRects[i]);
    }
    for (const auto& s : app->leftSlots) {
        AddTipTool(app->hwndTip, app->hwndMain, id++, s.iconRect);
        if (s.hasSubpanel) {
            AddTipTool(app->hwndTip, app->hwndMain, id++, s.arrowRect);
        }
    }
    for (const auto& s : app->rightSlots) {
        AddTipTool(app->hwndTip, app->hwndMain, id++, s.iconRect);
        if (s.hasSubpanel) {
            AddTipTool(app->hwndTip, app->hwndMain, id++, s.arrowRect);
        }
    }
}

static void ComputeLayout(AppState* app) {
    const int topY = 4;
    const int widgetH = PANEL_HEIGHT - 8; // 56px
    const int arrowH = 11;
    const int trayTop = topY + arrowH + 1;    // 16
    const int trayBottom = topY + widgetH + 1; // 61

    app->winMenuBtnRect = { 2, 4, HANDLE_WIDTH - 2, 4 + (HANDLE_WIDTH - 4) };

    int x = HANDLE_WIDTH + 3;
    int leftTrayStart = x - 1;

    app->clockHeaderRect = { x, topY, x + 46, topY + arrowH };
    app->clockRect       = { x, trayTop + 2, x + 46, trayBottom - 2 };
    x += 46 + SLOT_GAP;

    app->calHeaderRect   = { x, topY, x + 40, topY + arrowH };
    app->calendarRect    = { x, trayTop + 2, x + 40, trayBottom - 2 };
    x += 40 + SLOT_GAP;

    for (auto& slot : app->leftSlots) {
        slot.arrowRect = { x, topY, x + SLOT_WIDTH, topY + arrowH };
        slot.iconRect  = { x, trayTop + 2, x + SLOT_WIDTH, trayBottom - 2 };
        x += SLOT_WIDTH + SLOT_GAP;
    }
    int leftTrayEnd = x - SLOT_GAP + 1;
    app->leftTrayRect = { leftTrayStart, trayTop, leftTrayEnd, trayBottom };

    x += 2;

    const int switchW = 184;
    app->switchRect = { x, topY, x + switchW, topY + widgetH };
    {
        int sx = x + 5;
        int sy = topY + 4;
        // Position 1 (top-left): Lock; Position 3 (bottom-left): Blank / customizable (fpswitcon)
        app->lockRect        = { sx, sy, sx + 22, sy + 22 };
        app->switchBlankRect = { sx, sy + 26, sx + 22, sy + 48 };

        int wx = sx + 27;
        int wsW = 58;
        int wsH = 22;
        app->wsRects[0] = { wx, sy, wx + wsW, sy + wsH };
        app->wsRects[1] = { wx + wsW + 4, sy, wx + wsW * 2 + 4, sy + wsH };
        app->wsRects[2] = { wx, sy + wsH + 4, wx + wsW, sy + wsH * 2 + 4 };
        app->wsRects[3] = { wx + wsW + 4, sy + wsH + 4, wx + wsW * 2 + 4, sy + wsH * 2 + 4 };

        // Position 2 (top-right): Busy/Activity LED; Position 4 (bottom-right): Exit icon (22x22)
        int ex = wx + wsW * 2 + 9;
        app->activityRect = { ex, sy, ex + 22, sy + 22 };
        app->exitRect     = { ex, sy + 26, ex + 22, sy + 48 };
    }
    x += switchW + 4;

    int rightTrayStart = x - 1;
    for (auto& slot : app->rightSlots) {
        slot.arrowRect = { x, topY, x + SLOT_WIDTH, topY + arrowH };
        slot.iconRect  = { x, trayTop + 2, x + SLOT_WIDTH, trayBottom - 2 };
        x += SLOT_WIDTH + SLOT_GAP;
    }
    int rightTrayEnd = app->rightSlots.empty() ? rightTrayStart : (x - SLOT_GAP + 1);
    app->rightTrayRect = { rightTrayStart, trayTop, rightTrayEnd, trayBottom };

    app->panelWidth = (app->rightSlots.empty() ? x : (x - SLOT_GAP + 3)) + HANDLE_WIDTH;
    app->minBtnRect = {
        app->panelWidth - HANDLE_WIDTH + 2, 4,
        app->panelWidth - 2, 4 + (HANDLE_WIDTH - 4)
    };
    SyncPanelTooltips(app);
}

static void GetBottomCenterPosition(HWND hwndRef, int panelWidth, int& outX, int& outY) {
    RECT work{};
    HMONITOR mon = hwndRef ? MonitorFromWindow(hwndRef, MONITOR_DEFAULTTONEAREST) : nullptr;
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    if (mon && GetMonitorInfoW(mon, &mi)) {
        work = mi.rcWork;
    } else {
        SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    }
    outX = work.left + ((work.right - work.left) - panelWidth) / 2;
    outY = work.bottom - PANEL_HEIGHT;
}

static void RelayoutAndResizePanel(AppState* app) {
    ComputeLayout(app);
    if (!app->hwndMain) return;

    if (app->anchorBottomCenter) {
        GetBottomCenterPosition(app->hwndMain, app->panelWidth, app->posX, app->posY);
    } else {
        int vLeft = GetSystemMetrics(SM_XVIRTUALSCREEN);
        int vW = GetSystemMetrics(SM_CXVIRTUALSCREEN);
        if (vW >= app->panelWidth && app->posX + app->panelWidth > vLeft + vW) {
            app->posX = vLeft + vW - app->panelWidth;
        }
        if (app->posX < vLeft) app->posX = vLeft;
    }

    SetWindowPos(app->hwndMain, nullptr, app->posX, app->posY,
                 app->panelWidth, PANEL_HEIGHT, SWP_NOZORDER | SWP_NOACTIVATE);
    InvalidateRect(app->hwndMain, nullptr, FALSE);
    RepositionOpenSubpanels(app);
}

// ---------------------------------------------------------------------------
// GDI Painting (styled dynamically by bbLean or Windows native theme)
// ---------------------------------------------------------------------------
static void DrawTriangle(HDC hdc, int cx, int cy, bool up, COLORREF fill) {
    POINT pts[3];
    if (up) {
        pts[0] = { cx, cy - 3 };
        pts[1] = { cx - 5, cy + 2 };
        pts[2] = { cx + 5, cy + 2 };
    } else {
        pts[0] = { cx - 5, cy - 2 };
        pts[1] = { cx + 5, cy - 2 };
        pts[2] = { cx, cy + 3 };
    }
    COLORREF bodyCol = fill;
    COLORREF hiCol = MixColor(fill, RGB(255, 255, 255), 0.42);
    COLORREF shCol = MixColor(fill, RGB(0, 0, 0), 0.45);

    HBRUSH br = CreateSolidBrush(bodyCol);
    HPEN nullPen = CreatePen(PS_NULL, 0, 0);
    HGDIOBJ oldBr = SelectObject(hdc, br);
    HGDIOBJ oldPen = SelectObject(hdc, nullPen);
    Polygon(hdc, pts, 3);

    HPEN pHi = CreatePen(PS_SOLID, 1, up ? hiCol : shCol);
    HPEN pSh = CreatePen(PS_SOLID, 1, up ? shCol : hiCol);
    if (up) {
        SelectObject(hdc, pHi);
        MoveToEx(hdc, pts[1].x, pts[1].y, nullptr);
        LineTo(hdc, pts[0].x, pts[0].y);
        SelectObject(hdc, pSh);
        LineTo(hdc, pts[2].x, pts[2].y);
        LineTo(hdc, pts[1].x, pts[1].y);
    } else {
        SelectObject(hdc, pSh);
        MoveToEx(hdc, pts[0].x, pts[0].y, nullptr);
        LineTo(hdc, pts[1].x, pts[1].y);
        SelectObject(hdc, pHi);
        LineTo(hdc, pts[2].x, pts[2].y);
        SelectObject(hdc, pSh);
        LineTo(hdc, pts[0].x, pts[0].y);
    }

    SelectObject(hdc, oldPen);
    SelectObject(hdc, oldBr);
    DeleteObject(pHi);
    DeleteObject(pSh);
    DeleteObject(nullPen);
    DeleteObject(br);
}

static void DrawHandle(HDC hdc, AppState* app, const RECT& rc, bool isLeft) {
    const ThemePalette& th = app->theme;
    DrawStyledSurface(hdc, rc, th.panel, th.borderColor, false, true, th.is070);

    const RECT& btnRc = isLeft ? app->winMenuBtnRect : app->minBtnRect;
    HitZone btnZone = isLeft ? HitZone::WinMenuBtn : HitZone::MinimizeBtn;
    bool btnPressed = (app->pressedTarget.zone == btnZone);
    DrawStyledSurface(hdc, btnRc, btnPressed ? th.buttonPressed : th.button,
                      th.borderColor, btnPressed, true, th.is070);

    COLORREF glyphCol = th.usingBBLean ? th.buttonPicColor : th.panelText;
    if (isLeft) {
        int midY = (btnRc.top + btnRc.bottom) / 2;
        RECT bar = { btnRc.left + 2, midY - 1, btnRc.right - 2, midY + 1 };
        FillSolidRect(hdc, bar, glyphCol);
    } else {
        int cx = (btnRc.left + btnRc.right) / 2;
        int cy = (btnRc.top + btnRc.bottom) / 2;
        RECT dot = { cx - 1, cy - 1, cx + 2, cy + 2 };
        FillSolidRect(hdc, dot, glyphCol);
    }

    // Authentic CDE embossed handle ribs derived from current panel color
    COLORREF panelMid = MixColor(th.panel.color, th.panel.colorTo, 0.5);
    COLORREF ribDark = MixColor(panelMid, RGB(0, 0, 0), 0.36);
    COLORREF ribLight = MixColor(panelMid, RGB(255, 255, 255), 0.32);
    HPEN pDark = CreatePen(PS_SOLID, 1, ribDark);
    HPEN pLight = CreatePen(PS_SOLID, 1, ribLight);
    HGDIOBJ oldPen = SelectObject(hdc, pDark);
    int startY = btnRc.bottom + 4;
    for (int y = startY; y < rc.bottom - 5; y += 3) {
        SelectObject(hdc, pDark);
        MoveToEx(hdc, rc.left + 2, y, nullptr);
        LineTo(hdc, rc.right - 2, y);
        SelectObject(hdc, pLight);
        MoveToEx(hdc, rc.left + 2, y + 1, nullptr);
        LineTo(hdc, rc.right - 2, y + 1);
    }
    SelectObject(hdc, oldPen);
    DeleteObject(pDark);
    DeleteObject(pLight);
}

static void DrawTopTabCell(HDC hdc, const RECT& rc, const ThemePalette& th,
                           bool hasArrow, bool arrowOpen, bool arrowPressed, bool arrowHover) {
    SurfaceStyle tabSt = (th.usingBBLean && hasArrow && !th.button.parentRelative) ? th.button : th.panel;
    if (arrowPressed && hasArrow) {
        tabSt = th.buttonPressed;
    } else if (arrowHover && hasArrow) {
        if (tabSt.parentRelative) {
            tabSt.parentRelative = false;
        }
        tabSt.color = MixColor(tabSt.color, RGB(255, 255, 255), 0.14);
        tabSt.colorTo = MixColor(tabSt.colorTo, RGB(255, 255, 255), 0.14);
    }
    DrawStyledSurface(hdc, rc, tabSt, th.borderColor, hasArrow && arrowPressed, true, th.is070);

    if (hasArrow) {
        int acx = (rc.left + rc.right) / 2;
        int acy = (rc.top + rc.bottom) / 2;
        DrawTriangle(hdc, acx, acy, !arrowOpen, th.buttonPicColor);
    }
}

static void DrawClockWidget(HDC hdc, AppState* app) {
    const ThemePalette& th = app->theme;
    const RECT& rc = app->clockRect;

    if (th.usingBBLean && !th.clockSurf.parentRelative) {
        DrawStyledSurface(hdc, rc, th.clockSurf, th.borderColor, false, !th.clockSurf.flat, th.is070);
    }

    SYSTEMTIME st{};
    GetLocalTime(&st);

    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;
    int cx = (rc.left + rc.right) / 2;
    int cy = (rc.top + rc.bottom) / 2;
    int r = std::max(12, std::min(w, h) / 2 - 2);

    HBRUSH dialBr = CreateSolidBrush(th.clockFaceBg);
    HPEN dialOuter = CreatePen(PS_SOLID, 1, MixColor(th.clockFaceBg, RGB(0, 0, 0), 0.42));
    HGDIOBJ oldBr = SelectObject(hdc, dialBr);
    HGDIOBJ oldPen = SelectObject(hdc, dialOuter);
    Ellipse(hdc, cx - r, cy - r, cx + r + 1, cy + r + 1);
    SelectObject(hdc, oldBr);
    SelectObject(hdc, oldPen);
    DeleteObject(dialBr);
    DeleteObject(dialOuter);

    HPEN tickPen = CreatePen(PS_SOLID, 1, MixColor(th.clockHands, th.clockFaceBg, 0.25));
    oldPen = SelectObject(hdc, tickPen);
    for (int i = 0; i < 12; ++i) {
        double ang = (i * 30.0 - 90.0) * 3.1415926535 / 180.0;
        int tickLen = ((i % 3) == 0) ? 4 : 2;
        int x1 = cx + static_cast<int>(std::lround((r - tickLen) * std::cos(ang)));
        int y1 = cy + static_cast<int>(std::lround((r - tickLen) * std::sin(ang)));
        int x2 = cx + static_cast<int>(std::lround((r - 1) * std::cos(ang)));
        int y2 = cy + static_cast<int>(std::lround((r - 1) * std::sin(ang)));
        MoveToEx(hdc, x1, y1, nullptr);
        LineTo(hdc, x2, y2);
    }
    SelectObject(hdc, oldPen);
    DeleteObject(tickPen);

    double hAng = (((st.wHour % 12) + st.wMinute / 60.0) * 30.0 - 90.0) * 3.1415926535 / 180.0;
    HPEN hPen = CreatePen(PS_SOLID, 2, th.clockHands);
    oldPen = SelectObject(hdc, hPen);
    MoveToEx(hdc, cx, cy, nullptr);
    LineTo(hdc, cx + static_cast<int>(std::lround((r * 0.54) * std::cos(hAng))),
                cy + static_cast<int>(std::lround((r * 0.54) * std::sin(hAng))));
    SelectObject(hdc, oldPen);
    DeleteObject(hPen);

    double mAng = ((st.wMinute + st.wSecond / 60.0) * 6.0 - 90.0) * 3.1415926535 / 180.0;
    HPEN mPen = CreatePen(PS_SOLID, 2, th.clockHands);
    oldPen = SelectObject(hdc, mPen);
    MoveToEx(hdc, cx, cy, nullptr);
    LineTo(hdc, cx + static_cast<int>(std::lround((r * 0.78) * std::cos(mAng))),
                cy + static_cast<int>(std::lround((r * 0.78) * std::sin(mAng))));
    SelectObject(hdc, oldPen);
    DeleteObject(mPen);

    double sAng = (st.wSecond * 6.0 - 90.0) * 3.1415926535 / 180.0;
    HPEN sPen = CreatePen(PS_SOLID, 1, RGB(212, 68, 68));
    oldPen = SelectObject(hdc, sPen);
    MoveToEx(hdc, cx, cy, nullptr);
    LineTo(hdc, cx + static_cast<int>(std::lround((r * 0.84) * std::cos(sAng))),
                cy + static_cast<int>(std::lround((r * 0.84) * std::sin(sAng))));
    SelectObject(hdc, oldPen);
    DeleteObject(sPen);

    HBRUSH hubBr = CreateSolidBrush(th.clockHands);
    HPEN hubPen = CreatePen(PS_SOLID, 1, th.clockHands);
    oldBr = SelectObject(hdc, hubBr);
    oldPen = SelectObject(hdc, hubPen);
    Ellipse(hdc, cx - 2, cy - 2, cx + 2, cy + 2);
    SelectObject(hdc, oldBr);
    SelectObject(hdc, oldPen);
    DeleteObject(hubBr);
    DeleteObject(hubPen);
}

static void DrawCalendarWidget(HDC hdc, AppState* app) {
    const ThemePalette& th = app->theme;
    const RECT& rc = app->calendarRect;
    bool pressed = (app->pressedTarget.zone == HitZone::CalendarWidget);
    bool hover = (app->hoverTarget.zone == HitZone::CalendarWidget);

    COLORREF trayMid = th.iconTray.parentRelative
        ? MixColor(th.panel.color, th.panel.colorTo, 0.5)
        : MixColor(th.iconTray.color, th.iconTray.colorTo, 0.5);

    if (pressed) {
        DrawBevelEdge(hdc, rc, false, trayMid);
    } else if (hover) {
        DrawBevelEdge(hdc, rc, true, MixColor(trayMid, RGB(255, 255, 255), 0.14));
    }

    SYSTEMTIME st{};
    GetLocalTime(&st);

    static const wchar_t* months[12] = {
        L"JAN", L"FEB", L"MAR", L"APR", L"MAY", L"JUN",
        L"JUL", L"AUG", L"SEP", L"OCT", L"NOV", L"DEC"
    };
    static const wchar_t* days[7] = {
        L"Sun", L"Mon", L"Tue", L"Wed", L"Thu", L"Fri", L"Sat"
    };

    int cx = (rc.left + rc.right) / 2 + (pressed ? 1 : 0);
    int cy = (rc.top + rc.bottom) / 2 + (pressed ? 1 : 0);
    RECT page = { cx - 15, cy - 18, cx + 15, cy + 18 };

    RECT shadow = { page.left + 2, page.top + 2, page.right + 2, page.bottom + 2 };
    FillSolidRect(hdc, shadow, MixColor(trayMid, RGB(0, 0, 0), 0.42));
    FillSolidRect(hdc, page, th.calPageBg);

    RECT banner = { page.left, page.top, page.right, page.top + 10 };
    FillSolidRect(hdc, banner, th.calBannerBg);

    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, th.calBannerText);
    SelectObject(hdc, app->hFontSmall);
    DrawTextW(hdc, months[(st.wMonth - 1) % 12], -1, &banner, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    wchar_t dayNum[8]{};
    _snwprintf(dayNum, 8, L"%d", st.wDay);
    RECT dayRc = { page.left, banner.bottom, page.right, page.bottom - 10 };
    SetTextColor(hdc, th.calPageText);
    SelectObject(hdc, app->hFontCalDay);
    DrawTextW(hdc, dayNum, -1, &dayRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    RECT wkRc = { page.left, page.bottom - 11, page.right, page.bottom - 1 };
    SetTextColor(hdc, MixColor(th.calPageText, th.calPageBg, 0.35));
    SelectObject(hdc, app->hFontSmall);
    DrawTextW(hdc, days[st.wDayOfWeek % 7], -1, &wkRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    DrawBorderRect(hdc, page, th.borderColor);
}

static void DrawLockIcon(HDC hdc, const RECT& rc, COLORREF fg) {
    int cx = (rc.left + rc.right) / 2;
    int cy = (rc.top + rc.bottom) / 2;
    HPEN pen = CreatePen(PS_SOLID, 2, fg);
    HBRUSH br = CreateSolidBrush(fg);
    HGDIOBJ oldPen = SelectObject(hdc, pen);
    HGDIOBJ oldBr = SelectObject(hdc, GetStockObject(NULL_BRUSH));
    Arc(hdc, cx - 4, cy - 7, cx + 4, cy + 1, cx + 4, cy - 3, cx - 4, cy - 3);
    SelectObject(hdc, br);
    Rectangle(hdc, cx - 5, cy - 2, cx + 5, cy + 6);
    SelectObject(hdc, oldBr);
    SelectObject(hdc, oldPen);
    DeleteObject(pen);
    DeleteObject(br);
}

static void DrawExitIcon(HDC hdc, const RECT& rc, COLORREF fg, bool pressed) {
    int off = pressed ? 1 : 0;
    int cx = (rc.left + rc.right) / 2 + off;
    int cy = (rc.top + rc.bottom) / 2 + off;

    // Open doorway frame on the left
    HPEN doorPen = CreatePen(PS_SOLID, 1, fg);
    HGDIOBJ oldPen = SelectObject(hdc, doorPen);
    MoveToEx(hdc, cx + 1, cy - 6, nullptr);
    LineTo(hdc, cx - 5, cy - 6);
    LineTo(hdc, cx - 5, cy + 6);
    LineTo(hdc, cx + 2, cy + 6);
    MoveToEx(hdc, cx - 4, cy - 5, nullptr);
    LineTo(hdc, cx - 4, cy + 6);

    // Exit arrow pointing right out of the doorway
    COLORREF arrowCol = RGB(166, 36, 44);
    HPEN arrowPen = CreatePen(PS_SOLID, 2, arrowCol);
    SelectObject(hdc, arrowPen);
    MoveToEx(hdc, cx - 1, cy, nullptr);
    LineTo(hdc, cx + 5, cy);

    HPEN tipPen = CreatePen(PS_SOLID, 1, arrowCol);
    SelectObject(hdc, tipPen);
    MoveToEx(hdc, cx + 2, cy - 3, nullptr);
    LineTo(hdc, cx + 6, cy + 1);
    MoveToEx(hdc, cx + 2, cy + 3, nullptr);
    LineTo(hdc, cx + 6, cy - 1);

    SelectObject(hdc, oldPen);
    DeleteObject(tipPen);
    DeleteObject(arrowPen);
    DeleteObject(doorPen);
}

static void DrawSwitchBlock(HDC hdc, AppState* app) {
    const ThemePalette& th = app->theme;
    DrawStyledSurface(hdc, app->switchRect, th.panel, th.borderColor, false, true, th.is070);

    COLORREF iconFg = th.usingBBLean ? th.buttonPicColor : th.panelText;

    bool lockPressed = (app->pressedTarget.zone == HitZone::LockBtn);
    DrawStyledSurface(hdc, app->lockRect, lockPressed ? th.buttonPressed : th.button,
                      th.borderColor, lockPressed, true, th.is070);
    DrawLockIcon(hdc, app->lockRect, iconFg);

    // Switch Position 3 (Blank by default, renders 16x16 icon if assigned per fpswitcon)
    if (!app->switchPos3.path.empty()) {
        bool spPressed = (app->pressedTarget.zone == HitZone::SwitchBlank);
        DrawStyledSurface(hdc, app->switchBlankRect, spPressed ? th.buttonPressed : th.button,
                          th.borderColor, spPressed, true, th.is070);
        HICON hIco = app->switchPos3.hIcon16 ? app->switchPos3.hIcon16 : app->switchPos3.hIcon32;
        if (hIco) {
            int ix = app->switchBlankRect.left + (app->switchBlankRect.right - app->switchBlankRect.left - 16) / 2 + (spPressed ? 1 : 0);
            int iy = app->switchBlankRect.top + (app->switchBlankRect.bottom - app->switchBlankRect.top - 16) / 2 + (spPressed ? 1 : 0);
            DrawIconEx(hdc, ix, iy, hIco, 16, 16, 0, nullptr, DI_NORMAL);
        }
    }

    // Crisp horizontal CDE Activity LED bar (Position 2, top-right)
    {
        int cx = (app->activityRect.left + app->activityRect.right) / 2;
        int cy = (app->activityRect.top + app->activityRect.bottom) / 2;
        RECT ledBox = { cx - 9, cy - 3, cx + 9, cy + 3 };
        FillSolidRect(hdc, ledBox, app->activityBusy ? th.ledOn : th.ledOff);
        DrawBevelEdge(hdc, ledBox, false, MixColor(th.panel.color, th.panel.colorTo, 0.5));
    }

    // Tight recessed gutter behind the 2x2 workspace buttons only
    RECT wsGridWell = {
        app->wsRects[0].left - 2, app->wsRects[0].top - 2,
        app->wsRects[3].right + 2, app->wsRects[3].bottom + 2
    };
    DrawStyledSurface(hdc, wsGridWell, th.switchWell, th.borderColor, true, true, th.is070);

    SetBkMode(hdc, TRANSPARENT);
    SelectObject(hdc, app->hFontSmall);
    for (int i = 0; i < 4; ++i) {
        HitTarget wsTgt{ HitZone::WsBtn, 0, i };
        bool isActive = (app->activeWorkspace == i);
        bool isPressed = (app->pressedTarget == wsTgt);
        SurfaceStyle st = isActive ? th.activeWs : th.wsNormal;
        if (!isActive && isPressed) {
            st.parentRelative = false;
            st.color = ScaleColor(st.color, 0.85);
            st.colorTo = ScaleColor(st.colorTo, 0.85);
            st.sunken = true;
        }
        COLORREF fg = isActive ? th.activeWsText : th.wsNormalText;
        COLORREF border = isActive ? th.activeWsOutline : th.borderColor;

        DrawStyledSurface(hdc, app->wsRects[i], st, border, isActive || isPressed, true, th.is070);

        RECT textRc = app->wsRects[i];
        if (isActive || isPressed) OffsetRect(&textRc, 1, 1);
        SetTextColor(hdc, fg);
        std::wstring displayName = FormatWorkspaceButtonName(app->wsNames[i], i);
        DrawTextW(hdc, displayName.c_str(), -1, &textRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }

    bool exitPressed = (app->pressedTarget.zone == HitZone::ExitBtn);
    DrawStyledSurface(hdc, app->exitRect, exitPressed ? th.buttonPressed : th.button,
                      th.borderColor, exitPressed, true, th.is070);
    DrawExitIcon(hdc, app->exitRect, iconFg, exitPressed);
}

static void DrawIconSlot(HDC hdc, AppState* app, int side, int index) {
    const ThemePalette& th = app->theme;
    const MainSlot* slotPtr = GetSlotPtr(app, side, index);
    if (!slotPtr) return;
    const MainSlot& slot = *slotPtr;

    HitTarget arrowTgt{ HitZone::SlotArrow, side, index };
    HitTarget iconTgt{ HitZone::SlotIcon, side, index };

    bool isSubOpen = slot.hasSubpanel && IsSubpanelOpen(slot);
    bool arrowPressed = (app->pressedTarget == arrowTgt) || isSubOpen;
    bool arrowHover = (app->hoverTarget == arrowTgt);
    DrawTopTabCell(hdc, slot.arrowRect, th, slot.hasSubpanel, isSubOpen, arrowPressed, arrowHover);

    COLORREF trayMid = th.iconTray.parentRelative
        ? MixColor(th.panel.color, th.panel.colorTo, 0.5)
        : MixColor(th.iconTray.color, th.iconTray.colorTo, 0.5);

    int sideCount = static_cast<int>((side == 0 ? app->leftSlots : app->rightSlots).size());
    if (index + 1 < sideCount) {
        const RECT& trayRc = (side == 0) ? app->leftTrayRect : app->rightTrayRect;
        int divX = slot.iconRect.right + 1;
        HPEN pDark = CreatePen(PS_SOLID, 1, MixColor(trayMid, RGB(0, 0, 0), 0.32));
        HPEN pLight = CreatePen(PS_SOLID, 1, MixColor(trayMid, RGB(255, 255, 255), 0.22));
        HGDIOBJ oldPen = SelectObject(hdc, pDark);
        MoveToEx(hdc, divX, trayRc.top + 1, nullptr);
        LineTo(hdc, divX, trayRc.bottom - 1);
        SelectObject(hdc, pLight);
        MoveToEx(hdc, divX + 1, trayRc.top + 1, nullptr);
        LineTo(hdc, divX + 1, trayRc.bottom - 1);
        SelectObject(hdc, oldPen);
        DeleteObject(pDark);
        DeleteObject(pLight);
    }

    bool iconPressed = (app->pressedTarget == iconTgt);
    bool iconHover = (app->hoverTarget == iconTgt);
    if (iconPressed) {
        DrawBevelEdge(hdc, slot.iconRect, false, trayMid);
    } else if (iconHover) {
        DrawBevelEdge(hdc, slot.iconRect, true, MixColor(trayMid, RGB(255, 255, 255), 0.14));
    }

    if (slot.primary.hIcon32) {
        int ix = slot.iconRect.left + (slot.iconRect.right - slot.iconRect.left - 32) / 2 + (iconPressed ? 1 : 0);
        int iy = slot.iconRect.top + (slot.iconRect.bottom - slot.iconRect.top - 32) / 2 + (iconPressed ? 1 : 0);
        DrawIconEx(hdc, ix, iy, slot.primary.hIcon32, 32, 32, 0, nullptr, DI_NORMAL);
    } else if (!slot.primary.label.empty()) {
        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, th.trayText);
        SelectObject(hdc, app->hFontSmall);
        RECT tr = slot.iconRect;
        DrawTextW(hdc, slot.primary.label.c_str(), -1, &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    } else {
        // Subtle 34x34 recessed socket for empty slot
        int cx = (slot.iconRect.left + slot.iconRect.right) / 2;
        int cy = (slot.iconRect.top + slot.iconRect.bottom) / 2;
        RECT socket = { cx - 17, cy - 17, cx + 17, cy + 17 };
        DrawBevelEdge(hdc, socket, false, trayMid);
    }
}

static void PaintMainPanel(HWND hwnd, AppState* app) {
    PAINTSTRUCT ps{};
    HDC hdcScreen = BeginPaint(hwnd, &ps);

    int pw = app->panelWidth;
    HDC hdc = CreateCompatibleDC(hdcScreen);
    HBITMAP hbm = CreateCompatibleBitmap(hdcScreen, pw, PANEL_HEIGHT);
    HGDIOBJ oldBmp = SelectObject(hdc, hbm);

    const ThemePalette& th = app->theme;
    RECT full = { 0, 0, pw, PANEL_HEIGHT };
    DrawStyledSurface(hdc, full, th.panel, th.borderColor, false, true, th.is070);

    RECT leftHandle = { 1, 1, HANDLE_WIDTH, PANEL_HEIGHT - 1 };
    RECT rightHandle = { pw - HANDLE_WIDTH, 1, pw - 1, PANEL_HEIGHT - 1 };
    DrawHandle(hdc, app, leftHandle, true);
    DrawHandle(hdc, app, rightHandle, false);

    // Top tab header cells above Clock and Calendar (matching Solaris CDE 1.0 strip)
    DrawTopTabCell(hdc, app->clockHeaderRect, th, false, false, false, false);
    DrawTopTabCell(hdc, app->calHeaderRect, th, false, false, false, false);

    // Continuous flat icon trays (monochrome CDE grey or bbLean toolbar theme)
    DrawStyledSurface(hdc, app->leftTrayRect, th.iconTray, th.borderColor, true, true, th.is070);
    if (!app->rightSlots.empty()) {
        DrawStyledSurface(hdc, app->rightTrayRect, th.iconTray, th.borderColor, true, true, th.is070);
    }

    DrawClockWidget(hdc, app);
    DrawCalendarWidget(hdc, app);

    for (size_t i = 0; i < app->leftSlots.size(); ++i) DrawIconSlot(hdc, app, 0, static_cast<int>(i));
    DrawSwitchBlock(hdc, app);
    for (size_t i = 0; i < app->rightSlots.size(); ++i) DrawIconSlot(hdc, app, 1, static_cast<int>(i));

    BitBlt(hdcScreen, 0, 0, pw, PANEL_HEIGHT, hdc, 0, 0, SRCCOPY);

    SelectObject(hdc, oldBmp);
    DeleteObject(hbm);
    DeleteDC(hdc);
    EndPaint(hwnd, &ps);
}


// ---------------------------------------------------------------------------
// Independent Persistent Subpanel Popup Windows (CDE 1.2)
// ---------------------------------------------------------------------------
static void OpenOrUpdateSubpanel(AppState* app, int side, int slotIdx) {
    MainSlot* slotPtr = GetSlotPtr(app, side, slotIdx);
    if (!slotPtr || !slotPtr->hasSubpanel) return;
    MainSlot& slot = *slotPtr;

    if (!slot.hwndSub) {
        slot.hwndSub = CreateWindowExW(
            WS_EX_TOOLWINDOW | WS_EX_TOPMOST,
            L"bbFrontPanelSubpanelClass",
            L"bbFrontPanelSubpanel",
            WS_POPUP,
            0, 0, SUBPANEL_WIDTH, 100,
            app->hwndMain, nullptr, app->hInst, app
        );
        if (!slot.hwndSub) return;
        EnablePanelDropTarget(app, slot.hwndSub, true);
    }
    slot.subHoverItem = -2;

    int itemCount = static_cast<int>(slot.subItems.size());
    int subH = SUBPANEL_TITLE_H + 6 + SUBPANEL_INSTALL_H + 6 + itemCount * (SUBPANEL_ITEM_H + 4) + 6;

    POINT pt{ slot.arrowRect.left, slot.arrowRect.top };
    ClientToScreen(app->hwndMain, &pt);

    int x = pt.x - (SUBPANEL_WIDTH - (slot.arrowRect.right - slot.arrowRect.left)) / 2;
    int y = pt.y - subH - 2;

    HMONITOR mon = MonitorFromWindow(app->hwndMain, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi{};
    mi.cbSize = sizeof(MONITORINFO);
    if (GetMonitorInfoW(mon, &mi)) {
        if (x < mi.rcWork.left) x = mi.rcWork.left;
        if (x + SUBPANEL_WIDTH > mi.rcWork.right) x = mi.rcWork.right - SUBPANEL_WIDTH;
        if (y < mi.rcWork.top) {
            POINT ptBot{ slot.iconRect.left, slot.iconRect.bottom };
            ClientToScreen(app->hwndMain, &ptBot);
            y = ptBot.y + 2;
        }
    }

    SetWindowPos(slot.hwndSub, HWND_TOPMOST, x, y, SUBPANEL_WIDTH, subH, SWP_SHOWWINDOW | SWP_NOACTIVATE);
    InvalidateRect(slot.hwndSub, nullptr, FALSE);
    InvalidateRect(app->hwndMain, &slot.arrowRect, FALSE);
}

static void CloseSlotSubpanel(AppState* app, MainSlot* slot) {
    if (!slot || !slot->hwndSub) return;
    if (IsWindowVisible(slot->hwndSub)) {
        ShowWindow(slot->hwndSub, SW_HIDE);
    }
    slot->subHoverItem = -2;
    if (app && app->hwndMain) InvalidateRect(app->hwndMain, &slot->arrowRect, FALSE);
}

static void CloseAllSubpanels(AppState* app) {
    if (!app) return;
    for (auto& s : app->leftSlots) CloseSlotSubpanel(app, &s);
    for (auto& s : app->rightSlots) CloseSlotSubpanel(app, &s);
    if (app->hwndMain) InvalidateRect(app->hwndMain, nullptr, FALSE);
}

static void RepositionOpenSubpanels(AppState* app) {
    if (!app) return;
    for (size_t i = 0; i < app->leftSlots.size(); ++i) {
        if (IsSubpanelOpen(app->leftSlots[i])) {
            OpenOrUpdateSubpanel(app, 0, static_cast<int>(i));
        }
    }
    for (size_t i = 0; i < app->rightSlots.size(); ++i) {
        if (IsSubpanelOpen(app->rightSlots[i])) {
            OpenOrUpdateSubpanel(app, 1, static_cast<int>(i));
        }
    }
}

static void PaintSubpanel(HWND hwnd, AppState* app) {
    PAINTSTRUCT ps{};
    HDC hdcScreen = BeginPaint(hwnd, &ps);

    RECT rc{};
    GetClientRect(hwnd, &rc);
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;

    HDC hdc = CreateCompatibleDC(hdcScreen);
    HBITMAP hbm = CreateCompatibleBitmap(hdcScreen, w, h);
    HGDIOBJ oldBmp = SelectObject(hdc, hbm);

    const ThemePalette& th = app->theme;
    DrawStyledSurface(hdc, rc, th.menuFrame, th.borderColor, false, true, th.is070);

    const MainSlot* slotPtr = FindSlotBySubHwnd(app, hwnd);
    int hoverItem = slotPtr ? slotPtr->subHoverItem : -2;

    RECT titleBar = { 2, 2, w - 2, 2 + SUBPANEL_TITLE_H };
    DrawStyledSurface(hdc, titleBar, th.menuTitle, th.borderColor, false, true, th.is070);

    RECT closeBtn = { 4, 4, 20, SUBPANEL_TITLE_H };
    bool closeHover = (hoverItem == -3);
    SurfaceStyle closeSt = th.usingBBLean
        ? (closeHover ? th.menuHilite : (th.button.parentRelative ? th.menuTitle : th.button))
        : (closeHover ? th.buttonPressed : th.button);
    DrawStyledSurface(hdc, closeBtn, closeSt, th.borderColor, closeHover, true, th.is070);
    int midY = (closeBtn.top + closeBtn.bottom) / 2;
    RECT dashBar = { closeBtn.left + 3, midY - 1, closeBtn.right - 3, midY + 1 };
    COLORREF closeFg = th.usingBBLean ? (closeHover ? th.menuHiliteText : th.buttonPicColor) : th.panelText;
    FillSolidRect(hdc, dashBar, closeFg);

    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, th.menuTitleText);
    SelectObject(hdc, app->hFontBold);
    RECT titleTextRc = { closeBtn.right + 4, titleBar.top, titleBar.right - 6, titleBar.bottom };
    const wchar_t* titleStr = (slotPtr && !slotPtr->primary.label.empty()) ? slotPtr->primary.label.c_str() : L"Subpanel";
    DrawTextW(hdc, titleStr, -1, &titleTextRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

    // Top cell: "Install Icon" drop zone
    int instTop = titleBar.bottom + 4;
    RECT instRc = { 6, instTop, w - 6, instTop + SUBPANEL_INSTALL_H };
    bool instHover = (hoverItem == -1);
    SurfaceStyle instSt = th.usingBBLean ? (instHover ? th.menuHilite : th.menuFrame) : th.well;
    if (th.usingBBLean && !instHover) {
        instSt.parentRelative = true;
        instSt.flat = true;
    } else if (!th.usingBBLean && instHover) {
        instSt.color = MixColor(instSt.color, RGB(255, 255, 255), 0.16);
        instSt.colorTo = MixColor(instSt.colorTo, RGB(255, 255, 255), 0.16);
    }
    DrawStyledSurface(hdc, instRc, instSt, th.borderColor, !th.usingBBLean, true, th.is070);
    if (th.usingBBLean && !instHover) {
        DrawBevelEdge(hdc, { instRc.left + 1, instRc.top + 1, instRc.right - 1, instRc.bottom - 1 },
                      false, MixColor(th.menuFrame.color, th.menuFrame.colorTo, 0.5));
    }

    RECT tgtIcon = { instRc.left + 8, instRc.top + 6, instRc.left + 32, instRc.bottom - 6 };
    DrawStyledSurface(hdc, tgtIcon, th.usingBBLean ? th.menuTitle : th.panel, th.borderColor, true, true, th.is070);

    SetTextColor(hdc, (th.usingBBLean && instHover) ? th.menuHiliteText : th.menuFrameText);
    SelectObject(hdc, app->hFontBold);
    RECT instText = { tgtIcon.right + 8, instRc.top, instRc.right - 6, instRc.bottom };
    DrawTextW(hdc, L"Install Icon", -1, &instText, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    if (slotPtr) {
        const auto& items = slotPtr->subItems;
        int y = instRc.bottom + 6;
        SelectObject(hdc, app->hFontMain);
        for (size_t i = 0; i < items.size(); ++i) {
            RECT itemRc = { 6, y, w - 6, y + SUBPANEL_ITEM_H };
            bool hover = (hoverItem == static_cast<int>(i));
            SurfaceStyle itemSt{};
            if (th.usingBBLean) {
                itemSt = hover ? th.menuHilite : th.menuFrame;
                if (!hover) {
                    itemSt.parentRelative = true;
                    itemSt.flat = true;
                }
            } else {
                itemSt = th.button;
                if (hover) {
                    itemSt.color = MixColor(itemSt.color, RGB(255, 255, 255), 0.14);
                    itemSt.colorTo = MixColor(itemSt.colorTo, RGB(255, 255, 255), 0.14);
                }
            }
            DrawStyledSurface(hdc, itemRc, itemSt, th.borderColor, false, true, th.is070);

            if (items[i].hIcon32) {
                DrawIconEx(hdc, itemRc.left + 6, itemRc.top + (SUBPANEL_ITEM_H - 32) / 2,
                           items[i].hIcon32, 32, 32, 0, nullptr, DI_NORMAL);
            }

            RECT lblRc = { itemRc.left + 44, itemRc.top + 2, itemRc.right - 6, itemRc.bottom - 2 };
            SetTextColor(hdc, (th.usingBBLean && hover) ? th.menuHiliteText : th.menuFrameText);
            DrawTextW(hdc, items[i].label.c_str(), -1, &lblRc,
                      DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            y += SUBPANEL_ITEM_H + 4;
        }
    }

    BitBlt(hdcScreen, 0, 0, w, h, hdc, 0, 0, SRCCOPY);
    SelectObject(hdc, oldBmp);
    DeleteObject(hbm);
    DeleteDC(hdc);
    EndPaint(hwnd, &ps);
}

// ---------------------------------------------------------------------------
// Interactive Month Calendar Popup Window
// ---------------------------------------------------------------------------
static int DaysInMonth(int year, int month) {
    static const int md[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    if (month == 2) {
        bool leap = ((year % 4 == 0 && year % 100 != 0) || (year % 400 == 0));
        return leap ? 29 : 28;
    }
    return md[(month - 1) % 12];
}

static int DayOfWeekZeller(int y, int m, int d) {
    if (m < 3) { m += 12; y -= 1; }
    int k = y % 100;
    int j = y / 100;
    int h = (d + (13 * (m + 1)) / 5 + k + k / 4 + j / 4 + 5 * j) % 7;
    return (h + 6) % 7;
}

static void ToggleCalendarPopup(AppState* app) {
    if (IsWindowVisible(app->hwndCal)) {
        ShowWindow(app->hwndCal, SW_HIDE);
        return;
    }
    SYSTEMTIME st{};
    GetLocalTime(&st);
    app->calViewYear = st.wYear;
    app->calViewMonth = st.wMonth;

    const int calW = 216;
    const int calH = 186;
    POINT pt{ app->calendarRect.left, app->calendarRect.top };
    ClientToScreen(app->hwndMain, &pt);

    int x = pt.x - 40;
    int y = pt.y - calH - 4;
    HMONITOR mon = MonitorFromWindow(app->hwndMain, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi{};
    mi.cbSize = sizeof(MONITORINFO);
    if (GetMonitorInfoW(mon, &mi)) {
        if (x < mi.rcWork.left) x = mi.rcWork.left;
        if (x + calW > mi.rcWork.right) x = mi.rcWork.right - calW;
        if (y < mi.rcWork.top) {
            POINT ptB{ app->calendarRect.left, app->calendarRect.bottom };
            ClientToScreen(app->hwndMain, &ptB);
            y = ptB.y + 4;
        }
    }
    SetWindowPos(app->hwndCal, HWND_TOPMOST, x, y, calW, calH, SWP_SHOWWINDOW);
    InvalidateRect(app->hwndCal, nullptr, FALSE);
}

static void PaintCalendarPopup(HWND hwnd, AppState* app) {
    PAINTSTRUCT ps{};
    HDC hdcScreen = BeginPaint(hwnd, &ps);
    RECT rc{};
    GetClientRect(hwnd, &rc);
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;

    HDC hdc = CreateCompatibleDC(hdcScreen);
    HBITMAP hbm = CreateCompatibleBitmap(hdcScreen, w, h);
    HGDIOBJ oldBmp = SelectObject(hdc, hbm);

    const ThemePalette& th = app->theme;
    DrawStyledSurface(hdc, rc, th.menuFrame, th.borderColor, false, true, th.is070);

    static const wchar_t* fullMonths[12] = {
        L"Gennaio", L"Febbraio", L"Marzo", L"Aprile", L"Maggio", L"Giugno",
        L"Luglio", L"Agosto", L"Settembre", L"Ottobre", L"Novembre", L"Dicembre"
    };

    RECT header = { 6, 6, w - 6, 30 };
    DrawStyledSurface(hdc, header, th.menuTitle, th.borderColor, false, true, th.is070);

    app->calPrevRect = { header.left + 2, header.top + 2, header.left + 24, header.bottom - 2 };
    app->calNextRect = { header.right - 24, header.top + 2, header.right - 2, header.bottom - 2 };
    SurfaceStyle navSt = th.usingBBLean ? th.menuTitle : th.button;
    DrawStyledSurface(hdc, app->calPrevRect, navSt, th.borderColor, false, true, th.is070);
    DrawStyledSurface(hdc, app->calNextRect, navSt, th.borderColor, false, true, th.is070);

    SetBkMode(hdc, TRANSPARENT);
    SelectObject(hdc, app->hFontBold);
    SetTextColor(hdc, th.usingBBLean ? th.menuTitleText : th.panelText);
    DrawTextW(hdc, L"<", -1, &app->calPrevRect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    DrawTextW(hdc, L">", -1, &app->calNextRect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    wchar_t title[64]{};
    _snwprintf(title, 64, L"%s %d", fullMonths[(app->calViewMonth - 1) % 12], app->calViewYear);
    SetTextColor(hdc, th.usingBBLean ? th.menuTitleText : th.calBannerText);
    DrawTextW(hdc, title, -1, &header, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    static const wchar_t* wkHeaders[7] = { L"Lu", L"Ma", L"Me", L"Gi", L"Ve", L"Sa", L"Do" };
    int gridX = 8;
    int gridY = 36;
    int cellW = (w - 16) / 7;
    int cellH = 22;

    SelectObject(hdc, app->hFontSmall);
    SetTextColor(hdc, th.menuFrameText);
    for (int c = 0; c < 7; ++c) {
        RECT hr = { gridX + c * cellW, gridY, gridX + (c + 1) * cellW, gridY + 18 };
        DrawTextW(hdc, wkHeaders[c], -1, &hr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }

    RECT gridBox = { gridX - 2, gridY + 18, gridX + cellW * 7 + 2, h - 6 };
    if (th.usingBBLean) {
        DrawStyledSurface(hdc, gridBox, th.menuFrame, th.borderColor, true, true, th.is070);
    } else {
        FillSolidRect(hdc, gridBox, th.calPageBg);
        DrawBorderRect(hdc, gridBox, th.borderColor);
    }

    SYSTEMTIME today{};
    GetLocalTime(&today);

    int firstDowSun0 = DayOfWeekZeller(app->calViewYear, app->calViewMonth, 1);
    int firstDowMon0 = (firstDowSun0 + 6) % 7;
    int totalDays = DaysInMonth(app->calViewYear, app->calViewMonth);

    SelectObject(hdc, app->hFontMain);
    for (int d = 1; d <= totalDays; ++d) {
        int idx = firstDowMon0 + (d - 1);
        int row = idx / 7;
        int col = idx % 7;
        RECT cr = {
            gridX + col * cellW + 1,
            gridY + 20 + row * cellH,
            gridX + (col + 1) * cellW - 1,
            gridY + 20 + (row + 1) * cellH - 1
        };

        bool isToday = (d == today.wDay && app->calViewMonth == today.wMonth && app->calViewYear == today.wYear);
        if (isToday) {
            if (th.usingBBLean) {
                DrawStyledSurface(hdc, cr, th.menuHilite, th.borderColor, false, true, th.is070);
                SetTextColor(hdc, th.menuHiliteText);
            } else {
                DrawStyledSurface(hdc, cr, th.activeWs, th.borderColor, true, true, th.is070);
                SetTextColor(hdc, th.activeWsText);
            }
        } else {
            SetTextColor(hdc, th.usingBBLean ? th.menuFrameText : th.calPageText);
        }

        wchar_t dbuf[8]{};
        _snwprintf(dbuf, 8, L"%d", d);
        DrawTextW(hdc, dbuf, -1, &cr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }

    BitBlt(hdcScreen, 0, 0, w, h, hdc, 0, 0, SRCCOPY);
    SelectObject(hdc, oldBmp);
    DeleteObject(hbm);
    DeleteDC(hdc);
    EndPaint(hwnd, &ps);
}

// ---------------------------------------------------------------------------
// Pure-Win32 Modal Rename Dialog
// ---------------------------------------------------------------------------
struct RenameDlgState {
    HFONT hFont = nullptr;
    HWND hwndEdit = nullptr;
    std::wstring text;
    bool accepted = false;
    bool done = false;
};

static LRESULT CALLBACK RenameWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    auto* st = reinterpret_cast<RenameDlgState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        st = reinterpret_cast<RenameDlgState*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(st));
        return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
    if (!st) return DefWindowProcW(hwnd, msg, wParam, lParam);

    switch (msg) {
        case WM_CREATE: {
            auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
            st->hwndEdit = CreateWindowExW(
                WS_EX_CLIENTEDGE, L"EDIT", st->text.c_str(),
                WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
                12, 12, 248, 24, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(101)),
                cs->hInstance, nullptr);
            HWND hOk = CreateWindowExW(
                0, L"BUTTON", L"OK",
                WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON,
                92, 46, 80, 26, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDOK)),
                cs->hInstance, nullptr);
            HWND hCancel = CreateWindowExW(
                0, L"BUTTON", L"Cancel",
                WS_CHILD | WS_VISIBLE | WS_TABSTOP,
                180, 46, 80, 26, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDCANCEL)),
                cs->hInstance, nullptr);
            if (st->hFont) {
                SendMessageW(st->hwndEdit, WM_SETFONT, reinterpret_cast<WPARAM>(st->hFont), TRUE);
                SendMessageW(hOk, WM_SETFONT, reinterpret_cast<WPARAM>(st->hFont), TRUE);
                SendMessageW(hCancel, WM_SETFONT, reinterpret_cast<WPARAM>(st->hFont), TRUE);
            }
            SendMessageW(st->hwndEdit, EM_SETSEL, 0, -1);
            SetFocus(st->hwndEdit);
            return 0;
        }
        case WM_COMMAND:
            if (LOWORD(wParam) == IDOK) {
                wchar_t buf[256]{};
                GetWindowTextW(st->hwndEdit, buf, 256);
                if (buf[0] != L'\0') {
                    st->text = buf;
                    st->accepted = true;
                }
                st->done = true;
                DestroyWindow(hwnd);
                return 0;
            } else if (LOWORD(wParam) == IDCANCEL) {
                st->accepted = false;
                st->done = true;
                DestroyWindow(hwnd);
                return 0;
            }
            break;
        case WM_CLOSE:
            st->accepted = false;
            st->done = true;
            DestroyWindow(hwnd);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

static bool PromptRenameDialog(AppState* app, const std::wstring& title, std::wstring& inOutText) {
    RenameDlgState st{};
    st.hFont = app->hFontMain;
    st.text = inOutText;

    RECT ownerRc{};
    GetWindowRect(app->hwndMain, &ownerRc);
    int dlgW = 280;
    int dlgH = 116;
    int x = ownerRc.left + ((ownerRc.right - ownerRc.left) - dlgW) / 2;
    int y = ownerRc.top - dlgH - 12;

    HMONITOR mon = MonitorFromWindow(app->hwndMain, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi{};
    mi.cbSize = sizeof(MONITORINFO);
    if (GetMonitorInfoW(mon, &mi)) {
        if (x < mi.rcWork.left) x = mi.rcWork.left;
        if (x + dlgW > mi.rcWork.right) x = mi.rcWork.right - dlgW;
        if (y < mi.rcWork.top) y = ownerRc.bottom + 12;
    }

    HWND hDlg = CreateWindowExW(
        WS_EX_DLGMODALFRAME | WS_EX_TOPMOST,
        L"bbFrontPanelRenameClass",
        title.c_str(),
        WS_POPUP | WS_CAPTION | WS_SYSMENU,
        x, y, dlgW, dlgH,
        app->hwndMain, nullptr, app->hInst, &st);
    if (!hDlg) return false;

    EnableWindow(app->hwndMain, FALSE);
    ShowWindow(hDlg, SW_SHOW);
    UpdateWindow(hDlg);
    if (st.hwndEdit) SetFocus(st.hwndEdit);

    MSG msg{};
    while (!st.done && GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (IsWindow(hDlg) && IsDialogMessageW(hDlg, &msg)) continue;
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    EnableWindow(app->hwndMain, TRUE);
    SetForegroundWindow(app->hwndMain);
    if (st.accepted) {
        inOutText = st.text;
        return true;
    }
    return false;
}

// ---------------------------------------------------------------------------
// Adding Programs & Variable Slots (Drag & Drop or GetOpenFileNameW)
// ---------------------------------------------------------------------------
static void AddProgramToSlot(AppState* app, int side, int slotIdx, const std::wstring& path,
                             bool asSubItem, bool preserveExistingPrimary) {
    MainSlot* slot = GetSlotPtr(app, side, slotIdx);
    if (!slot || path.empty()) return;

    LaunchItem item{};
    item.path = path;
    item.label = DeriveLabelForItem(path);
    PopulateItemIcons(item);

    if (asSubItem) {
        slot->hasSubpanel = true;
        EnsurePrimaryAtSubZero(slot, false);
        slot->subItems.push_back(item);
        if (IsSubpanelOpen(*slot)) {
            OpenOrUpdateSubpanel(app, side, slotIdx);
        }
        InvalidateRect(app->hwndMain, &slot->arrowRect, FALSE);
    } else {
        if (preserveExistingPrimary && !slot->primary.path.empty() && ToLowerW(slot->primary.path) != ToLowerW(path)) {
            slot->hasSubpanel = true;
            EnsurePrimaryAtSubZero(slot, false);
        }
        FreeLaunchItemIcons(slot->primary);
        slot->primary = item;
        if (slot->hasSubpanel) {
            EnsurePrimaryAtSubZero(slot, true);
        }
        InvalidateRect(app->hwndMain, &slot->iconRect, FALSE);
        InvalidateRect(app->hwndMain, &slot->arrowRect, FALSE);
        if (IsSubpanelOpen(*slot)) {
            OpenOrUpdateSubpanel(app, side, slotIdx);
        }
    }
    SaveConfig(app);
}

static bool InsertSlotAt(AppState* app, int side, int insertIdx) {
    auto& vec = (side == 0) ? app->leftSlots : app->rightSlots;
    if (static_cast<int>(vec.size()) >= MAX_SLOTS_PER_SIDE) return false;
    int idx = std::max(0, std::min(insertIdx, static_cast<int>(vec.size())));
    vec.insert(vec.begin() + idx, MainSlot{});
    RelayoutAndResizePanel(app);
    SaveConfig(app);
    return true;
}

static bool DeleteSlotAt(AppState* app, int side, int slotIdx) {
    auto& vec = (side == 0) ? app->leftSlots : app->rightSlots;
    if (slotIdx < 0 || slotIdx >= static_cast<int>(vec.size())) return false;
    MainSlot& target = vec[static_cast<size_t>(slotIdx)];
    if (target.hwndSub) {
        DisablePanelDropTarget(target.hwndSub);
        DestroyWindow(target.hwndSub);
        target.hwndSub = nullptr;
    }
    FreeSlotIcons(target);
    vec.erase(vec.begin() + slotIdx);
    RelayoutAndResizePanel(app);
    SaveConfig(app);
    return true;
}

static bool BrowseForProgram(HWND owner, std::wstring& outPath) {
    wchar_t fileBuf[MAX_PATH * 2]{};
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = owner;
    ofn.lpstrFilter =
        L"Programs and Shortcuts (*.exe;*.lnk;*.desktop;*.bat;*.cmd;*.sh)\0*.exe;*.lnk;*.desktop;*.bat;*.cmd;*.sh\0"
        L"All Files (*.*)\0*.*\0";
    ofn.lpstrFile = fileBuf;
    ofn.nMaxFile = MAX_PATH * 2;
    ofn.lpstrTitle = L"Select Application for bbFrontPanel";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NODEREFERENCELINKS;
    if (GetOpenFileNameW(&ofn)) {
        outPath = fileBuf;
        return true;
    }
    return false;
}

struct PendingDrop {
    std::vector<std::wstring> paths;
    POINT dropPt{};
    HWND sourceSubHwnd = nullptr;
};

static void HandleDroppedPaths(AppState* app, const std::vector<std::wstring>& paths, POINT dropPt, HWND sourceSubHwnd) {
    if (!app || paths.empty()) return;

    int targetSide = -1;
    int targetSlot = -1;
    bool asSubItem = (sourceSubHwnd != nullptr);

    if (sourceSubHwnd != nullptr) {
        FindSlotBySubHwnd(app, sourceSubHwnd, &targetSide, &targetSlot);
    } else if (PtInRect(&app->switchBlankRect, dropPt)) {
        const std::wstring& path = paths[0];
        if (!path.empty()) {
            FreeLaunchItemIcons(app->switchPos3);
            app->switchPos3.path = path;
            app->switchPos3.label = DeriveLabelForItem(path);
            PopulateItemIcons(app->switchPos3);
            SaveConfig(app);
            InvalidateRect(app->hwndMain, &app->switchBlankRect, FALSE);
            TriggerActivityLed(app);
        }
        return;
    } else {
        for (size_t i = 0; i < app->leftSlots.size(); ++i) {
            if (PtInRect(&app->leftSlots[i].arrowRect, dropPt)) {
                targetSide = 0; targetSlot = static_cast<int>(i); asSubItem = true; break;
            }
            if (PtInRect(&app->leftSlots[i].iconRect, dropPt)) {
                targetSide = 0; targetSlot = static_cast<int>(i); break;
            }
        }
        if (targetSide < 0) {
            for (size_t i = 0; i < app->rightSlots.size(); ++i) {
                if (PtInRect(&app->rightSlots[i].arrowRect, dropPt)) {
                    targetSide = 1; targetSlot = static_cast<int>(i); asSubItem = true; break;
                }
                if (PtInRect(&app->rightSlots[i].iconRect, dropPt)) {
                    targetSide = 1; targetSlot = static_cast<int>(i); break;
                }
            }
        }
        if (targetSide < 0) {
            for (size_t i = 0; i < app->leftSlots.size(); ++i) {
                if (app->leftSlots[i].primary.path.empty()) {
                    targetSide = 0; targetSlot = static_cast<int>(i); break;
                }
            }
        }
        if (targetSide < 0) {
            for (size_t i = 0; i < app->rightSlots.size(); ++i) {
                if (app->rightSlots[i].primary.path.empty()) {
                    targetSide = 1; targetSlot = static_cast<int>(i); break;
                }
            }
        }
        if (targetSide < 0 && static_cast<int>(app->rightSlots.size()) < MAX_SLOTS_PER_SIDE) {
            int newIdx = static_cast<int>(app->rightSlots.size());
            if (InsertSlotAt(app, 1, newIdx)) {
                targetSide = 1;
                targetSlot = newIdx;
            }
        }
    }

    if (targetSide >= 0 && targetSlot >= 0) {
        for (size_t i = 0; i < paths.size(); ++i) {
            if (paths[i].empty()) continue;
            bool putInSub = asSubItem || (i > 0);
            AddProgramToSlot(app, targetSide, targetSlot, paths[i], putInSub, !putInSub);
        }
        if (asSubItem && sourceSubHwnd == nullptr) {
            OpenOrUpdateSubpanel(app, targetSide, targetSlot);
        }
        TriggerActivityLed(app);
    }
}

static void HandleDropFiles(AppState* app, HDROP hDrop, HWND sourceSubHwnd) {
    UINT count = DragQueryFileW(hDrop, 0xFFFFFFFF, nullptr, 0);
    POINT dropPt{};
    DragQueryPoint(hDrop, &dropPt);
    std::vector<std::wstring> paths;
    paths.reserve(count);
    for (UINT i = 0; i < count; ++i) {
        UINT len = DragQueryFileW(hDrop, i, nullptr, 0);
        if (len == 0) continue;
        std::wstring path(len + 1, L'\0');
        DragQueryFileW(hDrop, i, &path[0], len + 1);
        path.resize(len);
        paths.push_back(std::move(path));
    }
    DragFinish(hDrop);
    HandleDroppedPaths(app, paths, dropPt, sourceSubHwnd);
}

class PanelDropTarget final : public IDropTarget {
    LONG refCount_ = 1;
    AppState* app_ = nullptr;
    HWND hwndTarget_ = nullptr;
    bool isSubpanel_ = false;
    bool canDrop_ = false;

    static DWORD ChooseEffect(DWORD allowed) {
        if (allowed & DROPEFFECT_COPY) return DROPEFFECT_COPY;
        if (allowed & DROPEFFECT_LINK) return DROPEFFECT_LINK;
        return DROPEFFECT_NONE;
    }

    static bool HasSupportedFormat(IDataObject* pDataObj) {
        if (!pDataObj) return false;
        FORMATETC fmteDrop = { CF_HDROP, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL };
        HRESULT hrDrop = pDataObj->QueryGetData(&fmteDrop);
        if (hrDrop == S_OK) {
            DndLog(L"HasSupportedFormat: CF_HDROP -> S_OK");
            return true;
        }
        static UINT cfIdList = RegisterClipboardFormatW(L"Shell IDList Array");
        HRESULT hrId = E_FAIL;
        if (cfIdList) {
            FORMATETC fmteId = { static_cast<CLIPFORMAT>(cfIdList), nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL };
            hrId = pDataObj->QueryGetData(&fmteId);
            if (hrId == S_OK) {
                DndLog(L"HasSupportedFormat: Shell IDList Array -> S_OK (CF_HDROP hr=0x%08X)", static_cast<unsigned>(hrDrop));
                return true;
            }
        }
        DndLog(L"HasSupportedFormat: unsupported (CF_HDROP hr=0x%08X, IDList hr=0x%08X)",
               static_cast<unsigned>(hrDrop), static_cast<unsigned>(hrId));
        return false;
    }

    static void ExtractPaths(IDataObject* pDataObj, std::vector<std::wstring>& outPaths) {
        if (!pDataObj) return;
        FORMATETC fmteDrop = { CF_HDROP, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL };
        STGMEDIUM stgm{};
        if (SUCCEEDED(pDataObj->GetData(&fmteDrop, &stgm))) {
            if (stgm.tymed == TYMED_HGLOBAL && stgm.hGlobal) {
                HDROP hDrop = static_cast<HDROP>(GlobalLock(stgm.hGlobal));
                if (hDrop) {
                    UINT count = DragQueryFileW(hDrop, 0xFFFFFFFF, nullptr, 0);
                    for (UINT i = 0; i < count; ++i) {
                        UINT len = DragQueryFileW(hDrop, i, nullptr, 0);
                        if (len > 0) {
                            std::wstring p(len + 1, L'\0');
                            DragQueryFileW(hDrop, i, &p[0], len + 1);
                            p.resize(len);
                            outPaths.push_back(std::move(p));
                        }
                    }
                    GlobalUnlock(stgm.hGlobal);
                }
            }
            ReleaseStgMedium(&stgm);
        }
        if (!outPaths.empty()) return;

        static UINT cfIdList = RegisterClipboardFormatW(L"Shell IDList Array");
        if (cfIdList) {
            FORMATETC fmteId = { static_cast<CLIPFORMAT>(cfIdList), nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL };
            STGMEDIUM stgmId{};
            if (SUCCEEDED(pDataObj->GetData(&fmteId, &stgmId))) {
                if (stgmId.tymed == TYMED_HGLOBAL && stgmId.hGlobal) {
                    LPIDA pida = static_cast<LPIDA>(GlobalLock(stgmId.hGlobal));
                    if (pida && pida->cidl > 0) {
                        LPCITEMIDLIST pidlFolder = reinterpret_cast<LPCITEMIDLIST>(
                            reinterpret_cast<const BYTE*>(pida) + pida->aoffset[0]);
                        for (UINT i = 1; i <= pida->cidl; ++i) {
                            LPCITEMIDLIST pidlChild = reinterpret_cast<LPCITEMIDLIST>(
                                reinterpret_cast<const BYTE*>(pida) + pida->aoffset[i]);
                            LPITEMIDLIST pidlFull = ILCombine(pidlFolder, pidlChild);
                            if (pidlFull) {
                                wchar_t pathBuf[MAX_PATH * 2]{};
                                if (SHGetPathFromIDListW(pidlFull, pathBuf) && pathBuf[0] != L'\0') {
                                    outPaths.emplace_back(pathBuf);
                                }
                                CoTaskMemFree(pidlFull);
                            }
                        }
                    }
                    if (pida) GlobalUnlock(stgmId.hGlobal);
                }
                ReleaseStgMedium(&stgmId);
            }
        }
    }

public:
    PanelDropTarget(AppState* app, HWND hwnd, bool isSubpanel)
        : app_(app), hwndTarget_(hwnd), isSubpanel_(isSubpanel) {}
    ~PanelDropTarget() = default;

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override {
        if (!ppv) return E_POINTER;
        if (riid == IID_IUnknown || riid == IID_IDropTarget) {
            *ppv = static_cast<IDropTarget*>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        DndLog(L"PanelDropTarget::QueryInterface unsupported riid=%08X", static_cast<unsigned>(riid.Data1));
        return E_NOINTERFACE;
    }

    ULONG STDMETHODCALLTYPE AddRef() override {
        return static_cast<ULONG>(InterlockedIncrement(&refCount_));
    }

    ULONG STDMETHODCALLTYPE Release() override {
        ULONG r = static_cast<ULONG>(InterlockedDecrement(&refCount_));
        if (r == 0) delete this;
        return r;
    }

    HRESULT STDMETHODCALLTYPE DragEnter(IDataObject* pDataObj, DWORD grfKeyState, POINTL pt, DWORD* pdwEffect) override {
        (void)grfKeyState;
        (void)pt;
        DWORD inEff = pdwEffect ? *pdwEffect : 0;
        canDrop_ = HasSupportedFormat(pDataObj);
        DWORD outEff = canDrop_ ? ChooseEffect(inEff) : DROPEFFECT_NONE;
        if (pdwEffect) {
            *pdwEffect = outEff;
        }
        DndLog(L"PanelDropTarget::DragEnter sub=%d hwnd=%p canDrop=%d inEff=0x%X outEff=0x%X",
               isSubpanel_ ? 1 : 0, static_cast<const void*>(hwndTarget_),
               canDrop_ ? 1 : 0, static_cast<unsigned>(inEff), static_cast<unsigned>(outEff));
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE DragOver(DWORD grfKeyState, POINTL pt, DWORD* pdwEffect) override {
        (void)grfKeyState;
        (void)pt;
        if (pdwEffect) {
            *pdwEffect = canDrop_ ? ChooseEffect(*pdwEffect) : DROPEFFECT_NONE;
        }
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE DragLeave() override {
        canDrop_ = false;
        DndLog(L"PanelDropTarget::DragLeave sub=%d hwnd=%p", isSubpanel_ ? 1 : 0, static_cast<const void*>(hwndTarget_));
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE Drop(IDataObject* pDataObj, DWORD grfKeyState, POINTL pt, DWORD* pdwEffect) override {
        (void)grfKeyState;
        std::vector<std::wstring> paths;
        ExtractPaths(pDataObj, paths);
        DndLog(L"PanelDropTarget::Drop sub=%d hwnd=%p paths=%u first=%s",
               isSubpanel_ ? 1 : 0, static_cast<const void*>(hwndTarget_),
               static_cast<unsigned>(paths.size()),
               paths.empty() ? L"(none)" : paths[0].c_str());
        if (paths.empty() || !app_ || !app_->hwndMain) {
            if (pdwEffect) *pdwEffect = DROPEFFECT_NONE;
            return S_OK;
        }

        POINT clientPt{ pt.x, pt.y };
        ScreenToClient(hwndTarget_, &clientPt);
        auto* pending = new PendingDrop{ std::move(paths), clientPt, isSubpanel_ ? hwndTarget_ : nullptr };
        if (!PostMessageW(app_->hwndMain, WM_APP_DROP_PATHS, 0, reinterpret_cast<LPARAM>(pending))) {
            delete pending;
        }
        if (pdwEffect) {
            *pdwEffect = ChooseEffect(*pdwEffect);
        }
        return S_OK;
    }
};

static void AllowDropMessagesThroughUipi(HWND hwnd) {
    typedef BOOL (WINAPI* PFN_ChangeWindowMessageFilterEx)(HWND, UINT, DWORD, void*);
    static PFN_ChangeWindowMessageFilterEx pFilter = nullptr;
    static bool searched = false;
    if (!searched) {
        searched = true;
        LoadProc(GetModuleHandleW(L"user32.dll"), "ChangeWindowMessageFilterEx", pFilter);
    }
    if (pFilter && hwnd) {
        static constexpr DWORD kMsgFltAllow = 1;
        static constexpr UINT kWmCopyGlobalData = 0x0049;
        pFilter(hwnd, WM_DROPFILES, kMsgFltAllow, nullptr);
        pFilter(hwnd, WM_COPYDATA, kMsgFltAllow, nullptr);
        pFilter(hwnd, kWmCopyGlobalData, kMsgFltAllow, nullptr);
    }
}

static void EnablePanelDropTarget(AppState* app, HWND hwnd, bool isSubpanel) {
    if (!hwnd) return;
    AllowDropMessagesThroughUipi(hwnd);
    auto* target = new PanelDropTarget(app, hwnd, isSubpanel);
    HRESULT hr = RegisterDragDrop(hwnd, target);
    target->Release(); // RegisterDragDrop holds its own AddRef if S_OK
    DndLog(L"EnablePanelDropTarget sub=%d hwnd=%p RegisterDragDrop hr=0x%08X",
           isSubpanel ? 1 : 0, static_cast<const void*>(hwnd), static_cast<unsigned>(hr));
    if (FAILED(hr)) {
        DragAcceptFiles(hwnd, TRUE);
        DndLog(L"EnablePanelDropTarget fallback DragAcceptFiles(TRUE) hwnd=%p", static_cast<const void*>(hwnd));
    }
}

static void DisablePanelDropTarget(HWND hwnd) {
    if (hwnd && IsWindow(hwnd)) {
        RevokeDragDrop(hwnd);
    }
}

static std::wstring GetTooltipTextForTarget(AppState* app, const HitTarget& ht) {
    if (!app) return L"";
    switch (ht.zone) {
        case HitZone::SlotIcon: {
            MainSlot* slot = GetSlotPtr(app, ht.side, ht.index);
            if (!slot || slot->primary.path.empty()) return L"";
            return !slot->primary.label.empty() ? slot->primary.label : DeriveLabelForItem(slot->primary.path);
        }
        case HitZone::SlotArrow: {
            MainSlot* slot = GetSlotPtr(app, ht.side, ht.index);
            if (!slot || !slot->hasSubpanel) return L"";
            return slot->primary.label.empty() ? L"Subpanel" : (slot->primary.label + L" Subpanel");
        }
        case HitZone::WsBtn:
            if (ht.index >= 0 && ht.index < 4) return app->wsNames[ht.index];
            return L"";
        case HitZone::SwitchBlank:
            return !app->switchPos3.path.empty()
                ? (!app->switchPos3.label.empty() ? app->switchPos3.label : DeriveLabelForItem(app->switchPos3.path))
                : L"";
        case HitZone::WinMenuBtn:   return L"Window Menu";
        case HitZone::MinimizeBtn:  return L"Minimize Panel";
        case HitZone::LockBtn:      return L"Lock Workstation";
        case HitZone::ExitBtn:      return L"Exit / Shut Down";
        case HitZone::CalendarWidget: return L"Calendar";
        case HitZone::ClockWidget:  return L"Clock";
        case HitZone::LeftHandle:
        case HitZone::RightHandle:  return L"Move Panel";
        default:                    return L"";
    }
}

// ---------------------------------------------------------------------------
// Hit Testing & Context Menus
// ---------------------------------------------------------------------------
static HitTarget HitTestMain(AppState* app, POINT pt) {
    if (PtInRect(&app->winMenuBtnRect, pt)) return { HitZone::WinMenuBtn, 0, -1 };
    if (PtInRect(&app->minBtnRect, pt)) return { HitZone::MinimizeBtn, 1, -1 };
    if (pt.x < HANDLE_WIDTH) return { HitZone::LeftHandle, 0, -1 };
    if (pt.x >= app->panelWidth - HANDLE_WIDTH) return { HitZone::RightHandle, 1, -1 };
    if (PtInRect(&app->clockRect, pt)) return { HitZone::ClockWidget, 0, -1 };
    if (PtInRect(&app->calendarRect, pt)) return { HitZone::CalendarWidget, 0, -1 };
    if (PtInRect(&app->lockRect, pt)) return { HitZone::LockBtn, 0, -1 };
    if (PtInRect(&app->switchBlankRect, pt)) return { HitZone::SwitchBlank, 0, -1 };
    if (PtInRect(&app->exitRect, pt)) return { HitZone::ExitBtn, 0, -1 };

    for (int i = 0; i < 4; ++i) {
        if (PtInRect(&app->wsRects[i], pt)) {
            return { HitZone::WsBtn, 0, i };
        }
    }
    for (size_t i = 0; i < app->leftSlots.size(); ++i) {
        if (app->leftSlots[i].hasSubpanel && PtInRect(&app->leftSlots[i].arrowRect, pt)) {
            return { HitZone::SlotArrow, 0, static_cast<int>(i) };
        }
        if (PtInRect(&app->leftSlots[i].iconRect, pt)) {
            return { HitZone::SlotIcon, 0, static_cast<int>(i) };
        }
    }
    for (size_t i = 0; i < app->rightSlots.size(); ++i) {
        if (app->rightSlots[i].hasSubpanel && PtInRect(&app->rightSlots[i].arrowRect, pt)) {
            return { HitZone::SlotArrow, 1, static_cast<int>(i) };
        }
        if (PtInRect(&app->rightSlots[i].iconRect, pt)) {
            return { HitZone::SlotIcon, 1, static_cast<int>(i) };
        }
    }
    return {};
}

static void ShowSystemMenu(HWND hwnd, POINT pt) {
    HMENU hSys = GetSystemMenu(hwnd, FALSE);
    if (!hSys) return;
    SetForegroundWindow(hwnd);
    int cmd = TrackPopupMenu(hSys, TPM_LEFTBUTTON | TPM_RIGHTBUTTON | TPM_RETURNCMD,
                             pt.x, pt.y, 0, hwnd, nullptr);
    if (cmd > 0) {
        PostMessageW(hwnd, WM_SYSCOMMAND, static_cast<WPARAM>(cmd), MAKELPARAM(pt.x, pt.y));
    }
}

static void TriggerShutdownDialog(HWND hwndOwner) {
    HMODULE hShell = LoadLibraryW(L"shell32.dll");
    if (hShell) {
        typedef DWORD (WINAPI* PFN_SHShutDownDialog)(HWND);
        PFN_SHShutDownDialog pfn = nullptr;
        LoadProc(hShell, MAKEINTRESOURCEA(60), pfn);
        if (pfn) {
            pfn(hwndOwner);
            FreeLibrary(hShell);
            return;
        }
        FreeLibrary(hShell);
    }
    HWND hProgman = FindWindowW(L"Progman", nullptr);
    if (hProgman && IsWindow(hProgman)) {
        PostMessageW(hProgman, WM_CLOSE, 0, 0);
        return;
    }
    HWND hTray = FindWindowW(L"Shell_TrayWnd", nullptr);
    if (hTray && IsWindow(hTray)) {
        PostMessageW(hTray, WM_CLOSE, 0, 0);
        return;
    }
    ShellExecuteW(nullptr, L"open", L"shutdown.exe", L"/i", nullptr, SW_SHOW);
}

static void ShowMainContextMenu(AppState* app, POINT screenPt) {
    HMENU hMenu = CreatePopupMenu();

    AppendMenuW(hMenu, MF_STRING, IDM_SHOW_WINDOW_SYSMENU, L"Window System Menu...");
    if (app->hBB && IsWindow(app->hBB)) {
        DWORD_PTR stickyRes = 0;
        bool isSticky = (SendMessageTimeoutW(
            app->hBB, BB_WORKSPACE, BBWS_ISSTICKY,
            reinterpret_cast<LPARAM>(app->hwndMain),
            SMTO_ABORTIFHUNG | SMTO_NORMAL, 200, &stickyRes) != 0) && (stickyRes != 0);
        AppendMenuW(hMenu, MF_STRING | (isSticky ? MF_CHECKED : 0),
                    IDM_TOGGLE_BB_STICKY, L"Show on All Workspaces (bbLean Sticky)");
    }
    AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);

    AppendMenuW(hMenu, MF_STRING | (app->useCdeColors ? MF_CHECKED : 0),
                IDM_TOGGLE_CDE_THEME, L"Classic CDE 1.0 Palette (Monochrome Grey)");
    const wchar_t* themeLabel = app->theme.usingBBLean
        ? L"Reload bbLean Style"
        : L"Reload Theme";
    AppendMenuW(hMenu, MF_STRING, IDM_RELOAD_THEME, themeLabel);
    AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);

    AppendMenuW(hMenu, MF_STRING | (static_cast<int>(app->leftSlots.size()) >= MAX_SLOTS_PER_SIDE ? MF_GRAYED : 0),
                IDM_ADD_ICON_LEFT, L"Add Icon (Left)");
    AppendMenuW(hMenu, MF_STRING | (app->leftSlots.empty() ? MF_GRAYED : 0),
                IDM_DEL_ICON_LEFT, L"Delete Icon (Left)");
    AppendMenuW(hMenu, MF_STRING | (static_cast<int>(app->rightSlots.size()) >= MAX_SLOTS_PER_SIDE ? MF_GRAYED : 0),
                IDM_ADD_ICON_RIGHT, L"Add Icon (Right)");
    AppendMenuW(hMenu, MF_STRING | (app->rightSlots.empty() ? MF_GRAYED : 0),
                IDM_DEL_ICON_RIGHT, L"Delete Icon (Right)");
    AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);

    AppendMenuW(hMenu, MF_STRING, IDM_MINIMIZE_PANEL, L"Minimize");
    AppendMenuW(hMenu, MF_STRING | (app->anchorBottomCenter ? MF_CHECKED : 0),
                IDM_RESET_POS, L"Anchor Bottom-Center");
    AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);
    bool hasSavedState = (!app->savedIniPath.empty() &&
                          GetFileAttributesW(app->savedIniPath.c_str()) != INVALID_FILE_ATTRIBUTES);
    AppendMenuW(hMenu, MF_STRING, IDM_SAVE_STATE, L"Save Panel State");
    AppendMenuW(hMenu, MF_STRING | (hasSavedState ? 0 : MF_GRAYED),
                IDM_RESTORE_SAVED_STATE, L"Restore Saved State...");
    AppendMenuW(hMenu, MF_STRING, IDM_RESTORE_PANEL, L"Restore Default Panel...");
    AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hMenu, MF_STRING, IDM_EXIT_PANEL, L"Exit bbFrontPanel");

    SetForegroundWindow(app->hwndMain);
    TrackPopupMenu(hMenu, TPM_RIGHTBUTTON, screenPt.x, screenPt.y, 0, app->hwndMain, nullptr);
    DestroyMenu(hMenu);
}

static void ShowSlotContextMenu(AppState* app, int side, int slotIdx, POINT screenPt) {
    const auto& vec = (side == 0) ? app->leftSlots : app->rightSlots;
    const MainSlot* slot = GetSlotPtr(app, side, slotIdx);
    if (!slot) return;

    app->ctxSlotSide = side;
    app->ctxSlotIndex = slotIdx;

    HMENU hMenu = CreatePopupMenu();
    std::wstring hdr = slot->primary.label.empty() ? L"Empty Slot" : slot->primary.label;
    AppendMenuW(hMenu, MF_STRING | MF_GRAYED, 0, hdr.c_str());
    AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);

    AppendMenuW(hMenu, MF_STRING, IDM_SLOT_TOGGLE_SUBPANEL,
                slot->hasSubpanel ? L"Delete Subpanel" : L"Add Subpanel");
    AppendMenuW(hMenu, MF_STRING | (slotIdx == 0 ? MF_GRAYED : 0),
                IDM_SLOT_MOVE_LEFT, L"Move Left");
    AppendMenuW(hMenu, MF_STRING | (slotIdx + 1 >= static_cast<int>(vec.size()) ? MF_GRAYED : 0),
                IDM_SLOT_MOVE_RIGHT, L"Move Right");
    AppendMenuW(hMenu, MF_STRING | (static_cast<int>(vec.size()) >= MAX_SLOTS_PER_SIDE ? MF_GRAYED : 0),
                IDM_SLOT_ADD_ICON, L"Add Slot");
    AppendMenuW(hMenu, MF_STRING, IDM_SLOT_DELETE_ICON, L"Delete Slot");
    AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hMenu, MF_STRING, IDM_SLOT_SET_PROGRAM, L"Set Program...");
    AppendMenuW(hMenu, MF_STRING | (slot->primary.path.empty() ? MF_GRAYED : 0),
                IDM_SLOT_RENAME, L"Rename...");
    AppendMenuW(hMenu, MF_STRING | (slot->primary.path.empty() ? MF_GRAYED : 0),
                IDM_SLOT_CLEAR_ICON, L"Clear Icon");

    SetForegroundWindow(app->hwndMain);
    TrackPopupMenu(hMenu, TPM_RIGHTBUTTON, screenPt.x, screenPt.y, 0, app->hwndMain, nullptr);
    DestroyMenu(hMenu);
}

static void ShowWorkspaceContextMenu(AppState* app, int wsIdx, POINT screenPt) {
    if (wsIdx < 0 || wsIdx >= 4) return;
    app->ctxWsIndex = wsIdx;

    HMENU hMenu = CreatePopupMenu();
    std::wstring hdr = L"Workspace " + app->wsNames[wsIdx];
    AppendMenuW(hMenu, MF_STRING | MF_GRAYED, 0, hdr.c_str());
    AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hMenu, MF_STRING, IDM_WS_RENAME, L"Rename...");

    SetForegroundWindow(app->hwndMain);
    TrackPopupMenu(hMenu, TPM_RIGHTBUTTON, screenPt.x, screenPt.y, 0, app->hwndMain, nullptr);
    DestroyMenu(hMenu);
}

static void ShowSwitchBlankContextMenu(AppState* app, POINT screenPt) {
    HMENU hMenu = CreatePopupMenu();
    std::wstring hdr = app->switchPos3.path.empty() ? L"Switch Position 3" : app->switchPos3.label;
    AppendMenuW(hMenu, MF_STRING | MF_GRAYED, 0, hdr.c_str());
    AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hMenu, MF_STRING, IDM_SWITCH3_SET, L"Set Program...");
    AppendMenuW(hMenu, MF_STRING | (app->switchPos3.path.empty() ? MF_GRAYED : 0), IDM_SWITCH3_RENAME, L"Rename...");
    AppendMenuW(hMenu, MF_STRING | (app->switchPos3.path.empty() ? MF_GRAYED : 0), IDM_SWITCH3_CLEAR, L"Clear");

    SetForegroundWindow(app->hwndMain);
    TrackPopupMenu(hMenu, TPM_RIGHTBUTTON, screenPt.x, screenPt.y, 0, app->hwndMain, nullptr);
    DestroyMenu(hMenu);
}

static void CenterPanelBottom(AppState* app) {
    app->anchorBottomCenter = true;
    GetBottomCenterPosition(app->hwndMain, app->panelWidth, app->posX, app->posY);
    SetWindowPos(app->hwndMain, nullptr, app->posX, app->posY, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
    RepositionOpenSubpanels(app);
    SaveConfig(app);
}

static void SavePanelStateSnapshot(AppState* app) {
    if (!app || app->savedIniPath.empty()) return;
    if (app->hwndMain && !IsIconic(app->hwndMain)) {
        RECT wr{};
        if (GetWindowRect(app->hwndMain, &wr)) {
            app->posX = wr.left;
            app->posY = wr.top;
        }
    }
    DeleteFileW(app->savedIniPath.c_str());
    SaveConfigToPath(app, app->savedIniPath.c_str());
    SaveConfig(app);
    TriggerActivityLed(app);
}

static void RestorePanelStateSnapshot(AppState* app) {
    if (!app || app->savedIniPath.empty()) return;
    if (GetFileAttributesW(app->savedIniPath.c_str()) == INVALID_FILE_ATTRIBUTES) return;

    if (app->hwndMain) {
        int res = MessageBoxW(
            app->hwndMain,
            L"Restore bbFrontPanel to your saved panel state?",
            L"Restore Saved State",
            MB_YESNO | MB_ICONQUESTION
        );
        if (res != IDYES) return;
    }

    CloseAllSubpanels(app);
    if (app->hwndCal) ShowWindow(app->hwndCal, SW_HIDE);

    if (LoadConfigFromPath(app, app->savedIniPath.c_str())) {
        SaveConfig(app);
        if (app->hwndMain) {
            if (IsIconic(app->hwndMain)) ShowWindow(app->hwndMain, SW_RESTORE);
            RelayoutAndResizePanel(app);
        }
        SyncBBLeanConnection(app);
        RefreshTheme(app);
        TriggerActivityLed(app);
    }
}

static void RestoreFrontPanelDefaults(AppState* app, bool askConfirm) {
    if (!app) return;
    if (askConfirm && app->hwndMain) {
        int res = MessageBoxW(
            app->hwndMain,
            L"Restore bbFrontPanel to its default CDE layout, workspace names, and position?",
            L"Restore Default Panel",
            MB_YESNO | MB_ICONQUESTION
        );
        if (res != IDYES) return;
    }

    CloseAllSubpanels(app);
    if (app->hwndCal) ShowWindow(app->hwndCal, SW_HIDE);

    for (auto& s : app->leftSlots) {
        if (s.hwndSub) {
            DisablePanelDropTarget(s.hwndSub);
            DestroyWindow(s.hwndSub);
            s.hwndSub = nullptr;
        }
        FreeSlotIcons(s);
    }
    for (auto& s : app->rightSlots) {
        if (s.hwndSub) {
            DisablePanelDropTarget(s.hwndSub);
            DestroyWindow(s.hwndSub);
            s.hwndSub = nullptr;
        }
        FreeSlotIcons(s);
    }
    FreeLaunchItemIcons(app->switchPos3);
    app->switchPos3.label.clear();
    app->switchPos3.path.clear();

    static const wchar_t* defWs[4] = { L"One", L"Two", L"Three", L"Four" };
    for (int i = 0; i < 4; ++i) {
        app->customWsNames[i] = defWs[i];
        app->wsNames[i] = defWs[i];
    }

    LoadDefaultsIfEmpty(app);
    DeleteFileW(app->iniPath.c_str());
    ComputeLayout(app);
    if (app->hwndMain) {
        if (IsIconic(app->hwndMain)) ShowWindow(app->hwndMain, SW_RESTORE);
        RelayoutAndResizePanel(app);
        CenterPanelBottom(app);
    }
    SyncBBLeanConnection(app);
    RefreshTheme(app);
    SaveConfig(app);
}

// ---------------------------------------------------------------------------
// Window Procedures
// ---------------------------------------------------------------------------
static LRESULT CALLBACK SubpanelWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    AppState* app = reinterpret_cast<AppState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
        return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
    if (!app) return DefWindowProcW(hwnd, msg, wParam, lParam);

    switch (msg) {
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT:
            PaintSubpanel(hwnd, app);
            return 0;
        case WM_DROPFILES:
            DndLog(L"SubpanelWndProc WM_DROPFILES hwnd=%p", static_cast<const void*>(hwnd));
            HandleDropFiles(app, reinterpret_cast<HDROP>(wParam), hwnd);
            return 0;
        case WM_MOUSEMOVE: {
            POINT pt{ static_cast<short>(LOWORD(lParam)), static_cast<short>(HIWORD(lParam)) };
            int nextHover = -2;
            RECT rc{};
            GetClientRect(hwnd, &rc);
            RECT closeBtn = { 4, 4, 20, SUBPANEL_TITLE_H };
            int instTop = 2 + SUBPANEL_TITLE_H + 4;
            RECT instRc = { 6, instTop, rc.right - 6, instTop + SUBPANEL_INSTALL_H };

            MainSlot* slotPtr = FindSlotBySubHwnd(app, hwnd);
            if (PtInRect(&closeBtn, pt)) {
                nextHover = -3;
            } else if (PtInRect(&instRc, pt)) {
                nextHover = -1;
            } else if (slotPtr) {
                int y = instRc.bottom + 6;
                int cnt = static_cast<int>(slotPtr->subItems.size());
                for (int i = 0; i < cnt; ++i) {
                    RECT ir = { 6, y, rc.right - 6, y + SUBPANEL_ITEM_H };
                    if (PtInRect(&ir, pt)) { nextHover = i; break; }
                    y += SUBPANEL_ITEM_H + 4;
                }
            }
            if (slotPtr && nextHover != slotPtr->subHoverItem) {
                slotPtr->subHoverItem = nextHover;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            TRACKMOUSEEVENT tme{ sizeof(tme), TME_LEAVE, hwnd, 0 };
            TrackMouseEvent(&tme);
            return 0;
        }
        case WM_MOUSELEAVE: {
            MainSlot* slotPtr = FindSlotBySubHwnd(app, hwnd);
            if (slotPtr && slotPtr->subHoverItem != -2) {
                slotPtr->subHoverItem = -2;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        }
        case WM_LBUTTONUP: {
            int side = -1, slotIdx = -1;
            MainSlot* slotPtr = FindSlotBySubHwnd(app, hwnd, &side, &slotIdx);
            if (!slotPtr) return 0;
            POINT pt{ static_cast<short>(LOWORD(lParam)), static_cast<short>(HIWORD(lParam)) };
            RECT rc{};
            GetClientRect(hwnd, &rc);
            RECT closeBtn = { 4, 4, 20, SUBPANEL_TITLE_H };
            if (PtInRect(&closeBtn, pt)) {
                CloseSlotSubpanel(app, slotPtr);
                return 0;
            }
            int instTop = 2 + SUBPANEL_TITLE_H + 4;
            RECT instRc = { 6, instTop, rc.right - 6, instTop + SUBPANEL_INSTALL_H };
            if (PtInRect(&instRc, pt)) {
                std::wstring chosen;
                if (BrowseForProgram(hwnd, chosen)) {
                    AddProgramToSlot(app, side, slotIdx, chosen, true, false);
                }
                return 0;
            }
            int y = instRc.bottom + 6;
            auto& items = slotPtr->subItems;
            for (size_t i = 0; i < items.size(); ++i) {
                RECT ir = { 6, y, rc.right - 6, y + SUBPANEL_ITEM_H };
                if (PtInRect(&ir, pt)) {
                    // Persistent CDE 1.2 subpanel: stays open until explicitly closed
                    LaunchTarget(app, items[i]);
                    return 0;
                }
                y += SUBPANEL_ITEM_H + 4;
            }
            return 0;
        }
        case WM_RBUTTONUP: {
            int side = -1, slotIdx = -1;
            MainSlot* slotPtr = FindSlotBySubHwnd(app, hwnd, &side, &slotIdx);
            if (!slotPtr) return 0;
            POINT pt{ static_cast<short>(LOWORD(lParam)), static_cast<short>(HIWORD(lParam)) };
            RECT rc{};
            GetClientRect(hwnd, &rc);
            RECT titleBar = { 2, 2, rc.right - 2, 2 + SUBPANEL_TITLE_H };
            if (PtInRect(&titleBar, pt)) {
                app->subContextSide = side;
                app->subContextSlot = slotIdx;
                app->subContextItem = -1;
                POINT spt = pt;
                ClientToScreen(hwnd, &spt);
                HMENU hMenu = CreatePopupMenu();
                AppendMenuW(hMenu, MF_STRING, IDM_SUB_CLOSE, L"Close");
                SetForegroundWindow(hwnd);
                TrackPopupMenu(hMenu, TPM_RIGHTBUTTON, spt.x, spt.y, 0, hwnd, nullptr);
                DestroyMenu(hMenu);
                return 0;
            }
            int y = 2 + SUBPANEL_TITLE_H + 4 + SUBPANEL_INSTALL_H + 6;
            auto& items = slotPtr->subItems;
            for (size_t i = 0; i < items.size(); ++i) {
                RECT ir = { 6, y, rc.right - 6, y + SUBPANEL_ITEM_H };
                if (PtInRect(&ir, pt)) {
                    app->subContextSide = side;
                    app->subContextSlot = slotIdx;
                    app->subContextItem = static_cast<int>(i);
                    POINT spt = pt;
                    ClientToScreen(hwnd, &spt);
                    HMENU hMenu = CreatePopupMenu();
                    AppendMenuW(hMenu, MF_STRING | MF_GRAYED, 0, items[i].label.c_str());
                    AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);
                    AppendMenuW(hMenu, MF_STRING, IDM_SUB_PROMOTE, L"Promote to Front Panel");
                    AppendMenuW(hMenu, MF_STRING, IDM_SUB_RENAME, L"Rename...");
                    AppendMenuW(hMenu, MF_STRING | (i == 0 ? MF_GRAYED : 0), IDM_SUB_MOVE_UP, L"Move Up");
                    AppendMenuW(hMenu, MF_STRING | (i + 1 >= items.size() ? MF_GRAYED : 0), IDM_SUB_MOVE_DOWN, L"Move Down");
                    AppendMenuW(hMenu, MF_STRING, IDM_SUB_REMOVE, L"Delete");
                    SetForegroundWindow(hwnd);
                    TrackPopupMenu(hMenu, TPM_RIGHTBUTTON, spt.x, spt.y, 0, hwnd, nullptr);
                    DestroyMenu(hMenu);
                    return 0;
                }
                y += SUBPANEL_ITEM_H + 4;
            }
            return 0;
        }
        case WM_COMMAND: {
            int side = app->subContextSide;
            int sIdx = app->subContextSlot;
            int iIdx = app->subContextItem;
            MainSlot* slotPtr = GetSlotPtr(app, side, sIdx);
            if (!slotPtr) return 0;

            if (LOWORD(wParam) == IDM_SUB_CLOSE) {
                CloseSlotSubpanel(app, slotPtr);
                return 0;
            }
            if (iIdx >= 0 && iIdx < static_cast<int>(slotPtr->subItems.size())) {
                auto& vec = slotPtr->subItems;
                if (LOWORD(wParam) == IDM_SUB_PROMOTE) {
                    // CDE Promote to Front Panel (fpcopymain):
                    // Keeps all items intact, sets chosen item as Front Panel control AND top subpanel entry.
                    EnsurePrimaryAtSubZero(slotPtr, false);
                    std::wstring promoPath = vec[static_cast<size_t>(iIdx)].path;
                    // Re-find in case EnsurePrimaryAtSubZero inserted previous primary at index 0
                    int curIdx = -1;
                    std::wstring promoLow = ToLowerW(promoPath);
                    for (size_t k = 0; k < vec.size(); ++k) {
                        if (ToLowerW(vec[k].path) == promoLow) { curIdx = static_cast<int>(k); break; }
                    }
                    if (curIdx >= 0) {
                        LaunchItem promoted = vec[static_cast<size_t>(curIdx)];
                        if (curIdx > 0) {
                            vec.erase(vec.begin() + curIdx);
                            vec.insert(vec.begin(), promoted);
                        }
                        FreeLaunchItemIcons(slotPtr->primary);
                        slotPtr->primary.label = promoted.label;
                        slotPtr->primary.path = promoted.path;
                        PopulateItemIcons(slotPtr->primary);

                        SaveConfig(app);
                        InvalidateRect(app->hwndMain, &slotPtr->iconRect, FALSE);
                        OpenOrUpdateSubpanel(app, side, sIdx);
                    }
                } else if (LOWORD(wParam) == IDM_SUB_RENAME) {
                    std::wstring name = vec[static_cast<size_t>(iIdx)].label;
                    if (PromptRenameDialog(app, L"Rename Item", name)) {
                        vec[static_cast<size_t>(iIdx)].label = name;
                        if (iIdx == 0 && ToLowerW(slotPtr->primary.path) == ToLowerW(vec[0].path)) {
                            slotPtr->primary.label = name;
                            InvalidateRect(app->hwndMain, &slotPtr->iconRect, FALSE);
                        }
                        SaveConfig(app);
                        InvalidateRect(hwnd, nullptr, FALSE);
                    }
                } else if (LOWORD(wParam) == IDM_SUB_MOVE_UP && iIdx > 0) {
                    std::swap(vec[static_cast<size_t>(iIdx)], vec[static_cast<size_t>(iIdx - 1)]);
                    if (iIdx == 1) {
                        FreeLaunchItemIcons(slotPtr->primary);
                        slotPtr->primary.label = vec[0].label;
                        slotPtr->primary.path = vec[0].path;
                        PopulateItemIcons(slotPtr->primary);
                        InvalidateRect(app->hwndMain, &slotPtr->iconRect, FALSE);
                    }
                    SaveConfig(app);
                    InvalidateRect(hwnd, nullptr, FALSE);
                } else if (LOWORD(wParam) == IDM_SUB_MOVE_DOWN && iIdx + 1 < static_cast<int>(vec.size())) {
                    std::swap(vec[static_cast<size_t>(iIdx)], vec[static_cast<size_t>(iIdx + 1)]);
                    if (iIdx == 0) {
                        FreeLaunchItemIcons(slotPtr->primary);
                        slotPtr->primary.label = vec[0].label;
                        slotPtr->primary.path = vec[0].path;
                        PopulateItemIcons(slotPtr->primary);
                        InvalidateRect(app->hwndMain, &slotPtr->iconRect, FALSE);
                    }
                    SaveConfig(app);
                    InvalidateRect(hwnd, nullptr, FALSE);
                } else if (LOWORD(wParam) == IDM_SUB_REMOVE) {
                    FreeLaunchItemIcons(vec[static_cast<size_t>(iIdx)]);
                    vec.erase(vec.begin() + iIdx);
                    if (iIdx == 0 && !vec.empty()) {
                        FreeLaunchItemIcons(slotPtr->primary);
                        slotPtr->primary.label = vec[0].label;
                        slotPtr->primary.path = vec[0].path;
                        PopulateItemIcons(slotPtr->primary);
                        InvalidateRect(app->hwndMain, &slotPtr->iconRect, FALSE);
                    }
                    SaveConfig(app);
                    OpenOrUpdateSubpanel(app, side, sIdx);
                }
            }
            return 0;
        }
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

static LRESULT CALLBACK CalendarWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    AppState* app = reinterpret_cast<AppState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
        return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
    if (!app) return DefWindowProcW(hwnd, msg, wParam, lParam);

    switch (msg) {
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT:
            PaintCalendarPopup(hwnd, app);
            return 0;
        case WM_LBUTTONUP: {
            POINT pt{ static_cast<short>(LOWORD(lParam)), static_cast<short>(HIWORD(lParam)) };
            if (PtInRect(&app->calPrevRect, pt)) {
                app->calViewMonth--;
                if (app->calViewMonth < 1) { app->calViewMonth = 12; app->calViewYear--; }
                InvalidateRect(hwnd, nullptr, FALSE);
            } else if (PtInRect(&app->calNextRect, pt)) {
                app->calViewMonth++;
                if (app->calViewMonth > 12) { app->calViewMonth = 1; app->calViewYear++; }
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        }
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

static LRESULT CALLBACK MainWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    AppState* app = reinterpret_cast<AppState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        app = reinterpret_cast<AppState*>(cs->lpCreateParams);
        app->hwndMain = hwnd;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(app));
        return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
    if (!app) return DefWindowProcW(hwnd, msg, wParam, lParam);

    if (msg == BB_RECONFIGURE || msg == BB_SETSTYLE || msg == BB_REDRAWGUI) {
        RefreshTheme(app);
        return 0;
    }
    if (msg == BB_EXITTYPE) {
        if (lParam == 1 || lParam == 2) {
            app->hBB = nullptr;
            app->bbRegistered = false;
            app->stickyCheckedForBB = false;
            app->bbRcPath.clear();
            app->hasBbRcTime = false;
            app->bbStylePath.clear();
            app->hasBbStyleTime = false;
            RefreshTheme(app);
        }
        return 0;
    }
    if (msg == BB_DESKTOPINFO) {
        HandleBBDesktopInfo(app, lParam);
        return 0;
    }
    if (msg == BB_WORKSPACE) {
        if (wParam == BBWS_SWITCHTODESK && lParam >= 0 && lParam < 4) {
            app->activeWorkspace = static_cast<int>(lParam);
            InvalidateRect(hwnd, &app->switchRect, FALSE);
        }
        SyncBBLeanWorkspaceNamesFromRc(app, true);
        return 0;
    }

    switch (msg) {
        case WM_ERASEBKGND:
            return 1;

        case WM_KEYDOWN:
            if (wParam == VK_ESCAPE) {
                TriggerShutdownDialog(hwnd);
                return 0;
            }
            break;

        case WM_DISPLAYCHANGE:
            if (app->anchorBottomCenter) {
                CenterPanelBottom(app);
            } else {
                RelayoutAndResizePanel(app);
            }
            return 0;

        case WM_SYSCOLORCHANGE:
        case WM_SETTINGCHANGE:
            RefreshTheme(app);
            if (msg == WM_SETTINGCHANGE && app->anchorBottomCenter && wParam == SPI_SETWORKAREA) {
                CenterPanelBottom(app);
            }
            return 0;

        case WM_SIZE:
            if (wParam == SIZE_MINIMIZED) {
                CloseAllSubpanels(app);
                if (app->hwndCal) ShowWindow(app->hwndCal, SW_HIDE);
            }
            return 0;

        case WM_MOVE:
            if (!IsIconic(hwnd)) {
                RepositionOpenSubpanels(app);
            }
            return 0;

        case WM_PAINT:
            PaintMainPanel(hwnd, app);
            return 0;

        case WM_NCHITTEST: {
            POINT pt{ static_cast<short>(LOWORD(lParam)), static_cast<short>(HIWORD(lParam)) };
            ScreenToClient(hwnd, &pt);
            HitTarget ht = HitTestMain(app, pt);
            if (ht.zone == HitZone::LeftHandle || ht.zone == HitZone::RightHandle) {
                return HTCAPTION;
            }
            return HTCLIENT;
        }

        case WM_NCRBUTTONUP: {
            if (wParam == HTCAPTION) {
                POINT spt{ static_cast<short>(LOWORD(lParam)), static_cast<short>(HIWORD(lParam)) };
                ShowMainContextMenu(app, spt);
                return 0;
            }
            break;
        }

        case WM_RBUTTONUP: {
            POINT pt{ static_cast<short>(LOWORD(lParam)), static_cast<short>(HIWORD(lParam)) };
            HitTarget ht = HitTestMain(app, pt);
            POINT spt = pt;
            ClientToScreen(hwnd, &spt);
            if (ht.zone == HitZone::SlotIcon || ht.zone == HitZone::SlotArrow) {
                ShowSlotContextMenu(app, ht.side, ht.index, spt);
            } else if (ht.zone == HitZone::WsBtn) {
                ShowWorkspaceContextMenu(app, ht.index, spt);
            } else if (ht.zone == HitZone::SwitchBlank) {
                ShowSwitchBlankContextMenu(app, spt);
            } else {
                ShowMainContextMenu(app, spt);
            }
            return 0;
        }

        case WM_MOUSEMOVE: {
            POINT pt{ static_cast<short>(LOWORD(lParam)), static_cast<short>(HIWORD(lParam)) };
            HitTarget ht = HitTestMain(app, pt);
            if (ht != app->hoverTarget) {
                app->hoverTarget = ht;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            if (!app->trackingMouse) {
                TRACKMOUSEEVENT tme{ sizeof(tme), TME_LEAVE, hwnd, 0 };
                TrackMouseEvent(&tme);
                app->trackingMouse = true;
            }
            return 0;
        }

        case WM_NOTIFY: {
            const auto* nmh = reinterpret_cast<const NMHDR*>(lParam);
            if (nmh && app->hwndTip && nmh->hwndFrom == app->hwndTip && nmh->code == TTN_GETDISPINFOW) {
                auto* ttdi = reinterpret_cast<NMTTDISPINFOW*>(lParam);
                POINT pt{};
                GetCursorPos(&pt);
                ScreenToClient(hwnd, &pt);
                HitTarget ht = HitTestMain(app, pt);
                app->tooltipBuf = GetTooltipTextForTarget(app, ht);
                DndLog(L"TTN_GETDISPINFOW zone=%d text=%s", static_cast<int>(ht.zone),
                       app->tooltipBuf.empty() ? L"(empty)" : app->tooltipBuf.c_str());
                ttdi->hinst = nullptr;
                if (app->tooltipBuf.empty()) {
                    ttdi->szText[0] = L'\0';
                    ttdi->lpszText = ttdi->szText;
                } else {
                    ttdi->lpszText = const_cast<wchar_t*>(app->tooltipBuf.c_str());
                }
                return 0;
            }
            break;
        }

        case WM_MOUSELEAVE:
            app->trackingMouse = false;
            if (app->hwndTip) {
                SendMessageW(app->hwndTip, TTM_POP, 0, 0);
            }
            if (app->hoverTarget.zone != HitZone::None || app->pressedTarget.zone != HitZone::None) {
                app->hoverTarget = HitTarget{};
                app->pressedTarget = HitTarget{};
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;

        case WM_LBUTTONDOWN: {
            if (app->hwndTip) {
                SendMessageW(app->hwndTip, TTM_POP, 0, 0);
            }
            POINT pt{ static_cast<short>(LOWORD(lParam)), static_cast<short>(HIWORD(lParam)) };
            app->pressedTarget = HitTestMain(app, pt);
            SetCapture(hwnd);
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }

        case WM_LBUTTONUP: {
            if (GetCapture() == hwnd) ReleaseCapture();
            POINT pt{ static_cast<short>(LOWORD(lParam)), static_cast<short>(HIWORD(lParam)) };
            HitTarget released = HitTestMain(app, pt);
            HitTarget clicked = (released == app->pressedTarget) ? released : HitTarget{};
            app->pressedTarget = HitTarget{};
            InvalidateRect(hwnd, nullptr, FALSE);

            if (clicked.zone == HitZone::WinMenuBtn) {
                POINT spt{ app->winMenuBtnRect.left, app->winMenuBtnRect.bottom };
                ClientToScreen(hwnd, &spt);
                ShowSystemMenu(hwnd, spt);
            } else if (clicked.zone == HitZone::MinimizeBtn) {
                CloseAllSubpanels(app);
                ShowWindow(app->hwndCal, SW_HIDE);
                ShowWindow(hwnd, SW_MINIMIZE);
            } else if (clicked.zone == HitZone::CalendarWidget) {
                ToggleCalendarPopup(app);
            } else if (clicked.zone == HitZone::LockBtn) {
                TriggerActivityLed(app);
                LockWorkStation();
            } else if (clicked.zone == HitZone::SwitchBlank) {
                if (!app->switchPos3.path.empty()) {
                    LaunchTarget(app, app->switchPos3);
                }
            } else if (clicked.zone == HitZone::ExitBtn) {
                TriggerShutdownDialog(hwnd);
            } else if (clicked.zone == HitZone::WsBtn) {
                SwitchWorkspace(app, clicked.index);
            } else if (clicked.zone == HitZone::SlotArrow) {
                MainSlot* slot = GetSlotPtr(app, clicked.side, clicked.index);
                if (slot) {
                    if (IsSubpanelOpen(*slot)) {
                        CloseSlotSubpanel(app, slot);
                    } else {
                        OpenOrUpdateSubpanel(app, clicked.side, clicked.index);
                    }
                }
            } else if (clicked.zone == HitZone::SlotIcon) {
                MainSlot* slot = GetSlotPtr(app, clicked.side, clicked.index);
                if (slot) LaunchTarget(app, slot->primary);
            }
            return 0;
        }

        case WM_EXITSIZEMOVE: {
            RECT wr{};
            GetWindowRect(hwnd, &wr);
            app->posX = wr.left;
            app->posY = wr.top;
            int bcX = 0, bcY = 0;
            GetBottomCenterPosition(hwnd, app->panelWidth, bcX, bcY);
            if (std::abs(wr.left - bcX) > 4 || std::abs(wr.top - bcY) > 4) {
                app->anchorBottomCenter = false;
            }
            SaveConfig(app);
            RepositionOpenSubpanels(app);
            return 0;
        }

        case WM_DROPFILES:
            DndLog(L"MainWndProc WM_DROPFILES");
            HandleDropFiles(app, reinterpret_cast<HDROP>(wParam), nullptr);
            return 0;

        case WM_APP_DROP_PATHS: {
            auto* pending = reinterpret_cast<PendingDrop*>(lParam);
            if (pending) {
                DndLog(L"MainWndProc WM_APP_DROP_PATHS count=%u", static_cast<unsigned>(pending->paths.size()));
                HandleDroppedPaths(app, pending->paths, pending->dropPt, pending->sourceSubHwnd);
                delete pending;
            }
            return 0;
        }

        case WM_APP_RESTORE_PANEL:
            if (IsIconic(hwnd)) ShowWindow(hwnd, SW_RESTORE);
            if (wParam == 1) {
                RestoreFrontPanelDefaults(app, false);
            } else {
                CenterPanelBottom(app);
            }
            SetForegroundWindow(hwnd);
            return 0;

        case WM_COMMAND: {
            switch (LOWORD(wParam)) {
                case IDM_RELOAD_THEME:
                    SyncBBLeanConnection(app);
                    RefreshTheme(app);
                    break;
                case IDM_TOGGLE_CDE_THEME:
                    app->useCdeColors = !app->useCdeColors;
                    SaveConfig(app);
                    RefreshTheme(app);
                    break;
                case IDM_TOGGLE_BB_STICKY:
                    if (app->hBB && IsWindow(app->hBB)) {
                        PostMessageW(app->hBB, BB_WORKSPACE, BBWS_TOGGLESTICKY, reinterpret_cast<LPARAM>(hwnd));
                    }
                    break;
                case IDM_SHOW_WINDOW_SYSMENU: {
                    POINT pt{ app->winMenuBtnRect.left, app->winMenuBtnRect.bottom };
                    ClientToScreen(hwnd, &pt);
                    ShowSystemMenu(hwnd, pt);
                    break;
                }
                case IDM_ADD_ICON_LEFT:
                    InsertSlotAt(app, 0, static_cast<int>(app->leftSlots.size()));
                    break;
                case IDM_DEL_ICON_LEFT:
                    if (!app->leftSlots.empty()) {
                        DeleteSlotAt(app, 0, static_cast<int>(app->leftSlots.size()) - 1);
                    }
                    break;
                case IDM_ADD_ICON_RIGHT:
                    InsertSlotAt(app, 1, static_cast<int>(app->rightSlots.size()));
                    break;
                case IDM_DEL_ICON_RIGHT:
                    if (!app->rightSlots.empty()) {
                        DeleteSlotAt(app, 1, static_cast<int>(app->rightSlots.size()) - 1);
                    }
                    break;
                case IDM_MINIMIZE_PANEL:
                    CloseAllSubpanels(app);
                    if (app->hwndCal) ShowWindow(app->hwndCal, SW_HIDE);
                    ShowWindow(hwnd, SW_MINIMIZE);
                    break;
                case IDM_RESET_POS:
                    if (app->anchorBottomCenter) {
                        app->anchorBottomCenter = false;
                        SaveConfig(app);
                    } else {
                        CenterPanelBottom(app);
                    }
                    break;
                case IDM_SAVE_STATE:
                    SavePanelStateSnapshot(app);
                    break;
                case IDM_RESTORE_SAVED_STATE:
                    RestorePanelStateSnapshot(app);
                    break;
                case IDM_RESTORE_PANEL:
                    RestoreFrontPanelDefaults(app, true);
                    break;
                case IDM_EXIT_PANEL:
                    DestroyWindow(hwnd);
                    break;

                case IDM_SLOT_TOGGLE_SUBPANEL: {
                    MainSlot* slot = GetSlotPtr(app, app->ctxSlotSide, app->ctxSlotIndex);
                    if (slot) {
                        slot->hasSubpanel = !slot->hasSubpanel;
                        if (slot->hasSubpanel) {
                            EnsurePrimaryAtSubZero(slot, true);
                        } else {
                            CloseSlotSubpanel(app, slot);
                        }
                        SyncPanelTooltips(app);
                        SaveConfig(app);
                        InvalidateRect(hwnd, &slot->arrowRect, FALSE);
                    }
                    break;
                }
                case IDM_SLOT_MOVE_LEFT: {
                    int side = app->ctxSlotSide;
                    int idx = app->ctxSlotIndex;
                    auto& vec = (side == 0) ? app->leftSlots : app->rightSlots;
                    if (idx > 0 && idx < static_cast<int>(vec.size())) {
                        std::swap(vec[static_cast<size_t>(idx)], vec[static_cast<size_t>(idx - 1)]);
                        ComputeLayout(app);
                        RepositionOpenSubpanels(app);
                        SaveConfig(app);
                        InvalidateRect(hwnd, nullptr, FALSE);
                    }
                    break;
                }
                case IDM_SLOT_MOVE_RIGHT: {
                    int side = app->ctxSlotSide;
                    int idx = app->ctxSlotIndex;
                    auto& vec = (side == 0) ? app->leftSlots : app->rightSlots;
                    if (idx >= 0 && idx + 1 < static_cast<int>(vec.size())) {
                        std::swap(vec[static_cast<size_t>(idx)], vec[static_cast<size_t>(idx + 1)]);
                        ComputeLayout(app);
                        RepositionOpenSubpanels(app);
                        SaveConfig(app);
                        InvalidateRect(hwnd, nullptr, FALSE);
                    }
                    break;
                }
                case IDM_SLOT_ADD_ICON:
                    InsertSlotAt(app, app->ctxSlotSide, app->ctxSlotIndex + 1);
                    break;
                case IDM_SLOT_DELETE_ICON:
                    DeleteSlotAt(app, app->ctxSlotSide, app->ctxSlotIndex);
                    break;
                case IDM_SLOT_SET_PROGRAM: {
                    std::wstring chosen;
                    if (BrowseForProgram(hwnd, chosen)) {
                        AddProgramToSlot(app, app->ctxSlotSide, app->ctxSlotIndex, chosen, false, false);
                    }
                    break;
                }
                case IDM_SLOT_RENAME: {
                    MainSlot* slot = GetSlotPtr(app, app->ctxSlotSide, app->ctxSlotIndex);
                    if (slot && !slot->primary.path.empty()) {
                        std::wstring name = slot->primary.label;
                        if (PromptRenameDialog(app, L"Rename Icon", name)) {
                            slot->primary.label = name;
                            if (!slot->subItems.empty() &&
                                ToLowerW(slot->subItems[0].path) == ToLowerW(slot->primary.path)) {
                                slot->subItems[0].label = name;
                            }
                            SaveConfig(app);
                            InvalidateRect(hwnd, &slot->iconRect, FALSE);
                            if (IsSubpanelOpen(*slot)) {
                                InvalidateRect(slot->hwndSub, nullptr, FALSE);
                            }
                        }
                    }
                    break;
                }
                case IDM_SLOT_CLEAR_ICON: {
                    MainSlot* slot = GetSlotPtr(app, app->ctxSlotSide, app->ctxSlotIndex);
                    if (slot) {
                        FreeLaunchItemIcons(slot->primary);
                        slot->primary.label.clear();
                        slot->primary.path.clear();
                        SaveConfig(app);
                        InvalidateRect(hwnd, &slot->iconRect, FALSE);
                        if (IsSubpanelOpen(*slot)) {
                            InvalidateRect(slot->hwndSub, nullptr, FALSE);
                        }
                    }
                    break;
                }
                case IDM_WS_RENAME: {
                    if (app->ctxWsIndex >= 0 && app->ctxWsIndex < 4) {
                        std::wstring name = app->wsNames[app->ctxWsIndex];
                        if (PromptRenameDialog(app, L"Rename Workspace", name)) {
                            app->wsNames[app->ctxWsIndex] = name;
                            if (app->hBB && IsWindow(app->hBB)) {
                                WriteBBLeanWorkspaceNamesToRc(app);
                            } else {
                                app->customWsNames[app->ctxWsIndex] = name;
                                SaveConfig(app);
                            }
                            InvalidateRect(hwnd, &app->switchRect, FALSE);
                        }
                    }
                    break;
                }
                case IDM_SWITCH3_SET: {
                    std::wstring chosen;
                    if (BrowseForProgram(hwnd, chosen)) {
                        FreeLaunchItemIcons(app->switchPos3);
                        app->switchPos3.path = chosen;
                        app->switchPos3.label = DeriveLabelForItem(chosen);
                        PopulateItemIcons(app->switchPos3);
                        SaveConfig(app);
                        InvalidateRect(hwnd, &app->switchBlankRect, FALSE);
                    }
                    break;
                }
                case IDM_SWITCH3_RENAME: {
                    if (!app->switchPos3.path.empty()) {
                        std::wstring name = app->switchPos3.label;
                        if (PromptRenameDialog(app, L"Rename Switch Control", name)) {
                            app->switchPos3.label = name;
                            SaveConfig(app);
                            InvalidateRect(hwnd, &app->switchBlankRect, FALSE);
                        }
                    }
                    break;
                }
                case IDM_SWITCH3_CLEAR: {
                    FreeLaunchItemIcons(app->switchPos3);
                    app->switchPos3.label.clear();
                    app->switchPos3.path.clear();
                    SaveConfig(app);
                    InvalidateRect(hwnd, &app->switchBlankRect, FALSE);
                    break;
                }
            }
            return 0;
        }

        case WM_TIMER:
            if (wParam == TIMER_CLOCK) {
                InvalidateRect(hwnd, &app->clockRect, FALSE);
                InvalidateRect(hwnd, &app->calendarRect, FALSE);
            } else if (wParam == TIMER_ACTIVITY) {
                app->activityBusy = false;
                KillTimer(hwnd, TIMER_ACTIVITY);
                InvalidateRect(hwnd, &app->activityRect, FALSE);
            } else if (wParam == TIMER_BB_CHECK) {
                SyncBBLeanConnection(app);
            }
            return 0;

        case WM_COPYDATA: {
            const auto* cds = reinterpret_cast<const COPYDATASTRUCT*>(lParam);
            if (cds && (cds->dwData == BB_BROADCAST || cds->dwData == 0) && cds->lpData && cds->cbData > 0) {
                std::string msgStr(static_cast<const char*>(cds->lpData), cds->cbData);
                std::string low = ToLowerA(msgStr);
                for (int i = 0; i < 4; ++i) {
                    char target1[32]{}, target2[32]{};
                    std::snprintf(target1, sizeof(target1), "workspace%d", i + 1);
                    std::snprintf(target2, sizeof(target2), "switchtoworkspace_%d", i + 1);
                    if (low.find(target1) != std::string::npos || low.find(target2) != std::string::npos) {
                        app->activeWorkspace = i;
                        InvalidateRect(hwnd, &app->switchRect, FALSE);
                        break;
                    }
                }
            }
            return 0;
        }

        case WM_DESTROY: {
            KillTimer(hwnd, TIMER_CLOCK);
            KillTimer(hwnd, TIMER_BB_CHECK);
            if (app->bbRegistered && app->hBB && IsWindow(app->hBB)) {
                RegisterBBMessages(app, false);
            }
            RECT wr{};
            if (!IsIconic(hwnd) && GetWindowRect(hwnd, &wr)) {
                app->posX = wr.left;
                app->posY = wr.top;
            }
            SaveConfig(app);
            DisablePanelDropTarget(hwnd);
            for (auto& s : app->leftSlots) {
                if (s.hwndSub) {
                    DisablePanelDropTarget(s.hwndSub);
                    DestroyWindow(s.hwndSub);
                    s.hwndSub = nullptr;
                }
                FreeSlotIcons(s);
            }
            for (auto& s : app->rightSlots) {
                if (s.hwndSub) {
                    DisablePanelDropTarget(s.hwndSub);
                    DestroyWindow(s.hwndSub);
                    s.hwndSub = nullptr;
                }
                FreeSlotIcons(s);
            }
            FreeLaunchItemIcons(app->switchPos3);
            if (app->hFontMain) DeleteObject(app->hFontMain);
            if (app->hFontSmall) DeleteObject(app->hFontSmall);
            if (app->hFontBold) DeleteObject(app->hFontBold);
            if (app->hFontCalDay) DeleteObject(app->hFontCalDay);

            PostQuitMessage(0);
            return 0;
        }
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

static bool IsDirectoryWritable(const std::wstring& dir) {
    std::wstring probe = dir + L"\\.bbfrontpanel_probe.tmp";
    HANDLE h = CreateFileW(probe.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                           FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, nullptr);
    if (h != INVALID_HANDLE_VALUE) {
        CloseHandle(h);
        return true;
    }
    return false;
}

static std::wstring ResolveIniPath(const std::wstring& exeDir) {
    if (IsDirectoryWritable(exeDir)) {
        return exeDir + L"\\bbFrontPanel.ini";
    }
    wchar_t appData[MAX_PATH]{};
    DWORD n = GetEnvironmentVariableW(L"APPDATA", appData, MAX_PATH);
    if (n > 0 && n < MAX_PATH) {
        std::wstring cfgDir = std::wstring(appData) + L"\\bbFrontPanel";
        CreateDirectoryW(cfgDir.c_str(), nullptr);
        return cfgDir + L"\\bbFrontPanel.ini";
    }
    return exeDir + L"\\bbFrontPanel.ini";
}

// ---------------------------------------------------------------------------
// Application Entry Point
// ---------------------------------------------------------------------------
int WINAPI WinMain(HINSTANCE hInst, HINSTANCE, LPSTR lpCmdLine, int nCmdShow) {
    std::string cmd = lpCmdLine ? ToLowerA(lpCmdLine) : std::string();
    bool cliRestore = (cmd.find("--restore") != std::string::npos || cmd.find("/restore") != std::string::npos);
    bool cliReset = (cmd.find("--reset") != std::string::npos || cmd.find("/reset") != std::string::npos);

    HWND existing = FindWindowW(L"bbFrontPanelClass", nullptr);
    if (existing && IsWindow(existing)) {
        PostMessageW(existing, WM_APP_RESTORE_PANEL, cliReset ? 1 : 0, 0);
        return 0;
    }

    struct ComGdiGuard {
        HRESULT oleHr = E_FAIL;
        bool oleInit = false;
        ULONG_PTR gdiToken = 0;
        ComGdiGuard() {
            oleHr = OleInitialize(nullptr);
            oleInit = (oleHr == S_OK || oleHr == S_FALSE);
            Gdiplus::GdiplusStartupInput gdiInput;
            Gdiplus::GdiplusStartup(&gdiToken, &gdiInput, nullptr);
        }
        ~ComGdiGuard() {
            if (gdiToken) Gdiplus::GdiplusShutdown(gdiToken);
            if (oleInit) OleUninitialize();
        }
    } comGdiGuard;

    INITCOMMONCONTROLSEX icc{ sizeof(icc), ICC_WIN95_CLASSES | ICC_BAR_CLASSES };
    BOOL iccOk = InitCommonControlsEx(&icc);

    AppState app{};
    app.hInst = hInst;

    wchar_t modPath[MAX_PATH]{};
    GetModuleFileNameW(nullptr, modPath, MAX_PATH);
    std::wstring fullExe(modPath);
    size_t slash = fullExe.find_last_of(L"\\/");
    app.exeDir = (slash == std::wstring::npos) ? L"." : fullExe.substr(0, slash);
    app.iniPath = ResolveIniPath(app.exeDir);
    InitDndLogPath(app.iniPath);
    DndLog(L"Startup exe=%s OleInitialize hr=0x%08X icc=%d",
           modPath, static_cast<unsigned>(comGdiGuard.oleHr), iccOk ? 1 : 0);
    if (app.iniPath.size() >= 4 && _wcsicmp(app.iniPath.c_str() + app.iniPath.size() - 4, L".ini") == 0) {
        app.savedIniPath = app.iniPath.substr(0, app.iniPath.size() - 4) + L".saved.ini";
    } else {
        app.savedIniPath = app.iniPath + L".saved.ini";
    }

    if (cliReset) {
        DeleteFileW(app.iniPath.c_str());
    }
    LoadConfig(&app);
    ComputeLayout(&app);

    WNDCLASSEXW wcMain{};
    wcMain.cbSize = sizeof(wcMain);
    wcMain.lpfnWndProc = MainWndProc;
    wcMain.hInstance = hInst;
    wcMain.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wcMain.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    wcMain.lpszClassName = L"bbFrontPanelClass";
    if (!RegisterClassExW(&wcMain)) return 1;

    WNDCLASSEXW wcSub{};
    wcSub.cbSize = sizeof(wcSub);
    wcSub.lpfnWndProc = SubpanelWndProc;
    wcSub.hInstance = hInst;
    wcSub.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wcSub.lpszClassName = L"bbFrontPanelSubpanelClass";
    if (!RegisterClassExW(&wcSub)) return 1;

    WNDCLASSEXW wcCal{};
    wcCal.cbSize = sizeof(wcCal);
    wcCal.lpfnWndProc = CalendarWndProc;
    wcCal.hInstance = hInst;
    wcCal.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wcCal.lpszClassName = L"bbFrontPanelCalendarClass";
    if (!RegisterClassExW(&wcCal)) return 1;

    WNDCLASSEXW wcRename{};
    wcRename.cbSize = sizeof(wcRename);
    wcRename.lpfnWndProc = RenameWndProc;
    wcRename.hInstance = hInst;
    wcRename.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wcRename.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
    wcRename.lpszClassName = L"bbFrontPanelRenameClass";
    if (!RegisterClassExW(&wcRename)) return 1;

    int vLeft = GetSystemMetrics(SM_XVIRTUALSCREEN);
    int vTop = GetSystemMetrics(SM_YVIRTUALSCREEN);
    int vW = GetSystemMetrics(SM_CXVIRTUALSCREEN);
    int vH = GetSystemMetrics(SM_CYVIRTUALSCREEN);

    if (cliRestore || cliReset) {
        app.anchorBottomCenter = true;
    }

    if (app.anchorBottomCenter ||
        app.posX < vLeft || app.posX > vLeft + vW - 40 ||
        app.posY < vTop  || app.posY > vTop + vH - 40) {
        GetBottomCenterPosition(nullptr, app.panelWidth, app.posX, app.posY);
    }

    app.theme = app.useCdeColors ? BuildCdeClassicTheme() : BuildWindowsTheme();
    RebuildFonts(&app);

    // Borderless normal window with WS_EX_APPWINDOW so bbLeanBar displays "bbFrontPanel" cleanly
    HWND hwndMain = CreateWindowExW(
        WS_EX_APPWINDOW,
        L"bbFrontPanelClass",
        L"bbFrontPanel",
        WS_POPUP | WS_MINIMIZEBOX | WS_SYSMENU,
        app.posX, app.posY, app.panelWidth, PANEL_HEIGHT,
        nullptr, nullptr, hInst, &app
    );
    if (!hwndMain) return 1;
    SetWindowTextW(hwndMain, L"bbFrontPanel");

    app.hwndTip = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_TOOLWINDOW,
        TOOLTIPS_CLASSW,
        nullptr,
        WS_POPUP | TTS_NOPREFIX | TTS_ALWAYSTIP,
        CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT,
        hwndMain, nullptr, hInst, nullptr
    );
    if (app.hwndTip) {
        SendMessageW(app.hwndTip, TTM_SETMAXTIPWIDTH, 0, 320);
        SendMessageW(app.hwndTip, TTM_SETDELAYTIME, TTDT_INITIAL, 350);
        SendMessageW(app.hwndTip, TTM_SETDELAYTIME, TTDT_RESHOW, 150);
        SendMessageW(app.hwndTip, TTM_SETDELAYTIME, TTDT_AUTOPOP, 6000);
        SyncPanelTooltips(&app);
        DndLog(L"hwndTip=%p tools=%d", static_cast<const void*>(app.hwndTip),
               static_cast<int>(SendMessageW(app.hwndTip, TTM_GETTOOLCOUNT, 0, 0)));
    } else {
        DndLog(L"hwndTip creation failed err=%u", static_cast<unsigned>(GetLastError()));
    }

    app.hwndCal = CreateWindowExW(
        WS_EX_TOOLWINDOW | WS_EX_TOPMOST,
        L"bbFrontPanelCalendarClass",
        L"bbFrontPanelCalendar",
        WS_POPUP,
        0, 0, 216, 186,
        hwndMain, nullptr, hInst, &app
    );

    EnablePanelDropTarget(&app, hwndMain, false);

    SyncBBLeanConnection(&app);
    RefreshTheme(&app);

    SetTimer(hwndMain, TIMER_CLOCK, 1000, nullptr);
    SetTimer(hwndMain, TIMER_BB_CHECK, 1500, nullptr);

    ShowWindow(hwndMain, nCmdShow);
    UpdateWindow(hwndMain);

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return static_cast<int>(msg.wParam);
}
