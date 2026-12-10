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
//   x86_64-w64-mingw32-g++ -O2 -Wall -std=c++17 -DUNICODE -D_UNICODE bbFrontPanel.cpp -o bbFrontPanel.exe -mwindows -static -static-libgcc -static-libstdc++ -lgdi32 -lshell32 -lpsapi -lcomdlg32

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
#include <shellapi.h>
#include <psapi.h>
#include <commdlg.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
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
#endif

// ---------------------------------------------------------------------------
// Blackbox for Windows (bbLean) Message Constants
// ---------------------------------------------------------------------------
static constexpr UINT BB_REGISTERMESSAGE   = 10101;
static constexpr UINT BB_UNREGISTERMESSAGE = 10102;
static constexpr UINT BB_RECONFIGURE       = 10103;
static constexpr UINT BB_WORKSPACE         = 10303;
static constexpr UINT BB_DESKTOPINFO       = 10306;
static constexpr UINT BB_SETSTICKY         = 10308;
static constexpr UINT BB_BROADCAST         = 10901;

static constexpr WPARAM BBWS_SWITCHTODESK  = 4;

// Context menu command IDs
enum {
    IDM_RELOAD_THEME = 1001,
    IDM_ADD_PROGRAM,
    IDM_MINIMIZE_PANEL,
    IDM_RESET_POS,
    IDM_EXIT_PANEL,
    IDM_SUB_PROMOTE = 2001,
    IDM_SUB_REMOVE
};

// Timer IDs
enum {
    TIMER_CLOCK    = 1,
    TIMER_ACTIVITY = 2,
    TIMER_BB_CHECK = 3
};

// Layout geometry (Solaris CDE Front Panel structure)
static constexpr int PANEL_WIDTH        = 756;
static constexpr int PANEL_HEIGHT       = 86;
static constexpr int HANDLE_WIDTH       = 16;
static constexpr int SLOT_COUNT         = 6; // 2 in Left Block + 4 in Right Block
static constexpr int SUBPANEL_WIDTH     = 232;
static constexpr int SUBPANEL_INSTALL_H = 40;
static constexpr int SUBPANEL_ITEM_H    = 44;

// ---------------------------------------------------------------------------
// Data Structures
// ---------------------------------------------------------------------------
struct LaunchItem {
    std::wstring label;
    std::wstring path;
    HICON hIcon48 = nullptr;
    HICON hIcon32 = nullptr;
};

struct MainSlot {
    LaunchItem primary;
    std::vector<LaunchItem> subItems;
    RECT arrowRect{};
    RECT iconRect{};
};

struct SurfaceStyle {
    COLORREF color = RGB(240, 240, 240);
    COLORREF colorTo = RGB(240, 240, 240);
    bool gradient = false;
    bool horizontal = false;
    bool sunken = false;
    bool flat = true;
};

struct ThemePalette {
    SurfaceStyle panel;
    SurfaceStyle well;
    SurfaceStyle button;
    SurfaceStyle buttonPressed;
    SurfaceStyle activeWs;

    COLORREF panelText = RGB(20, 20, 24);
    COLORREF activeWsText = RGB(255, 255, 255);
    COLORREF borderColor = RGB(160, 160, 168);
    COLORREF calBannerBg = RGB(0, 102, 204);
    COLORREF calBannerText = RGB(255, 255, 255);
    COLORREF calPageBg = RGB(250, 250, 252);
    COLORREF calPageText = RGB(20, 22, 30);
    COLORREF clockFaceBg = RGB(245, 246, 250);
    COLORREF clockHands = RGB(24, 26, 34);
    COLORREF ledOn = RGB(76, 209, 100);
    COLORREF ledOff = RGB(78, 86, 82);

    std::wstring fontName = L"Segoe UI";
    bool usingBBLean = false;
};

enum class HitZone {
    None = 0,
    LeftHandle,
    RightHandle,
    MinimizeBtn,
    ClockWidget,
    CalendarWidget,
    LockBtn,
    ExitBtn,
    WsBtn0,
    WsBtn1,
    WsBtn2,
    WsBtn3,
    SlotIcon0,
    SlotIcon1,
    SlotIcon2,
    SlotIcon3,
    SlotIcon4,
    SlotIcon5,
    SlotArrow0,
    SlotArrow1,
    SlotArrow2,
    SlotArrow3,
    SlotArrow4,
    SlotArrow5
};

// Cross-process DesktopInfo mirror (compatible with 64-bit bbLean BBApi.h)
struct BBDesktopInfo64 {
    char name[32];
    BOOL isCurrent;
    int number;
    int DeskX;
    int DeskY;
};

struct AppState {
    HWND hwndMain = nullptr;
    HWND hwndSub = nullptr;
    HWND hwndCal = nullptr;

    HWND hBB = nullptr;
    bool bbRegistered = false;
    UINT bbMessages[5] = { BB_RECONFIGURE, BB_WORKSPACE, BB_DESKTOPINFO, BB_BROADCAST, 0 };

    ThemePalette theme{};

    int posX = -1;
    int posY = -1;
    int activeWorkspace = 0; // 0..3
    std::wstring wsNames[4] = { L"One", L"Two", L"Three", L"Four" };

    MainSlot slots[SLOT_COUNT];
    int openSubpanelIndex = -1;
    int subContextSlot = -1;
    int subContextItem = -1;
    int subHoverItem = -2; // -1 = Install Icon, >=0 = item index

    HitZone hoverZone = HitZone::None;
    HitZone pressedZone = HitZone::None;
    bool trackingMouse = false;
    bool activityBusy = false;

    RECT minBtnRect{};
    RECT clockRect{};
    RECT calendarRect{};
    RECT switchRect{};
    RECT lockRect{};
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
    st.gradient = (low.find("gradient") != std::string::npos);
    st.horizontal = (low.find("horizontal") != std::string::npos);
    st.sunken = (low.find("sunken") != std::string::npos);
    st.flat = (low.find("flat") != std::string::npos);
    if (low.find("raised") != std::string::npos) {
        st.sunken = false;
        st.flat = false;
    }
    if (low.find("solid") != std::string::npos && !st.gradient) {
        st.gradient = false;
    }
}

// ---------------------------------------------------------------------------
// Pure-GDI Surface, Gradient & Bevel Drawing Helpers
// ---------------------------------------------------------------------------
static void FillSolidRect(HDC hdc, const RECT& rc, COLORREF color) {
    HBRUSH br = CreateSolidBrush(color);
    FillRect(hdc, &rc, br);
    DeleteObject(br);
}

static void FillGradientRect(HDC hdc, const RECT& rc, COLORREF c1, COLORREF c2, bool horizontal) {
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;
    if (w <= 0 || h <= 0) return;

    if (c1 == c2) {
        FillSolidRect(hdc, rc, c1);
        return;
    }

    int steps = horizontal ? w : h;
    for (int i = 0; i < steps; ++i) {
        double t = (steps <= 1) ? 0.0 : static_cast<double>(i) / static_cast<double>(steps - 1);
        COLORREF col = MixColor(c1, c2, t);
        RECT slice = horizontal
            ? RECT{ rc.left + i, rc.top, rc.left + i + 1, rc.bottom }
            : RECT{ rc.left, rc.top + i, rc.right, rc.top + i + 1 };
        FillSolidRect(hdc, slice, col);
    }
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
                              COLORREF borderCol, bool forcePressed = false, bool drawBorder = true) {
    if (st.gradient) {
        FillGradientRect(hdc, rc, st.color, st.colorTo, st.horizontal);
    } else {
        FillSolidRect(hdc, rc, st.color);
    }

    if (drawBorder) {
        DrawBorderRect(hdc, rc, borderCol);
    }

    if (!st.flat || forcePressed) {
        RECT inner = drawBorder
            ? RECT{ rc.left + 1, rc.top + 1, rc.right - 1, rc.bottom - 1 }
            : rc;
        COLORREF mid = MixColor(st.color, st.colorTo, 0.5);
        DrawBevelEdge(hdc, inner, !(st.sunken || forcePressed), mid);
    }
}

// ---------------------------------------------------------------------------
// Theme Management: Native Windows Theme & bbLean Style Reader
// ---------------------------------------------------------------------------
static ThemePalette BuildWindowsTheme() {
    ThemePalette t{};
    t.usingBBLean = false;

    // Detect Windows 10/11 Light vs Dark mode & Accent Color
    DWORD appsLight = 1;
    DWORD sysLight = 1;
    bool hasPersonalize = ReadRegDword(HKEY_CURRENT_USER,
        L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
        L"AppsUseLightTheme", appsLight);
    ReadRegDword(HKEY_CURRENT_USER,
        L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
        L"SystemUsesLightTheme", sysLight);

    DWORD accentAbgr = 0;
    bool hasAccent = ReadRegDword(HKEY_CURRENT_USER,
        L"Software\\Microsoft\\Windows\\DWM", L"AccentColor", accentAbgr);
    COLORREF accent = hasAccent
        ? RGB(accentAbgr & 0xFF, (accentAbgr >> 8) & 0xFF, (accentAbgr >> 16) & 0xFF)
        : GetSysColor(COLOR_HIGHLIGHT);

    // Get Windows UI font via NONCLIENTMETRICS
    NONCLIENTMETRICSW ncm{};
    ncm.cbSize = sizeof(ncm);
    if (SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0) && ncm.lfMessageFont.lfFaceName[0]) {
        t.fontName = ncm.lfMessageFont.lfFaceName;
    } else {
        t.fontName = L"Segoe UI";
    }

    bool isDark = hasPersonalize && (appsLight == 0 || sysLight == 0);
    if (isDark) {
        t.panel.color = RGB(36, 37, 42);
        t.panel.colorTo = RGB(36, 37, 42);
        t.panel.flat = true;

        t.well.color = RGB(26, 27, 31);
        t.well.colorTo = RGB(26, 27, 31);
        t.well.sunken = true;
        t.well.flat = false;

        t.button.color = RGB(52, 54, 61);
        t.button.colorTo = RGB(45, 47, 54);
        t.button.gradient = true;
        t.button.flat = false;

        t.buttonPressed.color = RGB(32, 33, 38);
        t.buttonPressed.colorTo = RGB(32, 33, 38);
        t.buttonPressed.sunken = true;
        t.buttonPressed.flat = false;

        t.activeWs.color = accent;
        t.activeWs.colorTo = ScaleColor(accent, 0.85);
        t.activeWs.gradient = true;
        t.activeWs.sunken = true;
        t.activeWs.flat = false;

        t.panelText = RGB(240, 242, 246);
        t.activeWsText = (ColorLuminance(accent) > 140) ? RGB(18, 20, 24) : RGB(255, 255, 255);
        t.borderColor = RGB(72, 74, 82);
        t.calBannerBg = accent;
        t.calBannerText = t.activeWsText;
        t.calPageBg = RGB(44, 46, 52);
        t.calPageText = RGB(240, 242, 246);
        t.clockFaceBg = RGB(48, 50, 56);
        t.clockHands = RGB(236, 238, 244);
    } else if (hasPersonalize) {
        // Windows 10/11 Light Theme
        t.panel.color = RGB(240, 242, 246);
        t.panel.colorTo = RGB(232, 235, 241);
        t.panel.gradient = true;
        t.panel.flat = true;

        t.well.color = RGB(224, 227, 234);
        t.well.colorTo = RGB(224, 227, 234);
        t.well.sunken = true;
        t.well.flat = false;

        t.button.color = RGB(252, 253, 255);
        t.button.colorTo = RGB(238, 240, 245);
        t.button.gradient = true;
        t.button.flat = false;

        t.buttonPressed.color = RGB(214, 218, 226);
        t.buttonPressed.colorTo = RGB(214, 218, 226);
        t.buttonPressed.sunken = true;
        t.buttonPressed.flat = false;

        t.activeWs.color = accent;
        t.activeWs.colorTo = ScaleColor(accent, 0.88);
        t.activeWs.gradient = true;
        t.activeWs.sunken = true;
        t.activeWs.flat = false;

        t.panelText = RGB(24, 26, 32);
        t.activeWsText = (ColorLuminance(accent) > 140) ? RGB(18, 20, 24) : RGB(255, 255, 255);
        t.borderColor = RGB(182, 186, 196);
        t.calBannerBg = accent;
        t.calBannerText = t.activeWsText;
        t.calPageBg = RGB(255, 255, 255);
        t.calPageText = RGB(22, 24, 30);
        t.clockFaceBg = RGB(255, 255, 255);
        t.clockHands = RGB(24, 26, 34);
    } else {
        // Classic Windows SysColors fallback
        COLORREF face = GetSysColor(COLOR_BTNFACE);
        COLORREF text = GetSysColor(COLOR_BTNTEXT);
        COLORREF hilite = GetSysColor(COLOR_HIGHLIGHT);
        COLORREF hiliteText = GetSysColor(COLOR_HIGHLIGHTTEXT);

        t.panel.color = face;
        t.panel.colorTo = face;
        t.panel.flat = false;

        t.well.color = ScaleColor(face, 0.88);
        t.well.colorTo = t.well.color;
        t.well.sunken = true;
        t.well.flat = false;

        t.button.color = face;
        t.button.colorTo = face;
        t.button.flat = false;

        t.buttonPressed.color = ScaleColor(face, 0.84);
        t.buttonPressed.colorTo = t.buttonPressed.color;
        t.buttonPressed.sunken = true;
        t.buttonPressed.flat = false;

        t.activeWs.color = hilite;
        t.activeWs.colorTo = hilite;
        t.activeWs.sunken = true;
        t.activeWs.flat = false;

        t.panelText = text;
        t.activeWsText = hiliteText;
        t.borderColor = GetSysColor(COLOR_3DSHADOW);
        t.calBannerBg = hilite;
        t.calBannerText = hiliteText;
        t.calPageBg = GetSysColor(COLOR_WINDOW);
        t.calPageText = GetSysColor(COLOR_WINDOWTEXT);
        t.clockFaceBg = GetSysColor(COLOR_WINDOW);
        t.clockHands = GetSysColor(COLOR_WINDOWTEXT);
    }

    t.ledOn = RGB(76, 209, 100);
    t.ledOff = ColorLuminance(t.panel.color) > 128 ? RGB(155, 162, 160) : RGB(68, 76, 72);
    return t;
}

static std::wstring ResolveBBPath(const std::wstring& bbDir, const std::string& rawPath) {
    std::wstring p = Utf8OrAnsiToWide(TrimA(rawPath));
    for (wchar_t& ch : p) {
        if (ch == L'/') ch = L'\\';
    }
    const std::wstring token = L"$Blackbox$";
    if (p.size() >= token.size() && _wcsnicmp(p.c_str(), token.c_str(), token.size()) == 0) {
        p = bbDir + L"\\" + p.substr(token.size());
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

static bool ReadBBLeanStyle(HWND hBB, AppState* app, ThemePalette& out) {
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
    std::wstring bbDir = bbPath.substr(0, slash);

    std::string rcContent;
    if (!ReadFileBytes(bbDir + L"\\blackbox.rc", rcContent)) return false;

    std::string styleRel;
    std::istringstream rcStream(rcContent);
    std::string line;
    while (std::getline(rcStream, line)) {
        std::string clean = TrimA(line);
        if (clean.empty() || clean[0] == '!' || clean[0] == '#') continue;
        size_t colon = clean.find(':');
        if (colon == std::string::npos) continue;
        std::string key = ToLowerA(TrimA(clean.substr(0, colon)));
        std::string val = TrimA(clean.substr(colon + 1));
        if (key == "session.stylefile") {
            styleRel = val;
        } else if (key == "session.screen0.workspacenames") {
            ParseWorkspaceNamesList(val, app->wsNames);
        }
    }
    if (styleRel.empty()) return false;

    std::wstring stylePath = ResolveBBPath(bbDir, styleRel);
    std::string styleContent;
    if (!ReadFileBytes(stylePath, styleContent)) return false;

    ThemePalette bb = BuildWindowsTheme();
    bb.usingBBLean = true;
    bb.panel = SurfaceStyle{};
    bb.button = SurfaceStyle{};
    bb.buttonPressed = SurfaceStyle{};

    bool hasToolbarColor = false, hasToolbarColorTo = false;
    bool hasTextColor = false;
    bool hasBtnColor = false, hasBtnColorTo = false;
    bool hasBtnPressed = false, hasBtnPressedTo = false;
    bool hasBorderColor = false;
    bool hasFont = false;
    COLORREF fallbackFocus = RGB(120, 140, 170);

    std::istringstream styleStream(styleContent);
    while (std::getline(styleStream, line)) {
        std::string clean = TrimA(line);
        if (clean.empty() || clean[0] == '!' || clean[0] == '#') continue;
        size_t colon = clean.find(':');
        if (colon == std::string::npos) continue;
        std::string key = ToLowerA(TrimA(clean.substr(0, colon)));
        std::string val = TrimA(clean.substr(colon + 1));

        COLORREF c = 0;
        if (key == "toolbar") {
            ParseSurfaceFlags(val, bb.panel);
        } else if (key == "toolbar.color") {
            if (ParseBlackboxColor(val, c)) { bb.panel.color = c; hasToolbarColor = true; }
        } else if (key == "toolbar.colorto") {
            if (ParseBlackboxColor(val, c)) { bb.panel.colorTo = c; hasToolbarColorTo = true; }
        } else if (key == "toolbar.textcolor") {
            if (ParseBlackboxColor(val, c)) { bb.panelText = c; hasTextColor = true; }
        } else if (key == "toolbar.button") {
            ParseSurfaceFlags(val, bb.button);
        } else if (key == "toolbar.button.color") {
            if (ParseBlackboxColor(val, c)) { bb.button.color = c; hasBtnColor = true; }
        } else if (key == "toolbar.button.colorto") {
            if (ParseBlackboxColor(val, c)) { bb.button.colorTo = c; hasBtnColorTo = true; }
        } else if (key == "toolbar.button.pressed") {
            ParseSurfaceFlags(val, bb.buttonPressed);
        } else if (key == "toolbar.button.pressed.color") {
            if (ParseBlackboxColor(val, c)) { bb.buttonPressed.color = c; hasBtnPressed = true; }
        } else if (key == "toolbar.button.pressed.colorto") {
            if (ParseBlackboxColor(val, c)) { bb.buttonPressed.colorTo = c; hasBtnPressedTo = true; }
        } else if (key == "toolbar.label.color" && !hasBtnColor) {
            if (ParseBlackboxColor(val, c)) { bb.button.color = c; }
        } else if (key == "window.label.focus.color" || key == "toolbar.windowlabel.color") {
            if (ParseBlackboxColor(val, c)) { fallbackFocus = c; }
        } else if (key == "bordercolor" || key == "toolbar.bordercolor") {
            if (ParseBlackboxColor(val, c)) { bb.borderColor = c; hasBorderColor = true; }
        } else if (key == "toolbar.font") {
            std::wstring fn = ExtractFontNameFromStyle(val);
            if (!fn.empty()) { bb.fontName = fn; hasFont = true; }
        }
    }

    if (!hasToolbarColor && !hasBtnColor) return false;
    if (!hasToolbarColorTo) bb.panel.colorTo = bb.panel.color;
    if (!hasBtnColor) {
        bb.button = bb.panel;
        hasBtnColorTo = true;
    }
    if (!hasBtnColorTo) bb.button.colorTo = bb.button.color;
    if (!hasBtnPressed) {
        bb.buttonPressed.color = ScaleColor(bb.button.color, 0.80);
        bb.buttonPressed.colorTo = ScaleColor(bb.button.colorTo, 0.80);
        bb.buttonPressed.sunken = true;
        bb.buttonPressed.flat = false;
    } else if (!hasBtnPressedTo) {
        bb.buttonPressed.colorTo = bb.buttonPressed.color;
    }

    if (!hasTextColor) {
        bb.panelText = (ColorLuminance(bb.panel.color) > 128) ? RGB(15, 15, 20) : RGB(242, 244, 248);
    }
    if (!hasBorderColor) {
        bb.borderColor = ScaleColor(bb.panel.color, 0.55);
    }
    if (!hasFont) bb.fontName = L"Tahoma";

    bb.well.color = ScaleColor(bb.panel.color, 0.84);
    bb.well.colorTo = ScaleColor(bb.panel.colorTo, 0.84);
    bb.well.gradient = bb.panel.gradient;
    bb.well.horizontal = bb.panel.horizontal;
    bb.well.sunken = true;
    bb.well.flat = false;

    bb.activeWs = hasBtnPressed ? bb.buttonPressed : SurfaceStyle{ fallbackFocus, fallbackFocus, false, false, true, false };
    bb.activeWsText = (ColorLuminance(bb.activeWs.color) > 135) ? RGB(15, 15, 20) : RGB(248, 248, 252);
    bb.calBannerBg = hasBtnPressed ? bb.buttonPressed.color : ScaleColor(bb.panel.color, 0.65);
    bb.calBannerText = (ColorLuminance(bb.calBannerBg) > 135) ? RGB(15, 15, 20) : RGB(248, 248, 252);
    bb.calPageBg = (ColorLuminance(bb.panel.color) > 128) ? RGB(250, 250, 252) : RGB(44, 46, 52);
    bb.calPageText = (ColorLuminance(bb.calPageBg) > 128) ? RGB(20, 22, 30) : RGB(238, 240, 246);
    bb.clockFaceBg = bb.calPageBg;
    bb.clockHands = bb.calPageText;
    bb.ledOff = ColorLuminance(bb.panel.color) > 128 ? RGB(145, 152, 150) : RGB(68, 76, 72);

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
    app->hFontSmall = CreateFontW(-10, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                                  DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                  CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, face);
    app->hFontBold = CreateFontW(-11, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                                 DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                 CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, face);
    app->hFontCalDay = CreateFontW(-24, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                                   DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                   CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, face);
}

static void RefreshTheme(AppState* app) {
    ThemePalette next = BuildWindowsTheme();
    if (app->hBB && IsWindow(app->hBB)) {
        ThemePalette bbTheme{};
        if (ReadBBLeanStyle(app->hBB, app, bbTheme)) {
            next = bbTheme;
        }
    } else {
        app->wsNames[0] = L"One";
        app->wsNames[1] = L"Two";
        app->wsNames[2] = L"Three";
        app->wsNames[3] = L"Four";
    }
    app->theme = next;
    RebuildFonts(app);
    if (app->hwndMain) InvalidateRect(app->hwndMain, nullptr, FALSE);
    if (app->hwndSub && IsWindowVisible(app->hwndSub)) InvalidateRect(app->hwndSub, nullptr, FALSE);
    if (app->hwndCal && IsWindowVisible(app->hwndCal)) InvalidateRect(app->hwndCal, nullptr, FALSE);
}

// ---------------------------------------------------------------------------
// Icon Extraction & Hybrid Windows / WSLg Launching
// ---------------------------------------------------------------------------
typedef UINT (WINAPI* PFN_PrivateExtractIconsW)(LPCWSTR, int, int, int, HICON*, UINT*, UINT, UINT);

static HICON LoadScaledIcon(const std::wstring& path, int desiredSize) {
    if (path.empty()) return nullptr;

    std::wstring low = ToLowerW(path);
    if (low.size() >= 4 &&
        (low.compare(low.size() - 4, 4, L".exe") == 0 ||
         low.compare(low.size() - 4, 4, L".ico") == 0 ||
         low.compare(low.size() - 4, 4, L".dll") == 0)) {
        static PFN_PrivateExtractIconsW pExtract = nullptr;
        static bool searched = false;
        if (!searched) {
            searched = true;
            LoadProc(GetModuleHandleW(L"user32.dll"), "PrivateExtractIconsW", pExtract);
        }
        if (pExtract) {
            HICON hIcon = nullptr;
            UINT iconId = 0;
            UINT count = pExtract(path.c_str(), 0, desiredSize, desiredSize, &hIcon, &iconId, 1, 0);
            if (count >= 1 && hIcon) return hIcon;
        }
    }

    SHFILEINFOW sfi{};
    UINT flags = SHGFI_ICON | SHGFI_LARGEICON;
    if (SHGetFileInfoW(path.c_str(), 0, &sfi, sizeof(sfi), flags) && sfi.hIcon) {
        return sfi.hIcon;
    }

    if (low.rfind(L"\\\\wsl.localhost\\", 0) == 0 || low.rfind(L"\\\\wsl$\\", 0) == 0) {
        wchar_t sysDir[MAX_PATH]{};
        GetSystemDirectoryW(sysDir, MAX_PATH);
        std::wstring wslExe = std::wstring(sysDir) + L"\\wsl.exe";
        if (SHGetFileInfoW(wslExe.c_str(), 0, &sfi, sizeof(sfi), SHGFI_ICON | SHGFI_LARGEICON) && sfi.hIcon) {
            return sfi.hIcon;
        }
    }

    return nullptr;
}

static void PopulateItemIcons(LaunchItem& item) {
    if (item.hIcon48) { DestroyIcon(item.hIcon48); item.hIcon48 = nullptr; }
    if (item.hIcon32) { DestroyIcon(item.hIcon32); item.hIcon32 = nullptr; }
    item.hIcon48 = LoadScaledIcon(item.path, 48);
    item.hIcon32 = LoadScaledIcon(item.path, 32);
}

static std::wstring DeriveLabelFromPath(const std::wstring& path) {
    std::wstring clean = path;
    while (!clean.empty() && (clean.back() == L'\\' || clean.back() == L'/')) clean.pop_back();
    size_t slash = clean.find_last_of(L"\\/");
    std::wstring name = (slash == std::wstring::npos) ? clean : clean.substr(slash + 1);
    size_t dot = name.find_last_of(L'.');
    if (dot != std::wstring::npos && dot > 0) {
        std::wstring ext = ToLowerW(name.substr(dot));
        if (ext == L".exe" || ext == L".lnk" || ext == L".bat" || ext == L".cmd" || ext == L".sh") {
            name = name.substr(0, dot);
        }
    }
    return name.empty() ? L"App" : name;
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

static void LaunchTarget(AppState* app, const LaunchItem& item) {
    if (item.path.empty()) return;
    TriggerActivityLed(app);

    std::wstring distro, linuxPath;
    if (ParseWslUncPath(item.path, distro, linuxPath)) {
        std::wstring args = L"-d \"" + distro + L"\" -- \"" + linuxPath + L"\"";
        ShellExecuteW(app->hwndMain, L"open", L"wsl.exe", args.c_str(), nullptr, SW_SHOWNORMAL);
        return;
    }

    std::wstring workDir;
    size_t slash = item.path.find_last_of(L"\\/");
    if (slash != std::wstring::npos) {
        std::wstring ext = ToLowerW(item.path);
        if (ext.size() < 4 || ext.rfind(L".lnk") != ext.size() - 4) {
            workDir = item.path.substr(0, slash);
        }
    }
    ShellExecuteW(app->hwndMain, L"open", item.path.c_str(), nullptr,
                  workDir.empty() ? nullptr : workDir.c_str(), SW_SHOWNORMAL);
}

// ---------------------------------------------------------------------------
// INI Configuration Persistence (bbFrontPanel.ini)
// ---------------------------------------------------------------------------
static void LoadDefaultsIfEmpty(AppState* app) {
    wchar_t winDir[MAX_PATH]{};
    wchar_t sysDir[MAX_PATH]{};
    GetWindowsDirectoryW(winDir, MAX_PATH);
    GetSystemDirectoryW(sysDir, MAX_PATH);

    struct DefEntry { const wchar_t* label; std::wstring path; };
    DefEntry defs[SLOT_COUNT] = {
        { L"Files",    std::wstring(winDir) + L"\\explorer.exe" },
        { L"Notepad",  std::wstring(sysDir) + L"\\notepad.exe" },
        { L"Terminal", std::wstring(sysDir) + L"\\cmd.exe" },
        { L"Calc",     std::wstring(sysDir) + L"\\calc.exe" },
        { L"Control",  std::wstring(sysDir) + L"\\control.exe" },
        { L"Shell",    std::wstring(sysDir) + L"\\WindowsPowerShell\\v1.0\\powershell.exe" }
    };

    for (int i = 0; i < SLOT_COUNT; ++i) {
        if (app->slots[i].primary.path.empty()) {
            app->slots[i].primary.label = defs[i].label;
            app->slots[i].primary.path = defs[i].path;
            PopulateItemIcons(app->slots[i].primary);
        }
    }
}

static void SaveConfig(AppState* app) {
    const wchar_t* ini = app->iniPath.c_str();
    wchar_t buf[64]{};

    _snwprintf(buf, 64, L"%d", app->posX);
    WritePrivateProfileStringW(L"Window", L"PosX", buf, ini);
    _snwprintf(buf, 64, L"%d", app->posY);
    WritePrivateProfileStringW(L"Window", L"PosY", buf, ini);
    _snwprintf(buf, 64, L"%d", app->activeWorkspace);
    WritePrivateProfileStringW(L"Window", L"ActiveWorkspace", buf, ini);

    for (int s = 0; s < SLOT_COUNT; ++s) {
        wchar_t sec[32]{};
        _snwprintf(sec, 32, L"Slot%d", s);
        WritePrivateProfileStringW(sec, nullptr, nullptr, ini);

        WritePrivateProfileStringW(sec, L"Label", app->slots[s].primary.label.c_str(), ini);
        WritePrivateProfileStringW(sec, L"Path", app->slots[s].primary.path.c_str(), ini);

        int count = static_cast<int>(app->slots[s].subItems.size());
        _snwprintf(buf, 64, L"%d", count);
        WritePrivateProfileStringW(sec, L"SubCount", buf, ini);

        for (int j = 0; j < count; ++j) {
            wchar_t kLabel[32]{}, kPath[32]{};
            _snwprintf(kLabel, 32, L"Sub%d_Label", j);
            _snwprintf(kPath, 32, L"Sub%d_Path", j);
            WritePrivateProfileStringW(sec, kLabel, app->slots[s].subItems[j].label.c_str(), ini);
            WritePrivateProfileStringW(sec, kPath, app->slots[s].subItems[j].path.c_str(), ini);
        }
    }
}

static void LoadConfig(AppState* app) {
    const wchar_t* ini = app->iniPath.c_str();
    DWORD attrs = GetFileAttributesW(ini);
    bool exists = (attrs != INVALID_FILE_ATTRIBUTES);

    if (exists) {
        app->posX = GetPrivateProfileIntW(L"Window", L"PosX", -1, ini);
        app->posY = GetPrivateProfileIntW(L"Window", L"PosY", -1, ini);
        app->activeWorkspace = std::max(0, std::min(3, static_cast<int>(
            GetPrivateProfileIntW(L"Window", L"ActiveWorkspace", 0, ini))));

        wchar_t strBuf[2048]{};
        for (int s = 0; s < SLOT_COUNT; ++s) {
            wchar_t sec[32]{};
            _snwprintf(sec, 32, L"Slot%d", s);

            GetPrivateProfileStringW(sec, L"Label", L"", strBuf, 2048, ini);
            app->slots[s].primary.label = strBuf;
            GetPrivateProfileStringW(sec, L"Path", L"", strBuf, 2048, ini);
            app->slots[s].primary.path = strBuf;
            if (!app->slots[s].primary.path.empty()) {
                PopulateItemIcons(app->slots[s].primary);
            }

            int count = GetPrivateProfileIntW(sec, L"SubCount", 0, ini);
            app->slots[s].subItems.clear();
            for (int j = 0; j < count && j < 32; ++j) {
                wchar_t kLabel[32]{}, kPath[32]{};
                _snwprintf(kLabel, 32, L"Sub%d_Label", j);
                _snwprintf(kPath, 32, L"Sub%d_Path", j);

                LaunchItem sub{};
                GetPrivateProfileStringW(sec, kLabel, L"", strBuf, 2048, ini);
                sub.label = strBuf;
                GetPrivateProfileStringW(sec, kPath, L"", strBuf, 2048, ini);
                sub.path = strBuf;
                if (!sub.path.empty()) {
                    if (sub.label.empty()) sub.label = DeriveLabelFromPath(sub.path);
                    PopulateItemIcons(sub);
                    app->slots[s].subItems.push_back(sub);
                }
            }
        }
    }

    if (!exists) {
        LoadDefaultsIfEmpty(app);
        SaveConfig(app);
    }
}

// ---------------------------------------------------------------------------
// bbLean Integration & Native Windows Virtual Desktops
// ---------------------------------------------------------------------------
static void SendBBBroam(HWND hBB, HWND hwndSelf, const char* broam) {
    if (!hBB || !IsWindow(hBB) || !broam) return;
    COPYDATASTRUCT cds{};
    cds.dwData = BB_BROADCAST;
    cds.cbData = static_cast<DWORD>(std::strlen(broam) + 1);
    cds.lpData = const_cast<char*>(broam);
    SendMessageW(hBB, WM_COPYDATA, reinterpret_cast<WPARAM>(hwndSelf), reinterpret_cast<LPARAM>(&cds));
}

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
        SendMessageW(app->hBB, BB_WORKSPACE, BBWS_SWITCHTODESK, static_cast<LPARAM>(targetIdx));
        char broam[48]{};
        std::snprintf(broam, sizeof(broam), "@BBCore.Workspace%d", targetIdx + 1);
        SendBBBroam(app->hBB, app->hwndMain, broam);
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

static void SyncBBLeanConnection(AppState* app) {
    HWND found = FindWindowW(L"BlackboxClass", nullptr);
    if (found && IsWindow(found)) {
        if (!app->bbRegistered || app->hBB != found) {
            app->hBB = found;
            SendMessageW(app->hBB, BB_REGISTERMESSAGE,
                         reinterpret_cast<WPARAM>(app->hwndMain),
                         reinterpret_cast<LPARAM>(app->bbMessages));
            SendMessageW(app->hBB, BB_SETSTICKY,
                         reinterpret_cast<WPARAM>(app->hwndMain),
                         static_cast<LPARAM>(TRUE));
            app->bbRegistered = true;
            RefreshTheme(app);
        }
    } else {
        if (app->bbRegistered) {
            app->hBB = nullptr;
            app->bbRegistered = false;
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

static void HandleBBDesktopInfo(AppState* app, LPARAM lParam) {
    if (lParam >= 0 && lParam < 16) {
        app->activeWorkspace = static_cast<int>(lParam) % 4;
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
        bytesRead >= offsetof(BBDesktopInfo64, DeskX)) {
        if (info.isCurrent && info.number >= 0) {
            app->activeWorkspace = info.number % 4;
            if (info.name[0] != '\0' && app->activeWorkspace < 4) {
                app->wsNames[app->activeWorkspace] = Utf8OrAnsiToWide(info.name);
            }
            if (app->hwndMain) InvalidateRect(app->hwndMain, &app->switchRect, FALSE);
        }
    }
    CloseHandle(hProc);
}

// ---------------------------------------------------------------------------
// Layout Computation
// ---------------------------------------------------------------------------
static void ComputeLayout(AppState* app) {
    const int topY = 5;
    const int widgetH = PANEL_HEIGHT - 10;

    app->minBtnRect = { 3, 6, HANDLE_WIDTH - 3, 6 + (HANDLE_WIDTH - 6) };

    int x = HANDLE_WIDTH + 4;

    app->clockRect = { x, topY, x + 66, topY + widgetH };
    x += 66 + 4;

    app->calendarRect = { x, topY, x + 56, topY + widgetH };
    x += 56 + 4;

    const int arrowH = 14;
    const int slotW = 60;
    const int iconBoxY = topY + arrowH + 2;
    const int iconBoxH = widgetH - arrowH - 2;

    for (int i = 0; i < 2; ++i) {
        app->slots[i].arrowRect = { x, topY, x + slotW, topY + arrowH };
        app->slots[i].iconRect  = { x, iconBoxY, x + slotW, iconBoxY + iconBoxH };
        x += slotW + 4;
    }

    x += 2;

    const int switchW = 198;
    app->switchRect = { x, topY, x + switchW, topY + widgetH };
    {
        int sx = x + 6;
        int sy = topY + 6;
        app->lockRect     = { sx, sy, sx + 28, sy + 30 };
        app->activityRect = { sx, sy + 36, sx + 28, sy + 64 };

        int wx = sx + 34;
        int wsW = 58;
        int wsH = 30;
        app->wsRects[0] = { wx, sy, wx + wsW, sy + wsH };
        app->wsRects[1] = { wx + wsW + 4, sy, wx + wsW * 2 + 4, sy + wsH };
        app->wsRects[2] = { wx, sy + wsH + 4, wx + wsW, sy + wsH * 2 + 4 };
        app->wsRects[3] = { wx + wsW + 4, sy + wsH + 4, wx + wsW * 2 + 4, sy + wsH * 2 + 4 };

        int ex = wx + wsW * 2 + 10;
        app->exitRect = { ex, sy, ex + 28, sy + 30 };
    }
    x += switchW + 6;

    for (int i = 2; i < SLOT_COUNT; ++i) {
        app->slots[i].arrowRect = { x, topY, x + slotW, topY + arrowH };
        app->slots[i].iconRect  = { x, iconBoxY, x + slotW, iconBoxY + iconBoxH };
        x += slotW + 4;
    }
}

// ---------------------------------------------------------------------------
// GDI Painting (styled dynamically by bbLean or Windows native theme)
// ---------------------------------------------------------------------------
static void DrawTriangle(HDC hdc, int cx, int cy, bool up, COLORREF fill) {
    POINT pts[3];
    if (up) {
        pts[0] = { cx, cy - 3 };
        pts[1] = { cx - 5, cy + 3 };
        pts[2] = { cx + 5, cy + 3 };
    } else {
        pts[0] = { cx - 5, cy - 3 };
        pts[1] = { cx + 5, cy - 3 };
        pts[2] = { cx, cy + 3 };
    }
    HBRUSH br = CreateSolidBrush(fill);
    HPEN pen = CreatePen(PS_SOLID, 1, fill);
    HGDIOBJ oldBr = SelectObject(hdc, br);
    HGDIOBJ oldPen = SelectObject(hdc, pen);
    Polygon(hdc, pts, 3);
    SelectObject(hdc, oldPen);
    SelectObject(hdc, oldBr);
    DeleteObject(pen);
    DeleteObject(br);
}

static void DrawHandle(HDC hdc, AppState* app, const RECT& rc, bool isLeft) {
    const ThemePalette& th = app->theme;
    DrawStyledSurface(hdc, rc, th.panel, th.borderColor, false, true);

    COLORREF grip = MixColor(th.panel.color, th.panelText, 0.28);
    HPEN gripPen = CreatePen(PS_SOLID, 1, grip);
    HGDIOBJ oldPen = SelectObject(hdc, gripPen);
    int startY = isLeft ? (app->minBtnRect.bottom + 8) : 10;
    for (int y = startY; y < rc.bottom - 10; y += 6) {
        MoveToEx(hdc, rc.left + 4, y, nullptr);
        LineTo(hdc, rc.right - 4, y);
    }
    SelectObject(hdc, oldPen);
    DeleteObject(gripPen);

    if (isLeft) {
        bool minPressed = (app->pressedZone == HitZone::MinimizeBtn);
        DrawStyledSurface(hdc, app->minBtnRect, minPressed ? th.buttonPressed : th.button,
                          th.borderColor, minPressed, true);
        RECT dot = {
            app->minBtnRect.left + 3, app->minBtnRect.top + 3,
            app->minBtnRect.right - 3, app->minBtnRect.bottom - 3
        };
        DrawBorderRect(hdc, dot, th.panelText);
    }
}

static void DrawClockWidget(HDC hdc, AppState* app) {
    const ThemePalette& th = app->theme;
    const RECT& rc = app->clockRect;
    DrawStyledSurface(hdc, rc, th.well, th.borderColor, false, true);

    SYSTEMTIME st{};
    GetLocalTime(&st);

    int cx = (rc.left + rc.right) / 2;
    int cy = rc.top + 28;
    int r = 21;

    HBRUSH dialBr = CreateSolidBrush(th.clockFaceBg);
    HPEN dialPen = CreatePen(PS_SOLID, 1, th.borderColor);
    HGDIOBJ oldBr = SelectObject(hdc, dialBr);
    HGDIOBJ oldPen = SelectObject(hdc, dialPen);
    Ellipse(hdc, cx - r, cy - r, cx + r, cy + r);
    SelectObject(hdc, oldBr);
    SelectObject(hdc, oldPen);
    DeleteObject(dialBr);
    DeleteObject(dialPen);

    HPEN tickPen = CreatePen(PS_SOLID, 1, MixColor(th.clockHands, th.clockFaceBg, 0.45));
    oldPen = SelectObject(hdc, tickPen);
    for (int i = 0; i < 12; ++i) {
        double ang = (i * 30.0 - 90.0) * 3.1415926535 / 180.0;
        int x1 = cx + static_cast<int>(std::lround((r - 4) * std::cos(ang)));
        int y1 = cy + static_cast<int>(std::lround((r - 4) * std::sin(ang)));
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
    LineTo(hdc, cx + static_cast<int>(std::lround((r * 0.52) * std::cos(hAng))),
                cy + static_cast<int>(std::lround((r * 0.52) * std::sin(hAng))));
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
    HPEN sPen = CreatePen(PS_SOLID, 1, RGB(205, 62, 62));
    oldPen = SelectObject(hdc, sPen);
    MoveToEx(hdc, cx, cy, nullptr);
    LineTo(hdc, cx + static_cast<int>(std::lround((r * 0.85) * std::cos(sAng))),
                cy + static_cast<int>(std::lround((r * 0.85) * std::sin(sAng))));
    SelectObject(hdc, oldPen);
    DeleteObject(sPen);

    wchar_t timeStr[16]{};
    _snwprintf(timeStr, 16, L"%02d:%02d", st.wHour, st.wMinute);
    RECT digRc = { rc.left + 4, rc.bottom - 19, rc.right - 4, rc.bottom - 3 };
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, th.panelText);
    SelectObject(hdc, app->hFontBold);
    DrawTextW(hdc, timeStr, -1, &digRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

static void DrawCalendarWidget(HDC hdc, AppState* app) {
    const ThemePalette& th = app->theme;
    const RECT& rc = app->calendarRect;
    bool pressed = (app->pressedZone == HitZone::CalendarWidget);
    DrawStyledSurface(hdc, rc, pressed ? th.buttonPressed : th.button, th.borderColor, pressed, true);

    SYSTEMTIME st{};
    GetLocalTime(&st);

    static const wchar_t* months[12] = {
        L"GEN", L"FEB", L"MAR", L"APR", L"MAG", L"GIU",
        L"LUG", L"AGO", L"SET", L"OTT", L"NOV", L"DIC"
    };
    static const wchar_t* days[7] = {
        L"Dom", L"Lun", L"Mar", L"Mer", L"Gio", L"Ven", L"Sab"
    };

    RECT page = { rc.left + 5, rc.top + 5, rc.right - 5, rc.bottom - 5 };
    FillSolidRect(hdc, page, th.calPageBg);

    RECT banner = { page.left, page.top, page.right, page.top + 16 };
    FillSolidRect(hdc, banner, th.calBannerBg);

    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, th.calBannerText);
    SelectObject(hdc, app->hFontSmall);
    DrawTextW(hdc, months[(st.wMonth - 1) % 12], -1, &banner, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    wchar_t dayNum[8]{};
    _snwprintf(dayNum, 8, L"%d", st.wDay);
    RECT dayRc = { page.left, banner.bottom + 1, page.right, page.bottom - 14 };
    SetTextColor(hdc, th.calPageText);
    SelectObject(hdc, app->hFontCalDay);
    DrawTextW(hdc, dayNum, -1, &dayRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    RECT wkRc = { page.left, page.bottom - 15, page.right, page.bottom - 1 };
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
    Arc(hdc, cx - 5, cy - 9, cx + 5, cy + 1, cx + 5, cy - 4, cx - 5, cy - 4);
    SelectObject(hdc, br);
    Rectangle(hdc, cx - 6, cy - 3, cx + 7, cy + 8);
    SelectObject(hdc, oldBr);
    SelectObject(hdc, oldPen);
    DeleteObject(pen);
    DeleteObject(br);
}

static void DrawExitIcon(HDC hdc, const RECT& rc, COLORREF fg) {
    int cx = (rc.left + rc.right) / 2;
    int cy = (rc.top + rc.bottom) / 2;
    HPEN pen = CreatePen(PS_SOLID, 2, fg);
    HGDIOBJ oldPen = SelectObject(hdc, pen);
    HGDIOBJ oldBr = SelectObject(hdc, GetStockObject(NULL_BRUSH));
    MoveToEx(hdc, cx + 2, cy - 7, nullptr);
    LineTo(hdc, cx - 6, cy - 7);
    LineTo(hdc, cx - 6, cy + 7);
    LineTo(hdc, cx + 2, cy + 7);

    MoveToEx(hdc, cx - 2, cy, nullptr);
    LineTo(hdc, cx + 7, cy);
    MoveToEx(hdc, cx + 4, cy - 3, nullptr);
    LineTo(hdc, cx + 7, cy);
    LineTo(hdc, cx + 4, cy + 3);

    SelectObject(hdc, oldBr);
    SelectObject(hdc, oldPen);
    DeleteObject(pen);
}

static void DrawSwitchBlock(HDC hdc, AppState* app) {
    const ThemePalette& th = app->theme;
    DrawStyledSurface(hdc, app->switchRect, th.well, th.borderColor, false, true);

    bool lockPressed = (app->pressedZone == HitZone::LockBtn);
    DrawStyledSurface(hdc, app->lockRect, lockPressed ? th.buttonPressed : th.button,
                      th.borderColor, lockPressed, true);
    DrawLockIcon(hdc, app->lockRect, th.panelText);

    DrawStyledSurface(hdc, app->activityRect, th.panel, th.borderColor, false, true);
    RECT led = {
        app->activityRect.left + 6, app->activityRect.top + 8,
        app->activityRect.right - 6, app->activityRect.bottom - 8
    };
    FillSolidRect(hdc, led, app->activityBusy ? th.ledOn : th.ledOff);
    DrawBorderRect(hdc, led, th.borderColor);

    SetBkMode(hdc, TRANSPARENT);
    SelectObject(hdc, app->hFontSmall);
    for (int i = 0; i < 4; ++i) {
        HitZone z = static_cast<HitZone>(static_cast<int>(HitZone::WsBtn0) + i);
        bool isActive = (app->activeWorkspace == i);
        bool isPressed = (app->pressedZone == z);
        const SurfaceStyle& st = isActive ? th.activeWs : (isPressed ? th.buttonPressed : th.button);
        COLORREF fg = isActive ? th.activeWsText : th.panelText;

        DrawStyledSurface(hdc, app->wsRects[i], st, th.borderColor, isActive || isPressed, true);

        RECT textRc = app->wsRects[i];
        if (isActive || isPressed) OffsetRect(&textRc, 1, 1);
        SetTextColor(hdc, fg);
        DrawTextW(hdc, app->wsNames[i].c_str(), -1, &textRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }

    bool exitPressed = (app->pressedZone == HitZone::ExitBtn);
    DrawStyledSurface(hdc, app->exitRect, exitPressed ? th.buttonPressed : th.button,
                      th.borderColor, exitPressed, true);
    DrawExitIcon(hdc, app->exitRect, th.panelText);
}

static void DrawIconSlot(HDC hdc, AppState* app, int index) {
    const ThemePalette& th = app->theme;
    const MainSlot& slot = app->slots[index];

    HitZone arrowZone = static_cast<HitZone>(static_cast<int>(HitZone::SlotArrow0) + index);
    HitZone iconZone = static_cast<HitZone>(static_cast<int>(HitZone::SlotIcon0) + index);

    bool isSubOpen = (app->openSubpanelIndex == index);
    bool arrowPressed = (app->pressedZone == arrowZone) || isSubOpen;
    DrawStyledSurface(hdc, slot.arrowRect, arrowPressed ? th.buttonPressed : th.button,
                      th.borderColor, arrowPressed, true);

    int acx = (slot.arrowRect.left + slot.arrowRect.right) / 2;
    int acy = (slot.arrowRect.top + slot.arrowRect.bottom) / 2;
    DrawTriangle(hdc, acx, acy, !isSubOpen, th.panelText);

    bool iconPressed = (app->pressedZone == iconZone);
    bool iconHover = (app->hoverZone == iconZone);
    SurfaceStyle st = iconPressed ? th.buttonPressed : th.button;
    if (iconHover && !iconPressed) {
        COLORREF target = ColorLuminance(st.color) > 128 ? RGB(255, 255, 255) : RGB(210, 220, 240);
        st.color = MixColor(st.color, target, 0.14);
        st.colorTo = MixColor(st.colorTo, target, 0.14);
    }
    DrawStyledSurface(hdc, slot.iconRect, st, th.borderColor, iconPressed, true);

    if (slot.primary.hIcon48) {
        int ix = slot.iconRect.left + (slot.iconRect.right - slot.iconRect.left - 48) / 2 + (iconPressed ? 1 : 0);
        int iy = slot.iconRect.top + (slot.iconRect.bottom - slot.iconRect.top - 48) / 2 + (iconPressed ? 1 : 0);
        DrawIconEx(hdc, ix, iy, slot.primary.hIcon48, 48, 48, 0, nullptr, DI_NORMAL);
    } else {
        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, MixColor(th.panelText, th.button.color, 0.4));
        SelectObject(hdc, app->hFontSmall);
        RECT tr = slot.iconRect;
        DrawTextW(hdc, L"Drop", -1, &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
}

static void PaintMainPanel(HWND hwnd, AppState* app) {
    PAINTSTRUCT ps{};
    HDC hdcScreen = BeginPaint(hwnd, &ps);

    HDC hdc = CreateCompatibleDC(hdcScreen);
    HBITMAP hbm = CreateCompatibleBitmap(hdcScreen, PANEL_WIDTH, PANEL_HEIGHT);
    HGDIOBJ oldBmp = SelectObject(hdc, hbm);

    RECT full = { 0, 0, PANEL_WIDTH, PANEL_HEIGHT };
    DrawStyledSurface(hdc, full, app->theme.panel, app->theme.borderColor, false, true);

    RECT leftHandle = { 1, 1, HANDLE_WIDTH, PANEL_HEIGHT - 1 };
    RECT rightHandle = { PANEL_WIDTH - HANDLE_WIDTH, 1, PANEL_WIDTH - 1, PANEL_HEIGHT - 1 };
    DrawHandle(hdc, app, leftHandle, true);
    DrawHandle(hdc, app, rightHandle, false);

    DrawClockWidget(hdc, app);
    DrawCalendarWidget(hdc, app);

    for (int i = 0; i < 2; ++i) DrawIconSlot(hdc, app, i);
    DrawSwitchBlock(hdc, app);
    for (int i = 2; i < SLOT_COUNT; ++i) DrawIconSlot(hdc, app, i);

    BitBlt(hdcScreen, 0, 0, PANEL_WIDTH, PANEL_HEIGHT, hdc, 0, 0, SRCCOPY);

    SelectObject(hdc, oldBmp);
    DeleteObject(hbm);
    DeleteDC(hdc);
    EndPaint(hwnd, &ps);
}

// ---------------------------------------------------------------------------
// Subpanel Popup Window
// ---------------------------------------------------------------------------
static void RepositionAndShowSubpanel(AppState* app, int slotIdx) {
    if (slotIdx < 0 || slotIdx >= SLOT_COUNT) return;
    app->openSubpanelIndex = slotIdx;
    app->subHoverItem = -2;

    const MainSlot& slot = app->slots[slotIdx];
    int itemCount = static_cast<int>(slot.subItems.size());
    int subH = 8 + SUBPANEL_INSTALL_H + itemCount * (SUBPANEL_ITEM_H + 4) + 6;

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

    SetWindowPos(app->hwndSub, HWND_TOPMOST, x, y, SUBPANEL_WIDTH, subH, SWP_SHOWWINDOW);
    InvalidateRect(app->hwndSub, nullptr, FALSE);
    InvalidateRect(app->hwndMain, nullptr, FALSE);
}

static void CloseSubpanel(AppState* app) {
    if (app->openSubpanelIndex != -1) {
        app->openSubpanelIndex = -1;
        if (app->hwndSub) ShowWindow(app->hwndSub, SW_HIDE);
        if (app->hwndMain) InvalidateRect(app->hwndMain, nullptr, FALSE);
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
    DrawStyledSurface(hdc, rc, th.panel, th.borderColor, false, true);

    RECT instRc = { 6, 6, w - 6, 6 + SUBPANEL_INSTALL_H };
    bool instHover = (app->subHoverItem == -1);
    SurfaceStyle instSt = th.well;
    if (instHover) {
        COLORREF target = ColorLuminance(instSt.color) > 128 ? RGB(255, 255, 255) : RGB(210, 220, 240);
        instSt.color = MixColor(instSt.color, target, 0.14);
        instSt.colorTo = MixColor(instSt.colorTo, target, 0.14);
    }
    DrawStyledSurface(hdc, instRc, instSt, th.borderColor, false, true);

    RECT tgtIcon = { instRc.left + 8, instRc.top + 6, instRc.left + 36, instRc.bottom - 6 };
    HPEN dashPen = CreatePen(PS_DOT, 1, th.panelText);
    HGDIOBJ oldPen = SelectObject(hdc, dashPen);
    HGDIOBJ oldBr = SelectObject(hdc, GetStockObject(NULL_BRUSH));
    Rectangle(hdc, tgtIcon.left, tgtIcon.top, tgtIcon.right, tgtIcon.bottom);
    SelectObject(hdc, oldBr);
    SelectObject(hdc, oldPen);
    DeleteObject(dashPen);

    int tcx = (tgtIcon.left + tgtIcon.right) / 2;
    int tcy = (tgtIcon.top + tgtIcon.bottom) / 2;
    HPEN plusPen = CreatePen(PS_SOLID, 2, th.panelText);
    oldPen = SelectObject(hdc, plusPen);
    MoveToEx(hdc, tcx - 5, tcy, nullptr); LineTo(hdc, tcx + 6, tcy);
    MoveToEx(hdc, tcx, tcy - 5, nullptr); LineTo(hdc, tcx, tcy + 6);
    SelectObject(hdc, oldPen);
    DeleteObject(plusPen);

    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, th.panelText);
    SelectObject(hdc, app->hFontBold);
    RECT instText = { tgtIcon.right + 10, instRc.top, instRc.right - 8, instRc.bottom };
    DrawTextW(hdc, L"Install Icon", -1, &instText, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    if (app->openSubpanelIndex >= 0 && app->openSubpanelIndex < SLOT_COUNT) {
        const auto& items = app->slots[app->openSubpanelIndex].subItems;
        int y = instRc.bottom + 6;
        SelectObject(hdc, app->hFontMain);
        for (size_t i = 0; i < items.size(); ++i) {
            RECT itemRc = { 6, y, w - 6, y + SUBPANEL_ITEM_H };
            bool hover = (app->subHoverItem == static_cast<int>(i));
            SurfaceStyle itemSt = th.button;
            if (hover) {
                COLORREF target = ColorLuminance(itemSt.color) > 128 ? RGB(255, 255, 255) : RGB(210, 220, 240);
                itemSt.color = MixColor(itemSt.color, target, 0.14);
                itemSt.colorTo = MixColor(itemSt.colorTo, target, 0.14);
            }
            DrawStyledSurface(hdc, itemRc, itemSt, th.borderColor, false, true);

            if (items[i].hIcon32) {
                DrawIconEx(hdc, itemRc.left + 8, itemRc.top + (SUBPANEL_ITEM_H - 32) / 2,
                           items[i].hIcon32, 32, 32, 0, nullptr, DI_NORMAL);
            }

            RECT lblRc = { itemRc.left + 48, itemRc.top + 2, itemRc.right - 8, itemRc.bottom - 2 };
            SetTextColor(hdc, th.panelText);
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
    DrawStyledSurface(hdc, rc, th.panel, th.borderColor, false, true);

    static const wchar_t* fullMonths[12] = {
        L"Gennaio", L"Febbraio", L"Marzo", L"Aprile", L"Maggio", L"Giugno",
        L"Luglio", L"Agosto", L"Settembre", L"Ottobre", L"Novembre", L"Dicembre"
    };

    RECT header = { 6, 6, w - 6, 30 };
    FillSolidRect(hdc, header, th.calBannerBg);
    DrawBorderRect(hdc, header, th.borderColor);

    app->calPrevRect = { header.left + 2, header.top + 2, header.left + 24, header.bottom - 2 };
    app->calNextRect = { header.right - 24, header.top + 2, header.right - 2, header.bottom - 2 };
    DrawStyledSurface(hdc, app->calPrevRect, th.button, th.borderColor, false, true);
    DrawStyledSurface(hdc, app->calNextRect, th.button, th.borderColor, false, true);

    SetBkMode(hdc, TRANSPARENT);
    SelectObject(hdc, app->hFontBold);
    SetTextColor(hdc, th.panelText);
    DrawTextW(hdc, L"<", -1, &app->calPrevRect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    DrawTextW(hdc, L">", -1, &app->calNextRect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    wchar_t title[64]{};
    _snwprintf(title, 64, L"%s %d", fullMonths[(app->calViewMonth - 1) % 12], app->calViewYear);
    SetTextColor(hdc, th.calBannerText);
    DrawTextW(hdc, title, -1, &header, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    static const wchar_t* wkHeaders[7] = { L"Lu", L"Ma", L"Me", L"Gi", L"Ve", L"Sa", L"Do" };
    int gridX = 8;
    int gridY = 36;
    int cellW = (w - 16) / 7;
    int cellH = 22;

    SelectObject(hdc, app->hFontSmall);
    SetTextColor(hdc, th.panelText);
    for (int c = 0; c < 7; ++c) {
        RECT hr = { gridX + c * cellW, gridY, gridX + (c + 1) * cellW, gridY + 18 };
        DrawTextW(hdc, wkHeaders[c], -1, &hr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }

    RECT gridBox = { gridX - 2, gridY + 18, gridX + cellW * 7 + 2, h - 6 };
    FillSolidRect(hdc, gridBox, th.calPageBg);
    DrawBorderRect(hdc, gridBox, th.borderColor);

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
            DrawStyledSurface(hdc, cr, th.activeWs, th.borderColor, true, true);
            SetTextColor(hdc, th.activeWsText);
        } else {
            SetTextColor(hdc, th.calPageText);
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
// Adding Programs (Drag & Drop or GetOpenFileNameW)
// ---------------------------------------------------------------------------
static void AddProgramToSlot(AppState* app, int slotIdx, const std::wstring& path, bool asSubItem) {
    if (slotIdx < 0 || slotIdx >= SLOT_COUNT || path.empty()) return;

    LaunchItem item{};
    item.path = path;
    item.label = DeriveLabelFromPath(path);
    PopulateItemIcons(item);

    if (asSubItem) {
        app->slots[slotIdx].subItems.push_back(item);
        if (app->openSubpanelIndex == slotIdx) {
            RepositionAndShowSubpanel(app, slotIdx);
        }
    } else {
        if (app->slots[slotIdx].primary.hIcon48) DestroyIcon(app->slots[slotIdx].primary.hIcon48);
        if (app->slots[slotIdx].primary.hIcon32) DestroyIcon(app->slots[slotIdx].primary.hIcon32);
        app->slots[slotIdx].primary = item;
        InvalidateRect(app->hwndMain, &app->slots[slotIdx].iconRect, FALSE);
    }
    SaveConfig(app);
}

static bool BrowseForProgram(HWND owner, std::wstring& outPath) {
    wchar_t fileBuf[MAX_PATH * 2]{};
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = owner;
    ofn.lpstrFilter =
        L"Applicazioni e Collegamenti (*.exe;*.lnk;*.bat;*.cmd;*.sh)\0*.exe;*.lnk;*.bat;*.cmd;*.sh\0"
        L"Tutti i file (*.*)\0*.*\0";
    ofn.lpstrFile = fileBuf;
    ofn.nMaxFile = MAX_PATH * 2;
    ofn.lpstrTitle = L"Aggiungi programma a bbFrontPanel";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NODEREFERENCELINKS;
    if (GetOpenFileNameW(&ofn)) {
        outPath = fileBuf;
        return true;
    }
    return false;
}

static void HandleDropFiles(AppState* app, HDROP hDrop, bool fromSubpanel) {
    UINT count = DragQueryFileW(hDrop, 0xFFFFFFFF, nullptr, 0);
    POINT dropPt{};
    DragQueryPoint(hDrop, &dropPt);

    int targetSlot = -1;
    bool asSubItem = fromSubpanel;

    if (fromSubpanel) {
        targetSlot = app->openSubpanelIndex;
    } else {
        for (int i = 0; i < SLOT_COUNT; ++i) {
            if (PtInRect(&app->slots[i].iconRect, dropPt) || PtInRect(&app->slots[i].arrowRect, dropPt)) {
                targetSlot = i;
                break;
            }
        }
    }

    if (targetSlot < 0) targetSlot = 0;

    for (UINT i = 0; i < count; ++i) {
        UINT len = DragQueryFileW(hDrop, i, nullptr, 0);
        if (len == 0) continue;
        std::wstring path(len + 1, L'\0');
        DragQueryFileW(hDrop, i, &path[0], len + 1);
        path.resize(len);

        bool putInSub = asSubItem || (i > 0);
        AddProgramToSlot(app, targetSlot, path, putInSub);
    }

    DragFinish(hDrop);
}

// ---------------------------------------------------------------------------
// Hit Testing & Context Menus
// ---------------------------------------------------------------------------
static HitZone HitTestMain(AppState* app, POINT pt) {
    if (PtInRect(&app->minBtnRect, pt)) return HitZone::MinimizeBtn;
    if (pt.x < HANDLE_WIDTH) return HitZone::LeftHandle;
    if (pt.x >= PANEL_WIDTH - HANDLE_WIDTH) return HitZone::RightHandle;
    if (PtInRect(&app->clockRect, pt)) return HitZone::ClockWidget;
    if (PtInRect(&app->calendarRect, pt)) return HitZone::CalendarWidget;
    if (PtInRect(&app->lockRect, pt)) return HitZone::LockBtn;
    if (PtInRect(&app->exitRect, pt)) return HitZone::ExitBtn;

    for (int i = 0; i < 4; ++i) {
        if (PtInRect(&app->wsRects[i], pt)) {
            return static_cast<HitZone>(static_cast<int>(HitZone::WsBtn0) + i);
        }
    }
    for (int i = 0; i < SLOT_COUNT; ++i) {
        if (PtInRect(&app->slots[i].arrowRect, pt)) {
            return static_cast<HitZone>(static_cast<int>(HitZone::SlotArrow0) + i);
        }
        if (PtInRect(&app->slots[i].iconRect, pt)) {
            return static_cast<HitZone>(static_cast<int>(HitZone::SlotIcon0) + i);
        }
    }
    return HitZone::None;
}

static void ShowMainContextMenu(AppState* app, POINT screenPt) {
    HMENU hMenu = CreatePopupMenu();
    const wchar_t* themeLabel = app->theme.usingBBLean
        ? L"Ricarica stile (bbLean attivo)"
        : L"Ricarica stile (Windows attivo)";
    AppendMenuW(hMenu, MF_STRING, IDM_RELOAD_THEME, themeLabel);
    AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hMenu, MF_STRING, IDM_ADD_PROGRAM, L"Aggiungi programma...");
    AppendMenuW(hMenu, MF_STRING, IDM_MINIMIZE_PANEL, L"Riduci a icona");
    AppendMenuW(hMenu, MF_STRING, IDM_RESET_POS, L"Centra in basso sullo schermo");
    AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hMenu, MF_STRING, IDM_EXIT_PANEL, L"Esci da bbFrontPanel");

    SetForegroundWindow(app->hwndMain);
    TrackPopupMenu(hMenu, TPM_RIGHTBUTTON, screenPt.x, screenPt.y, 0, app->hwndMain, nullptr);
    DestroyMenu(hMenu);
}

static void CenterPanelBottom(AppState* app) {
    RECT work{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    app->posX = work.left + ((work.right - work.left) - PANEL_WIDTH) / 2;
    app->posY = work.bottom - PANEL_HEIGHT - 8;
    SetWindowPos(app->hwndMain, nullptr, app->posX, app->posY, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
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
        return TRUE;
    }
    if (!app) return DefWindowProcW(hwnd, msg, wParam, lParam);

    switch (msg) {
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT:
            PaintSubpanel(hwnd, app);
            return 0;
        case WM_DROPFILES:
            HandleDropFiles(app, reinterpret_cast<HDROP>(wParam), true);
            return 0;
        case WM_MOUSEMOVE: {
            POINT pt{ static_cast<short>(LOWORD(lParam)), static_cast<short>(HIWORD(lParam)) };
            int nextHover = -2;
            RECT rc{};
            GetClientRect(hwnd, &rc);
            RECT instRc = { 6, 6, rc.right - 6, 6 + SUBPANEL_INSTALL_H };
            if (PtInRect(&instRc, pt)) {
                nextHover = -1;
            } else if (app->openSubpanelIndex >= 0) {
                int y = instRc.bottom + 6;
                int cnt = static_cast<int>(app->slots[app->openSubpanelIndex].subItems.size());
                for (int i = 0; i < cnt; ++i) {
                    RECT ir = { 6, y, rc.right - 6, y + SUBPANEL_ITEM_H };
                    if (PtInRect(&ir, pt)) { nextHover = i; break; }
                    y += SUBPANEL_ITEM_H + 4;
                }
            }
            if (nextHover != app->subHoverItem) {
                app->subHoverItem = nextHover;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            TRACKMOUSEEVENT tme{ sizeof(tme), TME_LEAVE, hwnd, 0 };
            TrackMouseEvent(&tme);
            return 0;
        }
        case WM_MOUSELEAVE:
            if (app->subHoverItem != -2) {
                app->subHoverItem = -2;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        case WM_LBUTTONUP: {
            if (app->openSubpanelIndex < 0) return 0;
            POINT pt{ static_cast<short>(LOWORD(lParam)), static_cast<short>(HIWORD(lParam)) };
            RECT rc{};
            GetClientRect(hwnd, &rc);
            RECT instRc = { 6, 6, rc.right - 6, 6 + SUBPANEL_INSTALL_H };
            if (PtInRect(&instRc, pt)) {
                int slotIdx = app->openSubpanelIndex;
                std::wstring chosen;
                if (BrowseForProgram(hwnd, chosen)) {
                    AddProgramToSlot(app, slotIdx, chosen, true);
                }
                return 0;
            }
            int y = instRc.bottom + 6;
            auto& items = app->slots[app->openSubpanelIndex].subItems;
            for (size_t i = 0; i < items.size(); ++i) {
                RECT ir = { 6, y, rc.right - 6, y + SUBPANEL_ITEM_H };
                if (PtInRect(&ir, pt)) {
                    LaunchItem copy = items[i];
                    CloseSubpanel(app);
                    LaunchTarget(app, copy);
                    return 0;
                }
                y += SUBPANEL_ITEM_H + 4;
            }
            return 0;
        }
        case WM_RBUTTONUP: {
            if (app->openSubpanelIndex < 0) return 0;
            POINT pt{ static_cast<short>(LOWORD(lParam)), static_cast<short>(HIWORD(lParam)) };
            RECT rc{};
            GetClientRect(hwnd, &rc);
            int y = 6 + SUBPANEL_INSTALL_H + 6;
            auto& items = app->slots[app->openSubpanelIndex].subItems;
            for (size_t i = 0; i < items.size(); ++i) {
                RECT ir = { 6, y, rc.right - 6, y + SUBPANEL_ITEM_H };
                if (PtInRect(&ir, pt)) {
                    app->subContextSlot = app->openSubpanelIndex;
                    app->subContextItem = static_cast<int>(i);
                    POINT spt = pt;
                    ClientToScreen(hwnd, &spt);
                    HMENU hMenu = CreatePopupMenu();
                    AppendMenuW(hMenu, MF_STRING, IDM_SUB_PROMOTE, L"Imposta nello slot principale");
                    AppendMenuW(hMenu, MF_STRING, IDM_SUB_REMOVE, L"Rimuovi dal subpanel");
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
            int sIdx = app->subContextSlot;
            int iIdx = app->subContextItem;
            if (sIdx >= 0 && sIdx < SLOT_COUNT && iIdx >= 0 &&
                iIdx < static_cast<int>(app->slots[sIdx].subItems.size())) {
                if (LOWORD(wParam) == IDM_SUB_PROMOTE) {
                    LaunchItem promoted = app->slots[sIdx].subItems[iIdx];
                    AddProgramToSlot(app, sIdx, promoted.path, false);
                } else if (LOWORD(wParam) == IDM_SUB_REMOVE) {
                    auto& vec = app->slots[sIdx].subItems;
                    if (vec[iIdx].hIcon48) DestroyIcon(vec[iIdx].hIcon48);
                    if (vec[iIdx].hIcon32) DestroyIcon(vec[iIdx].hIcon32);
                    vec.erase(vec.begin() + iIdx);
                    SaveConfig(app);
                    RepositionAndShowSubpanel(app, sIdx);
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
        return TRUE;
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
        return TRUE;
    }
    if (!app) return DefWindowProcW(hwnd, msg, wParam, lParam);

    if (msg == BB_RECONFIGURE) {
        RefreshTheme(app);
        return 0;
    }
    if (msg == BB_DESKTOPINFO) {
        HandleBBDesktopInfo(app, lParam);
        return 0;
    }
    if (msg == BB_WORKSPACE) {
        if (wParam < 4u && lParam == 0) {
            app->activeWorkspace = static_cast<int>(wParam);
            InvalidateRect(hwnd, &app->switchRect, FALSE);
        } else if (wParam == BBWS_SWITCHTODESK && lParam >= 0 && lParam < 4) {
            app->activeWorkspace = static_cast<int>(lParam);
            InvalidateRect(hwnd, &app->switchRect, FALSE);
        }
        return 0;
    }

    switch (msg) {
        case WM_ERASEBKGND:
            return 1;

        case WM_SYSCOLORCHANGE:
        case WM_SETTINGCHANGE:
            RefreshTheme(app);
            return 0;

        case WM_SIZE:
            if (wParam == SIZE_MINIMIZED) {
                CloseSubpanel(app);
                if (app->hwndCal) ShowWindow(app->hwndCal, SW_HIDE);
            }
            return 0;

        case WM_PAINT:
            PaintMainPanel(hwnd, app);
            return 0;

        case WM_NCHITTEST: {
            POINT pt{ static_cast<short>(LOWORD(lParam)), static_cast<short>(HIWORD(lParam)) };
            ScreenToClient(hwnd, &pt);
            HitZone z = HitTestMain(app, pt);
            if (z == HitZone::LeftHandle || z == HitZone::RightHandle) {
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
            POINT spt{ static_cast<short>(LOWORD(lParam)), static_cast<short>(HIWORD(lParam)) };
            ClientToScreen(hwnd, &spt);
            ShowMainContextMenu(app, spt);
            return 0;
        }

        case WM_MOUSEMOVE: {
            POINT pt{ static_cast<short>(LOWORD(lParam)), static_cast<short>(HIWORD(lParam)) };
            HitZone z = HitTestMain(app, pt);
            if (z != app->hoverZone) {
                app->hoverZone = z;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            if (!app->trackingMouse) {
                TRACKMOUSEEVENT tme{ sizeof(tme), TME_LEAVE, hwnd, 0 };
                TrackMouseEvent(&tme);
                app->trackingMouse = true;
            }
            return 0;
        }

        case WM_MOUSELEAVE:
            app->trackingMouse = false;
            if (app->hoverZone != HitZone::None || app->pressedZone != HitZone::None) {
                app->hoverZone = HitZone::None;
                app->pressedZone = HitZone::None;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;

        case WM_LBUTTONDOWN: {
            POINT pt{ static_cast<short>(LOWORD(lParam)), static_cast<short>(HIWORD(lParam)) };
            app->pressedZone = HitTestMain(app, pt);
            SetCapture(hwnd);
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }

        case WM_LBUTTONUP: {
            if (GetCapture() == hwnd) ReleaseCapture();
            POINT pt{ static_cast<short>(LOWORD(lParam)), static_cast<short>(HIWORD(lParam)) };
            HitZone released = HitTestMain(app, pt);
            HitZone clicked = (released == app->pressedZone) ? released : HitZone::None;
            app->pressedZone = HitZone::None;
            InvalidateRect(hwnd, nullptr, FALSE);

            if (clicked == HitZone::MinimizeBtn) {
                CloseSubpanel(app);
                ShowWindow(app->hwndCal, SW_HIDE);
                ShowWindow(hwnd, SW_MINIMIZE);
            } else if (clicked == HitZone::CalendarWidget) {
                CloseSubpanel(app);
                ToggleCalendarPopup(app);
            } else if (clicked == HitZone::LockBtn) {
                TriggerActivityLed(app);
                LockWorkStation();
            } else if (clicked == HitZone::ExitBtn) {
                DestroyWindow(hwnd);
            } else if (clicked >= HitZone::WsBtn0 && clicked <= HitZone::WsBtn3) {
                int wsIdx = static_cast<int>(clicked) - static_cast<int>(HitZone::WsBtn0);
                SwitchWorkspace(app, wsIdx);
            } else if (clicked >= HitZone::SlotArrow0 && clicked <= HitZone::SlotArrow5) {
                int sIdx = static_cast<int>(clicked) - static_cast<int>(HitZone::SlotArrow0);
                if (app->openSubpanelIndex == sIdx) CloseSubpanel(app);
                else RepositionAndShowSubpanel(app, sIdx);
            } else if (clicked >= HitZone::SlotIcon0 && clicked <= HitZone::SlotIcon5) {
                int sIdx = static_cast<int>(clicked) - static_cast<int>(HitZone::SlotIcon0);
                CloseSubpanel(app);
                LaunchTarget(app, app->slots[sIdx].primary);
            }
            return 0;
        }

        case WM_EXITSIZEMOVE: {
            RECT wr{};
            GetWindowRect(hwnd, &wr);
            app->posX = wr.left;
            app->posY = wr.top;
            SaveConfig(app);
            if (app->openSubpanelIndex >= 0) {
                RepositionAndShowSubpanel(app, app->openSubpanelIndex);
            }
            return 0;
        }

        case WM_DROPFILES:
            HandleDropFiles(app, reinterpret_cast<HDROP>(wParam), false);
            return 0;

        case WM_COMMAND: {
            switch (LOWORD(wParam)) {
                case IDM_RELOAD_THEME:
                    SyncBBLeanConnection(app);
                    RefreshTheme(app);
                    break;
                case IDM_ADD_PROGRAM: {
                    std::wstring chosen;
                    if (BrowseForProgram(hwnd, chosen)) {
                        int slot = (app->openSubpanelIndex >= 0) ? app->openSubpanelIndex : 2;
                        AddProgramToSlot(app, slot, chosen, true);
                        RepositionAndShowSubpanel(app, slot);
                    }
                    break;
                }
                case IDM_MINIMIZE_PANEL:
                    CloseSubpanel(app);
                    ShowWindow(hwnd, SW_MINIMIZE);
                    break;
                case IDM_RESET_POS:
                    CenterPanelBottom(app);
                    break;
                case IDM_EXIT_PANEL:
                    DestroyWindow(hwnd);
                    break;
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
            if (cds && cds->dwData == BB_BROADCAST && cds->lpData && cds->cbData > 0) {
                std::string msgStr(static_cast<const char*>(cds->lpData), cds->cbData);
                std::string low = ToLowerA(msgStr);
                for (int i = 0; i < 4; ++i) {
                    char target[32]{};
                    std::snprintf(target, sizeof(target), "workspace%d", i + 1);
                    if (low.find(target) != std::string::npos) {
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
            RECT wr{};
            if (!IsIconic(hwnd) && GetWindowRect(hwnd, &wr)) {
                app->posX = wr.left;
                app->posY = wr.top;
            }
            SaveConfig(app);

            if (app->bbRegistered && app->hBB && IsWindow(app->hBB)) {
                SendMessageW(app->hBB, BB_UNREGISTERMESSAGE,
                             reinterpret_cast<WPARAM>(hwnd),
                             reinterpret_cast<LPARAM>(app->bbMessages));
            }
            for (int i = 0; i < SLOT_COUNT; ++i) {
                if (app->slots[i].primary.hIcon48) DestroyIcon(app->slots[i].primary.hIcon48);
                if (app->slots[i].primary.hIcon32) DestroyIcon(app->slots[i].primary.hIcon32);
                for (auto& sub : app->slots[i].subItems) {
                    if (sub.hIcon48) DestroyIcon(sub.hIcon48);
                    if (sub.hIcon32) DestroyIcon(sub.hIcon32);
                }
            }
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

// ---------------------------------------------------------------------------
// Application Entry Point
// ---------------------------------------------------------------------------
int WINAPI WinMain(HINSTANCE hInst, HINSTANCE, LPSTR, int nCmdShow) {
    AppState app{};

    wchar_t modPath[MAX_PATH]{};
    GetModuleFileNameW(nullptr, modPath, MAX_PATH);
    std::wstring fullExe(modPath);
    size_t slash = fullExe.find_last_of(L"\\/");
    app.exeDir = (slash == std::wstring::npos) ? L"." : fullExe.substr(0, slash);
    app.iniPath = app.exeDir + L"\\bbFrontPanel.ini";

    LoadConfig(&app);

    WNDCLASSEXW wcMain{};
    wcMain.cbSize = sizeof(wcMain);
    wcMain.style = CS_DBLCLKS;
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

    RECT work{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    int vLeft = GetSystemMetrics(SM_XVIRTUALSCREEN);
    int vTop = GetSystemMetrics(SM_YVIRTUALSCREEN);
    int vW = GetSystemMetrics(SM_CXVIRTUALSCREEN);
    int vH = GetSystemMetrics(SM_CYVIRTUALSCREEN);

    if (app.posX < vLeft || app.posX > vLeft + vW - 40 ||
        app.posY < vTop  || app.posY > vTop + vH - 40) {
        app.posX = work.left + ((work.right - work.left) - PANEL_WIDTH) / 2;
        app.posY = work.bottom - PANEL_HEIGHT - 8;
    }

    ComputeLayout(&app);
    app.theme = BuildWindowsTheme();
    RebuildFonts(&app);

    // Borderless normal window (WS_POPUP | WS_MINIMIZEBOX | WS_SYSMENU) WITHOUT WS_EX_TOOLWINDOW
    HWND hwndMain = CreateWindowExW(
        0,
        L"bbFrontPanelClass",
        L"bbFrontPanel",
        WS_POPUP | WS_MINIMIZEBOX | WS_SYSMENU,
        app.posX, app.posY, PANEL_WIDTH, PANEL_HEIGHT,
        nullptr, nullptr, hInst, &app
    );
    if (!hwndMain) return 1;

    app.hwndSub = CreateWindowExW(
        WS_EX_TOOLWINDOW | WS_EX_TOPMOST,
        L"bbFrontPanelSubpanelClass",
        L"bbFrontPanelSubpanel",
        WS_POPUP,
        0, 0, SUBPANEL_WIDTH, 100,
        hwndMain, nullptr, hInst, &app
    );

    app.hwndCal = CreateWindowExW(
        WS_EX_TOOLWINDOW | WS_EX_TOPMOST,
        L"bbFrontPanelCalendarClass",
        L"bbFrontPanelCalendar",
        WS_POPUP,
        0, 0, 216, 186,
        hwndMain, nullptr, hInst, &app
    );

    DragAcceptFiles(hwndMain, TRUE);
    DragAcceptFiles(app.hwndSub, TRUE);

    SyncBBLeanConnection(&app);
    RefreshTheme(&app);

    SetTimer(hwndMain, TIMER_CLOCK, 1000, nullptr);
    SetTimer(hwndMain, TIMER_BB_CHECK, 3000, nullptr);

    ShowWindow(hwndMain, nCmdShow);
    UpdateWindow(hwndMain);

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return static_cast<int>(msg.wParam);
}
