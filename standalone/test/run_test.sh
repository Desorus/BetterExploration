#!/bin/sh
# Builds and runs the test of the mod against the game executable (the game does not start).
# Requires: llvm-mingw 20251118 (x86_64-w64-mingw32-gcc).
# Usage: sh run_test.sh <ACValhalla.exe or ACValhalla_Plus.exe> [Better Movement source folder]
# With the second argument, Better Movement (its mod/ folder) is loaded together with the mod.
set -e
abs() { echo "$(cd "$(dirname "$1")" && (pwd -W 2>/dev/null || pwd))/$(basename "$1")"; }
EXE=$(abs "$1")
BM=""
[ -n "$2" ] && BM=$(abs "$2")
cd "$(dirname "$0")/.."
mkdir -p build/test
CC="x86_64-w64-mingw32-gcc -O2 -Icommon -Imod"
if [ -n "$BM" ]; then
  $CC -I"$BM/mod" -c test/bm_unit.c -o build/test/bm.o
  $CC -DWITH_BM test/test.c build/test/bm.o -o build/test/test.exe -Wl,--image-base,0x10000000
else
  $CC test/test.c -o build/test/test.exe -Wl,--image-base,0x10000000
fi
# all the parts, then each part alone
fail=0
for p in 15 1 2 4 8; do
  echo "== parts $p"
  ./build/test/test.exe "$EXE" $p > build/test/parts_$p.txt || fail=1
  if [ $p = 15 ]; then cat build/test/parts_$p.txt; else grep -E "FAIL|ok, " build/test/parts_$p.txt || true; fi
done
exit $fail
