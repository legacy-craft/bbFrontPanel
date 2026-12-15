# bbFrontPanel

**bbFrontPanel** (`bbFrontPanel.exe`) is a floating desktop launcher bar for **64-bit Windows**, modeled after the **Solaris CDE Front Panel** layout (Oracle *Using the Front Panel* guide). It integrates natively with **bbLean (Blackbox for Windows x64)** and seamlessly adapts to standard Windows when bbLean is not running.

Written in **C++17** using **pure Win32 APIs** (`windows.h`, `shellapi.h`, `psapi.h`, `commdlg.h`) with no external frameworks or runtime dependencies.

---

## Features

- **Native bbLean x64 Integration**
  - Automatically detects `BlackboxClass`, adds `bbFrontPanel.exe` to bbLean's `StickyWindows.ini` (and notifies `@BBCore.Reconfigure`) so the panel stays visible across all virtual workspaces.
  - Keeps the classic CDE 1.0 neutral grey structural chassis (`#aeb2c3`), embossed handles, subpanel tab strip, Lock/EXIT controls, and subpanels while styling the flat icon tray, central workspace buttons, and calendar banner from the active bbLean style (`blackbox.rc` `session.styleFile`)—updating live on style/config changes.
  - Connects the dynamic 2-row Switch workspace grid (`cols = (count + 1) / 2`, adaptive text-measured width) to bbLean virtual workspaces (`BB_DESKTOPINFO`, `BB_WORKSPACE`, `@BBCore.SwitchToWorkspace`) and bidirectionally syncs `workspaceNames` in `blackbox.rc`.
- **Native Windows Fallback**
  - When bbLean is not active, renders the classic CDE 1.0 **grey & azzurro-slate** palette with subtle **Windows DWM accent** blending and system font (live updates on `WM_SYSCOLORCHANGE` / `WM_SETTINGCHANGE`).
  - Syncs with native Windows Virtual Desktops (`Win + Ctrl + Left/Right`) when multiple desktops exist, or falls back cleanly to the 4 classic CDE workspaces (`One`, `Two`, `Three`, `Four`) in pure stand-alone mode with local workspace name persistence in `bbFrontPanel.ini`.
- **Normal Window Behavior & Positioning**
  - Borderless window (`WS_EX_APPWINDOW` + `WS_POPUP | WS_MINIMIZEBOX | WS_SYSMENU`) without `WS_EX_TOOLWINDOW`, appearing cleanly by name (`bbFrontPanel`) in `bbLeanBar` and the Windows taskbar.
  - Supports **Anchor Bottom-Center** (auto-recentering when adding/removing slots or changing display/work-area) as well as **free positioning** via draggable grips (persisted in `bbFrontPanel.ini`).
  - Left handle window menu button (`[-]`), right handle minimize button (`[.]`, `SW_MINIMIZE`), and **Restore Front Panel...** (also accessible via `--restore` / `--reset`).
- **Compact CDE 1.0 / 1.2 Layout & Persistent Subpanels**
  - Crisp **32×32** flat desktop icon slots (`64px` panel height, clean blank empty slots) with analog + digital clock and clickable date widget opening an interactive monthly calendar popup.
  - Variable number of icon slots (defaults to the Solaris CDE 3 left + 5 right layout), dynamically editable via right-click (**Add Icon**, **Delete Icon**, **Move Left/Right**, **Add/Delete Subpanel**).
  - Multiple independent **Subpanels** can remain open simultaneously after launching programs until closed (`▼` toggle tab or `[-]` close button); the top subpanel item automatically mirrors the Front Panel slot icon and supports **Install Icon**, **Promote to Front Panel**, **Rename...**, **Move Up/Down**, and **Delete**.
  - Central **Switch** block with Lock (`LockWorkStation`), horizontal Busy indicator LED bar, optional custom shortcut in Position 3 (Blank by default), dynamic 2-row renamable workspace grid (supporting drag-and-drop to switch and launch), and CDE Exit icon button.
- **Hybrid Windows + WSLg Drag & Drop**
  - Supports dragging and dropping `.exe` binaries, `.lnk` shortcuts (including WSLg Linux Start Menu shortcuts), and files/scripts under `\\wsl.localhost\...` (automatically launched via `wsl.exe`).
  - Extracts real 32×32 and 16×16 program icons and saves all configuration to `bbFrontPanel.ini`.

---

## Downloading & Installing

You do not need a local compiler to use **bbFrontPanel**. Every push to `main`/`master` and every version tag (`v*`) automatically builds a **Windows Setup Installer** (`bbFrontPanel-v...-setup-win64.exe`) and standalone executable via **GitHub Actions**:

1. Open the **Actions** tab in this repository.
2. Select the latest **Build bbFrontPanel (Windows x64)** workflow run.
3. Download the **`bbFrontPanel-v...-setup-win64`** artifact and run the setup installer (or grab the installer / standalone `.exe` from **Releases** for tagged versions).
   *(Note: When installed to a non-writable folder, configuration is automatically stored under `%APPDATA%\bbFrontPanel\bbFrontPanel.ini`.)*

To trigger an automated GitHub Release:
```bash
git tag v1.0.0
git push origin v1.0.0
```

---

## Building from Source

With **MinGW-w64**:
```bash
make
```
Or manually:
```bash
x86_64-w64-mingw32-windres bbFrontPanel.rc -O coff -o bbFrontPanel.res
x86_64-w64-mingw32-g++ -O2 -Wall -Wextra -std=c++17 -DUNICODE -D_UNICODE bbFrontPanel.cpp bbFrontPanel.res -o bbFrontPanel.exe -mwindows -static -static-libgcc -static-libstdc++ -lgdi32 -lshell32 -lpsapi -lcomdlg32 -lgdiplus -lole32 -luuid -lcomctl32
```

With **MSVC x64** (Developer Command Prompt):
```bat
rc bbFrontPanel.rc
cl /O2 /EHsc /std:c++17 /DUNICODE /D_UNICODE bbFrontPanel.cpp bbFrontPanel.res /link /SUBSYSTEM:WINDOWS user32.lib gdi32.lib shell32.lib psapi.lib comdlg32.lib gdiplus.lib ole32.lib uuid.lib comctl32.lib
```

---

## Scope & Maintenance

*bbFrontPanel* is a personal "scratch your own itch" project built primarily for my own daily use on older hardware, and the current release already covers everything I need. I'm sharing it under GPLv3 in the hope that others find it useful too.

You are very welcome to share feedback, report bugs, or fork the repository to adapt it to your own workflow — just keep in mind that future updates and fixes will mainly follow my own day-to-day needs and available time rather than a public feature roadmap.

---

## License

*Built with the assistance of AI.*

This project is licensed under the **GNU General Public License v3.0 (GPLv3)** — see the [LICENSE](LICENSE) file for details.
