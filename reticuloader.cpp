// Reticuloader (reticuloader.exe): a launcher for The Sims Legacy Collection.
//
// The window shows whether the Reticulayer mod is available (its files next to Sims.exe: msvfw32.dll or version.dll,
// and reticulayer.dll; a separate project, which Reticuloader neither needs nor changes), and starts the game.
//
// The game: the Sims.exe named on the command line (Steam launch options `"<game>\reticuloader.exe" %command%`, which
// then runs exactly that command line), else the Sims.exe in this exe's own folder. Nothing else is searched. It waits
// for the game to exit, so that Steam sees the game running as long as it runs; its exit code is the game's.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>
#include <stdio.h>
#include <string>
#include <vector>

#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='x86' publicKeyToken='6595b64144ccf1df' language='*'\"")

enum { kIdStart = 11, kIdLayer = 14 };  // not IDOK / IDCANCEL (Enter, Esc)

static std::wstring g_exe, g_cmd, g_dir;  // the game, its command line, its folder
static HWND g_layer;
static bool g_layerOk;  // Reticulayer: msvfw32.dll or version.dll, and reticulayer.dll, next to Sims.exe
static HANDLE g_game = nullptr;  // the started game, waited for after the window closes

static bool Exists(const std::wstring& p) { return GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES; }

static bool EndsWithSims(const std::wstring& p) {
    return p.size() >= 9 && !_wcsicmp(p.c_str() + p.size() - 9, L"\\Sims.exe");
}

// this exe's command line without its own name (as Steam's %command% passed it)
static std::wstring CommandTail() {
    const wchar_t* c = GetCommandLineW();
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

// the game, from the command line or next to this exe; false if there is none
static bool FindGame() {
    int argc = 0;
    wchar_t** argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    const std::wstring tail = CommandTail();
    if (argv && argc >= 2 && EndsWithSims(argv[1]) && Exists(argv[1])) {
        wchar_t full[MAX_PATH * 2];
        const DWORD n = GetFullPathNameW(argv[1], MAX_PATH * 2, full, nullptr);
        g_exe = n && n < MAX_PATH * 2 ? full : argv[1];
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
    return Exists(g_exe);
}

// Reticulayer available or not (in green or red, WM_CTLCOLORSTATIC)
static void Status() {
    g_layerOk = (Exists(g_dir + L"\\msvfw32.dll") || Exists(g_dir + L"\\version.dll")) &&
                Exists(g_dir + L"\\reticulayer.dll");
    SetWindowTextW(g_layer, g_layerOk ? L"Reticulayer is available" : L"Reticulayer is not available");
}

static void Fail(HWND w, const std::wstring& why) {
    MessageBoxW(w, (L"The game was not started: " + why).c_str(), L"Reticuloader", MB_ICONERROR);
}

static void Start(HWND w) {
    std::vector<wchar_t> cmd(g_cmd.begin(), g_cmd.end());
    cmd.push_back(0);
    STARTUPINFOW si = {sizeof si};
    PROCESS_INFORMATION pi = {};
    if (!CreateProcessW(g_exe.c_str(), cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, g_dir.c_str(), &si, &pi)) {
        wchar_t m[64];
        swprintf_s(m, L" could not be started (error %lu)", GetLastError());
        return Fail(w, g_exe + m);
    }
    CloseHandle(pi.hThread);
    g_game = pi.hProcess;
    DestroyWindow(w);
}

static HFONT g_font, g_bold;

static HWND Child(HWND parent, const wchar_t* cls, const wchar_t* text, DWORD style, int x, int y, int w, int h,
                  int id) {
    HWND c = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style, x, y, w, h, parent, (HMENU)(INT_PTR)id,
                             GetModuleHandleW(nullptr), nullptr);
    SendMessageW(c, WM_SETFONT, (WPARAM)g_font, FALSE);
    return c;
}

// The Reticulayer line and the button. Returns the client size needed.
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
            Status();
            return 0;
        }
        case WM_CTLCOLORSTATIC:
            if ((HWND)lp != g_layer) break;
            SetTextColor((HDC)wp, g_layerOk ? RGB(0, 128, 0) : RGB(200, 0, 0));
            SetBkMode((HDC)wp, TRANSPARENT);
            return (LRESULT)GetSysColorBrush(COLOR_BTNFACE);
        case WM_COMMAND:
            if (LOWORD(wp) == kIdStart) Start(w);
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
    if (!w) return 1;
    ShowWindow(w, show);
    MSG m;
    while (GetMessageW(&m, nullptr, 0, 0) > 0) {
        if (IsDialogMessageW(w, &m)) continue;
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    if (!g_game) return 0;
    WaitForSingleObject(g_game, INFINITE);
    DWORD code = 0;
    GetExitCodeProcess(g_game, &code);
    CloseHandle(g_game);
    return (int)code;
}
