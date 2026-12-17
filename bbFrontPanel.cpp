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
#define WINVER 0x0A00
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#ifndef NTDDI_VERSION
#define NTDDI_VERSION 0x0A000004
#endif

#include <windows.h>
#include <ole2.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <objbase.h>
#include <psapi.h>
#include <commdlg.h>
#include <commctrl.h>
#include <gdiplus.h>
#include <wincodec.h>
#include <d2d1.h>

#include <algorithm>
#include <cctype>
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
#include <unordered_map>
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
    IDM_TOGGLE_BB_STICKY,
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
    IDM_SLOT_SET_TRASH,
    IDM_SLOT_RENAME,
    IDM_SLOT_CLEAR_ICON,
    IDM_EMPTY_TRASH,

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
    TIMER_CLOCK       = 1,
    TIMER_ACTIVITY    = 2,
    TIMER_BB_CHECK    = 3,
    TIMER_RECYCLE_BIN = 4,
    TIMER_WS_LAUNCH   = 5
};
static constexpr UINT WM_APP_RESTORE_PANEL = WM_APP + 42;

// Layout geometry (Compact 32x32 Front Panel proportions)
static constexpr int PANEL_HEIGHT       = 64;
static constexpr int HANDLE_WIDTH       = 18;
static constexpr int HANDLE_BTN_SIZE    = 12;
static constexpr int SLOT_WIDTH         = 42;
static constexpr int SLOT_GAP           = 2;
static constexpr int MAX_SLOTS_PER_SIDE = 12;
static constexpr int MAX_WORKSPACES     = 16;
static constexpr int SUBPANEL_WIDTH     = 164;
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
    bool subDetached = false;
    POINT subDetachedPos{ 0, 0 };
    POINT subAnchorPos{ 0, 0 };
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
    int activeWorkspace = 0;
    bool debugLog = false;
    std::vector<std::wstring> wsNames = { L"One", L"Two", L"Three", L"Four" };
    std::vector<std::wstring> customWsNames = { L"One", L"Two", L"Three", L"Four" };

    std::vector<MainSlot> leftSlots;
    std::vector<MainSlot> rightSlots;
    LaunchItem switchPos3; // Optional custom control for Switch Position 3 (Blank by default)
    std::vector<std::wstring> pendingWsLaunchPaths;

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
    bool recycleBinFull = false;
    bool recycleBinQueried = false;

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
    std::vector<RECT> wsRects;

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

static void ComputeLayout(AppState* app);
static void RelayoutAndResizePanel(AppState* app);

// ---------------------------------------------------------------------------
// Dynamic Advapi32 Registry Helpers (no extra -ladvapi32 linker flag needed)
// ---------------------------------------------------------------------------
typedef LONG (WINAPI* PFN_RegOpenKeyExW)(HKEY, LPCWSTR, DWORD, REGSAM, PHKEY);
typedef LONG (WINAPI* PFN_RegQueryValueExW)(HKEY, LPCWSTR, LPDWORD, LPDWORD, LPBYTE, LPDWORD);
typedef LONG (WINAPI* PFN_RegCloseKey)(HKEY);

static bool g_dndLogEnabled = false;
static std::wstring g_dndLogPath;

static void InitDndLogPath(const std::wstring& iniPath, bool enabled) {
    g_dndLogEnabled = enabled;
    if (!enabled) {
        g_dndLogPath.clear();
        return;
    }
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
    if (!g_dndLogEnabled || g_dndLogPath.empty()) return;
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

static void LogShellExecuteFailure(const wchar_t* context, const wchar_t* verb,
                                   const wchar_t* target, const wchar_t* args, HINSTANCE hRes) {
    long long code = static_cast<long long>(reinterpret_cast<INT_PTR>(hRes));
    if (code <= 32) {
        DWORD err = GetLastError();
        DndLog(L"ShellExecuteW failed [%s] rc=%lld err=%u verb=%s target=%s args=%s",
               context ? context : L"",
               code,
               static_cast<unsigned>(err),
               verb ? verb : L"(default)",
               target ? target : L"",
               args ? args : L"");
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

static bool ReadRegString(HKEY root, const wchar_t* subKey, const wchar_t* valueName, std::wstring& out) {
    static RegApi reg;
    if (!reg.valid()) return false;
    HKEY hk = nullptr;
    if (reg.openKey(root, subKey, 0, KEY_READ, &hk) != ERROR_SUCCESS) return false;
    DWORD type = 0, cb = 0;
    if (reg.queryVal(hk, valueName, nullptr, &type, nullptr, &cb) != ERROR_SUCCESS ||
        cb == 0 || (type != REG_SZ && type != REG_EXPAND_SZ)) {
        reg.closeKey(hk);
        return false;
    }
    std::vector<wchar_t> buf(cb / sizeof(wchar_t) + 2, L'\0');
    LONG rc = reg.queryVal(hk, valueName, nullptr, &type, reinterpret_cast<LPBYTE>(buf.data()), &cb);
    reg.closeKey(hk);
    if (rc != ERROR_SUCCESS || (type != REG_SZ && type != REG_EXPAND_SZ)) return false;
    std::wstring raw(buf.data());
    if (type == REG_EXPAND_SZ) {
        wchar_t expBuf[MAX_PATH * 2]{};
        if (ExpandEnvironmentStringsW(raw.c_str(), expBuf, MAX_PATH * 2) > 0) {
            raw = expBuf;
        }
    }
    out = raw;
    return !out.empty();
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

static COLORREF AutoContrastText(COLORREF bg) {
    return (ColorLuminance(bg) > 136) ? RGB(16, 18, 24) : RGB(246, 248, 252);
}

static ThemePalette BuildWindowsTheme() {
    ThemePalette t{};
    t.usingBBLean = false;
    t.is070 = false;

    DWORD lightVal = 1;
    if (!ReadRegDword(HKEY_CURRENT_USER,
                      L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                      L"SystemUsesLightTheme", lightVal)) {
        ReadRegDword(HKEY_CURRENT_USER,
                     L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                     L"AppsUseLightTheme", lightVal);
    }
    bool isLight = (lightVal != 0);

    DWORD accentAbgr = 0;
    bool hasAccent = ReadRegDword(HKEY_CURRENT_USER,
        L"Software\\Microsoft\\Windows\\DWM", L"AccentColor", accentAbgr);
    COLORREF fallbackAccent = RGB(76, 122, 178);
    COLORREF accent = hasAccent
        ? RGB(accentAbgr & 0xFF, (accentAbgr >> 8) & 0xFF, (accentAbgr >> 16) & 0xFF)
        : fallbackAccent;

    NONCLIENTMETRICSW ncm{};
    ncm.cbSize = sizeof(ncm);
    if (SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0) && ncm.lfMessageFont.lfFaceName[0]) {
        t.fontName = ncm.lfMessageFont.lfFaceName;
    } else {
        t.fontName = L"Segoe UI";
    }

    COLORREF basePanel = isLight ? RGB(228, 232, 238) : RGB(42, 45, 52);
    COLORREF baseWell  = isLight ? RGB(206, 211, 220) : RGB(30, 32, 38);
    COLORREF baseBtn   = isLight ? RGB(234, 237, 242) : RGB(54, 58, 67);
    COLORREF baseBtnP  = isLight ? RGB(196, 202, 214) : RGB(33, 36, 43);

    t.panel = MakeSolidSurf(basePanel, false, false);
    t.well = MakeSolidSurf(baseWell, true, false);
    t.button = MakeSolidSurf(baseBtn, false, false);
    t.buttonPressed = MakeSolidSurf(baseBtnP, true, false);
    t.clockSurf = t.panel;
    t.clockSurf.parentRelative = true;

    t.panelText = AutoContrastText(basePanel);
    t.buttonPicColor = MixColor(t.panelText, basePanel, 0.22);
    t.borderColor = isLight ? RGB(130, 136, 148) : RGB(74, 79, 90);

    COLORREF trayC = MixColor(basePanel, accent, isLight ? 0.16 : 0.14);
    t.iconTray = MakeSolidSurf(trayC, true, true);
    t.trayText = AutoContrastText(trayC);

    COLORREF wsBase = MixColor(baseBtn, accent, isLight ? 0.24 : 0.20);
    t.switchWell = MakeSolidSurf(baseWell, true, false);
    t.wsNormal = MakeSolidSurf(wsBase, false, false);
    t.wsNormalText = AutoContrastText(wsBase);

    COLORREF wsAct = MixColor(accent, basePanel, isLight ? 0.18 : 0.22);
    if (std::abs(ColorLuminance(wsAct) - ColorLuminance(wsBase)) < 24) {
        wsAct = isLight ? ScaleColor(accent, 0.82) : MixColor(accent, RGB(235, 240, 248), 0.20);
    }
    t.activeWs = MakeSolidSurf(wsAct, true, false);
    t.activeWs.colorTo = ScaleColor(wsAct, 0.88);
    t.activeWs.gradient = true;
    t.activeWs.texType = BB_TEX_VERTICAL;
    t.activeWsText = AutoContrastText(wsAct);
    t.activeWsOutline = accent;

    t.calBannerBg = accent;
    t.calBannerText = AutoContrastText(t.calBannerBg);
    t.calPageBg = isLight ? RGB(248, 249, 252) : RGB(35, 38, 46);
    t.calPageText = isLight ? RGB(22, 24, 32) : RGB(238, 241, 247);

    t.clockFaceBg = isLight
        ? MixColor(trayC, RGB(246, 248, 252), 0.55)
        : MixColor(trayC, RGB(30, 33, 41), 0.45);
    t.clockHands = AutoContrastText(t.clockFaceBg);

    t.ledOn = RGB(236, 212, 54);
    t.ledOff = isLight ? RGB(132, 138, 146) : RGB(84, 89, 98);

    t.menuTitle = MakeSolidSurf(accent, false, false);
    t.menuTitleText = AutoContrastText(accent);
    t.menuFrame = t.panel;
    t.menuFrameText = t.panelText;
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

static void ParseWorkspaceNamesList(const std::string& raw, std::vector<std::wstring>& outNames) {
    outNames.clear();
    std::stringstream ss(raw);
    std::string item;
    while (std::getline(ss, item, ',') && static_cast<int>(outNames.size()) < MAX_WORKSPACES) {
        std::string t = TrimA(item);
        if (!t.empty()) {
            outNames.push_back(Utf8OrAnsiToWide(t));
        } else {
            outNames.push_back(L"");
        }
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

static bool IsWorkspacesCountKey(const std::string& keyLower) {
    if (keyLower == "session.screen0.workspaces" ||
        keyLower == "session.workspaces" ||
        keyLower == "workspaces") {
        return true;
    }
    const std::string suf = ".workspaces";
    return keyLower.size() > suf.size() &&
           keyLower.compare(keyLower.size() - suf.size(), suf.size(), suf) == 0;
}

static std::wstring FormatWorkspaceButtonName(const std::wstring& raw, int index) {
    if (raw.empty()) {
        static const wchar_t* defNames[8] = {
            L"One", L"Two", L"Three", L"Four", L"Five", L"Six", L"Seven", L"Eight"
        };
        if (index >= 0 && index < 8) return defNames[index];
        return L"WS " + std::to_wstring(index + 1);
    }
    return raw;
}

static bool ReadBBLeanWorkspaceNamesFromRcText(const std::string& rcContent,
                                               std::vector<std::wstring>& outNames,
                                               int& outCount) {
    std::istringstream rcStream(rcContent);
    std::string line;
    bool firstLine = true;
    bool foundNames = false;
    bool foundCount = false;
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
        if (IsWorkspacesCountKey(key)) {
            int cnt = std::atoi(val.c_str());
            if (cnt >= 1 && cnt <= MAX_WORKSPACES) {
                outCount = cnt;
                foundCount = true;
            }
        } else if (IsWorkspaceNamesKey(key) && !val.empty()) {
            ParseWorkspaceNamesList(val, outNames);
            foundNames = true;
        }
    }
    return foundNames || foundCount;
}

static bool ReadBBLeanWorkspaceNamesFromDir(const std::wstring& bbDir, const std::string& primaryRcContent,
                                             std::vector<std::wstring>& outNames) {
    std::vector<std::wstring> parsedNames;
    int parsedCount = 0;
    bool found = false;

    if (!primaryRcContent.empty() && ReadBBLeanWorkspaceNamesFromRcText(primaryRcContent, parsedNames, parsedCount)) {
        found = true;
    } else {
        static const wchar_t* extraFiles[3] = { L"\\extensions.rc", L"\\bblean.rc", L"\\bbLean.rc" };
        for (const wchar_t* fname : extraFiles) {
            std::string extra;
            if (ReadFileBytes(bbDir + fname, extra) &&
                ReadBBLeanWorkspaceNamesFromRcText(extra, parsedNames, parsedCount)) {
                found = true;
                break;
            }
        }
    }

    int targetCount = parsedCount > 0
        ? std::max(1, std::min(MAX_WORKSPACES, parsedCount))
        : (!parsedNames.empty() ? std::max(1, std::min(MAX_WORKSPACES, static_cast<int>(parsedNames.size()))) : 4);

    outNames.resize(static_cast<size_t>(targetCount));
    for (int i = 0; i < targetCount; ++i) {
        std::wstring raw = (i < static_cast<int>(parsedNames.size())) ? parsedNames[static_cast<size_t>(i)] : L"";
        outNames[static_cast<size_t>(i)] = FormatWorkspaceButtonName(raw, i);
    }
    return found;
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

    std::vector<std::wstring> nextNames;
    ReadBBLeanWorkspaceNamesFromDir(bbDir, rcContent, nextNames);

    if (app->wsNames != nextNames) {
        app->wsNames = std::move(nextNames);
        if (!app->wsNames.empty() && app->activeWorkspace >= static_cast<int>(app->wsNames.size())) {
            app->activeWorkspace = static_cast<int>(app->wsNames.size()) - 1;
        }
        if (app->hwndMain) {
            RelayoutAndResizePanel(app);
        } else {
            ComputeLayout(app);
        }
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

    int wsCount = static_cast<int>(app->wsNames.size());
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
                if (idx >= wsCount) extras.push_back(TrimA(item));
                ++idx;
            }

            std::string newVal;
            for (int i = 0; i < wsCount; ++i) {
                if (i > 0) newVal += ", ";
                std::wstring safe = app->wsNames[static_cast<size_t>(i)];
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
        for (int i = 0; i < wsCount; ++i) {
            if (i > 0) newVal += ", ";
            std::wstring safe = app->wsNames[static_cast<size_t>(i)];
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
    if (!ReadFileBytes(rcPath, rcContent)) {
        DndLog(L"ReadBBLeanStyle failed to read rcPath=%s err=%u",
               rcPath.c_str(), static_cast<unsigned>(GetLastError()));
        return false;
    }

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

    std::vector<std::wstring> parsedNames;
    ReadBBLeanWorkspaceNamesFromDir(bbDir, rcContent, parsedNames);
    app->wsNames = std::move(parsedNames);
    if (styleRel.empty()) return false;

    std::wstring stylePath = ResolveBBPath(bbDir, styleRel);
    std::string styleContent;
    if (!ReadFileBytes(stylePath, styleContent)) {
        DndLog(L"ReadBBLeanStyle failed to read stylePath=%s err=%u",
               stylePath.c_str(), static_cast<unsigned>(GetLastError()));
        return false;
    }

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

    COLORREF clkBgMid = bb.clockSurf.parentRelative
        ? (bb.iconTray.parentRelative ? panelMid : trayMid)
        : MixColor(bb.clockSurf.color, bb.clockSurf.colorTo, 0.5);
    bb.clockFaceBg = (ColorLuminance(clkBgMid) > 128)
        ? MixColor(clkBgMid, RGB(255, 255, 255), 0.25)
        : MixColor(clkBgMid, RGB(255, 255, 255), 0.14);
    COLORREF clkTextCand = tbClock.hasText ? tbClock.textColor : bb.trayText;
    bb.clockHands = (std::abs(ColorLuminance(clkTextCand) - ColorLuminance(clkBgMid)) >= 65)
        ? clkTextCand
        : AutoContrastText(clkBgMid);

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
        next = BuildWindowsTheme();
        app->wsNames = app->customWsNames;
        if (app->wsNames.empty()) {
            app->wsNames = { L"One", L"Two", L"Three", L"Four" };
        }
    }
    if (!app->wsNames.empty() && app->activeWorkspace >= static_cast<int>(app->wsNames.size())) {
        app->activeWorkspace = static_cast<int>(app->wsNames.size()) - 1;
    }
    app->theme = next;
    RebuildFonts(app);
    if (app->hwndMain) {
        RelayoutAndResizePanel(app);
    } else {
        ComputeLayout(app);
    }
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

static bool IsTrashPath(const std::wstring& path) {
    std::wstring low = ToLowerW(path);
    return low == L"explorer.exe shell:recyclebinfolder" ||
           low == L"shell:recyclebinfolder" ||
           low == L"::{645ff040-5081-101b-9f08-00aa002f954e}" ||
           low == L"explorer.exe ::{645ff040-5081-101b-9f08-00aa002f954e}";
}

static bool IsPrinterPath(const std::wstring& path) {
    std::wstring low = ToLowerW(path);
    return low.find(L"printersfolder") != std::wstring::npos ||
           low == L"control.exe printers" ||
           low == L"control printers";
}

static bool QueryRecycleBinHasItems() {
    SHQUERYRBINFO rbInfo{};
    rbInfo.cbSize = sizeof(rbInfo);
    HRESULT hr = SHQueryRecycleBinW(nullptr, &rbInfo);
    if (FAILED(hr)) {
        DndLog(L"SHQueryRecycleBinW failed hr=0x%08X", static_cast<unsigned>(hr));
        return false;
    }
    return rbInfo.i64NumItems > 0;
}

static std::wstring NormalizePath(const std::wstring& p) {
    std::wstring low = ToLowerW(p);
    if (low == L"control.exe printers" || low == L"control printers" || low == L"control.exe /printers") {
        return L"explorer.exe shell:PrintersFolder";
    }
    return p;
}

static bool ExtractXmlAttrValueA(const std::string& tag, const char* attrName, std::string& outVal) {
    size_t nameLen = std::strlen(attrName);
    size_t pos = 0;
    while (pos < tag.size()) {
        // Find attrName preceded by whitespace
        while (pos < tag.size() && !std::isspace(static_cast<unsigned char>(tag[pos]))) ++pos;
        while (pos < tag.size() && std::isspace(static_cast<unsigned char>(tag[pos]))) ++pos;
        if (pos + nameLen >= tag.size()) break;

        bool match = true;
        for (size_t k = 0; k < nameLen; ++k) {
            if (std::tolower(static_cast<unsigned char>(tag[pos + k])) !=
                std::tolower(static_cast<unsigned char>(attrName[k]))) {
                match = false;
                break;
            }
        }
        if (match) {
            size_t p = pos + nameLen;
            while (p < tag.size() && std::isspace(static_cast<unsigned char>(tag[p]))) ++p;
            if (p < tag.size() && tag[p] == '=') {
                ++p;
                while (p < tag.size() && std::isspace(static_cast<unsigned char>(tag[p]))) ++p;
                if (p < tag.size() && (tag[p] == '"' || tag[p] == '\'')) {
                    char q = tag[p++];
                    size_t endQ = tag.find(q, p);
                    if (endQ != std::string::npos) {
                        outVal = tag.substr(p, endQ - p);
                        return true;
                    }
                }
            }
        }
        // Skip quoted attribute value if any so we don't match inside quotes
        while (pos < tag.size() && !std::isspace(static_cast<unsigned char>(tag[pos]))) {
            if (tag[pos] == '"' || tag[pos] == '\'') {
                char q = tag[pos++];
                while (pos < tag.size() && tag[pos] != q) ++pos;
                if (pos < tag.size()) ++pos;
            } else {
                ++pos;
            }
        }
    }
    return false;
}

static bool ParseSvgLengthPxA(const std::string& raw, float& outPx) {
    std::string s = TrimA(raw);
    if (s.empty() || s.find('%') != std::string::npos) return false;
    char* endPtr = nullptr;
    double val = std::strtod(s.c_str(), &endPtr);
    if (endPtr == s.c_str() || val <= 0.0) return false;
    std::string unit = ToLowerA(TrimA(endPtr));
    if (unit == "pt") val *= (96.0 / 72.0);
    else if (unit == "in") val *= 96.0;
    else if (unit == "cm") val *= (96.0 / 2.54);
    else if (unit == "mm") val *= (96.0 / 25.4);
    else if (!unit.empty() && unit != "px") return false;
    outPx = static_cast<float>(val);
    return true;
}

static void ParseSvgDimensionsA(const std::string& svgUtf8, float& outW, float& outH, bool& outHasExplicitSize) {
    outW = 0.0f;
    outH = 0.0f;
    outHasExplicitSize = false;

    std::string low;
    low.resize(svgUtf8.size());
    for (size_t i = 0; i < svgUtf8.size(); ++i) {
        low[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(svgUtf8[i])));
    }

    size_t pos = 0;
    while ((pos = low.find("<svg", pos)) != std::string::npos) {
        size_t nextCh = pos + 4;
        if (nextCh < low.size() &&
            (std::isspace(static_cast<unsigned char>(low[nextCh])) || low[nextCh] == '>')) {
            size_t tagEnd = svgUtf8.find('>', nextCh);
            if (tagEnd == std::string::npos) return;
            std::string tag = svgUtf8.substr(pos, tagEnd - pos + 1);

            float w = 0.0f, h = 0.0f;
            bool hasW = false, hasH = false;
            std::string wStr, hStr, vbStr;
            if (ExtractXmlAttrValueA(tag, "width", wStr)) hasW = ParseSvgLengthPxA(wStr, w);
            if (ExtractXmlAttrValueA(tag, "height", hStr)) hasH = ParseSvgLengthPxA(hStr, h);

            float vbW = 0.0f, vbH = 0.0f;
            bool hasVb = false;
            if (ExtractXmlAttrValueA(tag, "viewbox", vbStr)) {
                for (char& c : vbStr) {
                    if (c == ',') c = ' ';
                }
                std::istringstream vss(vbStr);
                double vx = 0, vy = 0, vw = 0, vh = 0;
                if ((vss >> vx >> vy >> vw >> vh) && vw > 0.0 && vh > 0.0) {
                    vbW = static_cast<float>(vw);
                    vbH = static_cast<float>(vh);
                    hasVb = true;
                }
            }

            if (hasW && hasH) {
                outW = w;
                outH = h;
                outHasExplicitSize = true;
            } else if (hasW && !hasH) {
                outW = w;
                outH = hasVb ? (w * vbH / vbW) : w;
                outHasExplicitSize = true;
            } else if (!hasW && hasH) {
                outH = h;
                outW = hasVb ? (h * vbW / vbH) : h;
                outHasExplicitSize = true;
            }
            return;
        }
        pos += 4;
    }
}

static bool RenderSvgDocumentToD2DDC5(IUnknown* pDC5, const std::string& svgBytes, int desiredSize,
                                      const std::wstring& path) {
    if (!pDC5 || svgBytes.empty() || desiredSize <= 0) return false;

    void** dc5Vtbl = nullptr;
    std::memcpy(&dc5Vtbl, pDC5, sizeof(dc5Vtbl));
    if (!dc5Vtbl) return false;

    // Verified Windows SDK COM vtable layout (IUnknown + ID2D1Resource + ID2D1RenderTarget +
    // ID2D1DeviceContext + ID2D1DeviceContext1..4 = 115 slots; DC5[0]=CreateSvgDocument, DC5[1]=DrawSvgDocument).
    using PFN_DC5_CreateSvgDocument = HRESULT (STDMETHODCALLTYPE*)(
        void* thisPtr,
        IStream* inputXmlStream,
        D2D1_SIZE_F viewportSize,
        IUnknown** svgDocument);
    using PFN_DC5_DrawSvgDocument = void (STDMETHODCALLTYPE*)(
        void* thisPtr,
        IUnknown* svgDocument);

    PFN_DC5_CreateSvgDocument pfnCreateSvgDocument = nullptr;
    PFN_DC5_DrawSvgDocument pfnDrawSvgDocument = nullptr;
    std::memcpy(&pfnCreateSvgDocument, &dc5Vtbl[115], sizeof(pfnCreateSvgDocument));
    std::memcpy(&pfnDrawSvgDocument, &dc5Vtbl[116], sizeof(pfnDrawSvgDocument));
    if (!pfnCreateSvgDocument || !pfnDrawSvgDocument) return false;

    HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, svgBytes.size());
    if (!hMem) return false;
    void* pMem = GlobalLock(hMem);
    if (!pMem) {
        GlobalFree(hMem);
        return false;
    }
    std::memcpy(pMem, svgBytes.data(), svgBytes.size());
    GlobalUnlock(hMem);

    IStream* pStream = nullptr;
    HRESULT hr = CreateStreamOnHGlobal(hMem, TRUE, &pStream);
    if (FAILED(hr) || !pStream) {
        GlobalFree(hMem);
        DndLog(L"LoadSvgFileDirect2D CreateStreamOnHGlobal failed hr=0x%08X", static_cast<unsigned>(hr));
        return false;
    }

    float svgW = 0.0f, svgH = 0.0f;
    bool hasExplicitSize = false;
    ParseSvgDimensionsA(svgBytes, svgW, svgH, hasExplicitSize);

    float vpW = hasExplicitSize ? svgW : static_cast<float>(desiredSize);
    float vpH = hasExplicitSize ? svgH : static_cast<float>(desiredSize);

    IUnknown* pSvgDoc = nullptr;
    bool ok = false;
    hr = pfnCreateSvgDocument(pDC5, pStream, D2D1_SIZE_F{ vpW, vpH }, &pSvgDoc);
    if (SUCCEEDED(hr) && pSvgDoc) {
        // ID2D1DeviceContext5 single-inherits ID2D1RenderTarget (same vtable prefix slots 0..56).
        ID2D1RenderTarget* pDrawRT = reinterpret_cast<ID2D1RenderTarget*>(pDC5);
        pDrawRT->BeginDraw();
        D2D1_COLOR_F clearCol{};
        pDrawRT->Clear(&clearCol);
        if (hasExplicitSize && svgW > 0.0f && svgH > 0.0f) {
            float sx = static_cast<float>(desiredSize) / svgW;
            float sy = static_cast<float>(desiredSize) / svgH;
            float sc = (std::min)(sx, sy);
            float dx = (static_cast<float>(desiredSize) - svgW * sc) * 0.5f;
            float dy = (static_cast<float>(desiredSize) - svgH * sc) * 0.5f;
            D2D1_MATRIX_3X2_F xf{};
            xf._11 = sc;
            xf._22 = sc;
            xf._31 = dx;
            xf._32 = dy;
            pDrawRT->SetTransform(&xf);
        }
        pfnDrawSvgDocument(pDC5, pSvgDoc);
        hr = pDrawRT->EndDraw(nullptr, nullptr);
        if (SUCCEEDED(hr)) {
            ok = true;
        } else {
            DndLog(L"LoadSvgFileDirect2D EndDraw failed hr=0x%08X path=%s",
                   static_cast<unsigned>(hr), path.c_str());
        }
        pSvgDoc->Release();
    } else {
        DndLog(L"LoadSvgFileDirect2D CreateSvgDocument failed hr=0x%08X path=%s",
               static_cast<unsigned>(hr), path.c_str());
    }

    pStream->Release();
    return ok;
}

static HICON LoadSvgFileDirect2D(const std::wstring& path, int desiredSize) {
    if (path.empty() || desiredSize <= 0) return nullptr;

    std::string svgBytes;
    if (!ReadFileBytes(path, svgBytes) || svgBytes.empty()) return nullptr;
    if (svgBytes.size() >= 2 &&
        static_cast<unsigned char>(svgBytes[0]) == 0x1F &&
        static_cast<unsigned char>(svgBytes[1]) == 0x8B) {
        return nullptr; // Skip gzipped .svgz
    }

    typedef HRESULT (WINAPI* PFN_D2D1CreateFactory)(D2D1_FACTORY_TYPE, REFIID, const D2D1_FACTORY_OPTIONS*, void**);
    static HMODULE hD2D1 = nullptr;
    static PFN_D2D1CreateFactory pD2D1CreateFactory = nullptr;
    static bool d2dSearched = false;
    if (!d2dSearched) {
        d2dSearched = true;
        hD2D1 = LoadLibraryW(L"d2d1.dll");
        if (hD2D1) {
            LoadProc(hD2D1, "D2D1CreateFactory", pD2D1CreateFactory);
        }
    }
    if (!pD2D1CreateFactory) return nullptr;

    static const GUID kIID_ID2D1Factory =
        { 0x06152247, 0x6f50, 0x465a, { 0x92, 0x45, 0x11, 0x8b, 0xfd, 0x3b, 0x60, 0x07 } };
    static const GUID kIID_ID2D1Factory1 =
        { 0xbb12d362, 0xdaee, 0x4b9a, { 0xaa, 0x1d, 0x14, 0xba, 0x40, 0x1c, 0xfa, 0x1f } };
    static const GUID kIID_ID2D1DeviceContext5 =
        { 0x7836d248, 0x68cc, 0x4df6, { 0xb9, 0xe8, 0xde, 0x99, 0x1b, 0xf6, 0x2e, 0xb7 } };
    static const GUID kIID_IDXGIDevice =
        { 0x54ec77fa, 0x1377, 0x44e6, { 0x8c, 0x32, 0x88, 0xfd, 0x5f, 0x44, 0xc8, 0x4c } };

    HICON hIcon = nullptr;

    // Path 1: ID2D1DCRenderTarget + BindDC onto a 32bpp top-down DIBSection
    // (supports QueryInterface(ID2D1DeviceContext5) on Windows 10 1703+/11, unlike CreateWicBitmapRenderTarget).
    {
        ID2D1Factory* pD2DFactory = nullptr;
        ID2D1DCRenderTarget* pDCRT = nullptr;
        IUnknown* pDC5 = nullptr;
        HDC hMemDC = nullptr;
        HBITMAP hDib = nullptr;
        HGDIOBJ hOldBmp = nullptr;
        void* pBits = nullptr;

        do {
            HRESULT hr = pD2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, kIID_ID2D1Factory, nullptr,
                                            reinterpret_cast<void**>(&pD2DFactory));
            if (FAILED(hr) || !pD2DFactory) {
                DndLog(L"LoadSvgFileDirect2D D2D1CreateFactory failed hr=0x%08X", static_cast<unsigned>(hr));
                break;
            }

            D2D1_RENDER_TARGET_PROPERTIES rtProps{};
            rtProps.type = D2D1_RENDER_TARGET_TYPE_SOFTWARE;
            rtProps.pixelFormat.format = DXGI_FORMAT_B8G8R8A8_UNORM;
            rtProps.pixelFormat.alphaMode = D2D1_ALPHA_MODE_PREMULTIPLIED;
            rtProps.dpiX = 96.0f;
            rtProps.dpiY = 96.0f;
            rtProps.usage = D2D1_RENDER_TARGET_USAGE_NONE;
            rtProps.minLevel = D2D1_FEATURE_LEVEL_DEFAULT;

            hr = pD2DFactory->CreateDCRenderTarget(&rtProps, &pDCRT);
            if (FAILED(hr) || !pDCRT) {
                rtProps.type = D2D1_RENDER_TARGET_TYPE_DEFAULT;
                hr = pD2DFactory->CreateDCRenderTarget(&rtProps, &pDCRT);
            }
            if (FAILED(hr) || !pDCRT) {
                DndLog(L"LoadSvgFileDirect2D CreateDCRenderTarget failed hr=0x%08X", static_cast<unsigned>(hr));
                break;
            }

            hr = pDCRT->QueryInterface(kIID_ID2D1DeviceContext5, reinterpret_cast<void**>(&pDC5));
            if (FAILED(hr) || !pDC5) {
                DndLog(L"LoadSvgFileDirect2D DCRT->ID2D1DeviceContext5 failed hr=0x%08X", static_cast<unsigned>(hr));
                break;
            }

            HDC hScreenDC = GetDC(nullptr);
            hMemDC = CreateCompatibleDC(hScreenDC);
            if (hScreenDC) ReleaseDC(nullptr, hScreenDC);
            if (!hMemDC) break;

            BITMAPINFO bmi{};
            bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
            bmi.bmiHeader.biWidth = desiredSize;
            bmi.bmiHeader.biHeight = -desiredSize; // Top-down DIB
            bmi.bmiHeader.biPlanes = 1;
            bmi.bmiHeader.biBitCount = 32;
            bmi.bmiHeader.biCompression = BI_RGB;

            hDib = CreateDIBSection(hMemDC, &bmi, DIB_RGB_COLORS, &pBits, nullptr, 0);
            if (!hDib || !pBits) break;

            hOldBmp = SelectObject(hMemDC, hDib);
            std::memset(pBits, 0, static_cast<size_t>(desiredSize) * static_cast<size_t>(desiredSize) * 4);

            RECT rc{ 0, 0, desiredSize, desiredSize };
            hr = pDCRT->BindDC(hMemDC, &rc);
            if (FAILED(hr)) {
                DndLog(L"LoadSvgFileDirect2D BindDC failed hr=0x%08X", static_cast<unsigned>(hr));
                break;
            }

            if (RenderSvgDocumentToD2DDC5(pDC5, svgBytes, desiredSize, path)) {
                GdiFlush();
                if (hOldBmp) {
                    SelectObject(hMemDC, hOldBmp);
                    hOldBmp = nullptr;
                }
                Gdiplus::Bitmap gdipBmp(desiredSize, desiredSize, desiredSize * 4,
                                        PixelFormat32bppPARGB, static_cast<BYTE*>(pBits));
                if (gdipBmp.GetLastStatus() == Gdiplus::Ok) {
                    gdipBmp.GetHICON(&hIcon);
                } else {
                    DndLog(L"LoadSvgFileDirect2D Gdiplus Bitmap status=%d path=%s",
                           static_cast<int>(gdipBmp.GetLastStatus()), path.c_str());
                }
            }
        } while (false);

        if (hOldBmp && hMemDC) SelectObject(hMemDC, hOldBmp);
        if (pDC5) pDC5->Release();
        if (pDCRT) pDCRT->Release();
        if (pD2DFactory) pD2DFactory->Release();
        if (hDib) DeleteObject(hDib);
        if (hMemDC) DeleteDC(hMemDC);
    }
    if (hIcon) return hIcon;

    // Path 2 (Fallback): D3D11 WARP + ID2D1Factory1::CreateDevice -> ID2D1Device::CreateDeviceContext
    {
        typedef HRESULT (WINAPI* PFN_D3D11CreateDevice)(
            void*, int, HMODULE, UINT, const int*, UINT, UINT, IUnknown**, int*, IUnknown**);
        static HMODULE hD3D11 = nullptr;
        static PFN_D3D11CreateDevice pD3D11CreateDevice = nullptr;
        static bool d3d11Searched = false;
        if (!d3d11Searched) {
            d3d11Searched = true;
            hD3D11 = LoadLibraryW(L"d3d11.dll");
            if (hD3D11) {
                LoadProc(hD3D11, "D3D11CreateDevice", pD3D11CreateDevice);
            }
        }
        if (!pD3D11CreateDevice) return nullptr;

        IUnknown* pD3DDevice = nullptr;
        IUnknown* pDxgiDevice = nullptr;
        IUnknown* pD2DFactory1 = nullptr;
        IUnknown* pD2DDevice = nullptr;
        IUnknown* pDCBase = nullptr;
        IUnknown* pDC5 = nullptr;
        IUnknown* pTargetBmp = nullptr;
        IUnknown* pReadBmp = nullptr;

        do {
            static constexpr int kD3dDriverTypeWarp = 5;
            static constexpr UINT kD3d11CreateDeviceBgraSupport = 0x20;
            static constexpr UINT kD3d11SdkVersion = 7;

            HRESULT hr = pD3D11CreateDevice(nullptr, kD3dDriverTypeWarp, nullptr,
                                            kD3d11CreateDeviceBgraSupport, nullptr, 0,
                                            kD3d11SdkVersion, &pD3DDevice, nullptr, nullptr);
            if (FAILED(hr) || !pD3DDevice) {
                DndLog(L"LoadSvgFileDirect2D D3D11CreateDevice(WARP) failed hr=0x%08X", static_cast<unsigned>(hr));
                break;
            }

            hr = pD3DDevice->QueryInterface(kIID_IDXGIDevice, reinterpret_cast<void**>(&pDxgiDevice));
            if (FAILED(hr) || !pDxgiDevice) break;

            hr = pD2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, kIID_ID2D1Factory1, nullptr,
                                    reinterpret_cast<void**>(&pD2DFactory1));
            if (FAILED(hr) || !pD2DFactory1) break;

            void** f1Vtbl = nullptr;
            std::memcpy(&f1Vtbl, pD2DFactory1, sizeof(f1Vtbl));
            if (!f1Vtbl) break;
            using PFN_F1_CreateDevice = HRESULT (STDMETHODCALLTYPE*)(void*, IUnknown*, IUnknown**);
            PFN_F1_CreateDevice pfnCreateDevice = nullptr;
            std::memcpy(&pfnCreateDevice, &f1Vtbl[17], sizeof(pfnCreateDevice));
            if (!pfnCreateDevice) break;

            hr = pfnCreateDevice(pD2DFactory1, pDxgiDevice, &pD2DDevice);
            if (FAILED(hr) || !pD2DDevice) break;

            void** devVtbl = nullptr;
            std::memcpy(&devVtbl, pD2DDevice, sizeof(devVtbl));
            if (!devVtbl) break;
            using PFN_Dev_CreateDeviceContext = HRESULT (STDMETHODCALLTYPE*)(void*, int, IUnknown**);
            PFN_Dev_CreateDeviceContext pfnCreateDC = nullptr;
            std::memcpy(&pfnCreateDC, &devVtbl[4], sizeof(pfnCreateDC));
            if (!pfnCreateDC) break;

            hr = pfnCreateDC(pD2DDevice, 0, &pDCBase);
            if (FAILED(hr) || !pDCBase) break;

            hr = pDCBase->QueryInterface(kIID_ID2D1DeviceContext5, reinterpret_cast<void**>(&pDC5));
            if (FAILED(hr) || !pDC5) {
                DndLog(L"LoadSvgFileDirect2D WARP->ID2D1DeviceContext5 failed hr=0x%08X", static_cast<unsigned>(hr));
                break;
            }

            void** dcVtbl = nullptr;
            std::memcpy(&dcVtbl, pDC5, sizeof(dcVtbl));
            if (!dcVtbl) break;

            struct BbD2D1BitmapProperties1 {
                D2D1_PIXEL_FORMAT pixelFormat;
                FLOAT dpiX;
                FLOAT dpiY;
                UINT32 bitmapOptions;
                void* colorContext;
            };
            struct BbD2D1MappedRect {
                UINT32 pitch;
                BYTE* bits;
            };

            using PFN_DC_CreateBitmap = HRESULT (STDMETHODCALLTYPE*)(
                void*, D2D1_SIZE_U, const void*, UINT32, const BbD2D1BitmapProperties1*, IUnknown**);
            using PFN_DC_SetTarget = void (STDMETHODCALLTYPE*)(void*, IUnknown*);
            using PFN_Bmp_CopyFromBitmap = HRESULT (STDMETHODCALLTYPE*)(
                void*, const D2D1_POINT_2U*, IUnknown*, const D2D1_RECT_U*);
            using PFN_Bmp1_Map = HRESULT (STDMETHODCALLTYPE*)(void*, UINT32, BbD2D1MappedRect*);
            using PFN_Bmp1_Unmap = HRESULT (STDMETHODCALLTYPE*)(void*);

            PFN_DC_CreateBitmap pfnCreateBitmap = nullptr;
            PFN_DC_SetTarget pfnSetTarget = nullptr;
            std::memcpy(&pfnCreateBitmap, &dcVtbl[57], sizeof(pfnCreateBitmap));
            std::memcpy(&pfnSetTarget, &dcVtbl[74], sizeof(pfnSetTarget));
            if (!pfnCreateBitmap || !pfnSetTarget) break;

            BbD2D1BitmapProperties1 tgtProps{};
            tgtProps.pixelFormat.format = DXGI_FORMAT_B8G8R8A8_UNORM;
            tgtProps.pixelFormat.alphaMode = D2D1_ALPHA_MODE_PREMULTIPLIED;
            tgtProps.dpiX = 96.0f;
            tgtProps.dpiY = 96.0f;
            tgtProps.bitmapOptions = 0x1; // D2D1_BITMAP_OPTIONS_TARGET

            D2D1_SIZE_U bmpSz{ static_cast<UINT32>(desiredSize), static_cast<UINT32>(desiredSize) };
            hr = pfnCreateBitmap(pDC5, bmpSz, nullptr, 0, &tgtProps, &pTargetBmp);
            if (FAILED(hr) || !pTargetBmp) break;

            pfnSetTarget(pDC5, pTargetBmp);
            if (!RenderSvgDocumentToD2DDC5(pDC5, svgBytes, desiredSize, path)) {
                pfnSetTarget(pDC5, nullptr);
                break;
            }
            pfnSetTarget(pDC5, nullptr);

            BbD2D1BitmapProperties1 readProps{};
            readProps.pixelFormat.format = DXGI_FORMAT_B8G8R8A8_UNORM;
            readProps.pixelFormat.alphaMode = D2D1_ALPHA_MODE_PREMULTIPLIED;
            readProps.dpiX = 96.0f;
            readProps.dpiY = 96.0f;
            readProps.bitmapOptions = 0x6; // D2D1_BITMAP_OPTIONS_CANNOT_DRAW | D2D1_BITMAP_OPTIONS_CPU_READ

            hr = pfnCreateBitmap(pDC5, bmpSz, nullptr, 0, &readProps, &pReadBmp);
            if (FAILED(hr) || !pReadBmp) break;

            void** bmpVtbl = nullptr;
            std::memcpy(&bmpVtbl, pReadBmp, sizeof(bmpVtbl));
            if (!bmpVtbl) break;

            PFN_Bmp_CopyFromBitmap pfnCopyFromBitmap = nullptr;
            PFN_Bmp1_Map pfnMap = nullptr;
            PFN_Bmp1_Unmap pfnUnmap = nullptr;
            std::memcpy(&pfnCopyFromBitmap, &bmpVtbl[8], sizeof(pfnCopyFromBitmap));
            std::memcpy(&pfnMap, &bmpVtbl[14], sizeof(pfnMap));
            std::memcpy(&pfnUnmap, &bmpVtbl[15], sizeof(pfnUnmap));
            if (!pfnCopyFromBitmap || !pfnMap || !pfnUnmap) break;

            hr = pfnCopyFromBitmap(pReadBmp, nullptr, pTargetBmp, nullptr);
            if (FAILED(hr)) break;

            BbD2D1MappedRect mapped{};
            hr = pfnMap(pReadBmp, 1, &mapped); // D2D1_MAP_OPTIONS_READ
            if (SUCCEEDED(hr) && mapped.bits) {
                UINT stride = static_cast<UINT>(desiredSize) * 4;
                std::vector<BYTE> pixels(stride * static_cast<UINT>(desiredSize), 0);
                for (int y = 0; y < desiredSize; ++y) {
                    std::memcpy(pixels.data() + static_cast<size_t>(y) * stride,
                                mapped.bits + static_cast<size_t>(y) * mapped.pitch, stride);
                }
                pfnUnmap(pReadBmp);

                Gdiplus::Bitmap gdipBmp(desiredSize, desiredSize, static_cast<INT>(stride),
                                        PixelFormat32bppPARGB, pixels.data());
                if (gdipBmp.GetLastStatus() == Gdiplus::Ok) {
                    gdipBmp.GetHICON(&hIcon);
                }
            }
        } while (false);

        if (pReadBmp) pReadBmp->Release();
        if (pTargetBmp) pTargetBmp->Release();
        if (pDC5) pDC5->Release();
        if (pDCBase) pDCBase->Release();
        if (pD2DDevice) pD2DDevice->Release();
        if (pD2DFactory1) pD2DFactory1->Release();
        if (pDxgiDevice) pDxgiDevice->Release();
        if (pD3DDevice) pD3DDevice->Release();
    }
    return hIcon;
}

static HICON LoadImageFileGdiplus(const std::wstring& path, int desiredSize) {
    if (path.empty()) return nullptr;
    Gdiplus::Bitmap* bitmap = Gdiplus::Bitmap::FromFile(path.c_str());
    if (!bitmap || bitmap->GetLastStatus() != Gdiplus::Ok) {
        Gdiplus::Status st = bitmap ? bitmap->GetLastStatus() : Gdiplus::OutOfMemory;
        DndLog(L"LoadImageFileGdiplus Bitmap::FromFile failed status=%d err=%u path=%s",
               static_cast<int>(st), static_cast<unsigned>(GetLastError()), path.c_str());
        if (bitmap) delete bitmap;
        return nullptr;
    }
    Gdiplus::Bitmap* scaledBitmap = new Gdiplus::Bitmap(desiredSize, desiredSize, PixelFormat32bppARGB);
    Gdiplus::Graphics g(scaledBitmap);
    g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
    g.Clear(Gdiplus::Color(0, 0, 0, 0));
    g.DrawImage(bitmap, 0, 0, desiredSize, desiredSize);
    HICON hIcon = nullptr;
    Gdiplus::Status iconSt = scaledBitmap->GetHICON(&hIcon);
    if (iconSt != Gdiplus::Ok || !hIcon) {
        DndLog(L"LoadImageFileGdiplus GetHICON failed status=%d path=%s",
               static_cast<int>(iconSt), path.c_str());
    }
    delete scaledBitmap;
    delete bitmap;
    return hIcon;
}

struct DesktopEntryInfo {
    std::wstring name;
    std::wstring exec;
    std::wstring icon;
    std::wstring type;
    bool terminal = false;
    bool noDisplay = false;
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

static HICON LoadIconByFileOrGdiplus(const std::wstring& filePath, int desiredSize) {
    if (filePath.empty()) return nullptr;
    DWORD attrs = GetFileAttributesW(filePath.c_str());
    if (attrs == INVALID_FILE_ATTRIBUTES || (attrs & FILE_ATTRIBUTE_DIRECTORY)) return nullptr;

    std::wstring low = ToLowerW(filePath);
    if (low.size() >= 4 && low.rfind(L".ico") == low.size() - 4) {
        HICON hIc = static_cast<HICON>(LoadImageW(nullptr, filePath.c_str(), IMAGE_ICON,
                                                  desiredSize, desiredSize, LR_LOADFROMFILE));
        if (hIc) return hIc;
    }
    if (low.size() >= 4 && low.rfind(L".svg") == low.size() - 4) {
        return LoadSvgFileDirect2D(filePath, desiredSize);
    }
    return LoadImageFileGdiplus(filePath, desiredSize);
}

struct WslIconDirEntry {
    std::wstring relDir;
    int size = 48;
    int minSize = 48;
    int maxSize = 48;
    bool scalable = false;
    int contextRank = 5;
};

struct WslIconDirIndex {
    bool scanned = false;
    bool exists = false;
    std::unordered_map<std::wstring, std::wstring> files;
};

struct WslParsedTheme {
    std::wstring name;
    std::vector<std::wstring> baseDirs;
    std::vector<std::wstring> inherits;
    std::vector<WslIconDirEntry> dirs;
};

struct WslCachedDesktop {
    std::wstring filePath;
    std::wstring fileStemLower;
    DesktopEntryInfo info;
    std::wstring execLower;
    std::vector<std::wstring> execTokens;
    std::wstring nameLower;
};

struct WslDistroCache {
    bool initialized = false;
    std::vector<std::wstring> themeRoots;
    std::vector<std::wstring> themeOrder;
    std::unordered_map<std::wstring, WslParsedTheme> themes;
    std::vector<WslCachedDesktop> desktops;
    std::unordered_map<std::wstring, WslIconDirIndex> dirFileCache;
    std::unordered_map<std::wstring, std::wstring> resolvedIconFileCache;
};

static std::vector<std::wstring> SplitExecCommandTokens(const std::wstring& cmd) {
    std::vector<std::wstring> raw;
    size_t i = 0;
    while (i < cmd.size()) {
        while (i < cmd.size() && std::iswspace(cmd[i])) ++i;
        if (i >= cmd.size()) break;
        std::wstring tok;
        while (i < cmd.size() && !std::iswspace(cmd[i])) {
            if (cmd[i] == L'"' || cmd[i] == L'\'') {
                wchar_t q = cmd[i++];
                while (i < cmd.size() && cmd[i] != q) {
                    if (q == L'"' && cmd[i] == L'\\' && i + 1 < cmd.size()) ++i;
                    tok.push_back(cmd[i++]);
                }
                if (i < cmd.size()) ++i;
            } else {
                if (cmd[i] == L'\\' && i + 1 < cmd.size()) ++i;
                tok.push_back(cmd[i++]);
            }
        }
        if (!tok.empty()) raw.push_back(tok);
    }

    std::vector<std::wstring> cleaned;
    bool skipNextShC = false;
    for (size_t k = 0; k < raw.size(); ++k) {
        std::wstring low = ToLowerW(raw[k]);
        size_t sl = low.find_last_of(L"/\\");
        std::wstring base = (sl == std::wstring::npos) ? low : low.substr(sl + 1);

        if (skipNextShC) {
            skipNextShC = false;
            std::vector<std::wstring> inner = SplitExecCommandTokens(raw[k]);
            cleaned.insert(cleaned.end(), inner.begin(), inner.end());
            continue;
        }

        // Skip env variable assignments like LIBGL_ALWAYS_SOFTWARE=1
        if (base.find(L'=') != std::wstring::npos && cleaned.empty()) {
            continue;
        }
        if (cleaned.empty()) {
            if (base == L"env" || base == L"nohup" || base == L"setsid" ||
                base == L"dbus-launch" || base == L"gtk-launch" ||
                base == L"pkexec" || base == L"sudo" || base == L"doas" ||
                base == L"gksu" || base == L"gksudo" || base == L"kdesu" || base == L"kdesudo") {
                continue;
            }
            if (base == L"sh" || base == L"bash" || base == L"dash" || base == L"zsh") {
                if (k + 1 < raw.size() && (raw[k + 1] == L"-c" || raw[k + 1] == L"-lc")) {
                    ++k;
                    skipNextShC = true;
                }
                continue;
            }
            if (base == L"python" || base == L"python2" || base == L"python3" ||
                base == L"perl" || base == L"ruby") {
                // Keep interpreter if nothing follows, otherwise prefer the script arg after it
                if (k + 1 < raw.size()) continue;
            }
        }
        cleaned.push_back(low);
    }
    return cleaned;
}

static std::wstring TokenBasenameLower(const std::wstring& tok) {
    size_t sl = tok.find_last_of(L"/\\");
    return (sl == std::wstring::npos) ? tok : tok.substr(sl + 1);
}

static std::vector<std::wstring> EnumerateWslHomeDirs(const std::wstring& uncRoot) {
    std::vector<std::wstring> homes;
    std::wstring homeSearch = uncRoot + L"\\home\\*";
    WIN32_FIND_DATAW fd{};
    HANDLE hFind = FindFirstFileW(homeSearch.c_str(), &fd);
    if (hFind != INVALID_HANDLE_VALUE) {
        do {
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                std::wstring name = fd.cFileName;
                if (name != L"." && name != L".." && ToLowerW(name) != L"lost+found") {
                    homes.push_back(uncRoot + L"\\home\\" + name);
                }
            }
        } while (FindNextFileW(hFind, &fd));
        FindClose(hFind);
    }
    std::wstring rootHome = uncRoot + L"\\root";
    DWORD ra = GetFileAttributesW(rootHome.c_str());
    if (ra != INVALID_FILE_ATTRIBUTES && (ra & FILE_ATTRIBUTE_DIRECTORY)) {
        homes.push_back(rootHome);
    }
    return homes;
}

static std::wstring ReadGtkIconThemeFromIniOrRc(const std::wstring& filePath) {
    std::string content;
    if (!ReadFileBytes(filePath, content)) return L"";
    std::istringstream iss(content);
    std::string line;
    while (std::getline(iss, line)) {
        std::string clean = TrimA(line);
        if (clean.empty() || clean[0] == '#' || clean[0] == ';') continue;
        size_t eq = clean.find('=');
        if (eq == std::string::npos) continue;
        std::string key = ToLowerA(TrimA(clean.substr(0, eq)));
        if (key == "gtk-icon-theme-name") {
            std::string val = TrimA(clean.substr(eq + 1));
            while (!val.empty() && (val.front() == '"' || val.front() == '\'')) val.erase(val.begin());
            while (!val.empty() && (val.back() == '"' || val.back() == '\'')) val.pop_back();
            return Utf8OrAnsiToWide(TrimA(val));
        }
    }
    return L"";
}

static int ContextRankFromStrA(const std::string& ctxLower) {
    if (ctxLower == "applications") return 0;
    if (ctxLower == "actions") return 1;
    if (ctxLower == "categories") return 2;
    if (ctxLower == "places") return 3;
    if (ctxLower == "devices") return 4;
    if (ctxLower == "status") return 5;
    if (ctxLower == "mimetypes" || ctxLower == "animations" || ctxLower == "stock") return 8;
    return 5;
}

static bool ParseWslIconThemeIndex(const std::wstring& themeDir, const std::wstring& themeName, WslParsedTheme& out) {
    std::string content;
    if (!ReadFileBytes(themeDir + L"\\index.theme", content)) return false;

    out = WslParsedTheme{};
    out.name = themeName;

    std::vector<std::string> rawDirs;
    std::unordered_map<std::string, WslIconDirEntry> dirMeta;
    std::string currentSec;

    std::istringstream iss(content);
    std::string line;
    while (std::getline(iss, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        std::string clean = TrimA(line);
        if (clean.empty() || clean[0] == '#' || clean[0] == ';') continue;
        if (clean.front() == '[' && clean.back() == ']') {
            currentSec = clean.substr(1, clean.size() - 2);
            continue;
        }
        size_t eq = clean.find('=');
        if (eq == std::string::npos) continue;
        std::string key = ToLowerA(TrimA(clean.substr(0, eq)));
        std::string val = TrimA(clean.substr(eq + 1));

        if (ToLowerA(currentSec) == "icon theme") {
            if (key == "inherits") {
                std::stringstream ss(val);
                std::string item;
                while (std::getline(ss, item, ',')) {
                    std::wstring t = Utf8OrAnsiToWide(TrimA(item));
                    if (!t.empty()) out.inherits.push_back(t);
                }
            } else if (key == "directories" || key == "scaleddirectories") {
                std::stringstream ss(val);
                std::string item;
                while (std::getline(ss, item, ',')) {
                    std::string d = TrimA(item);
                    if (!d.empty()) rawDirs.push_back(d);
                }
            }
        } else if (!currentSec.empty()) {
            WslIconDirEntry& e = dirMeta[currentSec];
            if (e.relDir.empty()) {
                std::wstring wd = Utf8OrAnsiToWide(currentSec);
                for (wchar_t& ch : wd) {
                    if (ch == L'/') ch = L'\\';
                }
                e.relDir = wd;
            }
            if (key == "size") {
                int sz = std::atoi(val.c_str());
                if (sz > 0) {
                    e.size = sz;
                    if (e.minSize == 48) e.minSize = sz;
                    if (e.maxSize == 48) e.maxSize = sz;
                }
            } else if (key == "minsize") {
                int m = std::atoi(val.c_str());
                if (m > 0) e.minSize = m;
            } else if (key == "maxsize") {
                int m = std::atoi(val.c_str());
                if (m > 0) e.maxSize = m;
            } else if (key == "type") {
                if (ToLowerA(val) == "scalable") e.scalable = true;
            } else if (key == "context") {
                e.contextRank = ContextRankFromStrA(ToLowerA(val));
            }
        }
    }

    for (const auto& d : rawDirs) {
        std::string dLow = ToLowerA(d);
        auto it = dirMeta.find(d);
        if (it != dirMeta.end()) {
            WslIconDirEntry entry = it->second;
            if (entry.contextRank >= 8) continue; // Skip mimetypes/animations/stock
            if (entry.contextRank == 5 &&
                (dLow.find("/apps") != std::string::npos || dLow.rfind("apps/", 0) == 0)) {
                entry.contextRank = 0;
            }
            out.dirs.push_back(std::move(entry));
        } else {
            if (dLow.find("mimetypes") != std::string::npos ||
                dLow.find("animations") != std::string::npos ||
                dLow.find("stock") != std::string::npos) {
                continue;
            }
            WslIconDirEntry e{};
            std::wstring wd = Utf8OrAnsiToWide(d);
            for (wchar_t& ch : wd) {
                if (ch == L'/') ch = L'\\';
            }
            e.relDir = wd;
            if (dLow.find("scalable") != std::string::npos) e.scalable = true;
            if (dLow.find("apps") != std::string::npos) e.contextRank = 0;
            out.dirs.push_back(e);
        }
    }
    return true;
}

static void CollectDesktopFilesInDir(const std::wstring& dirPath, int depth, std::vector<WslCachedDesktop>& out) {
    DWORD da = GetFileAttributesW(dirPath.c_str());
    if (da == INVALID_FILE_ATTRIBUTES || !(da & FILE_ATTRIBUTE_DIRECTORY)) return;

    std::wstring search = dirPath + L"\\*";
    WIN32_FIND_DATAW fd{};
    HANDLE hFind = FindFirstFileW(search.c_str(), &fd);
    if (hFind == INVALID_HANDLE_VALUE) return;

    do {
        std::wstring fname = fd.cFileName;
        if (fname == L"." || fname == L"..") continue;
        std::wstring fullPath = dirPath + L"\\" + fname;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            if (depth < 1) {
                CollectDesktopFilesInDir(fullPath, depth + 1, out);
            }
            continue;
        }
        std::wstring lowName = ToLowerW(fname);
        if (lowName.size() <= 8 || lowName.rfind(L".desktop") != lowName.size() - 8) continue;

        DesktopEntryInfo dei{};
        if (!ParseWslDesktopFile(fullPath, dei)) continue;
        if (!dei.type.empty() && ToLowerW(dei.type) != L"application") continue;
        if (dei.exec.empty() && dei.icon.empty()) continue;

        WslCachedDesktop cd{};
        cd.filePath = fullPath;
        cd.fileStemLower = lowName.substr(0, lowName.size() - 8);
        cd.info = std::move(dei);
        cd.execLower = ToLowerW(cd.info.exec);
        cd.execTokens = SplitExecCommandTokens(cd.info.exec);
        cd.nameLower = ToLowerW(cd.info.name);
        out.push_back(std::move(cd));
    } while (FindNextFileW(hFind, &fd));

    FindClose(hFind);
}

static WslDistroCache& GetWslDistroCache(const std::wstring& uncRoot) {
    static std::unordered_map<std::wstring, WslDistroCache> g_wslCaches;
    std::wstring key = ToLowerW(uncRoot);
    auto it = g_wslCaches.find(key);
    if (it != g_wslCaches.end() && it->second.initialized) {
        return it->second;
    }

    WslDistroCache& cache = g_wslCaches[key];
    cache.initialized = true;

    auto addExistingThemeRoot = [&](const std::wstring& rootPath) {
        DWORD a = GetFileAttributesW(rootPath.c_str());
        if (a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY)) {
            cache.themeRoots.push_back(rootPath);
        }
    };

    std::vector<std::wstring> homes = EnumerateWslHomeDirs(uncRoot);
    for (const auto& h : homes) {
        addExistingThemeRoot(h + L"\\.local\\share\\icons");
        addExistingThemeRoot(h + L"\\.icons");
    }
    addExistingThemeRoot(uncRoot + L"\\usr\\local\\share\\icons");
    addExistingThemeRoot(uncRoot + L"\\usr\\share\\icons");

    // Pre-index theme subdirectories inside each existing themeRoot once
    std::vector<std::unordered_map<std::wstring, std::wstring>> rootSubdirs(cache.themeRoots.size());
    for (size_t ri = 0; ri < cache.themeRoots.size(); ++ri) {
        WIN32_FIND_DATAW fd{};
        HANDLE hF = FindFirstFileW((cache.themeRoots[ri] + L"\\*").c_str(), &fd);
        if (hF != INVALID_HANDLE_VALUE) {
            do {
                if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                    std::wstring fn = fd.cFileName;
                    if (fn != L"." && fn != L"..") {
                        rootSubdirs[ri][ToLowerW(fn)] = fn;
                    }
                }
            } while (FindNextFileW(hF, &fd));
            FindClose(hF);
        }
    }

    // 1. Discover active GTK/MATE icon theme
    std::vector<std::wstring> seedThemes;
    auto pushUniqueSeed = [&](const std::wstring& name) {
        if (name.empty()) return;
        std::wstring low = ToLowerW(name);
        for (const auto& ex : seedThemes) {
            if (ToLowerW(ex) == low) return;
        }
        seedThemes.push_back(name);
    };

    for (const auto& h : homes) {
        pushUniqueSeed(ReadGtkIconThemeFromIniOrRc(h + L"\\.config\\gtk-3.0\\settings.ini"));
        pushUniqueSeed(ReadGtkIconThemeFromIniOrRc(h + L"\\.config\\gtk-4.0\\settings.ini"));
        pushUniqueSeed(ReadGtkIconThemeFromIniOrRc(h + L"\\.gtkrc-2.0"));
    }
    pushUniqueSeed(ReadGtkIconThemeFromIniOrRc(uncRoot + L"\\etc\\gtk-3.0\\settings.ini"));
    pushUniqueSeed(ReadGtkIconThemeFromIniOrRc(uncRoot + L"\\etc\\gtk-2.0\\gtkrc"));

    static const wchar_t* kDefaultThemes[] = {
        L"mate", L"Mint-Y", L"Yaru", L"Papirus", L"breeze", L"Adwaita", L"gnome", L"hicolor"
    };
    for (const wchar_t* dt : kDefaultThemes) {
        pushUniqueSeed(dt);
    }

    // 2. BFS expand Inherits= from index.theme
    std::vector<std::wstring> queue = seedThemes;
    for (size_t qi = 0; qi < queue.size(); ++qi) {
        std::wstring tName = queue[qi];
        std::wstring tLow = ToLowerW(tName);
        if (cache.themes.find(tLow) != cache.themes.end()) continue;

        bool loadedAny = false;
        WslParsedTheme merged{};
        merged.name = tName;
        std::unordered_map<std::wstring, bool> seenRelDirs;

        for (size_t ri = 0; ri < cache.themeRoots.size(); ++ri) {
            auto subIt = rootSubdirs[ri].find(tLow);
            if (subIt == rootSubdirs[ri].end()) continue;

            std::wstring dir = cache.themeRoots[ri] + L"\\" + subIt->second;
            merged.name = subIt->second;
            merged.baseDirs.push_back(dir);

            WslParsedTheme parsed{};
            if (ParseWslIconThemeIndex(dir, subIt->second, parsed)) {
                loadedAny = true;
                for (const auto& inh : parsed.inherits) merged.inherits.push_back(inh);
                for (const auto& d : parsed.dirs) {
                    std::wstring relLow = ToLowerW(d.relDir);
                    if (seenRelDirs.find(relLow) == seenRelDirs.end()) {
                        seenRelDirs[relLow] = true;
                        merged.dirs.push_back(d);
                    }
                }
            }
        }

        if (loadedAny) {
            cache.themes[tLow] = merged;
            cache.themeOrder.push_back(tLow);
            for (const auto& inh : merged.inherits) {
                std::wstring il = ToLowerW(inh);
                if (cache.themes.find(il) == cache.themes.end()) {
                    queue.push_back(inh);
                }
            }
        }
    }

    // 3. Cache .desktop entries from system and user application directories
    for (const auto& h : homes) {
        CollectDesktopFilesInDir(h + L"\\.local\\share\\applications", 0, cache.desktops);
    }
    CollectDesktopFilesInDir(uncRoot + L"\\usr\\local\\share\\applications", 0, cache.desktops);
    CollectDesktopFilesInDir(uncRoot + L"\\var\\lib\\flatpak\\exports\\share\\applications", 0, cache.desktops);
    CollectDesktopFilesInDir(uncRoot + L"\\usr\\share\\applications", 0, cache.desktops);

    DndLog(L"WslDistroCache root=%s themes=%u desktops=%u",
           uncRoot.c_str(),
           static_cast<unsigned>(cache.themeOrder.size()),
           static_cast<unsigned>(cache.desktops.size()));
    return cache;
}

static bool FindWslDesktopForBinary(const std::wstring& uncRoot, const std::wstring& binName,
                                    DesktopEntryInfo& dei, const std::wstring& fullLinuxPath = L"") {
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

    const WslDistroCache& cache = GetWslDistroCache(uncRoot);
    std::wstring binLow = ToLowerW(binName);
    std::wstring fullLow = ToLowerW(fullLinuxPath);
    int bestScore = 0;
    const WslCachedDesktop* best = nullptr;

    for (const auto& cd : cache.desktops) {
        int score = 0;
        if (cd.fileStemLower == binLow) {
            score = 100;
        } else if (!fullLow.empty() && !cd.execTokens.empty() && cd.execTokens[0] == fullLow) {
            score = 95;
        } else if (!cd.execTokens.empty() && TokenBasenameLower(cd.execTokens[0]) == binLow) {
            score = (cd.execTokens.size() == 1) ? 90 : 75;
        } else {
            for (const auto& tok : cd.execTokens) {
                if (TokenBasenameLower(tok) == binLow) {
                    score = 55;
                    break;
                }
            }
            if (score == 0 && (cd.fileStemLower.rfind(binLow + L"-", 0) == 0 ||
                               (cd.fileStemLower.size() > binLow.size() + 1 &&
                                cd.fileStemLower.rfind(L"." + binLow) == cd.fileStemLower.size() - binLow.size() - 1))) {
                score = 40;
            }
        }
        if (score > 0 && !cd.info.noDisplay) score += 10;
        if (score > bestScore) {
            bestScore = score;
            best = &cd;
        }
    }

    if (best) {
        dei = best->info;
        return true;
    }
    return false;
}

static const WslIconDirIndex& GetOrScanWslIconDir(WslDistroCache& cache, const std::wstring& dirUncRaw) {
    std::wstring dirUnc = dirUncRaw;
    while (!dirUnc.empty() && dirUnc.back() == L'\\') dirUnc.pop_back();
    std::wstring key = ToLowerW(dirUnc);
    WslIconDirIndex& idx = cache.dirFileCache[key];
    if (idx.scanned) return idx;
    idx.scanned = true;

    WIN32_FIND_DATAW fd{};
    HANDLE hFind = FindFirstFileW((dirUnc + L"\\*").c_str(), &fd);
    if (hFind == INVALID_HANDLE_VALUE) {
        idx.exists = false;
        return idx;
    }
    idx.exists = true;
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        std::wstring fname = fd.cFileName;
        std::wstring low = ToLowerW(fname);
        if (low.size() >= 4) {
            std::wstring ext = low.substr(low.size() - 4);
            if (ext == L".png" || ext == L".svg" || ext == L".ico" || ext == L".bmp" || ext == L".jpg") {
                idx.files[low] = fname;
            }
        }
    } while (FindNextFileW(hFind, &fd));
    FindClose(hFind);
    return idx;
}

static HICON TryLoadCachedIconFromDir(WslDistroCache& cache, const std::wstring& dirUncRaw,
                                      const std::wstring& candidateFileName, int desiredSize,
                                      std::wstring& outMatchedPath) {
    std::wstring dirUnc = dirUncRaw;
    while (!dirUnc.empty() && dirUnc.back() == L'\\') dirUnc.pop_back();
    const WslIconDirIndex& idx = GetOrScanWslIconDir(cache, dirUnc);
    if (!idx.exists) return nullptr;

    auto it = idx.files.find(ToLowerW(candidateFileName));
    if (it == idx.files.end()) return nullptr;

    std::wstring fullPath = dirUnc + L"\\" + it->second;
    if (HICON hIc = LoadIconByFileOrGdiplus(fullPath, desiredSize)) {
        outMatchedPath = fullPath;
        return hIc;
    }
    return nullptr;
}

static HICON ResolveWslIconFromDesktopInfo(const std::wstring& uncRoot, const DesktopEntryInfo& dei, int desiredSize) {
    if (dei.icon.empty()) return nullptr;

    std::wstring iconSpec = dei.icon;
    if (iconSpec[0] == L'/') {
        std::wstring winUnc = uncRoot;
        for (wchar_t ch : iconSpec) winUnc.push_back(ch == L'/' ? L'\\' : ch);
        if (HICON hIc = LoadIconByFileOrGdiplus(winUnc, desiredSize)) return hIc;
        if (HICON hIc = LoadIconByFileOrGdiplus(winUnc + L".png", desiredSize)) return hIc;
        if (HICON hIc = LoadIconByFileOrGdiplus(winUnc + L".ico", desiredSize)) return hIc;
        if (HICON hIc = LoadIconByFileOrGdiplus(winUnc + L".svg", desiredSize)) return hIc;
        return nullptr;
    }

    std::wstring iconBase = iconSpec;
    std::wstring iconLow = ToLowerW(iconSpec);
    static const wchar_t* kStripExts[] = { L".png", L".svg", L".ico", L".xpm", L".bmp", L".jpg" };
    for (const wchar_t* ext : kStripExts) {
        size_t el = wcslen(ext);
        if (iconLow.size() > el && iconLow.rfind(ext) == iconLow.size() - el) {
            iconBase = iconSpec.substr(0, iconSpec.size() - el);
            break;
        }
    }

    WslDistroCache& cache = GetWslDistroCache(uncRoot);
    std::wstring memoKey = iconLow + L"|" + std::to_wstring(desiredSize);
    auto memoIt = cache.resolvedIconFileCache.find(memoKey);
    if (memoIt != cache.resolvedIconFileCache.end()) {
        if (memoIt->second.empty()) return nullptr;
        return LoadIconByFileOrGdiplus(memoIt->second, desiredSize);
    }

    static const wchar_t* kRasterExts[] = { L".png", L".ico", L".bmp", L".jpg" };
    std::wstring matchedPath;

    auto searchThemeSet = [&](int minRank, int maxRank) -> HICON {
        for (const std::wstring& themeKey : cache.themeOrder) {
            auto it = cache.themes.find(themeKey);
            if (it == cache.themes.end()) continue;
            const WslParsedTheme& th = it->second;
            if (th.baseDirs.empty()) continue;

            std::vector<const WslIconDirEntry*> sortedDirs;
            sortedDirs.reserve(th.dirs.size());
            for (const auto& d : th.dirs) {
                if (d.contextRank >= minRank && d.contextRank <= maxRank) {
                    sortedDirs.push_back(&d);
                }
            }
            if (sortedDirs.empty()) continue;

            std::stable_sort(sortedDirs.begin(), sortedDirs.end(),
                [desiredSize](const WslIconDirEntry* a, const WslIconDirEntry* b) {
                    auto rankDir = [desiredSize](const WslIconDirEntry* d) -> int {
                        if (d->scalable) return 100000 + d->contextRank * 100;
                        int diff = d->size - desiredSize;
                        int distScore = (diff >= 0) ? (diff * 10) : ((-diff) * 25 + 500);
                        return distScore + d->contextRank * 50;
                    };
                    return rankDir(a) < rankDir(b);
                });

            // Pass 1 within this theme: raster images (PNG/ICO/BMP/JPG)
            for (const WslIconDirEntry* d : sortedDirs) {
                if (d->scalable) continue;
                for (const std::wstring& baseDir : th.baseDirs) {
                    std::wstring dirUnc = baseDir + L"\\" + d->relDir;
                    if (iconBase != iconSpec) {
                        if (HICON hIc = TryLoadCachedIconFromDir(cache, dirUnc, iconSpec, desiredSize, matchedPath)) return hIc;
                    }
                    for (const wchar_t* ext : kRasterExts) {
                        if (HICON hIc = TryLoadCachedIconFromDir(cache, dirUnc, iconBase + ext, desiredSize, matchedPath)) return hIc;
                    }
                }
            }
            // Pass 2 within this theme: scalable SVG (or SVG fallback in fixed dirs)
            for (const WslIconDirEntry* d : sortedDirs) {
                for (const std::wstring& baseDir : th.baseDirs) {
                    std::wstring dirUnc = baseDir + L"\\" + d->relDir;
                    if (HICON hIc = TryLoadCachedIconFromDir(cache, dirUnc, iconBase + L".svg", desiredSize, matchedPath)) return hIc;
                }
            }
        }
        return nullptr;
    };

    // Pass 1: Applications (apps/) only across active theme -> Inherits -> hicolor
    if (HICON hIc = searchThemeSet(0, 0)) {
        cache.resolvedIconFileCache[memoKey] = matchedPath;
        return hIc;
    }

    // Pass 2: /usr/share/pixmaps and common hicolor apps paths (all directory-indexed once)
    std::wstring pixDir = uncRoot + L"\\usr\\share\\pixmaps";
    if (iconBase != iconSpec) {
        if (HICON hIc = TryLoadCachedIconFromDir(cache, pixDir, iconSpec, desiredSize, matchedPath)) {
            cache.resolvedIconFileCache[memoKey] = matchedPath;
            return hIc;
        }
    }
    for (const wchar_t* ext : kRasterExts) {
        if (HICON hIc = TryLoadCachedIconFromDir(cache, pixDir, iconBase + ext, desiredSize, matchedPath)) {
            cache.resolvedIconFileCache[memoKey] = matchedPath;
            return hIc;
        }
    }
    if (HICON hIc = TryLoadCachedIconFromDir(cache, pixDir, iconBase + L".svg", desiredSize, matchedPath)) {
        cache.resolvedIconFileCache[memoKey] = matchedPath;
        return hIc;
    }

    static const wchar_t* kFallbackDirs[] = {
        L"\\usr\\share\\icons\\hicolor\\48x48\\apps",
        L"\\usr\\share\\icons\\hicolor\\64x64\\apps",
        L"\\usr\\share\\icons\\hicolor\\128x128\\apps",
        L"\\usr\\share\\icons\\hicolor\\256x256\\apps",
        L"\\usr\\share\\icons\\hicolor\\512x512\\apps",
        L"\\usr\\share\\icons\\hicolor\\32x32\\apps",
        L"\\usr\\share\\icons\\hicolor\\scalable\\apps"
    };
    for (const wchar_t* fd : kFallbackDirs) {
        std::wstring fDir = uncRoot + fd;
        for (const wchar_t* ext : kRasterExts) {
            if (HICON hIc = TryLoadCachedIconFromDir(cache, fDir, iconBase + ext, desiredSize, matchedPath)) {
                cache.resolvedIconFileCache[memoKey] = matchedPath;
                return hIc;
            }
        }
        if (HICON hIc = TryLoadCachedIconFromDir(cache, fDir, iconBase + L".svg", desiredSize, matchedPath)) {
            cache.resolvedIconFileCache[memoKey] = matchedPath;
            return hIc;
        }
    }

    // Pass 3: Fallback only if missing in apps/pixmaps (e.g. MATE Search Tool using actions/system-search)
    if (HICON hIc = searchThemeSet(1, 5)) {
        cache.resolvedIconFileCache[memoKey] = matchedPath;
        return hIc;
    }

    cache.resolvedIconFileCache[memoKey] = std::wstring();
    return nullptr;
}

static HICON ResolveWslIcon(const std::wstring& path, int desiredSize, bool allowWslExeFallback = true) {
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
            foundDei = FindWslDesktopForBinary(uncRoot, binName, dei, linuxPath);
        }
    }

    if (foundDei) {
        if (HICON hIc = ResolveWslIconFromDesktopInfo(uncRoot, dei, desiredSize)) {
            return hIc;
        }
    }

    if (!allowWslExeFallback) {
        return nullptr;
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
    if (iconIndex < 0) return nullptr;
    HICON hFallback = ExtractIconW(nullptr, modPath.c_str(), static_cast<UINT>(iconIndex));
    if (reinterpret_cast<ULONG_PTR>(hFallback) <= 1) return nullptr;
    return hFallback;
}

static bool TryResolveWslFromArgs(const std::wstring& args, const std::wstring& lnkPath, int desiredSize,
                                  HICON& outIcon, bool allowWslExeFallback = true) {
    // Parse -d <distro> / --distribution <distro> (typical for WSLg Start Menu .lnk shortcuts)
    std::wstring distro;
    std::wstring lowArgs = ToLowerW(args);
    size_t dPos = lowArgs.find(L"-d ");
    if (dPos == std::wstring::npos) dPos = lowArgs.find(L"--distribution ");
    if (dPos == std::wstring::npos) dPos = lowArgs.find(L"--distribution=");
    if (dPos != std::wstring::npos) {
        size_t valStart = args.find_first_of(L" =", dPos);
        if (valStart != std::wstring::npos) {
            ++valStart;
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

    std::wstring uncRoot = L"\\\\wsl.localhost\\" + distro;
    std::wstring cmdPart;
    size_t sepPos = args.find(L" -- ");
    if (sepPos != std::wstring::npos) {
        cmdPart = args.substr(sepPos + 4);
    }

    std::vector<std::wstring> argTokens = SplitExecCommandTokens(cmdPart);
    std::wstring appName = argTokens.empty() ? std::wstring() : TokenBasenameLower(argTokens[0]);
    std::wstring lnkLabel = DeriveLabelFromPath(lnkPath);
    std::wstring lnkLabelLow = ToLowerW(lnkLabel);
    std::wstring dynamicSuffix = L" (" + ToLowerW(distro) + L")";
    if (lnkLabelLow.size() > dynamicSuffix.size() &&
        lnkLabelLow.rfind(dynamicSuffix) == lnkLabelLow.size() - dynamicSuffix.size()) {
        lnkLabelLow.resize(lnkLabelLow.size() - dynamicSuffix.size());
        while (!lnkLabelLow.empty() && lnkLabelLow.back() == L' ') lnkLabelLow.pop_back();
    }
    if (appName.empty()) {
        appName = lnkLabelLow;
    }

    // 1. Score all cached .desktop entries (handles LibreOffice --writer, Mailspring.desktop, etc.)
    const WslDistroCache& cache = GetWslDistroCache(uncRoot);
    int bestScore = 0;
    const WslCachedDesktop* best = nullptr;

    for (const auto& cd : cache.desktops) {
        int score = 0;

        // Exact Name= match with clean .lnk title (e.g. "LibreOffice Writer", "Mailspring")
        if (!lnkLabelLow.empty() && cd.nameLower == lnkLabelLow) {
            score += 120;
        }
        // Case-insensitive .desktop filename match
        if (!appName.empty() && cd.fileStemLower == appName) {
            score += 90;
        } else if (!lnkLabelLow.empty() && cd.fileStemLower == lnkLabelLow) {
            score += 80;
        }

        // Command & argument matching inside Exec= (e.g. libreoffice --writer)
        if (!argTokens.empty() && !cd.execTokens.empty()) {
            std::wstring firstArgFull = argTokens[0];
            std::wstring firstArgBase = TokenBasenameLower(firstArgFull);
            std::wstring firstExecFull = cd.execTokens[0];
            std::wstring firstExecBase = TokenBasenameLower(firstExecFull);

            if (firstArgFull == firstExecFull || firstArgBase == firstExecBase) {
                score += 75;
                int matchedExtra = 0;
                for (size_t ai = 1; ai < argTokens.size(); ++ai) {
                    if (argTokens[ai].rfind(L"-", 0) == 0 || argTokens[ai].find(L'/') != std::wstring::npos) {
                        for (size_t ei = 1; ei < cd.execTokens.size(); ++ei) {
                            if (cd.execTokens[ei] == argTokens[ai] ||
                                TokenBasenameLower(cd.execTokens[ei]) == TokenBasenameLower(argTokens[ai])) {
                                matchedExtra += 35;
                                break;
                            }
                        }
                    }
                }
                score += matchedExtra;
                if (argTokens.size() == 1 && cd.execTokens.size() == 1) {
                    score += 15;
                }
            }
        }

        if (score > 0 && !cd.info.noDisplay) {
            score += 10;
        }
        if (score > bestScore) {
            bestScore = score;
            best = &cd;
        }
    }

    if (best && bestScore >= 75) {
        if (HICON hIc = ResolveWslIconFromDesktopInfo(uncRoot, best->info, desiredSize)) {
            outIcon = hIc;
            return true;
        }
    }

    // 2. Fallback direct filename check if cache missed or had no match
    if (!appName.empty()) {
        std::wstring deskPath = uncRoot + L"\\usr\\share\\applications\\" + appName + L".desktop";
        outIcon = ResolveWslIcon(deskPath, desiredSize, allowWslExeFallback);
        if (outIcon) return true;
        std::wstring lowName = ToLowerW(appName);
        if (lowName != appName) {
            deskPath = uncRoot + L"\\usr\\share\\applications\\" + lowName + L".desktop";
            outIcon = ResolveWslIcon(deskPath, desiredSize, allowWslExeFallback);
            if (outIcon) return true;
        }
    }
    return false;
}

static HICON LoadShortcutIcon(const std::wstring& lnkPath, int desiredSize, int depth) {
    if (depth >= 3) return nullptr;

    HICON hIcon = nullptr;
    IShellLinkW* pShellLink = nullptr;
    HRESULT hrCo = CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER,
                                    IID_IShellLinkW, reinterpret_cast<void**>(&pShellLink));
    if (SUCCEEDED(hrCo)) {
        IPersistFile* pPersistFile = nullptr;
        HRESULT hrQi = pShellLink->QueryInterface(IID_IPersistFile, reinterpret_cast<void**>(&pPersistFile));
        if (SUCCEEDED(hrQi)) {
            HRESULT hrLoad = pPersistFile->Load(lnkPath.c_str(), STGM_READ);
            if (SUCCEEDED(hrLoad)) {
                wchar_t target[MAX_PATH]{};
                wchar_t args[1024]{};
                pShellLink->GetArguments(args, 1024);
                bool hasTarget = SUCCEEDED(pShellLink->GetPath(target, MAX_PATH, nullptr, SLGP_UNCPRIORITY)) && target[0] != L'\0';
                std::wstring tgtLow = hasTarget ? ToLowerW(target) : std::wstring();
                bool isWslTarget = hasTarget && (tgtLow.find(L"wslg.exe") != std::wstring::npos ||
                                                 tgtLow.find(L"wsl.exe") != std::wstring::npos);

                // For WSLg Start Menu shortcuts, prefer native full-size Linux PNG/ICO/SVG over the shrunken Tux-overlaid .ico
                if (isWslTarget) {
                    HICON hWsl = nullptr;
                    if (TryResolveWslFromArgs(args, lnkPath, desiredSize, hWsl, false) && hWsl) {
                        hIcon = hWsl;
                    }
                }

                if (!hIcon) {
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
                            } else if (expLow.size() >= 4 && expLow.rfind(L".svg") == expLow.size() - 4) {
                                hIcon = LoadSvgFileDirect2D(expStr, desiredSize);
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
                }

                if (!hIcon && hasTarget) {
                    if (isWslTarget) {
                        HICON hWsl = nullptr;
                        if (TryResolveWslFromArgs(args, lnkPath, desiredSize, hWsl, true) && hWsl) {
                            hIcon = hWsl;
                        }
                    }
                    if (!hIcon) {
                        hIcon = LoadScaledIcon(target, desiredSize, depth + 1);
                    }
                }
            } else {
                DndLog(L"LoadShortcutIcon IPersistFile::Load failed hr=0x%08X path=%s",
                       static_cast<unsigned>(hrLoad), lnkPath.c_str());
            }
            pPersistFile->Release();
        } else {
            DndLog(L"LoadShortcutIcon QueryInterface(IPersistFile) failed hr=0x%08X path=%s",
                   static_cast<unsigned>(hrQi), lnkPath.c_str());
        }
        pShellLink->Release();
    } else {
        DndLog(L"LoadShortcutIcon CoCreateInstance(ShellLink) failed hr=0x%08X path=%s",
               static_cast<unsigned>(hrCo), lnkPath.c_str());
    }
    return hIcon;
}

static HICON LoadStockIcon(UINT siid, int desiredSize) {
    struct StockIconInfoLocal {
        DWORD cbSize;
        HICON hIcon;
        int iSysImageIndex;
        int iIcon;
        WCHAR szPath[MAX_PATH];
    };
    typedef HRESULT (WINAPI* PFN_SHGetStockIconInfo)(UINT, UINT, StockIconInfoLocal*);
    static PFN_SHGetStockIconInfo pStock = nullptr;
    static bool searched = false;
    if (!searched) {
        searched = true;
        LoadProc(GetModuleHandleW(L"shell32.dll"), "SHGetStockIconInfo", pStock);
    }
    if (pStock) {
        static constexpr UINT kShgsiIcon = 0x000000100;
        static constexpr UINT kShgsiLarge = 0x000000000;
        static constexpr UINT kShgsiSmall = 0x000000001;
        StockIconInfoLocal sii{};
        sii.cbSize = sizeof(sii);
        UINT flags = kShgsiIcon | ((desiredSize <= 16) ? kShgsiSmall : kShgsiLarge);
        HRESULT hr = pStock(siid, flags, &sii);
        if (SUCCEEDED(hr) && sii.hIcon) {
            return sii.hIcon;
        }
        DndLog(L"SHGetStockIconInfo failed siid=%u hr=0x%08X", siid, static_cast<unsigned>(hr));
    }
    return nullptr;
}

static std::wstring ExtractExeFromCommand(const std::wstring& cmd) {
    if (cmd.empty()) return L"";
    size_t i = 0;
    while (i < cmd.size() && (cmd[i] == L' ' || cmd[i] == L'\t')) ++i;
    if (i >= cmd.size()) return L"";

    std::wstring candidate;
    if (cmd[i] == L'"') {
        size_t endQ = cmd.find(L'"', i + 1);
        if (endQ == std::wstring::npos) return L"";
        candidate = cmd.substr(i + 1, endQ - i - 1);
    } else {
        std::wstring low = ToLowerW(cmd);
        size_t exePos = low.find(L".exe", i);
        if (exePos != std::wstring::npos) {
            candidate = cmd.substr(i, exePos + 4 - i);
        } else {
            size_t endS = cmd.find_first_of(L" \t", i);
            candidate = (endS == std::wstring::npos) ? cmd.substr(i) : cmd.substr(i, endS - i);
        }
    }

    wchar_t expanded[MAX_PATH * 2]{};
    if (ExpandEnvironmentStringsW(candidate.c_str(), expanded, MAX_PATH * 2) > 0) {
        candidate = expanded;
    }
    std::wstring lowCand = ToLowerW(candidate);
    if (lowCand.find(L"launchwinapp.exe") != std::wstring::npos) return L"";
    DWORD attrs = GetFileAttributesW(candidate.c_str());
    if (attrs == INVALID_FILE_ATTRIBUTES || (attrs & FILE_ATTRIBUTE_DIRECTORY)) return L"";
    return candidate;
}

static bool QueryAssocString(DWORD strType, const wchar_t* assoc, std::wstring& out) {
    typedef HRESULT (WINAPI* PFN_AssocQueryStringW)(ASSOCF, ASSOCSTR, LPCWSTR, LPCWSTR, LPWSTR, DWORD*);
    static HMODULE hShlwapi = nullptr;
    static PFN_AssocQueryStringW pAssoc = nullptr;
    static bool searched = false;
    if (!searched) {
        searched = true;
        hShlwapi = LoadLibraryW(L"shlwapi.dll");
        if (hShlwapi) {
            LoadProc(hShlwapi, "AssocQueryStringW", pAssoc);
        }
    }
    if (!pAssoc) return false;

    wchar_t buf[MAX_PATH * 2]{};
    DWORD cch = MAX_PATH * 2;
    HRESULT hr = pAssoc(ASSOCF_NOTRUNCATE, static_cast<ASSOCSTR>(strType), assoc, L"open", buf, &cch);
    if (SUCCEEDED(hr) && buf[0] != L'\0') {
        out = buf;
        return true;
    }
    return false;
}

static std::wstring ResolveProtocolExecutable(const wchar_t* scheme) {
    if (!scheme || scheme[0] == L'\0') return L"";

    std::wstring userChoiceKey = std::wstring(L"Software\\Microsoft\\Windows\\Shell\\Associations\\UrlAssociations\\") +
                                 scheme + L"\\UserChoice";
    std::wstring progId;
    if (ReadRegString(HKEY_CURRENT_USER, userChoiceKey.c_str(), L"ProgId", progId)) {
        std::wstring cmdKey = progId + L"\\shell\\open\\command";
        std::wstring cmdVal;
        if (ReadRegString(HKEY_CLASSES_ROOT, cmdKey.c_str(), nullptr, cmdVal)) {
            std::wstring exe = ExtractExeFromCommand(cmdVal);
            if (!exe.empty()) return exe;
        }
    }

    std::wstring assocOut;
    if (QueryAssocString(ASSOCSTR_COMMAND, scheme, assocOut)) {
        std::wstring exe = ExtractExeFromCommand(assocOut);
        if (!exe.empty()) return exe;
    }
    if (QueryAssocString(ASSOCSTR_EXECUTABLE, scheme, assocOut)) {
        std::wstring exe = ExtractExeFromCommand(assocOut);
        if (!exe.empty()) return exe;
    }
    return L"";
}

static HICON ResolveIconLocationSpec(const std::wstring& spec, int desiredSize) {
    if (spec.empty() || spec[0] == L'@') return nullptr;

    std::wstring clean = spec;
    int iconIndex = 0;
    size_t comma = clean.find_last_of(L',');
    if (comma != std::wstring::npos) {
        iconIndex = _wtoi(clean.substr(comma + 1).c_str());
        clean = clean.substr(0, comma);
    }
    while (!clean.empty() && (clean.front() == L' ' || clean.front() == L'"')) clean.erase(clean.begin());
    while (!clean.empty() && (clean.back() == L' ' || clean.back() == L'"')) clean.pop_back();
    if (clean.empty()) return nullptr;

    wchar_t expanded[MAX_PATH * 2]{};
    if (ExpandEnvironmentStringsW(clean.c_str(), expanded, MAX_PATH * 2) > 0) {
        clean = expanded;
    }
    DWORD attrs = GetFileAttributesW(clean.c_str());
    if (attrs == INVALID_FILE_ATTRIBUTES || (attrs & FILE_ATTRIBUTE_DIRECTORY)) return nullptr;
    return ExtractFromModuleIndex(clean, iconIndex, desiredSize);
}

static HICON ResolveProtocolIcon(const wchar_t* scheme, int desiredSize) {
    std::wstring exe = ResolveProtocolExecutable(scheme);
    if (!exe.empty()) {
        if (HICON hExe = ExtractFromModuleIndex(exe, 0, desiredSize)) {
            return hExe;
        }
    }
    std::wstring userChoiceKey = std::wstring(L"Software\\Microsoft\\Windows\\Shell\\Associations\\UrlAssociations\\") +
                                 scheme + L"\\UserChoice";
    std::wstring progId;
    if (ReadRegString(HKEY_CURRENT_USER, userChoiceKey.c_str(), L"ProgId", progId)) {
        std::wstring iconKey = progId + L"\\DefaultIcon";
        std::wstring iconSpec;
        if (ReadRegString(HKEY_CLASSES_ROOT, iconKey.c_str(), nullptr, iconSpec)) {
            if (HICON hSpec = ResolveIconLocationSpec(iconSpec, desiredSize)) {
                return hSpec;
            }
        }
    }
    std::wstring assocIcon;
    if (QueryAssocString(ASSOCSTR_DEFAULTICON, scheme, assocIcon)) {
        if (HICON hSpec = ResolveIconLocationSpec(assocIcon, desiredSize)) {
            return hSpec;
        }
    }
    return nullptr;
}

static std::wstring FriendlyBrowserLabel(const std::wstring& exePath) {
    if (exePath.empty()) return L"Web Browser";
    std::wstring low = ToLowerW(exePath);
    size_t sl = low.find_last_of(L"\\/");
    std::wstring base = (sl == std::wstring::npos) ? low : low.substr(sl + 1);
    if (base == L"msedge.exe") return L"Microsoft Edge";
    if (base == L"chrome.exe") return L"Google Chrome";
    if (base == L"firefox.exe") return L"Firefox";
    if (base == L"brave.exe") return L"Brave";
    if (base == L"opera.exe") return L"Opera";
    if (base == L"vivaldi.exe") return L"Vivaldi";
    if (base == L"waterfox.exe") return L"Waterfox";
    if (base == L"librewolf.exe") return L"LibreWolf";
    if (base == L"zen.exe") return L"Zen Browser";
    if (base == L"floorp.exe") return L"Floorp";
    if (base == L"iexplore.exe") return L"Internet Explorer";
    std::wstring lbl = DeriveLabelFromPath(exePath);
    return lbl.empty() ? L"Web Browser" : lbl;
}

static HICON LoadScaledIcon(const std::wstring& path, int desiredSize, int depth) {
    if (path.empty()) return nullptr;

    std::wstring low = ToLowerW(path);
    wchar_t sysDir[MAX_PATH]{};
    GetSystemDirectoryW(sysDir, MAX_PATH);

    if (low.rfind(L"explorer.exe ", 0) == 0) {
        wchar_t winDir[MAX_PATH]{};
        GetWindowsDirectoryW(winDir, MAX_PATH);
        if (low.find(L"printersfolder") != std::wstring::npos) {
            static constexpr UINT kSiidPrinter = 16;
            if (HICON hPrinter = LoadStockIcon(kSiidPrinter, desiredSize)) {
                return hPrinter;
            }
            return ExtractFromModuleIndex(std::wstring(sysDir) + L"\\shell32.dll", 16, desiredSize);
        }
        return ExtractFromModuleIndex(std::wstring(winDir) + L"\\explorer.exe", 0, desiredSize);
    }

    if (low == L"control.exe" || (low.size() >= 12 && low.rfind(L"\\control.exe") == low.size() - 12)) {
        if (HICON hCp = ExtractFromModuleIndex(std::wstring(sysDir) + L"\\imageres.dll", -27, desiredSize)) {
            return hCp;
        }
        if (HICON hExe = ExtractFromModuleIndex(path, 0, desiredSize)) {
            return hExe;
        }
        static constexpr UINT kSiidSettings = 106;
        return LoadStockIcon(kSiidSettings, desiredSize);
    }

    if (low == L"mailto:" || low.rfind(L"mailto:", 0) == 0) {
        if (HICON hMail = ResolveProtocolIcon(L"mailto", desiredSize)) {
            return hMail;
        }
        return ExtractFromModuleIndex(std::wstring(sysDir) + L"\\shell32.dll", 265, desiredSize);
    }

    if (low.rfind(L"https://", 0) == 0 || low.rfind(L"http://", 0) == 0) {
        if (HICON hWeb = ResolveProtocolIcon(L"https", desiredSize)) {
            return hWeb;
        }
        static constexpr UINT kSiidInternet = 104;
        static constexpr UINT kSiidWorld = 13;
        if (HICON hNet = LoadStockIcon(kSiidInternet, desiredSize)) return hNet;
        if (HICON hWorld = LoadStockIcon(kSiidWorld, desiredSize)) return hWorld;
        return ExtractFromModuleIndex(std::wstring(sysDir) + L"\\shell32.dll", 13, desiredSize);
    }

    if (low.find(L"://") != std::wstring::npos) {
        static constexpr UINT kSiidWorld = 13;
        if (HICON hWorld = LoadStockIcon(kSiidWorld, desiredSize)) return hWorld;
        return ExtractFromModuleIndex(std::wstring(sysDir) + L"\\shell32.dll", 13, desiredSize);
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

    if (low.size() >= 4 && low.rfind(L".svg") == low.size() - 4) {
        if (HICON hSvgIc = LoadSvgFileDirect2D(path, desiredSize)) return hSvgIc;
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

static HICON LoadRecycleBinIcon(bool full, int desiredSize) {
    static constexpr UINT kSiidRecycler = 31;
    static constexpr UINT kSiidRecyclerFull = 32;
    if (HICON hStock = LoadStockIcon(full ? kSiidRecyclerFull : kSiidRecycler, desiredSize)) {
        return hStock;
    }
    wchar_t sysDir[MAX_PATH]{};
    GetSystemDirectoryW(sysDir, MAX_PATH);
    return ExtractFromModuleIndex(std::wstring(sysDir) + L"\\shell32.dll", full ? 32 : 31, desiredSize);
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
    if (IsTrashPath(item.path)) {
        bool full = QueryRecycleBinHasItems();
        item.hIcon32 = LoadRecycleBinIcon(full, 32);
        item.hIcon16 = LoadRecycleBinIcon(full, 16);
        return;
    }
    item.hIcon32 = LoadScaledIcon(item.path, 32);
    item.hIcon16 = LoadScaledIcon(item.path, 16);
    if (!item.path.empty() && !item.hIcon32 && !item.hIcon16) {
        DndLog(L"PopulateItemIcons failed path=%s err=%u",
               item.path.c_str(), static_cast<unsigned>(GetLastError()));
    }
}

static void RefreshRecycleBinState(AppState* app, bool forceReloadIcons = false) {
    if (!app) return;
    bool isFull = QueryRecycleBinHasItems();
    bool changed = !app->recycleBinQueried || (isFull != app->recycleBinFull) || forceReloadIcons;
    app->recycleBinFull = isFull;
    app->recycleBinQueried = true;
    if (!changed) return;

    auto updateItem = [&](LaunchItem& it) -> bool {
        if (!IsTrashPath(it.path)) return false;
        FreeLaunchItemIcons(it);
        it.hIcon32 = LoadRecycleBinIcon(isFull, 32);
        it.hIcon16 = LoadRecycleBinIcon(isFull, 16);
        return true;
    };

    for (auto& s : app->leftSlots) {
        if (updateItem(s.primary)) {
            if (app->hwndMain) InvalidateRect(app->hwndMain, &s.iconRect, FALSE);
        }
        for (auto& sub : s.subItems) {
            if (updateItem(sub) && s.hwndSub && IsWindowVisible(s.hwndSub)) {
                InvalidateRect(s.hwndSub, nullptr, FALSE);
            }
        }
    }
    for (auto& s : app->rightSlots) {
        if (updateItem(s.primary)) {
            if (app->hwndMain) InvalidateRect(app->hwndMain, &s.iconRect, FALSE);
        }
        for (auto& sub : s.subItems) {
            if (updateItem(sub) && s.hwndSub && IsWindowVisible(s.hwndSub)) {
                InvalidateRect(s.hwndSub, nullptr, FALSE);
            }
        }
    }
    if (updateItem(app->switchPos3)) {
        if (app->hwndMain) InvalidateRect(app->hwndMain, &app->switchBlankRect, FALSE);
    }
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
static void EnablePanelDropTarget(HWND hwnd);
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
    if (IsTrashPath(path)) return L"Trash";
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
        L" (archlinux)", L" (arch)", L" (arcolinux)", L" (endeavouros)", L" (cachyos)",
        L" (ubuntu)", L" (ubuntu-24.04)", L" (ubuntu-22.04)", L" (ubuntu-20.04)",
        L" (debian)", L" (fedora)", L" (kali-linux)", L" (manjaro)",
        L" (opensuse)", L" (opensuse-tumbleweed)", L" (opensuse-leap)",
        L" (mint)", L" (alpine)", L" (nixos)"
    };
    for (const auto& suffix : distroSuffixes) {
        if (name.size() >= suffix.size() &&
            ToLowerW(name.substr(name.size() - suffix.size())) == ToLowerW(suffix)) {
            name = name.substr(0, name.size() - suffix.size());
            while (!name.empty() && name.back() == L' ') name.pop_back();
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
                if (FindWslDesktopForBinary(GetWslUncRoot(path, distro), binName, dei, linuxPath) && !dei.name.empty()) {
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
            std::string iv = TrimA(trim.substr(5));
            while (!iv.empty() && (iv.front() == '"' || iv.front() == '\'')) iv.erase(iv.begin());
            while (!iv.empty() && (iv.back() == '"' || iv.back() == '\'')) iv.pop_back();
            info.icon = Utf8OrAnsiToWide(TrimA(iv));
        } else if (trim.rfind("Type=", 0) == 0 && info.type.empty()) {
            info.type = Utf8OrAnsiToWide(TrimA(trim.substr(5)));
        } else if (trim.rfind("NoDisplay=", 0) == 0 || trim.rfind("Hidden=", 0) == 0) {
            size_t eqPos = trim.find('=');
            std::string val = (eqPos == std::string::npos) ? "" : ToLowerA(TrimA(trim.substr(eqPos + 1)));
            if (val == "true" || val == "1") info.noDisplay = true;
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
        if (!CreateProcessW(nullptr, modCmd.data(), nullptr, nullptr, FALSE, createFlags, nullptr, nullptr, &si, &pi)) {
            DndLog(L"CreateProcessW(WSL) failed err=%u cmd=%s",
                   static_cast<unsigned>(GetLastError()), cmdLine.c_str());
        } else if (pi.hProcess) {
            CloseHandle(pi.hProcess);
            CloseHandle(pi.hThread);
        }
        return;
    }

    if (IsTrashPath(item.path)) {
        HINSTANCE rc = ShellExecuteW(app->hwndMain, L"open", L"explorer.exe",
                                     L"shell:RecycleBinFolder", nullptr, SW_SHOWNORMAL);
        LogShellExecuteFailure(L"LaunchTarget:Trash", L"open", L"explorer.exe", L"shell:RecycleBinFolder", rc);
        return;
    }

    std::wstring low = ToLowerW(item.path);
    if (low.rfind(L"explorer.exe ", 0) == 0) {
        std::wstring args = item.path.substr(13);
        while (!args.empty() && args.front() == L' ') args.erase(args.begin());
        HINSTANCE rc = ShellExecuteW(app->hwndMain, L"open", L"explorer.exe",
                                     args.empty() ? nullptr : args.c_str(), nullptr, SW_SHOWNORMAL);
        LogShellExecuteFailure(L"LaunchTarget:Explorer", L"open", L"explorer.exe",
                               args.empty() ? L"" : args.c_str(), rc);
        return;
    }

    std::wstring workDir;
    size_t slash = item.path.find_last_of(L"\\/");
    if (slash != std::wstring::npos) {
        if (low.size() < 4 || low.rfind(L".lnk") != low.size() - 4) {
            workDir = item.path.substr(0, slash);
        }
    }
    const wchar_t* verb = (low.rfind(L"mailto:", 0) == 0 || low.find(L"://") != std::wstring::npos)
                              ? L"open"
                              : nullptr;
    HINSTANCE rc = ShellExecuteW(app->hwndMain, verb, item.path.c_str(), nullptr,
                                 workDir.empty() ? nullptr : workDir.c_str(), SW_SHOWNORMAL);
    LogShellExecuteFailure(L"LaunchTarget", verb, item.path.c_str(), L"", rc);
}

// ---------------------------------------------------------------------------
// INI Configuration Persistence (bbFrontPanel.ini)
// ---------------------------------------------------------------------------
static void LoadDefaultsIfEmpty(AppState* app) {
    app->leftSlots.clear();
    app->rightSlots.clear();

    app->leftSlots.resize(3);
    app->rightSlots.resize(5);

    // Left 0: File Manager
    app->leftSlots[0].primary.label = L"Files";
    app->leftSlots[0].primary.path = L"explorer.exe shell:MyComputerFolder";
    app->leftSlots[0].hasSubpanel = true;
    PopulateItemIcons(app->leftSlots[0].primary);
    EnsurePrimaryAtSubZero(&app->leftSlots[0], true);

    // Left 1: Personal Applications (Notepad + Calculator & Terminal/CMD subpanel)
    app->leftSlots[1].primary.label = L"Personal Apps";
    app->leftSlots[1].primary.path = L"C:\\Windows\\System32\\notepad.exe";
    app->leftSlots[1].hasSubpanel = true;
    PopulateItemIcons(app->leftSlots[1].primary);
    EnsurePrimaryAtSubZero(&app->leftSlots[1], true);

    {
        LaunchItem calc{};
        calc.label = L"Calculator";
        calc.path = L"C:\\Windows\\System32\\calc.exe";
        PopulateItemIcons(calc);
        app->leftSlots[1].subItems.push_back(calc);

        std::wstring termPath = L"C:\\Windows\\System32\\cmd.exe";
        std::wstring termLabel = L"Command Prompt";
        wchar_t localApp[MAX_PATH]{};
        if (GetEnvironmentVariableW(L"LOCALAPPDATA", localApp, MAX_PATH) > 0) {
            std::wstring wt = std::wstring(localApp) + L"\\Microsoft\\WindowsApps\\wt.exe";
            if (GetFileAttributesW(wt.c_str()) != INVALID_FILE_ATTRIBUTES) {
                HICON hWt = ExtractFromModuleIndex(wt, 0, 32);
                if (hWt) {
                    DestroyIcon(hWt);
                    termPath = wt;
                    termLabel = L"Terminal";
                }
            }
        }
        LaunchItem term{};
        term.label = termLabel;
        term.path = termPath;
        PopulateItemIcons(term);
        app->leftSlots[1].subItems.push_back(term);
    }

    // Left 2: Mail + Default Web Browser subpanel
    app->leftSlots[2].primary.label = L"Mail";
    app->leftSlots[2].primary.path = L"mailto:";
    app->leftSlots[2].hasSubpanel = true;
    PopulateItemIcons(app->leftSlots[2].primary);
    EnsurePrimaryAtSubZero(&app->leftSlots[2], true);

    {
        LaunchItem browser{};
        std::wstring browserExe = ResolveProtocolExecutable(L"https");
        if (!browserExe.empty()) {
            browser.path = browserExe;
            browser.label = FriendlyBrowserLabel(browserExe);
        } else {
            browser.path = L"https://";
            browser.label = L"Web Browser";
        }
        PopulateItemIcons(browser);
        app->leftSlots[2].subItems.push_back(browser);
    }

    // Right 0: Printers
    app->rightSlots[0].primary.label = L"Printers";
    app->rightSlots[0].primary.path = L"explorer.exe shell:PrintersFolder";
    PopulateItemIcons(app->rightSlots[0].primary);

    // Right 1: Style Manager / Settings (Control Panel)
    app->rightSlots[1].primary.label = L"Settings";
    app->rightSlots[1].primary.path = L"C:\\Windows\\System32\\control.exe";
    PopulateItemIcons(app->rightSlots[1].primary);

    // Right 2: Application Manager / System (Task Manager)
    app->rightSlots[2].primary.label = L"Tasks";
    app->rightSlots[2].primary.path = L"C:\\Windows\\System32\\taskmgr.exe";
    PopulateItemIcons(app->rightSlots[2].primary);

    // Right 3: System Info (ex CDE Help)
    app->rightSlots[3].primary.label = L"System Info";
    app->rightSlots[3].primary.path = L"C:\\Windows\\System32\\msinfo32.exe";
    PopulateItemIcons(app->rightSlots[3].primary);

    // Right 4: Trash (Recycle Bin - rightmost slot)
    app->rightSlots[4].primary.label = L"Trash";
    app->rightSlots[4].primary.path = L"explorer.exe shell:RecycleBinFolder";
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
    if (!WritePrivateProfileStringW(L"Window", L"PosX", buf, ini)) {
        DndLog(L"SaveConfigToPath failed ini=%s err=%u", ini, static_cast<unsigned>(GetLastError()));
    }
    _snwprintf(buf, 64, L"%d", app->posY);
    WritePrivateProfileStringW(L"Window", L"PosY", buf, ini);
    WritePrivateProfileStringW(L"Window", L"AnchorBottomCenter", app->anchorBottomCenter ? L"1" : L"0", ini);
    WritePrivateProfileStringW(L"Window", L"DebugLog", app->debugLog ? L"1" : L"0", ini);
    _snwprintf(buf, 64, L"%d", app->activeWorkspace);
    WritePrivateProfileStringW(L"Window", L"ActiveWorkspace", buf, ini);
    _snwprintf(buf, 64, L"%d", static_cast<int>(app->leftSlots.size()));
    WritePrivateProfileStringW(L"Window", L"LeftCount", buf, ini);
    _snwprintf(buf, 64, L"%d", static_cast<int>(app->rightSlots.size()));
    WritePrivateProfileStringW(L"Window", L"RightCount", buf, ini);

    int wsCount = std::max(1, std::min(MAX_WORKSPACES, static_cast<int>(app->customWsNames.size())));
    _snwprintf(buf, 64, L"%d", wsCount);
    WritePrivateProfileStringW(L"Window", L"WsCount", buf, ini);
    for (int i = 0; i < wsCount; ++i) {
        wchar_t key[32]{};
        _snwprintf(key, 32, L"WsName%d", i);
        WritePrivateProfileStringW(L"Window", key, app->customWsNames[static_cast<size_t>(i)].c_str(), ini);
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
    if (attrs == INVALID_FILE_ATTRIBUTES) {
        DndLog(L"LoadConfigFromPath not found ini=%s err=%u", ini, static_cast<unsigned>(GetLastError()));
        return false;
    }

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
    app->debugLog = (GetPrivateProfileIntW(L"Window", L"DebugLog", 0, ini) != 0);

    int wsCount = std::max(1, std::min(MAX_WORKSPACES, static_cast<int>(
        GetPrivateProfileIntW(L"Window", L"WsCount", 4, ini))));
    app->activeWorkspace = std::max(0, std::min(MAX_WORKSPACES - 1, static_cast<int>(
        GetPrivateProfileIntW(L"Window", L"ActiveWorkspace", 0, ini))));

    app->customWsNames.resize(static_cast<size_t>(wsCount));
    app->wsNames.resize(static_cast<size_t>(wsCount));
    wchar_t wsBuf[128]{};
    for (int i = 0; i < wsCount; ++i) {
        wchar_t key[32]{};
        _snwprintf(key, 32, L"WsName%d", i);
        std::wstring defLbl = FormatWorkspaceButtonName(L"", i);
        GetPrivateProfileStringW(L"Window", key, defLbl.c_str(), wsBuf, 128, ini);
        app->customWsNames[static_cast<size_t>(i)] = (wsBuf[0] != L'\0') ? wsBuf : defLbl;
        app->wsNames[static_cast<size_t>(i)] = app->customWsNames[static_cast<size_t>(i)];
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
    int wsCount = std::max(1, static_cast<int>(app->wsNames.size()));
    if (targetIdx < 0 || targetIdx >= wsCount) return;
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
        int realCur = 0;
        int totalWinDesks = 0;
        if (QueryWindowsCurrentVirtualDesktop(realCur, totalWinDesks) && totalWinDesks > 1) {
            int clampedCur = std::max(0, std::min(wsCount - 1, realCur));
            int delta = targetIdx - clampedCur;
            if (delta > 0) SimulateWinCtrlArrow(true, delta);
            else if (delta < 0) SimulateWinCtrlArrow(false, -delta);
        }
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
            // Sync with native Windows Virtual Desktops only when total > 1;
            // otherwise keep pure stand-alone 4 CDE workspaces without overwriting activeWorkspace.
            int realCur = 0, total = 0;
            if (QueryWindowsCurrentVirtualDesktop(realCur, total) && total > 1) {
                int targetCount = std::min(MAX_WORKSPACES, total);
                bool resized = false;
                if (targetCount != static_cast<int>(app->wsNames.size())) {
                    std::vector<std::wstring> nextNames(static_cast<size_t>(targetCount));
                    for (int i = 0; i < targetCount; ++i) {
                        if (i < static_cast<int>(app->customWsNames.size()) && !app->customWsNames[static_cast<size_t>(i)].empty()) {
                            nextNames[static_cast<size_t>(i)] = app->customWsNames[static_cast<size_t>(i)];
                        } else {
                            nextNames[static_cast<size_t>(i)] = FormatWorkspaceButtonName(L"", i);
                        }
                    }
                    app->wsNames = std::move(nextNames);
                    resized = true;
                }
                int clamped = std::max(0, std::min(targetCount - 1, realCur));
                bool activeChanged = (clamped != app->activeWorkspace);
                app->activeWorkspace = clamped;
                if (resized) {
                    RelayoutAndResizePanel(app);
                } else if (activeChanged && app->hwndMain) {
                    InvalidateRect(app->hwndMain, &app->switchRect, FALSE);
                }
            } else {
                std::vector<std::wstring> fallback(4);
                for (int i = 0; i < 4; ++i) {
                    if (i < static_cast<int>(app->customWsNames.size()) && !app->customWsNames[static_cast<size_t>(i)].empty()) {
                        fallback[static_cast<size_t>(i)] = app->customWsNames[static_cast<size_t>(i)];
                    } else {
                        fallback[static_cast<size_t>(i)] = FormatWorkspaceButtonName(L"", i);
                    }
                }
                if (app->wsNames != fallback) {
                    app->wsNames = std::move(fallback);
                    if (app->activeWorkspace < 0 || app->activeWorkspace >= 4) {
                        app->activeWorkspace = std::max(0, std::min(3, app->activeWorkspace));
                    }
                    RelayoutAndResizePanel(app);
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
    if (lParam >= 0 && lParam < MAX_WORKSPACES) {
        int idx = static_cast<int>(lParam);
        app->activeWorkspace = idx;
        SyncBBLeanWorkspaceNamesFromRc(app, false);
        if (idx >= static_cast<int>(app->wsNames.size())) {
            int oldSz = static_cast<int>(app->wsNames.size());
            app->wsNames.resize(static_cast<size_t>(idx + 1));
            for (int i = oldSz; i <= idx; ++i) {
                app->wsNames[static_cast<size_t>(i)] = FormatWorkspaceButtonName(L"", i);
            }
            RelayoutAndResizePanel(app);
        } else if (app->hwndMain) {
            InvalidateRect(app->hwndMain, &app->switchRect, FALSE);
        }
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
            std::vector<std::wstring> remoteNames;
            if (bytesRead >= sizeof(BBDesktopInfo64) && info.deskNamesPtr != 0) {
                uint64_t nodePtr = info.deskNamesPtr;
                for (int i = 0; i < MAX_WORKSPACES && nodePtr != 0; ++i) {
                    uint64_t nextPtr = 0;
                    std::string nodeStr;
                    if (!ReadRemoteBBStringNode(hProc, nodePtr, nextPtr, nodeStr)) break;
                    remoteNames.push_back(nodeStr.empty() ? L"" : Utf8OrAnsiToWide(nodeStr));
                    nodePtr = nextPtr;
                }
            }

            int totalDesks = 0;
            if (info.ScreensX >= 1 && info.ScreensX <= MAX_WORKSPACES) {
                totalDesks = info.ScreensX;
            } else if (!remoteNames.empty()) {
                totalDesks = std::min(MAX_WORKSPACES, static_cast<int>(remoteNames.size()));
            } else if (!app->wsNames.empty()) {
                totalDesks = static_cast<int>(app->wsNames.size());
            } else {
                totalDesks = 4;
            }
            if (info.number >= totalDesks && info.number < MAX_WORKSPACES) {
                totalDesks = info.number + 1;
            }

            std::vector<std::wstring> nextNames(static_cast<size_t>(totalDesks));
            for (int i = 0; i < totalDesks; ++i) {
                std::wstring cand;
                if (i < static_cast<int>(remoteNames.size()) && !remoteNames[static_cast<size_t>(i)].empty()) {
                    cand = remoteNames[static_cast<size_t>(i)];
                } else if (i < static_cast<int>(app->wsNames.size()) && !app->wsNames[static_cast<size_t>(i)].empty()) {
                    cand = app->wsNames[static_cast<size_t>(i)];
                }
                nextNames[static_cast<size_t>(i)] = FormatWorkspaceButtonName(cand, i);
            }

            int prevActive = app->activeWorkspace;
            app->activeWorkspace = (info.number < totalDesks) ? info.number : 0;
            if (info.name[0] != '\0' && app->activeWorkspace >= 0 && app->activeWorkspace < totalDesks) {
                nextNames[static_cast<size_t>(app->activeWorkspace)] = Utf8OrAnsiToWide(info.name);
            }

            if (remoteNames.empty()) {
                bool namesDiffer = (nextNames != app->wsNames);
                if (namesDiffer) {
                    app->wsNames = std::move(nextNames);
                }
                SyncBBLeanWorkspaceNamesFromRc(app, false);
                if (namesDiffer && app->hwndMain) {
                    RelayoutAndResizePanel(app);
                } else if (prevActive != app->activeWorkspace && app->hwndMain) {
                    InvalidateRect(app->hwndMain, &app->switchRect, FALSE);
                }
            } else if (nextNames != app->wsNames) {
                app->wsNames = std::move(nextNames);
                if (app->hwndMain) {
                    RelayoutAndResizePanel(app);
                } else {
                    ComputeLayout(app);
                }
            } else if (prevActive != app->activeWorkspace && app->hwndMain) {
                InvalidateRect(app->hwndMain, &app->switchRect, FALSE);
            }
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
    for (const auto& r : app->wsRects) {
        AddTipTool(app->hwndTip, app->hwndMain, id++, r);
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

static int MeasureWorkspaceButtonWidth(AppState* app) {
    int wsCount = static_cast<int>(app->wsNames.size());
    int maxTextW = 0;
    HDC hdc = app->hwndMain ? GetDC(app->hwndMain) : CreateCompatibleDC(nullptr);
    if (hdc) {
        HFONT fontToUse = app->hFontSmall;
        HFONT tempFont = nullptr;
        if (!fontToUse) {
            const wchar_t* face = app->theme.fontName.empty() ? L"Segoe UI" : app->theme.fontName.c_str();
            tempFont = CreateFontW(-9, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                                   DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                   CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, face);
            fontToUse = tempFont;
        }
        HGDIOBJ oldFont = fontToUse ? SelectObject(hdc, fontToUse) : nullptr;
        for (int i = 0; i < wsCount; ++i) {
            std::wstring disp = FormatWorkspaceButtonName(app->wsNames[static_cast<size_t>(i)], i);
            SIZE sz{};
            if (GetTextExtentPoint32W(hdc, disp.c_str(), static_cast<int>(disp.size()), &sz)) {
                if (sz.cx > maxTextW) maxTextW = sz.cx;
            } else {
                RECT calcRc{ 0, 0, 0, 0 };
                DrawTextW(hdc, disp.c_str(), -1, &calcRc, DT_SINGLELINE | DT_CALCRECT);
                int tw = calcRc.right - calcRc.left;
                if (tw > maxTextW) maxTextW = tw;
            }
        }
        if (oldFont) SelectObject(hdc, oldFont);
        if (tempFont) DeleteObject(tempFont);
        if (app->hwndMain) ReleaseDC(app->hwndMain, hdc);
        else DeleteDC(hdc);
    }
    // Minimum 48px, uniform +16px horizontal padding for 3D Motif bevels and pressed offset
    return std::max(48, std::min(160, maxTextW + 16));
}

static void ComputeLayout(AppState* app) {
    if (app->wsNames.empty()) {
        app->wsNames = { L"One", L"Two", L"Three", L"Four" };
    }
    int wsCount = static_cast<int>(app->wsNames.size());
    if (app->activeWorkspace < 0) {
        app->activeWorkspace = 0;
    }

    const int topY = 4;
    const int widgetH = PANEL_HEIGHT - 8; // 56px
    const int arrowH = 11;
    const int trayTop = topY + arrowH + 1;    // 16
    const int trayBottom = topY + widgetH + 1; // 61

    int btnPad = (HANDLE_WIDTH - HANDLE_BTN_SIZE) / 2;
    app->winMenuBtnRect = { btnPad, 4, btnPad + HANDLE_BTN_SIZE, 4 + HANDLE_BTN_SIZE };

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

    const int cols = (wsCount + 1) / 2;
    const int wsW = MeasureWorkspaceButtonWidth(app);
    const int wsH = 22;
    const int wsGap = 4;
    const int gridW = cols * wsW + (cols - 1) * wsGap;
    const int switchW = 64 + gridW; // 5 + 22(lock) + 5 + gridW + 5 + 22(exit) + 5

    app->switchRect = { x, topY, x + switchW, topY + widgetH };
    {
        int sx = x + 5;
        int sy = topY + 4;
        // Position 1 (top-left): Lock; Position 3 (bottom-left): Blank / customizable (fpswitcon)
        app->lockRect        = { sx, sy, sx + 22, sy + 22 };
        app->switchBlankRect = { sx, sy + 26, sx + 22, sy + 48 };

        int wx = sx + 27;
        app->wsRects.resize(static_cast<size_t>(wsCount));
        for (int i = 0; i < wsCount; ++i) {
            int row = i / cols;
            int col = i % cols;
            int bx = wx + col * (wsW + wsGap);
            int by = sy + row * (wsH + wsGap);
            app->wsRects[static_cast<size_t>(i)] = { bx, by, bx + wsW, by + wsH };
        }

        // Position 2 (top-right): Busy/Activity LED; Position 4 (bottom-right): Exit icon (22x22)
        int ex = wx + gridW + 5;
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
    int rBtnLeft = app->panelWidth - HANDLE_WIDTH + btnPad;
    app->minBtnRect = {
        rBtnLeft, 4,
        rBtnLeft + HANDLE_BTN_SIZE, 4 + HANDLE_BTN_SIZE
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

static Gdiplus::Color ToGdiplusColor(COLORREF c, BYTE alpha = 255) {
    return Gdiplus::Color(alpha, GetRValue(c), GetGValue(c), GetBValue(c));
}

static void DrawClockWidget(HDC hdc, AppState* app) {
    const ThemePalette& th = app->theme;
    const RECT& rc = app->clockRect;
    bool pressed = (app->pressedTarget.zone == HitZone::ClockWidget);

    if (th.usingBBLean) {
        if (!th.clockSurf.parentRelative) {
            DrawStyledSurface(hdc, rc, th.clockSurf, th.borderColor, pressed, !th.clockSurf.flat, th.is070);
        } else if (pressed) {
            COLORREF trayMid = th.iconTray.parentRelative
                ? MixColor(th.panel.color, th.panel.colorTo, 0.5)
                : MixColor(th.iconTray.color, th.iconTray.colorTo, 0.5);
            DrawBevelEdge(hdc, rc, false, trayMid);
        }
    }

    SYSTEMTIME st{};
    GetLocalTime(&st);

    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;
    Gdiplus::REAL cx = static_cast<Gdiplus::REAL>(rc.left + rc.right) * 0.5f + (pressed ? 0.5f : 0.0f);
    Gdiplus::REAL cy = static_cast<Gdiplus::REAL>(rc.top + rc.bottom) * 0.5f + (pressed ? 0.5f : 0.0f);
    Gdiplus::REAL r = static_cast<Gdiplus::REAL>(std::max(12, std::min(w, h) / 2 - 2));

    Gdiplus::Graphics g(hdc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);

    COLORREF handCol = th.clockHands;
    COLORREF tickMinorCol = th.usingBBLean
        ? MixColor(th.clockHands, th.iconTray.parentRelative ? th.panel.color : th.iconTray.color, 0.35)
        : MixColor(th.clockHands, th.clockFaceBg, 0.35);

    if (!th.usingBBLean) {
        // Windows stand-alone mode: smooth anti-aliased dial face with subtle 3D rim
        COLORREF rimDark = MixColor(th.clockFaceBg, RGB(0, 0, 0), 0.45);
        COLORREF rimLight = MixColor(th.clockFaceBg, RGB(255, 255, 255), 0.40);
        Gdiplus::SolidBrush dialBr(ToGdiplusColor(th.clockFaceBg));
        g.FillEllipse(&dialBr, cx - r, cy - r, r * 2.0f, r * 2.0f);

        Gdiplus::Pen rimLightPen(ToGdiplusColor(rimLight), 1.0f);
        g.DrawArc(&rimLightPen, cx - r + 0.8f, cy - r + 0.8f, (r - 0.8f) * 2.0f, (r - 0.8f) * 2.0f, 135.0f, 180.0f);

        Gdiplus::Pen rimPen(ToGdiplusColor(rimDark), 1.2f);
        g.DrawEllipse(&rimPen, cx - r, cy - r, r * 2.0f, r * 2.0f);
    }

    // Hour tick marks (frameless bbAnalog style under bbLean, dial-mounted under Windows)
    Gdiplus::Pen majorTickPen(ToGdiplusColor(handCol), 1.3f);
    Gdiplus::Pen minorTickPen(ToGdiplusColor(tickMinorCol), 1.0f);
    for (int i = 0; i < 12; ++i) {
        double ang = (i * 30.0 - 90.0) * 3.14159265358979323846 / 180.0;
        bool isMajor = ((i % 3) == 0);
        Gdiplus::REAL innerR = r - (isMajor ? 3.8f : 2.0f);
        Gdiplus::REAL outerR = r - 0.8f;
        Gdiplus::REAL x1 = cx + innerR * static_cast<Gdiplus::REAL>(std::cos(ang));
        Gdiplus::REAL y1 = cy + innerR * static_cast<Gdiplus::REAL>(std::sin(ang));
        Gdiplus::REAL x2 = cx + outerR * static_cast<Gdiplus::REAL>(std::cos(ang));
        Gdiplus::REAL y2 = cy + outerR * static_cast<Gdiplus::REAL>(std::sin(ang));
        g.DrawLine(isMajor ? &majorTickPen : &minorTickPen, x1, y1, x2, y2);
    }

    // Hour hand
    double hAng = (((st.wHour % 12) + st.wMinute / 60.0) * 30.0 - 90.0) * 3.14159265358979323846 / 180.0;
    Gdiplus::Pen hPen(ToGdiplusColor(handCol), 2.1f);
    hPen.SetStartCap(Gdiplus::LineCapRound);
    hPen.SetEndCap(Gdiplus::LineCapRound);
    g.DrawLine(&hPen, cx, cy,
               cx + (r * 0.54f) * static_cast<Gdiplus::REAL>(std::cos(hAng)),
               cy + (r * 0.54f) * static_cast<Gdiplus::REAL>(std::sin(hAng)));

    // Minute hand
    double mAng = ((st.wMinute + st.wSecond / 60.0) * 6.0 - 90.0) * 3.14159265358979323846 / 180.0;
    Gdiplus::Pen mPen(ToGdiplusColor(handCol), 1.5f);
    mPen.SetStartCap(Gdiplus::LineCapRound);
    mPen.SetEndCap(Gdiplus::LineCapRound);
    g.DrawLine(&mPen, cx, cy,
               cx + (r * 0.78f) * static_cast<Gdiplus::REAL>(std::cos(mAng)),
               cy + (r * 0.78f) * static_cast<Gdiplus::REAL>(std::sin(mAng)));

    // Second hand (with counterweight tail like bbAnalog)
    double sAng = (st.wSecond * 6.0 - 90.0) * 3.14159265358979323846 / 180.0;
    Gdiplus::Pen sPen(Gdiplus::Color(255, 204, 68, 68), 1.0f);
    sPen.SetStartCap(Gdiplus::LineCapRound);
    sPen.SetEndCap(Gdiplus::LineCapRound);
    g.DrawLine(&sPen,
               cx - (r * 0.20f) * static_cast<Gdiplus::REAL>(std::cos(sAng)),
               cy - (r * 0.20f) * static_cast<Gdiplus::REAL>(std::sin(sAng)),
               cx + (r * 0.84f) * static_cast<Gdiplus::REAL>(std::cos(sAng)),
               cy + (r * 0.84f) * static_cast<Gdiplus::REAL>(std::sin(sAng)));

    // Center hub
    Gdiplus::SolidBrush hubBr(ToGdiplusColor(handCol));
    g.FillEllipse(&hubBr, cx - 1.6f, cy - 1.6f, 3.2f, 3.2f);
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

    // Tight recessed gutter behind the 2-row workspace button grid
    if (!app->wsRects.empty()) {
        RECT wsGridWell = {
            app->lockRect.right + 3,
            app->lockRect.top - 2,
            app->exitRect.left - 3,
            app->exitRect.bottom + 2
        };
        DrawStyledSurface(hdc, wsGridWell, th.switchWell, th.borderColor, true, true, th.is070);
    }

    SetBkMode(hdc, TRANSPARENT);
    SelectObject(hdc, app->hFontSmall);
    int wsCount = static_cast<int>(app->wsRects.size());
    for (int i = 0; i < wsCount; ++i) {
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

        DrawStyledSurface(hdc, app->wsRects[static_cast<size_t>(i)], st, border, isActive || isPressed, true, th.is070);

        RECT textRc = app->wsRects[static_cast<size_t>(i)];
        InflateRect(&textRc, -3, 0);
        if (isActive || isPressed) OffsetRect(&textRc, 1, 1);
        SetTextColor(hdc, fg);
        std::wstring rawName = (i < static_cast<int>(app->wsNames.size())) ? app->wsNames[static_cast<size_t>(i)] : L"";
        std::wstring displayName = FormatWorkspaceButtonName(rawName, i);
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
static int ComputeSubpanelHeight(int itemCount) {
    int topAfterTitle = 1 + SUBPANEL_TITLE_H + 1; // 1px outer border + full-width title bar + 1px divider
    return topAfterTitle + 4 + SUBPANEL_INSTALL_H + 5 + itemCount * (SUBPANEL_ITEM_H + 4) + 2;
}

static RECT GetSubpanelTitleRect(int w) {
    return { 1, 1, w - 1, 1 + SUBPANEL_TITLE_H };
}

static RECT GetSubpanelCloseRect() {
    return { 4, 3, 20, 1 + SUBPANEL_TITLE_H - 2 };
}

static RECT GetSubpanelInstallRect(int w) {
    int instTop = 1 + SUBPANEL_TITLE_H + 5;
    return { 5, instTop, w - 5, instTop + SUBPANEL_INSTALL_H };
}

static int GetSubpanelItemsTop() {
    return 1 + SUBPANEL_TITLE_H + 5 + SUBPANEL_INSTALL_H + 5;
}

static POINT ComputeSubpanelAnchorPos(AppState* app, const MainSlot& slot, int subH) {
    POINT pt{ slot.arrowRect.left, slot.arrowRect.top };
    ClientToScreen(app->hwndMain, &pt);

    int anchorX = pt.x - (SUBPANEL_WIDTH - (slot.arrowRect.right - slot.arrowRect.left)) / 2;
    int anchorY = pt.y - subH - 2;

    HMONITOR mon = MonitorFromWindow(app->hwndMain, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi{};
    mi.cbSize = sizeof(MONITORINFO);
    if (GetMonitorInfoW(mon, &mi)) {
        if (anchorX < mi.rcWork.left) anchorX = mi.rcWork.left;
        if (anchorX + SUBPANEL_WIDTH > mi.rcWork.right) anchorX = mi.rcWork.right - SUBPANEL_WIDTH;
        if (anchorY < mi.rcWork.top) {
            POINT ptBot{ slot.iconRect.left, slot.iconRect.bottom };
            ClientToScreen(app->hwndMain, &ptBot);
            anchorY = ptBot.y + 2;
        }
    }
    return { anchorX, anchorY };
}

static void OpenOrUpdateSubpanel(AppState* app, int side, int slotIdx) {
    MainSlot* slotPtr = GetSlotPtr(app, side, slotIdx);
    if (!slotPtr || !slotPtr->hasSubpanel) return;
    MainSlot& slot = *slotPtr;

    if (!slot.hwndSub) {
        slot.hwndSub = CreateWindowExW(
            WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_ACCEPTFILES,
            L"bbFrontPanelSubpanelClass",
            L"bbFrontPanelSubpanel",
            WS_POPUP,
            0, 0, SUBPANEL_WIDTH, 100,
            app->hwndMain, nullptr, app->hInst, app
        );
        if (!slot.hwndSub) return;
        EnablePanelDropTarget(slot.hwndSub);
    }
    slot.subHoverItem = -2;

    int itemCount = static_cast<int>(slot.subItems.size());
    int subH = ComputeSubpanelHeight(itemCount);

    slot.subAnchorPos = ComputeSubpanelAnchorPos(app, slot, subH);

    int x = slot.subAnchorPos.x;
    int y = slot.subAnchorPos.y;
    if (slot.subDetached) {
        x = slot.subDetachedPos.x;
        y = slot.subDetachedPos.y;
        POINT checkPt{ x + SUBPANEL_WIDTH / 2, y + SUBPANEL_TITLE_H / 2 };
        HMONITOR dMon = MonitorFromPoint(checkPt, MONITOR_DEFAULTTONEAREST);
        MONITORINFO dMi{};
        dMi.cbSize = sizeof(dMi);
        if (GetMonitorInfoW(dMon, &dMi)) {
            if (x < dMi.rcWork.left) x = dMi.rcWork.left;
            if (x + SUBPANEL_WIDTH > dMi.rcWork.right) x = dMi.rcWork.right - SUBPANEL_WIDTH;
            if (y < dMi.rcWork.top) y = dMi.rcWork.top;
            if (y + subH > dMi.rcWork.bottom) y = std::max(dMi.rcWork.top, dMi.rcWork.bottom - subH);
        }
        slot.subDetachedPos = { x, y };
    }

    SetWindowPos(slot.hwndSub, HWND_TOPMOST, x, y, SUBPANEL_WIDTH, subH, SWP_SHOWWINDOW | SWP_NOACTIVATE);
    InvalidateRect(slot.hwndSub, nullptr, FALSE);
    InvalidateRect(app->hwndMain, &slot.arrowRect, FALSE);
}

static void CloseSlotSubpanel(AppState* app, MainSlot* slot) {
    if (!slot) return;
    if (slot->hwndSub && IsWindowVisible(slot->hwndSub)) {
        ShowWindow(slot->hwndSub, SW_HIDE);
    }
    slot->subHoverItem = -2;
    slot->subDetached = false;
    slot->subDetachedPos = { 0, 0 };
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
    auto syncSlot = [&](int side, size_t i, MainSlot& s) {
        if (!IsSubpanelOpen(s)) return;
        if (s.subDetached) {
            int subH = ComputeSubpanelHeight(static_cast<int>(s.subItems.size()));
            s.subAnchorPos = ComputeSubpanelAnchorPos(app, s, subH);
        } else {
            OpenOrUpdateSubpanel(app, side, static_cast<int>(i));
        }
    };
    for (size_t i = 0; i < app->leftSlots.size(); ++i) {
        syncSlot(0, i, app->leftSlots[i]);
    }
    for (size_t i = 0; i < app->rightSlots.size(); ++i) {
        syncSlot(1, i, app->rightSlots[i]);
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

    RECT titleBar = GetSubpanelTitleRect(w);
    DrawStyledSurface(hdc, titleBar, th.menuTitle, th.borderColor, false, false, th.is070);
    {
        HPEN sepPen = CreatePen(PS_SOLID, 1, th.borderColor);
        HGDIOBJ oldPen = SelectObject(hdc, sepPen);
        MoveToEx(hdc, 1, titleBar.bottom, nullptr);
        LineTo(hdc, w - 1, titleBar.bottom);
        SelectObject(hdc, oldPen);
        DeleteObject(sepPen);
    }

    RECT closeBtn = GetSubpanelCloseRect();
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
    RECT titleTextRc = { closeBtn.right + 4, titleBar.top, titleBar.right - 4, titleBar.bottom };
    const wchar_t* titleStr = (slotPtr && !slotPtr->primary.label.empty()) ? slotPtr->primary.label.c_str() : L"Subpanel";
    DrawTextW(hdc, titleStr, -1, &titleTextRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

    // Top cell: "Install Icon" drop zone
    RECT instRc = GetSubpanelInstallRect(w);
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

    RECT tgtIcon = { instRc.left + 7, instRc.top + 6, instRc.left + 29, instRc.bottom - 6 };
    DrawStyledSurface(hdc, tgtIcon, th.usingBBLean ? th.menuTitle : th.panel, th.borderColor, true, true, th.is070);

    SetTextColor(hdc, (th.usingBBLean && instHover) ? th.menuHiliteText : th.menuFrameText);
    SelectObject(hdc, app->hFontBold);
    RECT instText = { tgtIcon.right + 8, instRc.top, instRc.right - 5, instRc.bottom };
    DrawTextW(hdc, L"Install Icon", -1, &instText, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

    if (slotPtr) {
        const auto& items = slotPtr->subItems;
        int y = GetSubpanelItemsTop();
        SelectObject(hdc, app->hFontMain);
        for (size_t i = 0; i < items.size(); ++i) {
            RECT itemRc = { 5, y, w - 5, y + SUBPANEL_ITEM_H };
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

            RECT lblRc = { itemRc.left + 42, itemRc.top + 2, itemRc.right - 5, itemRc.bottom - 2 };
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

static bool MovePathsToRecycleBin(HWND owner, const std::vector<std::wstring>& paths) {
    if (paths.empty()) return false;
    std::wstring fromList;
    for (const auto& p : paths) {
        if (p.empty()) continue;
        fromList += p;
        fromList.push_back(L'\0');
    }
    if (fromList.empty()) return false;
    fromList.push_back(L'\0'); // Double null-terminated as required by SHFILEOPSTRUCTW

    SHFILEOPSTRUCTW op{};
    op.hwnd = owner;
    op.wFunc = FO_DELETE;
    op.pFrom = fromList.c_str();
    op.fFlags = FOF_ALLOWUNDO | FOF_WANTNUKEWARNING;
    int rc = SHFileOperationW(&op);
    if (rc != 0 && !op.fAnyOperationsAborted) {
        DndLog(L"SHFileOperationW(FO_DELETE) failed rc=%d (0x%X) err=%u",
               rc, static_cast<unsigned>(rc), static_cast<unsigned>(GetLastError()));
    }
    return (rc == 0 && !op.fAnyOperationsAborted);
}

static void ExecuteSlotDropAction(AppState* app, const LaunchItem& target, const std::vector<std::wstring>& paths) {
    if (!app || target.path.empty() || paths.empty()) return;

    if (IsTrashPath(target.path)) {
        if (MovePathsToRecycleBin(app->hwndMain, paths)) {
            TriggerActivityLed(app);
        }
        RefreshRecycleBinState(app, true);
        return;
    }

    if (IsPrinterPath(target.path)) {
        for (const auto& p : paths) {
            if (!p.empty()) {
                HINSTANCE rc = ShellExecuteW(nullptr, L"print", p.c_str(), nullptr, nullptr, SW_HIDE);
                LogShellExecuteFailure(L"Drop:Printer", L"print", p.c_str(), L"", rc);
            }
        }
        TriggerActivityLed(app);
        return;
    }

    std::wstring low = ToLowerW(target.path);
    if (low == L"explorer.exe" || low.rfind(L"explorer.exe ", 0) == 0 ||
        (low.size() >= 13 && low.rfind(L"\\explorer.exe") == low.size() - 13)) {
        for (const auto& p : paths) {
            if (p.empty()) continue;
            DWORD attrs = GetFileAttributesW(p.c_str());
            if (attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY)) {
                std::wstring arg = QuoteWinArg(p);
                HINSTANCE rc = ShellExecuteW(app->hwndMain, L"open", L"explorer.exe",
                                             arg.c_str(), nullptr, SW_SHOWNORMAL);
                LogShellExecuteFailure(L"Drop:ExplorerDir", L"open", L"explorer.exe", arg.c_str(), rc);
            } else {
                std::wstring arg = L"/select," + QuoteWinArg(p);
                HINSTANCE rc = ShellExecuteW(app->hwndMain, L"open", L"explorer.exe",
                                             arg.c_str(), nullptr, SW_SHOWNORMAL);
                LogShellExecuteFailure(L"Drop:ExplorerFile", L"open", L"explorer.exe", arg.c_str(), rc);
            }
        }
        TriggerActivityLed(app);
        return;
    }

    if (low == L"mailto:" || low.rfind(L"mailto:", 0) == 0) {
        HINSTANCE rc = ShellExecuteW(nullptr, L"open", L"mailto:", nullptr, nullptr, SW_SHOWNORMAL);
        LogShellExecuteFailure(L"Drop:Mailto", L"open", L"mailto:", L"", rc);
        TriggerActivityLed(app);
        return;
    }

    if (low.rfind(L"https://", 0) == 0 || low.rfind(L"http://", 0) == 0) {
        for (const auto& p : paths) {
            if (!p.empty()) {
                HINSTANCE rc = ShellExecuteW(app->hwndMain, L"open", p.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
                LogShellExecuteFailure(L"Drop:Browser", L"open", p.c_str(), L"", rc);
            }
        }
        TriggerActivityLed(app);
        return;
    }

    std::wstring distro, linuxPath;
    if (ParseWslUncPath(target.path, distro, linuxPath)) {
        LaunchTarget(app, target);
        return;
    }

    std::wstring appWorkDir;
    size_t slash = target.path.find_last_of(L"\\/");
    if (slash != std::wstring::npos && (low.size() < 4 || low.rfind(L".lnk") != low.size() - 4)) {
        appWorkDir = target.path.substr(0, slash);
    }
    const wchar_t* verb = (low.size() >= 4 && low.rfind(L".lnk") == low.size() - 4) ? nullptr : L"open";

    for (const auto& p : paths) {
        if (p.empty()) continue;
        std::wstring fileWorkDir = appWorkDir;
        size_t pSlash = p.find_last_of(L"\\/");
        if (pSlash != std::wstring::npos) {
            fileWorkDir = p.substr(0, pSlash);
        }
        std::wstring qArg = QuoteWinArg(p);
        HINSTANCE rc = ShellExecuteW(app->hwndMain, verb, target.path.c_str(), qArg.c_str(),
                                     fileWorkDir.empty() ? nullptr : fileWorkDir.c_str(), SW_SHOWNORMAL);
        LogShellExecuteFailure(L"Drop:SlotApp", verb, target.path.c_str(), qArg.c_str(), rc);
    }
    TriggerActivityLed(app);
}

static void HandleDroppedPaths(AppState* app, const std::vector<std::wstring>& paths, POINT dropPt, HWND sourceSubHwnd) {
    if (!app || paths.empty()) return;

    // Dropping onto an open subpanel adds items ONLY inside its "Install Icon" box
    if (sourceSubHwnd != nullptr) {
        int targetSide = -1;
        int targetSlot = -1;
        if (FindSlotBySubHwnd(app, sourceSubHwnd, &targetSide, &targetSlot) && targetSide >= 0 && targetSlot >= 0) {
            RECT rc{};
            GetClientRect(sourceSubHwnd, &rc);
            RECT instRc = GetSubpanelInstallRect(rc.right - rc.left);
            if (!PtInRect(&instRc, dropPt)) {
                return;
            }
            for (const auto& p : paths) {
                if (!p.empty()) {
                    AddProgramToSlot(app, targetSide, targetSlot, p, true, false);
                }
            }
            TriggerActivityLed(app);
        }
        return;
    }

    // Check Switch Position 3: execute action if occupied, populate only if empty
    if (PtInRect(&app->switchBlankRect, dropPt)) {
        if (!app->switchPos3.path.empty()) {
            ExecuteSlotDropAction(app, app->switchPos3, paths);
            return;
        }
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
    }

    // Check Workspace Switcher buttons: switch workspace and launch dropped app there
    for (size_t i = 0; i < app->wsRects.size(); ++i) {
        if (PtInRect(&app->wsRects[i], dropPt)) {
            int targetWs = static_cast<int>(i);
            SwitchWorkspace(app, targetWs);
            app->pendingWsLaunchPaths = paths;
            SetTimer(app->hwndMain, TIMER_WS_LAUNCH, 80, nullptr);
            return;
        }
    }

    // CDE rule 2: Check main panel slots & subpanel arrow tabs.
    // Dropping onto an occupied main slot NEVER replaces its icon; it executes the slot drop action.
    for (int side = 0; side < 2; ++side) {
        auto& vec = (side == 0) ? app->leftSlots : app->rightSlots;
        for (size_t i = 0; i < vec.size(); ++i) {
            if (vec[i].hasSubpanel && PtInRect(&vec[i].arrowRect, dropPt)) {
                for (const auto& p : paths) {
                    if (!p.empty()) {
                        AddProgramToSlot(app, side, static_cast<int>(i), p, true, false);
                    }
                }
                OpenOrUpdateSubpanel(app, side, static_cast<int>(i));
                TriggerActivityLed(app);
                return;
            }
            if (PtInRect(&vec[i].iconRect, dropPt)) {
                if (!vec[i].primary.path.empty()) {
                    ExecuteSlotDropAction(app, vec[i].primary, paths);
                } else {
                    for (size_t k = 0; k < paths.size(); ++k) {
                        if (paths[k].empty()) continue;
                        bool putInSub = (k > 0);
                        AddProgramToSlot(app, side, static_cast<int>(i), paths[k], putInSub, false);
                    }
                    TriggerActivityLed(app);
                }
                return;
            }
        }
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
    DndLog(L"HandleDropFiles subHwnd=%p count=%u first=%s",
           static_cast<const void*>(sourceSubHwnd),
           static_cast<unsigned>(paths.size()),
           paths.empty() ? L"(none)" : paths[0].c_str());
    HandleDroppedPaths(app, paths, dropPt, sourceSubHwnd);
}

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

static void EnablePanelDropTarget(HWND hwnd) {
    if (!hwnd) return;
    AllowDropMessagesThroughUipi(hwnd);
    DragAcceptFiles(hwnd, TRUE);
    DndLog(L"EnablePanelDropTarget DragAcceptFiles(TRUE) hwnd=%p", static_cast<const void*>(hwnd));
}

static void DisablePanelDropTarget(HWND hwnd) {
    if (hwnd && IsWindow(hwnd)) {
        DragAcceptFiles(hwnd, FALSE);
    }
}

static std::wstring GetTooltipTextForTarget(AppState* app, const HitTarget& ht) {
    if (!app) return L"";
    switch (ht.zone) {
        case HitZone::SlotIcon: {
            MainSlot* slot = GetSlotPtr(app, ht.side, ht.index);
            if (!slot || slot->primary.path.empty()) return L"";
            std::wstring lbl = !slot->primary.label.empty() ? slot->primary.label : DeriveLabelForItem(slot->primary.path);
            if (IsTrashPath(slot->primary.path)) {
                lbl += app->recycleBinFull ? L" (Full)" : L" (Empty)";
            }
            return lbl;
        }
        case HitZone::SlotArrow: {
            MainSlot* slot = GetSlotPtr(app, ht.side, ht.index);
            if (!slot || !slot->hasSubpanel) return L"";
            return slot->primary.label.empty() ? L"Subpanel" : (slot->primary.label + L" Subpanel");
        }
        case HitZone::WsBtn:
            if (ht.index >= 0 && ht.index < static_cast<int>(app->wsNames.size())) {
                return FormatWorkspaceButtonName(app->wsNames[static_cast<size_t>(ht.index)], ht.index);
            }
            return L"";
        case HitZone::SwitchBlank: {
            if (app->switchPos3.path.empty()) return L"";
            std::wstring lbl = !app->switchPos3.label.empty() ? app->switchPos3.label : DeriveLabelForItem(app->switchPos3.path);
            if (IsTrashPath(app->switchPos3.path)) {
                lbl += app->recycleBinFull ? L" (Full)" : L" (Empty)";
            }
            return lbl;
        }
        case HitZone::WinMenuBtn:   return L"Panel Menu";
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

    for (size_t i = 0; i < app->wsRects.size(); ++i) {
        if (PtInRect(&app->wsRects[i], pt)) {
            return { HitZone::WsBtn, 0, static_cast<int>(i) };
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
    HINSTANCE rc = ShellExecuteW(nullptr, L"open", L"shutdown.exe", L"/i", nullptr, SW_SHOW);
    LogShellExecuteFailure(L"TriggerShutdownDialog", L"open", L"shutdown.exe", L"/i", rc);
}

static void ShowMainContextMenu(AppState* app, POINT screenPt) {
    HMENU hMenu = CreatePopupMenu();

    if (app->hBB && IsWindow(app->hBB)) {
        DWORD_PTR stickyRes = 0;
        bool isSticky = (SendMessageTimeoutW(
            app->hBB, BB_WORKSPACE, BBWS_ISSTICKY,
            reinterpret_cast<LPARAM>(app->hwndMain),
            SMTO_ABORTIFHUNG | SMTO_NORMAL, 200, &stickyRes) != 0) && (stickyRes != 0);
        AppendMenuW(hMenu, MF_STRING | (isSticky ? MF_CHECKED : 0),
                    IDM_TOGGLE_BB_STICKY, L"Show on All Workspaces (bbLean Sticky)");
        AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);
    }

    const wchar_t* themeLabel = app->theme.usingBBLean
        ? L"Reload bbLean Style"
        : L"Reload Windows Theme";
    AppendMenuW(hMenu, MF_STRING, IDM_RELOAD_THEME, themeLabel);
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

    AppendMenuW(hMenu, MF_STRING, IDM_MINIMIZE_PANEL, L"Minimize");
    AppendMenuW(hMenu, MF_STRING, IDM_EXIT_PANEL, L"Exit bbFrontPanel");

    SetForegroundWindow(app->hwndMain);
    TrackPopupMenu(hMenu, TPM_LEFTALIGN | TPM_LEFTBUTTON | TPM_RIGHTBUTTON,
                   screenPt.x, screenPt.y, 0, app->hwndMain, nullptr);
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
    if (IsTrashPath(slot->primary.path)) {
        RefreshRecycleBinState(app, false);
        AppendMenuW(hMenu, MF_STRING | (app->recycleBinFull ? 0 : MF_GRAYED),
                    IDM_EMPTY_TRASH, L"Empty Recycle Bin");
    } else {
        AppendMenuW(hMenu, MF_STRING, IDM_SLOT_SET_TRASH, L"Set as Recycle Bin (Trash)");
    }
    AppendMenuW(hMenu, MF_STRING | (slot->primary.path.empty() ? MF_GRAYED : 0),
                IDM_SLOT_RENAME, L"Rename...");
    AppendMenuW(hMenu, MF_STRING | (slot->primary.path.empty() ? MF_GRAYED : 0),
                IDM_SLOT_CLEAR_ICON, L"Clear Icon");

    SetForegroundWindow(app->hwndMain);
    TrackPopupMenu(hMenu, TPM_RIGHTBUTTON, screenPt.x, screenPt.y, 0, app->hwndMain, nullptr);
    DestroyMenu(hMenu);
}

static void ShowWorkspaceContextMenu(AppState* app, int wsIdx, POINT screenPt) {
    if (wsIdx < 0 || wsIdx >= static_cast<int>(app->wsNames.size())) return;
    app->ctxWsIndex = wsIdx;

    HMENU hMenu = CreatePopupMenu();
    std::wstring hdr = L"Workspace " + FormatWorkspaceButtonName(app->wsNames[static_cast<size_t>(wsIdx)], wsIdx);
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
    if (IsTrashPath(app->switchPos3.path)) {
        RefreshRecycleBinState(app, false);
        AppendMenuW(hMenu, MF_STRING | (app->recycleBinFull ? 0 : MF_GRAYED),
                    IDM_EMPTY_TRASH, L"Empty Recycle Bin");
    }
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
        if (app->hwndMain) {
            if (IsIconic(app->hwndMain)) ShowWindow(app->hwndMain, SW_RESTORE);
            RelayoutAndResizePanel(app);
        }
        SyncBBLeanConnection(app);
        RefreshTheme(app);
        SaveConfig(app);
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

    app->customWsNames = { L"One", L"Two", L"Three", L"Four" };
    app->wsNames = app->customWsNames;
    app->activeWorkspace = 0;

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
        case WM_NCHITTEST: {
            POINT pt{ static_cast<short>(LOWORD(lParam)), static_cast<short>(HIWORD(lParam)) };
            ScreenToClient(hwnd, &pt);
            RECT rc{};
            GetClientRect(hwnd, &rc);
            RECT titleBar = GetSubpanelTitleRect(rc.right - rc.left);
            RECT closeBtn = GetSubpanelCloseRect();
            if (PtInRect(&titleBar, pt) && !PtInRect(&closeBtn, pt)) {
                return HTCAPTION;
            }
            return HTCLIENT;
        }
        case WM_NCLBUTTONDBLCLK:
            if (wParam == HTCAPTION) return 0;
            break;
        case WM_NCRBUTTONUP: {
            if (wParam == HTCAPTION) {
                int side = -1, slotIdx = -1;
                MainSlot* slotPtr = FindSlotBySubHwnd(app, hwnd, &side, &slotIdx);
                if (!slotPtr) return 0;
                app->subContextSide = side;
                app->subContextSlot = slotIdx;
                app->subContextItem = -1;
                POINT spt{ static_cast<short>(LOWORD(lParam)), static_cast<short>(HIWORD(lParam)) };
                HMENU hMenu = CreatePopupMenu();
                AppendMenuW(hMenu, MF_STRING, IDM_SUB_CLOSE, L"Close");
                SetForegroundWindow(hwnd);
                TrackPopupMenu(hMenu, TPM_RIGHTBUTTON, spt.x, spt.y, 0, hwnd, nullptr);
                DestroyMenu(hMenu);
                return 0;
            }
            break;
        }
        case WM_EXITSIZEMOVE: {
            MainSlot* slotPtr = FindSlotBySubHwnd(app, hwnd);
            if (slotPtr) {
                RECT wr{};
                if (GetWindowRect(hwnd, &wr)) {
                    if (std::abs(wr.left - slotPtr->subAnchorPos.x) > 3 ||
                        std::abs(wr.top - slotPtr->subAnchorPos.y) > 3) {
                        slotPtr->subDetached = true;
                        slotPtr->subDetachedPos = { wr.left, wr.top };
                    } else {
                        slotPtr->subDetached = false;
                        slotPtr->subDetachedPos = { 0, 0 };
                    }
                }
            }
            return 0;
        }
        case WM_DROPFILES:
            DndLog(L"SubpanelWndProc WM_DROPFILES hwnd=%p", static_cast<const void*>(hwnd));
            HandleDropFiles(app, reinterpret_cast<HDROP>(wParam), hwnd);
            return 0;
        case WM_MOUSEMOVE: {
            POINT pt{ static_cast<short>(LOWORD(lParam)), static_cast<short>(HIWORD(lParam)) };
            int nextHover = -2;
            RECT rc{};
            GetClientRect(hwnd, &rc);
            int w = rc.right - rc.left;
            RECT closeBtn = GetSubpanelCloseRect();
            RECT instRc = GetSubpanelInstallRect(w);

            MainSlot* slotPtr = FindSlotBySubHwnd(app, hwnd);
            if (PtInRect(&closeBtn, pt)) {
                nextHover = -3;
            } else if (PtInRect(&instRc, pt)) {
                nextHover = -1;
            } else if (slotPtr) {
                int y = GetSubpanelItemsTop();
                int cnt = static_cast<int>(slotPtr->subItems.size());
                for (int i = 0; i < cnt; ++i) {
                    RECT ir = { 5, y, w - 5, y + SUBPANEL_ITEM_H };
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
            int w = rc.right - rc.left;
            RECT closeBtn = GetSubpanelCloseRect();
            if (PtInRect(&closeBtn, pt)) {
                CloseSlotSubpanel(app, slotPtr);
                return 0;
            }
            RECT instRc = GetSubpanelInstallRect(w);
            if (PtInRect(&instRc, pt)) {
                std::wstring chosen;
                if (BrowseForProgram(hwnd, chosen)) {
                    AddProgramToSlot(app, side, slotIdx, chosen, true, false);
                }
                return 0;
            }
            int y = GetSubpanelItemsTop();
            auto& items = slotPtr->subItems;
            for (size_t i = 0; i < items.size(); ++i) {
                RECT ir = { 5, y, w - 5, y + SUBPANEL_ITEM_H };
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
            int w = rc.right - rc.left;
            RECT titleBar = GetSubpanelTitleRect(w);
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
            int y = GetSubpanelItemsTop();
            auto& items = slotPtr->subItems;
            for (size_t i = 0; i < items.size(); ++i) {
                RECT ir = { 5, y, w - 5, y + SUBPANEL_ITEM_H };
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
        if (wParam == BBWS_SWITCHTODESK && lParam >= 0 && lParam < static_cast<LPARAM>(app->wsNames.size())) {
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
                ShowMainContextMenu(app, spt);
            } else if (clicked.zone == HitZone::MinimizeBtn) {
                CloseAllSubpanels(app);
                ShowWindow(app->hwndCal, SW_HIDE);
                ShowWindow(hwnd, SW_MINIMIZE);
            } else if (clicked.zone == HitZone::ClockWidget) {
                TriggerActivityLed(app);
                HINSTANCE rc = ShellExecuteW(hwnd, L"open", L"control.exe", L"timedate.cpl", nullptr, SW_SHOWNORMAL);
                LogShellExecuteFailure(L"ClockWidget:TimeDate", L"open", L"control.exe", L"timedate.cpl", rc);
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
                case IDM_TOGGLE_BB_STICKY:
                    if (app->hBB && IsWindow(app->hBB)) {
                        PostMessageW(app->hBB, BB_WORKSPACE, BBWS_TOGGLESTICKY, reinterpret_cast<LPARAM>(hwnd));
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
                case IDM_SLOT_SET_TRASH: {
                    AddProgramToSlot(app, app->ctxSlotSide, app->ctxSlotIndex,
                                     L"explorer.exe shell:RecycleBinFolder", false, false);
                    RefreshRecycleBinState(app, true);
                    break;
                }
                case IDM_EMPTY_TRASH: {
                    HRESULT hr = SHEmptyRecycleBinW(hwnd, nullptr, 0);
                    if (FAILED(hr)) {
                        DndLog(L"SHEmptyRecycleBinW failed hr=0x%08X err=%u",
                               static_cast<unsigned>(hr), static_cast<unsigned>(GetLastError()));
                    }
                    TriggerActivityLed(app);
                    RefreshRecycleBinState(app, true);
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
                    if (app->ctxWsIndex >= 0 && app->ctxWsIndex < static_cast<int>(app->wsNames.size())) {
                        std::wstring name = app->wsNames[static_cast<size_t>(app->ctxWsIndex)];
                        if (PromptRenameDialog(app, L"Rename Workspace", name)) {
                            app->wsNames[static_cast<size_t>(app->ctxWsIndex)] = name;
                            if (app->hBB && IsWindow(app->hBB)) {
                                WriteBBLeanWorkspaceNamesToRc(app);
                            } else {
                                if (app->ctxWsIndex >= static_cast<int>(app->customWsNames.size())) {
                                    int oldSz = static_cast<int>(app->customWsNames.size());
                                    app->customWsNames.resize(static_cast<size_t>(app->ctxWsIndex + 1));
                                    for (int i = oldSz; i < app->ctxWsIndex; ++i) {
                                        app->customWsNames[static_cast<size_t>(i)] = FormatWorkspaceButtonName(L"", i);
                                    }
                                }
                                app->customWsNames[static_cast<size_t>(app->ctxWsIndex)] = name;
                            }
                            RelayoutAndResizePanel(app);
                            SaveConfig(app);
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
            } else if (wParam == TIMER_RECYCLE_BIN) {
                RefreshRecycleBinState(app, false);
            } else if (wParam == TIMER_WS_LAUNCH) {
                KillTimer(hwnd, TIMER_WS_LAUNCH);
                std::vector<std::wstring> toLaunch = std::move(app->pendingWsLaunchPaths);
                app->pendingWsLaunchPaths.clear();
                for (const auto& p : toLaunch) {
                    if (p.empty()) continue;
                    LaunchItem item{};
                    item.path = p;
                    item.label = DeriveLabelForItem(p);
                    LaunchTarget(app, item);
                }
            }
            return 0;

        case WM_COPYDATA: {
            const auto* cds = reinterpret_cast<const COPYDATASTRUCT*>(lParam);
            if (cds && (cds->dwData == BB_BROADCAST || cds->dwData == 0) && cds->lpData && cds->cbData > 0) {
                std::string msgStr(static_cast<const char*>(cds->lpData), cds->cbData);
                std::string low = ToLowerA(msgStr);
                int wsCount = static_cast<int>(app->wsNames.size());
                for (int i = 0; i < wsCount; ++i) {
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
            KillTimer(hwnd, TIMER_RECYCLE_BIN);
            KillTimer(hwnd, TIMER_WS_LAUNCH);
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
    bool cliDebug = (cmd.find("--debug") != std::string::npos || cmd.find("/debug") != std::string::npos);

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
    if (app.iniPath.size() >= 4 && _wcsicmp(app.iniPath.c_str() + app.iniPath.size() - 4, L".ini") == 0) {
        app.savedIniPath = app.iniPath.substr(0, app.iniPath.size() - 4) + L".saved.ini";
    } else {
        app.savedIniPath = app.iniPath + L".saved.ini";
    }

    if (cliReset) {
        DeleteFileW(app.iniPath.c_str());
    }
    bool iniDebugLog = (GetPrivateProfileIntW(L"Window", L"DebugLog", 0, app.iniPath.c_str()) != 0);
    InitDndLogPath(app.iniPath, cliDebug || iniDebugLog);
    DndLog(L"Startup exe=%s cliDebug=%d iniDebug=%d OleInitialize hr=0x%08X icc=%d",
           modPath, cliDebug ? 1 : 0, iniDebugLog ? 1 : 0,
           static_cast<unsigned>(comGdiGuard.oleHr), iccOk ? 1 : 0);

    LoadConfig(&app);
    ComputeLayout(&app);

    HICON hAppIconBig = static_cast<HICON>(LoadImageW(
        hInst, MAKEINTRESOURCEW(101), IMAGE_ICON,
        GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), LR_DEFAULTCOLOR));
    HICON hAppIconSm = static_cast<HICON>(LoadImageW(
        hInst, MAKEINTRESOURCEW(101), IMAGE_ICON,
        GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_DEFAULTCOLOR));

    WNDCLASSEXW wcMain{};
    wcMain.cbSize = sizeof(wcMain);
    wcMain.lpfnWndProc = MainWndProc;
    wcMain.hInstance = hInst;
    wcMain.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wcMain.hIcon = hAppIconBig ? hAppIconBig : LoadIconW(nullptr, IDI_APPLICATION);
    wcMain.hIconSm = hAppIconSm ? hAppIconSm : wcMain.hIcon;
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

    app.theme = BuildWindowsTheme();
    RebuildFonts(&app);

    // Borderless normal window with WS_EX_APPWINDOW so bbLeanBar displays "bbFrontPanel" cleanly
    HWND hwndMain = CreateWindowExW(
        WS_EX_APPWINDOW | WS_EX_ACCEPTFILES,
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

    EnablePanelDropTarget(hwndMain);

    SyncBBLeanConnection(&app);
    RefreshTheme(&app);
    RefreshRecycleBinState(&app, false);

    SetTimer(hwndMain, TIMER_CLOCK, 1000, nullptr);
    SetTimer(hwndMain, TIMER_BB_CHECK, 1500, nullptr);
    SetTimer(hwndMain, TIMER_RECYCLE_BIN, 3000, nullptr);

    ShowWindow(hwndMain, nCmdShow);
    UpdateWindow(hwndMain);

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return static_cast<int>(msg.wParam);
}
