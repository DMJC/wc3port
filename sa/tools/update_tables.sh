#!/bin/sh
# usage: sa/tools/update_tables.sh [WC3W.EXE]
# Regenerates sa/gen/ (the tables the standalone build needs from the game's
# executable: sections, import slots, static initialisers, function names
# and one-instruction stubs; addresses and names only, no code). Run it
# after sa/data/functions.txt or sa/data/entries.txt change; the build itself
# needs no game files.
set -e
cd "$(dirname "$0")/../.."
EXE=${1:-${WC3SA_EXE:-$HOME/Games/gog/wing-commander-iii-heart-of-the-tiger-30th-anniversary-edition/Kilrathi_Saga/WC3W.EXE}}
[ -f "$EXE" ] || { echo "no WC3W.EXE at $EXE (give its path)"; exit 1; }
[ -L sa/gen ] && rm sa/gen
python3 -I sa/tools/gen.py "$EXE" sa/gen sa/data/functions.txt
