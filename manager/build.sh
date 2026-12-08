#!/bin/sh
# Builds Better Exploration v1.00 (both forms) from source.
# Requires: llvm-mingw 20251118 (x86_64-w64-mingw32-gcc, x86_64-w64-mingw32-windres) and python3
# (or set PYTHON, for example PYTHON="py -3.12").
# Usage: sh build.sh <game data source> <dinput8.dll>
#   game data source: the released DesorusMods_Manager.exe of the Better Exploration package
#                     (it has all the game data; see installer/extract_data.py)
#   dinput8.dll:      from the official Ultimate ASI Loader release by ThirteenAG
#                     (dinput8-x64.zip, version 10.0.2, build 56fa0b0); it becomes winmm.dll
# Output in build/: Install_BetterExploration.exe, Uninstall_BetterExploration.exe,
#                   DesorusMods_Manager.exe
set -e
# full paths (Windows form in Git Bash), before changing folder
abs() { echo "$(cd "$(dirname "$1")" && (pwd -W 2>/dev/null || pwd))/$(basename "$1")"; }
SRC=$(abs "$1")
LOADER=$(abs "$2")
cd "$(dirname "$0")"
PY=${PYTHON:-python3}
mkdir -p build
cd build
$PY ../installer/extract_data.py "$SRC"
$PY -c "import hashlib,sys; h=hashlib.sha512(open(sys.argv[1],'rb').read()).hexdigest(); sys.exit(0 if h.startswith('b9383701c32d35de5a84d1a582f1c36f63092192839cc0ca') else 'dinput8.dll is not the expected release (SHA512)')" "$LOADER"
cp "$LOADER" winmm.dll
CC=x86_64-w64-mingw32-gcc
DLL="-O2 -Wall -shared -s -static-libgcc -Wl,--no-insert-timestamp -I../common -I../mod"
# standalone form: version.dll with everything inside
$CC $DLL -DSTANDALONE -Wl,--image-base,0x1c4400000 -o version.dll \
  ../mod/better_exploration.c ../common/sigscan.c ../common/dmlog.c ../common/hook.c ../common/dmshared.c ../mod/exports.S ../mod/version.def
# manager form: the mod, the core and the game data for the core
$CC $DLL -Wl,--image-base,0x1c4400000 -o BetterExploration.dll ../mod/better_exploration.c
$CC $DLL -Wl,--image-base,0x1c4600000 -o DesorusMods.asi \
  ../core/desorusmods.c ../common/sigscan.c ../common/dmlog.c ../common/hook.c ../common/dmshared.c
$PY ../core/make_forgedata.py . BetterExploration.forgedata
cp ../installer/manifest.xml ../manager/UltimateASILoader_LICENSE.txt ../manager/BetterExploration.manifest .
cp ../manager/README.txt README.txt
x86_64-w64-mingw32-windres ../installer/resources.rc -O coff -o resources.o -I ../installer
EXE="-O2 -Wall -municode -static -s -mwindows -Wl,--no-insert-timestamp resources.o"
$CC $EXE ../installer/installer.c -o Install_BetterExploration.exe -lshell32
$CC $EXE -DUNINSTALL ../installer/installer.c -o Uninstall_BetterExploration.exe -lshell32
# the manager is the same file in the package of every mod of mine; PKG_NAME is the mod it brings
$CC $EXE '-DPKG_NAME="BetterExploration"' ../manager/manager.c -o DesorusMods_Manager.exe -lshell32
echo done
