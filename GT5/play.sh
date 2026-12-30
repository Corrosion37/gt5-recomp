#!/usr/bin/env bash
# Gran Turismo 5 recomp on Linux: the game with your files in this folder (what play.bat does on
# Windows). Build it first with setup.sh in the folder above.
#   bash GT5/play.sh
#   bash GT5/play.sh deck        the Steam Deck settings (below; or GT5_PRESET=deck, which bash setup.sh --deck
#                                puts in GT5/settings.sh)
#   bash GT5/play.sh settings    the settings (GT5/linux/settings_menu.py; it writes GT5/settings.sh)
#   bash GT5/play.sh sync        the save on several PCs, through a folder they share (GT5/scripts/save_sync.py)
#   bash GT5/play.sh steam       the game in Steam's list, with pictures; "steam off" takes it out (GT5/scripts/steam_add.py)
# Keyboard while no controller is connected:
#   Z = Cross (OK)   X = Circle   A = Square   S = Triangle   Q/W = L1/R1   1/2 = L2/R2
#   arrows = D-pad   Enter = Start   Tab = Select   Esc = quit
#   (other keys: PS3_KEYS, near the end of this file)
# Controllers (DualSense, DualShock 4, Xbox, Steam Deck through Steam Input) go through SDL2.
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
if [ "${1:-}" = settings ]; then
    shift
    py="$HERE/../venv/bin/python"; [ -x "$py" ] || py="python3"
    exec "$py" "$HERE/linux/settings_menu.py" "$@"
fi
if [ "${1:-}" = sync ]; then
    py="$HERE/../venv/bin/python"; [ -x "$py" ] || py="python3"
    exec "$py" "$HERE/scripts/save_sync.py" setup --gt5 "$HERE"
fi
if [ "${1:-}" = steam ]; then
    py="$HERE/../venv/bin/python"; [ -x "$py" ] || py="python3"
    [ "${2:-}" = off ] && exec "$py" "$HERE/scripts/steam_add.py" remove
    exec "$py" "$HERE/scripts/steam_add.py" add
fi
GAME="$HERE/build-linux/gt5"
if [ ! -x "$GAME" ]; then
    echo "No $GAME yet: run setup.sh in $(dirname "$HERE") first." >&2
    exit 1
fi

export PS3_VFS_ROOT="$HERE/vfs"
export PS3_HDD0_ROOT="$HERE/hdd0"
export PS3_HDD1_ROOT="$HERE/hdd1"
export PS3_DEV_FLASH="$HERE/dev_flash"
export PS3_TITLE="Gran Turismo 5"
# The port's version in the window title (setup.sh notes it in .gt5/version.txt).
if [ -f "$HERE/../.gt5/version.txt" ]; then
    v="$(head -n1 "$HERE/../.gt5/version.txt" | tr -d '\r')"
    v="${v#development build }"
    case "$v" in v*) export PS3_TITLE="Gran Turismo 5 (recomp $v)";; esac
fi
export PS3_VERBOSE=0
# An SPU job manager polls for work while the game loads; it is not stuck.
export SPU_DMA_REPEAT_SECS=100000
# Seven job managers want an SPU each. A PC can spare them; the PS3 had to take turns.
export SPURS_EXTRA_SPUS=2
# GT5's SPU jobs fill holes in the GPU command stream, slowly during loads. Wait for them.
export GCM_PARK_GRACE_MS=600000
# For a problem report, when asked: timing lines every 5 s (GCM_DRAIN_STAT) and what the game received from the
# controller (PAD_TRACE) in logs/play.err. Off for playing, as on Windows since 18 Nov 2026 (both were left on here).
# export GCM_DRAIN_STAT=1
# export PAD_TRACE=1
# The controller keeps working if another window takes focus. (On Linux it does anyway: SDL is told to keep
# reading controllers in the background. The line matters on Windows only.)
export PAD_BACKGROUND=1
# The Vulkan renderer: the game's own shaders (compiled once, then cached in GT5/shadercache), draws
# batched into one submission, no copy of each frame back to the CPU.
export PS3RECOMP_VK_WINDOW=1
export PS3RECOMP_VK_GUEST_PROGRAMS=1
export PS3RECOMP_SPIRV_CACHE="$HERE/shadercache"
export VK_DRAW_BATCH=1
export PS3RECOMP_VK_NO_READBACK=1
# Shaders the game hasn't used before are built on spare CPU cores instead of stopping the game for
# them (a new car or track needs a hundred or more at once: a freeze of up to seconds). The cost: an
# object can be missing for its first few frames on screen. 0 builds them in place, as before.
export PS3RECOMP_VK_ASYNC_SHADERS=1
# The game sets its brightness from a small sample of the picture. It is read without waiting for the graphics card, as
# on Windows: about 14 % more frames a second on a Steam Deck with the same brightness (AlexWooz, GitHub #44). 0 waits.
export VK_RB_ASYNC=1
# The window: borderless (full screen), windowed or max (maximised). F11 or Alt+Enter changes it in the game too.
export GT5_LAUNCH_WINDOW=borderless
# The TV mode the game is told it's on, as on a PS3: 1080 or 720. 1080 has the sharper menus. How many lines a race is
# drawn with is LD_RES_TARGET's: not set, the window's, or fewer where the graphics card needs it.
export PS3_VIDEO_MODE=1080
# Anti-aliasing: SMAA. off: none ("[smaa] a picture takes" in the log says what it costs).
# export LD_AA=off
# The race in the screen's own shape where that is wider than 16:9, with the menus in the middle. 16:9: as on a PS3.
export PS3_ASPECT=auto
# The opening movie: once = it plays one time, at the first start after one that went well (any button skips it);
# 1 = never; empty = at every start. GT TV plays it any time.
export PS3_SKIP_INTRO=once
# Downloadable content (DLC), as play.bat has done since 13 Nov 2026: GT5 reads its DLC "vouchers"
# (hdd0/game/<title>/USRDIR/vou) the way the PS3 kernel serves them. Each needs its licence key in
# hdd0/home/00000001/exdata (README, Game updates and DLC). Without DLC nothing changes.
export PS3_EDAT_STRICT=1
# The Downloadable Content screen wants a PSN sign-in: only when DLC is installed, the port reports signed in,
# with a local profile and no connection to anything. PS3_NP_SIGNED_IN=0 in settings.sh: never.
for vou in "$PS3_HDD0_ROOT"/game/*/USRDIR/vou; do
    if [ -d "$vou" ] && ls "$vou" 2> /dev/null | grep -qi '\.edat$'; then export PS3_NP_SIGNED_IN=1; break; fi
done
notes=""
# Watch mode, for B-Spec races and replays: remove the # and it comes on by itself after 10 s
# without input (draws fewer frames), and goes off the moment you press something.
# export LD_WATCH=1
# Your own keyboard keys: button:key pairs, ',' between pairs, '/' between keys for one button,
# none for no key. Buttons: cross circle square triangle l1 r1 l2 r2 l3 r3 start select up down
# left right, and lstick_up/down/left/right, rstick_up/down/left/right. Keys: A-Z, 0-9, F1-F24,
# Num0-Num9, Space, Enter, Tab, LShift, LCtrl, LAlt, Up, Down, Left, Right, Comma, Mouse4 ... A bound
# button takes only its new keys; GT5 accelerates with Cross, brakes with Square, shifts with R2/L2.
# export PS3_KEYS="cross:W,square:Space,l2:Q,r2:E,circle:LAlt"
# The in-game menu: F1, or Select + Start (View + Menu on a Steam Deck) held for half a second. What is changed there
# goes to settings.sh, next to this file. Another key or other buttons: GT5_MENU_KEY=F2, GT5_MENU_PAD=l3r3, or off.
export GT5_SETTINGS_FILE="$HERE/settings.sh"
# Save sync, where it is on: what is newer in the shared folder comes in first (settings may come along: before they are
# read). 3: the player wants to wait for it. Whatever is wrong with the folder, the game starts with the save that is here.
if [ -f "$HERE/save_sync/sync.json" ]; then
    py="$HERE/../venv/bin/python"; [ -x "$py" ] || py="python3"
    "$py" "$HERE/scripts/save_sync.py" before --gt5 "$HERE"
    case $? in 3) exit 0;; 4) exit 1;; esac
fi
# Your own settings, one "export NAME=value" per line, win over the lines above.
[ -f "$HERE/settings.sh" ] && . "$HERE/settings.sh"
# Steam Deck (bash GT5/play.sh deck, or GT5_PRESET=deck in settings.sh, which setup.sh writes on a Deck): settings
# that fit its processor, each only where settings.sh (read just above) hasn't set it, so a line of yours still wins.
# The window at the Deck's screen size (in Game Mode Steam shows it full screen) and less to draw than Quality at Low, at
# 60 frames a second (AlexWooz read 51 to 57 in races, #44; export GT5_SPEED=30 in settings.sh: a third less work). A build
# with GT5_LINUX_FULL=0 leaves out its car, track and shadow parts (the log has [carlod] lines). Controls: the game's own;
# Steam Input's gamepad layout passes the Deck's buttons and sticks through as a controller (gyro and trackpads: LINUX.md).
if { [ "${1:-}" = deck ] && [ "${GT5_PRESET:-}" != off ]; } || [ "${GT5_PRESET:-}" = deck ]; then
    export GT5_PRESET=deck    # (for "play.sh deck" too: the in-game menu writes its changes to settings.sh by it)
    deck() { [ -n "${!1+x}" ] || export "$1=$2"; }
    # The same for a name this file sets above for every PC: settings.sh itself says whether the player has.
    deck_too() { grep -qsE "^[[:space:]]*(export[[:space:]]+)?$1=" "$HERE/settings.sh" || export "$1=$2"; }
    deck_too GT5_LAUNCH_WINDOW windowed;  deck_too PS3_VIDEO_MODE 720
    deck PS3_WINDOW_SIZE 1280x800;  deck LD_RES_FILL 0
    deck PS3_CAR_DETAIL 35;  deck PS3_WORLD_DETAIL 35;  deck PS3_SHADOW_DIST 50;  deck PS3_SHADOW_CASCADES 2
    deck PS3_LIGHT_SHADOWS 1;  deck PS3_NO_CROWD 1;  deck PS3_NO_WINDOW_FX 1;  deck PS3_ENVMAP_RATE 4
    deck LD_AA off
    deck LD_SHADOWS standard;  deck LD_REFLECTIONS 1;  deck PS3_CAR_NO_REFLECT 1;  deck PS3_CAR_NO_SHADOW 1;  deck LD_TEX_DETAIL half
    # The game's sound has 5.3 ms for each block and needs nearly all of it here: ahead of the other busy threads (nice -8).
    deck AUDIO_CHAIN_PRIO 2
    # The graphics clock at 1100 MHz while the game runs, instead of Auto (linux/deck_gpu.sh, near the end of this file).
    deck GT5_DECK_GPU_CLOCK 1100
    # The log shows it took: "[RSX vulkan] window 1280x800 (PS3_WINDOW_SIZE)".
    # The settings program reads "[play.sh] Steam Deck settings: on (play.sh deck)." at the top of logs/play.err to
    # show the Deck's values after such a start (linux/settings_menu.py PLAY_DECK_NOTE): keep the two the same.
    how="GT5_PRESET=deck"; [ "${1:-}" = deck ] && how="play.sh deck"
    notes="Steam Deck settings: on ($how)."
fi
# Settings that are set but that this Linux build doesn't use, named once at the start so that a line copied from
# Windows' settings.bat doesn't seem to work. (The full list: GT5/scripts/renderer_parity.py, "No effect on Linux".)
unused="" needfull=""
for n in PS3_MONITOR PS3_MOUSE_STEER \
         PS3_TEX_DUMP PS3_TEX_REPLACE \
         LD_SHADERS LD_FRAMEGEN_MULT LD_FG_METHOD; do
    [ -n "${!n:-}" ] && unused="$unused $n"
done
# These two groups are in the build when setup.sh made it with GT5_LINUX_FULL=1.
cache="$HERE/build-linux/CMakeCache.txt"
if ! grep -qs '^GT5_LINUX_DETAIL:[A-Z]*=ON' "$cache"; then
    for n in PS3_CAR_DETAIL PS3_WORLD_DETAIL PS3_SHADOW_DIST PS3_SHADOW_CASCADES PS3_LIGHT_SHADOWS PS3_NO_CROWD \
             PS3_NO_WINDOW_FX PS3_CAR_NO_REFLECT PS3_CAR_NO_SHADOW PS3_WORLD_ROUGHEST PS3_DRAW_DIST \
             GT5_AUTO_DETAIL GT5_BSPEC_LIGHT GT5_OSD GT5_HUD_RADAR GT5_HUD_DELTA GT5_HUD_INPUTS; do
        [ -n "${!n:-}" ] && needfull="$needfull $n"
    done
fi
if ! grep -qs '^GT5_PPU_NATIVE:[A-Z]*=ON' "$cache"; then
    for n in PS3_ENVMAP_RATE PS3_SHADOW_RATE PS3_SHADOW_FAR_RATE GT5_HEAVY_TRACKS PS3_NO_MIRROR PS3_NO_INTERIOR PS3_CHASE_DIST PS3_CHASE_HEIGHT PS3_RACE_CARS; do
        [ -n "${!n:-}" ] && needfull="$needfull $n"
    done
fi
nl='
'
[ -n "$unused" ] && notes="${notes:+$notes$nl}Not used on Linux (Windows only):$unused"
[ -n "$needfull" ] && notes="${notes:+$notes$nl}Not in this build:$needfull (they come with: GT5_LINUX_FULL=1 bash setup.sh)"
# LAN play: GT5_LAN=1 (export it in settings.sh; with several networks, this PC's address in GT5_LAN_IP). The game's
# network then opens on that address only, the game starts in its LAN mode (Online Race > LAN Battle), signed in with the
# local profile so that players see each other's names, and the other PCs' addresses in GT5_LAN_PEERS (commas
# between them) also get the search for rooms. The name: GT5_LAN_ID, else PS3_USER_NAME's letters, digits, - and
# _ plus "-" and the address's last number. Nothing goes to the internet.
# A room hosted on Linux is found by the PCs that have its address in GT5_LAN_PEERS.
# GT5_LAN_PASSWORD (optional; letters, digits, spaces, - and _): what the game sends is encrypted with it, and
# only PCs with the same password see each other's rooms. Every PC needs the same one.
if [ "${GT5_LAN:-}" = "1" ]; then
    # This PC's address: the one chosen, or the one it has now when that is gone or none was.
    now=" $(ip -4 -o addr show scope global 2> /dev/null | sed -n 's/.* inet \([0-9.]*\).*/\1/p' | tr '\n' ' ')"
    case "$now" in
        *" ${GT5_LAN_IP:-none} "*) ;;
        *) one="$(ip -4 route get 192.0.2.1 2> /dev/null | sed -n 's/.* src \([0-9.]*\).*/\1/p' | head -n1)"
           [ -z "$one" ] || export GT5_LAN_IP="$one" ;;
    esac
fi
if [ "${GT5_LAN:-}" = "1" ] && [ -n "${GT5_LAN_IP:-}" ]; then
    export PS3_NET_ONLINE=1 PS3_NET_BIND_IP="$GT5_LAN_IP" PS3_NET_PEERS="${GT5_LAN_PEERS:-}" PS3_NP_SIGNED_IN=1
    export PS3_NET_PASSWORD="${GT5_LAN_PASSWORD:-}"
    if [ -z "${GT5_LAN_ID:-}" ] && [ -z "${PS3_NP_ONLINE_ID:-}" ]; then
        n="$(printf '%s' "${PS3_USER_NAME:-}" | tr -cd 'A-Za-z0-9_-')"
        case "$n" in [A-Za-z]*) ;; *) n="Player$n";; esac
        last="${GT5_LAN_IP##*.}"
        GT5_LAN_ID="$(printf '%s' "$n" | cut -c1-$((15 - ${#last})))-$last"
    fi
    [ -n "${GT5_LAN_ID:-}" ] && export PS3_NP_ONLINE_ID="$GT5_LAN_ID"
    export PS3_ARGV="${PS3_ARGV:+$PS3_ARGV;}lanmode"
fi

mkdir -p "$HERE/hdd0" "$HERE/hdd1" "$HERE/logs" "$HERE/shadercache"
cd "$HERE" || exit 1
# A save profile switch (scripts/save_profiles.py) that a crash or a power cut stopped half-way is finished first,
# so the game never starts on half a save.
if [ -f "$HERE/save_profiles/switch.json" ]; then
    py="$HERE/../venv/bin/python"; [ -x "$py" ] || py="python3"
    "$py" "$HERE/scripts/save_profiles.py" repair || { echo "The save profile switch above isn't finished." >&2; exit 1; }
fi
# One game per install: a second one would wait behind a black window for files the first one has (src/gt5_onegame.c holds
# hdd1/gt5.lock while a game runs; its first number is the process). A game that was just closed gets 12 s to finish.
# GT5_MANY=1: start it anyway.
lock="$HERE/hdd1/gt5.lock"
if [ "${GT5_MANY:-0}" = 0 ] && [ -f "$lock" ] && command -v flock > /dev/null 2>&1 && ! flock -w 12 "$lock" true; then
    old="$(head -n1 "$lock" | cut -d' ' -f1 | tr -cd 0-9)"
    echo "GT5 is already running (process $old)." >&2
    yes=""
    if [ -t 0 ]; then
        printf 'End it and start again? [y/N] '
        read -r yes
    elif [ -n "${DISPLAY:-}${WAYLAND_DISPLAY:-}" ]; then     # started from an icon: a window asks, where there is a program for one
        q="GT5 is already running. End it and start again?"
        if command -v kdialog > /dev/null 2>&1; then kdialog --title "Gran Turismo 5" --yesno "$q" > /dev/null 2>&1 && yes=y
        elif command -v zenity > /dev/null 2>&1; then zenity --question --title "Gran Turismo 5" --text "$q" > /dev/null 2>&1 && yes=y; fi
    fi
    case "$yes" in [yY]*) ;; *) exit 23;; esac
    # The game itself does it: only if that process's program and start time are the ones in the file (a number alone may
    # be another program's by now). Never a kill from here.
    PS3_HDD1_ROOT="$HERE/hdd1" "$GAME" --end-other || { echo "The old GT5 can't be ended. Restart the PC." >&2; exit 23; }
fi
# Keep the last run's log as play.prev.err, so a problem report can still include it after a restart.
[ -f "$HERE/logs/play.err" ] && cp -f "$HERE/logs/play.err" "$HERE/logs/play.prev.err"
# The notes above (Steam Deck settings, settings not used) on screen and at the top of the log; the game adds to it.
{ [ -n "${notes:-}" ] && printf '%s\n' "$notes" | sed 's/^/[play.sh] /'; } > "$HERE/logs/play.err"
[ -n "${notes:-}" ] && printf '%s\n' "$notes"
echo "Starting (logs: $HERE/logs)"
# Steam Deck: the graphics clock for as long as this process lives (it becomes the game in the last line), then Auto again.
if [ "${GT5_DECK_GPU_CLOCK:-0}" != 0 ]; then
    export PS3_AT_EXIT="LD_PRELOAD= bash '$HERE/linux/deck_gpu.sh' back 2>> '$HERE/logs/play.err'"
    away=""; command -v setsid > /dev/null 2>&1 && away=setsid      # not ended together with the game's terminal
    $away bash "$HERE/linux/deck_gpu.sh" "$GT5_DECK_GPU_CLOCK" $$ < /dev/null > /dev/null 2>> "$HERE/logs/play.err" &
fi
# Save sync: once the game has closed, its save goes to the shared folder.
if [ -f "$HERE/save_sync/sync.json" ]; then
    py="$HERE/../venv/bin/python"; [ -x "$py" ] || py="python3"
    away=""; command -v setsid > /dev/null 2>&1 && away=setsid
    LD_PRELOAD="" $away "$py" "$HERE/scripts/save_sync.py" after --pid $$ --gt5 "$HERE" < /dev/null > /dev/null 2>&1 &
fi
# How far this user may raise the priority of the game's busiest threads: SteamOS allows it, but starts every program with 0.
ulimit -Se "$(ulimit -He 2> /dev/null)" 2> /dev/null || true
exec "$GAME" "$HERE/input/EBOOT.elf" > "$HERE/logs/play.out" 2>> "$HERE/logs/play.err"
