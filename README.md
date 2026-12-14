# Reticuloader

> [!CAUTION]
> **Reticuloader is experimental.** It is still being tested and may not work on every install. Back up your
> `Saved Games\Electronic Arts\The Sims 25` folder before you use it.

> **Choose your expansion packs before you start the game for the first time.** Once the game has run with a pack or
> the Deluxe content, it can never be switched off again (your saves depend on it). On an install that has already
> been played with everything, Reticuloader can only start it with all packs and the Deluxe content.

Reticuloader lets The Sims Legacy Collection (Steam, Windows) start with fewer expansion packs, for example the base
game only. It is a small DLL next to the game: there is nothing to launch, and you choose the packs in a text file.
With Unleashed left out, the base game shows the original neighbourhood again (the 1.0 picture, houses at full size).

## Install

Copy `dwmapi.dll` and `reticuloader.ini` into the game folder, next to `Sims.exe`. Start the game from Steam as
always.

To uninstall, delete `dwmapi.dll`. The packs the game has run with stay part of your saves.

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
| empty | every pack: Reticuloader changes nothing |

A `reticuloader.ini` saved by the earlier Reticuloader exe keeps its choice.

`deluxe = 1` or `0` switches the **Deluxe content** (the objects, clothes, floors and walls of The Sims Deluxe
Edition). It can be left out from Hot Date up only; below Hot Date the game cannot use it.

Reticuloader never starts the game with fewer packs than it has already run with: a lower choice is raised, and
`reticuloader.log` next to `Sims.exe` says so. If something goes wrong, the game does not start at all, a message
says why, and the reason is in `reticuloader.log` too.

## Other mods

[Reticulayer](https://github.com/lotharsm/reticulayer) (`msvfw32.dll` or `version.dll`) and SimsModLoader
(`winmm.dll`) use other DLL names, so all of them can be installed together.

**Proton** (not tested): Proton loads Windows' own `dwmapi.dll` unless told otherwise. Set the game's launch options
(Properties > General > Launch options) to:

    WINEDLLOVERRIDES="dwmapi=n,b" %command%

## More

How it works, what it checks, building and testing: [TECHNICAL.md](TECHNICAL.md).
