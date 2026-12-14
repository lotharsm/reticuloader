// packs.h: Reticuloader's choice of expansion packs. Used by reticuloader.cpp and tested by lotest.cpp.
//
// The game decides which packs it uses with one mask, filled at start from the packs' files (GameData\Ranger*.iff and
// a sound file per pack), with Makin' Magic always on. Maxis's start option -ep:<codes> replaces it: "-ep:" alone is
// the base game, "-ep:llhp" the base game with Livin' Large and House Party. The Steam build ignores every start
// option outside a fixed list of 26 names, so Reticuloader points that list's entry "crashtest" at the game's own
// string "ep" before the game reads its options (FindOptionSlot, AllowEpOption): one pointer in .data, which Steam's
// DRM does not encrypt. Only -crashtest is lost while it runs. Without Unleashed or Makin' Magic the game's code
// needs a few patches in memory as well (PatchGame, below), or it crashes when the neighbourhood opens.
//
// The packs are offered as a cut-off (the base game and every pack up to one), never one by one: the game checks the
// mask partly as a number (mask >= 4 and the like), so a gap would load parts of a pack that is off, and pets and
// careers expect the packs to be switched off from the top. The Deluxe content is not a pack: a setting of its own
// (kDeluxe).
//
// A pack the game has run with can never be switched off again: the game breaks (its objects, careers and Sims are in
// the saves from then on). UsedPacks finds what it has run with: the mask the game writes to the registry at every
// start (HKCU\Software\Electronic Arts\The Sims 25, SIMS_GAME_EDITION), Reticuloader's own record (reticuloader.ini,
// [packs] used=, written at each start), and, when neither exists, UserData\Options.iff in the saves (Saved Games\
// Electronic Arts\The Sims 25, where the game keeps them) or in the game folder: the game writes it, the template
// UserData folders do not have it, so it means the game has run with packs unknown: all count as used.
#pragma once
#include <windows.h>
#include <winternl.h>
#include <shlobj.h>
#include <shellapi.h>
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "ntdll.lib")
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>
#include <algorithm>

struct Pack {
    const char* code;  // for -ep:
    const wchar_t* name;
};

// in the order of the mask's bits (0x01 to 0x80)
static const Pack kPacks[] = {
    {"ll", L"Livin' Large"}, {"hp", L"House Party"}, {"hd", L"Hot Date"},  {"vc", L"Vacation"},
    {"de", L"Deluxe"},       {"ul", L"Unleashed"},   {"ss", L"Superstar"}, {"sp", L"Makin' Magic"},
};
static const int kAllPacks = sizeof kPacks / sizeof kPacks[0];

// Deluxe (bit 0x10) is not a pack but the Deluxe Edition's content (Deluxe\Deluxe.far: objects, clothes, floors, walls,
// sounds), chosen with a checkbox apart from the level. Its code also sets Livin' Large (0x11). It is offered from Hot
// Date up only: the game's "mask >= 4" checks load the content Hot Date and later packs share (ExpansionShared), and
// Deluxe's bit alone passes them. Above Hot Date it changes no numeric check (they are >= 4, 0x20 and 0x40).
static const int kDeluxe = 4;  // its index in kPacks
static const unsigned kDeluxeBit = 1u << kDeluxe;
static const int kDeluxeFrom = 3;  // the lowest level with the Deluxe content: Hot Date

// Levels count the packs only: level n is the base game and the first n packs, kAllLevel all of them.
static const int kAllLevel = kAllPacks - 1;

// the kPacks index of the last pack of a level (1 to kAllLevel)
static int LevelPack(int level) { return level - 1 + (level > kDeluxe ? 1 : 0); }

// the window's list entry for a level
static std::wstring LevelText(int level) {
    if (level <= 0) return L"Base game only";
    if (level >= kAllLevel) return L"All packs";
    return L"Base game and packs up to " + std::wstring(kPacks[LevelPack(level)].name);
}

// the game's mask for a level, with the Deluxe content or without (dropped below kDeluxeFrom)
static unsigned PackMask(int level, bool deluxe) {
    unsigned m = 0;
    for (int n = 1; n <= level && n <= kAllLevel; ++n) m |= 1u << LevelPack(n);
    return m | (deluxe && level >= kDeluxeFrom ? kDeluxeBit : 0);
}

// [choice] up_to= in reticuloader.ini: the level for its name (any case, blanks around it ignored), -1 if unknown
static const wchar_t* const kLevelNames[kAllLevel + 1] = {L"base", L"ll", L"hp", L"hd", L"vc", L"ul", L"ss", L"all"};
static int LevelFromName(const wchar_t* s) {
    while (*s == L' ' || *s == L'\t') ++s;
    size_t n = wcslen(s);
    while (n && (s[n - 1] == L' ' || s[n - 1] == L'\t')) --n;
    for (int l = 0; l <= kAllLevel; ++l)
        if (n == wcslen(kLevelNames[l]) && !_wcsnicmp(s, kLevelNames[l], n)) return l;
    return -1;
}

// The level chosen in reticuloader.ini: [choice] up_to= by name, else [choice] level= (0 to kAllLevel), which the
// launcher exe (before the DLL) saved: a choice made there must not turn into all packs. kNoChoice: neither (all packs, nothing
// changed); kBadChoice: a value that is none of them.
static const int kNoChoice = -1, kBadChoice = -2;
static int ChoiceLevel(const wchar_t* upTo, int oldLevel) {
    if (upTo[wcsspn(upTo, L" \t")]) return LevelFromName(upTo) >= 0 ? LevelFromName(upTo) : kBadChoice;
    if (oldLevel == kNoChoice) return kNoChoice;
    return oldLevel >= 0 && oldLevel <= kAllLevel ? oldLevel : kBadChoice;
}

// the lowest level that keeps every pack in used on; the Deluxe content used needs kDeluxeFrom
static int PackLevelFor(unsigned used) {
    int level = used & kDeluxeBit ? kDeluxeFrom : 0;
    for (int n = 1; n <= kAllLevel; ++n)
        if (used >> LevelPack(n) & 1) level = level > n ? level : n;
    return level;
}

// The mask to start with: the level chosen, raised to what the game has run with (*level gets the level used), and the
// Deluxe content kept on once used
static unsigned ChosenMask(int* level, bool deluxe, unsigned used) {
    *level = (std::max)((std::min)(*level, (int)kAllLevel), PackLevelFor(used));
    return PackMask(*level, deluxe || (used & kDeluxeBit));
}

// the start option for a mask below all packs: "-ep:" and the codes
static std::wstring PackOption(unsigned mask) {
    std::wstring s = L"-ep:";
    for (int i = 0; i < kAllPacks; ++i)
        if (mask >> i & 1) s += std::wstring(kPacks[i].code, kPacks[i].code + 2);
    return s;
}

// what is known about the packs the game has run with; -1: no such record
struct PackUse {
    int registry = -1;  // SIMS_GAME_EDITION (0xFF when it exists but cannot be read)
    int record = -1;    // reticuloader.ini [packs] used=
    bool ran = false;   // UserData\Options.iff exists (or the saves folder could not be found)
};

// The packs that must stay on. The game writes the registry value at every start, so saves without it mean the value
// was lost (another Windows user, a new Proton prefix): all packs, whatever the record says.
static unsigned UsedPacks(const PackUse& u) {
    if (u.registry < 0) return u.ran ? 0xFF : u.record > 0 ? (unsigned)u.record & 0xFF : 0;
    return ((unsigned)u.registry | (u.record > 0 ? (unsigned)u.record : 0)) & 0xFF;
}

// SIMS_GAME_EDITION (the game writes a string, "255"): -1 only if the key or the value does not exist, 0xFF (all packs)
// if it exists but cannot be read
static int RegistryPacks() {
    HKEY k;
    const LONG open = RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Electronic Arts\\The Sims 25", 0, KEY_READ, &k);
    if (open) return open == ERROR_FILE_NOT_FOUND ? -1 : 0xFF;
    wchar_t v[32] = {};
    DWORD type = 0, n = sizeof v - sizeof(wchar_t);
    int r = 0xFF;
    const LONG q = RegQueryValueExW(k, L"SIMS_GAME_EDITION", nullptr, &type, reinterpret_cast<BYTE*>(v), &n);
    if (q == ERROR_FILE_NOT_FOUND) r = -1;
    if (!q && type == REG_SZ) {
        wchar_t* end = nullptr;
        const long x = wcstol(v, &end, 10);
        if (end != v && x >= 0 && x <= 0xFF) r = (int)x;
    }
    RegCloseKey(k);
    return r;
}

// the game's saves: <Saved Games>\Electronic Arts\The Sims 25 (copied there from the game folder's UserData* templates)
static std::wstring SavesDir() {
    PWSTR p = nullptr;
    std::wstring s;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_SavedGames, 0, nullptr, &p)))
        s = std::wstring(p) + L"\\Electronic Arts\\The Sims 25";
    CoTaskMemFree(p);
    return s;
}

static PackUse ReadPackUse(const std::wstring& gameDir, const std::wstring& record) {
    PackUse u;
    u.registry = RegistryPacks();
    u.record = (int)GetPrivateProfileIntW(L"packs", L"used", -1, record.c_str());
    const std::wstring saves = SavesDir();
    u.ran = saves.empty();  // unknown: counts as run
    for (const std::wstring& dir : {saves, gameDir})  // the game folder too, to be safe
        u.ran |= !dir.empty() &&
                 GetFileAttributesW((dir + L"\\UserData\\Options.iff").c_str()) != INVALID_FILE_ATTRIBUTES;
    return u;
}

// The command line already has an -ep option (from the Steam launch options): the game would take the first one.
static bool HasEpOption(const std::wstring& cmd) {
    int argc = 0;
    wchar_t** argv = CommandLineToArgvW(cmd.c_str(), &argc);
    bool has = !argv;  // unreadable: refuse too
    for (int i = 1; argv && i < argc; ++i) has |= !_wcsnicmp(argv[i], L"-ep", 3) || !_wcsnicmp(argv[i], L"/ep", 3);
    if (argv) LocalFree(argv);
    return has;
}

// ---- The start option list in Sims.exe ----
// Found in the file, not at a fixed address: the strings "crashtest" and "skip_intro" (each once in .rdata), the one
// pointer to "crashtest" in .data (the list's entry; the entry before it must point at "skip_intro"), and a string
// "ep" in .rdata (the list is compared by content, any copy will do).
struct OptionSlot {
    DWORD slot = 0, crashtest = 0, ep = 0;  // RVAs
    DWORD imageBase = 0;                    // the file's preferred base
};

// nullptr, or why not
static const wchar_t* FindOptionSlot(const std::vector<BYTE>& f, OptionSlot* o) {
    if (f.size() < 0x400 || f[0] != 'M' || f[1] != 'Z') return L"not an exe";
    const DWORD pe = *reinterpret_cast<const DWORD*>(&f[0x3C]);
    if (pe > f.size() - 0x200 || memcmp(&f[pe], "PE\0\0", 4)) return L"not an exe";
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS32*>(&f[pe]);
    if (nt->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR32_MAGIC) return L"not a 32-bit exe";
    o->imageBase = nt->OptionalHeader.ImageBase;
    const IMAGE_SECTION_HEADER* sec = IMAGE_FIRST_SECTION(nt);
    const WORD ns = nt->FileHeader.NumberOfSections;
    if ((size_t)(reinterpret_cast<const BYTE*>(sec + ns) - f.data()) > f.size()) return L"not an exe";
    const IMAGE_SECTION_HEADER *rdata = nullptr, *data = nullptr;
    for (WORD i = 0; i < ns; ++i) {
        if (!strncmp(reinterpret_cast<const char*>(sec[i].Name), ".rdata", 8)) rdata = &sec[i];
        if (!strncmp(reinterpret_cast<const char*>(sec[i].Name), ".data", 8)) data = &sec[i];
    }
    auto fits = [&](const IMAGE_SECTION_HEADER* s) {
        return s && s->PointerToRawData <= f.size() && s->SizeOfRawData <= f.size() - s->PointerToRawData;
    };
    if (!fits(rdata) || !fits(data)) return L"no .rdata or .data section";
    // a string with a NUL before and after it in .rdata: how often, and the RVA of the first
    auto find = [&](const char* s, DWORD* rva) {
        const std::string needle = std::string(1, '\0') + s + std::string(1, '\0');
        const BYTE *b = &f[rdata->PointerToRawData], *e = b + rdata->SizeOfRawData;
        int count = 0;
        for (const BYTE* p = b; e - p >= (ptrdiff_t)needle.size(); ++p)
            if (!memcmp(p, needle.data(), needle.size()) && !count++)
                *rva = rdata->VirtualAddress + (DWORD)(p + 1 - b);
        return count;
    };
    DWORD skip = 0;
    if (find("crashtest", &o->crashtest) != 1 || find("skip_intro", &skip) != 1)
        return L"the start option names were not found (another game version?)";
    if (!find("ep", &o->ep)) return L"the string \"ep\" was not found (another game version?)";
    const BYTE* d = &f[data->PointerToRawData];
    int count = 0;
    for (DWORD p = 4; p + 4 <= data->SizeOfRawData; p += 4)
        if (*reinterpret_cast<const DWORD*>(d + p) == o->imageBase + o->crashtest) {
            o->slot = data->VirtualAddress + p;
            count += *reinterpret_cast<const DWORD*>(d + p - 4) == o->imageBase + skip ? 1 : 100;
        }
    if (count != 1) return L"the start option list was not found (another game version?)";
    return nullptr;
}

// The suspended game: its entry for "crashtest" pointed at "ep". The entry holds the address of "crashtest" for the
// base the image sits at, or for its preferred base if not relocated yet (then the loader relocates "ep" alike).
// nullptr, or why not.
// the address a process's exe sits at (its PEB's ImageBaseAddress), 0 if it cannot be read
static DWORD ImageBase(HANDLE process) {
    PROCESS_BASIC_INFORMATION pbi = {};
    DWORD base = 0;
    SIZE_T n = 0;
    if (NtQueryInformationProcess(process, ProcessBasicInformation, &pbi, sizeof pbi, nullptr) < 0 ||
        !ReadProcessMemory(process, reinterpret_cast<BYTE*>(pbi.PebBaseAddress) + 8, &base, 4, &n) || n != 4)
        return 0;
    return base;
}

static const wchar_t* AllowEpOption(HANDLE process, const OptionSlot& o) {
    const DWORD base = ImageBase(process);
    if (!base) return L"the game's image base could not be read";
    SIZE_T n = 0;
    DWORD v = 0;
    void* slot = reinterpret_cast<void*>((UINT_PTR)(base + o.slot));
    if (!ReadProcessMemory(process, slot, &v, 4, &n) || n != 4) return L"the start option list could not be read";
    const DWORD at = v == base + o.crashtest ? base : v == o.imageBase + o.crashtest ? o.imageBase : 0;
    if (!at) return L"the start option list in the game is not as in the file";
    const DWORD ep = at + o.ep;
    if (!WriteProcessMemory(process, slot, &ep, 4, &n) || n != 4) return L"the start option list could not be written";
    return nullptr;
}

// ---- Base-game patches ----
// The Legacy Collection's code assumes Unleashed and Makin' Magic. Without Unleashed it never creates the neighbourhood
// window (cWinNeighborhoodUL, the only one that draws), without Makin' Magic it uses Magic Town's river sound (0x1BEC2)
// without checking that it was found: either crashes when the neighbourhood opens. So with those packs off,
// Reticuloader patches the running game in memory (never the file); without Unleashed it also restores the original
// neighbourhood picture and house sizes, or the base game shows the Unleashed map. Its code is encrypted in the file by
// Steam's DRM and decrypted when it starts, so Reticuloader patches it at the game's first display call
// (reticuloader.cpp), long before the neighbourhood opens. The places are found by pattern, not at fixed addresses.
struct CodePatch {
    const char* pattern;  // hex bytes, ?? for any byte (addresses); must occur exactly once in the game's code
    int at, len;          // the bytes changed: their offset in the pattern and their number
    unsigned whenOff;     // needed when this pack bit is off
    const char* replace;  // the new bytes (len of them), or nullptr: run the bytes only when eax is not 0 (a code cave)
};
static const CodePatch kPatches[] = {
    // mov eax,[app]; test byte [eax+6Ah],20h; je (over the window's creation) -> nop nop
    {"A1 ?? ?? ?? ?? F6 40 6A 20 74 3A 68 68 02 00 00", 9, 2, 0x20, "90 90"},
    // push 1BEC2h; call (find the sound); then the sound used through eax: three places, each skipped if eax is 0
    {"68 C2 BE 01 00 E8 ?? ?? ?? ?? 8B C8 8B 10 FF 52 38", 10, 7, 0x80, nullptr},
    {"68 C2 BE 01 00 E8 ?? ?? ?? ?? 8B C8 8B 10 FF 52 34", 10, 7, 0x80, nullptr},
    {"68 C2 BE 01 00 8B 0D ?? ?? ?? ?? E8 ?? ?? ?? ?? 6A 00 6A 00 6A 00 8B 10 8B C8 FF 52 2C", 16, 13, 0x80, nullptr},
    // Without Unleashed, the original (1.0) neighbourhood: the Unleashed window loads its pictures by fixed resource
    // ids (mov ecx,<US id>; mov eax,<other id>; cmove), pointed at the 1.0 pictures UIGraphics.far still holds:
    // background 6000 / 6308 -> 5000 / 5308, the six water frames 6302-6304 + 6330-6332 / 6309-6311 + 6336-6338 -> the
    // three 1.0 frames 5302-5304 / 5309-5311, twice. The houses then stand on the 1.0 lots (LotLocations.iff has both).
    {"B9 70 17 00 00 B8 A4 18 00 00", 0, 10, 0x20, "B9 88 13 00 00 B8 BC 14 00 00"},
    {"B9 9E 18 00 00 B8 A5 18 00 00", 0, 10, 0x20, "B9 B6 14 00 00 B8 BD 14 00 00"},
    {"B9 9F 18 00 00 B8 A6 18 00 00", 0, 10, 0x20, "B9 B7 14 00 00 B8 BE 14 00 00"},
    {"B9 A0 18 00 00 B8 A7 18 00 00", 0, 10, 0x20, "B9 B8 14 00 00 B8 BF 14 00 00"},
    {"B9 BA 18 00 00 B8 C0 18 00 00", 0, 10, 0x20, "B9 B6 14 00 00 B8 BD 14 00 00"},
    {"B9 BB 18 00 00 B8 C1 18 00 00", 0, 10, 0x20, "B9 B7 14 00 00 B8 BE 14 00 00"},
    {"B9 BC 18 00 00 B8 C2 18 00 00", 0, 10, 0x20, "B9 B8 14 00 00 B8 BF 14 00 00"},
    // and its houses at 1.0 size: the house picture loader shrinks houses 1-10 (sized for the larger Unleashed map)
    // and keeps 21-30 whole: cmp eax,15h; jl -> cmp eax,1 (houses 1-30 whole; there are no houses 11-20)
    {"83 F8 15 7C 05 83 F8 1E", 2, 1, 0x20, "01"},
};
static const int kPatchCount = sizeof kPatches / sizeof kPatches[0];

static bool PatchNeeded(const CodePatch& c, unsigned mask) { return !(mask & c.whenOff); }

// "8B ?? 10" -> {0x8B, -1, 0x10}; empty if malformed
static std::vector<int> ParseBytes(const char* s) {
    std::vector<int> b;
    for (const char* p = s; *p;) {
        if (*p == ' ') {
            ++p;
            continue;
        }
        if (!p[1] || (p[2] && p[2] != ' ')) return {};
        if (p[0] == '?' && p[1] == '?') {
            b.push_back(-1);
        } else {
            char hex[3] = {p[0], p[1], 0}, *end = nullptr;
            const long v = strtol(hex, &end, 16);
            if (end != hex + 2) return {};
            b.push_back((int)v);
        }
        p += 2;
    }
    return b;
}

// how often the pattern occurs in [p, p + n), and the offset of the first match
static int CountPattern(const BYTE* p, size_t n, const std::vector<int>& pat, size_t* first) {
    int count = 0;
    if (pat.empty() || pat[0] < 0 || n < pat.size()) return 0;
    for (size_t i = 0; i + pat.size() <= n; ++i) {
        if (p[i] != pat[0]) continue;
        size_t k = 1;
        while (k < pat.size() && (pat[k] < 0 || p[i + k] == pat[k])) ++k;
        if (k == pat.size() && !count++) *first = i;
    }
    return count;
}

// The bytes of a code cave at address cave for the len bytes old at address site: run them only if eax is not 0
// (test eax,eax; je over them), then jump back behind them. And the jump to it written over them (len >= 5).
static std::vector<BYTE> CaveBytes(const BYTE* old, int len, DWORD cave, DWORD site) {
    std::vector<BYTE> c = {0x85, 0xC0, 0x74, (BYTE)len};
    c.insert(c.end(), old, old + len);
    const DWORD rel = site + len - (cave + (DWORD)c.size() + 5);
    c.push_back(0xE9);
    for (int i = 0; i < 4; ++i) c.push_back((BYTE)(rel >> (8 * i)));
    return c;
}
static std::vector<BYTE> JumpBytes(int len, DWORD site, DWORD cave) {
    std::vector<BYTE> j(len, 0x90);
    const DWORD rel = cave - (site + 5);
    j[0] = 0xE9;
    for (int i = 0; i < 4; ++i) j[1 + i] = (BYTE)(rel >> (8 * i));
    return j;
}

static bool WriteCode(HANDLE process, DWORD at, const std::vector<BYTE>& b) {
    void* p = reinterpret_cast<void*>((UINT_PTR)at);
    DWORD old = 0;
    SIZE_T n = 0;
    if (!VirtualProtectEx(process, p, b.size(), PAGE_EXECUTE_READWRITE, &old)) return false;
    const bool ok = WriteProcessMemory(process, p, b.data(), b.size(), &n) && n == b.size();
    VirtualProtectEx(process, p, b.size(), old, &old);
    FlushInstructionCache(process, p, b.size());
    return ok;
}

// One patch at address site, whose bytes are old (c.len of them). nullptr, or why not.
static const wchar_t* ApplyPatch(HANDLE process, const CodePatch& c, DWORD site, const BYTE* old) {
    if (c.replace) {
        const std::vector<int> r = ParseBytes(c.replace);
        if ((int)r.size() != c.len) return L"a patch is malformed";
        return WriteCode(process, site, std::vector<BYTE>(r.begin(), r.end())) ? nullptr : L"the code could not be written";
    }
    if (c.len < 5) return L"a patch is malformed";
    void* mem = VirtualAllocEx(process, nullptr, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!mem) return L"no memory for the patch";
    const DWORD cave = (DWORD)(UINT_PTR)mem;
    if (!WriteCode(process, cave, CaveBytes(old, c.len, cave, site)) ||
        !WriteCode(process, site, JumpBytes(c.len, site, cave)))
        return L"the code could not be written";
    return nullptr;
}

// The patches a mask needs, applied to the running game: its executable sections are read until every needed pattern
// is there exactly once (Steam's DRM decrypts them first), for up to timeoutMs. nullptr (also if none is needed), or
// why not.
static const wchar_t* PatchGame(HANDLE process, unsigned mask, DWORD timeoutMs) {
    bool any = false;
    for (const CodePatch& c : kPatches) any |= PatchNeeded(c, mask);
    if (!any) return nullptr;
    const DWORD base = ImageBase(process);
    if (!base) return L"the game's image base could not be read";
    BYTE head[0x1000];
    SIZE_T n = 0;
    if (!ReadProcessMemory(process, reinterpret_cast<void*>((UINT_PTR)base), head, sizeof head, &n) || n != sizeof head)
        return L"the game's header could not be read";
    const DWORD pe = *reinterpret_cast<const DWORD*>(&head[0x3C]);
    if (pe > sizeof head - sizeof(IMAGE_NT_HEADERS32)) return L"the game's header is not as expected";
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS32*>(&head[pe]);
    const IMAGE_SECTION_HEADER* sec = IMAGE_FIRST_SECTION(nt);
    const WORD ns = nt->FileHeader.NumberOfSections;
    if (reinterpret_cast<const BYTE*>(sec + ns) > head + sizeof head) return L"the game's header is not as expected";
    std::vector<std::vector<int>> pats;
    for (const CodePatch& c : kPatches) pats.push_back(ParseBytes(c.pattern));
    const DWORD start = GetTickCount();
    std::vector<BYTE> code;
    for (;;) {
        std::vector<DWORD> site(kPatchCount, 0);
        std::vector<std::vector<BYTE>> old(kPatchCount);
        int found = 0, needed = 0;
        for (WORD s = 0; s < ns; ++s) {
            if (!(sec[s].Characteristics & IMAGE_SCN_MEM_EXECUTE)) continue;
            code.resize(sec[s].Misc.VirtualSize);
            const DWORD at = base + sec[s].VirtualAddress;
            if (!ReadProcessMemory(process, reinterpret_cast<void*>((UINT_PTR)at), code.data(), code.size(), &n) ||
                n != code.size())
                continue;
            for (int i = 0; i < kPatchCount; ++i) {
                size_t first = 0;
                const int k = PatchNeeded(kPatches[i], mask) ? CountPattern(code.data(), code.size(), pats[i], &first) : 0;
                if (k > 1 || (k && site[i])) return L"a place to patch was found twice (another game version?)";
                if (k) {
                    site[i] = at + (DWORD)first + kPatches[i].at;
                    old[i].assign(&code[first + kPatches[i].at], &code[first + kPatches[i].at + kPatches[i].len]);
                }
            }
        }
        for (int i = 0; i < kPatchCount; ++i) {
            needed += PatchNeeded(kPatches[i], mask);
            found += site[i] != 0;
        }
        if (found == needed) {
            for (int i = 0; i < kPatchCount; ++i)
                if (site[i])
                    if (const wchar_t* why = ApplyPatch(process, kPatches[i], site[i], old[i].data())) return why;
            return nullptr;
        }
        if (WaitForSingleObject(process, 20) != WAIT_TIMEOUT) return L"the game ended before it could be patched";
        if (GetTickCount() - start > timeoutMs)
            return L"the places to patch were not found (another game version?)";
    }
}

static std::vector<BYTE> ReadWhole(const std::wstring& path) {
    std::vector<BYTE> b;
    FILE* f = nullptr;
    if (_wfopen_s(&f, path.c_str(), L"rb") || !f) return b;
    fseek(f, 0, SEEK_END);
    const long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (n > 0) {
        b.resize((size_t)n);
        if (fread(b.data(), 1, b.size(), f) != b.size()) b.clear();
    }
    fclose(f);
    return b;
}
