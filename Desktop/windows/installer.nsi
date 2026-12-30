; Per-user install, separate from the upstream 7-Zip file manager.
Target amd64-unicode
RequestExecutionLevel user
ManifestDPIAware true
SetCompressor /SOLID zlib
!include MUI2.nsh
!include LogicLib.nsh
!include WinVer.nsh

!define PRODUCT "7-Zip 桌面版"
!define EXE "7zip-desktop.exe"
!define UNINSTALL "Software\Microsoft\Windows\CurrentVersion\Uninstall\SevenZipDesktop"
!define FILE_MENU "Software\Classes\*\shell\SevenZipDesktop"
!define DIR_MENU "Software\Classes\Directory\shell\SevenZipDesktop"
Name "${PRODUCT} ${VERSION}"
OutFile "${OUTPUT}"
InstallDir "$LOCALAPPDATA\Programs\7zip-desktop"
VIProductVersion "${VERSION}.0.1"
VIAddVersionKey "ProductName" "${PRODUCT}"
VIAddVersionKey "FileDescription" "${PRODUCT} 安装程序 (x64)"
VIAddVersionKey "FileVersion" "${VERSION}"
VIAddVersionKey "LegalCopyright" "7-Zip Desktop contributors; 7-Zip engine © Igor Pavlov"

!define MUI_ICON "desktop.ico"
!define MUI_UNICON "desktop.ico"
!define MUI_ABORTWARNING
!define MUI_WELCOMEPAGE_TEXT "安装中文桌面界面与 7-Zip 压缩引擎，仅供当前用户使用。不会更改文件的默认打开方式。$\r$\n$\r$\n更新前请先退出正在运行的 7-Zip 桌面版。"
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_COMPONENTS
!insertmacro MUI_PAGE_INSTFILES
!define MUI_FINISHPAGE_RUN "$INSTDIR\${EXE}"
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

!macro Action KEY ID LABEL ARGS
  WriteRegStr HKCU "${KEY}\shell\${ID}" "MUIVerb" "${LABEL}"
  WriteRegStr HKCU "${KEY}\shell\${ID}" "MultiSelectModel" "Single"
  WriteRegStr HKCU "${KEY}\shell\${ID}\command" "" '"$INSTDIR\${EXE}" ${ARGS} -- "%1"'
!macroend

!macro Menu KEY
  WriteRegStr HKCU "${KEY}" "MUIVerb" "${PRODUCT}"
  WriteRegStr HKCU "${KEY}" "Icon" '"$INSTDIR\${EXE}",0'
  WriteRegStr HKCU "${KEY}" "MultiSelectModel" "Single"
  WriteRegStr HKCU "${KEY}" "SubCommands" ""
  !insertmacro Action "${KEY}" 01Pack "添加到压缩包…" "--compress"
  !insertmacro Action "${KEY}" 02Quick "快速压缩为 7z" "--compress --quick"
!macroend

Section "${PRODUCT}（必需）" Core
  SectionIn RO
  SetRegView 64
  SetOutPath "$INSTDIR"
  File /r "${STAGE}\*"
  WriteUninstaller "$INSTDIR\uninstall.exe"
  CreateShortcut "$SMPROGRAMS\${PRODUCT}.lnk" "$INSTDIR\${EXE}"
  WriteRegStr HKCU "${UNINSTALL}" "DisplayName" "${PRODUCT} (x64)"
  WriteRegStr HKCU "${UNINSTALL}" "DisplayVersion" "${VERSION}"
  WriteRegStr HKCU "${UNINSTALL}" "InstallLocation" "$INSTDIR"
  WriteRegStr HKCU "${UNINSTALL}" "DisplayIcon" "$INSTDIR\${EXE}"
  WriteRegStr HKCU "${UNINSTALL}" "UninstallString" '"$INSTDIR\uninstall.exe"'
  WriteRegStr HKCU "${UNINSTALL}" "QuietUninstallString" '"$INSTDIR\uninstall.exe" /S'
  WriteRegDWORD HKCU "${UNINSTALL}" "NoModify" 1
  WriteRegDWORD HKCU "${UNINSTALL}" "NoRepair" 1
  DeleteRegKey HKCU "${FILE_MENU}"
  DeleteRegKey HKCU "${DIR_MENU}"
SectionEnd

Section "资源管理器右键菜单" Explorer
  !insertmacro Menu "${DIR_MENU}"
  !insertmacro Menu "${FILE_MENU}"
  !insertmacro Action "${FILE_MENU}" 03Extract "解压到…" "--extract"
  !insertmacro Action "${FILE_MENU}" 04QuickExtract "解压到同名文件夹" "--extract --quick"
  !insertmacro Action "${FILE_MENU}" 05Test "测试压缩包" "--test --quick"
  WriteRegStr HKCU "${FILE_MENU}\shell\03Extract" "AppliesTo" "${ARCHIVES}"
  WriteRegStr HKCU "${FILE_MENU}\shell\04QuickExtract" "AppliesTo" "${ARCHIVES}"
  WriteRegStr HKCU "${FILE_MENU}\shell\05Test" "AppliesTo" "${ARCHIVES}"
SectionEnd

Section -Refresh
  System::Call 'shell32::SHChangeNotify(i 0x08000000, i 0, p 0, p 0)'
SectionEnd

!insertmacro MUI_FUNCTION_DESCRIPTION_BEGIN
  !insertmacro MUI_DESCRIPTION_TEXT ${Core} "安装到 $INSTDIR 并创建开始菜单快捷方式。"
  !insertmacro MUI_DESCRIPTION_TEXT ${Explorer} "在文件或文件夹的右键菜单中添加快捷操作。Windows 11 请使用“显示更多选项”。"
!insertmacro MUI_FUNCTION_DESCRIPTION_END

Section "Uninstall"
  SetRegView 64
  SetOutPath "$TEMP"
  ClearErrors
  Delete "$INSTDIR\${EXE}"
  IfErrors 0 +3
  MessageBox MB_ICONSTOP "请先退出 7-Zip 桌面版，然后重新卸载。" /SD IDOK
  Abort
  DeleteRegKey HKCU "${FILE_MENU}"
  DeleteRegKey HKCU "${DIR_MENU}"
  DeleteRegKey HKCU "${UNINSTALL}"
  Delete "$SMPROGRAMS\${PRODUCT}.lnk"
  ; Remove only files from our payload, never user files in the same folder.
  !include "${REMOVE_LIST}"
  Delete "$INSTDIR\uninstall.exe"
  RMDir "$INSTDIR"
  System::Call 'shell32::SHChangeNotify(i 0x08000000, i 0, p 0, p 0)'
SectionEnd
