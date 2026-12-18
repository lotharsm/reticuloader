// lotest.cpp: Reticuloader's pack choice (packs.h): levels, masks, the ini's names and start options, the guard's
// rules, the search for the start option list (a made-up exe, and the real Sims.exe if given), the change of the list in
// a process started suspended, the code patches, and out\dwmapi.dll passing dwmapi on. Never starts the game.
// Usage: lotest [Sims.exe]. Built by build.bat, run by test.bat.
#include "packs.h"

static int g_fail = 0;
#define CHECK(c, ...)                                  \
    do {                                               \
        if (!(c)) {                                    \
            printf("FAIL: lotest: " __VA_ARGS__);      \
            printf("\n");                              \
            ++g_fail;                                  \
        }                                              \
    } while (0)

// a made-up 32-bit exe: .rdata at RVA 0x2000 with the strings, .data at RVA 0x3000 with the option list
static std::vector<BYTE> MadeUpExe(const char* rdata, size_t rdataLen, const DWORD* list, int listLen) {
    std::vector<BYTE> f(0x800);
    f[0] = 'M', f[1] = 'Z';
    *reinterpret_cast<DWORD*>(&f[0x3C]) = 0x80;
    auto* nt = reinterpret_cast<IMAGE_NT_HEADERS32*>(&f[0x80]);
    nt->Signature = IMAGE_NT_SIGNATURE;
    nt->FileHeader.NumberOfSections = 2;
    nt->FileHeader.SizeOfOptionalHeader = sizeof(IMAGE_OPTIONAL_HEADER32);
    nt->OptionalHeader.Magic = IMAGE_NT_OPTIONAL_HDR32_MAGIC;
    nt->OptionalHeader.ImageBase = 0x400000;
    IMAGE_SECTION_HEADER* s = IMAGE_FIRST_SECTION(nt);
    memcpy(s[0].Name, ".rdata", 6), s[0].VirtualAddress = 0x2000;
    s[0].PointerToRawData = 0x400, s[0].SizeOfRawData = 0x200;
    memcpy(s[1].Name, ".data", 5), s[1].VirtualAddress = 0x3000;
    s[1].PointerToRawData = 0x600, s[1].SizeOfRawData = 0x200;
    memcpy(&f[0x400], rdata, rdataLen);
    memcpy(&f[0x600], list, listLen * 4);
    return f;
}

static volatile DWORD g_list[2] = {1, 2};  // in lotest's own .data, for AllowEpOption on this process

static void PackTest(const wchar_t* simsExe) {
    CHECK(!strcmp(kPacks[kDeluxe].code, "de") && kDeluxeBit == 0x10 && !strcmp(kPacks[kDeluxeFrom - 1].code, "hd"),
          "kDeluxe / kDeluxeFrom are not Deluxe and Hot Date");
    CHECK(PackMask(0, false) == 0 && PackMask(2, false) == 0x03 && PackMask(4, false) == 0x0F &&
              PackMask(5, false) == 0x2F && PackMask(kAllLevel, false) == 0xEF && PackMask(kAllLevel, true) == 0xFF,
          "PackMask without / with all of Deluxe");
    CHECK(PackMask(3, true) == 0x17 && PackMask(5, true) == 0x3F, "PackMask with Deluxe from Hot Date");
    CHECK(PackMask(0, true) == 0 && PackMask(2, true) == 0x03, "PackMask must drop Deluxe below Hot Date");
    for (int l = 0; l <= kAllLevel; ++l) {
        CHECK(PackLevelFor(PackMask(l, false)) == l, "PackLevelFor(PackMask(%d, false))", l);
        if (l >= kDeluxeFrom) CHECK(PackLevelFor(PackMask(l, true)) == l, "PackLevelFor(PackMask(%d, true))", l);
    }
    CHECK(PackLevelFor(0x80) == kAllLevel && PackLevelFor(0x20) == 5,
          "PackLevelFor with a gap must keep every pack below");
    CHECK(PackLevelFor(0x10) == kDeluxeFrom && PackLevelFor(0x11) == kDeluxeFrom,
          "PackLevelFor: the Deluxe content used needs Hot Date");
    CHECK(PackOption(0) == L"-ep:" && PackOption(0x03) == L"-ep:llhp" && PackOption(0x7F) == L"-ep:llhphdvcdeulss" &&
              PackOption(0xEF) == L"-ep:llhphdvculsssp",
          "PackOption");
    CHECK(LevelText(0) == L"Base game only" && LevelText(4) == L"Base game and packs up to Vacation" &&
              LevelText(5) == L"Base game and packs up to Unleashed" &&
              LevelText(6) == L"Base game and packs up to Superstar" && LevelText(kAllLevel) == L"All packs",
          "LevelText");

    PackUse u;
    CHECK(UsedPacks(u) == 0, "nothing known: no pack used");
    u.ran = true;
    CHECK(UsedPacks(u) == 0xFF, "the game ran, packs unknown: all used");
    u.registry = 3, u.record = 4;
    CHECK(UsedPacks(u) == 7, "registry and record together");
    u.registry = 0, u.record = -1;
    CHECK(UsedPacks(u) == 0, "the registry says base game");
    u.registry = -1, u.record = 3;
    CHECK(UsedPacks(u) == 0xFF, "registry lost but saves there: all used, whatever the record says");
    u.ran = false;
    CHECK(UsedPacks(u) == 3, "only the record");

    CHECK(!HasEpOption(L"\"C:\\G\\Sims.exe\" -w 1920 -skip_intro") && !HasEpOption(L"\"C:\\G\\Sims.exe\""),
          "HasEpOption without one");
    CHECK(HasEpOption(L"\"C:\\G\\Sims.exe\" -EP:llhp") && HasEpOption(L"\"C:\\G\\Sims.exe\" -w 1920 -ep:") &&
              HasEpOption(L"\"C:\\G\\Sims.exe\" /ep7"),
          "HasEpOption missed one");

    // the strings at .rdata +1 (skip_intro, RVA 0x2001), +12 (crashtest, 0x200C), +22 (ep, 0x2016)
    static const char good[] = "\0skip_intro\0crashtest\0ep\0";
    const DWORD skip = 0x402001, crash = 0x40200C;
    const DWORD list[] = {0x402099, skip, crash, 0x402099};
    OptionSlot o;
    CHECK(!FindOptionSlot(MadeUpExe(good, sizeof good, list, 4), &o) && o.slot == 0x3008 && o.crashtest == 0x200C &&
              o.ep == 0x2016 && o.imageBase == 0x400000,
          "FindOptionSlot: the made-up list");
    const DWORD twice[] = {skip, crash, skip, crash}, noSkip[] = {0x402099, 0x402099, crash, 0};
    const DWORD stray[] = {skip, crash, crash, 0};
    CHECK(FindOptionSlot(MadeUpExe(good, sizeof good, twice, 4), &o), "FindOptionSlot took a list found twice");
    CHECK(FindOptionSlot(MadeUpExe(good, sizeof good, noSkip, 4), &o),
          "FindOptionSlot took an entry not after skip_intro");
    CHECK(FindOptionSlot(MadeUpExe(good, sizeof good, stray, 4), &o), "FindOptionSlot took a stray second pointer");
    static const char noEp[] = "\0skip_intro\0crashtest\0epx\0",
                      twoCrash[] = "\0skip_intro\0crashtest\0ep\0crashtest\0";
    CHECK(FindOptionSlot(MadeUpExe(noEp, sizeof noEp, list, 4), &o), "FindOptionSlot took a file without \"ep\"");
    CHECK(FindOptionSlot(MadeUpExe(twoCrash, sizeof twoCrash, list, 4), &o), "FindOptionSlot took crashtest twice");
    std::vector<BYTE> bad = MadeUpExe(good, sizeof good, list, 4);
    bad[0x80] = 'X';
    CHECK(FindOptionSlot(bad, &o), "FindOptionSlot took a file without PE header");
    CHECK(FindOptionSlot(std::vector<BYTE>(16), &o), "FindOptionSlot took a short file");

    // AllowEpOption on this process: relocated, not yet relocated, and not as expected
    const DWORD base = (DWORD)(UINT_PTR)GetModuleHandleW(nullptr);
    o = OptionSlot();
    o.slot = (DWORD)(UINT_PTR)&g_list[1] - base, o.crashtest = 0x100, o.ep = 0x200, o.imageBase = 0x10000000;
    g_list[1] = base + 0x100;
    CHECK(!AllowEpOption(GetCurrentProcess(), o) && g_list[1] == base + 0x200, "AllowEpOption: relocated");
    g_list[1] = 0x10000100;
    CHECK(!AllowEpOption(GetCurrentProcess(), o) && g_list[1] == 0x10000200, "AllowEpOption: not yet relocated");
    g_list[1] = 5;
    CHECK(AllowEpOption(GetCurrentProcess(), o) && g_list[1] == 5, "AllowEpOption wrote an unexpected entry");

    // the game's own exe, if given
    if (simsExe) {
        const std::vector<BYTE> f = ReadWhole(simsExe);
        const wchar_t* why = FindOptionSlot(f, &o);
        CHECK(!why, "the start option list in %ls: %ls", simsExe, why ? why : L"");
        if (!why) printf("lotest: %ls: start option list entry at +0x%lX, \"ep\" at +0x%lX\n", simsExe, o.slot, o.ep);
    }
}

// A list like the game's: pointers in .data to strings in .rdata, with relocations. lotest --child exits 0 if its entry
// points at "ep_t": the parent started it suspended and let AllowEpOption change it before its code ran, as
// Reticuloader does from DllMain.
static const char kOptCrash[] = "crashtest_t", kOptEp[] = "ep_t";
static const char* volatile g_opt[2] = {"skip_intro_t", kOptCrash};

static void SuspendedTest() {
    wchar_t self[MAX_PATH];
    GetModuleFileNameW(nullptr, self, MAX_PATH);
    const std::vector<BYTE> f = ReadWhole(self);
    if (f.size() < 0x400) {
        CHECK(false, "lotest could not read itself");
        return;
    }
    const DWORD base = (DWORD)(UINT_PTR)GetModuleHandleW(nullptr);
    OptionSlot o;
    o.slot = (DWORD)(UINT_PTR)&g_opt[1] - base, o.crashtest = (DWORD)(UINT_PTR)kOptCrash - base;
    o.ep = (DWORD)(UINT_PTR)kOptEp - base;
    const DWORD pe = *reinterpret_cast<const DWORD*>(&f[0x3C]);
    o.imageBase = reinterpret_cast<const IMAGE_NT_HEADERS32*>(&f[pe])->OptionalHeader.ImageBase;
    wchar_t cmd[] = L"lotest --child";
    STARTUPINFOW si = {sizeof si};
    PROCESS_INFORMATION pi = {};
    if (!CreateProcessW(self, cmd, nullptr, nullptr, FALSE, CREATE_SUSPENDED, nullptr, nullptr, &si, &pi)) {
        CHECK(false, "the suspended child could not be started");
        return;
    }
    const wchar_t* why = AllowEpOption(pi.hProcess, o);
    CHECK(!why, "AllowEpOption on a suspended process: %ls", why ? why : L"");
    if (why) TerminateProcess(pi.hProcess, 1);
    ResumeThread(pi.hThread);
    WaitForSingleObject(pi.hProcess, 10000);
    DWORD code = 99;
    GetExitCodeProcess(pi.hProcess, &code);
    CHECK(why || code == 0, "the suspended child did not see its entry changed (exit %lu)", code);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
}

// The base-game patches: the table, which masks need which, the pattern search, and both kinds of patch on code in
// lotest's own memory (the cave one by calling the patched code)
static void PatchTest() {
    for (const CodePatch& c : kPatches) {
        const std::vector<int> p = ParseBytes(c.pattern);
        CHECK(!p.empty() && p[0] >= 0 && c.at >= 0 && c.at + c.len <= (int)p.size(), "kPatches: %s", c.pattern);
        CHECK(c.replace ? (int)ParseBytes(c.replace).size() == c.len : c.len >= 5, "kPatches: the change of %s",
              c.pattern);
    }
    auto needed = [](unsigned mask) {
        int k = 0;
        for (const CodePatch& c : kPatches) k += PatchNeeded(c, mask);
        return k;
    };
    CHECK(needed(PackMask(0, false)) == 12 && needed(PackMask(4, true)) == 12 && needed(PackMask(5, false)) == 3 &&
              needed(PackMask(6, true)) == 3 && needed(PackMask(kAllLevel, false)) == 0 && needed(0xFF) == 0 &&
              needed(0x81) == 9,
          "PatchNeeded: 9 without Unleashed, 3 without Makin' Magic, none with both");
    CHECK(ParseBytes("8B ?? 10") == std::vector<int>({0x8B, -1, 0x10}), "ParseBytes");
    CHECK(ParseBytes("8").empty() && ParseBytes("8G").empty() && ParseBytes("8B1").empty() && ParseBytes("?A").empty(),
          "ParseBytes took a malformed pattern");
    const BYTE hay[] = {1, 0x8B, 7, 0x10, 0x8B, 8, 0x10, 0x8B, 9, 0x11};
    size_t first = 99;
    CHECK(CountPattern(hay, sizeof hay, ParseBytes("8B ?? 10"), &first) == 2 && first == 1, "CountPattern: twice");
    CHECK(CountPattern(hay, sizeof hay, ParseBytes("8B ?? 11"), &first) == 1 && first == 7, "CountPattern: once");
    CHECK(CountPattern(hay, sizeof hay, ParseBytes("8B ?? 12"), &first) == 0 &&
              CountPattern(hay, sizeof hay, ParseBytes("?? 8B"), &first) == 0 &&
              CountPattern(hay, 2, ParseBytes("8B ?? 10"), &first) == 0,
          "CountPattern: none, a leading ??, too short");

    // int f(int x): mov eax,[esp+4]; mov eax,7; nop; nop (the 7 bytes patched); ret
    static const BYTE fn[] = {0x8B, 0x44, 0x24, 0x04, 0xB8, 0x07, 0x00, 0x00, 0x00, 0x90, 0x90, 0xC3};
    BYTE* mem = static_cast<BYTE*>(VirtualAlloc(nullptr, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
    if (!mem) {
        CHECK(false, "no executable memory for the patch test");
        return;
    }
    memcpy(mem, fn, sizeof fn);
    auto f = reinterpret_cast<int(__cdecl*)(int)>(mem);
    CHECK(f(0) == 7 && f(5) == 7, "the unpatched test code");
    const CodePatch cave = {"", 4, 7, 0x80, nullptr};
    const wchar_t* why = ApplyPatch(GetCurrentProcess(), cave, (DWORD)(UINT_PTR)(mem + 4), fn + 4);
    CHECK(!why && mem[4] == 0xE9 && mem[9] == 0x90 && mem[10] == 0x90, "ApplyPatch (cave): %ls", why ? why : L"jump");
    CHECK(!why && f(0) == 0 && f(5) == 7, "the patched code must skip the bytes only when eax is 0");
    mem[100] = 0x74, mem[101] = 0x3A, mem[102] = 0x68;
    const CodePatch nop = {"", 0, 2, 0x20, "90 90"};
    CHECK(!ApplyPatch(GetCurrentProcess(), nop, (DWORD)(UINT_PTR)(mem + 100), mem + 100) && mem[100] == 0x90 &&
              mem[101] == 0x90 && mem[102] == 0x68,
          "ApplyPatch (replace)");
    VirtualFree(mem, 0, MEM_RELEASE);

    CHECK(!PatchGame(GetCurrentProcess(), 0xFF, 0), "PatchGame with every pack must do nothing");
    CHECK(PatchGame(GetCurrentProcess(), 0, 0) != nullptr, "PatchGame found the game's code in lotest");
}

// the ini's choice: names, and the mask with what the game has run with
static void ChoiceTest() {
    CHECK(LevelFromName(L"base") == 0 && LevelFromName(L" HD ") == 3 && LevelFromName(L"\tall") == kAllLevel &&
              LevelFromName(L"ss") == 6,
          "LevelFromName");
    CHECK(LevelFromName(L"") < 0 && LevelFromName(L"mm") < 0 && LevelFromName(L"hdx") < 0 && LevelFromName(L"h") < 0,
          "LevelFromName took a wrong name");
    CHECK(ChoiceLevel(L"hd", kNoChoice) == 3 && ChoiceLevel(L" ", kNoChoice) == kNoChoice &&
              ChoiceLevel(L"bogus", kNoChoice) == kBadChoice && ChoiceLevel(L"vc", 0) == 4,
          "ChoiceLevel by up_to");
    CHECK(ChoiceLevel(L"", 0) == 0 && ChoiceLevel(L"", kAllLevel) == kAllLevel && ChoiceLevel(L"", 8) == kBadChoice &&
              ChoiceLevel(L"", -5) == kBadChoice,
          "ChoiceLevel must take the launcher's level= when up_to is empty");
    int l = 0;
    CHECK(ChosenMask(&l, true, 0) == 0 && l == 0, "ChosenMask: base game, nothing used");
    l = 0;
    CHECK(ChosenMask(&l, false, 0x17) == 0x17 && l == 3, "ChosenMask must raise to the packs used (with Deluxe)");
    l = 2;
    CHECK(ChosenMask(&l, false, 0x10) == 0x17 && l == 3, "ChosenMask must keep the Deluxe content once used");
    l = 9;
    CHECK(ChosenMask(&l, true, 0) == 0xFF && l == kAllLevel, "ChosenMask: above all packs");
    l = 5;
    CHECK(ChosenMask(&l, false, 0x0F) == 0x2F && l == 5, "ChosenMask: above the packs used");
}

// the names a loaded module exports
static std::vector<std::string> ExportNames(HMODULE m) {
    std::vector<std::string> v;
    const BYTE* b = reinterpret_cast<const BYTE*>(m);
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS32*>(b + reinterpret_cast<const IMAGE_DOS_HEADER*>(b)->e_lfanew);
    const IMAGE_DATA_DIRECTORY& d = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT];
    if (!d.VirtualAddress) return v;
    const auto* e = reinterpret_cast<const IMAGE_EXPORT_DIRECTORY*>(b + d.VirtualAddress);
    const DWORD* names = reinterpret_cast<const DWORD*>(b + e->AddressOfNames);
    for (DWORD i = 0; i < e->NumberOfNames; ++i) v.push_back(reinterpret_cast<const char*>(b + names[i]));
    return v;
}

// out\dwmapi.dll (next to lotest) against the system's: every name it has, and a call by name and by ordinal
static void ForwardTest() {
    wchar_t self[MAX_PATH], sys[MAX_PATH];
    GetModuleFileNameW(nullptr, self, MAX_PATH);
    std::wstring dir(self);
    dir.resize(dir.find_last_of(L"\\/"));
    HMODULE ours = LoadLibraryW((dir + L"\\dwmapi.dll").c_str());
    GetSystemDirectoryW(sys, MAX_PATH);
    HMODULE real = LoadLibraryW((std::wstring(sys) + L"\\dwmapi.dll").c_str());
    if (!ours || !real || ours == real) {
        CHECK(false, "out\\dwmapi.dll or the system dwmapi.dll could not be loaded apart");
        return;
    }
    int missing = 0;
    for (const std::string& n : ExportNames(real))
        if (!GetProcAddress(ours, n.c_str())) printf("lotest: dwmapi.dll does not export %s\n", n.c_str()), ++missing;
    CHECK(!missing, "dwmapi.dll lacks %d names of the system dwmapi.dll", missing);
    typedef HRESULT(WINAPI * IsComp)(BOOL*);
    const auto realFn = reinterpret_cast<IsComp>(GetProcAddress(real, "DwmIsCompositionEnabled"));
    int ord = 0;
    for (int o = 100; o < 400 && !ord; ++o)
        if (GetProcAddress(real, MAKEINTRESOURCEA(o)) == reinterpret_cast<FARPROC>(realFn)) ord = o;
    const auto byName = reinterpret_cast<IsComp>(GetProcAddress(ours, "DwmIsCompositionEnabled"));
    const auto byOrd = reinterpret_cast<IsComp>(GetProcAddress(ours, MAKEINTRESOURCEA(ord)));
    BOOL a = 7, b = 8, c = 9;
    const HRESULT ra = realFn ? realFn(&a) : E_FAIL, rb = byName ? byName(&b) : E_FAIL, rc = byOrd ? byOrd(&c) : E_FAIL;
    CHECK(ord && ra == rb && ra == rc && a == b && a == c, "DwmIsCompositionEnabled by name / ordinal %d", ord);
    CHECK(!GetProcAddress(ours, MAKEINTRESOURCEA(99)) && GetProcAddress(ours, MAKEINTRESOURCEA(399)),
          "dwmapi.dll's ordinals are not 100 to 399");
}

int wmain(int argc, wchar_t** argv) {
    if (argc == 2 && !wcscmp(argv[1], L"--child")) return strcmp(g_opt[1], kOptEp) ? 3 : 0;
    PackTest(argc > 1 ? argv[1] : nullptr);
    PatchTest();
    ChoiceTest();
    ForwardTest();
    SuspendedTest();
    printf(g_fail ? "lotest: %d FAILED\n" : "lotest: pack choice OK\n", g_fail);
    return g_fail ? 1 : 0;
}
