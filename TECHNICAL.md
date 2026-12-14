# Reticuloader: technical notes

How Reticuloader works, what it checks, and how it is built and tested. The short user guide is [README.md](README.md).

## The launcher

One 32-bit `reticuloader.exe` with a single window (user32, gdi32 and comctl32 only, which Wine supports). It starts
the game, waits for it to exit (so Steam sees the game running as long as it runs) and returns the game's exit code.
It writes only `reticuloader.ini` next to `Sims.exe`.

**The game it starts:** the `Sims.exe` named on its command line, else the `Sims.exe` in its own folder. Nothing else
is searched, so a copy in a build folder cannot start a game by accident. With Steam's `%command%`, Reticuloader gets
the game's own command line (`<game folder>\Sims.exe` and any arguments); it recognises an argument ending in
`Sims.exe` and runs exactly that command line.

**`--start`** must be the first argument. It is Reticuloader's own option and is removed before the command line goes
to the game. It starts the game with the last choice (`[choice] level=` and `deluxe=` in `reticuloader.ini`, saved by
**Start game**). The window opens instead if no choice has been saved yet (the first start decides which packs stay
locked, so it is never made silently), or if the game cannot be started with that choice (after the error message).
The saved choice is checked like the window's: never below a pack the game has run with, and the Deluxe content kept
once used. A `[packs] level=` from earlier builds (levels counted Deluxe there) is ignored: it counts as no choice.

**Reticulayer** is a separate project, which Reticuloader neither needs nor changes. The window only shows whether
its files sit next to `Sims.exe` (`msvfw32.dll` or `version.dll`, and `reticulayer.dll`): in green, or in red if not.
Whether Reticulayer then loads in the game is up to Reticulayer.

**Proton / Wine:** under Proton, `%command%` is the Linux command line, so a Windows exe cannot simply go in front of
it. Replacing the exe inside it should work (not tested):

    bash -c 'exec "${@/Sims.exe/reticuloader.exe}"' -- %command%

With `--start` (not tested either), the option has to follow the replaced exe:

    bash -c 'a=(); for x; do a+=("${x/Sims.exe/reticuloader.exe}"); [[ $x == *Sims.exe ]] && a+=(--start); done; exec "${a[@]}"' -- %command%

## Expansion packs

**A pack the game has run with can never be switched off again**: the game breaks, because the pack's objects, careers
and Sims are in the saves from then on. So the window offers only choices that keep every such pack. On an install
that has run with every pack (the normal case after the first start from Steam), it offers only "All packs".

**How.** The game keeps the packs it uses in one mask. At start it fills the mask from the packs' files
(`GameData\Ranger*.iff`, small marker files holding one text resource each, and a sound file per pack), and Makin'
Magic is always switched on. Maxis's start option `-ep:<codes>` replaces the mask: `-ep:` alone is the base game,
`-ep:llhp` the base game with Livin' Large and House Party. The Steam build ignores every start option outside a fixed
list of 26 names. Reticuloader therefore starts `Sims.exe` suspended and points that list's entry `crashtest` at the
game's own string `ep`. That is one pointer in `.data`, which Steam's DRM does not encrypt. Then it lets the game run.
The game started from Steam without Reticuloader is not affected, and only `-crashtest` is lost while it runs. The list is found in the file (the strings in `.rdata`, the one pointer to `crashtest` in `.data` right
after the one to `skip_intro`), not at a fixed address; in game version 1.10.7 the entry is at +0x651F0C.

**Patches for the base game.** The Legacy Collection's code assumes Unleashed and Makin' Magic, so without them it
crashes when the neighbourhood opens:
- without Unleashed (bit 0x20) it never creates the neighbourhood window (the Unleashed one is the only one that
  draws). Reticuloader removes the jump around its creation (2 bytes);
- without Makin' Magic (bit 0x80) it plays Magic Town's river sound (id 0x1BEC2) without checking that it was found.
  In all three places the sound is used, Reticuloader skips the use when it was not found (a small piece of code
  next to the game's, jumped to from the place).

Without Unleashed, the base game would also show the Unleashed neighbourhood: the 1.0 neighbourhood window has lost
its drawing code, and the Unleashed one asks for its pictures by fixed ids. Reticuloader points those 14 ids at the
1.0 pictures, which `UIGraphics.far` still holds (background 5000 / 5308, three water frames), so the houses stand
on the 1.0 lots again (`LotLocations.iff` has both sets of places). It also changes one byte in the house picture
loader, which shrinks houses 1-10 for the larger Unleashed map: they are shown at full size again. The family arrow
still floats above the house it marks; its cause is not found.

These patches change the running game only, never `Sims.exe`. Its code is encrypted in the file by Steam's DRM and
decrypted when the game starts, so after resuming the game Reticuloader reads the game's code until every place
shows (for up to a minute), then patches it, well before the neighbourhood opens. The places are found by their
bytes, not at fixed addresses, and each must be found exactly once (in game version 1.10.7: +0x61BAD, +0x20153C,
+0x2019AA, +0x201A29, the ids at +0xA530B to +0xA53FC, the house size at +0x2D1CA). If they are not found, Reticuloader warns that the game will most likely crash; with all
packs, or with both packs on, nothing is patched. Other gaps, such as careers with Superstar or Makin' Magic but
without Unleashed, cannot occur with the cut-off.

**The choice is a cut-off**: the base game and every pack up to one. Single packs are not offered: the game checks the
mask partly as a number (`mask >= 4` and the like), so a gap would load parts of a pack that is off, and pets and
careers expect packs to be switched off from the top (Makin' Magic, then Superstar, then Unleashed).

**Deluxe is not a pack**, so it is a checkbox, not a level in the list. Bit 0x10 (`GameData\RangerD.iff`, `-ep` code
`de`, which also sets Livin' Large) switches on the Deluxe Edition's content in `Deluxe\Deluxe.far`: 19 objects, 54
clothes, 13 floors, 31 walls and its sounds. All ten places in the game that test the bit load that content or add
its page to the credits; none changes how the game runs. Apart from bit tests, the game reads the mask as a number
only as `> 0`, `>= 4`, `>= 0x20` and `>= 0x40` (and prints it), so leaving the content out under later packs changes
none of them. Switching it on below Hot Date would: Deluxe's bit alone passes `>= 4`, which
loads the content Hot Date and later packs share (`ExpansionShared`: sounds, clothes, objects). So the checkbox is
offered from Hot Date up (off and disabled below), and is on by default, as the game starts. Once the game has run
with the content, the box stays on and disabled, and the lowest level offered is Hot Date. Switching it on later is
allowed: like a pack added later, that adds content. "All packs" without it starts the game with `-ep` and everything
but `de` (mask 0xEF).

**Why from Hot Date up, and what is not known.** The limit is the safe side, not a proven boundary:
- The game's numeric checks assume the bits come in release order, and the Deluxe Edition (autumn 2002) came after
  Hot Date and Vacation. It shipped "an updated version of the core game" (base game, Livin' Large, Deluxe content,
  The Sims Creator) and sorted objects into Hot Date's categories, so it was most likely built on the post-Hot Date
  engine. Its own mask was 0x11, which passes `>= 4` by design: base game, Livin' Large and the Deluxe content was a
  shipped and tested product.
- In the Legacy Collection, though, `ExpansionShared` is the merged folder of all later packs: Hot Date's social
  system (`HDSI_*`: flirt, kiss, date responses and the like), the Vacation director, pet socials (Unleashed), fame
  socials (Superstar), magic socials and help systems (Makin' Magic), gnome and fair objects. With the Deluxe content
  below Hot Date the game loads all of that without the packs it belongs to: not what the 2002 Deluxe Edition loaded.
  Whether the Deluxe Edition had an `ExpansionShared` folder of its own, and what was in it, is not confirmed (the one
  support page comparing Deluxe and Livin' Large could not be loaded).
- So Livin' Large or House Party with the Deluxe content is offered only once a test on a copy of the game shows it
  works (`kDeluxeFrom` in `packs.h`). Deluxe with the base game alone is impossible either way: `de` also sets Livin'
  Large.

**The guard.** The packs the game has run with are taken from:
- `SIMS_GAME_EDITION` in `HKCU\Software\Electronic Arts\The Sims 25`, the mask the game writes at every start (also
  when started without Reticuloader). If the value exists but cannot be read, all packs count as used;
- Reticuloader's own record, `reticuloader.ini` next to `Sims.exe` (`[packs] used=`, every mask it started the game
  with; `[choice] level=` and `deluxe=` are the last choice);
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
- levels, masks and start options with and without the Deluxe content (dropped below Hot Date; once used, Hot Date
  is the lowest level), the list's and the note's texts, the guard's rules (a lost registry value with saves present
  counts as all packs), and the check for an `-ep` already on the command line;
- the search for the start option list on a made-up exe: found as placed, and refused when the list is there twice, the
  entry does not follow `skip_intro`, a second pointer to `crashtest` exists, `ep` or the PE header is missing, or
  `crashtest` is there twice;
- the same search on the real `Sims.exe` (`SIMS_EXE`, else `..\Sims.exe`; skipped if there is none);
- the change of the entry on lotest's own process (relocated, not yet relocated, unexpected entry), and on a copy of
  lotest started suspended, whose own list (pointers in `.data` with relocations, like the game's) must show the
  changed entry once it runs.
- the base-game patches: which masks need which, the byte patterns (parsing, found once, twice, not at all), and both
  kinds of patch applied to code in lotest's own memory (the skip by running the patched code with and without a
  value).

`--start` was tried by hand against a stand-in `Sims.exe` that records its command line: no window with a saved
choice, the window without one, and the game's command line passed on unchanged (desktop and `%command%` forms).

The screenshots in the README (`docs/window.png`, `docs/deluxe.png`) show a fresh install, where every level is
offered. The checkbox's states (off and disabled below Hot Date, the user's choice from Hot Date up, on and disabled
once used) were checked in builds that simulate those installs.

## Not tested

- The game with fewer packs on a real install. In a copy of the game (with the registry value and the saves moved away
  first), `--start` with the base game only got to the original neighbourhood with the patches (1.0 picture, houses at full size), mask 0 written, no crash.
  Playing a lot, lots that contain objects of a pack left out, and the levels between were not tried. Neither was the
  game without the Deluxe content under later packs: the game passes the whole mask to object scripts, and whether
  one reacts to the missing bit is unknown.
- The real game started by Reticuloader (from the desktop, with `--start`, and through the Steam launch options), the
  Steam overlay and play time, and Proton.
