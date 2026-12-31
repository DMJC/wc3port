#!/bin/sh
# Builds build/sa64/wc3 (64-bit x86-64 Linux): the same sources as
# sa/build.sh. The game's data stays in its 32-bit layout: the exe's
# sections at their original addresses, every pointer the game stores 4
# bytes wide (P32 in the port, src/port.h), and everything it can point at
# below 2 GB (this binary linked low, the C heap kept low, the game's stack
# and its threads' stacks mapped low: loader.c).
set -e
cd "$(dirname "$0")/.."
B=build/sa64
mkdir -p $B/obj $B/gen
EXE=${WC3SA_EXE:-$HOME/Games/gog/wing-commander-iii-heart-of-the-tiger-30th-anniversary-edition/Kilrathi_Saga/WC3W.EXE}
grep -ohE '\{0x00[0-9a-f]{6}, \(void \*\)' src/port/*.c src/port/*_gen.h | grep -oE '0x00[0-9a-f]{6}' | sed 's/0x00//' > $B/gen/hooked.txt
python3 -I sa/tools/gen.py "$EXE" $B/gen sa/data/functions.txt $B/gen/hooked.txt
COMMON="--target=x86_64-linux-gnu -O2 -g -fno-omit-frame-pointer -fno-pic -fno-stack-protector -fms-extensions -std=gnu2x -Wall -Wno-unused-parameter -Wno-ignored-attributes -c"
PORT="$COMMON $EXTRA_PORT -DPORT_NO_TESTS -ffreestanding -fno-builtin -fwrapv -mms-bitfields -mlong-double-64 -Wno-microsoft-cast -Wno-int-to-pointer-cast -Wno-pointer-to-int-cast -Wno-unused-variable -Wno-unused-function -Werror=incompatible-pointer-types -Werror=int-conversion"
PLAT="$COMMON -g -I$B -Wno-unused-function -Wno-int-to-pointer-cast -Wno-pointer-to-int-cast"
OBJS=""
NEWH=$(ls -t src/*.h src/port/*.h | head -1)   # (any header newer than an object: recompile it)
for f in src/port/*.c; do
  case $f in */probe.c|*/trace.c) continue;; esac   # (the DLL's test tools)
  o=$B/obj/$(basename "$f" .c).o
  if [ ! -f "$o" ] || [ "$f" -nt "$o" ] || [ "$NEWH" -nt "$o" ]; then clang $PORT "$f" -o "$o" & fi
  OBJS="$OBJS $o"
done
wait
for f in sa/*.c; do
  o=$B/obj/sa_$(basename "$f" .c).o
  clang $PLAT "$f" -o "$o"
  OBJS="$OBJS $o"
done
# linked at 256 MB: below 4 GB (the game stores this code's addresses in 4 bytes) and clear of the exe's image at 4 MB
clang --target=x86_64-linux-gnu -no-pie -rdynamic -Wl,-Ttext-segment=0x10000000 -o $B/wc3 $OBJS -ldl -lpthread -lm
echo built $B/wc3
