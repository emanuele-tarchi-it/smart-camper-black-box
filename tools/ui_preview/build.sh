#!/bin/sh
# Uso: tools/ui_preview/build.sh <cartella M5GFX> <cartella immagini>
# Dopo "pio run" M5GFX si trova in .pio/libdeps/m5stack-core/M5GFX
set -eu
root=$(cd "$(dirname "$0")/../.." && pwd)
gfx=$1
out=$2
build=$(mktemp -d)
trap 'rm -rf "$build"' EXIT
mkdir -p "$out"
flags="-O1 -w -DLGFX_LINUX_FB -I$gfx/src -I$root/include -I$root/lib/jbd -I$root/lib/bordo_core -I$root/src"
objects=""
n=0
for file in $(find "$gfx/src/lgfx/utility" "$gfx/src/lgfx/Fonts" -name '*.c') ; do
  n=$((n + 1)); cc $flags -c "$file" -o "$build/$n.o"; objects="$objects $build/$n.o"
done
for file in $(find "$gfx/src/lgfx/v1" -name '*.cpp' -not -path '*/platforms/*' -not -path '*/panel/*' -not -path '*/touch/*') \
            "$root"/lib/jbd/*.cpp "$root"/lib/bordo_core/*.cpp "$root/src/Display.cpp" "$root/tools/ui_preview/main.cpp"; do
  [ -f "$file" ] || continue
  n=$((n + 1)); c++ -std=gnu++17 $flags -c "$file" -o "$build/$n.o"; objects="$objects $build/$n.o"
done
c++ $objects -lpthread -o "$build/preview"
"$build/preview" "$out"
