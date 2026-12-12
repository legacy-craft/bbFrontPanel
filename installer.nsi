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
  StrCpy $1 0
  ${DoWhile} $1 < 12
    FindWindow $0 "bbFrontPanelClass" ""
    ${If} $0 == 0
      ${ExitDo}
    ${EndIf}
    SendMessage $0 ${WM_CLOSE_MSG} 0 0
    Sleep 250
    IntOp $1 $1 + 1
  ${Loop}
FunctionEnd

Function un.CloseRunningApp
  StrCpy $1 0
  ${DoWhile} $1 < 12
    FindWindow $0 "bbFrontPanelClass" ""
    ${If} $0 == 0
      ${ExitDo}
    ${EndIf}
    SendMessage $0 ${WM_CLOSE_MSG} 0 0
    Sleep 250
    IntOp $1 $1 + 1
  ${Loop}
FunctionEnd

Function .onInit
  ReadRegStr $R0 HKCU "${UNINST_KEY}" "DisplayVersion"
  ReadRegStr $R1 HKCU "${UNINST_KEY}" "UninstallString"
  ReadRegStr $R2 HKCU "${UNINST_KEY}" "InstallLocation"

  ${If} $R2 == ""
    ReadRegStr $R2 HKCU "Software\${APP_NAME}" "InstallDir"
  ${EndIf}
  ${If} $R2 == ""
    ${If} ${FileExists} "$INSTDIR\bbFrontPanel.exe"
      StrCpy $R2 "$INSTDIR"
    ${EndIf}
  ${EndIf}

  ${If} $R1 != ""
  ${OrIf} ${FileExists} "$R2\bbFrontPanel.exe"
  ${OrIf} ${FileExists} "$R2\uninstall.exe"
    ${If} $R0 == ""
      StrCpy $R0 "previous version"
    ${EndIf}
    ${If} $R2 == ""
      StrCpy $R2 "$INSTDIR"
    ${EndIf}

    MessageBox MB_YESNOCANCEL|MB_ICONINFORMATION \
      "${APP_NAME} ($R0) is already installed in:$\n$R2$\n$\nDo you want to uninstall the previous version before installing ${APP_NAME} (${APP_VER_STR})?$\n(Your saved configuration files will be preserved.)" \
      IDYES do_uninst IDCANCEL abort_inst
    Goto done_init

    do_uninst:
      Call CloseRunningApp
      ${If} ${FileExists} "$R2\uninstall.exe"
        ExecWait '"$R2\uninstall.exe" /S _?=$R2'
        Delete "$R2\uninstall.exe"
        RMDir "$R2"
      ${ElseIf} $R1 != ""
        ExecWait '$R1 /S _?=$R2'
      ${EndIf}
      Goto done_init

    abort_inst:
      Abort
  ${EndIf}

  done_init:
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

  ; Preserve user configuration files (bbFrontPanel.ini, bbFrontPanel.saved.ini)
  Delete "$INSTDIR\bbFrontPanel.exe"
  Delete "$INSTDIR\LICENSE"
  Delete "$INSTDIR\README.md"
  Delete "$INSTDIR\uninstall.exe"
  RMDir "$INSTDIR"

  DeleteRegKey HKCU "${UNINST_KEY}"
  DeleteRegKey HKCU "Software\${APP_NAME}"
SectionEnd
