; NSIS Modern UI 2 Installer Script for bbFrontPanel (Windows x64)
Unicode True
!include "MUI2.nsh"
!include "LogicLib.nsh"

!ifndef APP_VER_STR
  !define APP_VER_STR "1.1.0.0"
!endif
!ifndef APP_VER_FOUR
  !define APP_VER_FOUR "1.1.0.0"
!endif
!ifndef OUTFILE
  !define OUTFILE "bbFrontPanel-setup-win64.exe"
!endif

!define APP_NAME "bbFrontPanel"
!define UNINST_KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\${APP_NAME}"
!define WM_CLOSE_MSG 0x0010

Name "${APP_NAME} (${APP_VER_STR})"
OutFile "${OUTFILE}"
InstallDir "$LOCALAPPDATA\Programs\${APP_NAME}"
InstallDirRegKey HKCU "Software\${APP_NAME}" "InstallDir"
RequestExecutionLevel user
SetCompressor /SOLID lzma

VIProductVersion "${APP_VER_FOUR}"
VIAddVersionKey "ProductName" "${APP_NAME}"
VIAddVersionKey "FileDescription" "${APP_NAME} Installer - CDE Front Panel for bbLean & Windows"
VIAddVersionKey "FileVersion" "${APP_VER_STR}"
VIAddVersionKey "ProductVersion" "${APP_VER_STR}"
VIAddVersionKey "LegalCopyright" "Copyright (C) 2026 bbFrontPanel Contributors (GPL-3.0-or-later)"

!define MUI_ABORTWARNING
!define MUI_FINISHPAGE_RUN "$INSTDIR\bbFrontPanel.exe"
!define MUI_FINISHPAGE_RUN_TEXT "Launch bbFrontPanel"

!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_LICENSE "LICENSE"
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH

!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES

!insertmacro MUI_LANGUAGE "English"

Function CloseRunningApp
  FindWindow $0 "bbFrontPanelClass" ""
  ${If} $0 != 0
    SendMessage $0 ${WM_CLOSE_MSG} 0 0
    Sleep 500
  ${EndIf}
FunctionEnd

Function un.CloseRunningApp
  FindWindow $0 "bbFrontPanelClass" ""
  ${If} $0 != 0
    SendMessage $0 ${WM_CLOSE_MSG} 0 0
    Sleep 500
  ${EndIf}
FunctionEnd

Section "Install"
  Call CloseRunningApp
  SetOutPath "$INSTDIR"

  File "bbFrontPanel.exe"
  File "LICENSE"
  File "README.md"

  WriteRegStr HKCU "Software\${APP_NAME}" "InstallDir" "$INSTDIR"
  WriteUninstaller "$INSTDIR\uninstall.exe"

  CreateDirectory "$SMPROGRAMS\${APP_NAME}"
  CreateShortcut "$SMPROGRAMS\${APP_NAME}\bbFrontPanel.lnk" "$INSTDIR\bbFrontPanel.exe"
  CreateShortcut "$SMPROGRAMS\${APP_NAME}\Restore Front Panel.lnk" "$INSTDIR\bbFrontPanel.exe" "--restore"
  CreateShortcut "$SMPROGRAMS\${APP_NAME}\Uninstall bbFrontPanel.lnk" "$INSTDIR\uninstall.exe"

  WriteRegStr HKCU "${UNINST_KEY}" "DisplayName" "${APP_NAME}"
  WriteRegStr HKCU "${UNINST_KEY}" "DisplayVersion" "${APP_VER_STR}"
  WriteRegStr HKCU "${UNINST_KEY}" "InstallLocation" "$INSTDIR"
  WriteRegStr HKCU "${UNINST_KEY}" "UninstallString" '"$INSTDIR\uninstall.exe"'
  WriteRegStr HKCU "${UNINST_KEY}" "DisplayIcon" "$INSTDIR\bbFrontPanel.exe"
  WriteRegDWORD HKCU "${UNINST_KEY}" "NoModify" 1
  WriteRegDWORD HKCU "${UNINST_KEY}" "NoRepair" 1
SectionEnd

Section "Uninstall"
  Call un.CloseRunningApp

  Delete "$SMPROGRAMS\${APP_NAME}\bbFrontPanel.lnk"
  Delete "$SMPROGRAMS\${APP_NAME}\Restore Front Panel.lnk"
  Delete "$SMPROGRAMS\${APP_NAME}\Uninstall bbFrontPanel.lnk"
  RMDir "$SMPROGRAMS\${APP_NAME}"

  Delete "$INSTDIR\bbFrontPanel.exe"
  Delete "$INSTDIR\LICENSE"
  Delete "$INSTDIR\README.md"
  Delete "$INSTDIR\uninstall.exe"
  RMDir "$INSTDIR"

  DeleteRegKey HKCU "${UNINST_KEY}"
  DeleteRegKey HKCU "Software\${APP_NAME}"
SectionEnd
