@echo off
setlocal enabledelayedexpansion
chcp 65001 >nul

rem Builds InfluShield in two flavours of the C runtime and two user interfaces.
rem
rem   static   - the C/C++ runtime is linked in      (MSVC /MT, MinGW -static)
rem   dynamic  - the C/C++ runtime is a DLL          (MSVC /MD, MinGW default)
rem
rem   gui      - InfluShield.exe        the windowed app
rem   nogui    - InfluShield-NoGUI.exe  tray only, no window
rem
rem Everything lands in out\ so the project folder itself stays clean:
rem   out\static\InfluShield.exe          out\static\InfluShield-NoGUI.exe
rem   out\dynamic\InfluShield.exe         out\dynamic\InfluShield-NoGUI.exe
rem
rem   build.bat                 static, both apps (the default build)
rem   build.bat static          static, both apps
rem   build.bat dynamic         dynamic, both apps
rem   build.bat all             static + dynamic, both apps
rem   build.bat static gui      one combination only
rem   build.bat dynamic nogui   one combination only
rem   build.bat release         all four exes, then dist\InfluShield-<ver>-win64.zip
rem   build.bat clean           remove out\ and dist\

rem Keep in sync with kAppVersion in src\core.h and the two .rc files.
set "VER=4.1.1"

if /I "%~1"=="clean" (
    if exist "out" rmdir /s /q "out"
    if exist "dist" rmdir /s /q "dist"
    echo Cleaned.
    goto :eof
)

if /I "%~1"=="release" (
    call "%~f0" all
    if errorlevel 1 exit /b 1
    powershell -NoProfile -ExecutionPolicy Bypass -File "scripts\package-release.ps1" -Version "%VER%"
    if errorlevel 1 exit /b 1
    goto :eof
)

set "CRT=%~1"
if "%CRT%"=="" set "CRT=static"
set "APP=%~2"
if "%APP%"=="" set "APP=all"

rem courtesy: "build.bat gui" / "build.bat nogui" still mean the static build
if /I "%CRT%"=="gui"   if "%APP%"=="all" (set "CRT=static" & set "APP=gui")
if /I "%CRT%"=="nogui" if "%APP%"=="all" (set "CRT=static" & set "APP=nogui")

rem loop over the two runtimes
if /I "%CRT%"=="all" (
    call "%~f0" static %APP%
    if errorlevel 1 exit /b 1
    call "%~f0" dynamic %APP%
    if errorlevel 1 exit /b 1
    goto :eof
)

rem loop over the two apps
if /I "%APP%"=="all" (
    call "%~f0" %CRT% gui
    if errorlevel 1 exit /b 1
    call "%~f0" %CRT% nogui
    if errorlevel 1 exit /b 1
    goto :eof
)

if /I not "%CRT%"=="static" if /I not "%CRT%"=="dynamic" (
    echo ERROR: unknown runtime "%CRT%".
    echo Usage: build.bat [static^|dynamic^|all^|release^|clean] [gui^|nogui]
    exit /b 1
)

if /I not "%APP%"=="gui" if /I not "%APP%"=="nogui" (
    echo ERROR: unknown app "%APP%".
    echo Usage: build.bat [static^|dynamic^|all^|release^|clean] [gui^|nogui]
    exit /b 1
)

rem sources per app
if /I "%APP%"=="gui" (
    set "NAME=InfluShield.exe"
    set "RC=src\res\InfluShield.rc"
    set "SRC=src\gui\main.cpp src\gui\window.cpp src\gui\ui_common.cpp src\gui\ui_tabs.cpp src\gui\actions.cpp src\core\core.cpp src\core\control.cpp src\core\detection.cpp src\core\overlay_render.cpp src\core\overlay_style.cpp src\core\protection.cpp"
) else (
    set "NAME=InfluShield-NoGUI.exe"
    set "RC=src\res\InfluShieldNoGui.rc"
    set "SRC=src\nogui\main.cpp src\nogui\tray.cpp src\core\core.cpp src\core\control.cpp src\core\detection.cpp src\core\overlay_render.cpp src\core\overlay_style.cpp src\core\protection.cpp"
)

set "OUTDIR=out\%CRT%"
set "OUT=%OUTDIR%\%NAME%"
set "OBJ=out\obj\%CRT%\%APP%"
set "INC=/Isrc /Isrc\core /Isrc\gui /Isrc\nogui"

echo Building %OUT% ...

if not exist "%OUTDIR%" mkdir "%OUTDIR%"
if not exist "%OBJ%" mkdir "%OBJ%"

rem compiler
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if exist "%VSWHERE%" (
    for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -property installationPath`) do (
        set "VSPATH=%%i"
    )
)

if defined VSPATH if exist "!VSPATH!\VC\Auxiliary\Build\vcvars64.bat" (
    echo [1/3] Visual Studio: !VSPATH!

    rem /MT is the static runtime, /MD the dynamic one.
    set "RTLIB=/MT"
    if /I "%CRT%"=="dynamic" set "RTLIB=/MD"

    call "!VSPATH!\VC\Auxiliary\Build\vcvars64.bat" >nul

    echo [2/3] Compiling resources...
    rc /nologo /I src\res /fo "%OBJ%\res.res" %RC%
    if errorlevel 1 (
        echo ERROR: resource compilation failed.
        exit /b 1
    )

    echo [3/3] Compiling with cl.exe, runtime !RTLIB!
    cl /nologo /utf-8 /std:c++17 /O2 !RTLIB! /EHsc /DUNICODE /D_UNICODE /DWIN32_LEAN_AND_MEAN ^
        %INC% %SRC% ^
        /Fe:"%OUT%" ^
        /Fo:"%OBJ%\\" ^
        /link /SUBSYSTEM:WINDOWS /MANIFEST:NO "%OBJ%\res.res" ^
        user32.lib gdi32.lib gdiplus.lib dwmapi.lib comdlg32.lib shell32.lib
    if errorlevel 1 (
        echo ERROR: compilation failed.
        exit /b 1
    )
    goto :ok
)

where g++ >nul 2>nul
if %errorlevel% neq 0 (
    echo ERROR: no compiler found.
    echo Run build.bat with Visual Studio ^(x64^) or MinGW-w64 g++ in PATH.
    exit /b 1
)

echo [1/2] Found g++.
echo [2/2] Compiling...

rem optional version info/manifest, only when windres is available
set "RES="
where windres >nul 2>nul
if not errorlevel 1 (
    windres -i %RC% -o "%OBJ%\res.res" --include-dir src\res ^
        --input-format=rc --output-format=coff >nul 2>nul
    if not errorlevel 1 set "RES=%OBJ%\res.res"
)

rem static links the runtime in, dynamic expects the MinGW runtime DLLs next to the exe.
set "LINKSTATIC=-static-libgcc -static-libstdc++ -static"
if /I "%CRT%"=="dynamic" set "LINKSTATIC="

g++ -std=c++17 -O2 -municode -mwindows ^
    -DUNICODE -D_UNICODE -DWIN32_LEAN_AND_MEAN ^
    -Isrc -Isrc/core -Isrc/gui -Isrc/nogui ^
    %SRC% %RES% -o "%OUT%" ^
    -lgdiplus -ldwmapi -lgdi32 -luser32 -lcomdlg32 -lshell32 ^
    !LINKSTATIC!
if errorlevel 1 (
    echo ERROR: compilation failed.
    exit /b 1
)

if /I "%CRT%"=="dynamic" (
    echo Copying the MinGW runtime DLLs next to the exe...
    for %%D in (libstdc++-6.dll libgcc_s_seh-1.dll libwinpthread-1.dll) do (
        for /f "delims=" %%P in ('g++ -print-file-name=%%D') do (
            if exist "%%P" copy /y "%%P" "%OUTDIR%\" >nul
        )
    )
)

:ok
echo.
echo DONE: %OUT%
for %%F in ("%OUT%") do echo Size: %%~zF bytes
endlocal
