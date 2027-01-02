# TRR Mod: Cheats

Fifteen cheats for **Tomb Raider I-III Remastered**, each with its own switch and key in the in-game menu: God Mode, Fly Mode, infinite ammo,
oxygen and items, one-hit kills, double jump, all weapons and more. All cheats are switched off again every time the game starts. Requires
[TRR Mod: Loader](https://github.com/trr-mod/loader).

<p align="center"><img src="docs/cheats.gif" width="886" alt="Fly Mode in Antarctica: Lara flies along the ship, with the new and with the classic graphics side by side"></p>

Version 1.2.0. For the Steam and GOG versions of the game on Windows (Steam build 25209630, GOG build 60089001912254513), and for
the Gold Edition 1.5.3 installed over either. Other versions, such as the one from the Epic Games Store, are not supported yet.

**[Download](https://github.com/trr-mod/cheats/releases/latest)** · [Install](#install) · [The cheats](#the-cheats) · [Good to know](#good-to-know)

## Install

You need [TRR Mod: Loader](https://github.com/trr-mod/loader) **1.1.0 or later** installed first (**1.2.0 or later** with the Gold Edition). The steps are the same for Steam, GOG and the Gold Edition. With the game closed:

1. Download the zip from [Releases](https://github.com/trr-mod/cheats/releases/latest) and extract it anywhere outside the game's folder.
2. Copy the contents of `dist\1` into the game's folder `1` for Tomb Raider I, `dist\2` into `2` for II and `dist\3` into `3` for III. You only
   need to do this for the games you play. `cheats.dll` ends up in their `mods` folder.
3. Start the game, press **F11**, open **Loader and mods** and switch on `cheats.dll`.
4. Restart the game.

| | |
|---|---|
| **Update** | With the game closed, copy the new `cheats.dll` over the old one in each `mods` folder. Your settings are kept. If you are coming from 1.0.0, update the loader to 1.1.0 first. |
| **Switch it off** | Press F11, open **Loader and mods**, switch off `cheats.dll` and restart the game. |
| **Uninstall** | With the game closed, delete `cheats.dll` from the `mods` folders. Your keys are in `mods\cheats.ini`: delete it too if you do not want to keep them. The mod leaves nothing else behind. |

## The cheats

Press F11 and open the **Cheats** page. Whatever you switch on takes effect as soon as you close the menu. Cheats are never remembered: every
time the game starts, they are all off.

<p align="center"><img src="docs/page.gif" width="400" alt="The page of the cheats, switching some of them on"> <img src="docs/page-classic.png" width="400" alt="The same page with the classic graphics, in Tomb Raider III"></p>

### Protection

| | |
|---|---|
| **God Mode** | Lara's health no longer drops, and medipacks still raise it. Traps, boulders and falls do not kill her; in III, neither do poison and electricity. |
| **Infinite Oxygen** | She never runs out of breath under water. In III, icy water does not chill her. |
| **Fireproof** | Flames, flamethrowers and lava do nothing, even if she walks on lava. |

<p align="center"><img src="docs/god-mode.gif" width="640" alt="God Mode is switched on in the menu, then Lara is struck by Puna's lightning in Temple of Puna and her health stays full"></p>

### Movement

| | |
|---|---|
| **Fly Mode** | Lara flies anywhere, with the same controls as swimming, only faster. When she stops in the air she can pick up items and pull levers. She falls when you switch it off. |
| **Feather Fall** | Long falls slow down and do not hurt. Jumps stay as they are. |
| **Sure Footing** | She does not slide: she can stand and walk on steep slopes. |
| **Double Jump** | A second jump in the air. |
| **Infinite Jump** | As many jumps in the air as you like, in the direction you hold. It takes the place of Double Jump. |
| **Infinite Sprint** | She sprints for as long as you like (III only). |

<p align="center"><img src="docs/fly.gif" width="640" alt="Fly Mode in Venice: Lara flies over the rooftops at night"></p>

<p align="center"><img src="docs/feather-fall.gif" width="640" alt="Feather Fall and One-Hit Kills are switched on in the menu, then Lara dives off a cliff in The Great Wall and floats down"></p>

### Weapons and items

| | |
|---|---|
| **One-Hit Kills** | Every hit Lara lands kills, with any weapon. |
| **Infinite Ammo** | Firing uses up no ammo. An empty gun stays empty: use *Give Weapons* to fill it. |
| **Infinite Items** | Medipacks and flares are not used up. If you have none, you still have none. Keys are used up as always. |
| **Everlasting Flares** | A lit flare does not go out (II and III). On the ground, the last 8 flares stay lit. |
| **Give Weapons** | Every gun the current level has, with plenty of ammo. |
| **Give Items** | 20 medipacks and everything still lying in the level, keys included; flares too in II and III. The Scion, the secrets of II and the artefacts of III stay where they are. |

<p align="center"><img src="docs/one-hit-kills.gif" width="640" alt="One-Hit Kills is switched on in the menu, then one hit brings down a T-rex in The Great Wall"></p>

**Keys.** At the bottom of the page each cheat can have a key of its own, to switch it while you play: a high tone means on, a low tone means off.
The keys are remembered.

## Good to know

- **Give Items empties the level** of its pickups, and if you save afterwards it stays that way. Save in another slot first.
- One-Hit Kills works on anyone Lara hits, allies included. A few enemies keep the rules of the game:
  - Lara's double in I is left out, because hurting it hurts her;
  - in III Sophia is left out, and Tony can only be killed once he begins to fight;
  - enemies that get up again in the game, such as Natla or Willard, do so here too.
- On a vehicle, Fly Mode, Feather Fall, Sure Footing and the jumps do nothing until Lara gets off. God Mode protects her, not the vehicle.
- Some cheats need functions of the game that another mod may have changed already. Those cheats then stay off, and `loader.log` says so.
- If you run the loader without its menu, the keys in `mods\cheats.ini` are the only way to use the cheats.

## Languages

The mod is available in the game's 20 languages and follows the one chosen in the game's options. The translations have not been reviewed by
native speakers yet: corrections are welcome.

## For developers

<details>
<summary><b>Building</b></summary>

All you need is PowerShell 7.

    .\build.ps1          # makes cheats.dll in dist\1\mods, dist\2\mods and dist\3\mods
    .\build.ps1 -Test    # makes it and runs the tests

The first time, the compiler is downloaded into `.toolchain\` (about 180 MB, 700 on disk). It installs nothing: to get rid of it, delete the folder.

The loader's repository is not needed to build. If it is beside this one, in a folder called exactly `tr-mod-loader`, its compiler is used when it
already has it, and once it is built the tests that need it run too:

    git clone https://github.com/trr-mod/loader tr-mod-loader

With the game installed, the tests also try the cheats on the game's real functions (movement, slopes, lava, flames, shots, inventory),
without starting it. The game's folder is only read. What needs the game is skipped if it is not there.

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

1. Change the version in `src\cheats.cpp` (`TRML_MOD`), in `src\cheats.rc` (twice) and in this README ("Version ..."). If they differ, `build.ps1`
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

## Credits

This mod started from the cheats of [Tomb Raider Remastered Remastered](https://github.com/linerec/tr1-remastered-remastered) by
[linerec](https://github.com/linerec), which were written for Tomb Raider I. Here they are extended to Tomb Raider II and III and made into a
stand-alone mod. The addresses of Tomb Raider I come from that project too. Thank you for publishing it as open source!

## Licence

[MIT](LICENSE). Not affiliated with or endorsed by the publishers and developers of the game.
