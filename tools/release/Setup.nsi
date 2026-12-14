Unicode true
!include MUI2.nsh
!include x64.nsh
!include LogicLib.nsh
!include Sections.nsh
Name "Astra Listener ${VERSION}"
OutFile "${OUTPUT}"
SetCompressor /SOLID lzma
AllowSkipFiles off
VIProductVersion "${VERSION}.0"
VIAddVersionKey "ProductName" "Astra Listener"
VIAddVersionKey "FileDescription" "Astra Listener x64 VST3 Setup"
VIAddVersionKey "FileVersion" "${VERSION}"
VIAddVersionKey "LegalCopyright" "Astra Listener contributors"
!ifdef SANDBOX
  RequestExecutionLevel user
  !define ROOT "$INSTDIR\.."
  !define PROGRAMS "${ROOT}\Programs"
  !define VST "${ROOT}\Common Files\VST3\Astra Listener.vst3"
  !define APP "$EXEDIR\test-root\Astra Listener"
  !define HIVE HKCU
  !define KEY "Software\AstraListenerSetupTest"
!else
  RequestExecutionLevel admin
  !define PROGRAMS "$SMPROGRAMS"
  !define VST "$COMMONFILES64\VST3\Astra Listener.vst3"
  !define APP "$PROGRAMFILES64\Astra Listener"
  !define HIVE HKLM
  !define KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\AstraListener"
!endif
!define MENU "${PROGRAMS}\Astra Listener"
!define MUI_WELCOMEPAGE_TEXT "Close Cubase and any other audio hosts before continuing.$\r$\n$\r$\nSetup installs the 64-bit VST3 for all users. If Cubase 12 is in its standard location, you can also install a Start menu launcher.$\r$\n$\r$\nTry Mock for free. Live sends audio and optional MIDI details to OpenAI and incurs API charges. No key is needed for installation."
!insertmacro MUI_PAGE_WELCOME
!define MUI_COMPONENTSPAGE_SMALLDESC
!insertmacro MUI_PAGE_COMPONENTS
!insertmacro MUI_PAGE_INSTFILES
!define MUI_FINISHPAGE_TEXT "Open your audio host and add Astra Listener as an insert. Select Mock and press Start to try it offline.$\r$\n$\r$\nFor Live, use Cubase 12 with Astra in the Start menu if installed. Only use trusted plug-ins."
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"

!macro RemoveLauncher
 Delete "${MENU}\Cubase 12 with Astra.lnk"
 Delete "${MENU}\Manage Astra API Key.lnk"
 Delete "$INSTDIR\AstraLauncher.exe"
!macroend
Section "Astra Listener VST3 (x64)" Plugin
 SectionIn RO
 SetOutPath "${VST}\Contents\x86_64-win"
 File "${INPUT}/Astra Listener.vst3/Contents/x86_64-win/Astra Listener.vst3"
 SetOutPath "${VST}\Contents\Resources"
 File "${INPUT}/Astra Listener.vst3/Contents/Resources/moduleinfo.json"
 SetOutPath "$INSTDIR"
 File "${INPUT}/LICENSE.txt"
 File "${INPUT}/Notices.txt"
 File "${INPUT}/Readme.txt"
 CreateDirectory "${MENU}"
 CreateShortcut "${MENU}\Astra Listener help.lnk" "$INSTDIR\Readme.txt"
 WriteUninstaller "$INSTDIR\Uninstall.exe"
 WriteRegStr ${HIVE} "${KEY}" "DisplayName" "Astra Listener"
 WriteRegStr ${HIVE} "${KEY}" "DisplayVersion" "${VERSION}"
 WriteRegStr ${HIVE} "${KEY}" "Publisher" "Astra Listener contributors"
 WriteRegStr ${HIVE} "${KEY}" "UninstallString" '"$INSTDIR\Uninstall.exe"'
 WriteRegDWORD ${HIVE} "${KEY}" "NoModify" 1
 WriteRegDWORD ${HIVE} "${KEY}" "NoRepair" 1
SectionEnd

Section "Cubase 12 with Astra launcher" Launcher
 SetOutPath "$INSTDIR"
 File "${INPUT}/AstraLauncher.exe"
 CreateShortcut "${MENU}\Cubase 12 with Astra.lnk" "$INSTDIR\AstraLauncher.exe"
 CreateShortcut "${MENU}\Manage Astra API Key.lnk" "$INSTDIR\AstraLauncher.exe" "--manage"
SectionEnd

Section -Finish
 ${IfNot} ${SectionIsSelected} ${Launcher}
   !insertmacro RemoveLauncher
 ${EndIf}
SectionEnd

!insertmacro MUI_FUNCTION_DESCRIPTION_BEGIN
 !insertmacro MUI_DESCRIPTION_TEXT ${Plugin} "Installs the plug-in in Common Files\VST3. Includes the phone and tablet display."
 !insertmacro MUI_DESCRIPTION_TEXT ${Launcher} "Adds Start menu shortcuts for Cubase 12 and API key management. Requires Cubase 12 in the default location. Existing saved keys are preserved."
!insertmacro MUI_FUNCTION_DESCRIPTION_END

Function .onInit
 ${IfNot} ${RunningX64}
   MessageBox MB_OK|MB_ICONSTOP "Astra Listener requires 64-bit Windows." /SD IDOK
   Abort
 ${EndIf}
 SetShellVarContext all
 SetRegView 64
 StrCpy $INSTDIR "${APP}"
 !ifndef SANDBOX
   IfFileExists "$PROGRAMFILES64\Steinberg\Cubase 12\Cubase12.exe" +2
     SectionSetFlags ${Launcher} ${SF_RO}
 !endif
FunctionEnd

Function un.onInit
 SetShellVarContext all
 SetRegView 64
 !ifndef SANDBOX
   StrCpy $INSTDIR "${APP}"
 !endif
FunctionEnd

Section "Uninstall"
 ClearErrors
 Delete "${VST}\Contents\x86_64-win\Astra Listener.vst3"
 IfErrors 0 +3
   MessageBox MB_OK|MB_ICONSTOP "Close audio hosts and run the uninstaller again." /SD IDOK
   Abort
 Delete "${VST}\Contents\Resources\moduleinfo.json"
 RMDir "${VST}\Contents\Resources"
 RMDir "${VST}\Contents\x86_64-win"
 RMDir "${VST}\Contents"
 RMDir "${VST}"
 !insertmacro RemoveLauncher
 Delete "${MENU}\Astra Listener help.lnk"
 RMDir "${MENU}"
 Delete "$INSTDIR\Readme.txt"
 Delete "$INSTDIR\Notices.txt"
 Delete "$INSTDIR\LICENSE.txt"
 Delete "$INSTDIR\Uninstall.exe"
 RMDir "$INSTDIR"
 DeleteRegKey ${HIVE} "${KEY}"
SectionEnd
