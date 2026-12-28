@echo off
setlocal
pushd "%~dp0"
if not defined VSCMD_VER (
  for /f "usebackq delims=" %%d in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSROOT=%%d"
)
if defined VSROOT call "%VSROOT%\VC\Auxiliary\Build\vcvars64.bat" >nul
if /i not "%VSCMD_ARG_TGT_ARCH%"=="x64" (
  echo Abra una consola x64 de Visual Studio con MSVC y el SDK de Windows.
  exit /b 1
)
set "opts=/nologo /std:c++17 /permissive- /EHsc /W4 /utf-8 /O1 /MT /DUNICODE /D_UNICODE /DWIN32_LEAN_AND_MEAN /DNOMINMAX /D_WIN32_WINNT=0x0A00"
set "libs=user32.lib gdi32.lib shell32.lib comdlg32.lib comctl32.lib ole32.lib oleaut32.lib uuid.lib dwmapi.lib advapi32.lib uxtheme.lib"
cl /nologo /O1 /MT /c puff.c || exit /b 1
set "libs=%libs% puff.obj bcrypt.lib winhttp.lib runtimeobject.lib version.lib"
if /i "%~1"=="gui" goto gui
cl %opts% /GL pruebas.cpp /Fe:pruebas.exe /link /LTCG %libs% || exit /b 1
pruebas.exe || exit /b 1
if /i "%~1"=="test" exit /b 0
rc /nologo /c65001 qillqay.rc || exit /b 1
cl %opts% /GL qillqay.cpp qillqay.res /Fe:..\Qillqay.exe /link /SUBSYSTEM:WINDOWS /MANIFEST:EMBED /MANIFESTINPUT:qillqay.manifest /LTCG /OPT:REF /OPT:ICF %libs% || exit /b 1
dumpbin /dependents ..\Qillqay.exe
if /i not "%~1"=="validar" goto fin
:gui
cl %opts% /LD ejemplo_plugin.cpp /Fe:Mayusculas.dll /link user32.lib || exit /b 1
(
  cl %opts% /DQILLQAY_VALIDAR qillqay.cpp qillqay.res /Fe:validar.exe /link /SUBSYSTEM:CONSOLE /MANIFEST:EMBED /MANIFESTINPUT:qillqay.manifest /OPT:REF /OPT:ICF %libs% || exit /b 1
  validar.exe || exit /b 1
)
:fin
popd
endlocal
