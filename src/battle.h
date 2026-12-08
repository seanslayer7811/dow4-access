// Matches: what the game's own services know (entities, positions, owners, fog of war, orders), shared by battle.cpp.
#pragma once
#include "il2cpp.h"
struct V2 { float x, y; };
struct V3 { float x, y, z; };
std::string CleanText(const std::string& s);       // menu.cpp
bool LooksLikeId(const std::string& s);
std::vector<std::string> ShownTexts(Il2CppObject* comp);
bool AliveObj(Il2CppObject* o);
std::vector<Il2CppObject*> AllOfType(Il2CppClass* k);
bool ShownWindows(std::map<std::string, Il2CppObject*>& out);   // the game's list of shown windows, by view model class; false when it can't be read
size_t WindowsStamp();                              // changes when a window opens or closes
void BattleJobs();                                  // what waits for the game, every few milliseconds
void BattleReset();
void BattleTick();
bool BattleKey(WPARAM vk, bool ctrl, bool shift);
bool InBattle();
extern bool inCutscene;                             // a scene plays in the match
void BattleDump();
void NoteLine(Il2CppObject* module);                // a dialogue line that shows, kept for Ctrl+F7
void SayLine(bool forward);
void AddLine(const std::string& s);
void StoryReset();                                  // a new match loads
std::string KeyNames(std::string d);                // "[LeftMouseButton]" -> "left click"
Il2CppObject* BattleChat();                         // the chat of the match, if there is one
bool MenuOpen();                                    // menu.cpp: a menu or pop-up is listed
bool BattleWants(WPARAM vk, bool ctrl, bool shift);   // keys the game must not see
bool MenuWants(WPARAM vk, bool ctrl, bool shift);
