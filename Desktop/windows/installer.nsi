; Per-user install, separate from the upstream 7-Zip file manager.
Target amd64-unicode
RequestExecutionLevel user
ManifestDPIAware true
SetCompressor /SOLID zlib
!include MUI2.nsh
!include LogicLib.nsh
!include WinVer.nsh
!include "${FORMATS}"

!define PRODUCT "7-Zip 桌面版"
!define EXE "7zip-desktop.exe"
!define APPID "SevenZipDesktop"
!define UNINSTALL "Software\Microsoft\Windows\CurrentVersion\Uninstall\${APPID}"
!define CLASSES "Software\Classes"
!define APP "${CLASSES}\Applications\${EXE}"
!define CAPS "Software\${APPID}\Capabilities"
!define FILE_MENU "${CLASSES}\*\shell\${APPID}"
!define DIR_MENU "${CLASSES}\Directory\shell\${APPID}"
!define FILE_TYPES "${CLASSES}\SystemFileAssociations"
!define OPEN_COMMAND '"$INSTDIR\${EXE}" --extract -- "%1"'
Name "${PRODUCT} ${VERSION} r${REVISION}"
OutFile "${OUTPUT}"
InstallDir "$LOCALAPPDATA\Programs\7zip-desktop"
VIProductVersion "${VERSION}.0.${REVISION}"
VIAddVersionKey "ProductName" "${PRODUCT}"
VIAddVersionKey "FileDescription" "${PRODUCT} 安装程序 (x64)"
VIAddVersionKey "FileVersion" "${VERSION}.0.${REVISION}"
VIAddVersionKey "LegalCopyright" "7-Zip Desktop contributors; 7-Zip engine © Igor Pavlov"

Var FinishHint
Var DefaultsPage
!define MUI_ICON "desktop.ico"
!define MUI_UNICON "desktop.ico"
!define MUI_ABORTWARNING
!define MUI_WELCOMEPAGE_TEXT "安装中文桌面界面与 7-Zip 压缩引擎，仅供当前用户使用。可选压缩包图标和右键菜单，不替换已有的默认程序。$\r$\n$\r$\n更新前请先退出正在运行的 7-Zip 桌面版。"
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_COMPONENTS
!insertmacro MUI_PAGE_INSTFILES
!define MUI_FINISHPAGE_RUN "$INSTDIR\${EXE}"
!define MUI_FINISHPAGE_TEXT "$FinishHint"
!define MUI_FINISHPAGE_TEXT_LARGE
!define MUI_FINISHPAGE_LINK "打开 Windows 默认应用设置"
!define MUI_FINISHPAGE_LINK_LOCATION "$DefaultsPage"
!define MUI_PAGE_CUSTOMFUNCTION_SHOW ShowFinish
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "SimpChinese"

Function .onInit
  ${IfNot} ${AtLeastWin10}
    MessageBox MB_ICONSTOP "需要 Windows 10 或更高版本。" /SD IDOK
    Abort
  ${EndIf}
FunctionEnd

; Keep the file type and its icon on our own ProgID. Never edit UserChoice or
; another application's ProgID, even for ZIP files handled by Explorer.
!macro RegisterType EXT LABEL
  WriteRegStr HKCU "${CLASSES}\${APPID}.${EXT}" "" "${LABEL} 压缩包"
  WriteRegStr HKCU "${CLASSES}\${APPID}.${EXT}\DefaultIcon" "" '"$INSTDIR\archive-icons\${EXT}.ico",0'
  WriteRegStr HKCU "${CLASSES}\${APPID}.${EXT}\shell\open\command" "" '${OPEN_COMMAND}'
  WriteRegStr HKCU "${CLASSES}\.${EXT}\OpenWithProgids" "${APPID}.${EXT}" ""
  WriteRegStr HKCU "${APP}\SupportedTypes" ".${EXT}" ""
  WriteRegStr HKCU "${CAPS}\FileAssociations" ".${EXT}" "${APPID}.${EXT}"
  ; Don't rely on HKCR merging both scopes when checking for existing handlers.
  ReadRegStr $0 HKCU "${CLASSES}\.${EXT}" ""
  ReadRegStr $1 HKLM "${CLASSES}\.${EXT}" ""
  ReadRegStr $2 HKCU "Software\Microsoft\Windows\CurrentVersion\Explorer\FileExts\.${EXT}\UserChoice" "ProgId"
  ${If} $0 == ""
  ${AndIf} $1 == ""
  ${AndIf} $2 == ""
    WriteRegStr HKCU "${CLASSES}\.${EXT}" "" "${APPID}.${EXT}"
  ${EndIf}
!macroend

!macro RemoveType EXT LABEL
  ReadRegStr $0 HKCU "${CLASSES}\.${EXT}" ""
  ${If} $0 == "${APPID}.${EXT}"
    DeleteRegValue HKCU "${CLASSES}\.${EXT}" ""
  ${EndIf}
  DeleteRegValue HKCU "${CLASSES}\.${EXT}\OpenWithProgids" "${APPID}.${EXT}"
  DeleteRegKey HKCU "${CLASSES}\${APPID}.${EXT}"
!macroend

!macro RemoveTypes
  !insertmacro ForEachArchive RemoveType
  DeleteRegValue HKCU "Software\RegisteredApplications" "${APPID}"
  DeleteRegKey HKCU "${CAPS}"
  DeleteRegKey HKCU "${APP}"
!macroend

!macro Action KEY LABEL ARGS
  WriteRegStr HKCU "${KEY}" "MUIVerb" "${LABEL}"
  WriteRegStr HKCU "${KEY}" "MultiSelectModel" "Single"
  WriteRegStr HKCU "${KEY}\command" "" '"$INSTDIR\${EXE}" ${ARGS} -- "%1"'
!macroend

!macro Cascade KEY COMMANDS
  WriteRegStr HKCU "${KEY}" "MUIVerb" "${PRODUCT}"
  WriteRegStr HKCU "${KEY}" "Icon" '"$INSTDIR\${EXE}",0'
  WriteRegStr HKCU "${KEY}" "MultiSelectModel" "Single"
  WriteRegStr HKCU "${KEY}" "ExtendedSubCommandsKey" "${APPID}.${COMMANDS}"
!macroend

!macro PackingActions COMMANDS
  !insertmacro Action "${CLASSES}\${APPID}.${COMMANDS}\shell\Pack" "添加到压缩包…" "--compress"
  !insertmacro Action "${CLASSES}\${APPID}.${COMMANDS}\shell\QuickPack" "快速压缩为 7z" "--compress --quick"
!macroend

; Explorer consults SystemFileAssociations before * regardless of the default
; application. Also provide a plain verb that doesn't require cascade support.
!macro ArchiveMenu EXT LABEL
  !insertmacro Cascade "${FILE_TYPES}\.${EXT}\shell\${APPID}" ArchiveActions
  !insertmacro Action "${FILE_TYPES}\.${EXT}\shell\${APPID}.QuickExtract" "7-Zip：解压到同名文件夹" "--extract --quick"
  WriteRegStr HKCU "${FILE_TYPES}\.${EXT}\shell\${APPID}.QuickExtract" "Icon" '"$INSTDIR\${EXE}",0'
!macroend

!macro RemoveArchiveMenu EXT LABEL
  DeleteRegKey HKCU "${FILE_TYPES}\.${EXT}\shell\${APPID}"
  DeleteRegKey HKCU "${FILE_TYPES}\.${EXT}\shell\${APPID}.QuickExtract"
!macroend

!macro RemoveMenus
  DeleteRegKey HKCU "${FILE_MENU}"
  DeleteRegKey HKCU "${DIR_MENU}"
  !insertmacro ForEachArchive RemoveArchiveMenu
  DeleteRegKey HKCU "${CLASSES}\${APPID}.PackActions"
  DeleteRegKey HKCU "${CLASSES}\${APPID}.ArchiveActions"
!macroend

Section "${PRODUCT}（必需）" Core
  SectionIn RO
  SetRegView 64
  SetOutPath "$INSTDIR"
  File /r "${STAGE}\*"
  WriteUninstaller "$INSTDIR\uninstall.exe"
  CreateShortcut "$SMPROGRAMS\${PRODUCT}.lnk" "$INSTDIR\${EXE}"
  WriteRegStr HKCU "${UNINSTALL}" "DisplayName" "${PRODUCT} (x64)"
  WriteRegStr HKCU "${UNINSTALL}" "DisplayVersion" "${VERSION}.0.${REVISION}"
  WriteRegStr HKCU "${UNINSTALL}" "InstallLocation" "$INSTDIR"
  WriteRegStr HKCU "${UNINSTALL}" "DisplayIcon" "$INSTDIR\${EXE}"
  WriteRegStr HKCU "${UNINSTALL}" "UninstallString" '"$INSTDIR\uninstall.exe"'
  WriteRegStr HKCU "${UNINSTALL}" "QuietUninstallString" '"$INSTDIR\uninstall.exe" /S'
  WriteRegDWORD HKCU "${UNINSTALL}" "NoModify" 1
  WriteRegDWORD HKCU "${UNINSTALL}" "NoRepair" 1
  ; Also remove the old wildcard-only SubCommands menu on upgrade.
  !insertmacro RemoveMenus
SectionEnd

Section "资源管理器右键菜单" Explorer
  !insertmacro PackingActions PackActions
  !insertmacro PackingActions ArchiveActions
  !insertmacro Action "${CLASSES}\${APPID}.ArchiveActions\shell\Extract" "解压到…" "--extract"
  !insertmacro Action "${CLASSES}\${APPID}.ArchiveActions\shell\QuickExtract" "解压到同名文件夹" "--extract --quick"
  !insertmacro Action "${CLASSES}\${APPID}.ArchiveActions\shell\Test" "测试压缩包" "--test --quick"
  !insertmacro Cascade "${DIR_MENU}" PackActions
  !insertmacro Cascade "${FILE_MENU}" PackActions
  !insertmacro ForEachArchive ArchiveMenu
SectionEnd

Section "压缩包图标和打开方式" Types
  WriteRegStr HKCU "Software\RegisteredApplications" "${APPID}" "${CAPS}"
  WriteRegStr HKCU "${CAPS}" "ApplicationName" "${PRODUCT}"
  WriteRegStr HKCU "${CAPS}" "ApplicationDescription" "使用 7-Zip 桌面版打开、解压和测试压缩包。"
  WriteRegStr HKCU "${CAPS}" "ApplicationIcon" '"$INSTDIR\${EXE}",0'
  WriteRegStr HKCU "${APP}" "FriendlyAppName" "${PRODUCT}"
  WriteRegStr HKCU "${APP}\DefaultIcon" "" '"$INSTDIR\${EXE}",0'
  WriteRegStr HKCU "${APP}\shell\open\command" "" '${OPEN_COMMAND}'
  !insertmacro ForEachArchive RegisterType
SectionEnd

Section -Refresh
  ${If} ${SectionIsSelected} ${Explorer}
    StrCpy $FinishHint "已启用右键菜单。Windows 11 请点“显示更多选项”或按 Shift+F10。"
  ${Else}
    StrCpy $FinishHint "未安装右键菜单。需要时请重新运行安装程序，勾选“资源管理器右键菜单”。"
  ${EndIf}
  ${If} ${SectionIsSelected} ${Types}
    StrCpy $FinishHint "$FinishHint$\r$\n$\r$\n若图标未变，请在默认应用中将相应格式设为由 7-Zip 桌面版打开。"
    StrCpy $DefaultsPage "ms-settings:defaultapps"
    ${If} ${AtLeastWin11}
      StrCpy $DefaultsPage "ms-settings:defaultapps?registeredAppUser=${APPID}"
    ${EndIf}
  ${Else}
    !insertmacro RemoveTypes
  ${EndIf}
  System::Call 'shell32::SHChangeNotify(i 0x08000000, i 0, p 0, p 0)'
SectionEnd

Function ShowFinish
  ${IfNot} ${SectionIsSelected} ${Types}
    ShowWindow $mui.FinishPage.Link ${SW_HIDE}
  ${EndIf}
FunctionEnd

!insertmacro MUI_FUNCTION_DESCRIPTION_BEGIN
  !insertmacro MUI_DESCRIPTION_TEXT ${Core} "安装到 $INSTDIR 并创建开始菜单快捷方式。"
  !insertmacro MUI_DESCRIPTION_TEXT ${Explorer} "添加压缩、解压和测试菜单。Windows 11 请使用“显示更多选项”或 Shift+F10。"
  !insertmacro MUI_DESCRIPTION_TEXT ${Types} "仅自动关联没有默认程序的格式。其他格式可在 Windows 默认应用中选择 7-Zip 桌面版以显示图标。"
!insertmacro MUI_FUNCTION_DESCRIPTION_END

Section "Uninstall"
  SetRegView 64
  SetOutPath "$TEMP"
  ClearErrors
  Delete "$INSTDIR\${EXE}"
  IfErrors 0 +3
  MessageBox MB_ICONSTOP "请先退出 7-Zip 桌面版，然后重新卸载。" /SD IDOK
  Abort
  !insertmacro RemoveMenus
  !insertmacro RemoveTypes
  DeleteRegKey HKCU "${UNINSTALL}"
  Delete "$SMPROGRAMS\${PRODUCT}.lnk"
  ; Remove only files from our payload, never user files in the same folder.
  !include "${REMOVE_LIST}"
  Delete "$INSTDIR\uninstall.exe"
  RMDir "$INSTDIR"
  System::Call 'shell32::SHChangeNotify(i 0x08000000, i 0, p 0, p 0)'
SectionEnd
