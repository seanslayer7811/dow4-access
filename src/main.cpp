// DoW4 Access: speaks the Dawn of War IV menus through NVDA (the Windows voice without it) and lets them be used
// from the keyboard. Loaded as a version.dll proxy next to DawnOfWar4.exe. It reads the game's own UI objects through
// the IL2CPP functions GameAssembly.dll exports; it changes no game files and sends nothing over the network.
#include "battle.h"

extern "C" { FARPROC realFns[17]; }
static const char* kFns[17] = { "GetFileVersionInfoA", "GetFileVersionInfoByHandle", "GetFileVersionInfoExA", "GetFileVersionInfoExW",
    "GetFileVersionInfoSizeA", "GetFileVersionInfoSizeExA", "GetFileVersionInfoSizeExW", "GetFileVersionInfoSizeW", "GetFileVersionInfoW",
    "VerFindFileA", "VerFindFileW", "VerInstallFileA", "VerInstallFileW", "VerLanguageNameA", "VerLanguageNameW", "VerQueryValueA", "VerQueryValueW" };

HWND gameWnd;
static HHOOK msgHook;
static UINT_PTR timerId;

static std::string KeyName(WPARAM vk, LPARAM lp) {
    std::string mods;
    if (GetKeyState(VK_CONTROL) < 0 && vk != VK_CONTROL) mods += "Ctrl+";
    if (GetKeyState(VK_MENU) < 0 && vk != VK_MENU) mods += "Alt+";
    if (GetKeyState(VK_SHIFT) < 0 && vk != VK_SHIFT) mods += "Shift+";
    char name[64] = "";
    LONG scan = (LONG)(lp & 0x01FF0000);
    if (vk == VK_PRIOR || vk == VK_NEXT || vk == VK_END || vk == VK_HOME || vk == VK_LEFT || vk == VK_UP || vk == VK_RIGHT || vk == VK_DOWN || vk == VK_INSERT || vk == VK_DELETE)
        scan |= 0x01000000;
    if (!(scan & 0x00FF0000)) scan |= (LONG)MapVirtualKeyW((UINT)vk, MAPVK_VK_TO_VSC) << 16;
    if (!GetKeyNameTextA(scan, name, sizeof name) || !name[0]) wsprintfA(name, "key %02X", (unsigned)vk);
    return mods + name;
}

static bool SafeTick() { __try { MenuTick(); return true; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; } }
static bool SafeKey(WPARAM vk) { __try { return MenuKey(vk); } __except (EXCEPTION_EXECUTE_HANDLER) { return false; } }
static bool inside;   // the mod is at work: a message pumped meanwhile must not start it again
bool keyRepeat;
static void CALLBACK TimerProc(HWND, UINT, UINT_PTR, DWORD) {
    if (inside || !IsWindow(gameWnd)) return;   // the game is closing
    // A pause of the game itself, for the log; with quiet.txt in the mod's folder the mod does nothing, to compare.
    static DWORD lastTick, quietAt; static bool quiet; DWORD t0 = GetTickCount(); static double lastMs; if (lastTick && t0 - lastTick > 400) Log(Fmt("STALL %u ms between ticks, the mod's last tick took %.1f ms%s", t0 - lastTick, lastMs, quiet ? " (quiet)" : "")); lastTick = t0;
    if (t0 >= quietAt) { quietAt = t0 + 2000; quiet = GetFileAttributesW((dataDir + L"quiet.txt").c_str()) != INVALID_FILE_ATTRIBUTES; }
    if (quiet) return;
    inside = true; LARGE_INTEGER a, b, f; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&a);
    static int bad; if (bad < 50 && !SafeTick()) { if (++bad <= 5 || bad == 50) Log(Fmt("ERROR tick failed (%d)%s", bad, bad == 50 ? ": the reader is off now" : "")); }
    inside = false;
    // What the mod costs, once a minute in the log.
    QueryPerformanceCounter(&b); double ms = (b.QuadPart - a.QuadPart) * 1000.0 / f.QuadPart; lastMs = ms; lastTick = GetTickCount(); static double sum, worst; static int n, slow; static DWORD since = GetTickCount();
    sum += ms; n++; if (ms > worst) worst = ms; if (ms > 8) slow++;
    DWORD span = GetTickCount() - since; if (span >= 60000) { Log(Fmt("PERF %.2f percent of the time, %d ticks, worst %.1f ms, %d over 8 ms, %s", sum * 100.0 / span, n, worst, slow, InBattle() ? "match" : "menus")); sum = worst = 0; n = slow = 0; since = GetTickCount(); }
}
static LRESULT CALLBACK GetMsgHook(int code, WPARAM removed, LPARAM lp) {
    MSG* m = (MSG*)lp;
    if (!timerId) { timerId = SetTimer(nullptr, 0, 15, TimerProc); Log(Fmt("Timer started on thread %u", GetCurrentThreadId())); }
    if (code == HC_ACTION && removed == PM_REMOVE && m) {
        static WPARAM takenKey;
        if (m->message == WM_KEYDOWN || m->message == WM_SYSKEYDOWN) {
            bool modifier = m->wParam == VK_CONTROL || m->wParam == VK_SHIFT || m->wParam == VK_MENU || m->wParam == VK_LWIN || m->wParam == VK_RWIN;
            if (!(m->lParam & 0x40000000) && !modifier) Activity("KEY    " + KeyName(m->wParam, m->lParam));
            // A taken key makes no character (it is gone before TranslateMessage sees it)
            bool taken = false; keyRepeat = (m->lParam & 0x40000000) != 0; if (!inside) { inside = true; taken = SafeKey(m->wParam); inside = false; }
            if (taken) { takenKey = m->wParam; m->message = WM_NULL; }
        }
        else if ((m->message == WM_KEYUP || m->message == WM_SYSKEYUP) && takenKey && m->wParam == takenKey) { takenKey = 0; m->message = WM_NULL; }
    }
    return CallNextHookEx(msgHook, code, removed, lp);
}

// The game reads the keyboard as raw input, so a key the mod takes from the message queue would still reach it. The
// two functions UnityPlayer.dll reads raw input with are put through this filter: a key that is the mod's loses its
// meaning there, and the game does not act on it.
static UINT(WINAPI* realBuffer)(PRAWINPUT, PUINT, UINT);
static UINT(WINAPI* realData)(HRAWINPUT, UINT, LPVOID, PUINT, UINT);
static bool takenDown[256];
static void FilterKey(RAWINPUT* r) {
    if (r->header.dwType != RIM_TYPEKEYBOARD) return;
    RAWKEYBOARD& k = r->data.keyboard; unsigned vk = k.VKey; if (vk >= 255) return;
    bool up = (k.Flags & RI_KEY_BREAK) != 0;
    if (!up) { bool ctrl = GetAsyncKeyState(VK_CONTROL) < 0, shift = GetAsyncKeyState(VK_SHIFT) < 0, alt = GetAsyncKeyState(VK_MENU) < 0;
        if (GetForegroundWindow() == gameWnd && !alt && (MenuWants(vk, ctrl, shift) || BattleWants(vk, ctrl, shift))) takenDown[vk] = true; else takenDown[vk] = false; }
    if (takenDown[vk]) { k.VKey = 255; k.MakeCode = 0; k.Message = WM_NULL; if (up) takenDown[vk] = false; }
}
static UINT WINAPI MyBuffer(PRAWINPUT data, PUINT size, UINT header) {
    UINT n = realBuffer(data, size, header); if (!data || n == 0 || n == (UINT)-1) return n;
    RAWINPUT* r = data; for (UINT i = 0; i < n; i++) { FilterKey(r); r = (RAWINPUT*)(((ULONG_PTR)r + r->header.dwSize + 7) & ~(ULONG_PTR)7); }
    return n;
}
static UINT WINAPI MyData(HRAWINPUT h, UINT cmd, LPVOID data, PUINT size, UINT header) {
    UINT n = realData(h, cmd, data, size, header); if (data && cmd == RID_INPUT && n != (UINT)-1 && n >= sizeof(RAWINPUTHEADER)) FilterKey((RAWINPUT*)data); return n;
}
static void HookRawInput() {
    HMODULE m = GetModuleHandleW(L"UnityPlayer.dll"); if (!m) return;
    auto nt = (IMAGE_NT_HEADERS*)((char*)m + ((IMAGE_DOS_HEADER*)m)->e_lfanew); auto& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT]; int done = 0;
    for (auto d = (IMAGE_IMPORT_DESCRIPTOR*)((char*)m + dir.VirtualAddress); d->Name; d++) {
        if (_stricmp((char*)m + d->Name, "USER32.dll")) continue;
        auto names = (IMAGE_THUNK_DATA*)((char*)m + d->OriginalFirstThunk), addrs = (IMAGE_THUNK_DATA*)((char*)m + d->FirstThunk);
        for (; names->u1.AddressOfData; names++, addrs++) {
            if (names->u1.Ordinal & IMAGE_ORDINAL_FLAG) continue; const char* n = ((IMAGE_IMPORT_BY_NAME*)((char*)m + names->u1.AddressOfData))->Name;
            void* my = !strcmp(n, "GetRawInputBuffer") ? (void*)MyBuffer : !strcmp(n, "GetRawInputData") ? (void*)MyData : nullptr; if (!my) continue;
            DWORD old; VirtualProtect(&addrs->u1.Function, 8, PAGE_READWRITE, &old);
            if (my == (void*)MyBuffer) realBuffer = (decltype(realBuffer))addrs->u1.Function; else realData = (decltype(realData))addrs->u1.Function;
            addrs->u1.Function = (ULONGLONG)my; VirtualProtect(&addrs->u1.Function, 8, old, &old); done++;
        }
    }
    Log(Fmt("Keyboard filter on %d functions", done));
}

static BOOL CALLBACK FindWnd(HWND h, LPARAM lp) {
    DWORD pid = 0; GetWindowThreadProcessId(h, &pid);
    if (pid != GetCurrentProcessId() || !IsWindowVisible(h) || GetWindow(h, GW_OWNER)) return TRUE;
    char cls[64] = ""; GetClassNameA(h, cls, sizeof cls);
    if (strcmp(cls, "UnityWndClass")) return TRUE;
    *(HWND*)lp = h; return FALSE;
}
static DWORD WINAPI Start(void*) {
    CreateMutexW(nullptr, FALSE, L"DoW4AccessRunning"); if (GetLastError() == ERROR_ALREADY_EXISTS) return 0;   // a second copy of the game that closes at once
    RotateLogs(); StartLog();
    Log("DoW4 Access " VERSION " started");
    LoadSettings(); StartSpeech();
    Speak("Dawn of War 4 access loaded");
    while (!il::Load()) Sleep(300);
    Log("IL2CPP found");
    HookRawInput();
    for (;;) {
        if (!gameWnd || !IsWindow(gameWnd)) {
            HWND h = nullptr; EnumWindows(FindWnd, (LPARAM)&h);
            if (h) {
                DWORD tid = GetWindowThreadProcessId(h, nullptr);
                if (msgHook) UnhookWindowsHookEx(msgHook);
                timerId = 0; gameWnd = h;
                msgHook = SetWindowsHookExW(WH_GETMESSAGE, GetMsgHook, nullptr, tid);
                Log(Fmt("Game window %p thread %u, key hook %s", h, tid, msgHook ? "ok" : "failed"));
                PostMessageW(h, WM_NULL, 0, 0);
            }
        }
        Sleep(300);
    }
}

BOOL WINAPI DllMain(HINSTANCE h, DWORD reason, void*) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(h);
        wchar_t p[MAX_PATH]; GetSystemDirectoryW(p, MAX_PATH); lstrcatW(p, L"\\version.dll");
        if (HMODULE real = LoadLibraryW(p)) for (int i = 0; i < 17; i++) realFns[i] = GetProcAddress(real, kFns[i]);
        GetModuleFileNameW(nullptr, p, MAX_PATH);
        std::wstring exe = p; exe = exe.substr(exe.find_last_of(L'\\') + 1);
        GetModuleFileNameW(h, p, MAX_PATH);
        dllDir = p; dllDir = dllDir.substr(0, dllDir.find_last_of(L'\\') + 1);
        if (_wcsicmp(exe.c_str(), L"DawnOfWar4.exe")) return TRUE;   // the crash handler next to it may load this too
        dataDir = dllDir + L"DoW4 Access\\"; CreateDirectoryW(dataDir.c_str(), nullptr);
        LPTOP_LEVEL_EXCEPTION_FILTER prev = SetUnhandledExceptionFilter(CrashFilter); if (prev != CrashFilter) previousFilter = prev;
        CreateThread(nullptr, 0, Start, nullptr, 0, nullptr);
    }
    return TRUE;
}
