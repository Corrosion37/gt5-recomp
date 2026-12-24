#!/usr/bin/env bash
# Steam Deck: a fixed graphics clock while the game runs (GT5_DECK_GPU_CLOCK, MHz; play.sh starts this next to the game).
#   deck_gpu.sh <MHz> <process id of the game>
#   deck_gpu.sh back      the game is closing: what the first one set goes back to Auto now (PS3_AT_EXIT)
#   deck_gpu.sh <MHz> <process id> host      the first one, started on the Deck itself (below)
# On Auto the Deck's graphics chip can stay at 200 MHz during a race, because the game keeps the processor far busier than
# the graphics chip: AlexWooz read 14.0 frames a second that way and 17.6 at a fixed 1100 MHz (GitHub #44). This is what
# Quick Access > Performance > Manual GPU Clock does, through SteamOS' own command (steamosctl), as the user, no password.
#   - Only when the clock is on Auto. A clock or level somebody set stays; when it is put on Auto later, that is taken.
#   - Steam sets its own values when a game comes to the front, or a menu closes: it looks every ten seconds. After the
#     sixth time back on Auto it takes that for what somebody wants.
#   - When the game has ended, however it ended, it goes back to Auto, unless somebody changed it meanwhile. Steam changes
#     it too, but only when the game is gone: 1600 MHz on Manual, within a second (AlexWooz, test build 67; from his change).
#     So it looks at the clock while the game runs: one that isn't ours twice in a row, ten seconds apart, is somebody's own
#     and stays. A 1600 seen for the first time after the end is Steam's: Auto, and that is looked after for ten seconds more.
#   - Should this helper itself be ended first (AlexWooz's log of test build 50 has no last line from it), the next start
#     finds the note it left in logs/, and takes its own clock for Auto. A distrobox can end together with the game and
#     take this helper with it, so the game asks for "back" itself before it ends.
#   - Steam's stop of the box leaves no time for that either (AlexWooz, test build 57: four runs, no "back" that got to its
#     end). So in a box this starts itself once more on the Deck, as a unit of the user's own systemd, which the box doesn't
#     take with it. The process numbers of a distrobox are the Deck's own; where they aren't, it stays in the box as before.
unset LD_PRELOAD                                 # Steam's overlay: nothing here draws, and each program would complain
mhz="${1:-0}" pid="${2:-0}" where="${3:-}"
only_back=""; [ "$mhz" = back ] && { only_back=1; mhz=1; }
say() { echo "[deck-gpu] $*" >&2; }
note="${GT5_DECK_NOTE:-$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)/logs/deck-gpu.on}"
case "$mhz" in ''|*[!0-9]*) say "GT5_DECK_GPU_CLOCK=$mhz is not a number of MHz: left alone"; exit 0;; esac
[ "$mhz" -gt 0 ] || exit 0
host="${GT5_DECK_HOST:-/run/host}"               # the Deck's own system, seen from inside a distrobox
dmi="${GT5_DECK_DMI:-/sys/devices/virtual/dmi/id/product_name}"
case "$(cat "$dmi" 2> /dev/null)" in Jupiter|Galileo) ;; *) say "not a Steam Deck: graphics clock left alone"; exit 0;; esac
if command -v steamosctl > /dev/null 2>&1; then
    ctl() { timeout 5 steamosctl "$@" 2> /dev/null; }
elif [ -x "$host/usr/bin/steamosctl" ]; then
    # with the Deck's own C library: the box's can be older than the command needs
    ctl() { timeout 5 "$host/usr/lib/ld-linux-x86-64.so.2" --library-path "$host/usr/lib" "$host/usr/bin/steamosctl" "$@" 2> /dev/null; }
else
    say "no steamosctl here: graphics clock left alone (Quick Access > Performance > Manual GPU Clock sets it by hand)"; exit 0
fi
on_host() {   # the same helper on the Deck itself; 0 = it runs there and sees the game
    [ -z "$where" ] && [ -x "$host/usr/bin/systemd-run" ] || return 1
    rm -f "$note.host"
    timeout 5 "$host/usr/lib/ld-linux-x86-64.so.2" --library-path "$host/usr/lib:$host/usr/lib/systemd" "$host/usr/bin/systemd-run" \
        --user --collect --quiet -p "StandardError=append:$(dirname "$note")/play.err" -- \
        /usr/bin/env bash "$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/deck_gpu.sh" "$mhz" "$pid" host > /dev/null 2>&1 || return 1
    local i; for i in 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15; do [ -e "$note.host" ] && return 0; sleep 0.2; done
    return 1
}
level() { ctl get-gpu-performance-level | sed -n 's/^GPU performance level: *//p' | tr 'A-Z' 'a-z'; }
clock() { ctl get-manual-gpu-clock | sed -n 's/^Manual GPU Clock: *\([0-9]*\).*/\1/p'; }
put() {
    ctl set-gpu-performance-level manual && ctl set-manual-gpu-clock "$mhz" && [ "$(level)" = manual ] && [ "$(clock)" = "$mhz" ]
}
back() {   # 1600, the chip's highest, is what Steam puts in place of ours when the game is gone
    [ "$(level)" = manual ] || return 1
    case "$(clock)" in "$mhz"|1600) mine && ctl set-gpu-performance-level auto;; *) return 1;; esac
}
noted=""
mine() { local m h g; [ -z "$noted" ] || { read -r m h g 2> /dev/null < "$note" && [ "$h" = $$ ]; }; }      # no game started since wrote its own

if [ -n "$only_back" ]; then
    read -r mhz helper game 2> /dev/null < "$note" || exit 0
    [ -e "$note.host" ] && kill -0 "${helper:-0}" 2> /dev/null && exit 0      # the one on the Deck does it
    mv -f "$note" "$note.closing"                # the helper, if it still runs, has nothing left to do
    back && say "the game is closing: graphics clock back on Auto"
    rm -f "$note.closing"                        # still there at the next start = the box ended before the line above
    exit 0
fi
if [ "$where" = host ]; then
    kill -0 "$pid" 2> /dev/null || exit 0        # this isn't the process number of the game out here
    echo $$ > "$note.host" || exit 0
    trap '[ "$(cat "$note.host" 2> /dev/null)" != $$ ] || rm -f "$note.host"' EXIT      # not one of a game started since
else
    [ -e "$note.closing" ] && mv -f "$note.closing" "$note"
    on_host && exit 0
fi
ours=0 times=0
done_by_game() { [ $ours = 1 ] && [ -n "$noted" ] && [ ! -e "$note" ]; }     # "back" did it, and said so
take() {   # take <why>: the clock is on Auto
    # the note first: a helper of the last game that still looks after the clock sees that it isn't its own any more
    noted=""; { echo "$mhz $$ $pid" > "$note"; } 2> /dev/null && noted=1
    if put; then ours=1; say "graphics clock $mhz MHz while the game runs ($1; GT5_DECK_GPU_CLOCK=0 leaves it alone)"; return 0; fi
    ctl set-gpu-performance-level auto; ours=0; rm -f "$note"; return 1
}
trap '' HUP INT TERM                             # Steam ends the game's helpers with it; the clock still has to go back
was="$(level)"
# A note whose helper or game is gone: what it says and Steam's 1600 are left over from that run.
if [ "$was" = manual ] && read -r left helper game 2> /dev/null < "$note" &&
   { ! kill -0 "${helper:-0}" 2> /dev/null || { [ -n "$game" ] && ! kill -0 "$game" 2> /dev/null; }; }; then
    now="$(clock)"
    if [ "$left" = "$now" ] || [ "$now" = 1600 ]; then say "the graphics clock is still at $now MHz from the last run"; was=auto; fi
fi
case "$was" in
auto) take "it was on Auto" || { say "the graphics clock could not be set: left on Auto"; exit 0; };;
"")   say "SteamOS doesn't say how the graphics clock is set: left alone"; exit 0;;
*)    say "graphics clock is on '$was', not on Auto: left alone";;
esac
n=0 other=""
while kill -0 "$pid" 2> /dev/null; do
    sleep "${GT5_DECK_STEP:-2}"
    done_by_game && exit 0
    n=$((n + 1))
    [ $((n % 5)) -eq 0 ] && [ $times -lt 6 ] || continue
    if [ "$(level)" != auto ]; then
        [ $ours = 1 ] || continue
        now="$(clock)"
        if [ -z "$now" ] || [ "$now" = "$mhz" ] || ! kill -0 "$pid" 2> /dev/null; then other=""
        elif [ "$now" != "$other" ]; then other="$now"
        else ours=0; rm -f "$note"; say "the graphics clock was set to $now MHz during the game: left there"; fi
        continue
    fi
    other=""
    times=$((times + 1))
    if [ $times -eq 6 ]; then ours=0; rm -f "$note"; say "graphics clock is on Auto again, for the sixth time: left there"
    elif [ $ours = 1 ]; then take "it was back on Auto after $((n * 2)) s" || say "graphics clock is back on Auto and could not be set"
    else take "it was put on Auto after $((n * 2)) s" || say "the graphics clock could not be set: left on Auto"; fi
done
done_by_game && exit 0
if [ $ours = 1 ]; then
    after="${GT5_DECK_AFTER:-3}"
    [ "$where" = host ] && sleep "$after"        # Steam's own change first; in a box there may be no time for that
    mine || exit 0
    if back; then
        say "the game has ended: graphics clock back on Auto"
        for i in 1 2 3 4 5; do sleep "$after"; mine || exit 0; back && say "Steam changed the graphics clock: back on Auto again"; done
    else say "the game has ended: graphics clock left as it is now"; fi
    mine && [ -n "$noted" ] && rm -f "$note"
else say "the game has ended: graphics clock left as it is now"; fi
exit 0
