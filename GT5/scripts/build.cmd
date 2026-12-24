@echo off
REM Configure + build with clang-cl + Ninja: Visual Studio's, inside its x64 environment, or without Visual
REM Studio the portable tools from get-toolchain.ps1 (in the gt5-recomp folder).
REM Usage: scripts\build.cmd [target ...]   (GT5_JOBS sets the parallel jobs; GT5_TOOLCHAIN=<folder> uses
REM get-toolchain.ps1's tools in that folder even when Visual Studio is there)
REM Not %CL%: both cl and clang-cl read that variable as extra command-line options.
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
set "PATH=%PATH%;%ProgramFiles(x86)%\Microsoft Visual Studio\Installer"
set "TOOLARGS="
set "TC=%GT5_TOOLCHAIN%"
if defined GT5_TOOLCHAIN goto portable
REM Visual Studio: 2022 Community where it usually is, else the newest edition vswhere finds that has the
REM Clang tools (Professional, Enterprise, Build Tools, newer versions). Each must have both clang-cl and
REM vcvars64.bat: a folder left behind by an uninstall (or a half-finished install) can keep clang-cl
REM without vcvars64.bat, and calling that stopped the build with "The system cannot find the path
REM specified" (#35).
set "VS=%ProgramFiles%\Microsoft Visual Studio\2022\Community"
if exist "%VS%\VC\Tools\Llvm\x64\bin\clang-cl.exe" if exist "%VS%\VC\Auxiliary\Build\vcvars64.bat" goto have_vs
set "VS="
if exist "%VSWHERE%" for /f "usebackq delims=" %%i in (`"%VSWHERE%" -sort -products * -requires Microsoft.VisualStudio.Component.VC.Llvm.Clang -property installationPath`) do if not defined VS if exist "%%i\VC\Tools\Llvm\x64\bin\clang-cl.exe" if exist "%%i\VC\Auxiliary\Build\vcvars64.bat" set "VS=%%i"
if not defined VS goto no_vs
:have_vs
echo Building with the Visual Studio in "%VS%"
call "%VS%\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
REM The Windows SDK (kernel32.lib and the other Windows libraries): vcvars64.bat puts its folder in LIB
REM when it is installed. A Visual Studio without it stopped at CMake's first test with "could not open
REM 'kernel32.lib'" (#35).
for %%L in (kernel32.lib) do if "%%~$LIB:L"=="" goto no_sdk
set "CLANGCL=%VS:\=/%/VC/Tools/Llvm/x64/bin/clang-cl.exe"
:configure
REM add_vulkan.ps1 builds SDL2 and glslang with this same compiler: it asks for the environment alone.
if defined GT5_ENV_ONLY exit /b 0
REM A build folder set up with a compiler that's gone (Visual Studio uninstalled for the portable tools,
REM say) is set up again from scratch.
set "OLDCC="
if exist "%~dp0..\build\CMakeCache.txt" for /f "tokens=1,* delims==" %%a in ('findstr /b /c:"CMAKE_CXX_COMPILER:" "%~dp0..\build\CMakeCache.txt"') do set "OLDCC=%%b"
set "FRESH="
if defined OLDCC if not exist "%OLDCC%" set "FRESH=--fresh"
REM So is a build folder whose install was moved or copied (to an SSD, another drive): CMake keeps the build
REM folder's full path and won't build anywhere else, so the game is compiled once more here. A file put in
REM this build folder that the recorded path doesn't show means the recorded one is another folder (this works
REM whatever the letter case, slashes or links in the two paths).
set "OLDDIR="
set "MOVED="
if exist "%~dp0..\build\CMakeCache.txt" for /f "tokens=1,* delims==" %%a in ('findstr /b /c:"CMAKE_CACHEFILE_DIR:INTERNAL=" "%~dp0..\build\CMakeCache.txt"') do set "OLDDIR=%%b"
if defined OLDDIR set "OLDDIR=%OLDDIR:/=\%"
if defined OLDDIR echo here>"%~dp0..\build\gt5-here.tmp"
if defined OLDDIR if not exist "%OLDDIR%\gt5-here.tmp" set "MOVED=1"
if defined OLDDIR del "%~dp0..\build\gt5-here.tmp" 2>nul
if defined MOVED set "FRESH=--fresh"
if defined MOVED echo This folder was moved or copied: setting the build up again here, then building everything once more.
if defined FRESH del "%~dp0..\build\build.ninja" 2>nul
REM The processor the game code is built for (GT5_CPU in CMakeLists.txt): this PC's, which scripts\cpu_level.ps1
REM asks the compiler for, unless GT5_CPU is set already (set GT5_CPU=avx, say, to choose one). A build folder
REM made for another one is set up again, and its game code compiled once more.
if not defined GT5_CPU for /f %%c in ('powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0cpu_level.ps1" "%CLANGCL%"') do set "GT5_CPU=%%c"
if "%GT5_CPU%"=="old" goto old_cpu
if not defined GT5_CPU set "GT5_CPU=avx2"
if not "%GT5_CPU%"=="avx2" echo Building the game code for a processor without AVX2 (level %GT5_CPU%).
set "OLDCPU="
if exist "%~dp0..\build\CMakeCache.txt" for /f "tokens=1,* delims==" %%a in ('findstr /b /c:"GT5_CPU:STRING=" "%~dp0..\build\CMakeCache.txt"') do set "OLDCPU=%%b"
if not "%OLDCPU%"=="%GT5_CPU%" del "%~dp0..\build\build.ninja" 2>nul
if not exist "%~dp0..\build\build.ninja" (
  cmake %FRESH% -S "%~dp0.." -B "%~dp0..\build" -G Ninja ^
    -DCMAKE_BUILD_TYPE=Release ^
    "-DCMAKE_C_COMPILER=%CLANGCL%" ^
    "-DCMAKE_CXX_COMPILER=%CLANGCL%" "-DGT5_CPU=%GT5_CPU%" %TOOLARGS% || exit /b 1
)
REM GT5_HEAVY_JOBS=auto or a number (opt-in, off when unset): the lifted PPU files get a job pool of their own
REM (GT5_HEAVY_JOBS in CMakeLists.txt) and the other files the memory that is left (scripts\jobs_plan.ps1 prints
REM both counts). The build folder is told when the pool's depth changes; turning it on or off compiles the lifted
REM files once.
set "HEAVY=0"
set "PLANJOBS="
if defined GT5_HEAVY_JOBS for /f "tokens=1,2" %%a in ('powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0jobs_plan.ps1" -Heavy "%GT5_HEAVY_JOBS%"') do set "PLANJOBS=%%a" & set "HEAVY=%%b"
set "OLDHEAVY=0"
if exist "%~dp0..\build\CMakeCache.txt" for /f "tokens=1,* delims==" %%a in ('findstr /b /c:"GT5_HEAVY_JOBS:STRING=" "%~dp0..\build\CMakeCache.txt"') do set "OLDHEAVY=%%b"
if not "%OLDHEAVY%"=="%HEAVY%" cmake -S "%~dp0.." -B "%~dp0..\build" "-DGT5_HEAVY_JOBS=%HEAVY%" || exit /b 1
if "%GT5_JOBS%"=="" if not "%HEAVY%"=="0" if not "%PLANJOBS%"=="0" set "GT5_JOBS=%PLANJOBS%"
REM Parallel jobs: one per thread, but at most one per 2 GB of RAM (the largest generated files need
REM about 1 GB each to compile, and running out of memory fails the build).
if not "%GT5_JOBS%"=="" goto have_jobs
set GT5_JOBS=%NUMBER_OF_PROCESSORS%
for /f %%m in ('powershell -NoProfile -Command "[math]::Max(1, [int][math]::Floor((Get-CimInstance Win32_ComputerSystem).TotalPhysicalMemory / 2GB))"') do set RAMJOBS=%%m
if defined RAMJOBS if %RAMJOBS% LSS %GT5_JOBS% set GT5_JOBS=%RAMJOBS%
:have_jobs
REM The build itself, with recovery from a crashed or damaged compile: scripts\build_run.ps1.
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0build_run.ps1" -Jobs %GT5_JOBS% %*
exit /b %ERRORLEVEL%

:no_vs
REM No Visual Studio: get-toolchain.ps1's tools, in the folder it recorded, else tools\toolchain, else "toolchain"
REM next to the gt5-recomp folder.
set "TC="
if exist "%~dp0..\..\.gt5\toolchain-path.txt" set /p TC=<"%~dp0..\..\.gt5\toolchain-path.txt"
if defined TC if exist "%TC%\gt5-toolchain.txt" goto portable
set "TC=%~dp0..\..\tools\toolchain"
if exist "%TC%\gt5-toolchain.txt" goto portable
set "TC=%~dp0..\..\..\toolchain"
if exist "%TC%\gt5-toolchain.txt" goto portable
echo Visual Studio with "Desktop development with C++" and "C++ Clang tools for Windows" was not found,
echo and neither were the portable tools from get-toolchain.ps1. (A Visual Studio folder with clang-cl.exe
echo but no VC\Auxiliary\Build\vcvars64.bat is incomplete: repair it in the Visual Studio Installer.)
echo Install them with the Visual Studio Installer (see Requirements in README.md), or, to keep C: free,
echo run get-toolchain.ps1 in the gt5-recomp folder. Then run this again.
exit /b 1

:old_cpu
echo This PC's processor is too old for the game: it needs SSE4.2, which Intel processors have from 2008 on
echo and AMD ones from 2011 on.
exit /b 1

:no_sdk
REM get-toolchain.ps1's tools bring their own Windows SDK: use them when they're there.
set "TC="
if exist "%~dp0..\..\.gt5\toolchain-path.txt" set /p TC=<"%~dp0..\..\.gt5\toolchain-path.txt"
if defined TC if exist "%TC%\gt5-toolchain.txt" goto portable
set "TC=%~dp0..\..\tools\toolchain"
if exist "%TC%\gt5-toolchain.txt" goto portable
set "TC=%~dp0..\..\..\toolchain"
if exist "%TC%\gt5-toolchain.txt" goto portable
echo The Visual Studio in "%VS%" has no Windows SDK: kernel32.lib and the other Windows libraries
echo the build links with. Add it in the Visual Studio Installer: Modify, Individual components, tick
echo "Windows 11 SDK" (any version), then run this again. GT5-Installer.bat adds it by itself.
exit /b 1

:portable
REM get-toolchain.ps1's folder: LLVM, CMake and Ninja, and portable-msvc.py's MSVC libraries and Windows SDK.
REM This sets up by hand what vcvars64.bat would: INCLUDE, LIB and PATH (and VCToolsInstallDir, from which
REM clang-cl takes the MSVC version it presents as).
for %%i in ("%TC%") do set "TC=%%~fi"
if not exist "%TC%\gt5-toolchain.txt" goto bad_toolchain
set "MSVC="
for /d %%d in ("%TC%\msvc\VC\Tools\MSVC\*") do set "MSVC=%%~fd"
set "SDKVER="
for /d %%d in ("%TC%\msvc\Windows Kits\10\Lib\*") do set "SDKVER=%%~nxd"
set "SDK=%TC%\msvc\Windows Kits\10"
if not defined MSVC goto bad_toolchain
if not defined SDKVER goto bad_toolchain
if not exist "%TC%\llvm\bin\clang-cl.exe" goto bad_toolchain
set "VCToolsInstallDir=%MSVC%\"
set "INCLUDE=%MSVC%\include;%SDK%\Include\%SDKVER%\ucrt;%SDK%\Include\%SDKVER%\shared;%SDK%\Include\%SDKVER%\um;%SDK%\Include\%SDKVER%\winrt;%SDK%\Include\%SDKVER%\cppwinrt"
set "LIB=%MSVC%\lib\x64;%SDK%\Lib\%SDKVER%\ucrt\x64;%SDK%\Lib\%SDKVER%\um\x64"
set "PATH=%TC%\llvm\bin;%TC%\cmake\bin;%TC%\ninja;%SDK%\bin\%SDKVER%\x64;%PATH%"
set "CLANGCL=%TC:\=/%/llvm/bin/clang-cl.exe"
set TOOLARGS="-DCMAKE_LINKER=%TC:\=/%/llvm/bin/lld-link.exe" "-DCMAKE_RC_COMPILER=%SDK:\=/%/bin/%SDKVER%/x64/rc.exe" "-DCMAKE_MT=%SDK:\=/%/bin/%SDKVER%/x64/mt.exe"
echo Building with the portable tools in "%TC%"...
goto configure
:bad_toolchain
echo The portable tools in "%TC%" are missing or unfinished. Run get-toolchain.ps1 in the gt5-recomp folder again.
exit /b 1
