@echo off
REM Local Windows build helper for DualSone.
REM Loads the MSVC x64 environment, then configures (if needed) and builds.
REM
REM   build_win.bat                 -> configure + build all targets
REM   build_win.bat --configure     -> configure only

setlocal

REM Inside a Visual Studio developer prompt the environment is already there; otherwise find the newest
REM Visual Studio with the C++ x64 tools through vswhere (installed with Visual Studio 2017 and later).
if defined VCINSTALLDIR goto :env_ready
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" (
    echo [ERROR] vswhere.exe not found: install Visual Studio 2019 or later with "Desktop development with C++".
    exit /b 1
)
set "VSINSTALL="
for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSINSTALL=%%i"
if not defined VSINSTALL (
    echo [ERROR] No Visual Studio with the C++ x64 tools found.
    exit /b 1
)
call "%VSINSTALL%\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 (
    echo [ERROR] Failed to initialise the MSVC environment from %VSINSTALL%.
    exit /b 1
)
:env_ready

if not exist "build\CMakeCache.txt" (
    echo [DualSone] Configuring...
    cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
    if errorlevel 1 exit /b 1
)

if /i "%~1"=="--configure" exit /b 0

echo [DualSone] Building all targets...
cmake --build build --config Release

exit /b %errorlevel%
