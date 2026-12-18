# Reticuloader: technical notes

How Reticuloader works, what it checks, and how it is built and tested. The short user guide is [README.md](README.md).

## The DLL

One 32-bit `dwmapi.dll` (Windows' own DLLs only: kernel32, user32, advapi32, shell32, ole32, ntdll and the C runtime in
ucrtbase). Placed next to `Sims.exe`, it is loaded as the game's `dwmapi.dll` before the game's own code runs. It reads
`reticuloader.ini` next to `Sims.exe` and writes there only its record (`[packs] used=`) and `reticuloader.log` (new at
every start). Loaded by any other exe it only passes dwmapi on.

**Passing dwmapi on.** Once loaded, this file is the `dwmapi.dll` of every module in the game, Windows' own DLLs too,
and some of them import by ordinal. So it exports every name of the system `dwmapi.dll` (44 on Windows 11, at ordinals
from 1000 up) and, without names, every ordinal from 100 to 399 (the system DLL uses 100 to 217). Each export jumps to
the same name or ordinal of the system `dwmapi.dll`, loaded by its full path at the first call; one the system DLL
lacks fails only when it is called. The names come from the system DLL's export list (`dwmapi_names.h`, `dwmapi.def`);
a later Windows that adds a name imported by one of its own DLLs would need that name added.

**The choice** is `[choice] up_to=` (`base`, `ll`, `hp`, `hd`, `vc`, `ul`, `ss`, `all`) and `deluxe=` (1 if missing).
A choice below the packs the game has run with is raised to them (a log line). An `up_to` that is none of the names
stops the game, and so do a missing `reticuloader.ini` and a missing or empty `up_to`: a lost choice must not turn into
every pack (`up_to = all` asks for that). The `reticuloader.ini` in the repository is the one to ship: `up_to = base`,
`deluxe = 0`, so a forgotten edit starts the base game, never packs. Without `up_to`, a `[choice] level=` (0 for the
base game to 7 for all packs, as the launcher exe before the DLL saved it) is taken instead, so a choice made there
never turns into all packs.

**Reticulayer and SimsModLoader** use other names (`msvfw32.dll` or `version.dll`, and `winmm.dll`). Reticuloader and
Reticulayer both hook `EnumDisplayDevicesA` and `EnumDisplaySettingsA` in the game's import table; each keeps the
slot's previous value and calls it, so the order they load in does not matter. Both let SimsModLoader check the game's
code before they patch it (below).

**Proton / Wine** (not tested): Wine loads its built-in `dwmapi.dll` unless `WINEDLLOVERRIDES="dwmapi=n,b"` is set.
Then Reticuloader is not loaded at all and the game runs with every pack; the same goes for Windows if `dwmapi.dll` is
deleted. Nothing in a DLL that is not loaded can prevent that.

## Expansion packs

**A pack the game has run with can never be switched off again**: the game breaks, because the pack's objects, careers
and Sims are in the saves from then on. So a choice below those packs is raised to them. On an install that has
run with every pack (the normal case after the first start from Steam), every choice becomes all packs.

**How.** The game keeps the packs it uses in one mask. At start it fills the mask from the packs' files
(`GameData\Ranger*.iff`, small marker files holding one text resource each, and a sound file per pack), and Makin'
Magic is always switched on. Maxis's start option `-ep:<codes>` replaces the mask: `-ep:` alone is the base game,
`-ep:llhp` the base game with Livin' Large and House Party. The Steam build ignores every start option outside a fixed
list of 26 names. Reticuloader therefore points that list's entry `crashtest` at the game's own string `ep` at its
DllMain, before the game reads any option: one pointer in `.data`, which Steam's DRM does not encrypt; only
`-crashtest` is lost while it runs. The option itself: Reticuloader points `GetCommandLineA` and `GetCommandLineW` in
the game's import table at its own functions, which return the game's command line with `-ep:<codes>` added. The
game's C runtime reads the command line through them once, when it starts (in 1.10.7 at 0x8175F8), which is after every
DLL is loaded. The list is found in the file (the strings in `.rdata`, the one pointer to `crashtest` in `.data` right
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
decrypted when the game starts, so Reticuloader patches it at the game's first `EnumDisplayDevicesA` or
`EnumDisplaySettingsA` call (through its import table), when the code is decrypted and long before the neighbourhood
opens. SimsModLoader checks a hash of the game's code at the game's first `winmm` call and refuses every mod if it is
patched by then, so before patching the game "calls" `timeGetTime` once through its own import table (as
Reticulayer's proxy does). The places are found by their bytes, not at fixed addresses, and each must be found
exactly once (in game version 1.10.7: +0x61BAD, +0x20153C, +0x2019AA, +0x201A29, the ids at +0xA530B to +0xA53FC, the
house size at +0x2D1CA). If they are not found, the game is stopped (it would crash in the neighbourhood); with all
packs, or with both packs on, nothing is patched. Other gaps, such as careers with Superstar or Makin' Magic but
without Unleashed, cannot occur with the cut-off.

**The choice is a cut-off**: the base game and every pack up to one. Single packs are not offered: the game checks the
mask partly as a number (`mask >= 4` and the like), so a gap would load parts of a pack that is off, and pets and
careers expect packs to be switched off from the top (Makin' Magic, then Superstar, then Unleashed).

**Deluxe is not a pack**, so it is a setting of its own (`deluxe=`), not a level. Bit 0x10 (`GameData\RangerD.iff`,
`-ep` code `de`, which also sets Livin' Large) switches on the Deluxe Edition's content in `Deluxe\Deluxe.far`: 19
objects, 54 clothes, 13 floors, 31 walls and its sounds. All ten places in the game that test the bit load that content
or add its page to the credits; none changes how the game runs. Apart from bit tests, the game reads the mask as a
number only as `> 0`, `>= 4`, `>= 0x20` and `>= 0x40` (and prints it), so leaving the content out under later packs
changes none of them. Switching it on below Hot Date would: Deluxe's bit alone passes `>= 4`, which loads the content
Hot Date and later packs share (`ExpansionShared`: sounds, clothes, objects). So the setting counts from Hot Date up
(below, the content is always off), and is on by default, as the game starts. Once the game has run with the content, it
stays on, and the lowest level is Hot Date. Switching it on later is allowed: like a pack added later, that adds
content. "All packs" without it starts the game with `-ep` and everything but `de` (mask 0xEF).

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
- So Livin' Large or House Party with the Deluxe content is allowed only once a test on a copy of the game shows it
  works (`kDeluxeFrom` in `packs.h`). Deluxe with the base game alone is impossible either way: `de` also sets Livin'
  Large.

**The guard.** The packs the game has run with are taken from:
- `SIMS_GAME_EDITION` in `HKCU\Software\Electronic Arts\The Sims 25`, the mask the game writes at every start (also
  when started without Reticuloader). If the value exists but cannot be read, all packs count as used;
- Reticuloader's own record, `reticuloader.ini` next to `Sims.exe` (`[packs] used=`, every mask it started the game
  with);
- `UserData\Options.iff` in the saves (`Saved Games\Electronic Arts\The Sims 25`, where the game keeps them) or in the
  game folder. The game writes it; the template folders `UserData2` to `UserData8` do not have it. Without the registry
  value it means the value was lost (another Windows user, a new Proton prefix) while the game has run, with packs
  unknown: every pack counts as used, whatever the record says. So does a saves folder that cannot be found.

With fewer packs than all, a failure must not let the game run with every pack (that would lock all packs for good).
So Reticuloader ends the game, with the reason in a message box and in `reticuloader.log`, before it reads its options
(at its first command-line read; nothing is shown at DllMain, under the loader lock) or before its neighbourhood opens:
- if `reticuloader.ini` is missing, or `up_to` is missing, empty or not one of the names (or `level=` not 0 to 7);
- if the command line already has an `-ep` option (from the Steam launch options; the game would take the first);
- if the list is not found in `Sims.exe`, or the entry in the game is not as in the file;
- if the import table has no `GetCommandLineA`/`W` to hook (then it ends at DllMain, with the log line only), or no
  `EnumDisplayDevicesA` / `EnumDisplaySettingsA` to check and patch from;
- if `reticuloader.ini` cannot be written (the record);
- at the first display call: if the game has not read its command line through the hooks (the option never reached
  it), or the code patches fail.

The code patches can only be missed without a stop if the game never makes either display call before its neighbourhood
opens (in 1.10.7 it makes them at start, long before): then it would crash there, with the chosen mask already in place,
so no pack is locked by it.

The game is started by Steam as always, so the DRM's check for Steam needs nothing from Reticuloader; started outside
Steam, the DRM restarts it through Steam, and the DLL does the same again in the new process. When the game exits
normally, Reticuloader compares `SIMS_GAME_EDITION` with the mask chosen and writes the result to `reticuloader.log`.

Not covered: saves played with more packs on another computer and brought here (Steam Cloud, a copy) without that
computer's registry value. Only reading the saves themselves could find those packs.

## Tested game versions

Everything that relies on the game's own executable, and the `Sims.exe` builds it was tested on. A build is named by
its file version, PE header values and hash (the same values Reticulayer's proxy writes as the second line of its
`reticulayer_proxy.log`):

| Build | File version | PE time stamp | Image size | File size (bytes) | Steam DRM wrapper | SHA-256 of `Sims.exe` |
|---|---|---|---|---|---|---|
| A | 1.10.7 (Steam) | 0x67E72E1B | 0x702000 | 7 125 288 | yes | `B7C8765ED2383CBDA8C047694D54A21D97895C8DAE57DCC87716CA6E78B342E3` |

| Part | Relies on | Build A |
|---|---|---|
| start option list (`crashtest` points at `ep`) | the 26 option names in `.rdata` and their pointers in `.data` (entry at +0x651F0C) | found by `lotest` on the file; in a copy of the game: every level above started with its mask (2026-12-14) |
| command-line hooks | `GetCommandLineA` / `GetCommandLineW` in the import table, read once by the C runtime | in a copy of the game (2026-12-14) |
| neighbourhood window without Unleashed | the jump around its creation (+0x61BAD) | in a copy of the game: `base` reaches the neighbourhood (2026-12-14) |
| river sound without Makin' Magic | its three uses (+0x20153C, +0x2019AA, +0x201A29) | in a copy of the game: `base` reaches the neighbourhood (2026-12-14) |
| 1.0 neighbourhood pictures | the 14 picture ids (+0xA530B to +0xA53FC) | in a copy of the game: the 1.0 neighbourhood, houses on the 1.0 lots (2026-12-14) |
| house sizes 1-10 | one byte in the house picture loader (+0x2D1CA) | in a copy of the game: full size (2026-12-14) |
| pack mask (bits, the game's numeric checks; `kDeluxeFrom`) | how the game's code reads the mask (no patch) | read from the code only; `vc` with `deluxe=1` gave mask 31 in a copy (2026-12-14) |
| SimsModLoader call | a `ret` byte in `.text`, the `winmm` import `timeGetTime` | not tested with SimsModLoader (see [Not tested](#not-tested)) |

Offsets are from the image base. A newly tested build gets its own row in the first table and its own column in the
second. A part a choice needs that is not found on a build stops the game with the reason (see the guard above),
since the game would otherwise run with every pack or crash in the neighbourhood.

## Build and test

`build.bat` builds `out\dwmapi.dll` and `out\lotest.exe` with MSVC (Visual Studio 2017 or newer, or the Build
Tools, with the C++ x86 tools; found with vswhere). Hybrid CRT: the VC runtime is linked in and the C runtime comes
from Windows' ucrtbase.dll, so nothing has to be installed.

`test.bat` runs `lotest`, which never starts the game. It tests:
- levels, masks and start options with and without the Deluxe content (dropped below Hot Date; once used, Hot Date is
  the lowest level), the ini's level names and the launcher's `level=`, the choice raised to the packs used, the log's
  texts, the guard's rules (a lost registry value with saves present counts as all packs), and the check for an `-ep`
  already on the command line;
- the search for the start option list on a made-up exe: found as placed, and refused when the list is there twice, the
  entry does not follow `skip_intro`, a second pointer to `crashtest` exists, `ep` or the PE header is missing, or
  `crashtest` is there twice;
- the same search on the real `Sims.exe` (`SIMS_EXE`, else `..\Sims.exe`; skipped if there is none);
- the change of the entry on lotest's own process (relocated, not yet relocated, unexpected entry), and on a copy of
  lotest started suspended, whose own list (pointers in `.data` with relocations, like the game's) must show the
  changed entry once it runs.
- the base-game patches: which masks need which, the byte patterns (parsing, found once, twice, not at all), and both
  kinds of patch applied to code in lotest's own memory (the skip by running the patched code with and without a
  value);
- `out\dwmapi.dll` against the system `dwmapi.dll`: every name of the system DLL is exported, ordinals 100 to 399
  exist, and `DwmIsCompositionEnabled` called by name and by its ordinal gives the system DLL's answer.

In a copy of the game (Steam running, the copy's `Sims.exe` started directly, the registry value and the saves moved
away first, restored after each run): `base` reached the original neighbourhood with mask 0; `vc` with `deluxe=1`
reached it with mask 31 (Downtown and Vacation on, Studio Town and Magic Town off); `up_to=bogus` stopped at the message
box, before the game wrote any mask; an ini with only the launcher's `level=0` started the base game (mask 0); the
repository's `reticuloader.ini` as it is started the base game (mask 0). These stopped at the message box with no frame
drawn and no mask written: no `reticuloader.ini`; a build forced to fail the code patches; a build whose command-line
hooks did not mark the option as read (as if the game had read its command line another way). Reticulayer's proxy was
installed in the copy: its `fast_sprites` and `res_1080_15x` were applied as without Reticuloader.

## Not tested

- The game with fewer packs on a real install, playing a lot, lots that contain objects of a pack left out, and the
  levels not listed above. Neither was the game without the Deluxe content under later packs: the game passes the
  whole mask to object scripts, and whether one reacts to the missing bit is unknown.
- The game started from Steam (every run above started the copy's `Sims.exe` directly), the Steam overlay, themed
  windows and anything else that calls `dwmapi` through the DLL in the game.
- SimsModLoader next to Reticuloader (it was not installed in the copy).
- Other Windows versions and Proton. Reading the ini, the registry and the saves folder runs in DllMain, under the
  loader lock; that worked here but is not checked elsewhere.
