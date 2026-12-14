// Reticuloader (dwmapi.dll): chooses the expansion packs The Sims Legacy Collection starts with. Placed next to
// Sims.exe, it is loaded as the game's dwmapi.dll, passes every dwmapi function on to the system's, and reads the choice
// from reticuloader.ini next to Sims.exe:
//   [choice] up_to = base | ll | hp | hd | vc | ul | ss | all   (missing or empty: all packs, nothing is changed)
//            deluxe = 1 | 0                                     (the Deluxe content, from hd up; 1 if missing)
// Never fewer packs than the game has run with (packs.h, UsedPacks): the choice is raised to those, with a log line.
//
// With fewer packs than all, before the game's own code runs (at DllMain):
// - the start option list's entry "crashtest" is pointed at "ep" (packs.h, AllowEpOption);
// - GetCommandLineA/W in Sims.exe's import table return the game's command line with -ep:<codes> added: the game's C
//   runtime reads the command line once, when it starts, after every DLL is loaded;
// - at the game's first EnumDisplayDevicesA or EnumDisplaySettingsA (its code is decrypted by then), the option is
//   checked to have arrived and the base-game patches are applied (packs.h, PatchGame).
// Any step that fails ends the game before it reads its options or opens the neighbourhood, with the reason in a
// message box and in reticuloader.log next to Sims.exe: a game started with every pack by mistake would lock all of
// them for good. Loaded by another exe (lotest), it only passes dwmapi's functions on.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <stdarg.h>
#include "packs.h"
#include "dwmapi_names.h"
#pragma comment(lib, "user32.lib")

// ---- Passing dwmapi on: every name (dwmapi_names.h) and the ordinals 100 to 399 (dwmapi.def) ----
// Once loaded, this file is the dwmapi.dll of every module in the game (Windows' own DLLs too, some importing by
// ordinal), so each export goes to the same name or ordinal of the system dwmapi.dll, loaded by its full path (a
// separate module) at the first call. A function the system DLL lacks fails only when called.
static HMODULE RealDwm() {
    static HMODULE real;
    if (!real) {
        wchar_t path[MAX_PATH];
        const UINT n = GetSystemDirectoryW(path, MAX_PATH);  // System32; WOW64 redirects it to SysWOW64
        if (n && n < MAX_PATH - 16) {
            wcscpy_s(path + n, MAX_PATH - n, L"\\dwmapi.dll");
            real = LoadLibraryW(path);
        }
    }
    return real;
}

#define DWM_NAME_STRING(i, name) #name,
static const char* const kDwmNames[] = {DWM_NAMES(DWM_NAME_STRING)};
static const int kDwmNameCount = sizeof kDwmNames / sizeof kDwmNames[0];
static const int kOrdFirst = 100, kOrdCount = 300;
static FARPROC g_byName[kDwmNameCount], g_byOrd[kOrdCount];

// called by the stubs below: the system function (cdecl: preserves ebx, esi, edi, ebp)
extern "C" FARPROC __cdecl ResolveName(int i) {
    if (!g_byName[i]) g_byName[i] = RealDwm() ? GetProcAddress(RealDwm(), kDwmNames[i]) : nullptr;
    if (!g_byName[i]) FatalAppExitA(0, "Reticuloader (dwmapi.dll): a function of the system dwmapi.dll is missing");
    return g_byName[i];
}
extern "C" FARPROC __cdecl ResolveOrd(int ord) {
    FARPROC& f = g_byOrd[ord - kOrdFirst];
    if (!f) f = RealDwm() ? GetProcAddress(RealDwm(), MAKEINTRESOURCEA(ord)) : nullptr;
    if (!f) FatalAppExitA(0, "Reticuloader (dwmapi.dll): a function of the system dwmapi.dll is missing");
    return f;
}

// each export jumps to the system function with the caller's stack untouched
#define DWM_NAME_STUB(i, name)                       \
    extern "C" __declspec(naked) void Name_##name() { \
        __asm push i                                 \
        __asm call ResolveName                       \
        __asm add esp, 4                             \
        __asm jmp eax                                \
    }
DWM_NAMES(DWM_NAME_STUB)
#define ORD_STUB(o)                              \
    extern "C" __declspec(naked) void Ord##o() { \
        __asm push o                             \
        __asm call ResolveOrd                    \
        __asm add esp, 4                         \
        __asm jmp eax                            \
    }
#define ORD_STUBS10(t)                                                         \
    ORD_STUB(t##0) ORD_STUB(t##1) ORD_STUB(t##2) ORD_STUB(t##3) ORD_STUB(t##4) \
    ORD_STUB(t##5) ORD_STUB(t##6) ORD_STUB(t##7) ORD_STUB(t##8) ORD_STUB(t##9)
ORD_STUBS10(10) ORD_STUBS10(11) ORD_STUBS10(12) ORD_STUBS10(13) ORD_STUBS10(14) ORD_STUBS10(15) ORD_STUBS10(16)
ORD_STUBS10(17) ORD_STUBS10(18) ORD_STUBS10(19) ORD_STUBS10(20) ORD_STUBS10(21) ORD_STUBS10(22) ORD_STUBS10(23)
ORD_STUBS10(24) ORD_STUBS10(25) ORD_STUBS10(26) ORD_STUBS10(27) ORD_STUBS10(28) ORD_STUBS10(29) ORD_STUBS10(30)
ORD_STUBS10(31) ORD_STUBS10(32) ORD_STUBS10(33) ORD_STUBS10(34) ORD_STUBS10(35) ORD_STUBS10(36) ORD_STUBS10(37)
ORD_STUBS10(38) ORD_STUBS10(39)

// ---- The pack choice ----
static std::wstring g_dir, g_ini, g_log;  // the game's folder, reticuloader.ini, reticuloader.log
static unsigned g_mask = 0xFF;            // the mask the game starts with
static const char* g_lineA;               // the command lines with -ep (never freed: the game keeps them)
static const wchar_t* g_lineW;
static const wchar_t* g_fail;  // set at DllMain: the game must not run (the reason), stopped at its command line
static volatile LONG g_served = 0, g_late = 0, g_stopping = 0;
static decltype(&GetCommandLineA) g_nextA;
static decltype(&GetCommandLineW) g_nextW;
typedef BOOL(WINAPI* EnumDevFn)(LPCSTR, DWORD, DISPLAY_DEVICEA*, DWORD);
typedef BOOL(WINAPI* EnumSetFn)(LPCSTR, DWORD, DEVMODEA*);
static EnumDevFn g_nextDev;
static EnumSetFn g_nextSet;

static void Log(const wchar_t* fmt, ...) {
    FILE* f = nullptr;
    if (g_log.empty() || _wfopen_s(&f, g_log.c_str(), L"a, ccs=UTF-8") || !f) return;
    va_list ap;
    va_start(ap, fmt);
    vfwprintf(f, fmt, ap);
    va_end(ap);
    fputwc(L'\n', f);
    fclose(f);
}

// The game must not run: the reason in the log and a message box, then the process ends. Not at DllMain (the loader
// lock): there the reason waits in g_fail for the command-line hooks.
static void Stop(const std::wstring& why) {
    if (!InterlockedExchange(&g_stopping, 1)) {
        Log(L"NOT started: %ls", why.c_str());
        MessageBoxW(nullptr, (L"The game was not started: " + why).c_str(), L"Reticuloader", MB_ICONERROR | MB_TOPMOST);
    }
    TerminateProcess(GetCurrentProcess(), 1);
}

// the slot of an import of Sims.exe (by name, or by the address it holds), or nullptr
static DWORD* ImportSlot(const char* dll, const char* name) {
    BYTE* base = reinterpret_cast<BYTE*>(GetModuleHandleW(nullptr));
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS32*>(base + reinterpret_cast<IMAGE_DOS_HEADER*>(base)->e_lfanew);
    const IMAGE_DATA_DIRECTORY& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!dir.VirtualAddress) return nullptr;
    HMODULE mod = GetModuleHandleA(dll);
    const FARPROC real = mod ? GetProcAddress(mod, name) : nullptr;
    for (auto* d = reinterpret_cast<const IMAGE_IMPORT_DESCRIPTOR*>(base + dir.VirtualAddress); d->Name; ++d) {
        if (_stricmp(reinterpret_cast<const char*>(base + d->Name), dll)) continue;
        auto* slot = reinterpret_cast<DWORD*>(base + d->FirstThunk);
        const auto* names = d->OriginalFirstThunk ? reinterpret_cast<const DWORD*>(base + d->OriginalFirstThunk) : nullptr;
        for (size_t i = 0; slot[i]; ++i) {
            const bool byName = names && names[i] && !(names[i] & IMAGE_ORDINAL_FLAG32) &&
                                !strcmp(reinterpret_cast<const IMAGE_IMPORT_BY_NAME*>(base + names[i])->Name, name);
            if (byName || (real && slot[i] == (DWORD)(UINT_PTR)real)) return &slot[i];
        }
    }
    return nullptr;
}

// the slot pointed at hook, its old value in *next (another mod's hook in the same slot keeps working). False if there
// is no such import or it cannot be written.
template <class Fn>
static bool Hook(const char* dll, const char* name, void* hook, Fn* next) {
    DWORD* slot = ImportSlot(dll, name);
    DWORD old = 0;
    if (!slot || !VirtualProtect(slot, 4, PAGE_READWRITE, &old)) return false;
    *next = reinterpret_cast<Fn>((UINT_PTR)*slot);
    *slot = (DWORD)(UINT_PTR)hook;
    VirtualProtect(slot, 4, old, &old);
    return true;
}

// The game's C runtime reads the command line here, once, before the game reads any option.
static LPSTR WINAPI HookGetCommandLineA() {
    if (g_fail) Stop(g_fail);
    InterlockedExchange(&g_served, 1);
    return const_cast<LPSTR>(g_lineA);
}
static LPWSTR WINAPI HookGetCommandLineW() {
    if (g_fail) Stop(g_fail);
    InterlockedExchange(&g_served, 1);
    return const_cast<LPWSTR>(g_lineW);
}

// Calls fn (no arguments) so that it returns through ret, a 0xC3 byte in Sims.exe's code, then back here: to fn the
// call comes from the game's own code.
extern "C" __declspec(naked) DWORD __stdcall CallFromGame(FARPROC fn, const BYTE* ret) {
    __asm {
        mov eax, [esp + 4]
        mov edx, [esp + 8]
        call setup  // pushes the address of the next instruction, where the game's ret returns to
        ret 8
    setup:
        push edx  // fn returns to the game's ret
        jmp eax
    }
}

// SimsModLoader (a winmm.dll that loads the mods in mods\) checks a hash of the game's code at the game's first winmm
// call and refuses every mod if the code is patched by then. So before patching, the game "calls" winmm's timeGetTime
// once through its own import table, returning through its own code. Harmless without the loader, or once it has
// checked. (Reticulayer's proxy does the same before its own patches.)
static void LetModLoaderCheck() {
    DWORD* slot = ImportSlot("winmm.dll", "timeGetTime");
    BYTE* base = reinterpret_cast<BYTE*>(GetModuleHandleW(nullptr));
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS32*>(base + reinterpret_cast<IMAGE_DOS_HEADER*>(base)->e_lfanew);
    const IMAGE_SECTION_HEADER* sec = IMAGE_FIRST_SECTION(nt);
    const BYTE* ret = nullptr;
    for (WORD i = 0; i < nt->FileHeader.NumberOfSections && !ret; ++i)
        if (!strncmp(reinterpret_cast<const char*>(sec[i].Name), ".text", 8))
            ret = static_cast<const BYTE*>(memchr(base + sec[i].VirtualAddress, 0xC3, sec[i].Misc.VirtualSize));
    if (slot && ret) CallFromGame(reinterpret_cast<FARPROC>((UINT_PTR)*slot), ret);
}

// At the game's first display call (its code is decrypted, and it has read its options): the option must have arrived,
// then the code patches.
static void Late() {
    if (InterlockedExchange(&g_late, 1)) return;
    if (!g_served) Stop(L"the game did not read its command line through Reticuloader, so -ep did not reach it.");
    bool any = false;
    for (const CodePatch& c : kPatches) any |= PatchNeeded(c, g_mask);
    if (!any) return;
    LetModLoaderCheck();
    if (const wchar_t* why = PatchGame(GetCurrentProcess(), g_mask, 0))
        Stop(std::wstring(L"the game could not be patched for fewer packs: ") + why + L".");
    Log(L"code patched for the packs left out");
}
static BOOL WINAPI HookEnumDisplayDevicesA(LPCSTR dev, DWORD i, DISPLAY_DEVICEA* dd, DWORD flags) {
    Late();
    return g_nextDev(dev, i, dd, flags);
}
static BOOL WINAPI HookEnumDisplaySettingsA(LPCSTR dev, DWORD mode, DEVMODEA* dm) {
    Late();
    return g_nextSet(dev, mode, dm);
}

// At DllMain: the choice, and everything set up for it. nullptr, or why the game must not run.
static const wchar_t* Setup() {
    wchar_t buf[64] = {};
    GetPrivateProfileStringW(L"choice", L"up_to", L"", buf, 64, g_ini.c_str());
    int level = ChoiceLevel(buf, (int)GetPrivateProfileIntW(L"choice", L"level", kNoChoice, g_ini.c_str()));
    if (GetFileAttributesW(g_ini.c_str()) == INVALID_FILE_ATTRIBUTES)
        return L"reticuloader.ini is missing: put it next to Sims.exe (up_to = all for every pack).";
    if (level == kNoChoice)  // never every pack by accident: a lost or emptied choice is not a choice
        return L"[choice] up_to= in reticuloader.ini is missing or empty: set base, ll, hp, hd, vc, ul, ss or all.";
    if (level == kBadChoice)
        return L"[choice] up_to= in reticuloader.ini is not one of base, ll, hp, hd, vc, ul, ss, all (or the level= "
               L"the launcher saved is not 0 to 7).";
    if (!buf[wcsspn(buf, L" \t")]) Log(L"[choice] level=%d (saved by the launcher): %ls", level, kLevelNames[level]);
    const bool deluxe = GetPrivateProfileIntW(L"choice", L"deluxe", 1, g_ini.c_str()) != 0;
    const unsigned used = UsedPacks(ReadPackUse(g_dir, g_ini));
    const int chosen = level;
    g_mask = ChosenMask(&level, deluxe, used);
    if (level != chosen)
        Log(L"up_to=%ls raised to %ls: the game has run with those packs (mask %u), they stay on", kLevelNames[chosen],
            kLevelNames[level], used);
    if (g_mask == 0xFF) {
        Log(L"all packs and the Deluxe content: nothing changed");
        return nullptr;
    }
    const std::wstring option = PackOption(g_mask);
    Log(L"%ls%ls: starting with %ls (mask %u)", LevelText(level).c_str(),
        g_mask & kDeluxeBit ? L" and the Deluxe content" : L"", option.c_str(), g_mask);
    if (HasEpOption(GetCommandLineW()))
        return L"the command line already has an -ep option (Steam launch options?): remove it, or remove "
               L"[choice] up_to= from reticuloader.ini.";
    wchar_t exe[MAX_PATH * 2];
    const DWORD n = GetModuleFileNameW(nullptr, exe, MAX_PATH * 2);
    OptionSlot slot;
    if (const wchar_t* why = FindOptionSlot(ReadWhole(std::wstring(exe, n)), &slot)) return why;
    if (const wchar_t* why = AllowEpOption(GetCurrentProcess(), slot)) return why;
    g_lineW = _wcsdup((std::wstring(GetCommandLineW()) + L" " + option).c_str());
    std::string optionA;  // the codes are ASCII
    for (wchar_t c : option) optionA += (char)c;
    g_lineA = _strdup((std::string(GetCommandLineA()) + " " + optionA).c_str());
    if (!g_lineW || !g_lineA) return L"out of memory.";
    // the display hook checks that the option arrived (every mask below all packs) and patches the code
    const bool dev = Hook("user32.dll", "EnumDisplayDevicesA", (void*)&HookEnumDisplayDevicesA, &g_nextDev);
    const bool set = Hook("user32.dll", "EnumDisplaySettingsA", (void*)&HookEnumDisplaySettingsA, &g_nextSet);
    if (!dev && !set)
        return L"Sims.exe has no EnumDisplayDevicesA or EnumDisplaySettingsA import to wait for (another game version?).";
    const UINT record = GetPrivateProfileIntW(L"packs", L"used", 0, g_ini.c_str());
    if (!WritePrivateProfileStringW(L"packs", L"used", std::to_wstring((record | g_mask) & 0xFF).c_str(), g_ini.c_str()))
        return L"reticuloader.ini could not be written (its record of the packs used).";
    return nullptr;
}

BOOL WINAPI DllMain(HINSTANCE h, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(h);
        wchar_t exe[MAX_PATH * 2];
        const DWORD n = GetModuleFileNameW(nullptr, exe, MAX_PATH * 2);
        const std::wstring path(exe, n);
        if (path.size() < 9 || _wcsicmp(path.c_str() + path.size() - 9, L"\\Sims.exe")) return TRUE;  // not the game
        g_dir = path.substr(0, path.size() - 9);
        g_ini = g_dir + L"\\reticuloader.ini";
        g_log = g_dir + L"\\reticuloader.log";
        DeleteFileW(g_log.c_str());
        g_fail = Setup();
        if (!g_fail && g_mask == 0xFF) return TRUE;
        // the command-line hooks carry the option, or (g_fail) stop the game outside the loader lock
        if (!Hook("kernel32.dll", "GetCommandLineA", (void*)&HookGetCommandLineA, &g_nextA) ||
            !Hook("kernel32.dll", "GetCommandLineW", (void*)&HookGetCommandLineW, &g_nextW)) {
            Log(L"NOT started: Sims.exe's GetCommandLineA/W imports could not be hooked%ls%ls", g_fail ? L"; and: " : L"",
                g_fail ? g_fail : L"");
            TerminateProcess(GetCurrentProcess(), 1);
        }
    }
    if (reason == DLL_PROCESS_DETACH && g_mask != 0xFF && g_served && !g_log.empty()) {
        // the game writes the packs it ran with at every start: the confirmation that -ep took effect
        const int ran = RegistryPacks();
        if (ran == (int)g_mask) Log(L"the game ran with mask %d, as chosen", ran);
        else Log(L"WARNING: the game wrote mask %d, not the %u chosen", ran, g_mask);
    }
    return TRUE;
}
