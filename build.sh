#!/bin/sh
# Builds build/WC3EN.dll (i686, freestanding: no CRT, no SDK headers).
set -e
cd "$(dirname "$0")"
mkdir -p build
llvm-dlltool -m i386 -k -d tools/kernel32.def -l build/kernel32.lib
llvm-dlltool -m i386 -k -d tools/user32.def -l build/user32.lib
CFLAGS="--target=i686-pc-windows-msvc -O2 -ffreestanding -fno-builtin -fno-stack-protector -mno-sse -fwrapv -Wall -Wno-unused-parameter -c"
OBJS=""
for f in src/main.c src/port/*.c; do
  o=build/$(basename "$f" .c).obj
  clang $CFLAGS "$f" -o "$o"
  OBJS="$OBJS $o"
done
lld-link /nologo /dll /entry:DllMain@12 /nodefaultlib /machine:x86 /def:src/wc3en.def \
  /base:0x10000000 $OBJS build/kernel32.lib build/user32.lib /out:build/WC3EN.dll /map:build/WC3EN.map
echo built build/WC3EN.dll
