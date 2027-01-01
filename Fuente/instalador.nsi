Unicode true
!include "LogicLib.nsh"
!include "x64.nsh"
!include "nsDialogs.nsh"
!include "FileFunc.nsh"
!include "WordFunc.nsh"
!define VER "0.28.17"
; Stable across releases so pinned copies of our shortcuts keep working.
!define APPICON "Qillqay-Tawantinsuyu.ico"
Name "Qillqay"
Caption "Qillqay ${VER}"
UninstallCaption "Qillqay ${VER}"
Icon "qillqay.ico"
UninstallIcon "qillqay.ico"
SetFont "Segoe UI" 9
BrandingText "Qillqay  ·  Windows x64"
ManifestDPIAware true
ManifestSupportedOS Win10
SetCompressor /SOLID lzma
SetDatablockOptimize on
VIProductVersion "${VER}.0"
VIAddVersionKey "FileDescription" "Qillqay · Windows x64"
VIAddVersionKey "FileVersion" "${VER}"
VIAddVersionKey "ProductName" "Qillqay"
VIAddVersionKey "ProductVersion" "${VER}"
VIAddVersionKey "LegalCopyright" "Copyright (c) 2026 Qillqay contributors"
VIAddVersionKey "OriginalFilename" "Instalar Qillqay.exe"
AutoCloseWindow true
ShowInstDetails nevershow
ShowUninstDetails nevershow

; The test build never addresses the real installation, classes or Start menu.
!ifdef QILLQAY_TEST
    RequestExecutionLevel user
    OutFile "..\PruebaInstalador.exe"
    !define ROOT HKCU
    !define BASE "Software\${QILLQAY_TEST}"
    !define DEST "$TEMP\${QILLQAY_TEST}\App"
    !define LINK "$TEMP\${QILLQAY_TEST}\Qillqay.lnk"
    !define DESKLINK "$TEMP\${QILLQAY_TEST}\Desktop.lnk"
!else
    RequestExecutionLevel admin
    OutFile "..\Instalar Qillqay.exe"
    !define ROOT HKLM
    !define BASE "Software"
    !define DEST "$PROGRAMFILES64\Qillqay"
    !define LINK "$SMPROGRAMS\Qillqay.lnk"
    !define DESKLINK "$DESKTOP\Qillqay.lnk"
!endif
!define UNKEY "${BASE}\Microsoft\Windows\CurrentVersion\Uninstall\Qillqay"
!define CLASSES "${BASE}\Classes"
!define APPKEY "${CLASSES}\Applications\Qillqay.exe"
!define PREF "${BASE}\Qillqay"
!define CAPS "${PREF}\Capabilities"
!define PATHKEY "${BASE}\Microsoft\Windows\CurrentVersion\App Paths\Qillqay.exe"

Var langID
Var operation
Var inApp
Var present
Var version
Var newer
Var choice
Var combo
Var primaryAction
Var removeAction
Var primaryNote
Var removeNote
Var intro
Var optDesktop
Var optLaunch
Var createDesktop
Var ownedDesktop
Var launch
Var label
Var okText
Var cancelText

!macro local var spanish english quechua
    ${If} $langID == 1
        StrCpy ${var} "${english}"
    ${ElseIf} $langID == 2
        StrCpy ${var} "${quechua}"
    ${Else}
        StrCpy ${var} "${spanish}"
    ${EndIf}
!macroend
!define loc "!insertmacro local"

Page custom options leaveOptions
Page instfiles
UninstPage instfiles

!macro initialize
    SetRegView 64
    SetShellVarContext all
    StrCpy $INSTDIR "${DEST}"
    ClearErrors
    ReadRegDWORD $langID ${ROOT} "${PREF}" "DefaultLanguage"
    ${If} ${Errors}
    ${OrIf} $langID > 2
        StrCpy $langID 0
        System::Call 'kernel32::GetUserDefaultUILanguage() i .r0'
        IntOp $0 $0 & 1023
        ${If} $0 == 9
            StrCpy $langID 1
        ${ElseIf} $0 == 107
            StrCpy $langID 2
        ${EndIf}
    ${EndIf}
    ClearErrors
!macroend

Function .onInit
    !insertmacro initialize
    ${IfNot} ${RunningX64}
        MessageBox MB_ICONSTOP "Qillqay · Windows x64" /SD IDOK
        SetErrorLevel 2
        Abort
    ${EndIf}
    StrCpy $present 0
    StrCpy $newer 0
    StrCpy $operation install
    ReadRegStr $version ${ROOT} "${UNKEY}" "DisplayVersion"
    ${If} $version != ""
    ${OrIf} ${FileExists} "$INSTDIR\Qillqay.exe"
    ${OrIf} ${FileExists} "$INSTDIR\Desinstalar.exe"
        StrCpy $present 1
        ${If} $version == "${VER}"
            StrCpy $operation repair
        ${ElseIf} $version != ""
            ${VersionCompare} "$version" "${VER}" $0
            ${If} $0 == 1
                StrCpy $newer 1
            ${EndIf}
        ${EndIf}
    ${EndIf}
    ${GetParameters} $0
    ClearErrors
    StrCpy $inApp 0
    ${GetOptions} $0 "/INAPP" $1
    ${IfNot} ${Errors}
        IfSilent 0 +2
        StrCpy $inApp 1
    ${EndIf}
    ClearErrors
    StrCpy $createDesktop 1
    StrCpy $launch 1
    IfSilent 0 +2
        StrCpy $launch 0
    ${GetOptions} $0 "/NODESKTOP" $1
    ${IfNot} ${Errors}
        StrCpy $createDesktop 0
    ${EndIf}
    ClearErrors
    ${GetOptions} $0 "/LANG=" $1
    ${IfNot} ${Errors}
        ${If} $1 == "es"
            StrCpy $langID 0
        ${ElseIf} $1 == "en"
            StrCpy $langID 1
        ${ElseIf} $1 == "qu"
            StrCpy $langID 2
        ${Else}
            SetErrorLevel 3
            Abort
        ${EndIf}
    ${EndIf}
    ${If} $newer == 1
        ${loc} $0 "Ya hay una versión más reciente. Usa su instalador." "A newer version is installed. Use its installer." "Musuq Qillqay churasqaña. Chaypa churananta llamk’achiy."
        MessageBox MB_ICONSTOP "$0" /SD IDOK
        SetErrorLevel 4
        Abort
    ${EndIf}
    ClearErrors
    ${GetOptions} $0 "/REPAIR" $1
    ${IfNot} ${Errors}
    ${AndIf} $version != "${VER}"
        ; A silent repair must never install a different version.
        IfSilent 0 +3
        SetErrorLevel 3
        Abort
    ${EndIf}
    ClearErrors
    ${GetOptions} $0 "/UNINSTALL" $1
    ${IfNot} ${Errors}
        StrCpy $operation remove
    ${EndIf}
    ClearErrors
FunctionEnd

Function options
    nsDialogs::Create 1018
    Pop $0
    ${If} $0 == error
        Abort
    ${EndIf}
    ${NSD_CreateLabel} 0 3u 50% 13u ""
    Pop $label
    ${NSD_CreateDropList} 51% 0u 48% 74u ""
    Pop $combo
    ${NSD_CB_AddString} $combo "Español"
    ${NSD_CB_AddString} $combo "English"
    ${NSD_CB_AddString} $combo "Urin qichwa, hukllachasqa"
    SendMessage $combo ${CB_SETCURSEL} $langID 0
    ${NSD_OnChange} $combo changed
    ${NSD_CreateLabel} 0 18u 100% 12u ""
    Pop $intro
    ${NSD_CreateRadioButton} 0 35u 100% 12u ""
    Pop $primaryAction
    ${NSD_CreateLabel} 12u 48u 94% 12u ""
    Pop $primaryNote
    ${NSD_CreateRadioButton} 0 66u 100% 12u ""
    Pop $removeAction
    ${NSD_CreateLabel} 12u 79u 94% 12u ""
    Pop $removeNote
    ${NSD_CreateCheckbox} 0 103u 100% 11u ""
    Pop $optDesktop
    ${NSD_CreateCheckbox} 0 116u 100% 11u ""
    Pop $optLaunch
    ${NSD_SetState} $optDesktop $createDesktop
    ${NSD_SetState} $optLaunch $launch
    ${NSD_OnClick} $primaryAction changed
    ${NSD_OnClick} $removeAction changed
    GetDlgItem $choice $HWNDPARENT 1
    ; Give localized labels extra room without moving the right edge.
    ; Use the size Windows already scaled for the dialog font and DPI.
    System::Alloc 16
    Pop $5
    ${If} $5 != 0
        System::Call 'user32::GetWindowRect(p $choice, p r5) i .r6'
        ${If} $6 != 0
            System::Call 'user32::MapWindowPoints(p 0, p $HWNDPARENT, p r5, i 2)'
            System::Call '*$5(i .r0, i .r1, i .r2, i .r3)'
            IntOp $2 $2 - $0
            IntOp $3 $3 - $1
            IntOp $4 $2 / 2
            IntOp $0 $0 - $4
            IntOp $2 $2 + $4
            System::Call 'user32::SetWindowPos(p $choice, p 0, i r0, i r1, i r2, i r3, i 0x14)'
        ${EndIf}
        System::Free $5
    ${EndIf}
    ${If} $present == 0
        EnableWindow $removeAction 0
        EnableWindow $removeNote 0
        StrCpy $operation install
    ${EndIf}
    ${If} $operation == remove
        ${NSD_Check} $removeAction
    ${Else}
        ${NSD_Check} $primaryAction
    ${EndIf}
    Call translate
    nsDialogs::Show
FunctionEnd

Function changed
    Pop $0
    Call translate
FunctionEnd

Function translate
    SendMessage $combo ${CB_GETCURSEL} 0 0 $langID
    ${loc} $0 "Idioma del instalador y la app" "Setup and app language" "Churanapa, Qillqaypa simin"
    ${NSD_SetText} $label $0
    ${loc} $0 "El idioma elegido en la aplicación tiene prioridad." "Existing users keep the language they chose in Qillqay." "Qillqaypi akllasqayki simillam qhipan."
    ${NSD_SetText} $intro $0
    StrCpy $operation install
    ${If} $version == "${VER}"
        StrCpy $operation repair
        ${loc} $0 "Reparar" "Repair" "Allichay"
        ${loc} $1 "Reparar Qillqay ${VER}" "Repair Qillqay ${VER}" "Qillqay ${VER} allichay"
        ${loc} $3 "Restaura el programa, el acceso de Inicio y «Abrir con»." "Restore the app, Start shortcut and Open with entries." "Qillqayta, Qallariypi kichanata, «Kaywan kichay» nisqata kutichiy."
    ${ElseIf} $version != ""
        ${loc} $0 "Actualizar" "Update" "Musuqchay"
        ${loc} $1 "Instalar la actualización" "Install update" "Musuqta churay"
        ${loc} $3 "Actualiza Qillqay de $version a ${VER} para todos los usuarios." "Update Qillqay from $version to ${VER} for all users." "Qillqay $version kaqmanta ${VER} kaqman llapapaq musuqchay."
    ${Else}
        ${loc} $0 "Instalar" "Install" "Churay"
        StrCpy $1 $0
        ${loc} $3 "Instala Qillqay ${VER} para todos los usuarios." "Install Qillqay ${VER} for all users." "Qillqay ${VER} llapa runakunapaq churay."
    ${EndIf}
    ${NSD_SetText} $primaryAction $1
    ${NSD_SetText} $primaryNote $3
    ${loc} $2 "Desinstalar" "Uninstall" "Qichuy"
    ${NSD_SetText} $removeAction $2
    ${loc} $3 "Quita la aplicación y conserva tus documentos y preferencias." "Remove the app and keep your documents and preferences." "Qillqayta qichuy. Qillqaykikuna, akllasqaykikuna qhipanqa."
    ${NSD_SetText} $removeNote $3
    ${NSD_GetState} $removeAction $3
    ${If} $3 == ${BST_CHECKED}
        StrCpy $operation remove
        StrCpy $0 $2
    ${EndIf}
    ${NSD_SetText} $choice $0
    ${loc} $0 "Crear un acceso directo en el escritorio" "Create a desktop shortcut" "Hamp’ara patapi utqhay kichanata ruray"
    ${NSD_SetText} $optDesktop $0
    ${loc} $0 "Abrir Qillqay al finalizar" "Open Qillqay when finished" "Tukuspa Qillqayta kichay"
    ${NSD_SetText} $optLaunch $0
    StrCpy $0 1
    ${If} $operation == remove
        StrCpy $0 0
    ${EndIf}
    EnableWindow $optDesktop $0
    EnableWindow $optLaunch $0
    ${loc} $cancelText "Cancelar" "Cancel" "Saqiy"
    GetDlgItem $1 $HWNDPARENT 2
    ${NSD_SetText} $1 $cancelText
FunctionEnd

!macro confirmRemove
    ${loc} $0 "¿Desinstalar Qillqay para todos los usuarios? Los documentos y las preferencias se conservarán." "Uninstall Qillqay for all users? Documents and preferences will be kept." "¿Llapa runakunapaq Qillqayta qichunkichu? Qillqakuna, akllasqakuna qhipanqa."
    IfSilent +3
    MessageBox MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION "$0" IDYES +2
    Abort
!macroend
Function leaveOptions
    ${NSD_GetState} $optDesktop $createDesktop
    ${NSD_GetState} $optLaunch $launch
    ${If} $operation == remove
        !insertmacro confirmRemove
    ${EndIf}
FunctionEnd

Function un.onInit
    !insertmacro initialize
    !insertmacro confirmRemove
FunctionEnd

; Refresh or remove only an unchanged shortcut made by setup.
!macro checkDesktop
    StrCpy $ownedDesktop 0
    ClearErrors
    ReadRegStr $1 ${ROOT} "${PREF}" "DesktopStamp"
    ${If} $1 != ""
    ${AndIf} ${FileExists} "${DESKLINK}"
        GetFileTime "${DESKLINK}" $2 $3
        ${IfNot} ${Errors}
        ${AndIf} $1 == "$2-$3"
            StrCpy $ownedDesktop 1
        ${EndIf}
    ${EndIf}
    ClearErrors
!macroend

; Delete only the files and registrations created by this package.
!macro removeFiles
    ClearErrors
    Delete "$INSTDIR\Qillqay.exe"
    IfFileExists "$INSTDIR\Qillqay.exe" failed
    Delete "$INSTDIR\${APPICON}"
    IfFileExists "$INSTDIR\${APPICON}" failed
    Delete "${LINK}"
    !insertmacro checkDesktop
    ${If} $ownedDesktop == 1
        Delete "${DESKLINK}"
        IfFileExists "${DESKLINK}" failed
    ${EndIf}
    DeleteRegValue ${ROOT} "${PREF}" "DesktopStamp"
    Delete "$INSTDIR\LEEME.txt"
    Delete "$INSTDIR\MANUAL.md"
    Delete "$INSTDIR\LICENSE"
    Delete "$INSTDIR\Desinstalar.exe"
    IfFileExists "${LINK}" failed
    IfFileExists "$INSTDIR\LEEME.txt" failed
    IfFileExists "$INSTDIR\MANUAL.md" failed
    IfFileExists "$INSTDIR\LICENSE" failed
    IfFileExists "$INSTDIR\Desinstalar.exe" failed
    DeleteRegValue ${ROOT} "${BASE}\RegisteredApplications" "Qillqay"
    DeleteRegKey ${ROOT} "${BASE}\Microsoft\Windows\CurrentVersion\App Paths\Qillqay.exe"
    DeleteRegKey ${ROOT} "${CAPS}"
    DeleteRegValue ${ROOT} "${PREF}" "DefaultLanguage"
    DeleteRegValue ${ROOT} "${PREF}" "WelcomeId"
    DeleteRegKey /ifempty ${ROOT} "${PREF}"
    DeleteRegKey ${ROOT} "${CLASSES}\Qillqay.Markdown"
    DeleteRegKey ${ROOT} "${APPKEY}"
    DeleteRegValue ${ROOT} "${CLASSES}\.md\OpenWithProgids" "Qillqay.Markdown"
    DeleteRegValue ${ROOT} "${CLASSES}\.markdown\OpenWithProgids" "Qillqay.Markdown"
    DeleteRegKey ${ROOT} "${UNKEY}"
    SetOutPath "$TEMP"
    RMDir "$INSTDIR"
    !ifdef QILLQAY_TEST
        DeleteRegKey HKCU "${BASE}"
    !endif
    ${loc} $okText "Qillqay se desinstaló correctamente." "Qillqay was uninstalled." "Qillqay qichusqaña."
!macroend

!macro result
    !ifndef QILLQAY_TEST
        ; Refresh file types, then invalidate individual cached icons, including
        ; pins from older versions that still use the embedded executable icon.
        System::Call 'shell32::SHChangeNotify(i 0x08000000, i 0, p 0, p 0)'
        ${If} ${FileExists} "$INSTDIR\Qillqay.exe"
            System::Call 'shell32::SHChangeNotify(i 0x2000, i 0x2005, w "$INSTDIR\${APPICON}", p 0)'
            System::Call 'shell32::SHChangeNotify(i 0x2000, i 0x2005, w "$INSTDIR\Qillqay.exe", p 0)'
            System::Call 'shell32::SHChangeNotify(i 0x2000, i 0x2005, w "${LINK}", p 0)'
            ${If} ${FileExists} "${DESKLINK}"
                System::Call 'shell32::SHChangeNotify(i 0x2000, i 0x2005, w "${DESKLINK}", p 0)'
            ${EndIf}
        ${EndIf}
        System::Call 'shell32::SHChangeNotify(i 0x1000, i 0x2005, w "$DESKTOP", p 0)'
        SetShellVarContext current
        System::Call 'shell32::SHChangeNotify(i 0x1000, i 0x2005, w "$DESKTOP", p 0)'
        SetShellVarContext all
    !endif
    IfSilent +2
    MessageBox MB_ICONINFORMATION "$okText"
    SetErrorLevel 0
    Goto done
    failed:
        ${loc} $0 "No se pudo completar la operación. Cierra Qillqay y vuelve a intentarlo." "The operation failed. Close Qillqay and try again." "Manam tukukunchu. Qillqayta wichq’aspa yapamanta ruray."
        MessageBox MB_ICONSTOP "$0" /SD IDOK
        SetErrorLevel 2
        Abort
    done:
!macroend

Section
    SetDetailsPrint none
    ${If} $present == 0
    ${AndIf} $operation != install
        SetErrorLevel 3
        Abort
    ${EndIf}
    ${If} $operation == remove
        !insertmacro removeFiles
    ${Else}
        ClearErrors
        SetOutPath "$INSTDIR"
        IfErrors failed
        SetOverwrite on
        ; Manual setup still refuses to overwrite a running editor.
        GetTempFileName $9 "$INSTDIR"
        IfErrors failed
        File /oname=$9 "..\Qillqay.exe"
        IfErrors stageError
        System::Call 'kernel32::MoveFileExW(w r9, w "$INSTDIR\Qillqay.exe", i 9) i .r0'
        StrCmp $0 0 0 stageOK
        ; During an in-app update the old editor owns all unsaved tabs until
        ; its successor acknowledges the handoff. Rename the loaded image
        ; in the protected install directory, never to a user-supplied path.
        StrCmp $inApp 1 0 stageError
        GetTempFileName $8 "$INSTDIR"
        IfErrors stageError
        System::Call 'kernel32::MoveFileExW(w "$INSTDIR\Qillqay.exe", w r8, i 9) i .r0'
        StrCmp $0 0 discardBackup
        System::Call 'kernel32::MoveFileExW(w r9, w "$INSTDIR\Qillqay.exe", i 8) i .r0'
        StrCmp $0 0 rollback
        !ifdef QILLQAY_TEST
            Delete "$8"
        !else
            Delete /REBOOTOK "$8"
        !endif
        ClearErrors
        Goto stageOK
        rollback:
            System::Call 'kernel32::MoveFileExW(w r8, w "$INSTDIR\Qillqay.exe", i 8) i .r0'
            Goto stageError
        discardBackup:
            Delete "$8"
        stageError:
            Delete "$9"
            Goto failed
        stageOK:
        File /oname=${APPICON} "qillqay.ico"
        File "..\LEEME.txt"
        File "..\MANUAL.md"
        File "..\LICENSE"
        WriteUninstaller "$INSTDIR\Desinstalar.exe"
        IfErrors failed
        ${loc} $5 "Documento Markdown" "Markdown document" "Markdown qillqa"
        ${loc} $6 "Editor Markdown sin conexión" "Offline Markdown editor" "Internet mana kaptinpas Markdown qillqana"
        CreateShortCut "${LINK}" "$INSTDIR\Qillqay.exe" "" "$INSTDIR\${APPICON}" 0 SW_SHOWNORMAL "" "$6"
        IfErrors failed
        ; /NODESKTOP skips creation, but in-app upgrades still refresh our link.
        !insertmacro checkDesktop
        ${If} ${FileExists} "${DESKLINK}"
            StrCpy $createDesktop $ownedDesktop
        ${EndIf}
        ${If} $createDesktop == 1
            CreateShortCut "${DESKLINK}" "$INSTDIR\Qillqay.exe" "" "$INSTDIR\${APPICON}" 0 SW_SHOWNORMAL "" "$6"
            IfErrors failed
            GetFileTime "${DESKLINK}" $2 $3
            IfErrors failed
            WriteRegStr ${ROOT} "${PREF}" "DesktopStamp" "$2-$3"
            IfErrors failed
        ${EndIf}
        WriteRegDWORD ${ROOT} "${PREF}" "DefaultLanguage" $langID
        ; Keep the per-user first-run marker through upgrades and repairs.
        ReadRegStr $2 ${ROOT} "${PREF}" "WelcomeId"
        ClearErrors
        ${If} $present == 0
        ${OrIf} $2 == ""
            System::Call 'kernel32::GetSystemTimeAsFileTime(*l .r2)'
            WriteRegStr ${ROOT} "${PREF}" "WelcomeId" "$2"
        ${EndIf}
    WriteRegStr ${ROOT} "${UNKEY}" "DisplayName" "Qillqay"
    WriteRegStr ${ROOT} "${UNKEY}" "DisplayVersion" "${VER}"
    WriteRegStr ${ROOT} "${UNKEY}" "Publisher" "Qillqay"
    WriteRegStr ${ROOT} "${UNKEY}" "InstallLocation" "$INSTDIR"
    WriteRegStr ${ROOT} "${UNKEY}" "DisplayIcon" "$INSTDIR\${APPICON},0"
    WriteRegStr ${ROOT} "${UNKEY}" "UninstallString" '"$INSTDIR\Desinstalar.exe"'
    WriteRegStr ${ROOT} "${UNKEY}" "QuietUninstallString" '"$INSTDIR\Desinstalar.exe" /S'
    WriteRegDWORD ${ROOT} "${UNKEY}" "NoModify" 1
    WriteRegDWORD ${ROOT} "${UNKEY}" "NoRepair" 1
    WriteRegDWORD ${ROOT} "${UNKEY}" "EstimatedSize" 530
    WriteRegStr ${ROOT} "${CLASSES}\Qillqay.Markdown" "" "$5"
    WriteRegStr ${ROOT} "${CLASSES}\Qillqay.Markdown" "FriendlyTypeName" "$5"
    WriteRegStr ${ROOT} "${CLASSES}\Qillqay.Markdown\DefaultIcon" "" '"$INSTDIR\${APPICON}",0'
    WriteRegStr ${ROOT} "${APPKEY}\DefaultIcon" "" '"$INSTDIR\${APPICON}",0'
    WriteRegStr ${ROOT} "${CLASSES}\Qillqay.Markdown\shell\open\command" "" '"$INSTDIR\Qillqay.exe" "%1"'
    WriteRegStr ${ROOT} "${APPKEY}" "FriendlyAppName" "Qillqay"
    WriteRegStr ${ROOT} "${APPKEY}\shell\open\command" "" '"$INSTDIR\Qillqay.exe" "%1"'
    WriteRegStr ${ROOT} "${APPKEY}\SupportedTypes" ".md" ""
    WriteRegStr ${ROOT} "${APPKEY}\SupportedTypes" ".markdown" ""
    WriteRegStr ${ROOT} "${CLASSES}\.md\OpenWithProgids" "Qillqay.Markdown" ""
    WriteRegStr ${ROOT} "${CLASSES}\.markdown\OpenWithProgids" "Qillqay.Markdown" ""
    WriteRegStr ${ROOT} "${CAPS}" "ApplicationName" "Qillqay"
    WriteRegStr ${ROOT} "${CAPS}" "ApplicationDescription" "$6"
    WriteRegStr ${ROOT} "${CAPS}" "ApplicationIcon" "$INSTDIR\${APPICON},0"
    WriteRegStr ${ROOT} "${CAPS}\FileAssociations" ".md" "Qillqay.Markdown"
    WriteRegStr ${ROOT} "${CAPS}\FileAssociations" ".markdown" "Qillqay.Markdown"
    WriteRegStr ${ROOT} "${BASE}\RegisteredApplications" "Qillqay" "${CAPS}"
    WriteRegStr ${ROOT} "${BASE}\Microsoft\Windows\CurrentVersion\App Paths\Qillqay.exe" "" "$INSTDIR\Qillqay.exe"
        IfErrors failed
        ; Request per-user icon migration even on silent, in-app and repair installs.
        ; The installed editor delegates to the interactive shell without opening a tab.
        ; A missing desktop (e.g. unattended setup) is handled on first normal launch.
        !ifndef QILLQAY_TEST
            ExecWait '"$INSTDIR\Qillqay.exe" --refresh-taskbar-icon' $0
            ClearErrors
        !endif
        ${If} $operation == repair
            ${loc} $okText "Qillqay se reparó correctamente." "Qillqay was repaired." "Qillqay allichasqaña."
        ${Else}
            ${loc} $okText "Qillqay ya está disponible en Inicio para todos los usuarios." "Qillqay is now in the Start menu for all users." "Qillqayqa Qallariypiña llapa runakunapaq."
        ${EndIf}
    ${EndIf}
    !insertmacro result
SectionEnd

Function .onInstSuccess
    ; Ask the interactive shell to open the editor without setup's admin token.
    ${If} $operation != remove
    ${AndIf} $launch == 1
        Exec '"$WINDIR\explorer.exe" "$INSTDIR\Qillqay.exe"'
        ${If} ${Errors}
            ${loc} $0 "Abre Qillqay desde Inicio." "Open Qillqay from Start." "Qallariymanta Qillqayta kichay."
            MessageBox MB_ICONINFORMATION "$0" /SD IDOK
        ${EndIf}
    ${EndIf}
FunctionEnd

Section "Uninstall"
    SetDetailsPrint none
    !insertmacro removeFiles
    !insertmacro result
SectionEnd
