#include "common.h"
#include <sapi.h>

std::wstring dllDir, dataDir;
volatile int setRate = 100, setVolume = 100, setDescriptions = 0, setTrainer = 0, setDamage = 0, setTrainerKeys = 1;

// ---------- logging ----------
// activity.log: a plain record for the player: every key pressed, everything said and every error.
// dow4access.log has the development detail too.
// Lines are handed to a thread of their own: the game's thread never waits for the disk.
static std::mutex logLock; static std::string logText[2]; static size_t logSize[2]; static HANDLE logWake;
static const wchar_t* kLogName[2] = { L"dow4access.log", L"activity.log" };
static void WriteOut(int k, const std::string& s) {
    if (s.empty()) return;
    HANDLE f = CreateFileW((dataDir + kLogName[k]).c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_ALWAYS, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return; DWORD w; WriteFile(f, s.data(), (DWORD)s.size(), &w, nullptr); CloseHandle(f);
}
static DWORD WINAPI LogWriter(void*) {
    for (;;) { WaitForSingleObject(logWake, INFINITE); for (int k = 0; k < 2; k++) { std::string s; { std::lock_guard<std::mutex> g(logLock); s.swap(logText[k]); } WriteOut(k, s); } Sleep(50); }
}
void StartLog() { logWake = CreateEventW(nullptr, FALSE, FALSE, nullptr); CloseHandle(CreateThread(nullptr, 0, LogWriter, nullptr, 0, nullptr)); }
static void Append(const wchar_t* name, const std::string& line) {
    int k = name[0] == L'a' ? 1 : 0; SYSTEMTIME t; GetLocalTime(&t); char stamp[32]; wsprintfA(stamp, "%02u:%02u:%02u.%03u  ", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
    { std::lock_guard<std::mutex> guard(logLock); if (logSize[k] > 16000000) return; logText[k] += stamp; logText[k] += line; logText[k] += "\r\n"; logSize[k] += line.size() + 16; }
    if (logWake) SetEvent(logWake);
}
void Activity(const std::string& line) { Append(L"activity.log", line); }
void Log(const std::string& line) {
    static const char* errors[] = { "CRASH", "ERROR", "NVDA did not", "NVDA client could not" };
    for (const char* e : errors) if (line.rfind(e, 0) == 0) Activity("ERROR  " + line);
    static const char* acts[] = { "SCREEN ", "PRESS ", "SETTINGS ", "SKIP " };
    for (const char* a : acts) if (line.rfind(a, 0) == 0) Activity("MOD    " + line);
    Append(L"dow4access.log", line);
}
std::string Fmt(const char* f, ...) {
    char b[4096]; va_list a; va_start(a, f); _vsnprintf_s(b, sizeof b, _TRUNCATE, f, a); va_end(a); return b;
}
void RotateLogs() {
    for (const wchar_t* n : { L"dow4access", L"activity" }) {
        std::wstring b = dataDir + n;
        MoveFileExW((b + L"-previous.log").c_str(), (b + L"-previous2.log").c_str(), MOVEFILE_REPLACE_EXISTING);
        MoveFileExW((b + L".log").c_str(), (b + L"-previous.log").c_str(), MOVEFILE_REPLACE_EXISTING);
    }
}
LPTOP_LEVEL_EXCEPTION_FILTER previousFilter;
LONG WINAPI CrashFilter(EXCEPTION_POINTERS* e) {
    static volatile LONG once; if (InterlockedExchange(&once, 1)) return previousFilter ? previousFilter(e) : EXCEPTION_CONTINUE_SEARCH;
    void* at = e->ExceptionRecord->ExceptionAddress; HMODULE m = nullptr; char mod[MAX_PATH] = "?";
    if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)at, &m) && m) {
        GetModuleFileNameA(m, mod, MAX_PATH); char* slash = strrchr(mod, '\\'); if (slash) memmove(mod, slash + 1, strlen(slash));
    }
    char s[400]; sprintf_s(s, "CRASH code=%08X at %p (%s+%llX) thread=%u\r\n", e->ExceptionRecord->ExceptionCode, at, mod,
                           (unsigned long long)((char*)at - (char*)m), GetCurrentThreadId());
    for (int k = 0; k < 2; k++) if (logLock.try_lock()) { WriteOut(k, logText[k]); logText[k].clear(); logLock.unlock(); }
    for (const wchar_t* n : { L"dow4access.log", L"activity.log" }) {
        HANDLE f = CreateFileW((dataDir + n).c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_ALWAYS, 0, nullptr);
        if (f != INVALID_HANDLE_VALUE) { DWORD w; WriteFile(f, s, lstrlenA(s), &w, nullptr); CloseHandle(f); }
    }
    return previousFilter ? previousFilter(e) : EXCEPTION_CONTINUE_SEARCH;
}

std::wstring Wide(const std::string& s) {
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring w(n, L'\0'); if (n) MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], n); return w;
}
std::string Utf8(const std::wstring& w) {
    int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s(n, '\0'); if (n) WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), &s[0], n, nullptr, nullptr); return s;
}
std::string Lower(std::string s) { for (auto& c : s) c = (char)tolower((unsigned char)c); return s; }

// ---------- settings (Ctrl+F1), kept in settings.txt ----------
void SaveSettings() {
    std::string s = Fmt("rate=%d\r\nvolume=%d\r\ndescriptions=%d\r\ntrainer=%d\r\ndamage=%d\r\ntrainerkeys=%d\r\n", setRate, setVolume, setDescriptions, setTrainer, setDamage, setTrainerKeys);
    HANDLE f = CreateFileW((dataDir + L"settings.txt").c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return; DWORD w; WriteFile(f, s.data(), (DWORD)s.size(), &w, nullptr); CloseHandle(f);
}
void LoadSettings() {
    HANDLE f = CreateFileW((dataDir + L"settings.txt").c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return;
    char b[512] = ""; DWORD n = 0; ReadFile(f, b, sizeof b - 1, &n, nullptr); CloseHandle(f); b[n] = 0;
    auto get = [&](const char* key, int lo, int hi, volatile int& out) {
        const char* p = strstr(b, key); if (!p) return;
        int v = atoi(p + strlen(key)); if (v >= lo && v <= hi) out = v;
    };
    get("rate=", 50, 300, setRate); get("volume=", 10, 100, setVolume); get("descriptions=", 0, 2, setDescriptions); get("trainer=", 0, 1, setTrainer); get("damage=", 0, 1, setDamage); get("trainerkeys=", 0, 1, setTrainerKeys);
}

// ---------- speech ----------
static std::mutex speechLock;
static HANDLE speechWake;
static std::wstring pendingSpeech;
static bool pendingInterrupt;
static std::wstring SpeechSsml(const std::wstring& text) {
    std::wstring s = Wide(Fmt("<speak><prosody rate=\"%d%%\" volume=\"%d%%\">", setRate, setVolume));
    for (wchar_t c : text) {
        switch (c) {
        case L'&': s += L"&amp;"; break; case L'<': s += L"&lt;"; break; case L'>': s += L"&gt;"; break;
        case L'"': s += L"&quot;"; break; case L'\'': s += L"&apos;"; break; default: s += c;
        }
    }
    return s + L"</prosody></speak>";
}
static long SapiRate() { long r = lroundf(10.0f * log10f(setRate / 100.0f) / log10f(3.0f)); return r < -10 ? -10 : r > 10 ? 10 : r; }
// An alert (a point lost) is not cut off by the next key: what that key says comes first, then the alert again.
static std::wstring alertText; static DWORD alertAt;
void Speak(const std::string& said, bool interrupt) {
    if (said.empty()) return; std::string utf8 = said;
    for (size_t p = 0; (p = utf8.find(".. ", p)) != std::string::npos;) if (p && utf8[p - 1] == '.') p += 3; else utf8.erase(p, 1);   // a sentence's own full stop and the one put between two
    Activity("SAID   " + utf8);
    { std::lock_guard<std::mutex> guard(speechLock);
      if (interrupt || pendingSpeech.empty()) { pendingSpeech = Wide(utf8); pendingInterrupt = interrupt; if (interrupt && !alertText.empty() && GetTickCount() - alertAt < 1500) pendingSpeech += L". " + alertText; }
      else { pendingSpeech += L", " + Wide(utf8); } }
    SetEvent(speechWake);
}
void SpeakAlert(const std::string& utf8) {
    Speak(utf8, false); std::lock_guard<std::mutex> guard(speechLock); DWORD now = GetTickCount();
    alertText = now - alertAt < 1500 && !alertText.empty() ? alertText + L", " + Wide(utf8) : Wide(utf8); alertAt = now;
}
static DWORD WINAPI SpeechWorker(void*) {
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    HMODULE nvda = LoadLibraryW((dllDir + L"nvdaControllerClient.dll").c_str());
    using SpeakFn = unsigned long(__stdcall*)(const wchar_t*); using VoidFn = unsigned long(__stdcall*)();
    auto speak = nvda ? (SpeakFn)GetProcAddress(nvda, "nvdaController_speakText") : nullptr;
    auto cancel = nvda ? (VoidFn)GetProcAddress(nvda, "nvdaController_cancelSpeech") : nullptr;
    auto running = nvda ? (VoidFn)GetProcAddress(nvda, "nvdaController_testIfRunning") : nullptr;
    using SsmlFn = unsigned long(__stdcall*)(const wchar_t*, int, int, unsigned char);
    auto speakSsml = nvda ? (SsmlFn)GetProcAddress(nvda, "nvdaController_speakSsml") : nullptr;
    bool ssmlFailed = false;
    if (!nvda) Log(Fmt("NVDA client could not be loaded (error %u): speech goes to the Windows voice", GetLastError()));
    else Log(speak ? "NVDA client loaded" : "NVDA client has no speakText: speech goes to the Windows voice");
    ISpVoice* voice = nullptr; bool voiceTried = false;
    unsigned long lastFail = 0;
    for (;;) {
        WaitForSingleObject(speechWake, INFINITE);
        std::wstring text; bool interrupt;
        { std::lock_guard<std::mutex> guard(speechLock); text.swap(pendingSpeech); interrupt = pendingInterrupt; }
        if (text.empty()) continue;
        Log(std::string("SPOKEN") + (interrupt ? "! " : " ") + Utf8(text));
        if (speak) {
            unsigned long r = lastFail && running ? running() : 0;   // asked only after a failure: it costs a round trip
            if (r == 0) {
                if (interrupt && cancel) cancel();
                r = 1;
                if ((setRate != 100 || setVolume != 100) && speakSsml && !ssmlFailed) {
                    r = speakSsml(SpeechSsml(text).c_str(), -1, 0, 1);
                    if (r != 0) { ssmlFailed = true; Log(Fmt("NVDA did not take speech markup (code %lu): speed and volume settings are off", r)); }
                }
                if (r != 0) r = speak(text.c_str());
                if (r == 0) { if (voice) voice->Speak(L"", SPF_ASYNC | SPF_PURGEBEFORESPEAK, nullptr); lastFail = 0; continue; }
            }
            if (r != lastFail) { Log(Fmt("NVDA did not take the speech (code %lu): Windows voice", r)); lastFail = r; }
        }
        if (!voice && !voiceTried) { voiceTried = true; CoCreateInstance(CLSID_SpVoice, nullptr, CLSCTX_ALL, IID_ISpVoice, (void**)&voice); }
        if (voice) {
            voice->SetRate(SapiRate()); voice->SetVolume((USHORT)setVolume);
            voice->Speak(text.c_str(), SPF_ASYNC | SPF_IS_NOT_XML | (interrupt ? SPF_PURGEBEFORESPEAK : 0), nullptr);
        }
    }
}
void StartSpeech() {
    speechWake = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    CreateThread(nullptr, 0, SpeechWorker, nullptr, 0, nullptr);
}
