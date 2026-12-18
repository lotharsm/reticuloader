# Reticuloader

> [!CAUTION]
> **Reticuloader is experimental.** It is still being tested and may not work on every install. Back up your
> `Saved Games\Electronic Arts\The Sims 25` folder before you use it.

> **Choose your expansion packs before you start the game for the first time.** Once the game has run with a pack or
> the Deluxe content, it can never be switched off again (your saves depend on it). On an install that has already
> been played with everything, Reticuloader can only start it with all packs and the Deluxe content.

Reticuloader lets The Sims Legacy Collection (Steam, Windows) start with fewer expansion packs, for example the base
game only. It is a single file you put in the game folder: there is nothing extra to start, and you choose the packs
in a text file. With Unleashed left out, the game shows the neighbourhood as it looked in the original release of The
Sims again (its own picture, houses at full size).
Tested with game version 1.10.7 (see [Tested game versions](TECHNICAL.md#tested-game-versions)).

## Install

Copy `dwmapi.dll` and `reticuloader.ini` into the game folder, next to `Sims.exe`. The `reticuloader.ini` from the
release starts the **base game only**; change it first if you want packs (below). Then start the game from Steam as
always.

> [!WARNING]
> Without `dwmapi.dll` the game starts with **every pack**, and they can never be switched off again. So keep
> `dwmapi.dll` in place once you use it, check that it is still there after the game was reinstalled or its files were
> repaired, and only delete it (to uninstall) if every pack is fine for you from then on.

## Choose the packs

Open `reticuloader.ini` in a text editor and set `up_to`:

| `up_to =` | The game starts with |
|---|---|
| `base` | the base game only |
| `ll` | and Livin' Large |
| `hp` | and packs up to House Party |
| `hd` | and packs up to Hot Date |
| `vc` | and packs up to Vacation |
| `ul` | and packs up to Unleashed |
| `ss` | and packs up to Superstar |
| `all` | every pack (Makin' Magic too) |

Without `reticuloader.ini`, or with `up_to` missing or empty, the game does not start: Reticuloader never switches
on every pack by accident. Use `up_to = all` for every pack.

A `reticuloader.ini` from an earlier Reticuloader version keeps its choice.

`deluxe = 1` or `0` switches the **Deluxe content** (the objects, clothes, floors and walls of The Sims Deluxe
Edition). It can be left out from Hot Date up only; below Hot Date the game cannot use it.

Reticuloader never starts the game with fewer packs than it has already run with: a lower choice is raised, and
`reticuloader.log` next to `Sims.exe` says so. If something goes wrong (the choice cannot be read, Reticuloader does
not know this version of the game, or the game does not take the choice), the game does not start at all, a message
says why, and the reason is in `reticuloader.log` too.

## Other mods

[Reticulayer](https://github.com/lotharsm/reticulayer) (`msvfw32.dll` or `version.dll`) and SimsModLoader
(`winmm.dll`) use other file names, so all of them can be installed together.

**Proton** (not tested): Proton uses its own file named `dwmapi.dll` unless told otherwise, and then the game starts
with **every pack**. Before the first start, set the game's launch options (Properties > General > Launch options) to:

    WINEDLLOVERRIDES="dwmapi=n,b" %command%

## More

How it works, what it checks, building and testing: [TECHNICAL.md](TECHNICAL.md).
