#!/usr/bin/env bash
# test_deck_gpu.sh -- deck_gpu.sh against a stand-in for SteamOS' steamosctl (check_build.sh runs it; no Steam Deck needed).
D="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
T="$(mktemp -d)"; trap 'rm -rf "$T"' EXIT
mkdir -p "$T/bin"
cat > "$T/bin/steamosctl" <<'S'
#!/usr/bin/env bash
[ -f "$ST/broken" ] && exit 1
case "$1" in
    get-gpu-performance-level) echo "GPU performance level: $(cat "$ST/level")";;
    get-manual-gpu-clock) echo "Manual GPU Clock: $(cat "$ST/clock")";;
    set-gpu-performance-level) [ -f "$ST/refuse" ] && exit 1; echo "$2" > "$ST/level";;
    set-manual-gpu-clock) echo "$2" > "$ST/clock";;
    *) exit 2;;
esac
S
chmod +x "$T/bin/steamosctl"
export ST="$T" GT5_DECK_NOTE="$T/note" GT5_DECK_STEP=0.1 GT5_DECK_AFTER=0.2 GT5_DECK_DMI="$T/dmi" GT5_DECK_HOST="$T/none"
bad=0
want() {   # want <what> <level and clock expected> <text the log must have>
    local now; now="$(cat "$T/level") $(cat "$T/clock")"
    if [ "$now" = "$2" ] && grep -q "$3" "$T/log" || { [ "$now" = "$2" ] && [ -z "$3" ] && [ ! -s "$T/log" ]; }; then echo "  ok: $1"; else echo "  WRONG: $1 ($now; $(cat "$T/log"))"; bad=1; fi
}
begin() { echo "${1:-auto}" > "$T/level"; echo "${2:-200}" > "$T/clock"; echo "${3:-Galileo}" > "$T/dmi"; rm -f "$T/broken" "$T/refuse"; : > "$T/log"; }
export PATH="$T/bin:$PATH"
go() { bash "$D/deck_gpu.sh" "$1" "$2" 2> "$T/log"; }
until_said() { local i; for i in $(seq 100); do grep -q "$1" "$T/log" && return; sleep 0.1; done; }

begin; sleep 60 & g=$!; bash "$D/deck_gpu.sh" 1100 $g 2> "$T/log" & w=$!; until_said "while the game runs"
want "set while the game runs" "manual 1100" "1100 MHz while the game runs"
kill -TERM $w; sleep 0.5; kill -9 $g; wait $w
want "back when the game is killed, though the helper was told to end first" "auto 1100" "back on Auto"

begin; sleep 60 & g=$!; bash "$D/deck_gpu.sh" 1100 $g 2> "$T/log" & w=$!; until_said "while the game runs"; echo auto > "$T/level"; until_said "back on Auto after"
want "set once more after Steam put its own value" "manual 1100" "back on Auto after"
echo 800 > "$T/clock"; kill -9 $g; wait $w
want "a clock changed during the game stays" "manual 800" "left as it is now"

begin; sleep 60 & g=$!; bash "$D/deck_gpu.sh" 1100 $g 2> "$T/log" & w=$!; until_said "while the game runs"
for i in 1 2 3 4 5 6; do echo auto > "$T/level"; for k in $(seq 60); do sleep 0.1; [ "$(cat "$T/level")" = manual ] && break; grep -q sixth "$T/log" && break; done; done
want "somebody who wants Auto gets it" "auto 1100" "sixth time"
kill -9 $g; wait $w
want "and it stays that way" "auto 1100" "left as it is now"

begin manual 900; sleep 60 & g=$!; bash "$D/deck_gpu.sh" 1100 $g 2> "$T/log" & w=$!; until_said "left alone"; sleep 1.2
want "a clock somebody set stays" "manual 900" "left alone"
echo auto > "$T/level"; until_said "was put on Auto"
want "that clock switched off during the game" "manual 1100" "put on Auto after"
kill -9 $g; wait $w
want "and back when the game ends" "auto 1100" "back on Auto"
begin manual 1100; sleep 60 & g=$!; bash "$D/deck_gpu.sh" 1100 $g 2> "$T/log" & w=$!; until_said "left alone"; kill -9 $g; wait $w
want "the same clock set by hand stays after the game" "manual 1100" "left as it is now"
begin; sleep 60 & g=$!; bash "$D/deck_gpu.sh" 1100 $g 2> "$T/log" & w=$!; until_said "while the game runs"; kill -9 $w $g; wait $w $g 2> /dev/null
want "the helper killed with the game leaves the clock" "manual 1100" "while the game runs"
: > "$T/log"; sleep 60 & g=$!; bash "$D/deck_gpu.sh" 1100 $g 2> "$T/log" & w=$!; until_said "while the game runs"
want "the next start knows it as its own" "manual 1100" "still at 1100 MHz from the last run"
kill -9 $g; wait $w
want "and puts it back" "auto 1100" "back on Auto"
begin manual 1100; sleep 60 & g=$!; bash "$D/deck_gpu.sh" 1100 $g 2> "$T/log" & w=$!; until_said "left alone"; kill -9 $g; wait $w
want "no note is left from a run that ended well" "manual 1100" "left as it is now"
begin; sleep 60 & g=$!; bash "$D/deck_gpu.sh" 1100 $g 2>> "$T/log" & w=$!; until_said "while the game runs"; bash "$D/deck_gpu.sh" back 2>> "$T/log"
sleep 1.5; want "the closing game puts it back" "auto 1100" "is closing"
kill -9 $g; wait $w; [ "$(grep -c . "$T/log")" = 2 ] && [ ! -e "$T/note" ] && echo "  ok: and the helper has nothing to add" || { echo "  WRONG: $(cat "$T/log")"; bad=1; }
begin manual 900; bash "$D/deck_gpu.sh" back 2> "$T/log"; want "nothing of ours: nothing put back" "manual 900" ""
begin; sleep 60 & g=$!; bash "$D/deck_gpu.sh" 1100 $g 2> "$T/log" & w=$!; until_said "while the game runs"; kill -9 $w $g; wait $w $g 2> /dev/null; echo 1600 > "$T/clock"
: > "$T/log"; sleep 60 & g=$!; bash "$D/deck_gpu.sh" 1100 $g 2> "$T/log" & w=$!; until_said "while the game runs"
want "Steam's 1600 after a run that ended with its helper" "manual 1100" "still at 1600 MHz from the last run"
kill -9 $g; wait $w; want "and back" "auto 1100" "back on Auto"
begin; sleep 60 & g=$!; bash "$D/deck_gpu.sh" 1100 $g 2> "$T/log" & w=$!; until_said "while the game runs"; kill -9 $g; until_said "has ended"
echo manual > "$T/level"; echo 1600 > "$T/clock"; until_said "again"; wait $w
want "Steam's 1600 a moment after the end" "auto 1600" "Steam changed the graphics clock: back on Auto again"
[ ! -e "$T/note" ] || { echo "  WRONG: a note is left"; bad=1; }
begin; sleep 60 & g=$!; bash "$D/deck_gpu.sh" 1100 $g 2> "$T/log" & w=$!; until_said "while the game runs"; echo 1600 > "$T/clock"; until_said "during the game"; kill -9 $g; wait $w
want "1600 chosen during the game stays" "manual 1600" "set to 1600 MHz during the game: left there"
: > "$T/log"; sleep 60 & g=$!; bash "$D/deck_gpu.sh" 1100 $g 2> "$T/log" & w=$!; until_said "left alone"; kill -9 $g; wait $w
want "and the next start leaves it alone" "manual 1600" "left alone"
begin; sleep 60 & g=$!; bash "$D/deck_gpu.sh" 1100 $g 2> "$T/log" & w=$!; until_said "while the game runs"; kill -9 $g; until_said "has ended"
sleep 60 & g=$!; bash "$D/deck_gpu.sh" 1100 $g 2>> "$T/log" & v=$!; for i in $(seq 40); do [ "$(cat "$T/level")" = manual ] && break; sleep 0.1; done; wait $w
want "started again at once: the old helper doesn't touch the new game's clock" "manual 1100" "while the game runs"
kill -9 $g; wait $v; want "and back after that one" "auto 1100" "back on Auto"
begin auto 200 "Some PC"; go 1100 $$;   want "not a Deck" "auto 200" "not a Steam Deck"
begin; go 0 $$;                         want "0 = off" "auto 200" ""
begin; go fast $$;                      want "not a number" "auto 200" "not a number"
# In a box: the helper runs on the Deck itself, and lives on when the box and everything in it is gone.
mkdir -p "$T/h/usr/lib" "$T/h/usr/bin"
printf '#!/usr/bin/env bash\nshift 2\nexec "$@"\n' > "$T/h/usr/lib/ld-linux-x86-64.so.2"
cat > "$T/h/usr/bin/systemd-run" <<'S'
#!/usr/bin/env bash
[ -f "$ST/nounit" ] && exit 1
while [ "$1" != -- ]; do shift; done; shift
( "$@" < /dev/null > /dev/null 2>> "$ST/log" & )
S
chmod +x "$T/h/usr/lib/ld-linux-x86-64.so.2" "$T/h/usr/bin/systemd-run"
gone() { local i; for i in $(seq 60); do [ -e "$T/note.host" ] || return; sleep 0.1; done; }
begin; sleep 60 & g=$!; GT5_DECK_HOST="$T/h" bash "$D/deck_gpu.sh" 1100 $g 2>> "$T/log"; until_said "while the game runs"
want "in a box: set from the Deck, the one in the box has ended" "manual 1100" "while the game runs"
GT5_DECK_HOST="$T/h" bash "$D/deck_gpu.sh" back 2>> "$T/log"
want "in a box: the closing game leaves it to the one on the Deck" "manual 1100" "while the game runs"
kill -9 $g; wait $g 2> /dev/null; gone
want "in a box: back when the game is gone" "auto 1100" "the game has ended: graphics clock back on Auto"
begin; sleep 60 & g=$!; GT5_DECK_HOST="$T/h" bash "$D/deck_gpu.sh" 1100 $g 2>> "$T/log"; until_said "while the game runs"
kill -9 $g; wait $g 2> /dev/null; echo 1600 > "$T/clock"; gone
want "in a box: Steam's 1600 before the helper looks" "auto 1600" "the game has ended: graphics clock back on Auto"
begin; touch "$T/nounit"; sleep 60 & g=$!; GT5_DECK_HOST="$T/h" bash "$D/deck_gpu.sh" 1100 $g 2> "$T/log" & w=$!; until_said "while the game runs"
want "in a box without the user's systemd: as before" "manual 1100" "while the game runs"
rm -f "$T/nounit"; kill -9 $g; wait $w
want "and back as before" "auto 1100" "back on Auto"
begin manual 1600; echo "1100 4194000" > "$T/note.closing"; sleep 60 & g=$!; bash "$D/deck_gpu.sh" 1100 $g 2> "$T/log" & w=$!; until_said "while the game runs"
want "a run cut off while it put the clock back" "manual 1100" "still at 1600 MHz from the last run"
kill -9 $g; wait $w
begin; touch "$T/refuse"; go 1100 $$;   want "SteamOS says no" "auto 200" "could not be set"
begin; touch "$T/broken"; go 1100 $$;   want "SteamOS' service is not there" "auto 200" "left alone"
begin; rm "$T/bin/steamosctl"; go 1100 $$; want "no steamosctl" "auto 200" "no steamosctl here"
[ $bad = 0 ] && echo "test_deck_gpu: ok"
exit $bad
