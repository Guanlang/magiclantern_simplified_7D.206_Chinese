@echo off
setlocal
pushd "%~dp0"
set "ARCH=%~1"
if not defined ARCH set "ARCH=x86"
if /i not "%ARCH%"=="x86" if /i not "%ARCH%"=="x64" goto :fail
set "OUT=%~2"
if not defined OUT set "OUT=%CD%\build\%ARCH%"
if not exist "%OUT%" mkdir "%OUT%" || goto :fail
set "CSC=%WINDIR%\Microsoft.NET\Framework64\v4.0.30319\csc.exe"
set "FINDVS=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%FINDVS%" goto :fail
for /f "usebackq delims=" %%i in (
    `"%FINDVS%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`
) do set "VSROOT=%%i"
if not defined VSROOT goto :fail
call "%VSROOT%\VC\Auxiliary\Build\vcvarsall.bat" %ARCH% >nul || goto :fail
set "ENGINE=..\..\source\modules\filmlab\engine"
if not exist "build\%ARCH%" mkdir "build\%ARCH%" || goto :fail
cl /nologo /std:c11 /O2 /W4 /WX /MT /I"%ENGINE%" test_engine.c "%ENGINE%\film.c" /Fobuild\%ARCH%\ /Febuild\%ARCH%\test_engine.exe || goto :fail
"build\%ARCH%\test_engine.exe" || goto :fail
cl /nologo /std:c11 /O2 /W4 /WX /MT /I"%ENGINE%" /LD bridge.c "%ENGINE%\film.c" /Fobuild\%ARCH%\ /Fe"%OUT%\film.dll" /link /IMPLIB:build\%ARCH%\film.lib || goto :fail
set "CS=/nologo /optimize+ /unsafe /platform:%ARCH% /codepage:65001 /warnaserror+"
"%CSC%" %CS% /out:"%OUT%\FilmLab.Cli.exe" Cli.cs Sheet.cs Raw.cs Photo.cs || goto :fail
"%CSC%" %CS% /target:winexe /out:"%OUT%\FilmLab.exe" Studio.cs Sheet.cs Raw.cs Photo.cs || goto :fail
if not "%~3"=="" (
    if not exist "%~f3" goto :fail
    set "RAWFILE=%~f3"
    powershell.exe -NoProfile -Command "[IO.File]::WriteAllText((Join-Path $env:OUT 'libraw.path'), $env:RAWFILE)" || goto :fail
)
echo FilmLab %ARCH% built in "%OUT%"
popd
exit /b 0
:fail
echo Build failed. Check VS 2022 C++ tools, .NET Framework, architecture, and paths.
popd
exit /b 1
