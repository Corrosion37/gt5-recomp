#!/usr/bin/env bash
# setup.sh turns the Steam Deck settings on once on a Deck, and never against a choice that was made (check_build.sh runs it).
#   bash test_deck_setup.sh <setup.sh>
set -u
S="$1"; T="$(mktemp -d)"; G= Y= N= R=
GT5="$T/GT5"; STATE="$T/.gt5"; mkdir -p "$GT5"
eval "$(sed -n '/^deck_line() {/,/^if \[ -n "\$DECK" \]; then/p' "$S" | sed '$d')"
bad=0; want() { if [ "$1" = "$2" ]; then echo "ok   $3"; else echo "BAD  $3: got <$1>"; bad=1; fi; }
clean() { rm -f "$T/GT5/settings.sh" "$T/.gt5/deck-asked"; }
echo Galileo > "$T/dmi"; export GT5_DECK_DMI="$T/dmi"
clean; deck_first > "$T/out"; want "$(grep -c GT5_PRESET=deck "$GT5/settings.sh")" 1 "a new Deck: on"; want "$(grep -c 'settings: on' "$T/out")" 1 "says so"
deck_first > "$T/out"; want "$(cat "$T/out")" "" "second run: silent"; want "$(grep -c GT5_PRESET=deck "$GT5/settings.sh")" 1 "one line"
deck_write off; deck_first > "$T/out"; want "$(grep -c GT5_PRESET "$GT5/settings.sh")" 0 "turned off: stays off"
clean; echo 'export LD_ANISO=4' > "$GT5/settings.sh"; deck_first > /dev/null; want "$(paste -sd'|' "$GT5/settings.sh")" 'export LD_ANISO=4|export GT5_PRESET=deck' "own lines stay"
sed -i '/GT5_PRESET/d' "$GT5/settings.sh"; deck_first; want "$(cat "$GT5/settings.sh")" 'export LD_ANISO=4' "taken out by the settings program: stays out"
clean; echo Z790 > "$T/dmi"; deck_first; want "$(ls "$GT5")" "" "another PC: nothing"
rm -rf "$T"; exit $bad
