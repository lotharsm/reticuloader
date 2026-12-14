# Reticuloader

A small launcher for The Sims Legacy Collection (Steam, Windows): one 32-bit `reticuloader.exe` with a single window.
It shows whether the Reticulayer mod is available and starts the game.

Reticuloader is a project of its own. It does not need Reticulayer and changes none of its files; it only shows whether
Reticulayer's files sit next to `Sims.exe` (`msvfw32.dll` or `version.dll`, and `reticulayer.dll`): in green, or in red
if not. Whether Reticulayer then loads in the game is up to Reticulayer.

## Use

Copy `reticuloader.exe` next to `Sims.exe` and start it, or let Steam start it (below). **Start game** starts the game
and waits for it to exit; the exit code is the game's.

**The game it starts:** the `Sims.exe` named on its command line, else the `Sims.exe` in its own folder. Nothing else
is searched, so a copy in a build folder cannot start a game by accident. Starting `Sims.exe` directly works while Steam
is running.

**From Steam** (Properties > General > Launch options):

    "<game folder>\reticuloader.exe" %command%

Steam then runs Reticuloader with the game's own command line (`<game folder>\Sims.exe` and any arguments).
Reticuloader recognises an argument ending in `Sims.exe` and runs exactly that command line, and waits for the game, so
Steam shows the game as running. Not tested: whether the Steam overlay and play time follow the game.

**Proton / Wine:** under Proton, `%command%` is the Linux command line, so a Windows exe cannot simply go in front of
it. Replacing the exe inside it should work (not tested):

    bash -c 'exec "${@/Sims.exe/reticuloader.exe}"' -- %command%

The window uses only user32, gdi32 and comctl32, which Wine supports.

## Build

`build.bat` builds `out\reticuloader.exe` with MSVC (Visual Studio 2017 or newer, or the Build Tools, with the C++ x86
tools; found with vswhere). Hybrid CRT: the VC runtime is linked in and the C runtime comes from Windows' ucrtbase.dll,
so nothing has to be installed.

## Not tested

The real game started by Reticuloader (from the desktop and through the Steam launch options), the Steam overlay and
play time, and Proton.
