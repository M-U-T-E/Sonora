; Sonora Windows Installer (NSIS 3.x, Modern UI 2, per-user install)
; Usage:
;   makensis /DAPP_VERSION=1.0.0 /DVI_VERSION=1.0.0.0 /DDIST_DIR=..\..\dist\Sonora-v1.0.0-windows-x64 /DOUT_FILE=..\..\dist\Sonora-v1.0.0-windows-x64-setup.exe sonora.nsi

Unicode true
ManifestDPIAware true
SetCompressor /SOLID lzma

!ifndef APP_NAME
  !define APP_NAME "Sonora"
!endif
!ifndef APP_PUBLISHER
  !define APP_PUBLISHER "M-U-T-E"
!endif
!ifndef APP_URL
  !define APP_URL "https://github.com/M-U-T-E/Sonora"
!endif
!ifndef APP_EXE
  !define APP_EXE "SonoraApp.exe"
!endif
!ifndef APP_VERSION
  !define APP_VERSION "1.0.0"
!endif
!ifndef VI_VERSION
  !define VI_VERSION "1.0.0.0"
!endif
!ifndef DIST_DIR
  !error "DIST_DIR must be defined (path to staged Sonora bundle)"
!endif
!ifndef OUT_FILE
  !define OUT_FILE "Sonora-v${APP_VERSION}-windows-x64-setup.exe"
!endif
!ifndef ICON_FILE
  !define ICON_FILE "..\..\assets\sonora.ico"
!endif
!ifndef LICENSE_FILE
  !define LICENSE_FILE "..\..\LICENSE"
!endif

!define REG_APP_KEY "Software\SonoraAudio\Sonora"
!define REG_UNINSTALL_KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\Sonora"
!define MUTEX_NAME "Local\SonoraAudio.SingleInstance.Mutex"

Name "${APP_NAME} ${APP_VERSION}"
OutFile "${OUT_FILE}"
InstallDir "$LOCALAPPDATA\Programs\${APP_NAME}"
InstallDirRegKey HKCU "${REG_APP_KEY}" "InstallDir"
RequestExecutionLevel user
BrandingText "${APP_NAME} - Local Music Player"

; Installer metadata shown in Windows Explorer Properties.
VIProductVersion "${VI_VERSION}"
VIAddVersionKey "ProductName" "${APP_NAME}"
VIAddVersionKey "CompanyName" "${APP_PUBLISHER}"
VIAddVersionKey "FileDescription" "${APP_NAME} Music Player Installer"
VIAddVersionKey "FileVersion" "${VI_VERSION}"
VIAddVersionKey "ProductVersion" "${APP_VERSION}"
VIAddVersionKey "LegalCopyright" "Copyright (c) 2026 ${APP_PUBLISHER}"
VIAddVersionKey "OriginalFilename" "Sonora-v${APP_VERSION}-windows-x64-setup.exe"

!include "MUI2.nsh"
!include "FileFunc.nsh"

!define MUI_ICON "${ICON_FILE}"
!define MUI_UNICON "${ICON_FILE}"
!define MUI_ABORTWARNING
!define MUI_COMPONENTSPAGE_SMALLDESC

!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_LICENSE "${LICENSE_FILE}"
!insertmacro MUI_PAGE_COMPONENTS
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES

!define MUI_FINISHPAGE_RUN "$INSTDIR\${APP_EXE}"
!define MUI_FINISHPAGE_RUN_TEXT "Launch ${APP_NAME}"
!insertmacro MUI_PAGE_FINISH

!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES

!insertmacro MUI_LANGUAGE "English"

; Guard against replacing or deleting files while Sonora holds its single-instance mutex.
!macro CHECK_APP_NOT_RUNNING ACTION_TEXT UID
  check_running_loop_${UID}:
    System::Call 'kernel32::OpenMutexW(i 0x00100000, i 0, w "${MUTEX_NAME}") p .r0'
    StrCmp $0 "0" not_running_${UID}
    System::Call 'kernel32::CloseHandle(p r0)'
    IfSilent abort_running_${UID}
    MessageBox MB_RETRYCANCEL|MB_ICONEXCLAMATION "${APP_NAME} is currently running.$\n$\nPlease close ${APP_NAME} (including from the system tray) and click Retry to ${ACTION_TEXT}." IDRETRY check_running_loop_${UID}
  abort_running_${UID}:
    Abort
  not_running_${UID}:
!macroend

Function .onInit
  !insertmacro CHECK_APP_NOT_RUNNING "continue installation" "inst"
FunctionEnd

Function un.onInit
  !insertmacro CHECK_APP_NOT_RUNNING "continue uninstalling" "uninst"
FunctionEnd

Section "${APP_NAME} (required)" SecCore
  SectionIn RO

  SetOutPath "$INSTDIR"
  File /r "${DIST_DIR}\*.*"

  WriteUninstaller "$INSTDIR\Uninstall.exe"

  ; Start Menu shortcuts
  CreateDirectory "$SMPROGRAMS\${APP_NAME}"
  CreateShortcut "$SMPROGRAMS\${APP_NAME}\${APP_NAME}.lnk" "$INSTDIR\${APP_EXE}" "" "$INSTDIR\${APP_EXE}" 0
  CreateShortcut "$SMPROGRAMS\${APP_NAME}\Uninstall ${APP_NAME}.lnk" "$INSTDIR\Uninstall.exe"

  ; Registry entries for upgrades and Windows Settings > Apps
  WriteRegStr HKCU "${REG_APP_KEY}" "InstallDir" "$INSTDIR"

  WriteRegStr HKCU "${REG_UNINSTALL_KEY}" "DisplayName" "${APP_NAME}"
  WriteRegStr HKCU "${REG_UNINSTALL_KEY}" "DisplayVersion" "${APP_VERSION}"
  WriteRegStr HKCU "${REG_UNINSTALL_KEY}" "Publisher" "${APP_PUBLISHER}"
  WriteRegStr HKCU "${REG_UNINSTALL_KEY}" "URLInfoAbout" "${APP_URL}"
  WriteRegStr HKCU "${REG_UNINSTALL_KEY}" "HelpLink" "${APP_URL}"
  WriteRegStr HKCU "${REG_UNINSTALL_KEY}" "DisplayIcon" "$INSTDIR\${APP_EXE}"
  WriteRegStr HKCU "${REG_UNINSTALL_KEY}" "InstallLocation" "$INSTDIR"
  WriteRegStr HKCU "${REG_UNINSTALL_KEY}" "UninstallString" '"$INSTDIR\Uninstall.exe"'
  WriteRegStr HKCU "${REG_UNINSTALL_KEY}" "QuietUninstallString" '"$INSTDIR\Uninstall.exe" /S'
  WriteRegDWORD HKCU "${REG_UNINSTALL_KEY}" "NoModify" 1
  WriteRegDWORD HKCU "${REG_UNINSTALL_KEY}" "NoRepair" 1

  ${GetSize} "$INSTDIR" "/S=0K" $0 $1 $2
  IntFmt $0 "0x%08X" $0
  WriteRegDWORD HKCU "${REG_UNINSTALL_KEY}" "EstimatedSize" "$0"
SectionEnd

Section "Desktop Shortcut" SecDesktop
  CreateShortcut "$DESKTOP\${APP_NAME}.lnk" "$INSTDIR\${APP_EXE}" "" "$INSTDIR\${APP_EXE}" 0
SectionEnd

LangString DESC_SecCore ${LANG_ENGLISH} "Install ${APP_NAME}, the FFmpeg helper, runtime libraries, and Start Menu shortcuts."
LangString DESC_SecDesktop ${LANG_ENGLISH} "Place a shortcut to ${APP_NAME} on your Desktop."

!insertmacro MUI_FUNCTION_DESCRIPTION_BEGIN
  !insertmacro MUI_DESCRIPTION_TEXT ${SecCore} $(DESC_SecCore)
  !insertmacro MUI_DESCRIPTION_TEXT ${SecDesktop} $(DESC_SecDesktop)
!insertmacro MUI_FUNCTION_DESCRIPTION_END

Section "Uninstall"
  ; Remove shortcuts
  Delete "$DESKTOP\${APP_NAME}.lnk"
  RMDir /r "$SMPROGRAMS\${APP_NAME}"

  ; Remove installed application folder only if it looks like our installation
  StrCmp $INSTDIR "" skip_files
  IfFileExists "$INSTDIR\${APP_EXE}" 0 skip_files
  RMDir /r "$INSTDIR"
  skip_files:

  ; Clean registry entries (leave user library/settings in AppData intact)
  DeleteRegKey HKCU "${REG_UNINSTALL_KEY}"
  DeleteRegKey HKCU "${REG_APP_KEY}"
  DeleteRegKey /ifempty HKCU "Software\SonoraAudio"
SectionEnd
