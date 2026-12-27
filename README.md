# BotMod for F.E.A.R. 2 (v1.05)

> **EARLY VERSION, NOT FEATURE COMPLETE.** This is a work in progress. Expect bugs, some jittery bot movement and
> missing features. See [Status](#status) for what has and has not been tested.

Computer players for LAN multiplayer. No game files are changed: the launcher starts
`FEAR2.exe` and loads `bin\botmod.dll` into it. Start the game the normal way and BotMod is not there.

An unofficial fan project, not connected to Monolith Productions or Warner Bros. You need your own copy of the game;
no game files are included.

## Status

| Part | State |
|---|---|
| Deathmatch, Team Deathmatch, Slow-Mo Deathmatch, Blitz, Armored Front | Played in a match on earlier builds |
| Failsafe | Played on Conduit. On Derailed planting works, disarming is not confirmed |
| Control | Needs retesting after later changes |
| Gore option | New. Only checked outside a match |
| Ladders | New. Only checked outside a match |
| Bot movement | Still a little jittery at times |
| Friends joining over LAN, map rotation | Not tested |
| Steam copy | Not tested (only the GOG copy has been) |

## Install

1. Download the zip from the Releases page and unpack it. Put the whole `BotMod` folder inside the game folder, next to `FEAR2.exe`.
2. That is all. It needs game version 1.05. It has only been tried with the GOG copy.

To share it, these are enough: `BotModLauncher.exe`, `botmod.ini`, `README.md`, `bin\botmod.dll` and `nav\`.
Antivirus programs may complain, because the launcher loads code into the running game.

## Play

1. Run `BotModLauncher.exe` (any game options you add to a shortcut are passed on).
2. Start > Local Network > Host, pick a game type, Launch. The bots join the lobby.
3. Launch the match from the lobby.

Bots only join games that you host.

## Settings: botmod.ini

| Setting | Meaning |
|---|---|
| `[Bots] Count` | 0 (default): bots fill every free place up to "Max players" of the mode you host. A number: never more bots than that. People and bots together never exceed "Max players" (16 at most). |
| `[Bots] KeepFree` | Places bots always leave empty for friends, default 0. Bots also leave when people join; use this if a friend cannot get into a full lobby. |
| `[Bots] Skill` | 0 (easy) to 100 (hard), default 60. Affects aim and reactions. |
| `[Game] Gore` | 1 (default): shotguns, explosives, sniper weapons and turrets can take off heads and limbs, with the campaign's chances. The game shipped with this at zero in multiplayer. 0: as shipped. New: not yet confirmed in a match. |
| `[Debug] Log` | 1 (default while this is early): writes `logs\botmod.log`, replaced at every start. Useful for bug reports. 0: off. |

Settings are read when the game starts.

## What the bots do

- Find routes on a map survey they make themselves. The first match on a map is spent partly surveying;
  the result is kept in `nav\` and reused. Delete a `.nav` file to survey that map again.
- Spread out: they head for parts of the map nobody has visited lately, take different corridors to the same
  objective, hold different sides of it, and leave a fleeing enemy to the two bots closest to them.
- Climb ladders and slide down them as part of their routes, with the weapon put away. New: not yet confirmed in a match.
- Climb out of pits that have no usable ladder (straight up the edge).
- Fight from cover, crouch behind low cover, peek, flank, sprint, reload and swap weapons by range.
- Throw grenades only after working out where they will land.
- Deathmatch / Team Deathmatch: hunt. Slow-Mo Deathmatch: fetch the Reflex Injector, chase its
  holder, trigger slow-mo in fights.
- Blitz: steal, carry, escort, defend and return canisters.
- Failsafe: plant, guard, disarm.
- Control / Armored Front: capture and hold points; in Armored Front they also drive the mechs.

## Known limits

- Bots do not shoot while on a ladder.
- Bots do not use fixed turrets, pick up dropped weapons or melee.
- Loadouts rotate through 10 ready-made kits, a different one after each death.
- Mechs are slow through tight spots.
- Played so far on Conduit, Skid Row, Derailed, Fathom and the map whose file is called dredge. Other maps get surveyed the first time. Full 16-player
  lobbies have been played in Team Deathmatch only. Friends joining over LAN has not been tried.

## Folders

`src\` source, `build.bat` rebuild (needs Visual Studio C++ tools), `nav\` map surveys, `tools\` offline tests.

To remove BotMod, delete this folder.
