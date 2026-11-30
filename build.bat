@echo off
setlocal enabledelayedexpansion
chcp 65001 >nul

set "OUT=InfluShield.exe"

if /I "%~1"=="clean" (
    if exist "build" rmdir /s /q "build"
    if exist "%OUT%" del /q "%OUT%"
    echo Cleaned.
    goto :eof
)

if not exist "build" mkdir "build"

set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if exist "%VSWHERE%" (
    for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -property installationPath`) do (
        set "VSPATH=%%i"
    )
)

if defined VSPATH if exist "!VSPATH!\VC\Auxiliary\Build\vcvars64.bat" (
    echo [1/3] Visual Studio: !VSPATH!
    call "!VSPATH!\VC\Auxiliary\Build\vcvars64.bat" >nul

    echo [2/3] Compiling resources...
    rc /nologo /fo "build\InfluShield.res" src\InfluShield.rc
    if errorlevel 1 (
        echo ERROR: resource compilation failed.
        exit /b 1
    )

    echo [3/3] Compiling with cl.exe...
    cl /nologo /utf-8 /std:c++17 /O2 /MT /EHsc /DUNICODE /D_UNICODE /DWIN32_LEAN_AND_MEAN ^
        src\*.cpp ^
        /Fe:"%OUT%" ^
        /Fo:"build\\" ^
        /link /SUBSYSTEM:WINDOWS /MANIFEST:NO "build\InfluShield.res" ^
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
    windres -i src\InfluShield.rc -o build\InfluShield.res --include-dir . --input-format=rc --output-format=coff >nul 2>nul
    if not errorlevel 1 set "RES=build\InfluShield.res"
)

g++ -std=c++17 -O2 -municode -mwindows ^
    -DUNICODE -D_UNICODE -DWIN32_LEAN_AND_MEAN ^
    src\*.cpp %RES% -o "%OUT%" ^
    -lgdiplus -ldwmapi -lgdi32 -luser32 -lcomdlg32 -lshell32 ^
    -static-libgcc -static-libstdc++ -static
if errorlevel 1 (
    echo ERROR: compilation failed.
    exit /b 1
)

:ok
echo.
echo DONE: %OUT%
for %%F in ("%OUT%") do echo Size: %%~zF bytes
endlocal
