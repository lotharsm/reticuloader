# Reticuloader

A small launcher for The Sims Legacy Collection (Steam, Windows): one 32-bit `reticuloader.exe` with a single window.
It chooses the expansion packs the game starts with, shows whether the Reticulayer mod is available, and starts the
game.

Reticuloader is a project of its own. It does not need Reticulayer and changes none of its files; it only shows whether
Reticulayer's files sit next to `Sims.exe` (`msvfw32.dll` or `version.dll`, and `reticulayer.dll`): in green, or in red
if not. Whether Reticulayer then loads in the game is up to Reticulayer.

## Use

Copy `reticuloader.exe` next to `Sims.exe` and start it, or let Steam start it (below). Choose the packs and press
**Start game**: it starts the game and waits for it to exit; the exit code is the game's. Reticuloader writes only
`reticuloader.ini` next to `Sims.exe` (the last choice and the packs it started the game with).

**The game it starts:** the `Sims.exe` named on its command line, else the `Sims.exe` in its own folder. Nothing else
is searched, so a copy in a build folder cannot start a game by accident. Starting `Sims.exe` directly works while Steam
is running.

**From Steam** (Properties > General > Launch options):

    "<game folder>\reticuloader.exe" %command%

Steam then runs Reticuloader with the game's own command line (`<game folder>\Sims.exe` and any arguments).
Reticuloader recognises an argument ending in `Sims.exe` and runs exactly that command line, and waits for the game, so
Steam shows the game as running. Not tested: whether the Steam overlay and play time follow the game. Do not put an
`-ep` option into the launch options: Reticuloader refuses to start the game with fewer packs then.

**Without the window:** `--start`, as the first argument, starts the game right away with the last choice (`level=` in
`reticuloader.ini`, saved by **Start game**). It is Reticuloader's own option and is not passed to the game:

    "<game folder>\reticuloader.exe" --start
    "<game folder>\reticuloader.exe" --start %command%

The window opens instead if no choice has been saved yet (the first start decides which packs stay locked, so it is
never made silently), or if the game cannot be started with that choice (after the error message, for example when
Steam is not running). The choice is checked as in the window: never below a pack the game has run with.

**Proton / Wine:** under Proton, `%command%` is the Linux command line, so a Windows exe cannot simply go in front of
it. Replacing the exe inside it should work (not tested):

    bash -c 'exec "${@/Sims.exe/reticuloader.exe}"' -- %command%

With `--start` (not tested either), the option has to follow the replaced exe:

    bash -c 'a=(); for x; do a+=("${x/Sims.exe/reticuloader.exe}"); [[ $x == *Sims.exe ]] && a+=(--start); done; exec "${a[@]}"' -- %command%

The window uses only user32, gdi32 and comctl32, which Wine supports.

## Expansion packs

**A pack the game has run with can never be switched off again**: the game breaks, because the pack's objects, careers
and Sims are in the saves from then on. So the window offers only choices that keep every such pack. On an install
that has run with every pack (the normal case after the first start from Steam), it offers only "All packs". The choice
matters for a fresh install, before its first start.

**How.** The game keeps the packs it uses in one mask. At start it fills the mask from the packs' files
(`GameData\Ranger*.iff`, small marker files holding one text resource each, and a sound file per pack), and Makin'
Magic is always switched on. Maxis's start option `-ep:<codes>` replaces the mask: `-ep:` alone is the base game,
`-ep:llhp` the base game with Livin' Large and House Party. The Steam build ignores every start option outside a fixed
list of 26 names. Reticuloader therefore starts `Sims.exe` suspended and points that list's entry `crashtest` at the
game's own string `ep`. That is one pointer in `.data`, which Steam's DRM does not encrypt. Then it lets the game run.
No game code changes, the game started from Steam without Reticuloader is not affected, and only `-crashtest` is lost
while it runs. The list is found in the file (the strings in `.rdata`, the one pointer to `crashtest` in `.data` right
after the one to `skip_intro`), not at a fixed address; in game version 1.10.7 the entry is at +0x651F0C.

**The choice is a cut-off**: the base game and every pack up to one. Single packs are not offered: the game checks the
mask partly as a number (`mask >= 4` and the like), so a gap would load parts of a pack that is off, and pets and
careers expect packs to be switched off from the top (Makin' Magic, then Superstar, then Unleashed).

**The guard.** The packs the game has run with are taken from:
- `SIMS_GAME_EDITION` in `HKCU\Software\Electronic Arts\The Sims 25`, the mask the game writes at every start (also
  when started without Reticuloader). If the value exists but cannot be read, all packs count as used;
- Reticuloader's own record, `reticuloader.ini` next to `Sims.exe` (`[packs] used=`, every level it started the game
  with; `level=` is the last choice);
- `UserData\Options.iff` in the saves (`Saved Games\Electronic Arts\The Sims 25`, where the game keeps them) or in the
  game folder. The game writes it; the template folders `UserData2` to `UserData8` do not have it. Without the registry
  value it means the value was lost (another Windows user, a new Proton prefix) while the game has run, with packs
  unknown: every pack counts as used, whatever the record says. So does a saves folder that cannot be found.

The choice is checked again when the game is started. With fewer packs than all, a failure must not start the game
with every pack (that would lock all packs for good). So Reticuloader refuses to start, or ends the suspended game
before it runs:
- if `steam.exe` is not running (the DRM would restart the game through Steam, without the option). It looks at the
  process list: the pid Steam leaves in the registry can be stale while Steam runs;
- if the command line already has an `-ep` option (from the Steam launch options; the game would take the first);
- if the list is not found in `Sims.exe`, if the entry in the suspended game is not as in the file, or if the game
  cannot be resumed.

After the game exits, Reticuloader compares `SIMS_GAME_EDITION` with the mask chosen. It warns if they differ, and says
the choice could not be confirmed if the value did not change (the game did not get as far as writing it).

Not covered: saves played with more packs on another computer and brought here (Steam Cloud, a copy) without that
computer's registry value. Only reading the saves themselves could find those packs.

## Build and test

`build.bat` builds `out\reticuloader.exe` and `out\lotest.exe` with MSVC (Visual Studio 2017 or newer, or the Build
Tools, with the C++ x86 tools; found with vswhere). Hybrid CRT: the VC runtime is linked in and the C runtime comes
from Windows' ucrtbase.dll, so nothing has to be installed.

`test.bat` runs `lotest`, which never opens a window and never starts the game. It tests:
- levels, masks and start options, and the guard's rules (a lost registry value with saves present counts as all
  packs), and the check for an `-ep` already on the command line;
- the search for the start option list on a made-up exe: found as placed, and refused when the list is there twice, the
  entry does not follow `skip_intro`, a second pointer to `crashtest` exists, `ep` or the PE header is missing, or
  `crashtest` is there twice;
- the same search on the real `Sims.exe` (`SIMS_EXE`, else `..\Sims.exe`; skipped if there is none);
- the change of the entry on lotest's own process (relocated, not yet relocated, unexpected entry), and on a copy of
  lotest started suspended, whose own list (pointers in `.data` with relocations, like the game's) must show the
  changed entry once it runs.

## Not tested

- The game started with fewer packs. On an install that has run with every pack, that would be exactly the run that
  breaks the saves, so it needs a fresh install, or a copy of the game with the registry value and the saves moved away
  first. Whether `-ep` then works as the static analysis says (the mask written as 127 for `-ep:llhphdvcdeulss`, the
  Magic Town button gone) is still open, as are lots that contain objects of a pack left out.
- The real game started by Reticuloader (from the desktop and through the Steam launch options), the Steam overlay and
  play time, and Proton.
