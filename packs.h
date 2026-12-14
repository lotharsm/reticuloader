// packs.h: Reticuloader's choice of expansion packs. Used by reticuloader.cpp and tested by lotest.cpp.
//
// The game decides which packs it uses with one mask, filled at start from the packs' files (GameData\Ranger*.iff and
// a sound file per pack), with Makin' Magic always on. Maxis's start option -ep:<codes> replaces it: "-ep:" alone is
// the base game, "-ep:llhp" the base game with Livin' Large and House Party. The Steam build ignores every start
// option outside a fixed list of 26 names, so Reticuloader points that list's entry "crashtest" at the game's own
// string "ep" while the game is still suspended at its start (FindOptionSlot, AllowEpOption): one pointer in .data,
// which Steam's DRM does not encrypt. No code of the game changes, the game started without Reticuloader is not
// affected, and only -crashtest is lost while it runs.
//
// The packs are offered as a cut-off (the base game and every pack up to one), never one by one: the game checks the
// mask partly as a number (mask >= 4 and the like), so a gap would load parts of a pack that is off, and pets and
// careers expect the packs to be switched off from the top. The Deluxe content is not a pack: a checkbox (kDeluxe).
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
#include <tlhelp32.h>
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "ntdll.lib")
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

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

// the lowest level that keeps every pack in used on; the Deluxe content used needs kDeluxeFrom
static int PackLevelFor(unsigned used) {
    int level = used & kDeluxeBit ? kDeluxeFrom : 0;
    for (int n = 1; n <= kAllLevel; ++n)
        if (used >> LevelPack(n) & 1) level = level > n ? level : n;
    return level;
}

// the note on what must stay on, for a level from PackLevelFor (1 to kAllLevel - 1)
static std::wstring UsedText(int level, bool deluxe) {
    return L"The game has run with packs up to " + std::wstring(kPacks[LevelPack(level)].name) +
           (deluxe ? L" and the Deluxe content" : L"") + L": these stay on.";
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

// Steam's client is running (the game's DRM would otherwise restart it through Steam, without the option). By the
// process list: the pid Steam leaves in the registry (ActiveProcess) can be stale while Steam runs.
static bool SteamRunning() {
    HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (s == INVALID_HANDLE_VALUE) return false;
    PROCESSENTRY32W e = {sizeof e};
    bool found = false;
    for (BOOL ok = Process32FirstW(s, &e); ok && !found; ok = Process32NextW(s, &e))
        found = !_wcsicmp(e.szExeFile, L"steam.exe");
    CloseHandle(s);
    return found;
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
static const wchar_t* AllowEpOption(HANDLE process, const OptionSlot& o) {
    PROCESS_BASIC_INFORMATION pbi = {};
    DWORD base = 0;
    SIZE_T n = 0;
    if (NtQueryInformationProcess(process, ProcessBasicInformation, &pbi, sizeof pbi, nullptr) < 0 ||
        !ReadProcessMemory(process, reinterpret_cast<BYTE*>(pbi.PebBaseAddress) + 8, &base, 4, &n) || n != 4)
        return L"the game's image base could not be read";
    DWORD v = 0;
    void* slot = reinterpret_cast<void*>((UINT_PTR)(base + o.slot));
    if (!ReadProcessMemory(process, slot, &v, 4, &n) || n != 4) return L"the start option list could not be read";
    const DWORD at = v == base + o.crashtest ? base : v == o.imageBase + o.crashtest ? o.imageBase : 0;
    if (!at) return L"the start option list in the game is not as in the file";
    const DWORD ep = at + o.ep;
    if (!WriteProcessMemory(process, slot, &ep, 4, &n) || n != 4) return L"the start option list could not be written";
    return nullptr;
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
