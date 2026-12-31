#!/bin/sh
# Builds build/sa/wc3 (32-bit Linux): the port's code (src/port, as the DLL
# build compiles it but for i686 Linux) and the platform layer (sa/).
# The tables from WC3W.EXE are in sa/gen (sa/tools/update_tables.sh); no game
# files are needed to build.
set -e
cd "$(dirname "$0")/.."
B=${SA_OUT:-build/sa}   # (SA_OUT: another output folder, e.g. for a test build)
mkdir -p $B/obj
CC=${CC:-clang}   # (CC: another clang, e.g. clang-21)
PORT="--target=i686-linux-gnu -O2 -ffreestanding -fno-builtin -fno-stack-protector -mno-sse -fwrapv -freg-struct-return -fno-pic -fms-extensions -malign-double -mms-bitfields -mlong-double-64 -Wall -Wno-unused-parameter -Wno-ignored-attributes -Wno-microsoft-cast -c"
PLAT="--target=i686-linux-gnu -O2 -g -fno-pic -fno-stack-protector -mno-sse -freg-struct-return -fms-extensions -Wall -Wno-unused-parameter -Wno-ignored-attributes -Wno-unused-function -c"
OBJS=""
NEWH=$(ls -t src/*.h src/port/*.h | head -1)   # (any header newer than an object: recompile it)
for f in src/port/*.c; do
  o=$B/obj/$(basename "$f" .c).o
  if [ ! -f "$o" ] || [ "$f" -nt "$o" ] || [ "$NEWH" -nt "$o" ]; then $CC $PORT "$f" -o "$o"; fi
  OBJS="$OBJS $o"
done
for f in sa/*.c; do
  o=$B/obj/sa_$(basename "$f" .c).o
  $CC $PLAT -idirafter /usr/include/x86_64-linux-gnu "$f" -o "$o"   # (FFmpeg's headers, for hdmovie.c)
  OBJS="$OBJS $o"
done
$CC --target=i686-linux-gnu -no-pie -rdynamic -o $B/wc3 $OBJS -ldl -lpthread -lm
echo built $B/wc3
