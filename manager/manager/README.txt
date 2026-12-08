BETTER EXPLORATION v1.00
Assassin's Creed Valhalla (PC)
===============================

More control over what the game shows while you explore, so you can
immerse yourself more in this vast world. The goal is to give the
player a stronger feeling of discovery and surprise.

Everything is set in the game's own settings menu, and every new text
is translated into all the languages the game supports. The values you
choose are saved like any other setting of the game: you do not have
to set them again every time you start the game.

There are two forms of this mod: the standalone form (installer and
uninstaller) and the manager form (DesorusMods manager). They are
separate. Do not mix them: before you change from one form to the
other, uninstall the first one.


EXPLORATION BEAMS
-----------------
Adds a third value to the Exploration Beams setting of the game:

    Settings > Gameplay > Exploration Beams:  Off / Limited / Full

- Limited and Full: same as the original game.
- Off: the Exploration Beams of wealth, mysteries, artifacts and small
  chests are not shown in the raven's view or from Viewpoints. This
  includes the enemies that carry a chest and the captains that
  carry an undiscovered wealth.

Every other beam (for example opals) is shown as in the original game.
The icons on the map and on the compass do not change.


COMPASS
-------
Adds a third value to the Compass setting of the game:

    Settings > Interface > Compass:  No / Yes / No Icons

- No: no compass (same as the original game).
- Yes: normal compass (same as the original game).
- No Icons: the compass bar and the cardinal points stay, but no icons
  are shown. "Yes" brings every icon back.


TERRITORY PANEL
---------------
Adds a third value to the Territory Panel setting of the game:

    Settings > Interface > Territory Panel:  No / Yes / Map Only

- Yes: same as the original game.
- Map Only: the territory panel is hidden on the HUD, but it is still
  shown on the world map. This is what "No" did in the original game.
- No: the territory panel is hidden on the HUD and also on the world
  map. In the original game, "No" still showed it on the world
  map.

With any value, the raven still shows the progress panel of
Ravensthorpe when you fly over the settlement. With "No", it is not
shown on the world map.


LEGEND
------
The legend of the world map is reorganized into seven categories. The
icons of the expansions are added to these seven categories, so they
are no longer in separate groups without any order.

There are three new categories: Wealth, Mysteries and Artifacts, named
after the side activities of the game.

The categories and their icons, with the names the game uses, in the
order of the legend:

Player and Story
  Base game:     Eivor, Longship, Quest Objective, Untracked Quest,
                 Alliance Map, Settlement, Order of the Ancients Target
  Ireland:       Irish Outpost, Irish Longhouse, Children of Danu

Exploration
  Base game:     Harbor, High Point, Raid, Secret Entrance, Zealot
  Svartalfheim:  Shelter, Valkyrie Arena, Mylna Raid, Sinmara's Chosen,
                 Suttungr's Outrider

Wealth (new)
  Base game:     Ingot, Gear, Ability, Cargo
  Svartalfheim:  Silica Inciter

Mysteries (new)
  Base game:     Cairn, Offering Altar, Flyting, Treasure of Britain,
                 World Event, Legendary Animal, Lost Drengr, Daughter
                 of Lerion, Animus Anomaly, Fly Agaric, Standing Stone
  Ireland:       Trials of the Morrigan
  Francia:       Frankish Noble, Roman Excavation
  Svartalfheim:  Dwarven Altar, Mythical Memory, Dwarf in Distress

Artifacts (new)
  Base game:     Rigsogur Fragment, Treasure Hoard Map, Flying Paper,
                 Roman Artifact, Cursed Symbol
  Ireland:       Irish Cycle Fragment, Uí Néill Artifact
  Svartalfheim:  Jotun Blight, Heroic Saga, Uncut Gemstone,
                 Cosmetic Scheme

Services
  Base game:     Trader, Orlog, Stable, Drinking Challenge, Market,
                 Experienced Traveler (added by the mod)
  Ireland:       Trade Posts, Overseas Trading, Royal Demands,
                 Trade Chest
  Francia:       Rebel Mission, Blacksmith

Misc.
  Base game:     Community Photo, Personal Photo, Daily Concept Art,
                 Opal, Jomsviking, Avenge Quest

The Svartalfheim icons are now also listed in the legend outside
Svartalfheim, like the icons of the other expansions. In the original
game they were only listed in Svartalfheim, so in the other regions
you could not show or hide them from the legend.

The expansions are optional. Without an expansion, its icons do not
exist in the game and the categories show the rest of the icons.


COMPLETED MARKS ON THE WORLD MAP
--------------------------------
In the original game, when you hide the Exploration category in the
legend, the completed mark (X) of its activities is hidden too. The
mod changes this for Wealth, Mysteries and Artifacts: when you hide
them, the world map still shows the X of the activities you have
completed, so you still have some visual feedback of what you have
done. Activities that are not completed are hidden as usual.

This is only on the world map: the compass and the raven's view do
not change.


FIXES TO THE ORIGINAL GAME
--------------------------
- Svartalfheim: undiscovered locations (Silica Inciter, Mythical
  Memory, Dwarven Altar, Dwarf in Distress, Uncut Gemstone, Jotun
  Blight, Heroic Saga, Cosmetic Scheme, Valkyrie Arena, Shelter and
  Mylna Raid) were not hidden by any legend category. Now they are
  hidden with their own category.
- The Experienced Traveler (the NPC who marks locations on the map for
  a fee) was missing from the legend. Now he is in Services, right
  after the Market.


REQUIREMENTS
------------
- Assassin's Creed Valhalla for PC, version 1.8.0.
- The game data of the mod is only used if the game files are the
  expected original ones. If not, that part is not used.
- The game code is found by signatures (small pieces of the game code)
  and not by fixed addresses. Each part of the mod checks the game code
  first. If the game code is not as expected, that part stays off and
  the log says why.


MANAGER FORM (DESORUSMODS)
==========================
This form is for players who want to use several of my mods
together. It uses:

- The DesorusMods manager (DesorusMods_Manager.exe). It is the same
  program in the packages of all my mods: each package brings it with
  its own mod inside. A newer manager simply replaces the older one,
  because they have the same name.
- The Ultimate ASI Loader by ThirteenAG (winmm.dll), unchanged, from
  its official release (version 10.0.2, build 56fa0b0). SHA512:
  B9383701C32D35DE5A84D1A582F1C36F63092192839CC0CA15CD523E988B6C6D
  0BA04C09E604AE2AF38494528A1B7EF7148159530A7173A5811264A29280ED25
- The DesorusMods core (DesorusMods.asi): it loads my mods and makes
  the game see the changed game data in memory. No game file is
  changed.


INSTALL
-------
1. Close the game.
2. Copy DesorusMods_Manager.exe into the game folder (the folder that
   contains ACValhalla.exe). If there is an older one, replace it.
3. Run it. It asks for administrator rights, because the game folder
   is usually inside Program Files.
4. The window lists my mods. The first time, Better Exploration is
   added to the list and is already ticked, with all its parts. Leave
   ticked the parts you want:
   - Exploration Beams: the Off value of the Exploration Beams setting.
   - Compass: the No Icons value of the Compass setting.
   - Territory Panel: the Map Only value of the Territory Panel setting.
   - Legend: the reorganized map legend, its fixes and the completed
     marks on the world map.
   Parts that are not ticked stay as in the original game.
   Move the mouse over a mod, a part or a button to read what it does.
5. Press the button (Apply changes). The line next to it says what it
   will do.
6. Start the game.


CHOOSE THE PARTS
----------------
Close the game and open the manager. Tick the parts you want to add and
untick the parts you want to remove, then press the button. The line
next to it lists the changes (Will add, Will remove). "All parts" ticks
or unticks every part of the mod. If you untick all its parts, the mod
is deactivated.


ACTIVATE AND DEACTIVATE MY MODS
-------------------------------
Close the game and open the manager. A ticked box is an active mod.
Tick a mod to activate it and untick it to deactivate it. Then press
the button. The line next to it lists the changes (Will activate, Will
deactivate, Will update). With no changes, the button says No changes
and does nothing. "All mods" ticks or unticks every mod.

The manager keeps a copy of every mod it has seen in its library
(plugins\DesorusMods\Library), so you can activate a mod again at any
time without its package. A deactivated mod is removed from the game
with its logs and its settings, and stays in the library.

When no mod is active, the manager also removes the core and the
loader (only if it is mine), so the game runs as the original game.
The library and the manager stay.

The library keeps the parts you chose. A newer version of a mod keeps
them too.


UNINSTALL EVERYTHING
--------------------
The "Uninstall everything" button returns the game folder to its
original state, as it was before my mods. After asking, it deletes:
- all my mods, active or not, with their logs and settings;
- the mod library;
- the DesorusMods core and the loader (winmm.dll, only if it is mine);
- the manager itself.

The manager never changes the game files, so nothing else is needed.


FILES
-----
The manager creates these folders and files:

    winmm.dll  (the loader; only if there is no winmm.dll)
    plugins\DesorusMods\DesorusMods.asi  (the core)
    plugins\DesorusMods\UltimateASILoader_LICENSE.txt
    plugins\DesorusMods\Library\BetterExploration\  (the library copy)
        BetterExploration.dll
        BetterExploration.forgedata
        BetterExploration.manifest
        README.txt
    plugins\DesorusMods\BetterExploration\  (only while it is active)
        the same four files

When the game starts, the mod creates its logs in its folder:

    plugins\DesorusMods\BetterExploration\BetterExploration.log
    plugins\DesorusMods\BetterExploration\BetterExploration_2.log

Nothing else in the game folder is changed.


UNINSTALL
---------
To remove only this mod: deactivate it (see ACTIVATE AND DEACTIVATE MY
MODS). To remove all my mods and the manager: see UNINSTALL
EVERYTHING.


COMPATIBILITY
-------------
- Do not use it together with the standalone form of any of my mods.
  The manager checks this and changes nothing.
- If there is a winmm.dll from another program in the game folder, the
  manager does not change anything.
- My mods activated with this manager work together, including Better
  Movement.
- Other mods that change the same game data: the core only uses my
  changed game data if the game data is the original. If another mod
  changed it on disk, my change is skipped and the log says so.
- Ubisoft+ (ACValhalla_Plus.exe): the mod finds all its signatures in
  it, so it should work, but it has not been tested in the game yet.
  The same applies to Steam and Epic.


SOURCE AND BUILDING FROM SOURCE
-------------------------------
The source folder contains all my code:

- mod/        the game code part of the mod (C): version.dll for the
              standalone form and BetterExploration.dll for the
              manager form. sigs.h has the signatures.
- core/       the DesorusMods core (C) and make_forgedata.py.
- common/     code used by both: signature search, hooks, logs and
              the new texts and settings.
- installer/  installer and uninstaller of the standalone form (C),
              extract_data.py and the program icon (icon.ico).
- manager/    the DesorusMods manager (C).
- test/       a test that checks the signatures, every part of the mod
              and its texts against ACValhalla.exe, without starting
              the game.
- build.sh    builds everything.

The code of the Ultimate ASI Loader is not included (it is not mine
and it is public): see the link in CREDITS.

build.sh compiles everything from the source folder and gives the same
files as the released ones, byte for byte.

What you need:
- llvm-mingw, version 20251118 (x86_64-w64-mingw32-gcc and
  x86_64-w64-mingw32-windres):
  https://github.com/mstorsjo/llvm-mingw/releases/tag/20251118
- python3.
- dinput8.dll from the official Ultimate ASI Loader release
  (dinput8-x64.zip, version 10.0.2, build 56fa0b0). build.sh checks its
  SHA512.

The game data is not in the source, because it is from Ubisoft.
extract_data.py takes the changed entries from the released
DesorusMods_Manager.exe of this package and checks their CRC32.

Steps:
1. Put llvm-mingw/bin in your PATH.
2. Run:
       sh build.sh <DesorusMods_Manager.exe> <dinput8.dll>
3. The files are in source/build/.
4. Compare the SHA256 of DesorusMods_Manager.exe with the released
   file, for example with sha256sum. They must be the same.


GAME UPDATES
------------
If the game is updated, the mod may stop working, or the game may not
work well or may close. Then deactivate the mod (or use Uninstall
everything) and wait for a new version of the mod.


TROUBLESHOOTING
---------------
- If the game does not start, the mod does not work, or the game does
  not work well: use Uninstall everything and verify the game files in
  your launcher (Ubisoft Connect, Steam or Epic Games).
- If an option of the mod does nothing, open the log of the mod (see
  LOGS). It shows which parts are on and which are off, and why.

If you report a problem, please send the log files.


LOGS
----
The mod writes a log every time the game starts, in its own folder:

    plugins\DesorusMods\BetterExploration\BetterExploration.log
    plugins\DesorusMods\BetterExploration\BetterExploration_2.log

There may be one or two logs: the second one (_2.log) is only created
when two game processes run at the same time. They are written again
every time the game starts, and each one is at most 64 KB. They
contain:
- the game file name, its size and the store, and the version of the
  mod;
- which signatures were found and which parts are on or off (and why);
- which expansions are installed and which game data is used;
- the values of the options when the game loads its settings, and
  every change;
- every save loaded;
- what the mod does with the compass icons ("No Icons" and back to
  "Yes"), and how long its memory searches take;
- every minute: how many Exploration Beams were hidden, how many
  completed marks were kept on the world map and how many times the
  Territory Panel was hidden on the world map;
- errors, if there are any.
They contain no personal data and no paths with your user name.
The manager deletes them when it deactivates the mod.


PERMISSIONS
-----------
You can use, break, study and change this mod, make it compatible with
other mods and upload patches for it. Please give proper credit on
your mod page and in your readme (if you have one).

These permissions cover my work only. The game data is from Ubisoft.
The Ultimate ASI Loader keeps its own MIT license.


AI GENERATED CONTENT
--------------------
The code of this mod was written with AI (Claude, by Anthropic). The
design, the research and the tests are done by me (Desorus).


CREDITS
-------
- Desorus: design, research, tests and the program icon (my own
  drawing).
- ThirteenAG: Ultimate ASI Loader (manager form), MIT license
  (UltimateASILoader_LICENSE.txt).
  https://github.com/ThirteenAG/Ultimate-ASI-Loader
