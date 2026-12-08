// DoW4 Access: shared pieces (log, settings, speech), taken over from DoW Access for Dawn of War 1.
#pragma once
#define NOMINMAX
#include <windows.h>
#include <string>
#include <vector>
#include <map>
#include <set>
#include <functional>
#include <mutex>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#define VERSION "0.18"

extern std::wstring dllDir, dataDir;   // next to the game's exe, and its "DoW4 Access" folder
extern volatile int setRate, setVolume, setDescriptions, setTrainer, setDamage, setTrainerKeys;   // setDamage: your hits kill; setTrainerKeys: the trainer's keys at all   // setTrainer: infinite requisition in the single player campaign

void Log(const std::string& line);
void Activity(const std::string& line);
std::string Fmt(const char* f, ...);
std::wstring Wide(const std::string& s);
std::string Utf8(const std::wstring& w);
std::string Lower(std::string s);
void RotateLogs();
LONG WINAPI CrashFilter(EXCEPTION_POINTERS* e);
extern LPTOP_LEVEL_EXCEPTION_FILTER previousFilter;

void LoadSettings();
void SaveSettings();

void StartSpeech();
void Speak(const std::string& utf8, bool interrupt = true);
void SpeakAlert(const std::string& utf8);
void StartLog();
extern bool keyRepeat;      // the key comes from being held down

void MenuInit();            // on the game's thread, once IL2CPP is up
void MenuTick();
bool MenuKey(WPARAM vk);
extern HWND gameWnd;
