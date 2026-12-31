#!/bin/sh
# usage: sa/tools/package.sh <version>
# Packs the built standalones (build/sa64/wc3 and build/sa/wc3: run
# sa/build64.sh and sa/build.sh first) into dist/wc3port-<version>-linux.tar.gz
# with the wc3port launcher, the README and the licence, and writes its
# SHA-256 beside it. Used by .github/workflows/release.yml.
set -e
cd "$(dirname "$0")/../.."
V=${1:?usage: package.sh <version>}
N=wc3port-$V-linux
for b in build/sa64/wc3 build/sa/wc3; do [ -f $b ] || { echo "missing $b (build it first)"; exit 1; }; done
rm -rf dist/$N; mkdir -p dist/$N/bin
objcopy --strip-debug build/sa64/wc3 dist/$N/bin/wc3-x86_64   # (symbols stay: crash reports name functions)
objcopy --strip-debug build/sa/wc3 dist/$N/bin/wc3-i686
cp sa/dist/wc3port dist/$N/wc3port
cp sa/dist/README.txt dist/$N/README.txt
cp LICENSE dist/$N/LICENSE
chmod 755 dist/$N/wc3port dist/$N/bin/*
printf '%s\n' "$V" > dist/$N/VERSION
tar -C dist -czf dist/$N.tar.gz $N
(cd dist && sha256sum $N.tar.gz > $N.tar.gz.sha256)
echo "packed dist/$N.tar.gz"
