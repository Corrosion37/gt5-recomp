@echo off
REM Settings: settings.bat, written by the launcher and the F1 menu. All of them: docs\SETTINGS.md
set "HERE=%~dp0"
set "PS3_VFS_ROOT=%HERE%vfs"
set "PS3_HDD0_ROOT=%HERE%hdd0"
set "PS3_HDD1_ROOT=%HERE%hdd1"
set "RSX_LIVE_DRAW=1"
set "PS3_TITLE=Gran Turismo 5"
set "PS3_VERBOSE=0"
set "PS3_DEV_FLASH=%HERE%dev_flash"
REM How the PS3's helper processors share their work
set "SPU_DMA_REPEAT_SECS=100000"
set "SPURS_EXTRA_SPUS=2"
set "GCM_PARK_GRACE_MS=600000"
REM What a new install starts with
set "PAD_BACKGROUND=1"
set "PS3_ASPECT=auto"
set "PS3_VIDEO_MODE=1080"
set "PS3_SKIP_INTRO=once"
REM DLC: read as a PS3 does, signed in without a connection when some is installed
set "PS3_EDAT_STRICT=1"
for /d %%G in ("%PS3_HDD0_ROOT%\game\*") do if exist "%%G\USRDIR\vou\*.edat" set "PS3_NP_SIGNED_IN=1"
REM Save sync, where it is on. The launcher has done it already when it starts this
if not exist "%HERE%save_sync\sync.json" goto sync_done
if "%GT5_SYNCED%"=="1" goto sync_done
"%HERE%..\venv\Scripts\python.exe" "%HERE%scripts\save_sync.py" before
if "%errorlevel%"=="3" exit /b 0
if "%errorlevel%"=="4" exit /b 1
:sync_done
REM settings.bat wins over the lines above (it is UTF-8)
chcp 65001 >nul 2>nul
if exist "%HERE%settings.bat" call "%HERE%settings.bat"
REM LAN play
if not "%GT5_LAN%"=="1" goto lan_set
if "%GT5_LAN_IP%"=="" goto lan_set
set "PS3_NET_ONLINE=1"
set "PS3_NET_BIND_IP=%GT5_LAN_IP%"
set "PS3_NET_PEERS=%GT5_LAN_PEERS%"
set "PS3_NET_PASSWORD=%GT5_LAN_PASSWORD%"
set "PS3_NP_SIGNED_IN=1"
if not "%GT5_LAN_ID%"=="" set "PS3_NP_ONLINE_ID=%GT5_LAN_ID%"
if "%PS3_NP_ONLINE_ID%"=="" for /f "tokens=4 delims=." %%N in ("%GT5_LAN_IP%") do set "PS3_NP_ONLINE_ID=Player-%%N"
if "%PS3_ARGV%"=="" (set "PS3_ARGV=lanmode") else (set "PS3_ARGV=%PS3_ARGV%;lanmode")
:lan_set
REM Vulkan
if /i not "%GT5_RENDERER%"=="vulkan" goto renderer_set
if not exist "%HERE%build\SDL2.dll" goto renderer_set
set "RSX_LIVE_DRAW="
set "PS3RECOMP_VK_WINDOW=1"
set "PS3RECOMP_VK_GUEST_PROGRAMS=1"
set "VK_DRAW_BATCH=1"
set "PS3RECOMP_VK_ASYNC_SHADERS=1"
set "PS3RECOMP_VK_NO_READBACK=1"
set "PS3RECOMP_SPIRV_CACHE=%HERE%shadercache"
set "LD_SKIP_EMPTY_PRESENT=0"
if not exist "%HERE%shadercache" mkdir "%HERE%shadercache"
:renderer_set
if not exist "%HERE%hdd0" mkdir "%HERE%hdd0"
if not exist "%HERE%hdd1" mkdir "%HERE%hdd1"
if not exist "%HERE%logs" mkdir "%HERE%logs"
cd /d "%HERE%"
REM Another game of this install still runs: its window comes to the front, or it is ended when the player says so
if exist "%HERE%hdd1\gt5.lock" "%HERE%build\gt5.exe" --alone
if "%errorlevel%"=="23" exit /b 23
REM The save goes to the shared folder once the game has closed
if exist "%HERE%save_sync\sync.json" start "" /b "%HERE%..\venv\Scripts\pythonw.exe" "%HERE%scripts\save_sync.py" after
REM The log of the last run stays for a report
if exist "%HERE%logs\play.err" copy /y "%HERE%logs\play.err" "%HERE%logs\play.prev.err" >nul
"%HERE%build\gt5.exe" "%HERE%input\EBOOT.elf" > "%HERE%logs\play.out" 2> "%HERE%logs\play.err"
