# Reticuloader

> [!CAUTION]
> **Reticuloader is experimental.** It is still being tested and may not work on every install. Back up your
> `Saved Games\Electronic Arts\The Sims 25` folder before you use it.

> **Choose your expansion packs before you start the game for the first time.** Once the game has run with a pack or
> the Deluxe content, it can never be switched off again (your saves depend on it). On an install that has already
> been played with everything, Reticuloader can only offer "All packs" with the Deluxe content.

Reticuloader is a small launcher for The Sims Legacy Collection (Steam, Windows). It lets you start the game with
fewer expansion packs (for example, the base game only), and shows whether the
[Reticulayer](https://github.com/lotharsm/reticulayer) mod is installed.

![The Reticuloader window with the expansion pack list open](docs/window.png)

## Install

Copy `reticuloader.exe` into the game folder, next to `Sims.exe`.

## Use

Start `reticuloader.exe`, choose the packs and press **Start game**. Steam must be running. Reticuloader remembers
your choice for the next time.

**Deluxe content** (the objects, clothes, floors and walls of The Sims Deluxe Edition) is not an expansion pack, so
it has a checkbox of its own. It can be switched off from Hot Date up; below Hot Date the game cannot use it.

![The Reticuloader window with the Deluxe content checkbox](docs/deluxe.png)

To start it from Steam, set the game's launch options (Properties > General > Launch options) to:

    "<game folder>\reticuloader.exe" %command%

## Options

| Option | What it does |
|---|---|
| `--start` | Starts the game right away with your last choice, without the window. The window still opens if you have not chosen yet, or if the game cannot be started. |

Put the option first, for example `"<game folder>\reticuloader.exe" --start %command%` in Steam's launch options.

## More

How it works, what it checks, building and testing: [TECHNICAL.md](TECHNICAL.md).
