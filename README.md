# TRR Mod: HUD Enhanced

More information on screen in **Tomb Raider I-III Remastered**: a level clock with your best times, counters for secrets, kills and items,
numbers on the bars, damage numbers above enemies and technical data. Every section has its own switch and key, and you choose where it goes. Requires
[TRR Mod: Loader](https://github.com/trr-mod/loader).

<p align="center"><img src="docs/sections.png" width="800" alt="Clock, counters and technical data in the three games, with the new and with the classic graphics"></p>

Version 1.1.1. For the Steam and GOG versions of the game on Windows (Steam build 25209630, GOG build 60089001912254513). Other versions, such as the one from the
Epic Games Store, are not supported yet.

**[Download](https://github.com/trr-mod/hud-enhanced/releases/latest)** · [Install](#install) · [What you can show](#what-you-can-show) · [Where it goes](#where-it-goes) · [In detail](#in-detail)

## Install

You need [TRR Mod: Loader](https://github.com/trr-mod/loader) **1.1.0 or later** installed first. The steps are the same for Steam and GOG. With the game closed:

1. Download the zip from [Releases](https://github.com/trr-mod/hud-enhanced/releases/latest) and extract it anywhere outside the game's folder.
2. Copy the contents of `dist\1` into the game's folder `1` for Tomb Raider I, `dist\2` into `2` for II and `dist\3` into `3` for III. You only
   need to do this for the games you play. `hud.dll` ends up in their `mods` folder.
3. Start the game, press **F11**, open **Loader and mods** and switch on `hud.dll`.
4. Restart the game.

| | |
|---|---|
| **Update** | With the game closed, copy the new `hud.dll` over the old one in each `mods` folder. Your settings are kept. If you are coming from 1.0.0, update the loader to 1.1.0 first. |
| **Switch it off** | Press F11, open **Loader and mods**, switch off `hud.dll` and restart the game. |
| **Uninstall** | With the game closed, delete `hud.dll` from the `mods` folders. Your settings are in `mods\hud.ini` and your best times in the folder `mods\hud`: delete them too if you do not want to keep them. Your saved games are not changed. |

> [!NOTE]
> By default every section is off. Press F11, open the **HUD Enhanced** page and switch on *Show this section* in the sections you want. Below it,
> choose which lines of that section to show.

## What you can show

The mod has four sections. You can switch each one on by itself, and each line inside a section has its own switch too.

### Clock

The time you have spent in the level, the same one the game shows in its statistics, and your best time (PB, your personal best; off by
default). *View PB* opens the list of your best times, level by level.

### Level information

Secrets, kills and items: how many you have so far, out of the total in the level. In III the crystals too. A line changes colour when it is
complete.

### Technical data

Speed, vertical speed, position, angle, room, animation and frames per second.

### Bars and enemies

**Numbers on the bars**: the current value and the maximum, on Lara's bars and on the bars of the biggest enemies.

<p align="center"><img src="docs/bars.png" width="800" alt="Numbers on Lara's health bar and on the bar above an enemy"></p>

**Damage numbers** rise above an enemy each time it is hurt; the hit that kills is larger and red. **Health bar on the target**: a small bar above
the enemy Lara is aiming at.

<p align="center"><img src="docs/damage.gif" width="560" alt="Damage numbers rising above the health bar of a monkey in the Jungle"></p>

<p align="center"><img src="docs/fight.gif" width="886" alt="Lara shoots an eagle in Tibetan Foothills, with the new and with the classic graphics side by side"></p>

<p align="center"><img src="docs/boss.gif" width="400" alt="A fight with a giant enemy: damage numbers above it, numbers on its health bar at the bottom of the screen and, in red beside Lara's bar, the blow that kills her"> <img src="docs/boss-classic.gif" width="400" alt="The same fight with the classic graphics"></p>

**Damage to Lara**: beside her health bar, how much she has just lost, in red, or got back, in green.

<p align="center"><img src="docs/lara.gif" width="560" alt="What Lara has just lost, in red beside her health bar"></p>

<p align="center"><img src="docs/burning.gif" width="560" alt="Lara on fire in Tomb Raider II: the health she loses adds up in red beside her bar"></p>

## Where it goes

Every section has a switch and, if you like, a key that shows or hides it while you play. One key can control more than one section. The clock,
the level information and the technical data each have a place on the screen as well (top or bottom; left, middle or right); sections in the
same place are stacked one below the other.

*Position of the information* is one choice for all three:

- **Dynamic** (the default): at the edge of the screen, moving aside only while a bar or the ammo counter is shown;
- **Fixed**: always clear of the places where the bars and the ammo counter can appear, so it never moves. (At the bottom in the middle there is room for the bar of
  one big enemy: a second one at the same time would be over it.)

Everything is drawn in the game's own font, and follows the new or the classic graphics as you switch between them.

## In detail

<details>
<summary><b>Clock and best times</b></summary>

- The clock and the counters are shown in all the levels, but not in Lara's home. The technical data are shown there too.
- A best time counts when the game considers the level completed, even while the clock is hidden. Each level has two best times: one for a new game
  and one, marked with a `+`, for New Game+. The bonus levels, and All Hallows in III, have only the first: in the game they have no New Game+.
- Challenges do not count, and neither does an attempt you abandon: a level you leave, or restart with
  [TRR Mod: Level Selector](https://github.com/trr-mod/level-selector), before finishing it. If you load a saved game, the time goes on from the
  saved one. A level skipped with a cheat counts as finished.
- The times are in `mods\hud\times.txt`, a file for each game. To forget one, close the game and delete its line.

</details>

<details>
<summary><b>Secrets, kills, items, crystals</b></summary>

- A line is missing if the level has nothing to count, such as the secrets in Meteorite Cavern.
- Secrets and items are those of the game's statistics. So are the kills: only those made by Lara with her weapons.
- The game does not say how many enemies there are. The mod counts those killed and those still alive, so the total:
  - goes down if an enemy dies some other way or leaves, like Pierre in I;
  - goes up when the game adds one during the level;
  - leaves out those who do not attack first (the monks of II; in III the soldiers of Crash Site, the prisoners and, outside New Game+, the guards
    with flamethrowers of RX-Tech Mines), until Lara turns on them;
  - leaves out Sophia in III, whom weapons do not kill.
- The crystals are only in III, from 2 to 11 a level; there are none in Meteorite Cavern, at Lara's Home and in the bonus levels.

</details>

<details>
<summary><b>Technical data</b></summary>

The values the game uses, read 30 times a second. A block of the level is 1024 units long.

| | |
|---|---|
| Speed | how many units Lara moved along the ground in the last step: 47 when she runs, 0 against a wall |
| Vertical speed | the same in height: `+` up, `-` down |
| X, Y, Z | where Lara is in the level; Y gets smaller as she goes up |
| Angle | where she faces, in degrees: 0 towards growing Z, 90 towards growing X |
| Room | the number of the room she is in |
| Animation, Frame | the number of her animation, and which of its frames she is at (off by default) |
| FPS | how many pictures the game drew in a second (off by default) |

</details>

<details>
<summary><b>Bars and damage</b></summary>

| Bar | Maximum |
|---|---|
| Health | 1000 |
| Air | 1800, that is 60 seconds |
| Sprint (III) | 120, that is 4 seconds |
| Cold (III) | 600 |
| Biggest enemies | the hit points of that enemy |

- In challenges the maximum is the one the challenge sets.
- Hits that come nearly together, such as the pellets of the shotgun, are one number. The number is the damage of the hit, even if the enemy had
  less left.
- Damage is shown for the enemy Lara is aiming at and for those she or the camera has in view, not for those behind a wall.
- Enemies that do not really lose hit points have no numbers: Lara's double in I, Sophia in III and, until he changes, Tony.
- Something that hurts Lara for a while, such as fire, is one number that grows. With God Mode there is none.

If another mod already uses the place where the game draws the bars or the ammo, what depends on it is missing, and `loader.log` says so.

</details>

## Languages

The mod is available in the game's 20 languages and follows the one chosen in the game's options. The translations have not been reviewed by
native speakers yet: corrections are welcome.

## For developers

<details>
<summary><b>Building</b></summary>

All you need is PowerShell 7.

    .\build.ps1          # makes hud.dll in dist\1\mods, dist\2\mods and dist\3\mods
    .\build.ps1 -Test    # makes it and runs the tests

The first time, the compiler is downloaded into `.toolchain\` (about 180 MB, 700 on disk). It installs nothing: to get rid of it, delete the folder.

The loader's repository is not needed to build. If it is beside this one, in a folder called exactly `tr-mod-loader`, its compiler is used when it
already has it, and once it is built the tests that need it run too:

    git clone https://github.com/trr-mod/loader tr-mod-loader

The tests play every level on the code of a copy of the three games that is never started, and leave in `build\run-...` the pictures of what
the mod draws. The game's folder is only read. What needs the game is skipped if it is not there.

`sdk\` is a copy of the loader's. To update it, with the two repositories side by side: `.\tools\update-sdk.ps1`. A mod built with a newer SDK than
the loader installed does not start, and the menu says so.

</details>

<details>
<summary><b>Translations</b></summary>

The texts are in English in the code; the translations are in `lang\`, a file for each language with lines `English = translation`. They are put into
the DLL when building, and `build.ps1` checks that they match the code.

</details>

<details>
<summary><b>Publishing a version</b></summary>

1. Change the version in `src\hud.cpp` (`TRML_MOD`), in `src\hud.rc` (twice) and in this README ("Version ..."). If they differ, `build.ps1`
   stops and says so.
2. Try it with `.\build.ps1 -Test` and in the game: GitHub does not have the game, so there the tests that need it are skipped.
3. Commit, and push to `main`.

GitHub then builds it, runs the other tests and publishes the version on the Releases page, with the tag `v<version>`, the zip of `dist` and the
commits since the last version. A push that does not change the version publishes nothing. `.\tools\package.ps1` makes the same zip here, in `build\`.

</details>

<details>
<summary><b>Folders</b></summary>

| | |
|---|---|
| `src` | the mod; the addresses of the games are in `games.h` |
| `lang` | the translations |
| `sdk` | the interface with the loader |
| `tests` | the tests |
| `tools` | the compiler, the check of the translations, the version and the zip, `update-sdk.ps1` |
| `docs` | the pictures of this page |

</details>

<details>
<summary><b>Adding a piece of information</b></summary>

One more line in a section is a line in its file (`clock.cpp`, `counters.cpp`, `technical.cpp`): the setting in the menu, and the text. One more
section is a file like those, with `panel::section` and its name in `sections.h`, a row in `ROWS` of `sections.cpp`, which looks after the switch
and the key, and one more in `MOST` and `VIEWS` of `panel.cpp`, which looks after the place, the bars and the drawing.

| File | |
|---|---|
| `text.h`, `font.h`, `bc7.h` | writing with the game's letters |
| `bars.h`, `enemy_bar.h` | where the game draws bars and ammo; the bar of an enemy |
| `scene.h` | where a point of the level is on the screen |
| `items.h` | who and what is in the level |
| `finish.h` | when a level is finished |
| `games.h` | the addresses in the three games |

</details>

## Licence

[MIT](LICENSE). Not affiliated with or endorsed by the publishers and developers of the game.
