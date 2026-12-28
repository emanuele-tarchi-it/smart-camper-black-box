#!/bin/sh
# Uso: tools/ui_preview/build.sh <cartella M5GFX> <cartella immagini>
# Serve libsodium-dev. Dopo "pio run" M5GFX si trova in .pio/libdeps/m5stack-core/M5GFX
set -eu
root=$(cd "$(dirname "$0")/../.." && pwd)
gfx=$1
out=$2
build=$(mktemp -d)
trap 'rm -rf "$build"' EXIT
mkdir -p "$out"
flags="-O1 -w -DLGFX_LINUX_FB -I$gfx/src -I$root/include -I$root/src"
for dir in "$root"/lib/* "$root"/drivers/victron-instant-readout/lib/*; do flags="$flags -I$dir"; done
objects=""
n=0
for file in $(find "$gfx/src/lgfx/utility" "$gfx/src/lgfx/Fonts" -name '*.c') ; do
  n=$((n + 1)); cc $flags -c "$file" -o "$build/$n.o"; objects="$objects $build/$n.o"
done
for file in $(find "$gfx/src/lgfx/v1" -name '*.cpp' -not -path '*/platforms/*' -not -path '*/panel/*' -not -path '*/touch/*') \
            "$root"/lib/*/*.cpp "$root"/drivers/victron-instant-readout/lib/*/*.cpp "$root/src/Display.cpp" "$root/tools/ui_preview/main.cpp"; do
  [ -f "$file" ] || continue
  n=$((n + 1)); c++ -std=gnu++17 $flags -c "$file" -o "$build/$n.o"; objects="$objects $build/$n.o"
done
c++ $objects -lsodium -lpthread -o "$build/preview"
"$build/preview" "$out"
