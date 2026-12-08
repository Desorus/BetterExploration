#!/bin/sh
# Builds Better Exploration v1.00 (standalone form) from source.
# Requires: llvm-mingw 20251118 (x86_64-w64-mingw32-gcc, x86_64-w64-mingw32-windres) and python3
# (or set PYTHON, for example PYTHON="py -3.12").
# Usage: sh build.sh <Install_BetterExploration.exe>
#   the released installer has the game data (see installer/extract_data.py)
# Output in build/: Install_BetterExploration.exe, Uninstall_BetterExploration.exe
set -e
# full paths (Windows form in Git Bash), before changing folder
abs() { echo "$(cd "$(dirname "$1")" && (pwd -W 2>/dev/null || pwd))/$(basename "$1")"; }
SRC=$(abs "$1")
cd "$(dirname "$0")"
PY=${PYTHON:-python3}
mkdir -p build
cd build
$PY ../installer/extract_data.py "$SRC" --standalone
CC=x86_64-w64-mingw32-gcc
DLL="-O2 -Wall -shared -s -static-libgcc -Wl,--no-insert-timestamp -I../common -I../mod"
$CC $DLL -DSTANDALONE -Wl,--image-base,0x1c4400000 -o version.dll \
  ../mod/better_exploration.c ../common/sigscan.c ../common/dmlog.c ../common/hook.c ../common/dmshared.c ../mod/exports.S ../mod/version.def
cp ../installer/manifest.xml .
x86_64-w64-mingw32-windres ../installer/resources.rc -O coff -o resources.o -I ../installer
EXE="-O2 -Wall -municode -static -s -mwindows -Wl,--no-insert-timestamp resources.o"
$CC $EXE ../installer/installer.c -o Install_BetterExploration.exe -lshell32
$CC $EXE -DUNINSTALL ../installer/installer.c -o Uninstall_BetterExploration.exe -lshell32
echo done
