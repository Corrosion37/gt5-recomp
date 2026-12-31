# Gran Turismo 5 recomp: the Linux (x86-64) build.
#
# A separate project from GT5/CMakeLists.txt (the Windows build), so nothing here can change the
# Windows exe. It builds the same sources -- the lifted PPU code, the lifted SPU images, the boot
# harness and the ps3recomp runtime -- into one program, GT5/build-linux/gt5, which play.sh starts.
#
# Rendering: the runtime's Vulkan backend and its register-file draw engine, the same renderer as
# the Android port (the Direct3D 12 renderer the Windows build uses is Windows-only). Window,
# keyboard, controllers and sound: SDL2. Movies and music: the system's FFmpeg, loaded at run time.
#
# setup.sh configures and builds this; by hand:
#   cmake -S GT5/linux -B GT5/build-linux -G Ninja -DCMAKE_BUILD_TYPE=Release \
#         -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++
#   cmake --build GT5/build-linux
cmake_minimum_required(VERSION 3.20)
project(gt5_linux LANGUAGES C CXX)

if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux" OR ANDROID)
    message(FATAL_ERROR "GT5/linux is the Linux build. Windows: GT5/CMakeLists.txt (setup.ps1). Android: GT5/android.")
endif()
if(NOT CMAKE_C_COMPILER_ID MATCHES "Clang" OR NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    message(FATAL_ERROR "The game code needs Clang (the SPU code's tail calls are a Clang feature). "
        "Install clang and configure with -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ (setup.sh does).")
endif()
if(NOT CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64|AMD64|amd64")
    message(FATAL_ERROR "Only x86-64 Linux is supported so far (this is ${CMAKE_SYSTEM_PROCESSOR}).")
endif()
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

get_filename_component(GT5_DIR "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)
set(PS3RECOMP_DIR "${GT5_DIR}/../ps3recomp" CACHE PATH "ps3recomp checkout")
get_filename_component(PS3RECOMP_DIR "${PS3RECOMP_DIR}" ABSOLUTE)
set(RECOMP_DIR "${GT5_DIR}/generated")
set(SPU_DIR "${GT5_DIR}/spu")

# GT5_CHECK_ONLY=ON: the hand-written code checked without the game (GT5/linux/check_build.sh; the share repository runs
# it on every push, .github/workflows/linux-build.yml). In place of the game's lifted code: the runtime's smoke title
# (tools/make_smoke_elf.py writes a stand-in ppu_recomp.h from the lifter's own preamble, and
# runtime/ppu/tests/smoke/smoke_recomp.c is its program); the table of the runtime's functions is made here the way
# setup.sh's lift makes it (tools/gen_hle_nids.py --all). The rest is a player's build, compiled and linked, so a
# function only the Windows build defines (GitHub #112) or a source only the Windows list has (#97) stops here first.
# Left out: the lifted code, the SPU jobs and their native functions, the mods' generated file (all made from the
# player's game). The program it links is not for playing.
option(GT5_CHECK_ONLY "the hand-written sources compiled and linked without game data (check_build.sh)" OFF)
if(GT5_CHECK_ONLY)
    find_package(Python3 COMPONENTS Interpreter REQUIRED)
    set(RECOMP_DIR "${CMAKE_BINARY_DIR}/check_recomp")
    set(SPU_DIR "${CMAKE_BINARY_DIR}/check_no_spu")
    set(GT5_CHECK_NIDS "${CMAKE_BINARY_DIR}/check_nids/ppu_hle_nids.cpp")
    file(MAKE_DIRECTORY "${RECOMP_DIR}" "${CMAKE_BINARY_DIR}/check_nids")
    execute_process(COMMAND "${Python3_EXECUTABLE}" "${PS3RECOMP_DIR}/tools/make_smoke_elf.py"
                            --out "${RECOMP_DIR}/smoke.elf" --header "${RECOMP_DIR}/ppu_recomp.h"
                    RESULT_VARIABLE _chk_rc)
    if(NOT _chk_rc EQUAL 0 OR NOT EXISTS "${RECOMP_DIR}/ppu_recomp.h")
        message(FATAL_ERROR "GT5_CHECK_ONLY: ${PS3RECOMP_DIR}/tools/make_smoke_elf.py made no ppu_recomp.h")
    endif()
    execute_process(COMMAND "${Python3_EXECUTABLE}" "${PS3RECOMP_DIR}/tools/gen_hle_nids.py"
                            --out "${GT5_CHECK_NIDS}" --all
                    RESULT_VARIABLE _chk_rc)
    if(NOT _chk_rc EQUAL 0 OR NOT EXISTS "${GT5_CHECK_NIDS}")
        message(FATAL_ERROR "GT5_CHECK_ONLY: ${PS3RECOMP_DIR}/tools/gen_hle_nids.py made no function table")
    endif()
    # The sources the Windows build compiles that this list leaves out on purpose (ship.ps1's $notOnLinux; those that
    # GT5_LINUX_DETAIL brings are named below): any other src/gt5_*.cpp of GT5/CMakeLists.txt missing here stops the check.
    set(GT5_WINDOWS_ONLY gt5_shaderahead.cpp gt5_cpuline.cpp gt5_volread.cpp gt5_rigstate.cpp gt5_texcars.cpp gt5_highlights.cpp)
    if(EXISTS "${GT5_DIR}/CMakeLists.txt")
        file(READ "${GT5_DIR}/CMakeLists.txt" _chk_win)
        file(READ "${CMAKE_CURRENT_SOURCE_DIR}/CMakeLists.txt" _chk_lin)
        string(REGEX MATCHALL "src/gt5_[A-Za-z0-9_]+\\.cpp" _chk_srcs "${_chk_win}")
        list(REMOVE_DUPLICATES _chk_srcs)
        set(_chk_missing "")
        foreach(_s ${_chk_srcs})
            string(REPLACE "src/" "" _n "${_s}")
            string(FIND "${_chk_lin}" "${_s}" _at)
            if(_at EQUAL -1 AND NOT _n IN_LIST GT5_WINDOWS_ONLY)
                list(APPEND _chk_missing "${_n}")
            endif()
        endforeach()
        if(_chk_missing)
            message(FATAL_ERROR "GT5/CMakeLists.txt builds ${_chk_missing}, which this list neither builds nor names as "
                "Windows-only (GT5_WINDOWS_ONLY here, $notOnLinux in ship.ps1): add each to one of them.")
        endif()
    endif()
    message(STATUS "Check only:      no game data; the runtime's smoke title stands in for the lifted code")
endif()

if(NOT EXISTS "${RECOMP_DIR}/ppu_recomp.h")
    message(FATAL_ERROR "No ppu_recomp.h in ${RECOMP_DIR}. Run setup.sh first: it generates the game code from your EBOOT.elf.")
endif()

find_package(SDL2 REQUIRED)

# The renderer: Vulkan. libvulkan is loaded at run time, so only the headers are needed here
# (Debian/Ubuntu: libvulkan-dev). glslang turns the game's shaders into SPIR-V (glslang-dev).
set(PS3RECOMP_RSX_VULKAN ON CACHE BOOL "" FORCE)
find_package(glslang CONFIG QUIET)
if(NOT glslang_FOUND)
    message(FATAL_ERROR "glslang not found: it turns the game's shaders into Vulkan's. "
        "Debian/Ubuntu/Mint: sudo apt install glslang-dev glslang-tools. Fedora: glslang-devel. Arch: glslang.")
endif()

# FFmpeg (movies, and the ATRAC3plus music some loading screens wait for), loaded at run time from
# the system's libavcodec. Its headers decide which libavcodec.so.N the game opens. 6.1 or newer.
find_path(GT5_FFMPEG_INCLUDE_DIR libavcodec/avcodec.h PATH_SUFFIXES ffmpeg)
if(NOT GT5_FFMPEG_INCLUDE_DIR)
    message(FATAL_ERROR "FFmpeg's headers were not found. Debian/Ubuntu/Mint: sudo apt install libavcodec-dev. "
        "Fedora: ffmpeg-free-devel (or ffmpeg-devel from RPM Fusion). Arch: ffmpeg.")
endif()
include(CheckSymbolExists)
set(CMAKE_REQUIRED_INCLUDES "${GT5_FFMPEG_INCLUDE_DIR}")
check_symbol_exists(AV_FRAME_FLAG_KEY "libavutil/frame.h" GT5_FFMPEG_61)
unset(CMAKE_REQUIRED_INCLUDES)
if(NOT GT5_FFMPEG_61)
    message(FATAL_ERROR "FFmpeg in ${GT5_FFMPEG_INCLUDE_DIR} is older than 6.1. The game needs 6.1 or newer "
        "(Ubuntu 24.04 / Mint 22 / Debian 13 and later have it).")
endif()
set(PS3RECOMP_FFMPEG_RUNTIME ON CACHE BOOL "" FORCE)
set(PS3RECOMP_FFMPEG_INCLUDE_DIR "${GT5_FFMPEG_INCLUDE_DIR}" CACHE PATH "" FORCE)

add_subdirectory("${PS3RECOMP_DIR}" "${CMAKE_BINARY_DIR}/ps3recomp_sdk" EXCLUDE_FROM_ALL)

file(GLOB RECOMP_SOURCES CONFIGURE_DEPENDS "${RECOMP_DIR}/*.cpp")
list(LENGTH RECOMP_SOURCES RECOMP_SOURCE_COUNT)
message(STATUS "Lifted sources:  ${RECOMP_SOURCE_COUNT} file(s)")
option(GT5_PPU_NATIVE "build-time hooks and native PPU functions (src/native/ppu_natives.txt)" OFF)
include("${GT5_DIR}/cmake/ppu_fast.cmake")
if(NOT GT5_CHECK_ONLY)
    set(_gt5_hooks "")
    if(GT5_PPU_NATIVE)
        set(_gt5_hooks "${GT5_DIR}/src/native/ppu_natives.txt")
    endif()
    gt5_ppu_fast(RECOMP_SOURCES "${GT5_DIR}" "${_gt5_hooks}")
endif()

set(HLE_NID_TABLE "${GT5_DIR}/src/gen/ppu_hle_nids.cpp")
if(GT5_CHECK_ONLY)   # the smoke title's program and the table made above (no lifted code, no lift's table)
    set(RECOMP_SOURCES "${PS3RECOMP_DIR}/runtime/ppu/tests/smoke/smoke_recomp.c")
    set(HLE_NID_TABLE "${GT5_CHECK_NIDS}")
endif()
set(PS3RECOMP_SCAFFOLD
    "${PS3RECOMP_DIR}/runtime/ppu/tests/boot_main.cpp"
    "${PS3RECOMP_DIR}/runtime/ppu/ppu_loader.cpp"
    "${PS3RECOMP_DIR}/runtime/ppu/ppu_hle.cpp"
    "${PS3RECOMP_DIR}/runtime/ppu/ppu_fs.cpp"
    "${PS3RECOMP_DIR}/runtime/ppu/ppu_sysprx.cpp"
)

set(SPU_SOURCES "")
if(EXISTS "${SPU_DIR}/sources.cmake")
    include("${SPU_DIR}/sources.cmake")
    # The list holds full paths of the folder it was written in. An install that was moved or copied since has the same
    # files in its own: those are meant (JohnnyGusta, 25 Dec 2026: v1.1.1 to v1.2.0 stopped at "Cannot find source file").
    set(_spu_here "")
    foreach(_s IN LISTS SPU_GENERATED_SOURCES)
        get_filename_component(_n "${_s}" NAME)
        get_filename_component(_d "${_s}" DIRECTORY)
        get_filename_component(_d "${_d}" NAME)
        if(EXISTS "${SPU_DIR}/${_d}/${_n}")
            set(_s "${SPU_DIR}/${_d}/${_n}")
        elseif(EXISTS "${SPU_DIR}/${_n}")
            set(_s "${SPU_DIR}/${_n}")
        endif()
        list(APPEND _spu_here "${_s}")
    endforeach()
    set(SPU_GENERATED_SOURCES ${_spu_here})
    list(APPEND SPU_SOURCES ${SPU_GENERATED_SOURCES} "${PS3RECOMP_DIR}/runtime/spu/spu_dispatch_mt.c")
endif()
file(GLOB SPU_JOB_SOURCES CONFIGURE_DEPENDS "${SPU_DIR}/jobs/*/spu_recomp.c")
if(SPU_JOB_SOURCES)
    list(APPEND SPU_SOURCES ${SPU_JOB_SOURCES} "${GT5_DIR}/src/gen/spu_jobs.c")
endif()
# Each image's any-address form (spu_lifter.py --any-address, since test build 26): every instruction
# address enterable, so the runtime never interprets an address of a known image. spu_jobs.c names
# them, so without these the link fails (GitHub #20, 23 Nov 2026). Compiled as the image's own file is.
file(GLOB SPU_ANY_SOURCES CONFIGURE_DEPENDS "${SPU_DIR}/jobs/*/spu_anyaddr.c")
if(SPU_ANY_SOURCES)
    list(APPEND SPU_SOURCES ${SPU_ANY_SOURCES})
endif()

add_executable(gt5
    "${GT5_DIR}/src/gt5_longjmp.cpp"
    "${GT5_DIR}/src/gt5_debug.cpp"
    "${GT5_DIR}/src/gt5_threadstats.cpp"
    "${GT5_DIR}/src/gt5_busy.cpp"
    "${GT5_DIR}/src/gt5_owncore.cpp"
    "${GT5_DIR}/src/gt5_squeeze.cpp"
    "${GT5_DIR}/src/gt5_timeline.cpp"
    "${GT5_DIR}/src/gt5_names.cpp"
    "${GT5_DIR}/src/gt5_widescreen.cpp"
    "${GT5_DIR}/src/gt5_cockpit.cpp"
    "${GT5_DIR}/src/gt5_headtrack.cpp"
    "${GT5_DIR}/src/gt5_hud.cpp"
    "${GT5_DIR}/src/gt5_hud_layout.cpp"
    "${GT5_DIR}/src/gt5_menufill.cpp"
    "${GT5_DIR}/src/gt5_showcar.cpp"
    "${GT5_DIR}/src/gt5_spotter.cpp"
    "${GT5_DIR}/src/gt5_passcard.cpp"
    "${GT5_DIR}/src/gt5_room.cpp"
    "${GT5_DIR}/src/gt5_party.cpp"
    "${GT5_DIR}/src/gt5_splitbots.cpp"
    "${GT5_DIR}/src/gt5_chat.cpp"
    "${GT5_DIR}/src/gt5_units.cpp"
    "${GT5_DIR}/src/gt5_telemetry.cpp"
    "${GT5_DIR}/src/gt5_freecam.cpp"
    "${GT5_DIR}/src/gt5_autopilot.cpp"
    "${GT5_DIR}/src/gt5_carworkers.cpp"
    "${GT5_DIR}/src/gt5_cmdpool.cpp"
    "${GT5_DIR}/src/gt5_memroom.cpp"
    "${GT5_DIR}/src/gt5_memwatch.cpp"
    "${GT5_DIR}/src/gt5_raceroom.cpp"
    "${GT5_DIR}/src/gt5_scenery.cpp"
    "${GT5_DIR}/src/gt5_unpack.cpp"
    "${GT5_DIR}/src/gt5_modelfirst.cpp"
    "${GT5_DIR}/src/gt5_padmap.cpp"
    "${GT5_DIR}/src/gt5_glyphs.cpp"
    "${GT5_DIR}/src/gt5_moddata.cpp"
    "${GT5_DIR}/src/gt5_carstats.cpp"
    "${GT5_DIR}/src/gt5_stdcockpit.cpp"
    "${GT5_DIR}/src/gt5_headlamps.cpp"
    "${GT5_DIR}/src/gt5_cardirt.cpp"
    "${GT5_DIR}/src/gt5_chaseswing.cpp"
    "${GT5_DIR}/src/gt5_vibration.cpp"
    "${GT5_DIR}/src/gt5_grip.cpp"
    "${GT5_DIR}/src/gt5_discord.cpp"
    "${GT5_DIR}/src/gt5_dashboard.cpp"
    "${GT5_DIR}/src/gt5_lapline.cpp"
    "${GT5_DIR}/src/gt5_music.cpp"
    "${GT5_DIR}/src/gt5_mirror.cpp"
    "${GT5_DIR}/src/gt5_modfiles.cpp"
    "${GT5_DIR}/src/gt5_modevents.cpp"
    "${GT5_DIR}/src/gt5_career.cpp"
    "${GT5_DIR}/src/gt5_hardmode.cpp"
    "${GT5_DIR}/src/gt5_hardcore.cpp"
    "${GT5_DIR}/src/gt5_endurance.cpp"
    "${GT5_DIR}/src/gt5_pspcars.cpp"
    "${GT5_DIR}/src/gt5_ghostrace.cpp"
    "${GT5_DIR}/src/gt5_racecars.cpp"
    "${GT5_DIR}/src/gt5_arrayguard.cpp"
    "${GT5_DIR}/src/gt5_ehcatch.cpp"
    "${GT5_DIR}/src/gt5_lobbycar.cpp"
    "${GT5_DIR}/src/gt5_listwait.cpp"
    "${GT5_DIR}/src/gt5_ringwait.cpp"
    "${GT5_DIR}/src/gt5_guestcopy.cpp"
    "${GT5_DIR}/src/gt5_poolmarks.cpp"
    "${GT5_DIR}/src/gt5_courseroom.cpp"
    "${GT5_DIR}/src/gt5_courselive.cpp"
    "${GT5_DIR}/src/gt5_dryglass.cpp"
    "${GT5_DIR}/src/gt5_fineglass.cpp"
    "${GT5_DIR}/src/gt5_crowdsheet.cpp"
    "${GT5_DIR}/src/gt5_drivers.cpp"
    "${GT5_DIR}/src/gt5_purecall.cpp"
    "${GT5_DIR}/src/gt5_replayend.cpp"
    "${GT5_DIR}/src/gt5_sessionwait.cpp"
    "${GT5_DIR}/src/gt5_rain.cpp"
    "${GT5_DIR}/src/gt5_onemake.cpp"
    "${GT5_DIR}/src/gt5_find.cpp"
    "${GT5_DIR}/src/gt5_features.cpp"
    "${GT5_DIR}/src/gt5_savever.cpp"
    "${GT5_DIR}/src/gt5_framerate.cpp"
    "${GT5_DIR}/src/gt5_padtime.cpp"
    "${GT5_DIR}/src/gt5_loadwait.cpp"
    "${GT5_DIR}/src/gt5_ticks.cpp"
    "${GT5_DIR}/src/gt5_idlerate.cpp"   # [idle] menus at 30 fps, less work in the background (GT5_COOL)
    "${GT5_DIR}/src/gt5_highfps.cpp"
    "${GT5_DIR}/src/gt5_moves.cpp"
    "${GT5_DIR}/src/gt5_stepblend.cpp"
    "${GT5_DIR}/src/gt5_menuclock.cpp"
    "${GT5_DIR}/src/gt5_cpus.cpp"
    "${GT5_DIR}/src/gt5_sunglare.cpp"
    "${GT5_DIR}/src/gt5_glyph_art.c"
    # pthread_create with a second try at a bigger stack: SDL 2.30.0's PulseAudio thread asks for less than
    # this program's smallest and the game hung on a black screen (GitHub #20, 24 Nov 2026)
    "${CMAKE_CURRENT_SOURCE_DIR}/thread_stack.c"
    # the program's code on 2 MB pages (GT5_HUGE_CODE)
    "${CMAKE_CURRENT_SOURCE_DIR}/huge_code.c"
    ${PS3RECOMP_SCAFFOLD}
    ${HLE_NID_TABLE}
    ${RECOMP_SOURCES}
    ${SPU_SOURCES}
)
file(GLOB GT5_MOD_SOURCES CONFIGURE_DEPENDS "${GT5_DIR}/src/gen/mods.cpp")
if(GT5_MOD_SOURCES AND NOT GT5_CHECK_ONLY)
    target_sources(gt5 PRIVATE ${GT5_MOD_SOURCES})
    # GT5_SPEED=30 (Frame rate 30, the Steam Deck preset) switches the half-rate mod's pacer while the game runs, as
    # on Windows (src/gt5_framerate.cpp hands the switch to the runtime): only when the mod applies to this EBOOT.
    # Without GT5_SPEED nothing changes. Before, this file was Windows-only and GT5_SPEED did nothing here.
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${GT5_MOD_SOURCES}")
    file(STRINGS "${GT5_MOD_SOURCES}" _half_rate REGEX "int g_mod_half_rate")
    if(_half_rate)
        set_property(SOURCE "${GT5_DIR}/src/gt5_framerate.cpp" APPEND PROPERTY COMPILE_DEFINITIONS GT5_HAVE_HALF_RATE=1)
        message(STATUS "Frame rate:      60 and 30 (the half-rate mod's switch; GT5_SPEED=30)")
    else()
        message(STATUS "Frame rate:      60 only (no half-rate mod for this EBOOT)")
    endif()
endif()

# Two parts the Windows build has always had. setup.sh turns both on (since 21 Dec 2026; GT5_LINUX_FULL=0 leaves them
# out). Off here by default, for a build by hand.
# GT5_LINUX_DETAIL: the Detail settings of GT5/settings.sh (PS3_CAR_DETAIL, PS3_WORLD_DETAIL, PS3_CAR_NO_SHADOW,
#   PS3_CAR_NO_REFLECT, PS3_SHADOW_DIST / CASCADES / RATE, PS3_LIGHT_SHADOWS, PS3_NO_CROWD, PS3_NO_WINDOW_FX ...):
#   src/gt5_carlod.cpp (with gt5_shadowreach.cpp), gt5_carshadow.cpp and gt5_envshadow.cpp. With their settings unset
#   they change nothing.
#   Without them those settings do nothing on Linux. With them come automatic detail and lighter heavy tracks
#   (gt5_governor.cpp) and Watching B-Spec (gt5_bspeclight.cpp); GT5_HAVE_GOVERNOR tells the files that call them.
# GT5_PPU_NATIVE: the build-time hooks and native PPU functions of src/native/ppu_natives.txt (the block near the end).
#   Without it these do nothing on Linux: mod files that replace a game file, car-stats mods, Cars in a race and No car
#   interiors (PS3_RACE_CARS, PS3_NO_INTERIOR), No rear-view mirror, the music rows (*_KEEP, POSTRACE), the chase
#   camera's mount, the crash guards (array guard, exception catch) and the environment-map and far-shadow rates.
#   Two of its hooks are in gt5_envshadow.cpp, so it brings GT5_LINUX_DETAIL with it.
option(GT5_LINUX_DETAIL "the Detail settings (src/gt5_carlod.cpp, gt5_carshadow.cpp, gt5_envshadow.cpp)" OFF)
if(GT5_PPU_NATIVE AND NOT GT5_LINUX_DETAIL)
    message(STATUS "Detail settings: on, as GT5_PPU_NATIVE needs gt5_envshadow.cpp's hooks")
    set(GT5_LINUX_DETAIL ON)
endif()
if(GT5_LINUX_DETAIL)
    target_sources(gt5 PRIVATE
        "${GT5_DIR}/src/gt5_carlod.cpp"
        "${GT5_DIR}/src/gt5_shadowreach.cpp"   # [reach] read by gt5_carlod.cpp
        "${GT5_DIR}/src/gt5_extradetail.cpp"   # [extra] Detail distance: Automatic
        "${GT5_DIR}/src/gt5_smoke.cpp"         # [extra] smoke at the picture's own resolution
        "${GT5_DIR}/src/gt5_trees.cpp"         # [extra] trees farther away in the mirrors
        "${GT5_DIR}/src/gt5_auto.cpp"          # [auto] resolution, shadows ... on Automatic, decided while a track loads
        "${GT5_DIR}/src/gt5_autorate.cpp"      # [autorate] Frame rate: Automatic
        "${GT5_DIR}/src/gt5_carshadow.cpp"
        "${GT5_DIR}/src/gt5_governor.cpp"      # [gov] GT5_AUTO_DETAIL, [heavy] GT5_HEAVY_TRACKS
        "${GT5_DIR}/src/gt5_bspeclight.cpp"    # [bspec-light] GT5_BSPEC_LIGHT
        "${GT5_DIR}/src/gt5_envshadow.cpp")
    set_property(SOURCE "${GT5_DIR}/src/gt5_ticks.cpp" "${GT5_DIR}/src/gt5_telemetry.cpp" "${GT5_DIR}/src/gt5_modfiles.cpp"
                        "${GT5_DIR}/src/gt5_features.cpp"
                 APPEND PROPERTY COMPILE_DEFINITIONS GT5_HAVE_GOVERNOR=1)
    message(STATUS "Detail settings: built in (GT5_LINUX_DETAIL)")
endif()

# The in-game settings menu (F1, or Select + Start held for half a second), as on Windows: Dear ImGui (third_party/imgui,
# MIT, unmodified) on the Vulkan renderer, with SDL2 for the window (src/menu/gt5_menu_sdl.cpp). Its pages have the Detail
# settings' rows, so it comes with GT5_LINUX_DETAIL, which setup.sh turns on. Without it the runtime's stand-ins
# (gt5_menu_stub.c, gt5_menu_vk_stub.c) answer that there is no menu. Photo Mode's photos, the camera path
# and the video recorder are Direct3D 12's and stay out.
set(GT5_IMGUI_DIR "${GT5_DIR}/third_party/imgui")
if(GT5_LINUX_DETAIL AND EXISTS "${GT5_IMGUI_DIR}/imgui.cpp" AND EXISTS "${GT5_IMGUI_DIR}/backends/imgui_impl_vulkan.cpp")
    set(GT5_MENU_SOURCES
        "${GT5_DIR}/src/menu/gt5_menu.cpp"
        "${GT5_DIR}/src/menu/gt5_menu_ui.cpp"
        "${GT5_DIR}/src/menu/gt5_menu_vk.cpp"
        "${GT5_DIR}/src/menu/gt5_menu_sdl.cpp"
        "${GT5_DIR}/src/menu/gt5_shot_file.cpp"
        "${GT5_DIR}/src/menu/gt5_cover.cpp"
        "${GT5_DIR}/src/menu/gt5_shot_vk.cpp"
        "${GT5_DIR}/src/menu/gt5_look.cpp"
        "${GT5_DIR}/src/menu/gt5_look_files.cpp"
        "${GT5_DIR}/src/menu/gt5_menustyle.cpp"
        "${GT5_DIR}/src/menu/gt5_look_vk.cpp"
        "${GT5_DIR}/src/menu/gt5_menu_rows.cpp"
        "${GT5_DIR}/src/menu/gt5_drift_ui.cpp"
        "${GT5_DIR}/src/menu/gt5_ghostrace_ui.cpp"
        "${GT5_DIR}/src/menu/gt5_party_ui.cpp"
        "${GT5_DIR}/src/menu/gt5_binds.c"
        "${GT5_IMGUI_DIR}/imgui.cpp" "${GT5_IMGUI_DIR}/imgui_draw.cpp" "${GT5_IMGUI_DIR}/imgui_tables.cpp"
        "${GT5_IMGUI_DIR}/imgui_widgets.cpp" "${GT5_IMGUI_DIR}/backends/imgui_impl_vulkan.cpp")
    target_sources(gt5 PRIVATE ${GT5_MENU_SOURCES})
    set_property(SOURCE ${GT5_MENU_SOURCES} APPEND PROPERTY INCLUDE_DIRECTORIES
        "${GT5_IMGUI_DIR};${GT5_IMGUI_DIR}/backends;${PS3RECOMP_DIR}/runtime/settings;${PS3RECOMP_DIR}/runtime/platform;${PS3RECOMP_DIR}/libs/codec")
    set_property(SOURCE ${GT5_MENU_SOURCES} APPEND PROPERTY COMPILE_DEFINITIONS
        "VK_NO_PROTOTYPES;IMGUI_DISABLE_DEMO_WINDOWS;IMGUI_DISABLE_DEBUG_TOOLS;IMGUI_DISABLE_OBSOLETE_FUNCTIONS")
    message(STATUS "In-game menu:    on (F1, or Select + Start)")
else()
    message(STATUS "In-game menu:    off (it comes with GT5_LINUX_DETAIL and third_party/imgui)")
endif()

# SMAA (LD_AA=smaa), the game's own anti-aliasing: src/aa/gt5_smaa_vk.cpp with the lookup textures of third_party/smaa.
# Without them the runtime's stand-in (libs/video/rsx_smaa_vk_none.c) answers that there is none.
if(EXISTS "${GT5_DIR}/third_party/smaa/AreaTex.h" AND EXISTS "${GT5_DIR}/third_party/smaa/SearchTex.h")
    target_sources(gt5 PRIVATE "${GT5_DIR}/src/aa/gt5_smaa_vk.cpp")
    set_property(SOURCE "${GT5_DIR}/src/aa/gt5_smaa_vk.cpp" APPEND PROPERTY INCLUDE_DIRECTORIES "${GT5_DIR}/third_party/smaa")
    message(STATUS "Anti-aliasing:   SMAA built in")
endif()

target_include_directories(gt5 PRIVATE
    "${RECOMP_DIR}"
    "${PS3RECOMP_DIR}/include"
    "${PS3RECOMP_DIR}/runtime/ppu"
    "${PS3RECOMP_DIR}/runtime/spu"
    "${PS3RECOMP_DIR}/runtime/memory"
    "${PS3RECOMP_DIR}/runtime/syscalls"
    "${PS3RECOMP_DIR}/runtime/platform"
    "${PS3RECOMP_DIR}/libs/video"
    "${GT5_DIR}"
)
target_compile_options(gt5 PRIVATE -fno-strict-aliasing -fwrapv -Wno-everything)

# The processor the game code is built for, as in the Windows build (GT5/CMakeLists.txt, GT5_CPU): setup.sh
# picks it from /proc/cpuinfo. avx2 (the default): the flags as always; avx-fma: AMD FX Piledriver /
# Steamroller; avx: Intel Sandy / Ivy Bridge, AMD FX Bulldozer; sse42: no AVX (Pentium, Celeron, Atom, 1st
# generation Core). Same game code and results at every level; a lower level runs slower.
set(GT5_CPU "avx2" CACHE STRING "Processor level of the game code: avx2 (default), avx-fma, avx, sse42")
set_property(CACHE GT5_CPU PROPERTY STRINGS avx2 avx-fma avx sse42)
set(GT5_CPU_LEVELS_ALL sse42 avx avx-fma avx2)   # in order; the guard gets the index
# Below avx-fma there is no FMA instruction, so the game code's fma() / fmaf() (the PPU's fmadd family, the SPU's
# double fma, vmx_fmaf, native_fma.h) are the C library's, whose software path gives +0 where the instruction gives
# -0 and goes its own way under DAZ / FTZ. src/gt5_fma_fix.h, force-included at those two levels only (the generated
# files can't change), gives them the instruction's results; avx2 and avx-fma never see it.
set(GT5_FMA_FIX "-include${GT5_DIR}/src/gt5_fma_fix.h")
if(GT5_CPU STREQUAL "avx2")
    set(GT5_CPU_SPU_FLAGS "-mavx2;-mfma")
    set(GT5_CPU_PPU_FLAGS "-mavx2;-mfma;-mbmi;-mbmi2;-mmovbe;-mlzcnt;-mpopcnt")
elseif(GT5_CPU STREQUAL "avx-fma")
    set(GT5_CPU_SPU_FLAGS "-mavx;-mfma;-mpopcnt")
    set(GT5_CPU_PPU_FLAGS "-mavx;-mfma;-mpopcnt")
elseif(GT5_CPU STREQUAL "avx")
    set(GT5_CPU_SPU_FLAGS "-mavx;-mpopcnt;${GT5_FMA_FIX}")
    set(GT5_CPU_PPU_FLAGS "-mavx;-mpopcnt;${GT5_FMA_FIX}")
elseif(GT5_CPU STREQUAL "sse42")
    set(GT5_CPU_SPU_FLAGS "-msse4.2;-mpopcnt;${GT5_FMA_FIX}")
    set(GT5_CPU_PPU_FLAGS "-msse4.2;-mpopcnt;${GT5_FMA_FIX}")
else()
    message(FATAL_ERROR "GT5_CPU=${GT5_CPU}: it is avx2, avx-fma, avx or sse42.")
endif()
message(STATUS "Processor level: ${GT5_CPU}")
# The SPU interpreter (the runtime's one file with guest fused multiply-adds: spu__dfmx) gets the same fix.
if(GT5_CPU STREQUAL "avx" OR GT5_CPU STREQUAL "sse42")
    set_property(SOURCE "${PS3RECOMP_DIR}/runtime/spu/spu_interp.c" TARGET_DIRECTORY ps3recomp_runtime
                 APPEND PROPERTY COMPILE_OPTIONS "${GT5_FMA_FIX}")
endif()
# The start-up check that this processor (and its system) has what the level needs: src/gt5_cpuguard.c, a plain
# message and exit code 22 instead of an "illegal instruction" crash. It runs before every constructor of the game
# code (a .CRT$XIY initializer on Windows, constructor priority 101 on Linux), so it is built with the target's own
# flags -- the baseline, never the level's; only the level's number reaches it (sse42 0, avx 1, avx-fma 2, avx2 3).
list(FIND GT5_CPU_LEVELS_ALL "${GT5_CPU}" GT5_CPU_LEVEL_N)
target_sources(gt5 PRIVATE "${GT5_DIR}/src/gt5_cpuguard.c")
set_source_files_properties("${GT5_DIR}/src/gt5_cpuguard.c" PROPERTIES COMPILE_DEFINITIONS "GT5_CPU_LEVEL=${GT5_CPU_LEVEL_N}")
# Right after it, as early: does another game of this install still run (src/gt5_onegame.c, exit code 23)?
target_sources(gt5 PRIVATE "${GT5_DIR}/src/gt5_onegame.c")

# The same code generation as the Windows build, so both run the game the same way: the lifted PPU
# code at -Os (busy code 7 % smaller than at -O2, as fast) with the instructions every AVX2 CPU has (MOVBE folds the byte swap of each big-endian
# guest access into the access), SPU code with AVX2/FMA and the PS3's round-toward-zero floats. No
# FMA contraction anywhere: floating-point results match the Windows build's. -mfma lets ppu_vmx.h
# do vmaddfp/vnmsubfp four lanes at once with the same results (contraction stays off). No stack checks in the lifted
# code (some distributions turn them on): its host arrays are vector registers with fixed indices.
set_source_files_properties(${RECOMP_SOURCES} PROPERTIES
    COMPILE_OPTIONS "-Os;-w;-fno-stack-protector;${GT5_CPU_PPU_FLAGS};-ffp-contract=off")
if(SPU_SOURCES)
    set_source_files_properties(${SPU_SOURCES} PROPERTIES
        INCLUDE_DIRECTORIES "${PS3RECOMP_DIR}/runtime/spu"
        COMPILE_DEFINITIONS SPU_USE_DISPATCH_MT
        COMPILE_OPTIONS "-O2;-w;${GT5_CPU_SPU_FLAGS};-ffp-contract=off;-DSPU_X86_RZ_ALWAYS=1")
endif()
# GT5's sound job: its numbers are samples, and it needs every bit of speed to keep up. jD58063CD is
# the disc's; game update 2.17 replaces it with jCB9BD024 (spu_jobs_from_eboot.py, UPDATED).
foreach(_sound_job jD58063CD jCB9BD024)
    foreach(_f spu_recomp.c spu_anyaddr.c)
        if(EXISTS "${SPU_DIR}/jobs/${_sound_job}/${_f}")
            set_source_files_properties("${SPU_DIR}/jobs/${_sound_job}/${_f}" PROPERTIES
                COMPILE_OPTIONS "-O2;-w;${GT5_CPU_SPU_FLAGS};-ffp-contract=off;-DSPU_X86_RZ_ALWAYS=1;-DSPU_X86_FAST_FLOAT=1")
        endif()
    endforeach()
endforeach()
# The EQ module (socepdideq: jEB79FDFC, jE3FDDA10 from 2.01) does its FFT's phase steps in double
# precision, and switching the rounding mode around each double op costs ten times the op: its doubles
# round toward zero instead (SPU_X86_FAST_DOUBLE, spu_helpers.h), as in the Windows build.
foreach(_eq_job jEB79FDFC jE3FDDA10 j0B07CA3D)
    foreach(_f spu_recomp.c spu_anyaddr.c)
        if(EXISTS "${SPU_DIR}/jobs/${_eq_job}/${_f}")
            set_source_files_properties("${SPU_DIR}/jobs/${_eq_job}/${_f}" PROPERTIES
                COMPILE_OPTIONS "-O2;-w;${GT5_CPU_SPU_FLAGS};-ffp-contract=off;-DSPU_X86_RZ_ALWAYS=1;-DSPU_X86_FAST_DOUBLE=1")
        endif()
    endforeach()
endforeach()

# How often each branch of the busiest jobs runs, for the compiler (src/native/spu_prof.py), as in the Windows build.
include("${GT5_DIR}/cmake/spu_prof.cmake")
gt5_spu_profile("${GT5_DIR}" ${SPU_JOB_SOURCES})

# Native replacements of hot SPU functions (src/native/natives.txt: image, address, symbol, source), as in
# the Windows build (GT5/CMakeLists.txt). The lifted job file is compiled from a patched copy in which the
# listed function is renamed and a switch with its old name picks native or lifted at run time
# (scripts/spu_native_patch.py), so no re-lift is needed and every caller is unchanged.
set(GT5_NATIVE_AVX2_ONLY native_w018CAD00.c native_cad00.c native_w01606C00.c native_w0163C080.c native_w01603480.c
    native_grass.c native_trees.c)
set(GT5_NATIVE_DIR "${GT5_DIR}/src/native")
# Direct branches (scripts/spu_native_patch.py --direct-bi, src/native/gt5_direct_bi.c): in the lifted code of
# every WWS job and of the WWS job manager, a branch or call to a register holding one of the image's own
# entries goes there without the runtime's dispatcher wherever the dispatcher would choose the same (the
# rest is unchanged). GT5_DIRECT_BI=0 at run time: as before.
option(GT5_SPU_DIRECT_BI "direct branches in the lifted SPU job images" ON)
set(_dbi_args "")
set(_dbi_deps "")
if(GT5_SPU_DIRECT_BI AND EXISTS "${GT5_DIR}/src/gen/spu_jobs.c")
    set(_dbi_args --direct-bi "${GT5_DIR}/src/gen/spu_jobs.c")
    set(_dbi_deps "${GT5_DIR}/src/gen/spu_jobs.c")
endif()
# Register stores nothing reads are left out of the same copies (spu_native_patch.py --dead-stores), as in the Windows
# build. Off here: the copies as the lifter wrote them.
option(GT5_SPU_DEAD_STORES "leave out register stores nothing reads in the lifted SPU job images" ON)
if(GT5_SPU_DEAD_STORES AND _dbi_args)
    list(APPEND _dbi_args --dead-stores)
endif()
# The same behind a jump, a call and a return, over the whole program (spu_native_patch.py --return-stores): the biggest
# jobs only, those that src/native/spu_jumps.txt knows (what their computed jumps can reach, made by a developer from the
# programs; another program under the same name is left alone). What a job leaves in the registers it no longer needs can
# differ afterwards, in a developer's register dump and in SPU_LOCKSTEP too. Off here: only the stores of the line above.
option(GT5_SPU_RETURN_STORES "leave out register stores nothing reads after a jump or a return in the biggest SPU jobs" ON)
if(GT5_SPU_RETURN_STORES AND GT5_SPU_DEAD_STORES AND _dbi_args AND EXISTS "${GT5_DIR}/src/native/spu_jumps.txt")
    list(APPEND _dbi_args --return-stores "${GT5_DIR}/src/native/spu_jumps.txt" "${GT5_DIR}/analysis/spu_wws")
    list(APPEND _dbi_deps "${GT5_DIR}/src/native/spu_jumps.txt")
endif()
if(EXISTS "${GT5_NATIVE_DIR}/natives.txt" AND SPU_JOB_SOURCES)
    find_program(GT5_PYTHON NAMES python python3 HINTS "${GT5_DIR}/../venv/bin")
    set(_nat_list "${GT5_NATIVE_DIR}/natives.txt")
    if(NOT GT5_CPU STREQUAL "avx2")
        # Below avx2: a copy of the list with the lines of the natives written in AVX2 made comments, so their
        # functions stay lifted (wgen_gen.py reads natives.txt itself and calls those functions by name either way).
        set(_nat_list "${CMAKE_BINARY_DIR}/natives_${GT5_CPU}.txt")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${GT5_NATIVE_DIR}/natives.txt")
        file(READ "${GT5_NATIVE_DIR}/natives.txt" _nat_text)
        set(_nat_text "\n${_nat_text}\n")
        set(_nat_prev "")
        while(NOT _nat_prev STREQUAL _nat_text)
            set(_nat_prev "${_nat_text}")
            foreach(_src ${GT5_NATIVE_AVX2_ONLY})
                string(REPLACE "." "\\." _re "${_src}")
                string(REGEX REPLACE "\n(@?[A-Za-z0-9]+[ \t]+[0-9A-Fa-f]+[ \t]+[^ \t\r\n]+[ \t]+${_re}[ \t\r\n])" "\n#\\1" _nat_text "${_nat_text}")
            endforeach()
        endwhile()
        string(SUBSTRING "${_nat_text}" 1 -1 _nat_text)
        file(WRITE "${_nat_list}.tmp" "${_nat_text}")
        configure_file("${_nat_list}.tmp" "${_nat_list}" COPYONLY)
        string(REPLACE ";" ", " _nat_avx2 "${GT5_NATIVE_AVX2_ONLY}")
        message(STATUS "Native SPU:      ${GT5_CPU} build: ${_nat_avx2} left out (AVX2), their functions lifted")
    endif()
    file(STRINGS "${_nat_list}" _nat_lines REGEX "^[A-Za-z0-9]")
    # The same functions in the job images of the other game versions, which natives.txt does not name: native_ports.py
    # finds them by their code (native_ports.txt) and writes sources and more lines for this list into the build folder
    # (its sources have a folder in their name; `<image> lift <file>`: that lifted file is compiled in the place of
    # spu/jobs/<image>'s). Whatever goes wrong there, the image stays lifted.
    set(_nat_ports "${CMAKE_BINARY_DIR}/spu_ports")
    set(_nat_ports_list "")
    if(GT5_PYTHON AND EXISTS "${GT5_NATIVE_DIR}/native_ports.py")
        set(_ff "")
        set(_fd "")
        foreach(_in ${SPU_JOB_SOURCES})
            get_filename_component(_dir "${_in}" DIRECTORY)
            get_filename_component(_img "${_dir}" NAME)
            get_source_file_property(_opts "${_in}" COMPILE_OPTIONS)
            if(_opts MATCHES "SPU_X86_FAST_FLOAT=1")
                list(APPEND _ff ${_img})
            elseif(_opts MATCHES "SPU_X86_FAST_DOUBLE=1")
                list(APPEND _fd ${_img})
            endif()
        endforeach()
        execute_process(COMMAND "${GT5_PYTHON}" "${GT5_NATIVE_DIR}/native_ports.py" --gt5 "${GT5_DIR}"
                --natives "${_nat_list}" --out "${_nat_ports}" --fast-float "${_ff}" --fast-double "${_fd}"
                --seconds 1200 --progress
            RESULT_VARIABLE _rc ERROR_VARIABLE _err TIMEOUT 2400)   # its output, a line an image, is shown as it comes
        # (a run that is cut short leaves the list and the log of the images it has done, and the next one goes on)
        if((_rc STREQUAL "0" OR _rc MATCHES "timeout") AND EXISTS "${_nat_ports}/native_ports.list")
            set(_nat_ports_list "${_nat_ports}/native_ports.list")
            file(STRINGS "${_nat_ports_list}" _more REGEX "^[A-Za-z0-9]")
            list(APPEND _nat_lines ${_more})
            file(STRINGS "${_nat_ports}/log.txt" _more)
            foreach(_l ${_more})
                message(STATUS "Native SPU:      ${_l}")
            endforeach()
        else()
            message(STATUS "Native SPU:      other versions' job images stay lifted (native_ports.py: ${_rc})")
        endif()
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${GT5_NATIVE_DIR}/native_ports.py"
            "${GT5_NATIVE_DIR}/native_ports.txt" "${GT5_NATIVE_DIR}/wgen_gen.py" "${GT5_NATIVE_DIR}/sgen_gen.py")
        if(EXISTS "${PS3RECOMP_DIR}/tools/spu_lifter.py")
            set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${PS3RECOMP_DIR}/tools/spu_lifter.py")
        endif()
    endif()
    set(_nat_skip "")
    foreach(_l ${_nat_lines})
        separate_arguments(_f UNIX_COMMAND "${_l}")
        list(LENGTH _f _fn)
        if(NOT _fn EQUAL 3)
            continue()
        endif()
        list(GET _f 0 _img)
        list(GET _f 1 _kind)
        list(GET _f 2 _val)
        set(_in "${SPU_DIR}/jobs/${_img}/spu_recomp.c")
        if(NOT EXISTS "${_in}")
            continue()
        endif()
        if(_kind STREQUAL "lift-sha1")
            set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_in}")
            file(SHA1 "${_in}" _sha)
            if(NOT _sha STREQUAL _val)
                # The pins are of the file as Windows writes it (CR LF line ends); Python writes LF here. The same text
                # with Windows' line ends decides: without this none of the pinned images was ever native on Linux (#80).
                file(READ "${_in}" _txt)
                string(REPLACE "\r\n" "\n" _txt "${_txt}")
                string(REPLACE "\n" "\r\n" _txt "${_txt}")
                string(SHA1 _sha "${_txt}")
                unset(_txt)
            endif()
            if(NOT _sha STREQUAL _val AND NOT _img IN_LIST _nat_skip)
                list(APPEND _nat_skip ${_img})
                message(STATUS "Native SPU:      ${_img} stays lifted (its lifted code is not the one the native functions were written for)")
            endif()
        elseif(_kind STREQUAL "image-sha1" AND EXISTS "${GT5_DIR}/analysis/spu_wws/${_img}.bin")
            file(SHA1 "${GT5_DIR}/analysis/spu_wws/${_img}.bin" _sha)
            if(NOT _sha STREQUAL _val AND NOT _img IN_LIST _nat_skip)
                list(APPEND _nat_skip ${_img})
                message(STATUS "Native SPU:      ${_img} stays lifted (another release's job)")
            endif()
        elseif(_kind STREQUAL "generate")
            list(APPEND _nat_gen_${_img} "${_val}")
        elseif(_kind STREQUAL "lift")
            set(_nat_lift_${_img} "${_nat_ports}/${_val}")
        endif()
    endforeach()
    set(_nat_lists "${_nat_list}" ${_nat_ports_list})
    set(_nat_stats "")
    set(_nat_any OFF)
    set(_nat_done "")
    foreach(_l ${_nat_lines})
        separate_arguments(_f UNIX_COMMAND "${_l}")
        list(LENGTH _f _fn)
        if(_fn LESS 4)
            continue()
        endif()
        list(GET _f 0 _img)
        list(GET _f 3 _src)
        set(_in "${SPU_DIR}/jobs/${_img}/spu_recomp.c")
        if(NOT EXISTS "${_in}" OR NOT GT5_PYTHON OR _img IN_LIST _nat_skip)
            continue()   # this copy of the game has no such job (another release): nothing to replace
        endif()
        get_source_file_property(_opts "${_in}" COMPILE_OPTIONS)
        set(_incs "${PS3RECOMP_DIR}/runtime/spu;${SPU_DIR}/jobs/${_img};${GT5_NATIVE_DIR};${CMAKE_BINARY_DIR}/spu_native/${_img}")
        set(_srcf "${GT5_NATIVE_DIR}/${_src}")
        set(_lift "${_in}")
        if(_src MATCHES "/")           # written by native_ports.py
            set(_srcf "${_nat_ports}/${_src}")
            if(DEFINED _nat_lift_${_img})
                set(_lift "${_nat_lift_${_img}}")
            endif()
            get_filename_component(_dir "${_lift}" DIRECTORY)
            set(_incs "${PS3RECOMP_DIR}/runtime/spu;${_dir};${GT5_NATIVE_DIR};${_nat_ports}/${_img}")
            set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_in}")
        endif()
        set(_stamp "")
        if(DEFINED _nat_gen_${_img})
            set(_stamp "${CMAKE_BINARY_DIR}/spu_native/${_img}/generated.stamp")
        endif()
        if(_stamp AND NOT _img IN_LIST _nat_done)
            set(_gen_cmds "")
            set(_gen_deps "${_in}")
            foreach(_g ${_nat_gen_${_img}})
                list(APPEND _gen_cmds COMMAND "${GT5_PYTHON}" "${GT5_NATIVE_DIR}/${_g}" "${_in}" "${CMAKE_BINARY_DIR}/spu_native/${_img}")
                list(APPEND _gen_deps "${GT5_NATIVE_DIR}/${_g}")
            endforeach()
            add_custom_command(OUTPUT "${_stamp}"
                ${_gen_cmds}
                COMMAND "${CMAKE_COMMAND}" -E touch "${_stamp}"
                DEPENDS ${_gen_deps}
                COMMENT "Native SPU: statements of ${_img} for its native functions" VERBATIM)
            target_sources(gt5 PRIVATE "${_stamp}")
        endif()
        if(NOT _img IN_LIST _nat_done)
            list(APPEND _nat_done ${_img})
            set(_out "${CMAKE_BINARY_DIR}/spu_native/${_img}/spu_recomp.c")
            add_custom_command(OUTPUT "${_out}"
                COMMAND "${GT5_PYTHON}" "${GT5_DIR}/scripts/spu_native_patch.py" "${_lift}" "${_out}" ${_img} ${_nat_lists} ${_dbi_args}
                DEPENDS "${_lift}" ${_nat_lists} ${_dbi_deps} "${GT5_DIR}/scripts/spu_native_patch.py"
                COMMENT "Native SPU functions for ${_img}" VERBATIM)
            file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/spu_native/${_img}")
            set_source_files_properties("${_in}" PROPERTIES HEADER_FILE_ONLY ON)
            target_sources(gt5 PRIVATE "${_out}")
            set_source_files_properties("${_out}" PROPERTIES
                INCLUDE_DIRECTORIES "${_incs}" COMPILE_DEFINITIONS SPU_USE_DISPATCH_MT COMPILE_OPTIONS "${_opts}")
        endif()
        get_source_file_property(_have "${_srcf}" COMPILE_OPTIONS)
        if(NOT _have)
            target_sources(gt5 PRIVATE "${_srcf}")
            set(_nat_defs "SPU_USE_DISPATCH_MT;NATIVE_HOOKED")
            if(_src MATCHES "^native_w")
                string(APPEND _nat_defs "${_nat_stats}")
            endif()
            if(_src STREQUAL "native_w01603480.c")   # it calls gt5_fineglass.cpp, whose setting is in the menu then
                set_source_files_properties("${GT5_DIR}/src/gt5_fineglass.cpp" PROPERTIES COMPILE_DEFINITIONS GT5_FINE_GLASS_JOB)
            endif()
            # -fdeclspec: native_common.h and native_w0163C080.c align their tables with __declspec(align(16)),
            # which clang takes off Windows only with this (the Windows build compiles them as they are).
            set_source_files_properties("${_srcf}" PROPERTIES
                INCLUDE_DIRECTORIES "${_incs}" COMPILE_DEFINITIONS "${_nat_defs}" COMPILE_OPTIONS "${_opts};-fdeclspec")
            if(_stamp)
                set_source_files_properties("${_srcf}" PROPERTIES OBJECT_DEPENDS "${_stamp}")
            endif()
        endif()
        set(_nat_any ON)
    endforeach()
    if(_nat_any)
        target_sources(gt5 PRIVATE "${GT5_NATIVE_DIR}/spu_native.c")
        set_source_files_properties("${GT5_NATIVE_DIR}/spu_native.c" PROPERTIES
            INCLUDE_DIRECTORIES "${PS3RECOMP_DIR}/runtime/spu"
            COMPILE_OPTIONS "-O2;-w;${GT5_CPU_SPU_FLAGS}")
        if(EXISTS "${GT5_NATIVE_DIR}/native_snd.c")
            target_sources(gt5 PRIVATE "${GT5_NATIVE_DIR}/native_snd.c")
            set_source_files_properties("${GT5_NATIVE_DIR}/native_snd.c" PROPERTIES
                INCLUDE_DIRECTORIES "${PS3RECOMP_DIR}/runtime/spu" COMPILE_OPTIONS "-O2;-w;${GT5_CPU_SPU_FLAGS}")
        endif()
        if(EXISTS "${GT5_NATIVE_DIR}/native_geo_switch.c")
            target_sources(gt5 PRIVATE "${GT5_NATIVE_DIR}/native_geo_switch.c")
            set_source_files_properties("${GT5_NATIVE_DIR}/native_geo_switch.c" PROPERTIES
                INCLUDE_DIRECTORIES "${PS3RECOMP_DIR}/runtime/spu;${GT5_NATIVE_DIR}" COMPILE_DEFINITIONS "NATIVE_GEO_SWITCH" COMPILE_OPTIONS "-O2;-w;${GT5_CPU_SPU_FLAGS}")
        endif()
        list(LENGTH _nat_done _nat_n)
        message(STATUS "Native SPU:      ${_nat_n} image(s) with native functions")
    endif()
endif()
# The per-batch geometry job as generated code (wgen_w018CAD00.c) is one very large function. Clang 19 (the
# Windows build) compiles it at -O2; Clang 23 was still on it after 80 minutes (#97). With Clang 20 or newer it
# is compiled at -O1. -DGT5_WGEN_CAD00_OPT=-O0 (or -O2) sets the level by hand; "auto" is the default.
set(GT5_WGEN_CAD00_OPT "auto" CACHE STRING "optimisation of src/native/wgen_w018CAD00.c: auto, -O0, -O1, -O2")
set(_cad00_opt "${GT5_WGEN_CAD00_OPT}")
if(_cad00_opt STREQUAL "auto")
    set(_cad00_opt "")
    if(CMAKE_C_COMPILER_ID MATCHES "Clang" AND CMAKE_C_COMPILER_VERSION VERSION_GREATER_EQUAL 20)
        set(_cad00_opt "-O1")
    endif()
endif()
get_source_file_property(_cad00_have "${GT5_NATIVE_DIR}/wgen_w018CAD00.c" COMPILE_OPTIONS)
if(_cad00_opt AND _cad00_have)
    set_property(SOURCE "${GT5_NATIVE_DIR}/wgen_w018CAD00.c" APPEND PROPERTY COMPILE_OPTIONS "${_cad00_opt}")
    message(STATUS "Native SPU:      wgen_w018CAD00.c at ${_cad00_opt} (GT5_WGEN_CAD00_OPT, #97)")
endif()
if(SPU_JOB_SOURCES AND EXISTS "${GT5_NATIVE_DIR}/gt5_direct_bi.c")
    target_sources(gt5 PRIVATE "${GT5_NATIVE_DIR}/gt5_direct_bi.c")
    set_source_files_properties("${GT5_NATIVE_DIR}/gt5_direct_bi.c" PROPERTIES
        INCLUDE_DIRECTORIES "${PS3RECOMP_DIR}/runtime/spu;${GT5_NATIVE_DIR}" COMPILE_OPTIONS "-O2;-w;${GT5_CPU_SPU_FLAGS}")
endif()
if(_dbi_args AND SPU_JOB_SOURCES)
    find_program(GT5_PYTHON NAMES python python3 HINTS "${GT5_DIR}/../venv/bin")
    if(GT5_PYTHON)
        # The images with native functions got theirs in the natives patch above; every other job image is
        # compiled from a copy made here (the script copies an image that takes no direct branches unchanged).
        set(_dbi_n 0)
        foreach(_in ${SPU_JOB_SOURCES})
            get_filename_component(_dir "${_in}" DIRECTORY)
            get_filename_component(_img "${_dir}" NAME)
            if(_img IN_LIST _nat_done)
                continue()
            endif()
            set(_out "${CMAKE_BINARY_DIR}/spu_dbi/${_img}/spu_recomp.c")
            add_custom_command(OUTPUT "${_out}"
                COMMAND "${GT5_PYTHON}" "${GT5_DIR}/scripts/spu_native_patch.py" "${_in}" "${_out}" ${_img} ${_dbi_args}
                DEPENDS "${_in}" ${_dbi_deps} "${GT5_DIR}/scripts/spu_native_patch.py"
                COMMENT "Direct branches for ${_img}" VERBATIM)
            file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/spu_dbi/${_img}")
            get_source_file_property(_opts "${_in}" COMPILE_OPTIONS)
            set_source_files_properties("${_in}" PROPERTIES HEADER_FILE_ONLY ON)
            target_sources(gt5 PRIVATE "${_out}")
            set_source_files_properties("${_out}" PROPERTIES
                INCLUDE_DIRECTORIES "${PS3RECOMP_DIR}/runtime/spu;${_dir};${GT5_NATIVE_DIR}"
                COMPILE_DEFINITIONS SPU_USE_DISPATCH_MT COMPILE_OPTIONS "${_opts}")
            math(EXPR _dbi_n "${_dbi_n} + 1")
        endforeach()
        message(STATUS "Direct branches: on (the WWS jobs' code and job manager; ${_dbi_n} job file(s) copied for it)")
    endif()
endif()

# Native PPU functions and the build-time hooks (GT5_PPU_NATIVE above; off unless asked): the Windows build's step
# (GT5/CMakeLists.txt, "Native PPU"), the same script and list. A lifted file holding a listed function is compiled
# from a copy in which that function is renamed func_<ADDR>_lifted and a function with the old name picks the native
# form or the lifted one at run time (GT5_PPU_NATIVE=0 in settings.sh: lifted, as before), or runs the hook around it.
# Only where the lifted text (or the game's code) is the one the line was proven on; everything else stays lifted.
if(GT5_PPU_NATIVE AND NOT GT5_PPU_FAST_ON AND EXISTS "${GT5_NATIVE_DIR}/ppu_natives.txt")
    find_program(GT5_PYTHON NAMES python python3 HINTS "${GT5_DIR}/../venv/bin")
    set(_ppu_nat_list "${GT5_NATIVE_DIR}/ppu_natives.txt")
    set(_ppu_nat_files "")
    if(GT5_PYTHON)
        set(_ppu_nat_script "${GT5_DIR}/scripts/ppu_native_patch.py")
        set(_ppu_nat_gen "${GT5_NATIVE_DIR}/gen_ppu_leaf.py")
        # A re-lift rewrites ppu_recomp.h, so configuring again then looks again.
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
            "${_ppu_nat_list}" "${RECOMP_DIR}/ppu_recomp.h" "${_ppu_nat_script}" "${_ppu_nat_gen}")
        execute_process(COMMAND "${GT5_PYTHON}" "${_ppu_nat_script}" --where "${_ppu_nat_list}" "${RECOMP_DIR}"
                        OUTPUT_VARIABLE _ppu_nat_files RESULT_VARIABLE _ppu_nat_rc OUTPUT_STRIP_TRAILING_WHITESPACE)
        if(NOT _ppu_nat_rc EQUAL 0)
            set(_ppu_nat_files "")
        endif()
    endif()
    foreach(_f ${_ppu_nat_files})
        set(_in "${RECOMP_DIR}/${_f}")
        set(_out "${CMAKE_BINARY_DIR}/ppu_native/${_f}")
        add_custom_command(OUTPUT "${_out}"
            COMMAND "${GT5_PYTHON}" "${_ppu_nat_script}" "${_in}" "${_out}" "${_ppu_nat_list}"
            DEPENDS "${_in}" "${_ppu_nat_list}" "${_ppu_nat_script}" "${_ppu_nat_gen}"
            COMMENT "Native PPU functions in ${_f}" VERBATIM)
        set_source_files_properties("${_in}" PROPERTIES HEADER_FILE_ONLY ON)
        target_sources(gt5 PRIVATE "${_out}")
        set_source_files_properties("${_out}" PROPERTIES
            INCLUDE_DIRECTORIES "${GT5_NATIVE_DIR}" COMPILE_OPTIONS "-Os;-w;-fno-stack-protector;${GT5_CPU_PPU_FLAGS};-ffp-contract=off")
    endforeach()
    if(_ppu_nat_files)
        file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/ppu_native")
        target_sources(gt5 PRIVATE "${GT5_NATIVE_DIR}/ppu_native.cpp")
        list(LENGTH _ppu_nat_files _ppu_nat_n)
        message(STATUS "Native PPU:      functions and hooks in ${_ppu_nat_n} lifted file(s) (GT5_PPU_NATIVE=0 at run time: lifted)")
    else()
        message(STATUS "Native PPU:      none for this copy of the game")
    endif()
endif()

target_link_libraries(gt5 PRIVATE ps3recomp_runtime SDL2::SDL2 ${CMAKE_DL_LIBS} m pthread)
# thread_stack.c's pthread_create has to be in the program's dynamic symbols so that SDL's calls reach it. The
# linker puts it there anyway because libSDL2 uses pthread_create; this says so outright where the linker can.
include(CheckLinkerFlag)
check_linker_flag(C "LINKER:--export-dynamic-symbol=pthread_create" GT5_LINK_EXPORT_SYMBOL)
if(GT5_LINK_EXPORT_SYMBOL)
    target_link_options(gt5 PRIVATE "LINKER:--export-dynamic-symbol=pthread_create")
endif()
set_target_properties(gt5 PROPERTIES LINKER_LANGUAGE CXX)

if(GT5_CHECK_ONLY)
    # The link reports every name it can't find as a warning instead of stopping at the first, and check_build.sh
    # sorts them: names only the lifted game code supplies (GT5/linux/check_lifted_symbols.txt) pass, any other fails.
    target_link_options(gt5 PRIVATE "LINKER:--warn-unresolved-symbols")
    if(GT5_PPU_NATIVE)   # no lifted file to patch here, but its switch and counters are hand-written: compiled too
        target_sources(gt5 PRIVATE "${GT5_NATIVE_DIR}/ppu_native.cpp")
    endif()
endif()
