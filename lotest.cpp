// lotest.cpp: Reticuloader's pack choice (packs.h): levels, masks and start options, the guard's rules, the search
// for the start option list (a made-up exe, and the real Sims.exe if given), and the change of the list in a process
// started suspended. Never opens a window and never starts the game.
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
    CHECK(UsedText(1, false) == L"The game has run with packs up to Livin' Large: these stay on." &&
              UsedText(5, true) ==
                  L"The game has run with packs up to Unleashed and the Deluxe content: these stay on.",
          "UsedText");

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
// points at "ep_t": the parent started it suspended and let AllowEpOption change it first, as Reticuloader does.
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

int wmain(int argc, wchar_t** argv) {
    if (argc == 2 && !wcscmp(argv[1], L"--child")) return strcmp(g_opt[1], kOptEp) ? 3 : 0;
    PackTest(argc > 1 ? argv[1] : nullptr);
    SuspendedTest();
    printf(g_fail ? "lotest: %d FAILED\n" : "lotest: pack choice OK\n", g_fail);
    return g_fail ? 1 : 0;
}
