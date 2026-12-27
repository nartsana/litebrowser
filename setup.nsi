Unicode true
SetCompressor lzma
Name "LiteBrowser"
Caption "Лёгкий браузер"
OutFile "LiteBrowser-Setup.exe"
Icon "app.ico"
UninstallIcon "app.ico"
RequestExecutionLevel user
XPStyle on
InstallDir "$LOCALAPPDATA\LiteBrowser"
InstallDirRegKey HKCU "Software\LiteBrowser" "Dir"
!include "MUI2.nsh"
!define MUI_ICON "app.ico"
!define MUI_FINISHPAGE_RUN "$INSTDIR\LiteBrowser.exe"
!define MUI_FINISHPAGE_RUN_TEXT "Запустить браузер"
!define MUI_FINISHPAGE_SHOWREADME ""
!define MUI_FINISHPAGE_SHOWREADME_TEXT "Сделать основным браузером"
!define MUI_FINISHPAGE_SHOWREADME_NOTCHECKED
!define MUI_FINISHPAGE_SHOWREADME_FUNCTION SetDefault
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "Russian"
Function SetDefault
  Exec '"$INSTDIR\LiteBrowser.exe" --set-default'
FunctionEnd
Section
  retry:
  ClearErrors
  IfFileExists "$INSTDIR\LiteBrowser.exe" 0 go
  Delete "$INSTDIR\LiteBrowser.exe"
  IfErrors 0 go
    MessageBox MB_RETRYCANCEL "Закройте Лёгкий браузер и нажмите «Повтор»." /SD IDCANCEL IDRETRY retry
    Abort
  go:
  Delete "$INSTDIR\data\update\ready"
  RMDir /r "$INSTDIR\engine"
  RMDir /r "$INSTDIR\app"
  RMDir /r "$INSTDIR\notes"
  SetOutPath "$INSTDIR"
  InitPluginsDir
  SetOutPath "$PLUGINSDIR"
  File "7za.exe"
  SetCompress off
  File "p.7z"
  SetCompress auto
  SetOutPath "$INSTDIR"
  DetailPrint "Распаковка, это займёт несколько минут..."
  nsExec::ExecToLog '"$PLUGINSDIR\7za.exe" x -y -bd "-o$INSTDIR" "$PLUGINSDIR\p.7z"'
  Pop $0
  StrCmp $0 "0" okx
    MessageBox MB_ICONSTOP "Не удалось распаковать браузер. Проверьте, что на диске свободно 500 МБ, и запустите установку ещё раз." /SD IDOK
    Abort
  okx:
  Delete "$PLUGINSDIR\p.7z"
  WriteUninstaller "$INSTDIR\Uninstall.exe"
  CreateShortCut "$DESKTOP\Лёгкий браузер.lnk" "$INSTDIR\LiteBrowser.exe"
  CreateShortCut "$SMPROGRAMS\Лёгкий браузер.lnk" "$INSTDIR\LiteBrowser.exe"
  CreateShortCut "$SMPROGRAMS\Лёгкий браузер - сделать основным.lnk" "$INSTDIR\LiteBrowser.exe" "--set-default"
  WriteRegStr HKCU "Software\LiteBrowser" "Dir" "$INSTDIR"
  !define U "Software\Microsoft\Windows\CurrentVersion\Uninstall\LiteBrowser"
  WriteRegStr HKCU "${U}" "DisplayName" "Лёгкий браузер"
  WriteRegStr HKCU "${U}" "DisplayIcon" "$INSTDIR\LiteBrowser.exe"
  WriteRegStr HKCU "${U}" "UninstallString" '"$INSTDIR\Uninstall.exe"'
SectionEnd
Section Uninstall
  Delete "$INSTDIR\LiteBrowser.exe"
  RMDir /r "$INSTDIR\engine"
  RMDir /r "$INSTDIR\app"
  RMDir /r "$INSTDIR\notes"
  Delete "$INSTDIR\*.txt"
  Delete "$INSTDIR\browser.ini"
  MessageBox MB_YESNO "Удалить также закладки, пароли, историю и заметки?" /SD IDNO IDNO keep
  RMDir /r "$INSTDIR\data"
  keep:
  Delete "$INSTDIR\Uninstall.exe"
  RMDir "$INSTDIR"
  Delete "$DESKTOP\Лёгкий браузер.lnk"
  Delete "$SMPROGRAMS\Лёгкий браузер.lnk"
  Delete "$SMPROGRAMS\Лёгкий браузер - сделать основным.lnk"
  ; give links back only if they still point here
  !macro GIVEBACK P
    ReadRegStr $0 HKCU "Software\Classes\${P}\shell\open\command" ""
    StrCmp $0 '"$INSTDIR\LiteBrowser.exe" "%1"' 0 +2
      DeleteRegKey HKCU "Software\Classes\${P}"
    ReadRegStr $0 HKCU "Software\Microsoft\Windows\Shell\Associations\UrlAssociations\${P}\UserChoice" "Progid"
    StrCmp $0 "LiteBrowserURL" 0 +2
      DeleteRegKey HKCU "Software\Microsoft\Windows\Shell\Associations\UrlAssociations\${P}\UserChoice"
  !macroend
  !insertmacro GIVEBACK "http"
  !insertmacro GIVEBACK "https"
  ReadRegStr $0 HKCU "Software\Clients\StartMenuInternet" ""
  StrCmp $0 "LiteBrowser" 0 +2
    DeleteRegValue HKCU "Software\Clients\StartMenuInternet" ""
  DeleteRegKey HKCU "Software\Clients\StartMenuInternet\LiteBrowser"
  DeleteRegKey HKCU "Software\Classes\LiteBrowserURL"
  DeleteRegValue HKCU "Software\RegisteredApplications" "LiteBrowser"
  DeleteRegKey HKCU "Software\LiteBrowser"
  DeleteRegKey HKCU "${U}"
SectionEnd
