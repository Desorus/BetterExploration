# Better Exploration v1.00

Source code of my mod Better Exploration for Assassin's Creed Valhalla (game version 1.8.0).

Mod page: https://www.nexusmods.com/assassinscreedvalhalla/mods/435

- `standalone/`: installer and uninstaller of the standalone version.
- `manager/`: the manager version.

## How to build

You need Windows with Git Bash, [llvm-mingw 20251118](https://github.com/mstorsjo/llvm-mingw/releases) in the PATH and Python 3. If `python3` is not available, set `PYTHON`, for example `export PYTHON="py -3.12"`.

The game data is not part of the source. The build scripts read it from the released executables.

Standalone version:

```
sh standalone/build.sh <path to the released Install_BetterExploration.exe>
```

Manager version, which also needs `dinput8.dll` from `dinput8-x64.zip` of [Ultimate ASI Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader) 10.0.2 (build 56fa0b0) by ThirteenAG:

```
sh manager/build.sh <path to the released DesorusMods_Manager.exe> <path to dinput8.dll>
```

The results are in the `build` folder next to each script.

## SHA256 of the released executables

Building from this source gives these exact files:

```
0c05ea996713a9c8a99bc9903df47aadc748746df6d91bce4857e0696613c771  Install_BetterExploration.exe
838b46d1953a064206d62b584396a130ebb9017ad906294e02aa84a68b98f525  Uninstall_BetterExploration.exe
36d27ab47c57bab71933773d2babc0b9394e4560d9bd6b5ac3e93110d98bd210  DesorusMods_Manager.exe
```
