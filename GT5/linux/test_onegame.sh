#!/usr/bin/env bash
# test_onegame.sh -- one game per install: play.sh as it is and src/gt5_onegame.c as it is, with a program that only waits
# in the game's place (check_build.sh runs it; needs flock and python3).
D="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
command -v flock > /dev/null 2>&1 || { echo "no flock here: not tested"; exit 0; }
T="$(cd "$(mktemp -d)" && pwd -P)"
G="$T/GT5"
end_all() { local p; for p in $(jobs -p); do kill -9 "$p" 2> /dev/null; done; }
trap 'end_all; rm -rf "$T"' EXIT
mkdir -p "$G/build-linux" "$G/hdd1" "$G/logs"
cp "$D/../play.sh" "$G/play.sh"
"${CC:-clang}" -O2 -Wall -D_GNU_SOURCE -DGT5_ONE_WAIT_MS=1000 -DGT5_ONE_START_MS=1000 "$D/test_onegame.c" "$D/../src/gt5_onegame.c" -o "$G/build-linux/gt5" || exit 1
bad=0
ok() { if [ "$1" -eq 0 ]; then echo "  ok: $2"; else echo "  WRONG: $2"; bad=1; fi; }
said() { local i; for i in $(seq 100); do grep -q "$2" "$1" 2> /dev/null && return 0; sleep 0.1; done; return 1; }
born() { sed 's/.*) //' "/proc/$1/stat" | cut -d' ' -f20; }                # field 22: when it was started
words() { printf '%s %s\n%s\n' "$1" "$(($(born "$1") + ${3:-0}))" "$2"; }  # a process as gt5.lock words it
unset DISPLAY WAYLAND_DISPLAY GT5_MANY
lock="$G/hdd1/gt5.lock"; game="$G/build-linux/gt5"

bash "$G/play.sh" < /dev/null > /dev/null 2>&1 & a=$!
said "$G/logs/play.err" "the game runs"; ok $? "play.sh starts the game"
[ "$(cat "$lock")" = "$(words "$a" "$game")" ]; ok $? "gt5.lock names the process, its start time and its program"
PS3_HDD1_ROOT="$G/hdd1" "$game" 2> "$T/two"; [ $? -eq 23 ] && grep -q "this run ends" "$T/two" && ! grep -q "the game runs" "$T/two"
ok $? "the game started a second time: ends with 23 before anything of the game"
PS3_HDD1_ROOT="$G/hdd1" GT5_MANY=1 ONETEST_S=0 "$game" 2> "$T/two"; [ $? -eq 0 ] && grep -q "GT5_MANY=1" "$T/two" && grep -q "the game runs" "$T/two"
ok $? "GT5_MANY=1: both run"
[ "$(head -n1 "$lock" | cut -d' ' -f1)" = "$a" ]; ok $? "the file is still the first one's"
mkdir "$T/other"; PS3_HDD1_ROOT="$T/other" ONETEST_S=0 "$game" 2> "$T/two"; ok $? "another install: starts beside it"
bash "$G/play.sh" < /dev/null > /dev/null 2> "$T/two"; [ $? -eq 23 ] && grep -q "already running (process $a)" "$T/two" && kill -0 "$a"
ok $? "play.sh a second time without a terminal: 23, the first one stays"
python3 - "$G/play.sh" > "$T/pty" 2>&1 <<'P' &
import os, pty, sys
sent = []
def read(fd):
    b = os.read(fd, 1024)
    if b"[y/N]" in b and not sent: sent.append(1); os.write(fd, b"y\n")
    return b
os.environ["ONETEST_S"] = "3"
sys.exit(os.waitstatus_to_exitcode(pty.spawn(["bash", sys.argv[1]], read, lambda fd: b"")))
P
b=$!
wait "$a" 2> /dev/null; ! kill -0 "$a" 2> /dev/null; ok $? "play.sh in a terminal, answered y: the old one is ended"
wait "$b"; [ $? -eq 0 ] && grep -q "the game runs" "$G/logs/play.err"; ok $? "  ... and the new one runs"
[ "$(head -n1 "$lock" | cut -d' ' -f1)" != "$a" ] && flock -n "$lock" true; ok $? "after it the way is free, though the file is still there"
# The number of ANOTHER program in a held file, as after Linux gave it out again: never ended.
cp "$game" "$T/another program"
env -u PS3_HDD1_ROOT "$T/another program" 2> "$T/by" & by=$!
said "$T/by" "the game runs"; ok $? "another program runs"
held() {    # held <words> <exit code> <it still runs: 0 or 1> <what>
    printf '%s' "$1" > "$lock"
    exec 8< "$lock"; flock -n 8 || { ok 1 "$4 (the test can't hold the file)"; exec 8<&-; return; }
    PS3_HDD1_ROOT="$G/hdd1" "$game" --end-other 2> "$T/two" 8<&-; local c=$?
    [ "$3" -eq 1 ] && wait "$by" 2> /dev/null
    kill -0 "$by" 2> /dev/null; local up=$?
    exec 8<&-
    [ "$c" -eq "$2" ] && [ "$up" -eq "$3" ]; ok $? "$4"
}
held "$(words "$by" /opt/GT5/build-linux/gt5)" 23 0 "another program's number, the right start time but another path: not ended"
held "$(words "$by" "$T/another program" 1)" 23 0 "another program's number, the right path but another start time: not ended"
held "$(words "$by" /opt/GT5/build-linux/gt5 1)" 23 0 "another program's number, neither: not ended"
held "$by" 23 0 "another program's number alone: not ended"
held "$(words "$by" "$T/another program")" 23 1 "number, start time and path all its own: ended (the file stays held by the test: 23)"
[ $bad -eq 0 ] && echo "all ok" || { echo "WRONG, see above"; exit 1; }
