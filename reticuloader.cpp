// Reticuloader (reticuloader.exe): a launcher for The Sims Legacy Collection that chooses the expansion packs the game
// starts with.
//
// The window offers the packs as a cut-off (packs.h), never below a pack the game has already run with, and the Deluxe
// content as a checkbox (from Hot Date up, locked on once the game has run with it), shows whether
// the Reticulayer mod is available (its files next to Sims.exe: msvfw32.dll or version.dll, and reticulayer.dll; a
// separate project, which Reticuloader neither needs nor changes), and starts the game: without Unleashed or Makin'
// Magic with a few patches to its code in memory (PatchGame in packs.h), or it crashes in the neighbourhood.
//
// The game: the Sims.exe named on the command line (Steam launch options `"<game>\reticuloader.exe" %command%`, which
// then runs exactly that command line), else the Sims.exe in this exe's own folder. Nothing else is searched. It waits
// for the game to exit, so that Steam sees the game running as long as it runs; its exit code is the game's.
// `reticuloader.exe --start [...]` starts the game with the last choice without showing the window.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>
#include <algorithm>
#include "packs.h"

#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='x86' publicKeyToken='6595b64144ccf1df' language='*'\"")

enum { kIdStart = 11, kIdStatus = 12, kIdPacks = 13, kIdLayer = 14, kIdDeluxe = 15 };  // not IDOK / IDCANCEL

static std::wstring g_exe, g_cmd, g_dir;  // the game, its command line, its folder
static std::wstring g_record;             // reticuloader.ini: the choice, the packs started with
static HWND g_status, g_packs, g_layer, g_deluxe;
static bool g_layerOk;  // Reticulayer: msvfw32.dll or version.dll, and reticulayer.dll, next to Sims.exe
static bool g_deluxeWant = true;  // the checkbox as the user set it (it is off and disabled below Hot Date)
static HANDLE g_game = nullptr;   // the started game, waited for after the window closes
static unsigned g_mask = 0xFF;    // the pack mask it was started with
static int g_before = -1;         // SIMS_GAME_EDITION before the start

static bool Exists(const std::wstring& p) { return GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES; }

static bool EndsWithSims(const std::wstring& p) {
    return p.size() >= 9 && !_wcsicmp(p.c_str() + p.size() - 9, L"\\Sims.exe");
}

// the command line after its first argument and the blanks behind it
static const wchar_t* SkipArg(const wchar_t* c) {
    if (*c == L'"') {
        ++c;
        while (*c && *c != L'"') ++c;
        if (*c) ++c;
    } else {
        while (*c && *c != L' ' && *c != L'\t') ++c;
    }
    while (*c == L' ' || *c == L'\t') ++c;
    return c;
}

// --start, Reticuloader's own option, comes first: start the game with the last choice, without the window
static bool g_direct;

// the game, from the command line or next to this exe; false if there is none. The rest of the command line (after
// this exe's name and --start, as Steam's %command% passed it) goes to the game.
static bool FindGame() {
    int argc = 0;
    wchar_t** argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    g_direct = argv && argc >= 2 && !_wcsicmp(argv[1], L"--start");
    const int first = g_direct ? 2 : 1;
    const wchar_t* c = SkipArg(GetCommandLineW());
    const std::wstring tail = g_direct ? SkipArg(c) : c;
    if (argv && argc > first && EndsWithSims(argv[first]) && Exists(argv[first])) {
        wchar_t full[MAX_PATH * 2];
        const DWORD n = GetFullPathNameW(argv[first], MAX_PATH * 2, full, nullptr);
        g_exe = n && n < MAX_PATH * 2 ? full : argv[first];
        g_cmd = tail;  // exactly what Steam gave
    } else {
        wchar_t self[MAX_PATH * 2];
        const DWORD n = GetModuleFileNameW(nullptr, self, MAX_PATH * 2);
        std::wstring dir(self, n);
        dir.resize(dir.find_last_of(L"\\/"));
        g_exe = dir + L"\\Sims.exe";
        g_cmd = L"\"" + g_exe + L"\"" + (tail.empty() ? L"" : L" " + tail);
    }
    if (argv) LocalFree(argv);
    g_dir = g_exe.substr(0, g_exe.find_last_of(L"\\/"));
    g_record = g_dir + L"\\reticuloader.ini";
    return Exists(g_exe);
}

// the packs (and the Deluxe content) the game has run with: they stay on
static unsigned Used() { return UsedPacks(ReadPackUse(g_dir, g_record)); }

// Reticulayer available or not (in green or red, WM_CTLCOLORSTATIC), and the packs that can no longer be left out
static void Status() {
    g_layerOk = (Exists(g_dir + L"\\msvfw32.dll") || Exists(g_dir + L"\\version.dll")) &&
                Exists(g_dir + L"\\reticulayer.dll");
    SetWindowTextW(g_layer, g_layerOk ? L"Reticulayer is available" : L"Reticulayer is not available");
    const unsigned used = Used();
    const int min = PackLevelFor(used);
    SetWindowTextW(g_status, min >= kAllLevel ? L"The game has run with every pack: none can be left out any more."
                             : min > 0        ? UsedText(min, used & kDeluxeBit).c_str()
                                              : L"");
}

// the last choice in reticuloader.ini, [choice] level= (-1 if there is none yet) and deluxe= (on if not saved). Not
// [packs] level=: earlier builds saved levels with Deluxe as level 5 there, which would now mean one pack more.
static int SavedLevel() { return (int)GetPrivateProfileIntW(L"choice", L"level", -1, g_record.c_str()); }
static bool SavedDeluxe() { return GetPrivateProfileIntW(L"choice", L"deluxe", 1, g_record.c_str()) != 0; }

// the level in the list
static int ChosenLevel() {
    const LRESULT i = SendMessageW(g_packs, CB_GETCURSEL, 0, 0);
    return i == CB_ERR ? kAllLevel : (int)SendMessageW(g_packs, CB_GETITEMDATA, i, 0);
}

// the checkbox for the level in the list: off and disabled below Hot Date, on and disabled once the game has run with
// the Deluxe content, else as the user set it
static void SyncDeluxe() {
    const bool allowed = ChosenLevel() >= kDeluxeFrom, locked = (Used() & kDeluxeBit) != 0;
    EnableWindow(g_deluxe, allowed && !locked);
    SendMessageW(g_deluxe, BM_SETCHECK, allowed && (locked || g_deluxeWant) ? BST_CHECKED : BST_UNCHECKED, 0);
}

// With fewer packs than all the game must get -ep, or it runs once with every pack, which cannot be undone: so it
// starts suspended, and is ended unstarted if the option cannot be let through. The level is raised to what the game
// has run with again, and the Deluxe content kept on once used (the game may have run since the window opened or the
// choice was saved). w: the window, nullptr with --start. False if the game was not started (the reason shown).
static bool Start(HWND w, int level, bool deluxe) {
    const unsigned used = Used();
    level = std::max(std::min(level, (int)kAllLevel), PackLevelFor(used));
    auto Fail = [w](const std::wstring& why) {
        MessageBoxW(w, (L"The game was not started: " + why).c_str(), L"Reticuloader", MB_ICONERROR);
        return false;
    };
    if (!WritePrivateProfileStringW(L"choice", L"level", std::to_wstring(level).c_str(), g_record.c_str()) ||
        !WritePrivateProfileStringW(L"choice", L"deluxe", deluxe ? L"1" : L"0", g_record.c_str()))
        return Fail(L"could not write " + g_record);
    const unsigned mask = PackMask(level, deluxe || (used & kDeluxeBit));
    const bool fewer = mask != 0xFF;
    OptionSlot slot;
    if (fewer) {
        if (!SteamRunning()) return Fail(L"to leave out packs or the Deluxe content, start Steam first.");
        if (HasEpOption(g_cmd))
            return Fail(L"the command line already has an -ep option (Steam launch options?): remove it, "
                        L"or choose all packs with the Deluxe content.");
        if (const wchar_t* why = FindOptionSlot(ReadWhole(g_exe), &slot)) return Fail(why);
    }
    const std::wstring line = fewer ? g_cmd + L" " + PackOption(mask) : g_cmd;
    std::vector<wchar_t> cmd(line.begin(), line.end());
    cmd.push_back(0);
    STARTUPINFOW si = {sizeof si};
    PROCESS_INFORMATION pi = {};
    if (!CreateProcessW(g_exe.c_str(), cmd.data(), nullptr, nullptr, FALSE, fewer ? CREATE_SUSPENDED : 0, nullptr,
                        g_dir.c_str(), &si, &pi)) {
        wchar_t m[64];
        swprintf_s(m, L" could not be started (error %lu)", GetLastError());
        return Fail(g_exe + m);
    }
    auto end = [&](const std::wstring& why) {  // the game never ran
        TerminateProcess(pi.hProcess, 1);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        return Fail(why);
    };
    if (const wchar_t* why = fewer ? AllowEpOption(pi.hProcess, slot) : nullptr) return end(why);
    const UINT record = GetPrivateProfileIntW(L"packs", L"used", 0, g_record.c_str());
    WritePrivateProfileStringW(L"packs", L"used", std::to_wstring((record | mask) & 0xFF).c_str(), g_record.c_str());
    g_before = RegistryPacks();
    if (fewer && ResumeThread(pi.hThread) == (DWORD)-1) return end(L"the game could not be resumed.");
    CloseHandle(pi.hThread);
    g_mask = mask;
    g_game = pi.hProcess;
    if (w) DestroyWindow(w);
    return true;
}

static HFONT g_font, g_bold;

static HWND Child(HWND parent, const wchar_t* cls, const wchar_t* text, DWORD style, int x, int y, int w, int h,
                  int id) {
    HWND c = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style, x, y, w, h, parent, (HMENU)(INT_PTR)id,
                             GetModuleHandleW(nullptr), nullptr);
    SendMessageW(c, WM_SETFONT, (WPARAM)g_font, FALSE);
    return c;
}

// The pack list, the Deluxe checkbox, the status lines and the button. Returns the client size needed.
static SIZE Layout(HWND w) {
    HDC dc = GetDC(w);
    const int dpi = GetDeviceCaps(dc, LOGPIXELSY);
    ReleaseDC(w, dc);
    auto S = [dpi](int v) { return MulDiv(v, dpi, 96); };
    NONCLIENTMETRICSW ncm = {sizeof ncm};
    SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof ncm, &ncm, 0);
    g_font = CreateFontIndirectW(&ncm.lfMessageFont);
    ncm.lfMessageFont.lfWeight = FW_BOLD;
    g_bold = CreateFontIndirectW(&ncm.lfMessageFont);

    const int margin = S(12), width = S(640), btnW = S(170), btnH = S(28);
    int y = margin;
    HWND h = Child(w, L"STATIC", L"Expansion packs", 0, margin, y + S(4), S(120), S(20), -1);
    SendMessageW(h, WM_SETFONT, (WPARAM)g_bold, FALSE);
    g_packs = Child(w, L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, margin + S(130), y,
                    width - 2 * margin - S(130), S(300), kIdPacks);
    y += S(34);
    g_deluxe = Child(w, L"BUTTON", L"Deluxe content (objects, clothes, floors and walls of the Deluxe Edition)",
                     BS_AUTOCHECKBOX | WS_TABSTOP, margin + S(130), y, width - 2 * margin - S(130), S(22), kIdDeluxe);
    y += S(34);
    g_status = Child(w, L"STATIC", L"", SS_LEFT | SS_NOPREFIX, margin, y, width - 2 * margin, S(20), kIdStatus);
    y += S(32);
    g_layer = Child(w, L"STATIC", L"", SS_LEFT | SS_NOPREFIX, margin, y + S(5), width - 3 * margin - btnW, S(20),
                    kIdLayer);
    SendMessageW(g_layer, WM_SETFONT, (WPARAM)g_bold, FALSE);
    Child(w, L"BUTTON", L"Start game", BS_DEFPUSHBUTTON | WS_TABSTOP, width - margin - btnW, y, btnW, btnH, kIdStart);
    return SIZE{width, y + btnH + margin};
}

static LRESULT CALLBACK WndProc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_CREATE: {
            const SIZE s = Layout(w);
            RECT r = {0, 0, s.cx, s.cy};
            const DWORD style = (DWORD)GetWindowLongW(w, GWL_STYLE);
            AdjustWindowRect(&r, style, FALSE);
            SetWindowPos(w, nullptr, 0, 0, r.right - r.left, r.bottom - r.top, SWP_NOMOVE | SWP_NOZORDER);
            // only the levels allowed: packs the game has run with cannot be left out
            const int min = PackLevelFor(Used());
            const int saved = SavedLevel();
            const int want = saved < 0 ? kAllLevel : std::max(min, std::min(saved, (int)kAllLevel));
            for (int level = min; level <= kAllLevel; ++level) {
                const LRESULT i = SendMessageW(g_packs, CB_ADDSTRING, 0, (LPARAM)LevelText(level).c_str());
                SendMessageW(g_packs, CB_SETITEMDATA, i, level);
                if (level == want) SendMessageW(g_packs, CB_SETCURSEL, i, 0);
            }
            g_deluxeWant = SavedDeluxe();
            SyncDeluxe();
            Status();
            return 0;
        }
        case WM_CTLCOLORSTATIC:
            if ((HWND)lp != g_layer) break;
            SetTextColor((HDC)wp, g_layerOk ? RGB(0, 128, 0) : RGB(200, 0, 0));
            SetBkMode((HDC)wp, TRANSPARENT);
            return (LRESULT)GetSysColorBrush(COLOR_BTNFACE);
        case WM_COMMAND:
            if (LOWORD(wp) == kIdStart) Start(w, ChosenLevel(), g_deluxeWant);
            if (LOWORD(wp) == kIdPacks && HIWORD(wp) == CBN_SELCHANGE) SyncDeluxe();
            if (LOWORD(wp) == kIdDeluxe && HIWORD(wp) == BN_CLICKED)
                g_deluxeWant = SendMessageW(g_deluxe, BM_GETCHECK, 0, 0) == BST_CHECKED;
            if (LOWORD(wp) == IDCANCEL) DestroyWindow(w);  // Esc
            return 0;
        case WM_CLOSE:
            DestroyWindow(w);
            return 0;
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(w, msg, wp, lp);
}

// the window, until it is closed or has started the game (g_game)
static void RunWindow(HINSTANCE inst, int show) {
    WNDCLASSW wc = {};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursorW(nullptr, (LPCWSTR)IDC_ARROW);
    wc.hIcon = LoadIconW(nullptr, (LPCWSTR)IDI_APPLICATION);
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    wc.lpszClassName = L"Reticuloader";
    RegisterClassW(&wc);
    HWND w = CreateWindowExW(0, wc.lpszClassName, L"Reticuloader",
                             WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, CW_USEDEFAULT,
                             CW_USEDEFAULT, 100, 100, nullptr, nullptr, inst, nullptr);
    if (!w) return;
    ShowWindow(w, show);
    MSG m;
    while (GetMessageW(&m, nullptr, 0, 0) > 0) {
        if (IsDialogMessageW(w, &m)) continue;
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, LPWSTR, int show) {
    SetProcessDPIAware();
    InitCommonControls();
    if (!FindGame()) {
        MessageBoxW(nullptr,
                    (L"Sims.exe was not found at\n" + g_exe +
                     L"\n\nPut reticuloader.exe next to Sims.exe, or start it from Steam with the launch options\n"
                     L"\"<game folder>\\reticuloader.exe\" %command%")
                        .c_str(),
                    L"Reticuloader", MB_ICONERROR);
        return 1;
    }
    // --start: the last choice without the window. The window instead if there is no choice yet (the first start
    // decides which packs are locked for good) or the game could not be started.
    if (!g_direct || SavedLevel() < 0 || !Start(nullptr, SavedLevel(), SavedDeluxe())) RunWindow(inst, show);
    if (!g_game) return 0;
    // without Unleashed or Makin' Magic: the game's code patched once Steam's DRM has decrypted it
    if (const wchar_t* why = PatchGame(g_game, g_mask, 60000))
        MessageBoxW(nullptr,
                    (std::wstring(L"The game could not be patched for fewer packs: ") + why +
                     L".\n\nIt will most likely crash when the neighbourhood opens.")
                        .c_str(),
                    L"Reticuloader", MB_ICONWARNING);
    WaitForSingleObject(g_game, INFINITE);
    DWORD code = 0;
    GetExitCodeProcess(g_game, &code);
    CloseHandle(g_game);
    // the game writes the packs it ran with at every start: the only confirmation that -ep took effect (unchanged and
    // not the chosen mask: the game did not get as far as writing it, or ran elsewhere, so nothing is known)
    const int ran = RegistryPacks();
    if (g_mask != 0xFF && (unsigned)ran != g_mask) {
        wchar_t m[240];
        if (ran == g_before)
            swprintf_s(m, L"The pack choice could not be confirmed: the game did not write the packs it ran with "
                          L"(SIMS_GAME_EDITION is still %d).", ran);
        else
            swprintf_s(m, L"The game ran with the pack mask %d, not %u as chosen: the pack choice did not take effect.",
                       ran, g_mask);
        MessageBoxW(nullptr, m, L"Reticuloader", MB_ICONWARNING);
    }
    return (int)code;
}
