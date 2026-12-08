// Matches: the scanner, selection, groups, resources, the Enter menus, orders and building placement. The keys and
// the way things are said are those of DoW Access for Dawn of War 1. Everything goes through the game's own services:
// its entity and spatial services (with its fog of war), its selection manager, the commands its buttons send and
// the view models of its command panel.
#include "battle.h"
#include <cmath>
using namespace il;

struct Ctx {
    Il2CppObject *hud = nullptr, *sel = nullptr, *ent = nullptr, *unit = nullptr, *game = nullptr, *map = nullptr, *cam = nullptr, *spatial = nullptr, *combat = nullptr,
        *conquer = nullptr, *part = nullptr, *battle = nullptr, *loca = nullptr, *view = nullptr, *menu = nullptr, *vision = nullptr, *hudView = nullptr; std::vector<void*> h; int me = 0;
};
static Ctx c;
static std::map<int, float> lastHealth; static std::map<int, DWORD> killedAt; static std::map<int, int> killTries;   // the trainer's 9000 damage
static Il2CppObject* Keep(Il2CppObject* o) { if (o) c.h.push_back(gchandle_new(o, true)); return o; }
static void ResetState(); bool TypingInBox();   // menu.cpp
static bool typing;   // the chat box is open: every key is the player's text
void BattleReset() { for (auto h : c.h) gchandle_free(h); c = Ctx(); ResetState(); }
static bool running; static DWORD runningAt; bool inCutscene;
bool InBattle() {
    if (!c.hud) return false;
    DWORD now = GetTickCount(); if (now - runningAt > 200) { runningAt = now; running = CallBool(c.game, "get_IsBattleRunning") && AliveObj(c.hudView); if (!running) BattleReset(); }
    return c.hud && running;
}
static bool Find() {
    std::map<std::string, Il2CppObject*> w; static DWORD fullAt; DWORD t0 = GetTickCount(); if (ShownWindows(w) && !w.count("InGameHudViewModel") && t0 < fullAt) return false; fullAt = t0 + 6000;
    for (auto v : AllOfType(Class("KingArt.UI.Views", "InGameHudView"))) {
        if (!AliveObj(v)) continue;
        Il2CppObject* hud = CallName(v, "get_ViewModel"); if (!hud) continue;
        Il2CppObject* game = CallName(hud, "get_Game"); if (!game || !CallBool(game, "get_IsBattleRunning")) continue;
        Il2CppObject* sel = CallName(hud, "get_SelectionManager"); if (!sel) continue;
        BattleReset();
        c.hud = Keep(hud); c.hudView = Keep(v); c.game = Keep(game); c.sel = Keep(sel); c.ent = Keep(CallName(hud, "get_EntityService"));
        c.unit = Keep(CallName(hud, "get_UnitService")); c.battle = Keep(CallName(hud, "get_BattleManager")); c.map = Keep(CallName(hud, "get_MiniMapModule"));
        c.part = Keep(CallName(hud, "get_BattleParticipantService")); c.cam = Keep(Ref(c.sel, "_cameraManager")); c.spatial = Keep(CallName(c.sel, "get_SpatialService"));
        c.combat = Keep(CallName(c.sel, "get_CombatSystemService")); c.conquer = Keep(CallName(c.sel, "get_ConquerService")); c.loca = Keep(CallName(c.sel, "get_Localization"));
        c.view = Keep(CallName(game, "get_BattleView")); c.menu = Keep(CallName(hud, "get_SelectedEntityContextMenu")); c.me = CallInt(game, "get_LocalPlayerBattleSlotId", -1);
        if (!c.ent || !c.spatial || !c.cam || !c.loca || !c.menu || !c.map || !c.view) { BattleReset(); continue; }   // the match is still being set up
        if (Il2CppObject* st = CallName(hud, "get_ScrollingTextModule")) c.vision = Keep(CallName(st, "get_VisionService")); if (!c.vision) Log("ERROR no vision service");
        running = true; runningAt = GetTickCount();
        Log(Fmt("BATTLE found, slot %d%s", c.me, c.ent && c.spatial && c.cam && c.loca && c.menu ? "" : " (some services are missing)"));
        return true;
    }
    return false;
}

// The game makes these again while a match loads, so they are taken anew each time.
static Il2CppObject* Panel() { return CallName(c.hud, "get_SelectedEntityContextMenu"); }
static Il2CppObject* MiniMap() { return CallName(c.hud, "get_MiniMapModule"); }

// ---------- small helpers ----------
static std::vector<int> Ints(Il2CppObject* list) {
    std::vector<int> v; if (!list) return v; int n = Int(list, "_size"); auto a = (Il2CppArray*)Ref(list, "_items");
    if (!a || n <= 0 || n > 20000) return v; if (n > (int)a->length) n = (int)a->length; int* p = (int*)a->data; v.assign(p, p + n); return v;
}
static std::vector<Il2CppObject*> Items(Il2CppObject* collection) { return List(collection ? Ref(collection, "items") : nullptr); }
static int IntOf(Il2CppObject* b, int fb = -1) { return b ? *(int*)object_unbox(b) : fb; }
static bool BoolOf(Il2CppObject* b) { return b && *(bool*)object_unbox(b); }
static std::string Loc(const std::string& key) { std::string s = CleanText(Str(CallName(c.loca, "Localize", { string_new(key.c_str()), nullptr, nullptr }))); return s == key || LooksLikeId(s) ? "" : s; }
// Objectives and tutorial markers: places on the map that are no unit or building, with numbers of their own.
static std::set<int> placeless; static std::map<int, std::string> placeMore; static const int PLACES = 1000000000; static std::map<int, std::pair<V2, std::string>> places;
static bool IsPlace(int id) { return id >= PLACES; }
static std::string Ident(int id) { if (IsPlace(id)) return ""; return Str(CallName(c.ent, "GetEntityIdentifier", { &id })); }
static int SlotOf(int id) { if (IsPlace(id)) return -2; return IntOf(CallName(c.ent, "GetBattleSlotId", { &id })); }
static int TypeOfEnt(int id) { if (IsPlace(id)) return 99; return IntOf(CallName(c.ent, "GetEntityType", { &id })); }   // 0 unit, 2 structure
static bool Exists(int id) { if (IsPlace(id)) return places.count(id) > 0; return BoolOf(CallName(c.ent, "DoesEntityStillExist", { &id })); }
// Seen right now: buildings once seen stay drawn in the fog, but what happens to them there must not be told.
static bool Seen(int id) { if (IsPlace(id)) return true; static MethodInfo* m = MethodT(object_get_class(c.ent), "IsVisibleInFogOfWar", { "System.Int32", "System.Boolean&" }); bool fog = false; void* a[] = { &id, &fog }; return BoolOf(Call(m, c.ent, a)) && !fog; }
static bool Visible(int id) { if (IsPlace(id)) return true; static MethodInfo* m = MethodT(object_get_class(c.ent), "IsVisibleInFogOfWar", { "System.Int32" }); void* a[] = { &id }; return BoolOf(Call(m, c.ent, a)); }
// What the game's fog lets the player know of: everything of their own, units only while they are seen (stealth
// included: the game's flag covers it), buildings also while they stay drawn in the fog.
static bool Known(int id) { if (!Exists(id)) return false; if (IsPlace(id)) return true; int t = TypeOfEnt(id); if (SlotOf(id) == c.me || t == 5) return true; return t == 0 || t == 4 || t == 6 || t == 9 || t == 13 ? Seen(id) : Visible(id); }
static bool Pos(int id, V2& out) { if (IsPlace(id)) { auto p = places.find(id); if (p == places.end() || placeless.count(id)) return false; out = p->second.first; return true; } V2 v{}; if (!BoolOf(CallName(c.spatial, "TryGetPosition2D", { &id, &v }))) return false; out = v; return true; }
// The fog map itself. Points and what stands on them are drawn through the fog, health bar and all (the game's flag
// for them is always "visible"); this tells whether the place is really in sight. Other buildings vanish in the fog.
static bool InSight(int id) { if (IsPlace(id)) return true; if (SlotOf(id) == c.me) return true; V2 p; if (!Seen(id) || !Pos(id, p) || !c.vision) return false; return BoolOf(CallName(c.vision, "IsPositionKnown", { &p })); }
static V3 Floor(int id, V2 p) { V3 v{ p.x, 0, p.y }; if (IsPlace(id)) return v; V3 r{}; if (BoolOf(CallName(c.spatial, "TryGetFloorPosition", { &id, &r }))) v = r; return v; }
static bool Ally(int slot) { if (slot < 0) return false; return BoolOf(CallName(c.battle, "IsBattleSlotAlly", { &slot })); }
static bool Enemy(int slot) { if (slot < 0) return false; return BoolOf(CallName(c.battle, "IsBattleSlotEnemy", { &slot })); }
static float Dist(V2 a, V2 b) { return sqrtf((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y)); }
static std::string Plain(std::string s) { std::string o; for (size_t i = 0; i < s.size(); i++) { if ((unsigned char)s[i] == 0xE2 && i + 2 < s.size() && (unsigned char)s[i + 1] == 0x80 && (unsigned char)s[i + 2] == 0xA2) { o += o.empty() ? "" : ". "; i += 2; while (i + 1 < s.size() && s[i + 1] == ' ') i++; continue; } o += s[i]; } size_t p; while ((p = o.find(" . ")) != std::string::npos) o.replace(p, 3, ". "); while ((p = o.find(":. ")) != std::string::npos) o.replace(p, 3, ": "); while (!o.empty() && (o.back() == ' ' || o.back() == '.')) o.pop_back(); return o; }
// Every text key of the game's that ends in "_name": for internal names that have no "<name>_name" of their own.
static std::vector<std::string>& NameKeys() {
    static std::vector<std::string> keys; static bool done; if (done) return keys;
    Il2CppObject* tm = c.loca && Field(object_get_class(c.loca), "_textManager") ? (Il2CppObject*)Ref(c.loca, "_textManager") : nullptr; Il2CppObject* d = tm ? (Il2CppObject*)Ref(tm, "_baseTable") : nullptr; if (!d) return keys; done = true;
    int n = Int(d, "_count"); auto a = (Il2CppArray*)Ref(d, "_entries"); if (!a || n <= 0) return keys; if (n > (int)a->length) n = (int)a->length;
    for (int i = 0; i < n; i++) { BYTE* e = (BYTE*)a->data + i * 24; if (*(int*)(e + 4) < -1) continue; Il2CppString* k = *(Il2CppString**)(e + 8); if (!k) continue; int len = string_length(k); const wchar_t* ch = string_chars(k); if (len < 7 || wcsncmp(ch + len - 5, L"_name", 5)) continue; keys.push_back(Str(k)); }
    Log(Fmt("NAME %d name keys", (int)keys.size())); return keys;
}
static std::vector<std::string> Words(const std::string& ident) { std::vector<std::string> w; std::string t; for (char ch : ident + "_") { if (ch == '_' || ch == '-') { if (!t.empty()) w.push_back(t); t.clear(); } else t += (char)tolower((unsigned char)ch); } return w; }
static bool PlainWord(const std::string& w) { static const std::set<std::string> plain = { "unit", "vehicle", "squad", "bdg", "con", "com", "comp", "base", "default", "s1", "s2", "s3", "ork", "orks", "adm", "nec", "spm", "sm", "mild", "max", "uniq" }; return plain.count(w) > 0; }
// "ork_bbosssquiguniq_base": the game's key with its longest own word in it ("bbosssquiguniq", then "bbosssquig").
static std::string NameByKeys(const std::string& ident) {
    auto tok = Words(ident); std::string word; for (auto& t : tok) if (!PlainWord(t) && t.size() > word.size()) word = t; if (word.size() < 4) return "";
    std::string faction; for (auto& t : tok) if (t == "ork" || t == "adm" || t == "nec" || t == "spm" || t == "sm") { faction = t; break; }
    for (int pass = 0; pass < 2; pass++) {
        std::string w = word; if (pass) { size_t u = w.find("uniq"); if (u == std::string::npos || u < 4) break; w.resize(u); }
        std::string best; int score = -1 << 30;
        for (auto& k : NameKeys()) {
            std::string l = k; for (auto& ch : l) ch = (char)tolower((unsigned char)ch); size_t p = l.find(w); if (p == std::string::npos) continue;
            bool whole = (p == 0 || l[p - 1] == '_') && p + w.size() < l.size() && l[p + w.size()] == '_'; int s = (whole ? 1000 : 0) + (!faction.empty() && l.find(faction + "_") != std::string::npos ? 500 : 0) - (int)l.size(); if (s > score) { score = s; best = k; }
        }
        if (!best.empty()) { std::string n = Loc(best); if (!n.empty()) { Log("NAME " + n + " for " + ident + " from " + best); return n; } }
    }
    return "";
}
static std::string BaseIdent(const std::string& ident) {   // a campaign's own version of a unit has the unit it is made from
    static MethodInfo* m = Method(Class("KingArt.BattleLib.Data", "UnitSimulationData"), "TryGetBaseUnitIdentifier", 2); if (!m) return "";
    Il2CppString* out = nullptr; void* a[] = { string_new(ident.c_str()), &out }; Il2CppObject* r = Call(m, nullptr, a); return r && !callFailed && BoolOf(r) && out ? Str(out) : "";
}
static std::string NameTry(const std::string& ident, int depth) {
    std::string n = Loc(ident + "_name");
    if (n.empty()) for (const char* cut : { "_s1", "_s2", "_s3", "_default" }) { size_t p = ident.rfind(cut); if (p != std::string::npos && p + strlen(cut) == ident.size()) { n = Loc(ident.substr(0, p) + "_name"); if (n.empty()) n = Loc(ident.substr(0, p) + (cut[1] == 's' ? "_s1_name" : "_name")); if (!n.empty()) break; } }
    for (std::string k = ident; n.empty();) {   // "ork_deffdread_bigshoota" -> "ork_deffdread"; never down to "unit_ork"
        size_t p = k.find_last_of("-_"); if (p == std::string::npos) break; std::string first = k.substr(0, k.find('_')); bool lead = first == "unit" || first == "vehicle" || first == "squad" || first == "con" || first == "bdg" || first == "comp";
        if (std::count(k.begin(), k.begin() + p, '_') < (lead ? 2 : 1)) break; k.resize(p); n = Loc(k + "_name"); for (const char* t : { "_default_name", "_lasgun_default_name", "_s1_name" }) if (n.empty()) n = Loc(k + t);
    }
    if (n.empty() && depth < 3) { std::string b = BaseIdent(ident); if (!b.empty() && b != ident) { n = NameTry(b, depth + 1); if (!n.empty()) Log("NAME " + n + " for " + ident + " from its base " + b); } }
    return n;
}
static std::string NameOfIdent(const std::string& ident) {
    static std::map<std::string, std::string> cache; if (ident.empty()) return ""; auto it = cache.find(ident); if (it != cache.end()) return it->second;
    std::string n = NameTry(ident, 0);
    if (n.empty() && ident.rfind("comp_", 0) == 0) { n = ident.substr(5, ident.find('_', 5) == std::string::npos ? std::string::npos : ident.find('_', 5) - 5); for (auto& ch : n) if (ch == '-') ch = ' '; if (!n.empty()) n[0] = (char)toupper((unsigned char)n[0]); }
    if (n.empty()) n = NameByKeys(ident);
    if (n.empty()) {   // "bdg_com_powernode_open_s1" -> "Powernode open", "ork_bbosssquiguniq_base" -> "Bbosssquig"
        for (auto& w : Words(ident)) { if (PlainWord(w)) continue; size_t u = w.find("uniq"); if (u != std::string::npos && u > 0) w.erase(u, 4); n += (n.empty() ? "" : " ") + w; }
        if (n.empty()) { n = ident; for (auto& ch : n) if (ch == '_') ch = ' '; } n[0] = (char)toupper((unsigned char)n[0]);
        Log("NAME none for " + ident + ", said as " + n);
    }
    return cache[ident] = n;
}
static std::string CoverText(int id); static std::string NameOf(int id) { if (id > 0 && !IsPlace(id) && TypeOfEnt(id) == 5) return CoverText(id); if (IsPlace(id)) { auto p = places.find(id); return p == places.end() ? "" : p->second.second; } return NameOfIdent(Ident(id)); }
static std::string RoleOfIdent(const std::string& ident) { static std::map<std::string, std::string> cache; auto it = cache.find(ident); if (it != cache.end()) return it->second; return cache[ident] = Loc(ident + "_role"); }
static std::vector<int> Selectable() { return Ints(CallName(c.ent, "GetSelectableEntities")); }
static std::vector<int> Selected() { Il2CppObject* rw = Ref(c.sel, "_currentlySelectedEntities"); return Ints(rw ? Ref(rw, "Writable") : nullptr); }
static float Health(int id) { float r = 1; return BoolOf(CallName(c.combat, "TryGetHealthRatio", { &id, &r })) ? r : 1; }
static std::string Labelled(int id);
static std::string Summary(const std::vector<int>& ids) {
    std::vector<std::pair<std::string, int>> n; for (int id : ids) { std::string s = Labelled(id); bool f = false; for (auto& p : n) if (p.first == s) { p.second++; f = true; } if (!f) n.push_back({ s, 1 }); }
    std::string o; for (auto& p : n) o += (o.empty() ? "" : ", ") + (p.second > 1 ? Fmt("%d ", p.second) : "") + p.first; return o.empty() ? "Nothing selected" : o;
}
// Every window has its view model in this dictionary; "prepared" is what the game's own IsWindowShown answers with.
static void EachWindow(const std::function<void(Il2CppObject*, bool)>& f) {
    static Il2CppClass* k = Class("KingArt.Ui.Public.MVVM", "WindowViewModel"); static MethodInfo* get = Method(k, "get_UiService", 0); Il2CppObject* ui = get ? Call(get, nullptr) : nullptr; if (!ui) return;
    auto d = (Il2CppObject*)Ref(ui, "_viewModels"); if (!d) return; int n = Int(d, "_count"); auto a = (Il2CppArray*)Ref(d, "_entries"); if (!a || n <= 0 || n > 1024) return; if (n > (int)a->length) n = (int)a->length;
    static std::map<Il2CppClass*, bool> window; static FieldInfo* pf = Field(k, "_prepared"); if (!pf) return; static size_t off = field_get_offset(pf);
    for (int i = 0; i < n; i++) {
        BYTE* e = (BYTE*)a->data + (size_t)i * 24; if (*(int*)(e + 4) < -1) continue; auto vm = *(Il2CppObject**)(e + 16); if (!vm) continue;
        Il2CppClass* c = object_get_class(vm); auto w = window.find(c); if (w == window.end()) w = window.emplace(c, class_is_assignable_from(k, c)).first; if (w->second) f(vm, *((BYTE*)vm + off) != 0);
    }
}
static std::string Who(const std::vector<int>& ids) { std::set<std::string> kinds; for (int id : ids) kinds.insert(Labelled(id)); return kinds.size() <= 2 ? Summary(ids) : Fmt("%d squads", (int)ids.size()); }
static std::string Counted(const std::vector<int>& ids) { bool units = ids.size() > 1; for (int id : ids) if (TypeOfEnt(id) != 0) units = false; return (units ? Fmt("%d squads, ", (int)ids.size()) : "") + Summary(ids); }
bool ShownWindows(std::map<std::string, Il2CppObject*>& out) {
    out.clear(); bool any = false; EachWindow([&](Il2CppObject* vm, bool shown) { any = true; if (!shown) return; std::string c = ClassName(vm); size_t p = c.rfind('.'); out[p == std::string::npos ? c : c.substr(p + 1)] = vm; });
    return any && !out.empty();
}
size_t WindowsStamp() { size_t h = 0; EachWindow([&](Il2CppObject* vm, bool shown) { if (shown) h = h * 31 + (size_t)vm; }); return h; }   // changes when a window opens or closes
// Handles that a waiting job frees: when the match ends first, they are freed then, or the whole match stayed in memory.
static std::set<void*> tempHandles;
static void* Hold(Il2CppObject* o) { void* h = gchandle_new(o, true); tempHandles.insert(h); return h; }
static void Free(void* h) { if (tempHandles.erase(h)) gchandle_free(h); }
struct Job { DWORD at; std::function<void()> f; };
static std::vector<Job> jobs;
static void Later(DWORD ms, std::function<void()> f) { jobs.push_back({ GetTickCount() + ms, f }); }
static void RunJobs() {
    for (int guard = 0; guard < 20; guard++) {
        int best = -1; DWORD now = GetTickCount(); for (int i = 0; i < (int)jobs.size(); i++) if (now >= jobs[i].at && (best < 0 || jobs[i].at < jobs[best].at)) best = i;
        if (best < 0) return;
        auto f = jobs[best].f; jobs.erase(jobs.begin() + best); f();
    }
}

// ---------- camera and mouse ----------
static float Yaw() { Il2CppObject* r = CallName(c.cam, "GetRotation"); return r ? ((V3*)object_unbox(r))->y * 3.14159265f / 180 : 0; }
static std::string Direction(V2 from, V2 to) {   // as the screen shows it: up is north
    float dx = to.x - from.x, dy = to.y - from.y, y = Yaw(); float north = dx * sinf(y) + dy * cosf(y), east = dx * cosf(y) - dy * sinf(y);
    static const char* n[] = { "north", "north east", "east", "south east", "south", "south west", "west", "north west" };
    float a = atan2f(east, north) * 180 / 3.14159265f; if (a < 0) a += 360; return n[(int)((a + 22.5f) / 45) % 8];
}
static bool mousePlaced;
static bool MouseTo(V3 w) {   // the real mouse on a place of the ground
    if (GetForegroundWindow() != gameWnd) return false;   // never in another program
    Il2CppObject* cam = CallName(c.cam, "get_MainCamera"); if (!AliveObj(cam)) return false;
    static MethodInfo* m = MethodT(Class("UnityEngine", "Camera"), "WorldToScreenPoint", { "UnityEngine.Vector3" });
    void* a[] = { &w }; Il2CppObject* r = Call(m, cam, a); if (!r) return false; V3 s = *(V3*)object_unbox(r);
    // The picture can be smaller than the window (2560x1440 on a 4K screen): positions are scaled to the window.
    RECT rc; GetClientRect(gameWnd, &rc); Il2CppClass* sc = Class("UnityEngine", "Screen"); int sw = IntOf(Call(Method(sc, "get_width", 0), nullptr), rc.right), sh = IntOf(Call(Method(sc, "get_height", 0), nullptr), rc.bottom);
    if (sw > 0 && sh > 0) { s.x = s.x * rc.right / sw; s.y = s.y * rc.bottom / sh; }
    if (s.z < 0 || s.x < 0 || s.y < 0 || s.x > rc.right || s.y > rc.bottom) { s.x = rc.right / 2.0f; s.y = rc.bottom / 2.0f; }
    POINT p{ (LONG)s.x, rc.bottom - (LONG)s.y }; ClientToScreen(gameWnd, &p); SetCursorPos(p.x, p.y); mousePlaced = true; { INPUT mv[2]{}; for (int k = 0; k < 2; k++) { mv[k].type = INPUT_MOUSE; mv[k].mi.dwFlags = MOUSEEVENTF_MOVE; mv[k].mi.dx = k ? -1 : 1; } SendInput(2, mv, sizeof(INPUT)); } POINT q; GetCursorPos(&q); Log(Fmt("MOUSE %.1f,%.1f,%.1f -> screen %.0f,%.0f of %d,%d, set %d,%d, is %d,%d", w.x, w.y, w.z, s.x, s.y, rc.right, rc.bottom, p.x, p.y, q.x, q.y)); return true;
}
static void MouseCentre() {
    if (GetForegroundWindow() != gameWnd) return; RECT rc; GetClientRect(gameWnd, &rc); POINT p{ rc.right / 2, rc.bottom / 2 }; ClientToScreen(gameWnd, &p); SetCursorPos(p.x, p.y); mousePlaced = true;
    INPUT mv[2]{}; for (int k = 0; k < 2; k++) { mv[k].type = INPUT_MOUSE; mv[k].mi.dwFlags = MOUSEEVENTF_MOVE; mv[k].mi.dx = k ? -1 : 1; } SendInput(2, mv, sizeof(INPUT));   // the game only notices a mouse that moves
}
// The ground under the middle of the picture, at a height.
static bool CentreGround(float height, V2& out) {
    Il2CppObject* cam = CallName(c.cam, "get_MainCamera"); if (!AliveObj(cam)) return false; static MethodInfo* m = MethodT(Class("UnityEngine", "Camera"), "ScreenPointToRay", { "UnityEngine.Vector3" });
    Il2CppClass* sc = Class("UnityEngine", "Screen"); V3 mid{ IntOf(Call(Method(sc, "get_width", 0), nullptr), 0) / 2.0f, IntOf(Call(Method(sc, "get_height", 0), nullptr), 0) / 2.0f, 0 }; void* a[] = { &mid }; Il2CppObject* r = Call(m, cam, a); if (!r) return false;
    V3* ray = (V3*)object_unbox(r); V3 o = ray[0], d = ray[1]; if (!std::isfinite(d.y) || d.y > -0.05f) return false; float t = (height - o.y) / d.y; if (!std::isfinite(t) || t < 0) return false; out = { o.x + d.x * t, o.z + d.z * t }; return true;
}
static Il2CppObject* PlaceMode();
static float GroundHeight(float given) { Il2CppObject* m = PlaceMode(); V3* p = m ? (V3*)FieldPtr(m, "_pickedWorldPosition") : nullptr; return p && std::isfinite(p->y) && (p->x != 0 || p->z != 0) ? p->y : given; }   // while placing, the game says how high the ground is
// The game's own camera jump leaves a place above or below the middle, more so the closer the zoom: near the edge the
// mouse would be on the panel instead of the map. So the jump is corrected by what it was off, and that is kept for next time.
static V2 lookOff; static int lookTurn;
static void LookStep(V3 w, int turn, int tries, int fixes, V2 last, std::function<void()> then) {
    Later(25, [=] {
        if (turn != lookTurn) return; V2 hit; float h = GroundHeight(w.y); bool ok = CentreGround(h, hit); bool moving = ok && Dist(hit, last) > 0.2f;
        if (ok && moving && tries > 0) { LookStep(w, turn, tries - 1, fixes, hit, then); return; }
        float off = ok ? Dist(hit, { w.x, w.z }) : 0;
        if (ok && off > 0.5f && off < 400 && fixes > 0 && tries > 0) { lookOff.x += w.x - hit.x; lookOff.y += w.z - hit.y; V3 t{ w.x + lookOff.x, w.y, w.z + lookOff.y }; bool now = true; CallName(c.cam, "FocusOnPosition", { &t, &now }); LookStep(w, turn, tries - 1, fixes - 1, { 1e9f, 1e9f }, then); return; }
        Log(Fmt("LOOK at %.1f,%.1f, the middle is %.1f off, tries left %d", w.x, w.z, off, tries));
        if (off > 12) { lookOff = { 0, 0 }; MouseTo(w); } else MouseCentre();   // the edge of the map: the place itself, where it shows
        if (then) Later(50, then);
    });
}
static void LookAt(V3 w, std::function<void()> then = nullptr) {
    static float yaw; float y = Yaw(); if (fabsf(y - yaw) > 0.02f) { yaw = y; lookOff = { 0, 0 }; }
    bool now = true; V3 t{ w.x + lookOff.x, w.y, w.z + lookOff.y }; CallName(c.cam, "FocusOnPosition", { &t, &now }); MouseCentre(); LookStep(w, ++lookTurn, 24, 3, { 1e9f, 1e9f }, then);
}
// The mouse wheel over the middle of the picture, a notch at a time: the game takes one a frame.
static void Zoom(bool in, int left = 14) {
    if (GetForegroundWindow() != gameWnd) return; RECT rc; GetClientRect(gameWnd, &rc); POINT p{ rc.right / 2, rc.bottom / 2 }; ClientToScreen(gameWnd, &p); SetCursorPos(p.x, p.y);
    for (int k = 0; k < 3; k++) { INPUT w{}; w.type = INPUT_MOUSE; w.mi.dwFlags = MOUSEEVENTF_WHEEL; w.mi.mouseData = in ? 120 : (DWORD)-120; SendInput(1, &w, sizeof w); }
    if (left > 1) Later(70, [in, left] { Zoom(in, left - 1); });
}
static int mouseDown;   // 1 left, 2 right: still to be let go
static void MouseUp() { if (!mouseDown) return; INPUT i{}; i.type = INPUT_MOUSE; i.mi.dwFlags = mouseDown == 2 ? MOUSEEVENTF_RIGHTUP : MOUSEEVENTF_LEFTUP; mouseDown = 0; SendInput(1, &i, sizeof i); }
static void Click(bool right) {
    MouseUp(); if (GetForegroundWindow() != gameWnd) return;
    INPUT in{}; in.type = INPUT_MOUSE; in.mi.dwFlags = right ? MOUSEEVENTF_RIGHTDOWN : MOUSEEVENTF_LEFTDOWN; SendInput(1, &in, sizeof in); mouseDown = right ? 2 : 1;
    Later(50, [] { MouseUp(); });
}

// ---------- commands (the same objects the game's own buttons and mouse send) ----------
static void Request(const char* cls, std::vector<const char*> types, std::vector<void*> args, const char* ns = "KingArt.BattleLib.Control.Commands") {
    Il2CppClass* k = Class(ns, cls); if (!k) return; Il2CppObject* o = object_new(k); void* h = gchandle_new(o, true);
    Call(MethodT(k, ".ctor", types), o, args.empty() ? nullptr : args.data());
    if (callFailed) { gchandle_free(h); Log(std::string("ERROR order not sent: ") + cls); Speak("The order could not be given"); return; }   // a half-built order must not go out to the other players
    Il2CppObject* handler = CallName(c.game, "get_CommandHandler"); if (handler) CallName(handler, "Request", { o });
    gchandle_free(h); Log(std::string("ORDER ") + cls);
}
static V2 Toward(V2 to) { for (int id : Selected()) { V2 p; if (Pos(id, p)) { float d = Dist(p, to); if (d > 0.5f) return { (to.x - p.x) / d, (to.y - p.y) / d }; } } return { 0, 1 }; }
// The simulation's own coordinates have y the other way round than the map's.
static V2 Sim(V2 p) { return { p.x, -p.y }; }
static void Move(V2 w) { if (!std::isfinite(w.x) || !std::isfinite(w.y)) return; V2 d = Sim(Toward(w)), p = Sim(w); int none = -1; bool q = false; Request("MoveCommand", { "Vectrics.Vector2D", "Vectrics.Vector2D", "System.Int32", "System.Boolean" }, { &p, &d, &none, &q }); }
static void AttackMove(V2 w) { if (!std::isfinite(w.x) || !std::isfinite(w.y)) return; V2 p = Sim(w); bool q = false; Request("AttackMoveCommand", { "Vectrics.Vector2D", "System.Boolean" }, { &p, &q }); }
static void Attack(int id) { bool q = false, chase = true; Request("AttackCommand", { "System.Int32", "System.Boolean", "System.Boolean" }, { &id, &q, &chase }); }
static void Capture(int id) { bool q = false; Request("CaptureConquerableCommand", { "System.Int32", "System.Boolean" }, { &id, &q }); }
static void Rally(V2 w) { if (!std::isfinite(w.x) || !std::isfinite(w.y)) return; V2 p = Sim(w); int me = c.me; Request("SetRallyPointCommand", { "KingArt.BattleLib.Factions.BattleSlotId", "Vectrics.Vector2D" }, { &me, &p }); }
static DWORD quietSelUntil; static std::string selPrefix;
static std::vector<int> lastIds; static DWORD lastSelectAt;
static void Select(const std::vector<int>& ids, bool quiet) { lastIds = ids; lastSelectAt = GetTickCount();
    if (quiet) quietSelUntil = GetTickCount() + 500;
    bool all = true; CallName(c.sel, "ClearSelection", { &all }); for (int id : ids) CallName(c.sel, "SelectEntity", { &id });
}
// The game applies a selection a few frames later: runs f once it has.
static int MainSelected();
static bool PanelReady() {   // the command panel shows what is selected now
    int m = MainSelected(); if (m <= 0 || TypeOfEnt(m) > 2 || SlotOf(m) != c.me) return true;
    if (TypeOfEnt(m) == 2) { Il2CppObject* g = CallName(Panel(), "get_StructureActionGridModule"); Il2CppObject* u = g ? CallName(g, "get_StructureUpgradeModule") : nullptr; return !u || CallInt(u, "get_CurrentSelection", m) == m; }
    Il2CppObject* g = CallName(Panel(), "get_UnitActionGridModule"); Il2CppObject* u = g ? CallName(g, "get_UpgradeModule") : nullptr; return !u || Int(u, "_mainEntityId", m) == m;
}
static void WhenPanel(std::function<void()> f, int tries = 8) { Later(15, [=] { if (tries <= 0 || PanelReady()) { if (tries <= 0) Log("PANEL not ready"); Later(15, f); } else WhenPanel(f, tries - 1); }); }
static void WhenSelected(std::vector<int> ids, std::function<void()> f, int tries = 50) {
    Later(15, [=] { auto s = Selected(); bool same = s.size() == ids.size(); for (int id : ids) if (std::find(s.begin(), s.end(), id) == s.end()) same = false; if (same) WhenPanel(f); else if (tries <= 0) { Log("SELECT not taken"); Speak("It could not be selected"); } else WhenSelected(ids, f, tries - 1); });
}
static bool Hollow(int id) { if (IsPlace(id) || TypeOfEnt(id) != 0) return false; int n = 1, mx = 1; return BoolOf(CallName(c.unit, "TryGetUnitCount", { &id, &n, &mx })) && n <= 0; }
static std::vector<int> OwnUnits(bool withBuilders) {
    std::set<int> builders; if (!withBuilders) if (Il2CppObject* b = CallName(c.hud, "get_BuildingButton")) for (int id : Ints(Ref(b, "_constructorEntityIds"))) builders.insert(id);
    std::vector<int> v; for (int id : Selectable()) if (TypeOfEnt(id) == 0 && SlotOf(id) == c.me && !builders.count(id) && !Hollow(id) && !BoolOf(CallName(c.unit, "IsInReserve", { &id }))) v.push_back(id); return v;
}

// ---------- the scanner ----------
enum { CAT_GOALS, CAT_POINTS, CAT_BUILDINGS, CAT_UNITS, CAT_ENEMIES, CAT_ALLIES, CAT_OBJECTS, CAT_COVER, CATS };
static const char* kCat[CATS] = { "Objectives", "Resources", "Buildings", "Units", "Enemies", "Allies", "Objects", "Cover" };
struct Found { int id, type, slot; std::string ident, sub; V2 pos; float dist; };
static std::vector<Found> results; static int cat = -1, at = -1, pick = -1; static std::string sub; static DWORD scannedAt; static bool scanContext;
// Distances, the scanner's order and the points' numbers all start from your first HQ, also when it is gone.
static V2 base; static bool haveBase, baseFixed, baseIsSquad;
static void FindBase() {
    if (baseFixed) return; V2 any{}; bool got = false;
    for (int id : Selectable()) { if (TypeOfEnt(id) != 2 || SlotOf(id) != c.me) continue; V2 p; if (!Pos(id, p)) continue; if (!got) { any = p; got = true; } if (Ident(id).find("_hq") != std::string::npos) { base = p; haveBase = baseFixed = true; return; } }
    baseIsSquad = false; if (got) { base = any; haveBase = true; return; }
    for (int id : Selected()) { V2 p; if (TypeOfEnt(id) == 0 && SlotOf(id) == c.me && Pos(id, p)) { base = p; haveBase = baseIsSquad = true; return; } }
    for (int id : OwnUnits(true)) { V2 p; if (Pos(id, p)) { base = p; haveBase = baseIsSquad = true; return; } }
}
static bool PointIdent(const std::string& s) { return s.find("_com_") != std::string::npos || s.find("powernode") != std::string::npos; }
static std::string SubOf(int type, const std::string& ident) {
    std::string low = Lower(RoleOfIdent(ident)), id = Lower(ident);
    if (PointIdent(ident)) return id.find("requisition") != std::string::npos ? "Requisition points" : id.find("power") != std::string::npos ? "Power nodes" : id.find("relic") != std::string::npos || id.find("victory") != std::string::npos ? "Victory points" : "Other points";
    auto has = [&](const char* w) { return low.find(w) != std::string::npos || id.find(w) != std::string::npos; };
    if (type == 2) return has("generator") || has("generata") ? "Power" : has("headquarters") || has("_hq") ? "Headquarters" : has("production") ? "Production" : has("fortification") || has("turret") || has("bunker") || has("mekgun") ? "Defenses" : has("utility") || has("research") ? "Utility and research" : has("power") || has("generator") ? "Power" : "Other buildings";
    if (has("commander") || has("hero") || has("uniq")) return "Commanders";
    if (has("constructor") || has("builder") || has("worker")) return "Builders";
    if (has("walker") || has("vehicle") || has("tank") || has("transport") || has("artillery")) return "Vehicles";
    if (has("aircraft") || has("flyer")) return "Aircraft";
    if (has("monster") || has("beast")) return "Monsters";
    if (has("elite") || has("veteran") || has("anti-armour infantry")) return "Heavy infantry";
    if (has("infantry")) return "Infantry";
    return "Other units";
}
static std::vector<int> PointIds(bool crates) {
    std::vector<int> v; for (const char* g : { "get_CapturePointIndicators", "get_ConquerableIndicators", "get_CratesIndicators" }) if (crates || strcmp(g, "get_CratesIndicators")) for (auto o : Items(CallName(MiniMap(), g))) { int id = Int(o, "_entityId", -1); if (id > 0 && CallBool(o, "get_Visible", true) && Exists(id) && std::find(v.begin(), v.end(), id) == v.end()) v.push_back(id); }
    return v;
}
// The points' numbers: R1 is the requisition point closest to your base, P1 the closest power node, and so on. They
// belong to the place: a point that is taken becomes another thing to the game, with another id and name.
struct Point { std::string label; V2 pos; int owner, was; DWORD since; bool power; };
static std::vector<Point> points; static DWORD pointsFrom;
static char KindOf(const std::string& ident) { std::string id = Lower(ident); return id.find("power") != std::string::npos ? 'P' : id.find("victory") != std::string::npos || id.find("relic") != std::string::npos || id.find("crate") != std::string::npos || id.find("artifact") != std::string::npos ? 0 : 'R'; }
static Point* PointAt(V2 p) { for (auto& q : points) if (Dist(q.pos, p) < 4) return &q; return nullptr; }
static std::string LabelOf(int id) { if (IsPlace(id)) return ""; V2 p; if (!Pos(id, p)) return ""; std::string i = Ident(id); if (TypeOfEnt(id) != 2 && !PointIdent(i)) return ""; Point* q = PointAt(p); return q ? q->label : ""; }
static std::string Labelled(int id) { std::string l = LabelOf(id); return l.empty() ? NameOf(id) : l; }
static std::vector<int> PointIds(bool crates = true);
static int IdAt(V2 p) { for (int id : PointIds(false)) { V2 q; if (Pos(id, q) && Dist(p, q) < 4) return id; } return -1; }
static void NumberPoints() {   // a new one that shows up later in the match gets the next number
    FindBase(); if (!haveBase || (!baseFixed && GetTickCount() - pointsFrom < 5000)) return; std::vector<std::pair<int, V2>> fresh; bool start = GetTickCount() - pointsFrom < 12000;
    for (int id : PointIds(false)) { V2 p; if (Pos(id, p) && !PointAt(p) && KindOf(Ident(id))) fresh.push_back({ id, p }); }
    if (fresh.empty()) return;
    std::vector<Point> all; if (start) all.swap(points);
    for (auto& f : fresh) { Point q; q.pos = f.second; q.owner = q.was = SlotOf(f.first); q.since = 0; q.power = KindOf(Ident(f.first)) == 'P'; all.push_back(q); }
    std::sort(all.begin(), all.end(), [](const Point& a, const Point& b) { return Dist(a.pos, base) < Dist(b.pos, base); });
    int r = 0, p = 0; for (auto& q : points) (q.power ? p : r)++;
    for (auto& q : all) { q.label = Fmt("%c%d", q.power ? 'P' : 'R', q.power ? ++p : ++r); points.push_back(q); Log(Fmt("POINT %s %.0f away, at %.0f,%.0f, slot %d", q.label.c_str(), Dist(q.pos, base), q.pos.x, q.pos.y, q.owner)); }
}
// Points you lose or win. The game makes a point anew when it changes hands, so a change counts once it has held.
static void WatchPoints() {
    DWORD now = GetTickCount(); static DWORD numberAt; if (points.empty() || now >= numberAt) { numberAt = now + 1000; NumberPoints(); } std::vector<std::pair<V2, int>> have; for (int id : PointIds(false)) { V2 p; if (Pos(id, p)) have.push_back({ p, id }); }
    for (auto& q : points) {
        int id = -1; for (auto& h : have) if (Dist(h.first, q.pos) < 4) id = h.second; if (id < 0) continue;
        int o = SlotOf(id); if (o == q.owner) { q.since = 0; continue; }
        if (!q.since || o != q.was) { q.since = now; q.was = o; continue; }
        if (now - q.since < 350) continue;
        int before = q.owner; q.owner = o; q.since = 0; Log(Fmt("POINT %s from slot %d to %d", q.label.c_str(), before, o));
        if (before == c.me) { int aid = 0; bool foe = Enemy(o) || !(BoolOf(CallName(c.conquer, "IsConquerable", { &id, &aid })) && IntOf(CallName(c.conquer, "GetProgressBattleSlotId", { &aid })) == c.me); SpeakAlert(q.label + (foe ? " lost to the enemy" : " lost")); }
        else if (o == c.me) SpeakAlert(q.label + " captured");
    }
}
std::string KeyNames(std::string d) {
    static const std::pair<const char*, const char*> names[] = { { "[RightMouseButton]", "right click" }, { "[LeftMouseButton]", "left click" }, { "[MiddleMouseButton]", "middle click" }, { "[Zoom]", "the mouse wheel" }, { "[LeftShift]", "Shift" }, { "[LeftCtrl]", "Ctrl" }, { "[LeftAlt]", "Alt" }, { "][", "] [" } };
    for (auto& k : names) { size_t p; while ((p = d.find(k.first)) != std::string::npos) d.replace(p, strlen(k.first), k.second); } return Plain(d);
}
// What the game marks on the map for the player: the objectives with a marker, and the tutorial's pointers.
static Il2CppObject* markers; static void* markersH;   // the window of the tutorial's markers
static std::vector<Il2CppObject*> MarkerItems() { if (!markers) return {}; Il2CppObject* m = CallName(markers, "get_DynamicTutorialMarkerModule"); return m ? Items((Il2CppObject*)Ref(m, "_elements")) : std::vector<Il2CppObject*>(); }
static std::string MarkerText(Il2CppObject* o) {
    std::string t = CallBool(o, "get_ShowDisplayTitle", true) ? CleanText(CallStr(o, "get_DisplayTitle")) : "", d = CallBool(o, "get_ShowDisplayText", true) ? Plain(CleanText(CallStr(o, "get_DisplayText"))) : "";
    if (LooksLikeId(t)) t = Loc(t); if (LooksLikeId(d)) d = Loc(d); bool zoom = d.find("[Zoom]") != std::string::npos;
    d = KeyNames(d);
    if (zoom) d += ". Ctrl Home zooms in, Ctrl End zooms out";
    return t + (t.empty() || d.empty() ? "" : ". ") + d;
}
static std::string GoalName(Il2CppObject* o) {
    std::string n = CleanText(CallStr(o, "get_Content")); if (n.empty() || n.find("_Title") != std::string::npos || LooksLikeId(n)) { std::string k = CallStr(o, "get_Name"), l = Loc(k); n = l.empty() ? CleanText(Str((Il2CppString*)Ref(o, "_localizeNameText"))) : l; }
    return n.find("_Title") != std::string::npos ? "" : n;
}
static std::string GoalCount(std::string& n) {   // "Capture four resource points (1/4)"
    size_t p = n.rfind(" ("); if (p == std::string::npos || n.back() != ')' || p + 2 >= n.size() - 1) return ""; std::string c = n.substr(p + 2, n.size() - p - 3); for (char ch : c) if (!isdigit((unsigned char)ch) && ch != '/' && ch != ' ') return ""; n.resize(p); return c;
}
static bool GoalDone(Il2CppObject* o) { auto a = (Il2CppObject*)Ref(o, "Outcome"); return CallBool(o, "get_Fulfilled") || (a && Int(a, "<State>k__BackingField") == 2) || (CallBool(o, "get_TextStrikeThrough") && !CallBool(o, "get_Failed")); }
static void EachOutcome(const std::function<void(Il2CppObject*)>& f) {
    for (auto o : Items(CallName(CallName(c.hud, "get_OutcomeModule"), "get_Outcomes"))) if (o) { f(o); if (Field(object_get_class(o), "ChildOutcomes")) for (auto k : List((Il2CppObject*)Ref(o, "ChildOutcomes"))) if (k) f(k); }
}
// Cover and buildings to garrison: part of the map. Whether they are taken or destroyed is told only in sight.
static Il2CppObject* CoverSystem() { return CallName(c.hud, "get_ManableStructureSystem"); }
static std::vector<int> CoverIds() {
    Il2CppObject* sys = CoverSystem(); Il2CppObject* some = CallName(c.ent, "GetSelectableEntities"); if (!sys || !some || ClassName(some).find("List`1") == std::string::npos) return {};
    Il2CppObject* l = object_new(object_get_class(some)); void* h = gchandle_new(l, true); CallName(l, ".ctor"); CallName(sys, "FillAllManableStructureEntityIdsVisualization", { l }); auto v = Ints(l); gchandle_free(h); return v;
}
static bool IsCover(int id) { return id > 0 && !IsPlace(id) && TypeOfEnt(id) == 5; }
static bool CoverGone(int id) { Il2CppObject* s = CoverSystem(); return s && InSight(id) && BoolOf(CallName(s, "IsManableStructureDestroyedVisualization", { &id })); }
static std::string CoverText(int id) {
    Il2CppObject* s = CoverSystem(); bool house = s && IntOf(CallName(s, "GetStructureTypeVisualization", { &id }), 0) == 1; std::string n = Loc(Ident(id) + "_name"); if (n.empty()) n = house ? "Garrison" : "Cover";
    if (s && BoolOf(CallName(s, "IsManableStructureOccupiedVisualization", { &id }))) if (Il2CppObject* o = CallName(s, "GetOccupationInfoVisualization", { &id })) { int unit = *(int*)object_unbox(o), slot = unit > 0 ? SlotOf(unit) : -1; if (unit > 0 && Exists(unit) && (slot == c.me || (InSight(id) && Seen(unit)))) n += slot == c.me ? ", yours in it" : Enemy(slot) ? ", enemy in it" : ", taken"; }
    return n;
}
static void TakeCover(int unit, int cover) {
    std::string who = NameOf(unit); Select({ unit }, true); WhenSelected({ unit }, [unit, cover, who] {
        int id = cover; std::string what = Ident(unit); Il2CppObject* sys = CoverSystem(); if (!sys || !BoolOf(CallName(sys, "HasUnitManableStructureConfigVisualization", { &id, string_new(what.c_str()) }))) { Speak(who + " can't go in there"); return; }
        bool q = false; Request("EnterManableStructureCommand", { "System.Int32", "System.Boolean" }, { &id, &q }, "KingArt.BattleLib.ManableStructure.Commands"); Speak(who + " going to cover"); });
}
static void FindPlaces() {
    static std::map<std::string, int> ids; static int nextId; places.clear(); placeless.clear();
    EachOutcome([&](Il2CppObject* o) {
        auto a = (Il2CppObject*)Ref(o, "Outcome"); if (!a || !CallBool(o, "get_IsVisible", true) || GoalDone(o) || CallBool(o, "get_Failed")) return;
        std::string t = GoalName(o); if (t.empty()) return; std::string bare = t; GoalCount(bare); auto it = ids.find(t); if (it == ids.end()) { auto same = ids.find(bare); if (same != ids.end()) it = ids.emplace(t, same->second).first; else { it = ids.emplace(bare, nextId++ % 500).first; ids[t] = it->second; } } if (it == ids.end()) it = ids.emplace(t, nextId++ % 500).first; int id = PLACES + it->second;
        V2 p{ 0, 0 }; bool has = false;
        if (CallBool(a, "get_HasMiniMapMarker") && CallName(a, "get_MarkerPosition")) if (Il2CppObject* r = CallName(a, "GetMarkerPosition")) { p = *(V2*)object_unbox(r); p.y = -p.y; has = std::isfinite(p.x) && std::isfinite(p.y) && (p.x != 0 || p.y != 0); }
        if (!has) { int ent = CallInt(a, "get_EntityId", -1); if (ent > 0 && Known(ent) && (SlotOf(ent) == c.me || TypeOfEnt(ent) == 2 || InSight(ent)) && Pos(ent, p)) has = true; }
        std::string say = t, pr = CleanText(CallStr(o, "get_ProgressText")), tm = CallBool(o, "get_TimerVisible") ? CleanText(CallStr(o, "get_RemainingTimeText")) : ""; int level = CallInt(a, "get_Level", 0);
        if (level == 1) say += ", secondary"; else if (level == 2) say += ", challenge"; if (!pr.empty()) say += ", " + pr; if (!tm.empty()) say += ", " + tm + " left";
        places[id] = { p, say }; if (!has) placeless.insert(id);
        std::string tt = CleanText(CallStr(o, "get_OutcomeToolTipTitle")), td = Plain(CleanText(CallStr(o, "get_OutcomeToolTipContent"))); if (LooksLikeId(tt) || tt.find("_Title") != std::string::npos) tt = Loc(tt); if (LooksLikeId(td) || td.find("_Desc") != std::string::npos) td = Loc(td);
        placeMore[id] = say + (tt.empty() || tt == t ? "" : ". " + tt) + (td.empty() || td == t ? "" : ". " + td);
    });
    // The rings and arrows missions put on the minimap: an objective's place often is only there. It is given to an
    // objective only when there is no other it could belong to; else it is an objective marker of its own.
    std::vector<std::string> open, kids; EachOutcome([&](Il2CppObject* o) { if (GoalDone(o) || CallBool(o, "get_Failed") || !CallBool(o, "get_IsVisible", true)) return; std::string t = GoalName(o); auto f = ids.find(t); if (t.empty() || f == ids.end()) return; if (placeless.count(PLACES + f->second)) { open.push_back(t); if (ClassName(o).find("SubOutcome") != std::string::npos) kids.push_back(t); } });
    std::string goal = kids.size() == 1 ? kids[0] : kids.empty() && open.size() == 1 ? open[0] : "";
    if (Il2CppObject* mm = MiniMap()) for (const char* g : { "get_ActionIndicatorsAboveUnits", "get_ActionIndicatorsBelowUnits" }) for (auto o : Items(CallName(mm, g))) {
        if (!o || !CallBool(o, "get_Visible", true) || !Field(object_get_class(o), "_actor")) continue; auto a = (Il2CppObject*)Ref(o, "_actor"); V2* at_ = a ? (V2*)FieldPtr(a, "TargetPosition") : nullptr; if (!at_) continue;
        V2 p{ at_->x, -at_->y }; if (!std::isfinite(p.x) || !std::isfinite(p.y) || (p.x == 0 && p.y == 0)) continue;
        bool twice = false; for (auto& q : places) if (!placeless.count(q.first) && Dist(q.second.first, p) < 12) twice = true; if (twice) continue;
        if (!goal.empty()) { auto f = ids.find(goal); if (placeless.erase(PLACES + f->second)) { places[PLACES + f->second].first = p; continue; } }
        std::string t = Method(object_get_class(o), "get_ToolTipTitle", 0) ? CleanText(CallStr(o, "get_ToolTipTitle")) : "", d = Method(object_get_class(o), "get_ToolTipDes", 0) ? Plain(CleanText(CallStr(o, "get_ToolTipDes"))) : ""; if (LooksLikeId(t)) t = Loc(t); if (LooksLikeId(d)) d = Loc(d);
        if (t.empty()) { t = goal.empty() ? "Objective marker" : goal; for (auto& q : points) if (Dist(q.pos, p) < 12) t += " at " + q.label; } std::string key = t + Fmt("|%.0f|%.0f", p.x, p.y); auto it = ids.find(key); if (it == ids.end()) it = ids.emplace(key, nextId++ % 500).first; places[PLACES + it->second] = { p, t }; placeMore[PLACES + it->second] = t + (d.empty() ? "" : ". " + d);
    }
    // The mission's clock and counters stand with the objectives.
    auto extra = [&](const std::string& key, const std::string& say) { if (say.empty()) return; auto it = ids.find(key); if (it == ids.end()) it = ids.emplace(key, nextId++ % 500).first; int id = PLACES + it->second; places[id] = { { 0, 0 }, say }; placeless.insert(id); placeMore[id] = say; };
    if (Il2CppObject* t = CallName(c.hud, "get_TimerDisplay")) if (CallBool(t, "get_TimerVisible")) { std::string x = CleanText(CallStr(t, "get_TimerDisplayText")); if (!x.empty()) extra("|timer", "Timer " + x); }
    if (Il2CppObject* v = CallName(c.hud, "get_ScriptingVariablesModuleViewModel")) if (CallBool(v, "get_IsVisible")) { int k = 0; for (auto o : Items(CallName(v, "get_ProgressBarViewModels"))) { std::string n = CleanText(CallStr(o, "get_BarLabelText")), x = CleanText(CallStr(o, "get_CurrentValueText")); extra(Fmt("|bar%d", k++), n + (n.empty() || x.empty() ? "" : " ") + x); } }
    for (auto o : MarkerItems()) {
        if (!o || !Method(object_get_class(o), "get_GroundPosition", 0)) continue; Il2CppObject* r = CallName(o, "get_GroundPosition"); if (!r) continue; V3 v = *(V3*)object_unbox(r); if (!std::isfinite(v.x) || !std::isfinite(v.z) || (v.x == 0 && v.z == 0)) continue;
        std::string t = MarkerText(o); bool twice = false; if (t.empty()) for (auto& q : places) if (!placeless.count(q.first) && Dist(q.second.first, { v.x, v.z }) < 4) twice = true; if (twice) continue; for (auto q = places.begin(); q != places.end();) if (q->second.second.rfind("Marker", 0) == 0 && Dist(q->second.first, { v.x, v.z }) < 4) q = places.erase(q); else ++q; auto it = ids.find(t); if (it == ids.end()) it = ids.emplace(t, nextId++ % 500).first; places[PLACES + 500 + it->second] = { { v.x, v.z }, t.empty() ? (goal.empty() ? std::string("Marker") : "Marker, " + goal) : t.substr(0, t.find(". ")) }; placeMore[PLACES + 500 + it->second] = t;
    }
}
static void Scan() {
    LARGE_INTEGER t0, t1, fq; QueryPerformanceFrequency(&fq); QueryPerformanceCounter(&t0);
    results.clear(); FindBase(); std::vector<int> pts = PointIds(); std::set<int> ptSet(pts.begin(), pts.end());
    auto add = [&](int id) { Found f; f.id = id; f.type = TypeOfEnt(id); f.slot = SlotOf(id); f.ident = Ident(id); if (!Pos(id, f.pos)) return; f.sub = SubOf(f.type, f.ident); if (cat == CAT_POINTS) { Point* q = PointAt(f.pos); if (q) f.sub = q->power ? "Power nodes" : "Requisition points"; } f.dist = Dist(f.pos, base); results.push_back(f); };
    auto after = [&] { if (cat == CAT_ENEMIES) for (auto& f : results) if (f.type == 2) f.sub = "Buildings"; if (cat == CAT_OBJECTS) for (auto& f : results) f.sub = f.type == 14 ? "Pickups" : f.type == 13 ? "Downed heroes" : f.type == 9 ? "Destructibles" : "Other objects"; };
    if (cat == CAT_GOALS) { NumberPoints(); FindPlaces(); for (auto& p : places) { Found f; f.id = p.first; f.type = 99; f.slot = -2; f.pos = p.second.first; f.dist = placeless.count(p.first) ? 1e9f : Dist(f.pos, base); f.sub = p.first >= PLACES + 500 ? "Tutorial markers" : "Objectives"; results.push_back(f); } }
    else if (cat == CAT_COVER) { for (int id : CoverIds()) if (IsCover(id) && !CoverGone(id)) add(id); for (auto& f : results) f.sub = CoverText(f.id).rfind("Cover", 0) == 0 ? "Cover" : "Garrisons"; }
    else if (cat == CAT_POINTS) { for (int id : pts) if (TypeOfEnt(id) != 14 || Visible(id)) add(id); }
    else for (int id : Selectable()) {
        int t = TypeOfEnt(id), s = SlotOf(id); if (ptSet.count(id)) continue;
        if (cat == CAT_OBJECTS) { if ((t == 4 || t == 6 || t == 9 || t == 13 || t == 14) && Visible(id) && (t == 14 || InSight(id))) add(id); continue; }
        if (t != 0 && t != 2) continue;
        if (cat == CAT_BUILDINGS && t != 2) continue; if (cat == CAT_UNITS && (t != 0 || s != c.me)) continue;
        if (cat == CAT_ALLIES && (t != 0 || s == c.me || Enemy(s))) continue; if (t == 0 && Hollow(id)) continue;
        if (t == 2 && PointIdent(Ident(id))) continue;
        if (s != c.me && !Known(id)) continue;                         // the game's own fog of war
        if (cat == CAT_ENEMIES && !Enemy(s)) continue;
        if (t == 0 && s == c.me && BoolOf(CallName(c.unit, "IsInReserve", { &id }))) continue;
        add(id);
    }
    after();
    std::stable_sort(results.begin(), results.end(), [](const Found& a, const Found& b) { return a.dist < b.dist; });   // closest to your base first
    QueryPerformanceCounter(&t1); double ms = (t1.QuadPart - t0.QuadPart) * 1000.0 / fq.QuadPart; if (ms > 20) Log(Fmt("SCAN took %.0f ms", ms));
}
static std::vector<int> Shown() { std::vector<int> v; for (int i = 0; i < (int)results.size(); i++) if (sub.empty() || results[i].sub == sub) v.push_back(i); return v; }
static Il2CppObject* StructureActor(int id) {
    Il2CppObject* sys = CallName(c.view, "get_StructureSystemActor"); if (!sys) return nullptr; int aid = 0;
    if (!BoolOf(CallName(sys, "IsStructure", { &id, &aid }))) return nullptr;
    MethodInfo* m = Method(object_get_class(sys), "GetStructureActor", 1); if (m) { void* a[] = { &aid }; return Call(m, sys, a); }
    return CallName(sys, "get_Item", { &aid });
}
// What a building or squad is working on: units in production, research, upgrades.
struct Work { std::string ident; float done, seconds; };
static std::vector<Work> QueueOf(int id) {
    std::vector<Work> v; Il2CppObject* sys = CallName(c.view, "get_ProductionSystemActor"); if (!sys || !BoolOf(CallName(sys, "IsProducer", { &id }))) return v; Il2CppObject* p = CallName(sys, "GetProducerActor", { &id }); if (!p) return v;
    for (auto a : Array(CallName(p, "ActiveProductionProgress"))) if (a) { Work w; w.ident = CallStr(a, "get_ProductionIdentifier"); w.done = CallFloat(a, "get_ProductionProgressNormalized"); w.seconds = CallFloat(a, "get_ProductionTime"); if (!std::isfinite(w.done)) w.done = 0; if (!w.ident.empty()) v.push_back(w); }
    std::stable_sort(v.begin(), v.end(), [](const Work& a, const Work& b) { return a.done > b.done; }); return v;
}
static std::vector<Work> ResearchOf(int id) {
    std::vector<Work> v; Il2CppObject* sys = CallName(c.view, "get_ResearchSystemActor"); Il2CppObject* pa = nullptr; if (!sys || !BoolOf(CallName(sys, "TryGetResearchProgressActor", { &id, &pa })) || !pa) return v;
    for (auto a : List(CallName(pa, "get_ResearchProgressActors"))) if (a) { Work w; w.ident = CallStr(a, "get_ResearchIdentifier"); w.done = CallFloat(a, "get_ResearchProgress"); w.seconds = CallFloat(a, "get_ResearchTime"); if (!std::isfinite(w.done)) w.done = 0; if (!w.ident.empty()) v.push_back(w); }
    std::stable_sort(v.begin(), v.end(), [](const Work& a, const Work& b) { return a.done > b.done; }); return v;
}
static std::vector<Work> UpgradesOf(int id) {
    std::vector<Work> v; Il2CppObject* sys = CallName(c.view, "get_UpgradeSystemActor"); Il2CppObject* pa = nullptr; if (!sys || !BoolOf(CallName(sys, "TryGetUpgradeProgressActor", { &id, &pa })) || !pa) return v;
    for (auto a : List(CallName(pa, "get_UpgradeProgressActors"))) if (a) { Work w; w.ident = CallStr(a, "get_UpgradeIdentifier"); w.done = CallFloat(a, "get_ProgressNormalized"); w.seconds = CallFloat(a, "get_UpgradeTime"); if (!std::isfinite(w.done)) w.done = 0; if (!w.ident.empty()) v.push_back(w); }
    return v;
}
static std::string Percent(const Work& w) { float left = w.seconds * (1 - w.done); return Fmt("%d percent", (int)(w.done * 100)) + (std::isfinite(left) && left >= 1 && left < 3600 ? Fmt(", %.0f seconds left", ceilf(left)) : std::string()); }
static std::string WorkWords(int id) {
    std::string s; auto add = [&](const std::string& x) { s += (s.empty() ? "" : "; ") + x; };
    auto q = QueueOf(id); if (!q.empty()) { int going = 0; std::string now; for (auto& w : q) if (w.done > 0) { going++; now += (now.empty() ? "" : ", ") + NameOfIdent(w.ident) + " " + Percent(w); } add(Fmt("%d in queue", (int)q.size()) + (now.empty() ? ", next " + NameOfIdent(q[0].ident) : ", " + now)); }
    auto r = ResearchOf(id); if (!r.empty()) { add("researching " + NameOfIdent(r[0].ident) + " " + Percent(r[0])); if (r.size() > 1) add(Fmt("%d more research waiting", (int)r.size() - 1)); }
    for (auto& w : UpgradesOf(id)) add("upgrading, " + NameOfIdent(w.ident) + " " + Percent(w)); return s;
}
static std::string Owner(int slot) { return slot == c.me ? "yours" : Enemy(slot) ? "enemy" : Ally(slot) ? "allied" : "neutral"; }
static std::string Describe(int id, int type, int slot, const std::string& ident, bool sayKind) {
    if (IsPlace(id)) return NameOf(id);
    if (type == 5) return CoverText(id);
    std::string s = NameOfIdent(ident), label = LabelOf(id); bool point = PointIdent(ident);
    if (point) {
        s = label.empty() ? s + ", " + Owner(slot) : label + " " + Owner(slot); int aid = 0;   // "P1 neutral"
        if (BoolOf(CallName(c.conquer, "IsConquerable", { &id, &aid })) && BoolOf(CallName(c.conquer, "IsBeingConquered", { &aid }))) {
            int by = IntOf(CallName(c.conquer, "GetProgressBattleSlotId", { &aid })); Il2CppObject* p = CallName(c.conquer, "GetConquerProgress", { &aid }); float f = p ? *(float*)object_unbox(p) : 0;
            s += std::string(", being captured by ") + (by == c.me ? "you" : Enemy(by) ? "the enemy" : "an ally") + (f > 0 && f <= 1 ? Fmt(", %d percent", (int)(f * 100)) : "");
        }
        if (type == 2 && (slot == c.me || Enemy(slot) || Ally(slot)) && (slot == c.me || Seen(id))) { float h = Health(id); if (h > 0 && h < 0.99f) s += Fmt(", health %d percent", (int)ceilf(h * 100)); }
        if (slot == c.me) { std::string w = WorkWords(id); if (!w.empty()) s += ", " + w; }
        return s;
    }
    if (!label.empty()) s = label + " " + Owner(slot) + ", " + s; else if (slot != c.me && type != 14 && type != 9) s = Owner(slot) + " " + s;   // "R6 enemy, Listenin' Shack I"
    if (type == 2 && label.empty() && SubOf(type, ident) == "Power") { V2 p; const Point* near_ = nullptr; if (Pos(id, p)) for (auto& q : points) if (q.power && Dist(q.pos, p) < 45 && (!near_ || Dist(q.pos, p) < Dist(near_->pos, p))) near_ = &q; if (near_) s += " at " + near_->label; }
    if (type == 2) {
        if (sayKind) s += ", building";
        if (!InSight(id)) s += ", in the fog"; if (slot == c.me || Seen(id)) if (Il2CppObject* a = StructureActor(id)) { float p = CallFloat(a, "get_ConstructionProgressNormalized", 1); int ph = CallInt(a, "get_CurrentPhase", 3); if (ph < 3) s += ph == 2 && p < 1 ? Fmt(", under construction, %d percent", (int)(p * 100)) : std::string(", construction not started"); else if (ph == 4) s += ", being upgraded"; }
    } else { int n = 0, mx = 0; if (BoolOf(CallName(c.unit, "TryGetUnitCount", { &id, &n, &mx })) && mx > 1) s += Fmt(n == 1 ? ", %d model" : ", %d models", n); }
    if (slot == c.me) { std::string w = WorkWords(id); if (!w.empty()) s += ", " + w; }
    float h = slot == c.me || Seen(id) ? Health(id) : 1; if (h < 0.99f) s += Fmt(", health %d percent", (int)ceilf(h * 100));
    if (slot == c.me && type == 0 && BoolOf(CallName(c.conquer, "IsActivelyConquering", { &id }))) {   // the game goes on saying so when the point is already yours
        V2 p; const Point* near_ = nullptr; if (Pos(id, p)) for (auto& q : points) if (q.owner != c.me && Dist(q.pos, p) < 40 && (!near_ || Dist(q.pos, p) < Dist(near_->pos, p))) near_ = &q;
        if (near_) s += ", capturing " + near_->label;
    }
    return s;
}
static V2 pickPos; static bool pickPoint;   // the scanner's pick: a point keeps its place when it changes hands
static void Repick() { if (pick < 0 || !pickPoint) return; V2 p; if (Exists(pick) && Pos(pick, p) && IdAt(pickPos) == pick) return; int id = IdAt(pickPos); if (id > 0) pick = id; }
static void SayResult(const char* extra = nullptr) {
    auto v = Shown(); if (at < 0 || at >= (int)v.size()) return; Found& f = results[v[at]]; pick = f.id; V2 p; if (Pos(f.id, p)) f.pos = p; pickPos = f.pos; pickPoint = cat == CAT_POINTS;
    FindBase(); float d = Dist(f.pos, base);
    if (IsPlace(f.id) && placeless.count(f.id)) { Speak(std::string(extra ? extra : "") + NameOf(f.id) + Fmt(NameOf(f.id).rfind("Timer ", 0) == 0 ? ", %d of %d" : ", no place marked, %d of %d", at + 1, (int)v.size())); scanContext = true; return; }
    std::string s = Describe(f.id, f.type, f.slot, f.ident, cat == CAT_ENEMIES) + (d < 1.5f ? (baseIsSquad ? ", with your squad" : ", at your base") : Fmt(", %.0f ", d) + Direction(base, f.pos)) + Fmt(", %d of %d", at + 1, (int)v.size());
    Speak(std::string(extra ? extra : "") + s); scanContext = true;
}
static void ScanStep(int dir) {
    if (cat < 0) cat = CAT_POINTS;
    Repick(); int keep = pick; Scan(); auto v = Shown();
    if (v.empty()) { Speak(std::string("No ") + Lower(sub.empty() ? kCat[cat] : sub)); at = -1; pick = -1; return; }
    int where = -1; for (int i = 0; i < (int)v.size(); i++) if (results[v[i]].id == keep) where = i;
    const char* extra = nullptr;
    if (where < 0) at = at < 0 ? 0 : std::min(at, (int)v.size() - 1); else { int n = where + dir; if (n < 0) { n = 0; extra = "closest. "; } if (n >= (int)v.size()) { n = (int)v.size() - 1; extra = "farthest. "; } at = n; }
    SayResult(extra);
}
static void Category(int dir) {
    if (cat < 0 && dir < 0) cat = 0;
    for (int k = 0; k < CATS; k++) {
        cat = (cat + dir + CATS) % CATS; sub.clear(); Scan(); if (results.empty() && cat != CAT_GOALS && cat != CAT_ENEMIES) continue;
        at = -1; pick = -1; scanContext = true; if (results.empty()) { Speak(cat == CAT_ENEMIES ? "Enemies, none in sight" : "Objectives, none"); return; } Speak(Fmt("%s, %d", kCat[cat], (int)results.size())); return;
    }
    Speak("Nothing found");
}
static void Subcategory(int dir) {
    if (cat < 0) cat = CAT_POINTS;
    Scan(); std::vector<std::pair<std::string, int>> subs; for (auto& f : results) { bool in = false; for (auto& s : subs) if (s.first == f.sub) { s.second++; in = true; } if (!in) subs.push_back({ f.sub, 1 }); }
    if (subs.empty()) { Speak(std::string("No ") + Lower(kCat[cat])); return; }
    if (subs.size() == 1) { Speak(std::string(kCat[cat]) + ", only " + subs[0].first); return; }
    std::sort(subs.begin(), subs.end()); subs.insert(subs.begin(), { "", (int)results.size() });
    int i = 0; for (int k = 0; k < (int)subs.size(); k++) if (subs[k].first == sub) i = k;
    i = (i + dir + (int)subs.size()) % (int)subs.size(); sub = subs[i].first; at = -1; pick = -1; scanContext = true;
    Speak(Fmt("%s, %d", sub.empty() ? "All" : sub.c_str(), subs[i].second));
}
static void GoTo() {
    if (pick < 0 && cat >= 0) { Scan(); auto v = Shown(); if (!v.empty()) { at = 0; Found& f = results[v[0]]; pick = f.id; pickPos = f.pos; pickPoint = cat == CAT_POINTS; scanContext = true; } }
    if (pick < 0) { Speak("Nothing picked"); return; }
    Repick(); int slot = -1; for (auto& f : results) if (f.id == pick) slot = f.slot;
    // What happened to an enemy out of sight, even that it died, is not told.
    if (!pickPoint && slot != c.me && !Known(pick)) { LookAt({ pickPos.x, 0, pickPos.y }); Speak("Not visible any more, where it was last seen"); return; }
    if (IsPlace(pick) && placeless.count(pick)) { Speak("The game marks no place for this objective"); return; }
    V2 p; if (!Exists(pick) || !Pos(pick, p)) { Speak("It is gone"); pick = -1; return; }
    LookAt(Floor(pick, p)); Speak("At " + Labelled(pick)); Log("CAMERA to " + NameOf(pick));
}

// ---------- resources ----------
static const char* ResName(int t) { static const char* n[] = { "requisition", "power", "population", "Waaagh", "research points", "dominion", "command points", "victory points" }; return t >= 0 && t < 8 ? n[t] : "resource"; }
static std::string ResourcesText() {
    std::string s; Il2CppObject* rm = CallName(c.hud, "get_ResourceModule");
    for (auto r : Items(CallName(rm, "get_Resources"))) {
        std::string title = CleanText(CallStr(r, "get_ToolTipTitle")), a = CleanText(CallStr(r, "get_Amount")), o; for (char ch : a) { if (ch == '+') o += ", plus "; else if (ch == '-') o += ", minus "; else if (ch == '(') o += ", upkeep "; else if (ch == ')') ; else o += ch; }
        size_t p; while ((p = o.find(" ,")) != std::string::npos) o.erase(p, 1); while ((p = o.find("  ")) != std::string::npos) o.erase(p, 1);
        if (title.empty()) { int t = CallInt(r, "get_ResourceTypeAsInt", -1); static const char* n[] = { "Requisition", "Power", "Population", "Waaagh", "Research points", "Dominion", "Command points", "Victory points" }; title = t >= 0 && t < 8 ? n[t] : "Resource"; }
        s += (s.empty() ? "" : ". ") + title + " " + o;
    }
    if (Il2CppObject* w = CallName(rm, "get_WaaaghModule")) if (CallBool(w, "get_HasWaaagh")) s += ". Waaagh! " + CleanText(CallStr(w, "get_Amount"));
    return s.empty() ? "No resources" : s;
}
// Ctrl+F2, tapped: requisition, power, supply cost (what the bar has in brackets), then whatever else there is.
static std::vector<std::string> ResourceParts() {
    std::string req, pow, supply, rest; Il2CppObject* rm = CallName(c.hud, "get_ResourceModule");
    for (auto r : Items(CallName(rm, "get_Resources"))) {
        if (!r) continue; std::string title = CleanText(CallStr(r, "get_ToolTipTitle")), a = CleanText(CallStr(r, "get_Amount")), have, in, cost; int t = CallInt(r, "get_ResourceTypeAsInt", -1); std::string* to = &have;
        for (char ch : a) { if (ch == '+' || ch == '-') { to = &in; in = ch == '+' ? "plus " : "minus "; } else if (ch == '(') to = &cost; else if (ch == ')') to = &have; else if (ch != ' ') *to += ch; }
        if (title.empty()) { title = ResName(t); title[0] = (char)toupper((unsigned char)title[0]); } std::string say = title + " " + have + (in.empty() ? "" : ", " + in);
        if (!cost.empty()) supply += (supply.empty() ? "" : ", ") + cost + (t == 0 ? "" : std::string(" ") + ResName(t));
        if (t == 0 && req.empty()) req = say; else if (t == 1 && pow.empty()) pow = say; else if (req.empty() && Lower(title).find("requisition") != std::string::npos) req = say; else if (pow.empty() && Lower(title) == "power") pow = say; else rest += (rest.empty() ? "" : ". ") + say;
    }
    if (Il2CppObject* w = CallName(rm, "get_WaaaghModule")) if (CallBool(w, "get_HasWaaagh")) rest += (rest.empty() ? "" : ". ") + std::string("Waaagh! ") + CleanText(CallStr(w, "get_Amount"));
    std::vector<std::string> v; v.push_back(req.empty() ? "No requisition" : req); v.push_back(pow.empty() ? "No power" : pow); v.push_back("Supply cost " + (supply.empty() ? std::string("0") : supply)); if (!rest.empty()) v.push_back(rest); return v;
}
// The game's help on each resource: how much comes in, what the upkeep takes and so on.
static std::string ResourcesHelp() {
    std::string s; for (auto r : Items(CallName(CallName(c.hud, "get_ResourceModule"), "get_Resources"))) {
        std::string t = CleanText(CallStr(r, "get_ToolTipTitle")), d = Plain(CleanText(CallStr(r, "get_ToolTipContent"))); if (t.empty() && d.empty()) continue;
        s += (s.empty() ? "" : ". ") + t + (t.empty() || d.empty() ? "" : ". ") + d;
    }
    return s.empty() ? "No more about the resources" : s;
}
static std::string CapsText() {
    std::string s; Il2CppObject* rs = CallName(c.view, "get_ResourceSystemActor"); int pop = 2;
    if (rs) { int me = c.me; Il2CppObject *a = CallName(rs, "GetResource", { &me, &pop }), *b = CallName(rs, "GetResourceLimit", { &me, &pop }); if (a && b) { float left = *(float*)object_unbox(a), all = *(float*)object_unbox(b); s = Fmt("Population %.0f of %.0f", all - left, all); } }
    if (Il2CppObject* st = CallName(Panel(), "get_StratagemModule")) { std::string t = CleanText(CallStr(st, "get_CommandPointDisplayText")); if (!t.empty()) s += (s.empty() ? "" : ". ") + std::string("Command points ") + t; }
    if (Il2CppObject* r = CallName(c.hud, "get_ReserveUnitCardModule")) { std::string a = CleanText(CallStr(r, "get_CurrentReserve")), b = CleanText(CallStr(r, "get_MaxReserve")); if (!b.empty()) s += ". Reserve " + a + " of " + b; }
    if (Il2CppObject* n = CallName(Panel(), "get_NoosphereNetworkModule")) if (CallBool(n, "get_Active")) { std::string t = CleanText(CallStr(n, "get_CurrentValueText")), l = CleanText(CallStr(n, "get_CurrentLevelText")); if (!t.empty()) s += ". Noosphere " + t + (l.empty() ? "" : ", level " + l); }
    if (CallBool(CallName(Panel(), "get_UnitActionGridModule"), "get_IsLastStand")) if (Il2CppObject* w = CallName(c.hud, "get_LastStandDisplay")) s += ". Wave " + CleanText(CallStr(w, "get_CurrentWave")) + ", points " + CleanText(CallStr(w, "get_CurrentPoints"));
    return s;
}
// ---------- the Enter menus ----------
struct Entry { std::string text, more; Il2CppObject* vm = nullptr; void* h = nullptr; std::function<void()> act; std::function<std::string()> say; std::vector<Entry> sub; bool isSub = false, stay = false; };
static std::vector<Entry> menu; static std::vector<std::vector<Entry>> parents; static std::vector<int> parentAt; static int row; static bool open_; static std::string menuTitle;
static int target = -1; static V2 targetPos; static bool haveTarget;                 // what the menu's orders are for
static std::string confirmName; static bool awaiting; static DWORD awaitUntil; static std::string awaitName;         // an order waits for a place
static std::vector<V2> spots; static int spot = -1; static bool spotsFor; static Il2CppObject* spotMode;
static void FreeMenu(std::vector<Entry>& m) { for (auto& e : m) { if (e.h) gchandle_free(e.h); FreeMenu(e.sub); } m.clear(); }
static void CloseMenu() { FreeMenu(menu); for (auto& p : parents) FreeMenu(p); parents.clear(); parentAt.clear(); open_ = false; confirmName.clear(); }
static Il2CppObject* Tip() { return CallName(Panel(), "get_ContextMenuTooltip"); }
static float ResourceNow(int type) { Il2CppObject* rs = CallName(c.view, "get_ResourceSystemActor"); int me = c.me; Il2CppObject* a = rs ? CallName(rs, "GetResource", { &me, &type }) : nullptr; return a ? *(float*)object_unbox(a) : 0; }
static bool Usable(Il2CppObject* vm) { return CallBool(vm, "get_IsInteractable", true) && !Bool(vm, "_isUnavailable") && !Bool(vm, "_isLocked") && !Bool(vm, "_isMissingResources") && !Bool(vm, "_isMissingPopulation"); }
// The lines of numbers in a tooltip (what the damage against each kind of target is, and how an upgrade changes it).
static std::string LineName(const std::string& label, const std::string& icon) {
    std::string l = LooksLikeId(label) ? Loc(label) : label; if (!l.empty()) return l; std::string i = Lower(icon);
    auto has = [&](const char* w) { return i.find(w) != std::string::npos; };
    if (has("light")) return "light infantry"; if (has("heavy")) return "heavy infantry"; if (has("vehicle") || has("walker")) return "vehicles"; if (has("structure") || has("building")) return "buildings"; if (has("requisition")) return "requisition"; if (has("power")) return "power"; if (has("population")) return "population";
    static std::set<std::string> told; if (!icon.empty() && told.insert(icon).second) Log("LINE icon " + icon); return "";
}
static std::string ValueLines(Il2CppObject* col) {
    std::string s; for (auto o : Items(col)) {
        if (!o) continue; std::string v = CleanText(CallStr(o, "get_Value")), n = LineName(CleanText(CallStr(o, "get_Label")), CallStr(o, "get_Icon")); if (v.empty()) continue;
        if (Method(object_get_class(o), "get_ShowDelta", 0) && CallBool(o, "get_ShowDelta")) { std::string d = CleanText(CallStr(o, "get_DeltaValue")); if (!d.empty() && d != "0") v += ", changes by " + d; }
        s += (s.empty() ? "" : ", ") + n + (n.empty() ? "" : " ") + v;
    }
    return s;
}
// What a kind of building brings in, from the game's data: resource and amount. The running game counts by the second.
static std::vector<std::pair<int, float>> Producers(const std::string& ident) {
    std::vector<std::pair<int, float>> v; if (ident.empty()) return v; static MethodInfo* all = Method(Class("KingArt.BattleLib.Data", "ResourceProducerSimulationData"), "AllEntries", 1); if (!all) return v;
    void* a[] = { string_new(ident.c_str()) }; Il2CppObject* l = Call(all, nullptr, a); if (!l) return v;
    for (auto o : List((Il2CppObject*)Ref(l, "_baseList"))) if (o) { float f = CallFloat(o, "get_Amount"); int t = Int(o, "TypeOfResource", -1); if (std::isfinite(f) && f > 0.0001f) v.push_back({ t, f }); } return v;
}
static std::map<int, float> Income(int id) {   // by the minute, as the game shows it
    std::map<int, float> m; Il2CppObject* rs = CallName(c.view, "get_ResourceSystemActor"); Il2CppObject* pa = nullptr; if (rs && BoolOf(CallName(rs, "TryGetResourceProducer", { &id, &pa })) && pa) {
        auto d = (Il2CppObject*)Ref(pa, "ResourceIncome"); int n = d ? Int(d, "_count") : 0; auto e = d ? (Il2CppArray*)Ref(d, "_entries") : nullptr; if (e && n > 0 && n < 64) for (int k = 0; k < n && k < (int)e->length; k++) { BYTE* x = (BYTE*)e->data + k * 16; if (*(int*)(x + 4) >= -1) { float f = *(float*)(x + 12); if (std::isfinite(f) && f > 0.0001f) m[*(int*)(x + 8)] = f * 60; } } }
    return m;
}
static std::string IncomeWords(const std::map<int, float>& m) { std::string s; for (auto& x : m) s += (s.empty() ? "" : ", ") + Fmt("%.0f ", x.second) + ResName(x.first); return s.empty() ? "" : s + " a minute"; }
static std::map<int, float> IncomeOfIdent(const std::string& ident) { std::map<int, float> m; for (auto& p : Producers(ident)) m[p.first] += p.second * 60; return m; }
// What a point gives whoever holds it. Nobody's points give nothing yet: the game's data on them, or a point of the
// same kind that is yours, tells what they would.
static std::string GivesText(int id) {
    int slot = SlotOf(id); std::string ident = Ident(id); if (slot == c.me || Ally(slot)) { std::string w = IncomeWords(Income(id)); return w.empty() ? "" : "gives " + w; }
    if (Enemy(slot)) return "";
    std::string w = IncomeWords(IncomeOfIdent(ident)); if (w.empty()) { char k = KindOf(ident); for (int o : PointIds(false)) if (SlotOf(o) == c.me && KindOf(Ident(o)) == k && Ident(o).find("_com_") != std::string::npos) { w = IncomeWords(Income(o)); if (!w.empty()) break; } }
    return w.empty() ? "" : "would give " + w;
}
// What an upgrade does, from the effects the game will carry out when it is done.
static void EffectWords(Il2CppObject* effects, int entity, int faction, std::vector<std::string>& out, int depth) {
    if (depth > 3) return;
    auto versus = [&](const std::map<int, float>& next) { std::map<int, float> now = Income(entity); std::string w; for (auto& x : next) { auto n = now.find(x.first); float was = n == now.end() ? 0 : n->second; if (fabsf(x.second - was) < 0.5f) continue; w += (w.empty() ? "" : ", ") + Fmt("%.0f ", x.second) + ResName(x.first) + " a minute" + (was > 0 ? Fmt(" instead of %.0f", was) : std::string()); } return w.empty() ? "" : "Gives " + w; };
    auto becomes = [&](const std::string& ident) {
        if (ident.empty()) return; std::string n = NameOfIdent(ident); if (!n.empty()) out.push_back("Becomes " + n); std::string w = versus(IncomeOfIdent(ident)); if (!w.empty()) out.push_back(w);
        for (const char* k : { "_bulletpoints", "_bullet_points", "_description", "_desc" }) { std::string d = Plain(Loc(ident + k)); if (!d.empty()) { out.push_back(d); break; } } Log("BECOMES " + ident); };
    for (auto e : Array(effects)) {
        if (!e) continue; std::string k = ClassName(e); size_t p = k.rfind('.'); if (p != std::string::npos) k = k.substr(p + 1); static std::set<std::string> told; if (told.insert(k).second) Log("EFFECT " + k);
        if (k.rfind("ConditionalAction", 0) == 0) EffectWords((Il2CppObject*)Ref(e, "FulfilledActions"), entity, faction, out, depth + 1);
        else if (k.rfind("ChangeResourceProducer", 0) == 0) { std::map<int, float> m; auto a = (Il2CppArray*)Ref(e, "NewResourceAmount"); if (a && a->length < 16) for (size_t i = 0; i < a->length; i++) { BYTE* x = (BYTE*)a->data + i * 8; float f = *(float*)(x + 4); if (std::isfinite(f) && f > 0) m[*(int*)x] += f * 60; } std::string w = versus(m); if (!w.empty()) out.push_back(w); }
        else if (k.rfind("ReplaceStructureAction", 0) == 0) { std::string id; for (auto r : List((Il2CppObject*)Ref(e, "ReplaceStructureSimulationDatas"))) if (r && (id.empty() || Int(r, "Faction", -1) == faction)) id = Str((Il2CppString*)Ref(r, "StructureIdentifier")); becomes(id); }
        else if (k.rfind("ConvertStructureAction", 0) == 0) becomes(Str((Il2CppString*)Ref(e, "StructureIdentifier")));
        else if (k.rfind("PowerGeneratorUpgrade", 0) == 0) { std::string id = Str((Il2CppString*)Ref(e, "ConstructionOptionIdentifier")); int n = Int((Il2CppObject*)Ref(e, "PowernodeLocations"), "_size", 0); std::string name = id.empty() ? "" : NameOfIdent(id); auto m = IncomeOfIdent(id); std::string w = IncomeWords(m); if (!name.empty()) out.push_back((n > 1 ? Fmt("Builds %d ", n) : std::string("Builds ")) + name + (w.empty() ? "" : n > 1 ? ", each gives " + w : ", gives " + w)); }
        else if (k.rfind("SetStructureInvulnerable", 0) == 0 && Bool(e, "Invulnerable")) out.push_back("Can't be damaged");
    }
}
static std::string UpgradeWords(Il2CppObject* vm) {
    Il2CppClass* k = object_get_class(vm); Il2CppObject* opt = Field(k, "_upgradeOption") ? (Il2CppObject*)Ref(vm, "_upgradeOption") : Field(k, "_upgradeOptionActor") ? (Il2CppObject*)Ref(vm, "_upgradeOptionActor") : nullptr; if (!opt) return "";
    std::vector<std::string> out; EffectWords((Il2CppObject*)Ref(opt, "UpgradeEffects"), Int(vm, "_entityId", -1), Int(opt, "Faction", -1), out, 0); std::string s; std::set<std::string> seen; for (auto& x : out) if (seen.insert(x).second) s += (s.empty() ? "" : ". ") + x; return s;
}
// The help on an upgrade that the game has not put together yet (it does when the mouse is first over it).
static std::string UpgradeDesc(Il2CppObject* vm) {
    Il2CppClass* k = object_get_class(vm); std::string d; if (!Field(k, "_upgradeData")) return "";
    auto data = (Il2CppObject*)Ref(vm, "_upgradeData"); auto ab = Field(k, "_abilityData") ? (Il2CppObject*)Ref(vm, "_abilityData") : nullptr;
    if (data && Method(k, "GetTooltipDescription", 2)) d = Plain(CleanText(Str(CallName(vm, "GetTooltipDescription", { ab, data }))));
    for (const char* f : { "_localizedTooltipDescription", "_tooltipDescription" }) if (d.empty() && Field(k, f)) d = Plain(CleanText(Str((Il2CppString*)Ref(vm, f))));
    if (d.empty() && data) d = Plain(Loc(CallStr(data, "get_LocaKeyDescription")));
    if (d.empty() && Field(k, "_upgradeIdentifier")) d = Plain(Loc(Str((Il2CppString*)Ref(vm, "_upgradeIdentifier")) + "_description"));
    return LooksLikeId(d) ? "" : d;
}
static std::string helpMore;   // ReadHelp's numbers, for F1
// What the game's own help says about a button: pointed at, read, and left again, in one go.
static void ReadHelp(Il2CppObject* vm, std::string& title, std::string& subt, std::string& desc, std::string& cost, std::string& missing, std::string& err) {
    Il2CppObject* tip = Tip(); bool on = true, off = false; CallName(vm, "set_IsHovered", { &on });
    title = CleanText(CallStr(tip, "get_Title")); subt = CallBool(tip, "get_HasSubtitle") ? CleanText(CallStr(tip, "get_Subtitle")) : ""; std::string raw = CallStr(tip, "get_Description"); err = CallBool(tip, "get_DisplayErrorText", true) ? CleanText(CallStr(tip, "get_ErrorText")) : ""; if (LooksLikeId(err)) err = Loc(err); if (!CallBool(tip, "get_HasDescription", true)) raw.clear();
    // Requirements come in red at the end of the description.
    size_t p; while ((p = raw.find("<color=red>")) != std::string::npos) { size_t e = raw.find("</color>", p); std::string r = Plain(CleanText(raw.substr(p, e == std::string::npos ? std::string::npos : e - p))); if (!r.empty()) err += (err.empty() ? "" : ". ") + r; raw.erase(p, e == std::string::npos ? std::string::npos : e + 8 - p); }
    desc = Plain(CleanText(raw));
    if (CallBool(tip, "get_HasCost")) for (auto r : Items(CallName(tip, "get_ResourceCosts"))) {
        std::string a = CleanText(CallStr(r, "get_Amount")); int t = CallInt(r, "get_TypeOfResource", -1); if (a.empty() || a == "0") continue;
        cost += (cost.empty() ? "" : ", ") + a + " " + ResName(t); float need = (float)atof(a.c_str()) - ResourceNow(t); if (need >= 1) missing += (missing.empty() ? "needs " : "; needs ") + Fmt("%.0f more %s", ceilf(need), ResName(t));
    }
    std::string dur = CallBool(tip, "get_HasDuration") ? CleanText(CallStr(tip, "get_Duration")) : ""; if (!dur.empty() && atof(dur.c_str()) > 0) cost += (cost.empty() ? "" : ", ") + Fmt("%.0f seconds", atof(dur.c_str()));
    if (CallBool(tip, "get_HasRate")) { std::string u = ValueLines(CallName(tip, "get_UpkeepRateViewModels")); int r = CallInt(tip, "get_UpkeepRate"); if (u.empty() && r) u = Fmt("%d", r < 0 ? -r : r); if (!u.empty()) { bool word = false; for (char ch : u) if (isalpha((unsigned char)ch)) word = true; cost += (cost.empty() ? "" : ", ") + (word ? u : "upkeep " + u); } }
    helpMore.clear(); { std::string d = ValueLines(CallName(tip, "get_ValueLineViewModels")); if (!d.empty()) helpMore = "Damage: " + d; }
    if (CallBool(tip, "get_DisplayModifierApplicationText")) { std::string a = CleanText(CallStr(tip, "get_ModifierApplicationText")), b = CleanText(CallStr(tip, "get_ModifierText")); if (LooksLikeId(a)) a = Loc(a); if (LooksLikeId(b)) b = Loc(b); if (!(a + b).empty()) helpMore += (helpMore.empty() ? "" : ". ") + a + (a.empty() || b.empty() ? "" : " ") + b; }
    CallName(vm, "set_IsHovered", { &off });
}
// The requirements an option has that are not met, in the game's own words.
static void UnmetWords(Il2CppObject* actor, Il2CppObject* data, std::vector<std::string>& out) {
    if (!actor) return; auto states = List((Il2CppObject*)Ref(actor, "<Conditions>k__BackingField")); std::vector<Il2CppObject*> texts; if (data && Field(object_get_class(data), "_list")) texts = List((Il2CppObject*)Ref(data, "_list"));
    for (size_t i = 0; i < states.size(); i++) {
        if (!states[i] || Bool(states[i], "IsValid")) continue; std::string t; if (texts.size() == states.size() && texts[i] && Method(object_get_class(texts[i]), "GetLocalizedDescription", 0)) t = Plain(CleanText(CallStr(texts[i], "GetLocalizedDescription"))); if (LooksLikeId(t)) t = Loc(t);
        std::string more = Plain(CleanText(Str((Il2CppString*)Ref(states[i], "AdditionalTooltip")))); if (LooksLikeId(more)) more = Loc(more); if (!more.empty() && t.find(more) == std::string::npos) t += (t.empty() ? "" : " ") + more; if (!t.empty()) out.push_back(t);
    }
}
static Il2CppObject* AbilityOf(Il2CppObject* vm) {
    Il2CppClass* k = object_get_class(vm); if (Field(k, "_activeOrder")) if (auto o = (Il2CppObject*)Ref(vm, "_activeOrder")) return Field(object_get_class(o), "_abilityActor") ? (Il2CppObject*)Ref(o, "_abilityActor") : nullptr;
    for (const char* f : { "_abilityActor", "<AbilityActor>k__BackingField", "_attachAbility", "AbilityActor" }) if (Field(k, f)) if (auto a = (Il2CppObject*)Ref(vm, f)) return a; return nullptr;
}
static std::string WhyNot(Il2CppObject* vm, const std::string& title, std::string err, const std::string& missing) {
    std::vector<std::string> w; std::set<std::string> seen; auto add = [&](std::string t) { t = Plain(t); if (t.empty() || t == title || t == title + " unavailable") return; if (seen.insert(Lower(t)).second) w.push_back(t); };
    if (!missing.empty() && Lower(err).find("resource") != std::string::npos && err.size() < 40) err.clear(); add(err); add(missing);
    Il2CppClass* k = object_get_class(vm); std::string kn = ClassName(vm);
    if (Bool(vm, "_isMissingPopulation")) { std::string caps; Il2CppObject* rs = CallName(c.view, "get_ResourceSystemActor"); int me = c.me, pop = 2; Il2CppObject *a = rs ? CallName(rs, "GetResource", { &me, &pop }) : nullptr, *b = rs ? CallName(rs, "GetResourceLimit", { &me, &pop }) : nullptr; if (a && b) { float left = *(float*)object_unbox(a), all = *(float*)object_unbox(b); caps = Fmt(", %.0f of %.0f used", all - left, all); } add("not enough population room" + caps); }
    if (!w.empty()) { std::string s; for (auto& x : w) s += (s.empty() ? "" : "; ") + x; return s; }
    // The game's help names no reason: from here on the mod looks for it.
    std::string timer = CleanText(CallStr(vm, "get_Timer")); if (Bool(vm, "_hasTimer") && atof(timer.c_str()) > 0) add(Fmt("ready in %.0f seconds", ceil(atof(timer.c_str()))));
    if (Field(k, "_lockInScenario") && Bool(vm, "_lockInScenario")) add("not available in this mission"); if (Field(k, "_waaaghCostLock") && Bool(vm, "_waaaghCostLock")) add("not enough Waaagh!");
    if (Field(k, "_isMeleeLocked") && Bool(vm, "_isMeleeLocked")) add("not while fighting in melee");
    if (Il2CppObject* a = AbilityOf(vm)) {
        for (auto r : List(CallName(a, "get_UnavailableReasons"))) { std::string t = Str((Il2CppString*)r), l = Loc(t); add(!l.empty() ? l : LooksLikeId(t) ? "" : CleanText(t)); }
        if (CallBool(a, "IsDisabledByBattlePlan")) add("not available in this mission"); float cd = CallFloat(a, "get_CurrentCooldown"); if (std::isfinite(cd) && cd > 0.5f) add(Fmt("ready in %.0f seconds", ceilf(cd)));
        if (CallInt(a, "get_MaxCharges") > 0 && CallInt(a, "get_CurrentCharges") <= 0) { float r = CallFloat(a, "get_CurrentChargeRefillCooldown"); add(std::isfinite(r) && r > 0.5f ? Fmt("no charges left, the next in %.0f seconds", ceilf(r)) : std::string("no charges left")); }
        if (CallBool(a, "IsActive") || CallBool(a, "IsExecuting")) add("in use now"); else if (CallBool(a, "IsPending")) add("about to be used"); if (!CallBool(a, "get_CanAfford", true)) add("not enough resources");
        if (Il2CppObject* ca = CallName(a, "get_ConditionsActor")) { std::vector<std::string> u; UnmetWords(ca, nullptr, u); for (auto& x : u) add(x); }
        if (w.empty() && CallBool(a, "IsBlocked")) add("another ability of this unit is in use");
    }
    Il2CppObject* opt = nullptr; for (const char* f : { "_upgradeOptionActor", "_upgradeOption", "ProductionOptionActor", "ResearchOptionActor", "_setOptionActor" }) if (!opt && Field(k, f)) opt = (Il2CppObject*)Ref(vm, f);
    if (opt) {
        Il2CppClass* ok = object_get_class(opt); std::vector<std::string> u;
        for (const char* f : { "_entityUpgradeOptionData", "_entityBuildOptionData", "_researchOptionData", "_setOptionData" }) if (Field(k, f)) if (auto d = (Il2CppObject*)Ref(vm, f)) for (const char* cf : { "UpgradeConditions", "Conditions", "ProductionConditions", "GlobalConditions", "LocalConditions", "ResearchConditions" }) if (Field(object_get_class(d), cf)) if (auto list = (Il2CppObject*)Ref(d, cf)) for (const char* af : { "ConditionsActor", "GlobalConditionsActor", "LocalConditionsActor" }) if (Field(ok, af)) UnmetWords((Il2CppObject*)Ref(opt, af), list, u);
        if (Field(k, "_entityBuildOptionData") && Field(ok, "ConditionsActor")) if (auto d = (Il2CppObject*)Ref(vm, "_entityBuildOptionData")) if (Method(object_get_class(d), "GetConditions", 0)) UnmetWords((Il2CppObject*)Ref(opt, "ConditionsActor"), CallName(d, "GetConditions"), u);
        for (auto& x : u) add(x);
        if (kn.find("Research") != std::string::npos) { if (Bool(opt, "IsResearched")) add("already researched"); else if (Bool(opt, "IsOtherResearching") || Bool(vm, "_unavailableOtherBuilding")) add("another building is researching it"); }
        if (Field(ok, "Status") && Int(opt, "Status") == 2) { int r = Int(opt, "LockedReason"); add(kn.find("Upgrade") != std::string::npos && r == 2 ? "needs a weapon crate" : r == 1 ? "not available in this mission" : r == 0 ? "locked for now" : "locked"); }
        if (w.empty() && Field(k, "_currentUnavailableReason") ) { int r = Int(vm, "_currentUnavailableReason"); int e = Int(vm, "_entityId", -1); bool busy = e > 0 && !UpgradesOf(e).empty(); if (r == 1 || Bool(vm, "_isMissingOpenSlot")) add(busy ? "no free slot, another upgrade is being made" : "no free slot"); else if (r == 2) add("not for your army"); else if (r == 3) add("locked"); else if (r == 4 || Bool(vm, "_slottedUpgrade")) add("already equipped"); else if (busy) add("another upgrade is being made"); }
        if (w.empty() && Field(k, "_unavailableReason")) { int r = Int(vm, "_unavailableReason"); if (r == 1) add("no free slot"); else if (r == 2) add("not for your army"); else if (r == 3) add("locked"); else if (r == 4) add("already built"); }
        if (w.empty() && Field(k, "_requiredUpgrades")) { std::string n; for (auto r : List((Il2CppObject*)Ref(vm, "_requiredUpgrades"))) { std::string x = NameOfIdent(Str((Il2CppString*)r)); if (!x.empty()) n += (n.empty() ? "" : ", ") + x; } if (!n.empty()) add("needs " + n); }
    }
    if (w.empty() && (Method(k, "UpdateToolTip", 1) || Method(k, "UpdateToolTip", 0))) {   // the help is put together when the mouse is over it: once more, now with its requirements
        bool on = true, off = false; CallName(vm, "set_IsHovered", { &on }); if (Method(k, "UpdateToolTip", 1)) CallName(vm, "UpdateToolTip", { &on }); else CallName(vm, "UpdateToolTip"); CallName(vm, "set_IsHovered", { &off }); CallName(vm, "set_IsHovered", { &on });
        std::string raw = CallStr(Tip(), "get_Description"); CallName(vm, "set_IsHovered", { &off }); size_t p = 0; while ((p = raw.find("<color=", p)) != std::string::npos) { size_t e = raw.find("</color>", p), b = raw.find('>', p); if (e == std::string::npos || b == std::string::npos || b > e) break; std::string col = Lower(raw.substr(p + 7, b - p - 7)); if (col.find("red") != std::string::npos || col.rfind("#f", 0) == 0 || col.rfind("#e", 0) == 0 || col.rfind("#d", 0) == 0) add(CleanText(raw.substr(b + 1, e - b - 1))); p = e; }
        if (w.empty()) { static std::set<std::string> told; if (told.insert(title).second) Log("NOREASON " + kn + " " + title + " | " + raw); }
    }
    if (w.empty()) {
        std::string t = Lower(title); int m = MainSelected();
        if (t.find("reinforce") != std::string::npos || t.find("repair") != std::string::npos) { int n = 0, mx = 0; bool full = m > 0 && BoolOf(CallName(c.unit, "TryGetUnitCount", { &m, &n, &mx })) && n >= mx && Health(m) > 0.99f; add(full || Health(m) > 0.99f ? "it is at full strength" : "not here or not while fighting"); }
        else if (t.find("retreat") != std::string::npos) { bool home = false; for (int id : Selectable()) if (TypeOfEnt(id) == 2 && SlotOf(id) == c.me && BoolOf(CallName(CallName(c.view, "get_ProductionSystemActor"), "IsProducer", { &id }))) { home = true; break; } add(home ? "already falling back, or not possible now" : "you have no production building to fall back to"); }
        else if (kn.find("AttachHero") != std::string::npos) add("this unit can't attach to anything now"); else if (kn.find("CombatStyle") != std::string::npos) add("this unit has only this way to fight");
        else if (Bool(vm, "_isLocked")) add("locked"); else if (Bool(vm, "_isMissingResources")) add("not enough resources"); else if (Bool(vm, "_isActive")) add("in use now"); else add("the game gives no reason");
    }
    std::string s; for (auto& x : w) s += (s.empty() ? "" : "; ") + x; return s;
}
static std::string WorkName(const std::string& title, const Work& w) { std::string n = NameOfIdent(w.ident); return n.empty() ? title : n; }
// The state of an option: how many of it are in the queue, how far its research or upgrade is.
static std::string StateOf(Il2CppObject* vm, bool& busy) {
    Il2CppClass* k = object_get_class(vm); std::string kn = ClassName(vm); busy = false; int e = Field(k, "_entityId") ? Int(vm, "_entityId", -1) : -1;
    if (kn.find("ProductionUnitsViewModel") != std::string::npos && kn.find("InProduction") == std::string::npos) {
        if (e <= 0) e = Int(CallName(Panel(), "get_ProductionModule"), "_currentlySelectedStructureEntityId", -1); if (e <= 0) return ""; std::string id = CallStr(vm, "get_Identifier"); int n = 0; float best = 0; Work first{}; for (auto& w : QueueOf(e)) if (w.ident == id) { if (!n++ || w.done > best) { best = w.done; first = w; } }
        return n ? Fmt(", %d in queue", n) + (best > 0 ? ", " + Percent(first) : std::string(", waiting")) : "";
    }
    if (kn.find("ResearchItemViewModel") != std::string::npos) {
        std::string id = CallStr(vm, "get_ResearchIdentifier"); if (auto opt = (Il2CppObject*)Ref(vm, "ResearchOptionActor")) { if (Bool(opt, "IsResearched")) { busy = true; return ", done"; } }
        auto v = ResearchOf(e); for (int i = 0; i < (int)v.size(); i++) if (v[i].ident == id) { busy = true; return (v[i].done > 0 || i == 0 ? ", researching, " + Percent(v[i]) : Fmt(", waiting, number %d in line", i + 1)) + ", Enter twice cancels it"; }
        if (auto a = (Il2CppObject*)Ref(vm, "_actor")) { busy = true; Work w{ id, CallFloat(a, "get_ResearchProgress"), CallFloat(a, "get_ResearchTime") }; return ", researching, " + Percent(w) + ", Enter twice cancels it"; }
        return "";
    }
    if (kn.find("Upgrade") != std::string::npos && Method(k, "get_UpgradeIdentifier", 0) && e > 0) { std::string id = CallStr(vm, "get_UpgradeIdentifier"); for (auto& w : UpgradesOf(e)) if (w.ident == id) { busy = true; return ", being made, " + Percent(w); } }
    return "";
}
static void Fill(Entry& e) {   // an entry's text is read when it is first spoken, so a menu opens at once
    if (e.say) { e.text = e.say(); return; }
    if (!e.vm || e.isSub) return;
    if (ClassName(e.vm).find("InProduction") != std::string::npos && Field(object_get_class(e.vm), "_productionProgressActor")) {   // one of the queue
        auto a = (Il2CppObject*)Ref(e.vm, "_productionProgressActor"); Work w{ a ? CallStr(a, "get_ProductionIdentifier") : "", a ? CallFloat(a, "get_ProductionProgressNormalized") : 0, a ? CallFloat(a, "get_ProductionTime") : 0 }; std::string n = w.ident.empty() ? "Nothing" : NameOfIdent(w.ident);
        e.text = n + (w.done > 0 ? ", " + Percent(w) : std::string(", waiting")) + ", Enter cancels it"; e.more = n; return;
    }
    helpMore.clear(); std::string title, subt, desc, cost, missing, err; bool res = Method(object_get_class(e.vm), "DeployReserve", 0) != nullptr, making = Method(object_get_class(e.vm), "CancelReserve", 0) != nullptr; if (making) { title = CleanText(CallStr(e.vm, "get_ToolTipTitle")); if (LooksLikeId(title)) title = Loc(title); } else if (res) title = Loc(CallStr(e.vm, "get_EntityIdentifier") + "_name"); else ReadHelp(e.vm, title, subt, desc, cost, missing, err);
    if (title.empty()) title = CleanText(CallStr(e.vm, "get_ToolTipTitle")); if (desc.empty()) desc = Plain(CleanText(CallStr(e.vm, "get_ToolTipContent"))); if (title.empty()) title = CleanText(CallStr(e.vm, "get_Title"));
    std::string key; if (Il2CppObject* ci = CallName(e.vm, "get_ControlsInfo")) key = CleanText(CallStr(ci, "get_SecondaryKey")) + CleanText(CallStr(ci, "get_PlusKey")) + CleanText(CallStr(ci, "get_PrimaryKey"));
    std::string makes; if (ClassName(e.vm).find("ConstructionItem") != std::string::npos) for (auto o : List((Il2CppObject*)Ref(e.vm, "_unitBuildOption"))) { std::string n = NameOfIdent(Str((Il2CppString*)o)); if (!n.empty()) makes += (makes.empty() ? "Produces: " : ", ") + n; }
    bool upgrade = ClassName(e.vm).find("Upgrade") != std::string::npos; std::string gives; if (upgrade) { if (desc.empty()) desc = UpgradeDesc(e.vm); gives = UpgradeWords(e.vm); if (gives == desc) gives.clear(); if (title.empty() && Field(object_get_class(e.vm), "_identifier")) title = NameOfIdent(Str((Il2CppString*)Ref(e.vm, "_identifier"))); }
    bool working = upgrade && Field(object_get_class(e.vm), "_upgradeProgressActor") && Ref(e.vm, "_upgradeProgressActor");
    bool busy = false; std::string state = making || res ? "" : StateOf(e.vm, busy); if (title.empty() && !state.empty() && Method(object_get_class(e.vm), "get_UpgradeIdentifier", 0)) title = NameOfIdent(CallStr(e.vm, "get_UpgradeIdentifier"));
    std::string s = title; bool done = upgrade && Bool(e.vm, "_isCompleted"); if (done) s += ", done"; s += state; if (working) { if (state.empty()) { float pr = CallFloat((Il2CppObject*)Ref(e.vm, "_upgradeProgressActor"), "get_ProgressNormalized", 0); s += Fmt(", being made, %d percent", (int)(pr * 100)); } s += ", Enter twice cancels it"; } if (making) s += ", being produced, Enter cancels it"; if (!done && (Bool(e.vm, "_isActive") || Bool(e.vm, "_isSelected"))) s += ", on";
    bool can = Usable(e.vm); std::string why; if (!can && !working && !done && !busy && !making) { why = WhyNot(e.vm, title, err, missing); s += ", can't: " + why; } else if (!can && !missing.empty() && !working && !done && !busy) s += ", " + missing;
    std::string d = setDescriptions == 2 ? "" : desc; if (setDescriptions == 1) { size_t p = d.find(". "); if (p != std::string::npos) d = d.substr(0, p); }
    if (!subt.empty()) s += ". " + subt; if (!d.empty()) s += ". " + d; if (!gives.empty() && setDescriptions != 2) s += ". " + gives; if (upgrade && !helpMore.empty() && setDescriptions == 0) s += ". " + helpMore; if (!makes.empty() && setDescriptions == 0) s += ". " + makes; if (!cost.empty()) s += ". " + cost; if (!key.empty()) s += ", shortcut " + key;
    std::string timer = CleanText(CallStr(e.vm, "get_Timer")); if (state.empty() && !timer.empty() && Bool(e.vm, "_hasTimer") && why.find("seconds") == std::string::npos) s += atof(timer.c_str()) > 0 && timer.find(':') == std::string::npos ? Fmt(", %.0f seconds left", atof(timer.c_str())) : ", " + timer;
    if (can && !err.empty() && err != title + " unavailable") s += ", " + err;
    e.text = s; e.more = title + (desc.empty() ? "" : ". " + desc) + (gives.empty() ? "" : ". " + gives) + (makes.empty() ? "" : ". " + makes) + (helpMore.empty() ? "" : ". " + helpMore) + (err.empty() ? "" : ". " + err);
}
static void SayRow(const std::string& before = "") { if (row < 0 || row >= (int)menu.size()) return; Entry& e = menu[row]; Fill(e); Speak(before + e.text + Fmt(", %d of %d", row + 1, (int)menu.size())); }
static void AddItems(std::vector<Entry>& m, Il2CppObject* col) {
    for (auto o : Items(col)) {
        if (!o || ClassName(o).find("EmptyInteractable") != std::string::npos || !CallBool(o, "get_IsVisible", true)) continue;
        if (ClassName(o).find("ConstructionItem") != std::string::npos && !Bool(o, "_hasOptionSet", true)) continue;
        Entry e; e.vm = o; e.h = gchandle_new(o, true); m.push_back(e);
    }
}
static Entry SubMenu(const char* name, std::vector<Entry> m) { Entry e; e.text = Fmt("%s, %d entries", name, (int)m.size()); e.isSub = true; e.sub = std::move(m); return e; }
// Wargear and building upgrades: each slot with what can go into it. A double slot holds two more.
static void AddSlotOptions(std::vector<Entry>& g, Il2CppObject* slot, int depth) {
    if (!slot || depth > 2) return; std::vector<Entry> o; Il2CppObject* opts = Method(object_get_class(slot), "get_UpgradeItems", 0) ? CallName(slot, "get_UpgradeItems") : nullptr; AddItems(o, opts);
    Log("SLOT " + ClassName(slot) + Fmt(" options %d", (int)o.size()));
    if (o.empty() && !Method(object_get_class(slot), "get_FirstSlot", 0)) { Entry e; e.vm = slot; e.h = gchandle_new(slot, true); g.push_back(e); } for (auto& x : o) g.push_back(std::move(x));
    for (const char* n : { "get_FirstSlot", "get_SecondSlot", "get_LeftSlot", "get_RightSlot", "get_UpperSlot", "get_LowerSlot", "get_TopSlot", "get_BottomSlot" }) if (Method(object_get_class(slot), n, 0)) AddSlotOptions(g, CallName(slot, n), depth + 1);
}
static bool IsAbilitySlot(Il2CppObject* s) { return CallBool(s, "get_IsAbility") && !CallBool(s, "get_IsEmpty"); }
static void AddAuto(std::vector<Entry>& m, Il2CppObject* o);
static void AddSlots(std::vector<Entry>& m, Il2CppObject* col, const char* name) {
    for (auto s : Items(col)) if (s && IsAbilitySlot(s)) { Entry e; e.vm = s; e.h = gchandle_new(s, true); m.push_back(e); AddAuto(m, s); }
    std::vector<Entry> g; for (auto s : Items(col)) if (s && !IsAbilitySlot(s) && ClassName(s).find("EmptyInteractable") == std::string::npos && CallBool(s, "get_IsVisible", true)) AddSlotOptions(g, s, 0);
    if (!g.empty()) m.push_back(SubMenu(name, std::move(g)));
}
static Entry Act(const std::string& text, std::function<void()> f) { Entry e; e.text = text; e.act = f; return e; }
// Abilities that can go on by themselves (reinforcing, above all): the game's right click on the button.
static Il2CppObject* AutoActor(Il2CppObject* o) {
    if (!o || !Method(object_get_class(o), "AlternativeExecute", 0)) return nullptr; std::string k = ClassName(o);
    if (k.find("UnitSkillViewModel") != std::string::npos) { auto order = (Il2CppObject*)Ref(o, "_activeOrder"); if (!order || ClassName(order).find("ExecuteAbilityOrder") == std::string::npos || !CallBool(order, "HasAlternativeExecute")) return nullptr; return Ref(order, "_abilityActor") ? order : nullptr; }
    if (k.find("UpgradeSlotItem") == std::string::npos || !Field(object_get_class(o), "_ability")) return nullptr;
    auto ab = (Il2CppObject*)Ref(o, "_ability"); if (!AliveObj(ab)) return nullptr; auto info = (Il2CppObject*)Ref(ab, "AutoAbilityInfo"); if (!AliveObj(info)) return nullptr;
    return (Il2CppObject*)Ref(o, Field(object_get_class(o), "_abilityActor") ? "_abilityActor" : "<AbilityActor>k__BackingField");
}
static void AutoAnswer(Il2CppObject* o, void* h, std::string n, bool was, int tries) {
    Later(50, [=] { Il2CppObject* b = AutoActor(o); bool is = b && CallBool(b, "IsAutoExecuting"); if (is == was && tries > 0) { AutoAnswer(o, h, n, was, tries - 1); return; } Free(h); Speak(is == was ? n + ", automatic can't be changed now" : n + (is ? ", automatic on" : ", automatic off")); });
}
static void AddAuto(std::vector<Entry>& m, Il2CppObject* o) {
    if (!AutoActor(o)) return; Entry e; e.h = gchandle_new(o, true); e.stay = true;
    auto name = [o] { std::string t, s, d, co, mi, er; ReadHelp(o, t, s, d, co, mi, er); return t; };
    e.say = [o, name] { Il2CppObject* a = AutoActor(o); return name() + ", automatic " + (a && CallBool(a, "IsAutoExecuting") ? "on, Enter turns it off" : "off, Enter turns it on"); };
    e.act = [o, name] {
        Il2CppObject* a = AutoActor(o); if (!a) { Speak("Not possible now"); return; } bool was = CallBool(a, "IsAutoExecuting"); std::string n = name(); CallName(o, "AlternativeExecute"); Log("AUTO " + n + (was ? " off" : " on"));
        void* h = Hold(o); AutoAnswer(o, h, n, was, 24);
    };
    m.push_back(std::move(e));
}
static void AddSkills(std::vector<Entry>& m, Il2CppObject* col) { AddItems(m, col); for (auto o : Items(col)) if (o && CallBool(o, "get_IsVisible", true)) AddAuto(m, o); }
// A dictionary's entries: hash, next, key, value.
static void EachEntry(Il2CppObject* dict, int stride, int valueAt, std::function<void(int, BYTE*)> f) {
    if (!dict) return; int n = Int(dict, "_count"); auto a = (Il2CppArray*)Ref(dict, "_entries"); if (!a || n <= 0 || n > 256) return; if (n > (int)a->length) n = (int)a->length;
    for (int k = 0; k < n; k++) { BYTE* e = (BYTE*)a->data + (size_t)k * stride; if (*(int*)(e + 4) >= -1) f(*(int*)(e + 8), e + valueAt); }
}
// The unit card: what the game's card, its little icons and their help show of a unit or building.
static std::string InfoText(int id) {
    if (IsPlace(id)) { auto m = placeMore.find(id); return m == placeMore.end() || m->second.empty() ? NameOf(id) : m->second; }
    if (!Known(id)) return "It is not visible any more";
    int type = TypeOfEnt(id), slot = SlotOf(id); std::string ident = Ident(id), s = Describe(id, type, slot, ident, false), role = RoleOfIdent(ident); bool mine = slot == c.me, near_ = mine || InSight(id);
    if (!role.empty() && Lower(s).find(Lower(role)) == std::string::npos) s += ", " + role;
    if (near_ && (mine || Ally(slot))) if (Il2CppObject* rs = CallName(c.view, "get_ResourceSystemActor")) {   // what a point or generator brings in: the game counts by the second and shows it by the minute
        Il2CppObject* pa = nullptr; if (BoolOf(CallName(rs, "TryGetResourceProducer", { &id, &pa })) && pa) EachEntry((Il2CppObject*)Ref(pa, "ResourceIncome"), 16, 12, [&](int k, BYTE* v) { float f = *(float*)v; if (std::isfinite(f) && f > 0.001f) s += Fmt(", brings %.0f ", f * 60) + ResName(k) + " a minute"; });
    }
    auto card = (Il2CppObject*)CallName(Panel(), "get_InfoCardModule"); bool main = card && Int(card, "_mainSelectionEntityId", -1) == id; std::string tipText, damage;
    if (near_) {
        int dm = 0; if (BoolOf(CallName(c.combat, "HasDamageModel", { &id, &dm }))) {
            float mx = 0, h = 0, am = 0, ac = 0; auto get = [&](const char* n) { Il2CppObject* r = CallName(c.combat, n, { &dm }); float f = r ? *(float*)object_unbox(r) : 0; return std::isfinite(f) ? f : 0; };
            h = get("GetHealth"); mx = get("GetMaxHealth"); ac = get("GetArmourOfContempt"); am = get("GetMaxArmourOfContempt");
            bool plain = mx < 500000; if (mx > 0 && plain) s += Fmt(", health %.0f of %.0f", ceilf(h), mx); if (am > 0) s += Fmt(", armour of contempt %.0f of %.0f", ceilf(ac), am);
            if (!main && plain) { float ar = get("GetArmor"), sv = get("GetInvulnerabilitySave"), ap = 0; s += Fmt(", armour %d", (int)ar); if (BoolOf(CallName(c.unit, "TryGetArmorPenetration", { &id, &ap })) && std::isfinite(ap) && ap > 0) s += Fmt(ap == (int)ap ? ", armour penetration %.0f" : ", armour penetration %.1f", ap); if (sv > 0) s += Fmt(", invulnerable save %.0f percent", sv * 100); }
        }
        if (main) for (auto o : Items(CallName(card, "get_StatusEffects"))) {   // the numbers as the card has them
            if (!o) continue; std::string k = ClassName(o), v = Method(object_get_class(o), "get_StatValue", 0) ? CleanText(CallStr(o, "get_StatValue")) : ""; std::string t = Field(object_get_class(o), "_tooltipTitle") ? CleanText(Str((Il2CppString*)Ref(o, "_tooltipTitle"))) : ""; if (LooksLikeId(t)) t = Loc(t); if (t.empty()) t = CleanText(CallStr(o, "get_ToolTipTitle"));
            if (k.find(".StatusEffectViewModel") != std::string::npos) { int y = CallInt(o, "get_Type", -1); static const char* n[] = { "armour", "armour penetration", "invulnerable save" }; s += std::string(", ") + (y >= 0 && y < 3 ? n[y] : t.c_str()) + " " + v + (y == 2 && v.find('%') == std::string::npos ? " percent" : ""); Log("CARD " + k + " " + t + " " + v); }
            else if (k.find("UnitCount") == std::string::npos && k.find("AttachHero") == std::string::npos && !t.empty() && CallBool(o, "get_IsVisible", true)) s += ", " + t + (v.empty() ? "" : " " + v);
        }
        int n = 0, mx = 0; if (type == 0 && BoolOf(CallName(c.unit, "TryGetUnitCount", { &id, &n, &mx })) && mx > 1) s += Fmt(", %d of %d models", n, mx);
        if (Il2CppObject* vs = CallName(c.view, "get_VeterancySystemActor")) { Il2CppObject* va = nullptr; if (BoolOf(CallName(vs, "TryGetActor", { &id, &va })) && va) { std::string r = main && CallBool(card, "get_HasVeterancy") ? CleanText(CallStr(card, "get_VeterancyRank")) : ""; s += ", veterancy " + (r.empty() ? Fmt("%d", CallInt(va, "get_CurrentLevel")) : r); float need = CallFloat(va, "get_MaxNextLevelExperience"), have = CallFloat(va, "get_AccumulatedExperience"); if (mine && CallBool(va, "get_HasNextLevel") && need > 0) s += Fmt(", experience %.0f of %.0f", have, need); } }
        int at_ = 0; if (type == 0 && BoolOf(CallName(c.unit, "TryGetAttachedUnitEntityId", { &id, &at_ })) && at_ > 0 && Exists(at_)) s += ", " + NameOf(at_) + " attached"; else if (type == 0 && BoolOf(CallName(c.unit, "TryGetAttachedToUnitEntityId", { &id, &at_ })) && at_ > 0 && Exists(at_)) s += ", attached to " + NameOf(at_);
        std::string gear; if (type == 0 || mine) if (Il2CppObject* us = CallName(c.view, "get_UpgradeSystemActor")) { Il2CppObject* ua = nullptr; if (BoolOf(CallName(us, "TryGetUpgradeOptionsActor", { &id, &ua })) && ua) EachEntry((Il2CppObject*)Ref(ua, "_upgradeSlotDictionary"), 24, 16, [&](int, BYTE* v) { auto o = *(Il2CppObject**)v; if (!o) return; std::string u = Str((Il2CppString*)Ref(o, "SlottedUpgrade")); if (u.empty()) return; std::string nm = NameOfIdent(u); if (!nm.empty()) gear += (gear.empty() ? "" : ", ") + nm; }); }
        if (!gear.empty()) s += ". Equipped: " + gear;
        if (type == 0) if (Il2CppObject* tip = Tip()) {   // the card's own tooltip, shown and taken away in one go
            static MethodInfo* show = MethodT(object_get_class(tip), "ShowToolTip", { "System.Int32" }); void* a[] = { &id };
            if (show) { Call(show, tip, a); damage = ValueLines(CallName(tip, "get_ValueLineViewModels")); tipText = Plain(CleanText(CallStr(tip, "get_Description"))); bool no = false; CallName(tip, "HideToolTip", { &no }); }
            if (!damage.empty()) s += ". Damage against " + damage;
        }
    }
    std::string bullets = main ? Plain(CleanText(CallStr(card, "get_EntityBulletPoints"))) : "", desc = main ? Plain(CleanText(CallStr(card, "get_EntityDescription"))) : "";
    if (LooksLikeId(desc)) desc = Loc(desc); if (LooksLikeId(bullets)) bullets = Loc(bullets); if (desc.empty()) desc = Plain(Loc(ident + "_description")); if (desc.empty()) desc = tipText;
    if (!bullets.empty()) s += ". " + bullets; if (!desc.empty() && desc != bullets) s += ". " + desc;
    return s;
}
static int MainSelected() { auto s = Selected(); int m = CallInt(c.sel, "get_MainSelection", -1); if (std::find(s.begin(), s.end(), m) != s.end()) return m; return s.empty() ? -1 : s[0]; }
static void SayInfo(int id) { std::string t = InfoText(id); Log("INFO " + t); Speak(t); }
static void AddGlobal(std::vector<Entry>& m) {
    std::vector<Entry> b, s, r; if (Il2CppObject* f = CallName(Panel(), "get_FactionConstruction")) AddItems(b, CallName(f, "get_ConstructionItems"));
    if (Il2CppObject* p = CallName(Panel(), "get_ReserveProductionModule")) AddItems(r, CallName(p, "get_ReserveProductionUnits"));
    if (Il2CppObject* t = CallName(Panel(), "get_StratagemModule")) AddItems(s, CallName(t, "get_Skills"));
    if (!b.empty()) m.push_back(SubMenu("Build", std::move(b))); if (!s.empty()) m.push_back(SubMenu("Stratagems", std::move(s))); if (!r.empty()) m.push_back(SubMenu("Reserve production", std::move(r)));
    std::vector<Entry> d; if (Il2CppObject* u = CallName(c.hud, "get_ReserveUnitCardModule")) AddItems(d, CallName(u, "get_ReserveUnits")); if (!d.empty()) m.push_back(SubMenu("Units in reserve", std::move(d)));
}
static bool SelectionIsUnits(); static bool SelectionIsBuildings();
static void AddSelection(std::vector<Entry>& m) {
    bool units = SelectionIsUnits(), builds = SelectionIsBuildings();   // the panel can still show the last selection
    Il2CppObject* prod = units ? nullptr : CallName(Panel(), "get_ProductionModule");
    if (prod && !CallBool(prod, "get_IsVisible")) prod = nullptr;   // its buttons are those of the last building
    if (prod) AddItems(m, CallName(prod, "get_ProductionUnits"));
    if (builds) if (Il2CppObject* r = CallName(Panel(), "get_RestorationModule")) if (CallBool(r, "get_Active")) { std::vector<Entry> q; AddItems(q, CallName(r, "get_ProductionUnits")); if (!q.empty()) m.push_back(SubMenu("Restoration", std::move(q))); }
    if (Il2CppObject* p = builds ? nullptr : CallName(Panel(), "get_Construction")) AddItems(m, CallName(p, "get_ConstructionItems"));
    if (!units) if (Il2CppObject* p = CallName(Panel(), "get_ResearchModule")) if (CallBool(p, "get_IsVisible")) AddItems(m, CallName(p, "get_ResearchItems"));
    if (!builds) if (Il2CppObject* g = CallName(Panel(), "get_UnitActionGridModule")) if (CallBool(g, "get_IsFittingEntityType")) {
        AddSkills(m, CallName(g, "get_Skills"));
        if (Il2CppObject* u = CallName(g, "get_UpgradeModule")) for (const char* sec : { "get_MainUpgradeSection", "get_SecondaryUpgradeSection" }) if (Il2CppObject* x = CallName(u, sec)) AddSlots(m, CallName(x, "get_UpgradeSlotItems"), "Wargear");
        if (Il2CppObject* st = CallName(g, "get_StanceModule")) if (CallBool(st, "get_IsVisible")) for (const char* s : { "get_AggressiveCombatStance", "get_DefensiveCombatStance", "get_HoldPositionCombatStance", "get_CombatStyle" }) if (Il2CppObject* o = CallName(st, s)) if (CallBool(o, "get_IsVisible", true)) { Entry e; e.vm = o; e.h = gchandle_new(o, true); m.push_back(e); }
        if (Il2CppObject* o = CallName(g, "get_AttachHeroButton")) if (CallBool(o, "get_IsVisible")) { Entry e; e.vm = o; e.h = gchandle_new(o, true); m.push_back(e); }
    }
    if (!units) if (Il2CppObject* g = CallName(Panel(), "get_StructureActionGridModule")) if (CallBool(g, "get_IsFittingEntityType")) {
        AddSkills(m, CallName(g, "get_Skills")); if (Il2CppObject* u = CallName(g, "get_StructureUpgradeModule")) AddSlots(m, CallName(u, "get_UpgradeSlotItems"), "Upgrades");
    }
    if (Il2CppObject* p = prod) { std::vector<Entry> q; if (Il2CppObject* mp = CallName(p, "get_MainProductionUnit")) if (CallBool(p, "get_IsQueueVisible") && CallBool(mp, "get_IsVisible")) { Entry e; e.vm = mp; e.h = gchandle_new(mp, true); q.push_back(e); } AddItems(q, CallName(p, "get_InProductionUnits")); if (!q.empty()) { int n = (int)q.size(); Entry e = SubMenu("Queue", std::move(q)); e.text = Fmt("Queue, %d, Enter opens it, there Enter on one cancels it", n); m.push_back(std::move(e)); } }
}
static void OpenMenu(std::vector<Entry> m, const std::string& title) {
    CloseMenu(); if (m.empty()) { Speak(title + ". Nothing to do"); return; }
    menu = std::move(m); row = 0; open_ = true; menuTitle = title; Log("MENU " + title + Fmt(", %d entries", (int)menu.size())); SayRow(title + ". ");
}
static bool Targeting(const std::string& n) { return n == "ConstructionPlacementInputMode" || n == "UnitAttackMoveInputMode" || n == "PlaceRallyPointInputMode" || n == "DeployReserveInputMode" || n.find("AbilityTarget") != std::string::npos || (n.find("Ability") != std::string::npos && n.find("Aid") == std::string::npos) || n.find("Stratagem") != std::string::npos; }
static std::string ShortName(Il2CppObject* m) { std::string n = ClassName(m); size_t p = n.rfind('.'); return p == std::string::npos ? n : n.substr(p + 1); }
// The mode that waits for a place or a target. The current mode is usually a bundle of several.
static Il2CppObject* FindMode(Il2CppObject* m, int depth) {
    if (!m || depth > 4) return nullptr; std::string n = ShortName(m);
    if (n.find("Compound") != std::string::npos) { for (auto k : Array(Ref(m, "_modes"))) if (Il2CppObject* f = FindMode(k, depth + 1)) return f; return nullptr; }
    return Targeting(n) && CallBool(m, "get_Active", true) ? m : nullptr;
}
static Il2CppObject* Outer() { Il2CppObject* bi = CallName(c.battle, "get_BattleInput"); return bi ? CallName(bi, "get_CurrentInputMode") : nullptr; }
static Il2CppObject* Mode() { return FindMode(Outer(), 0); }
static std::string ModeName() { Il2CppObject* m = Mode(); return m ? ShortName(m) : "none"; }
static bool Placing() { return Targeting(ModeName()) && ModeName().find("Construction") != std::string::npos; }
static void CancelMode(); static std::string ModeName(); static bool Targeting(const std::string& n);
// A click for an order that waits for a place. When the game does not take it, the order is dropped: left
// waiting, it would swallow the next one.
static void ClickOn(int id, V2 p, const std::string& said) {
    std::string was = ModeName();
    if (id > 0 && !Known(id)) { if (Targeting(was)) CancelMode(); Speak("It is not visible any more"); return; }
    LookAt(id > 0 && Exists(id) ? Floor(id, p) : V3{ p.x, 0, p.y }, [said, was] { Click(false); if (!said.empty()) Speak(said);
        if (Targeting(was)) Later(700, [was, said] { if (ModeName() == was) { Log("NOT TAKEN " + was); CancelMode(); Speak("Not possible there: " + said); } }); });
}
// Reserves land next to the picked thing: the ground around it is tried until the game takes one place.
static void DeployNear(int id, V2 p, const std::string& name, int k = 0) {
    V2 q = p; if (k > 0) { float r = k <= 6 ? 8.0f : 14.0f, a = k * 1.0472f + (k > 6 ? 0.5f : 0); q = { p.x + r * cosf(a), p.y + r * sinf(a) }; }
    LookAt({ q.x, 0, q.y }, [=] { Later(150, [=] { Click(false); Later(450, [=] {
        if (ModeName() != "DeployReserveInputMode") { Log(Fmt("DEPLOYED on try %d", k + 1)); Speak(name + " deployed"); return; }
        if (k >= 12) { awaiting = true; awaitName = name; awaitUntil = GetTickCount() + 120000; Speak(name + " can't land there. Pick another place, or Escape"); return; }
        DeployNear(id, p, name, k + 1); }); }); });
}
static bool IsReserve(Il2CppObject* vm) { return Method(object_get_class(vm), "DeployReserve", 0) != nullptr; }
static bool wasProduction, wasUpgrade; static Il2CppObject* PlaceMode();
static void FindSpots();
// Attaching (a commander to a squad): the squads the game would take are a list of their own, the nearest first.
// Page Up, Page Down, Tab and Shift+Tab go through it, Enter attaches, Escape cancels.
static bool attaching; static std::vector<int> attachTo; static int attachAt_, attachWho;
static Il2CppObject* AttachMode() {
    Il2CppObject* m = Mode(); if (!m || ShortName(m) != "AbilityTargetInputMode") return nullptr; if (Bool(m, "_isAttachment")) return m;
    Il2CppObject* g = CallName(Panel(), "get_UnitActionGridModule"); Il2CppObject* b = g ? CallName(g, "get_AttachHeroButton") : nullptr; void* a = b ? Ref(b, "_attachAbility") : nullptr; return a && a == Ref(m, "_abilityActor") ? m : nullptr;
}
static bool Coupled(int id, int* with = nullptr) {   // part of an attached pair already
    for (const char* f : { "TryGetAttachedUnitEntityId", "TryGetAttachedToUnitEntityId" }) { int x = 0; if (BoolOf(CallName(c.unit, f, { &id, &x })) && x > 0) { if (with) *with = x; return true; } } return false;
}
// The tags of the target, as the game's own cursor asks for them: none of the forbidden ones, one of the wanted ones.
static bool TagsFit(Il2CppObject* mode, int id) {
    static Il2CppClass* k = Class("KingArt.BattleLib.Data", "UnitSimulationData"); static MethodInfo *find = Method(k, "TryGetEntry", 2), *has = Method(k, "HasTagType", 1); if (!find || !has) return true;
    std::string ident = Ident(id); Il2CppObject* data = nullptr; void* a[] = { string_new(ident.c_str()), &data }; if (!BoolOf(Call(find, nullptr, a)) || !data) { Log("ATTACH no data on " + ident); return true; }
    auto any = [&](const char* f, bool& filled) { filled = false; for (auto t : List((Il2CppObject*)Ref(mode, f))) { Il2CppObject* type = t ? CallName(t, "get_Type") : nullptr; if (!type) continue; filled = true; void* b[] = { type }; if (BoolOf(Call(has, data, b))) return true; } return false; };
    bool filled; if (any("_invalidTags", filled)) return false; bool ok = any("_validTags", filled); return ok || !filled;
}
static void FindAttach(Il2CppObject* mode) {
    int keep = attachAt_ >= 0 && attachAt_ < (int)attachTo.size() ? attachTo[attachAt_] : -1; attachTo.clear(); V2 from = base; Pos(attachWho, from);
    for (int id : OwnUnits(true)) { V2 p; if (id != attachWho && !Coupled(id) && Pos(id, p) && TagsFit(mode, id)) attachTo.push_back(id); }
    std::sort(attachTo.begin(), attachTo.end(), [from](int a, int b) { V2 p{}, q{}; Pos(a, p); Pos(b, q); return Dist(p, from) < Dist(q, from); });
    auto k = std::find(attachTo.begin(), attachTo.end(), keep); attachAt_ = k == attachTo.end() ? (keep < 0 ? 0 : std::max(0, std::min(attachAt_, (int)attachTo.size() - 1))) : (int)(k - attachTo.begin());
}
static void SayAttach(const std::string& before) {
    int id = attachTo[attachAt_]; V2 p{}, from = base; Pos(id, p); Pos(attachWho, from); pick = id; pickPos = p; pickPoint = false;
    Speak(before + Describe(id, TypeOfEnt(id), SlotOf(id), Ident(id), false) + Fmt(", %.0f away ", Dist(p, from)) + Direction(from, p) + Fmt(", %d of %d", attachAt_ + 1, (int)attachTo.size()));
}
static void StartAttach(const std::string& name, Il2CppObject* mode) {
    auto actor = (Il2CppObject*)Ref(mode, "_abilityActor"); attachWho = actor ? CallInt(actor, "get_OwnerEntityId", -1) : -1; if (attachWho <= 0 || !Exists(attachWho)) attachWho = MainSelected(); FindBase(); attachTo.clear(); attachAt_ = 0; FindAttach(mode);
    if (attachTo.empty()) { CancelMode(); Log("ATTACH nothing fits"); Speak("You have no unit that " + NameOf(attachWho) + " can attach to"); return; }
    attaching = awaiting = true; awaitName = name; awaitUntil = GetTickCount() + 120000; Log(Fmt("ATTACH %d to choose from", (int)attachTo.size())); SayAttach(name + " " + NameOf(attachWho) + " to: ");
}
static void AttachStep(int dir) {
    Il2CppObject* m = AttachMode(); if (!m) { attaching = awaiting = false; Speak("Attaching is over"); return; }
    FindAttach(m); if (attachTo.empty()) { attaching = awaiting = false; CancelMode(); Speak("No unit to attach to any more"); return; }
    int n = (int)attachTo.size(); attachAt_ = (attachAt_ + dir + n) % n; SayAttach("");
}
static void WatchAttach(int who, int to, std::string a, std::string b, int tries) {   // heard when they are together: the commander walks there first
    Later(250, [=] { int with = 0; if ((Exists(who) && Coupled(who, &with) && with == to) || (Exists(to) && Coupled(to, &with) && with == who)) { Log("ATTACHED"); SpeakAlert(a + " attached to " + b); return; } if (tries > 0 && Exists(who) && Exists(to)) WatchAttach(who, to, a, b, tries - 1); else Log("ATTACH not seen"); });
}
static void AttachNow() {
    Il2CppObject* m = AttachMode(); int who = attachWho, to = attachAt_ < (int)attachTo.size() ? attachTo[attachAt_] : -1; attaching = awaiting = false;
    if (!m) { Speak("Attaching is over"); return; }
    if (to <= 0 || !Exists(to) || Hollow(to)) { CancelMode(); Speak("That unit is gone"); return; }
    std::string a = NameOf(who), b = NameOf(to); CallName(m, "ExecuteAbility", { &to }); bool sent = !callFailed, yes = true;
    if (!sent) { if (BYTE* x = (BYTE*)FieldPtr(m, "_executingAbility")) *x = 0; V2 p{}; Pos(to, p); Log("ATTACH by the mouse"); ClickOn(to, p, a + " going to " + b); WatchAttach(who, to, a, b, 240); return; }   // the mouse does the same
    CallName(c.battle, "ResetInputMode", { &yes });   // what the game's own click does
    Log("ATTACH " + a + " to " + b);
    Speak(a + " going to " + b); WatchAttach(who, to, a, b, 240);
}
static void AfterPress(const std::string& name, int tid, V2 tp, bool has) {
    std::string m = ModeName(); Log("PRESSED " + name + ", mode " + m);
    if (!Targeting(m) || wasProduction || wasUpgrade) { Speak(name + (wasProduction || wasUpgrade ? ", ordered" : "")); return; }
    if (Il2CppObject* am = AttachMode()) { StartAttach(name, am); return; }
    if (m.find("Construction") != std::string::npos) { awaiting = true; awaitName = name; awaitUntil = GetTickCount() + 120000; FindSpots(); return; }
    if (has && m == "UnitAttackMoveInputMode") { AttackMove(tp); CancelMode(); Speak(name); return; }
    if (has && m == "DeployReserveInputMode") { DeployNear(tid, tp, name); return; }
    if (has) { ClickOn(tid, tp, name + ", " + (tid > 0 && Exists(tid) ? Labelled(tid) : std::string("there"))); return; }
    awaiting = true; awaitName = name; awaitUntil = GetTickCount() + 120000; Speak(name + ". Pick a place with the scanner and press Enter");
}
// What the game made of an order: said when it is there, and why when it never comes.
static void Answer(std::function<std::string()> there, std::function<std::string()> not_, int tries = 50) { Later(20, [=] { std::string s = there(); if (!s.empty()) { Speak(s); return; } if (tries > 0) Answer(there, not_, tries - 1); else { s = not_(); Log("ANSWER " + s); Speak(s); } }); }
static std::string NotTaken(Il2CppObject* vm, const std::string& name) { std::string t, s, d, co, mi, er; ReadHelp(vm, t, s, d, co, mi, er); return Usable(vm) && mi.empty() ? name + " was not taken by the game" : name + " can't be made: " + WhyNot(vm, name, er, mi); }
static bool Usable_(const std::string& t) { return t.find("was not taken") != std::string::npos; }
static bool AnswerOrder(Il2CppObject* vm, const std::string& name) {
    std::string kn = ClassName(vm); Il2CppClass* k = object_get_class(vm); int e = Field(k, "_entityId") ? Int(vm, "_entityId", -1) : -1; void* h = Hold(vm); auto no = [vm, h, name] { std::string s = NotTaken(vm, name); Free(h); return s; };
    if (kn.find("ProductionUnitsViewModel") != std::string::npos && kn.find("InProduction") == std::string::npos) {
        if (e <= 0) e = Int(CallName(Panel(), "get_ProductionModule"), "_currentlySelectedStructureEntityId", -1); if (e <= 0) { Free(h); return false; }
        static int wantE, want; static DWORD wantAt; int now = (int)QueueOf(e).size(); DWORD t = GetTickCount(); want = (wantE == e && t - wantAt < 700 && want >= now ? want : now) + 1; wantE = e; wantAt = t; int goal = want; std::string id = CallStr(vm, "get_Identifier");
        Answer([e, goal, name, id, h]() -> std::string { auto q = QueueOf(e); if ((int)q.size() < goal) return ""; Free(h); int same = 0; for (auto& w : q) if (w.ident == id) same++; return name + (q.size() == 1 ? std::string(", started") : Fmt(", %d in queue", (int)q.size()) + (same != (int)q.size() ? Fmt(", %d of them this", same) : std::string())); }, [e, id, name, no] { int n = 0; for (auto& w : QueueOf(e)) if (w.ident == id) n++; if (n) { std::string t = no(); return Usable_(t) ? name + Fmt(", %d in queue", n) : t; } return no(); }); return true;
    }
    if (kn.find("ResearchItemViewModel") != std::string::npos && e > 0) { std::string id = CallStr(vm, "get_ResearchIdentifier"); Answer([e, id, name, h]() -> std::string { auto v = ResearchOf(e); for (int i = 0; i < (int)v.size(); i++) if (v[i].ident == id) { Free(h); return i ? name + Fmt(", waiting, number %d in line", i + 1) : name + Fmt(", researching, %.0f seconds", v[i].seconds); } return ""; }, no); return true; }
    if (kn.find("Upgrade") != std::string::npos && Method(k, "get_UpgradeIdentifier", 0) && e > 0) { std::string id = CallStr(vm, "get_UpgradeIdentifier"); Answer([e, id, name, h]() -> std::string { for (auto& w : UpgradesOf(e)) if (w.ident == id) { Free(h); return name + Fmt(", being made, %.0f seconds", w.seconds); } return ""; }, [vm, h, name, e, id] { if (!Exists(e) || Bool(vm, "_isCompleted") || Bool(vm, "_slottedUpgrade")) { Free(h); return name + ", done"; } std::string s = NotTaken(vm, name); Free(h); return s; }); return true; }
    Free(h); return false;
}
static void RefreshQueue(const std::string& said) {   // after a cancel: the queue as it is now
    if (!open_ || menu.empty() || !menu[0].vm || ClassName(menu[0].vm).find("InProduction") == std::string::npos) { Speak(said); return; }
    Il2CppObject* p = CallName(Panel(), "get_ProductionModule"); std::vector<Entry> q; if (p) { if (Il2CppObject* mp = CallName(p, "get_MainProductionUnit")) if (CallBool(p, "get_IsQueueVisible") && CallBool(mp, "get_IsVisible")) { Entry e; e.vm = mp; e.h = gchandle_new(mp, true); q.push_back(e); } AddItems(q, CallName(p, "get_InProductionUnits")); }
    if (q.empty()) { CloseMenu(); Speak(said + ". The queue is empty"); return; }
    FreeMenu(menu); menu = std::move(q); row = std::min(row, (int)menu.size() - 1); if (!parents.empty()) parents.back()[parentAt.back()].text = Fmt("Queue, %d, Enter opens it, there Enter on one cancels it", (int)menu.size()); SayRow(said + ". ");
}
static void PressItem(Entry e) {
    std::string name = e.more.substr(0, e.more.find(". ")); std::string k = ClassName(e.vm);
    bool working = Field(object_get_class(e.vm), "_upgradeProgressActor") && Ref(e.vm, "_upgradeProgressActor") != nullptr;
    if (!working && !Usable(e.vm) && !Method(object_get_class(e.vm), "CancelReserve", 0) && k.find("InProduction") == std::string::npos && k.find("Queue") == std::string::npos) { std::string t, s, d, co, mi, er; if (!IsReserve(e.vm) && !Method(object_get_class(e.vm), "CancelReserve", 0)) ReadHelp(e.vm, t, s, d, co, mi, er); bool busy = false; std::string st = StateOf(e.vm, busy); if (!busy) { Speak("Can't: " + WhyNot(e.vm, name, er, mi) + ". " + name); return; } if (st.find("cancels") == std::string::npos) { Speak(name + st); return; } }
    if (Method(object_get_class(e.vm), "CancelReserve", 0)) { std::string now = CleanText(CallStr(e.vm, "get_ToolTipTitle")); if (LooksLikeId(now)) now = Loc(now); CloseMenu(); if (now != name) { Speak(name + " is not being produced any more"); return; } CallName(e.vm, "CancelReserve"); Speak(name + ", cancelled"); return; }
    wasProduction = k.find("Production") != std::string::npos; wasUpgrade = k.find("UpgradeItem") != std::string::npos || k.find("StructureUpgrade") != std::string::npos || k.find("Research") != std::string::npos; Log("PRESS " + k);
    if (CallBool(e.vm, "get_IsHoldToExecute")) {   // the game wants its key held (Demolish): Enter twice instead
        if (confirmName != name) { confirmName = name; Speak(name + ". Press Enter again to do it"); return; }
        confirmName.clear(); bool down = true, handled = false; CallName(e.vm, "OnHotKeyPressed", { &down, &handled }); float t = CallFloat(e.vm, "get_HoldTime", 1.5f);
        Il2CppObject* vm = e.vm; void* hh = Hold(vm); Later((DWORD)(t * 1000) + 400, [vm, hh, name] { bool up = false, hd = false; CallName(vm, "OnHotKeyPressed", { &up, &hd }); Free(hh); CloseMenu(); Speak(name); }); return;
    }
    if (Targeting(ModeName())) CancelMode(); bool yes = true, no = false; int tid = target; V2 tp = targetPos; bool has = haveTarget;
    Il2CppClass* kl = object_get_class(e.vm);
    if (k.find("InProduction") != std::string::npos || k.find("QueueUnit") != std::string::npos) {   // the queue moves up by itself: never cancel another unit than the one that was read
        Fill(e); if (e.more != name || !CallBool(e.vm, "get_IsVisible", true)) { RefreshQueue("That one is not in the queue any more"); return; }
        int id = Int(CallName(Panel(), "get_ProductionModule"), "_currentlySelectedStructureEntityId", -1), before = id > 0 ? (int)QueueOf(id).size() : 0; CallName(e.vm, Method(kl, "CancelProduction", 0) ? "CancelProduction" : "Execute"); Log("CANCEL in queue " + name);
        struct W { static void On(int id, int before, std::string name, int tries) { Later(25, [=] { if (tries > 0 && id > 0 && (int)QueueOf(id).size() >= before) { On(id, before, name, tries - 1); return; } Later(40, [name] { RefreshQueue(name + " cancelled"); }); }); } }; W::On(id, before, name, 30); return; }
    bool researching = k.find("ResearchItem") != std::string::npos && Ref(e.vm, "_actor") != nullptr;
    if (working || researching) {   // pressing it again by accident must not throw it away
        if (confirmName != name + "|cancel") { confirmName = name + "|cancel"; bool busy = false; std::string st = StateOf(e.vm, busy); size_t p = st.find(", Enter twice"); if (p != std::string::npos) st.resize(p); Speak(name + st + ". Press Enter again to cancel it"); return; }
        confirmName.clear();
    }
    if (IsReserve(e.vm)) CallName(e.vm, "DeployReserve"); else if (Method(kl, "ProduceUnit", 0)) CallName(e.vm, "ProduceUnit"); else if (Method(kl, "OnClick", 0)) CallName(e.vm, "OnClick"); else if (Method(kl, "Execute", 0) && Method(kl, "Execute", 0) != Method(Class("KingArt.UI.ViewModels", "BaseInteractableViewModel"), "Execute", 0)) CallName(e.vm, "Execute"); else if (Method(kl, "OnHotKeyPressed", 2)) CallName(e.vm, "OnHotKeyPressed", { &yes, &no });
    else if (Method(kl, "Execute", 0)) CallName(e.vm, "Execute");
    else { Log("ERROR no press for " + k); Speak("That can't be pressed"); return; }
    if (k.find("CombatStyle") != std::string::npos) { Il2CppObject* vm = e.vm; void* hh = Hold(vm); Later(250, [vm, hh] { std::string t, s, d, co, mi, er; ReadHelp(vm, t, s, d, co, mi, er); Free(hh); Speak(t); }); return; }
    if (working || researching) { Speak(name + ", cancelled"); return; }
    if (!IsReserve(e.vm) && AnswerOrder(e.vm, name)) return;
    Later(60, [=] { AfterPress(name, tid, tp, has); });
}
// A key of the game's own (T reinforces, Y attack moves): what it does now, or why it can't.
static void HotkeySay(WPARAM vk) {
    if (vk < 'A' || vk > 'Z' || Selected().empty()) return; std::string want(1, (char)vk); std::vector<Il2CppObject*> all; bool units = SelectionIsUnits();
    auto take = [&](Il2CppObject* col) { for (auto o : Items(col)) if (o) all.push_back(o); };
    if (Il2CppObject* g = CallName(Panel(), units ? "get_UnitActionGridModule" : "get_StructureActionGridModule")) if (CallBool(g, "get_IsFittingEntityType")) {
        take(CallName(g, "get_Skills"));
        if (Il2CppObject* u = units ? CallName(g, "get_UpgradeModule") : CallName(g, "get_StructureUpgradeModule")) { if (units) { for (const char* sec : { "get_MainUpgradeSection", "get_SecondaryUpgradeSection" }) if (Il2CppObject* x = CallName(u, sec)) take(CallName(x, "get_UpgradeSlotItems")); } else take(CallName(u, "get_UpgradeSlotItems")); }
        if (Il2CppObject* o = units ? CallName(g, "get_AttachHeroButton") : nullptr) all.push_back(o);
    }
    if (!units) if (Il2CppObject* p = CallName(Panel(), "get_ProductionModule")) if (CallBool(p, "get_IsVisible")) take(CallName(p, "get_ProductionUnits"));
    if (!units) if (Il2CppObject* p = CallName(Panel(), "get_ResearchModule")) if (CallBool(p, "get_IsVisible")) take(CallName(p, "get_ResearchItems"));
    for (auto o : all) {
        if (ClassName(o).find("EmptyInteractable") != std::string::npos || !CallBool(o, "get_IsVisible", true)) continue; Il2CppObject* ci = CallName(o, "get_ControlsInfo"); if (!ci) continue;
        if (CleanText(CallStr(ci, "get_PrimaryKey")) != want || !CleanText(CallStr(ci, "get_SecondaryKey")).empty()) continue;
        std::string t, sub_, d, co, mi, er; ReadHelp(o, t, sub_, d, co, mi, er); if (t.empty()) return; if (er == t + " unavailable") er.clear(); bool ok = Usable(o), made = ClassName(o).find("ProductionUnit") != std::string::npos;
        Log("HOTKEY " + want + " " + t); { bool going = false; StateOf(o, going); std::string kn = ClassName(o); if (going && !Bool(o, "_isCompleted") && ((kn.find("ResearchItem") != std::string::npos && Ref(o, "_actor")) || (kn.find("StructureUpgrade") != std::string::npos && Ref(o, "_upgradeProgressActor")))) { Speak(t + ", cancelled. The same key starts it again"); return; } }   // what the game does with its key then
        if (!ok) { bool busy = false; std::string st = StateOf(o, busy); Speak(busy ? t + st : t + " can't: " + WhyNot(o, t, er, mi)); return; } if (!AnswerOrder(o, t)) Speak(t);
        if (ok && !made) Later(130, [t] { if (Targeting(ModeName()) && !awaiting) { wasProduction = wasUpgrade = false; AfterPress(t, -1, { 0, 0 }, false); } }); return;
    }
}
// A building the game waits to have placed, begun with the game's own keys or its build menu.
static void NoticePlacing() {
    static DWORD since; DWORD now = GetTickCount(); Il2CppObject* mode = PlaceMode(); if (!mode) { since = 0; return; } if (!since) since = now; if (since == 1 || now - since < 400) return; since = 1; if (awaiting) return;   // the mod's own menus and keys get there first
    std::string n; if (auto d = (Il2CppObject*)Ref(mode, "_structureData")) n = NameOfIdent(CallStr(d, "get_Identifier"));
    awaiting = true; awaitName = n.empty() ? "the building" : n; awaitUntil = GetTickCount() + 120000; FindSpots();
}
static void Choose() {
    if (row < 0 || row >= (int)menu.size()) return; Entry& e = menu[row];
    if (e.isSub) { parents.push_back(std::move(menu)); parentAt.push_back(row); std::vector<Entry> s = std::move(parents.back()[row].sub); menu = std::move(s); row = 0; SayRow(); return; }
    if (e.act) { auto f = e.act; if (!e.stay) CloseMenu(); f(); return; }
    Fill(e); Entry copy = e; copy.h = Hold(e.vm);
    bool keep = !Usable(e.vm) || ClassName(e.vm).find("StructureUpgrade") != std::string::npos || CallBool(e.vm, "get_IsHoldToExecute") || ClassName(e.vm).find("Production") != std::string::npos || ClassName(e.vm).find("Research") != std::string::npos;
    if (!keep) CloseMenu();
    PressItem(copy); void* h = copy.h; Later(1500, [h] { Free(h); });
    if (keep && open_) menu[row].text.clear();
}
static void Back() {
    if (parents.empty()) { CloseMenu(); Speak("Closed"); return; }
    std::vector<Entry> s = std::move(menu); menu = std::move(parents.back()); row = parentAt.back(); menu[row].sub = std::move(s); parents.pop_back(); parentAt.pop_back(); SayRow();
}
static int NearestSquad(V2 p) { int best = -1; float bd = 1e9f; for (int id : OwnUnits(false)) { V2 q; if (!Pos(id, q)) continue; float d = Dist(p, q); if (d < bd) { bd = d; best = id; } } return best; }
static bool SelectionIsUnits() { for (int id : Selected()) if (TypeOfEnt(id) == 0 && SlotOf(id) == c.me) return true; return false; }
static bool SelectionIsBuildings() { auto s = Selected(); if (s.empty()) return false; for (int id : s) if (TypeOfEnt(id) != 2 || SlotOf(id) != c.me) return false; return true; }
static void SelectionMenu(std::vector<Entry> extra = {}) { haveTarget = false; target = -1; std::vector<Entry> m; AddSelection(m); AddGlobal(m);
    if (int id = MainSelected(); id > 0) {
        if (TypeOfEnt(id) == 0 && SlotOf(id) == c.me) {   // what the game does on a double click, on the whole map
            std::string ident = Ident(id); std::vector<int> same, had = Selected(); int in = 0; for (int u : OwnUnits(true)) if (Ident(u) == ident) { same.push_back(u); if (std::find(had.begin(), had.end(), u) != had.end()) in++; }
            if (in < (int)same.size()) m.push_back(Act(Fmt("Select all %d ", (int)same.size()) + NameOf(id), [same] { std::vector<int> v; for (int u : same) if (Exists(u)) v.push_back(u); Select(v, true); WhenSelected(v, [v] { Speak(Summary(v)); }); }));
        }
        m.push_back(Act("Information on " + Labelled(id), [id] { SayInfo(id); }));
    }
    for (auto& e : extra) m.push_back(std::move(e)); auto s = Selected(); std::string title = s.size() == 1 ? Labelled(s[0]) : Who(s); if (int id = MainSelected(); id > 0 && SlotOf(id) == c.me && (s.size() == 1 || TypeOfEnt(id) == 2)) { std::string w = WorkWords(id); if (!w.empty()) title += ", " + w; else if (TypeOfEnt(id) == 2 && BoolOf(CallName(CallName(c.view, "get_ProductionSystemActor"), "IsProducer", { &id }))) title += ", nothing in queue"; }
    OpenMenu(std::move(m), title); }
static void WorkMenu() {
    std::vector<std::pair<std::string, int>> busy, idle, squads; FindBase(); std::vector<int> ids = Selectable(); std::vector<std::pair<float, int>> own; for (int id : ids) { V2 p; if (SlotOf(id) == c.me && (TypeOfEnt(id) == 2 || TypeOfEnt(id) == 0) && !Hollow(id) && Pos(id, p)) own.push_back({ Dist(p, base), id }); } std::sort(own.begin(), own.end());
    Il2CppObject* prod = CallName(c.view, "get_ProductionSystemActor");
    for (auto& o : own) { int id = o.second, t = TypeOfEnt(id); std::string w = WorkWords(id); V2 p; Pos(id, p); std::string where = Fmt(", %.0f ", o.first) + Direction(base, p); if (o.first < 1.5f) where = ", at your base"; if (!w.empty()) (t == 2 ? busy : squads).push_back({ Labelled(id) + ": " + w + where, id }); else if (t == 2 && prod && BoolOf(CallName(prod, "IsProducer", { &id }))) idle.push_back({ Labelled(id) + ", nothing in queue" + where, id }); }
    std::vector<Entry> m; for (auto* l : { &busy, &squads, &idle }) for (auto& x : *l) { int id = x.second; m.push_back(Act(x.first, [id] { if (!Exists(id)) { Speak("It is gone"); return; } Select({ id }, true); WhenSelected({ id }, [] { SelectionMenu(); }); })); }
    haveTarget = false; target = -1; scanContext = false; OpenMenu(std::move(m), m.empty() && busy.empty() && idle.empty() && squads.empty() ? "You have no production" : Fmt("Production, %d busy, %d idle", (int)(busy.size() + squads.size()), (int)idle.size()));
}
static void GlobalMenu() { haveTarget = false; target = -1; std::vector<Entry> m; AddGlobal(m); OpenMenu(std::move(m), "Nothing selected"); }

// ---------- \ (below Backspace): the build menu, for every faction ----------
// Where buildings come from a worker (Orks and the like), the worker nearest to the scanner's pick, or else to the
// middle of the screen, is selected and its buildings are listed; what the faction builds without one follows.
// Enter begins placing, as in the other menus (Ctrl+Down for the clear spots, Enter places).
static std::vector<int> Builders() {
    std::vector<int> v; Il2CppObject* b = CallName(c.hud, "get_BuildingButton"); if (!b) return v;
    for (int id : Ints((Il2CppObject*)Ref(b, "_constructorEntityIds"))) if (id > 0 && Exists(id) && SlotOf(id) == c.me && !Hollow(id) && !BoolOf(CallName(c.unit, "IsInReserve", { &id }))) v.push_back(id);
    return v;
}
static std::string BuildIdent(Il2CppObject* vm) { return vm && Method(object_get_class(vm), "get_Identifier", 0) ? CallStr(vm, "get_Identifier") : ""; }
static void AddFactionBuild(std::vector<Entry>& m) {   // the faction's own buildings, those the worker has already left out
    std::set<std::string> have; for (auto& e : m) { std::string i = BuildIdent(e.vm); if (!i.empty()) have.insert(i); }
    std::vector<Entry> f; if (Il2CppObject* fc = CallName(Panel(), "get_FactionConstruction")) AddItems(f, CallName(fc, "get_ConstructionItems"));
    for (auto& e : f) { std::string i = BuildIdent(e.vm); if (!i.empty() && have.count(i)) { if (e.h) gchandle_free(e.h); continue; } m.push_back(std::move(e)); }
}
static void OpenBuild(int worker, int tries) {
    std::vector<Entry> m; if (worker > 0) if (Il2CppObject* p = CallName(Panel(), "get_Construction")) AddItems(m, CallName(p, "get_ConstructionItems"));
    if (worker > 0 && m.empty() && tries > 0) { Later(40, [worker, tries] { OpenBuild(worker, tries - 1); }); return; }   // the panel fills its buttons a moment after the selection
    AddFactionBuild(m); haveTarget = false; target = -1; Log(Fmt("BUILD menu, worker %d, %d buildings", worker, (int)m.size()));
    if (m.empty()) { Speak(worker > 0 ? Labelled(worker) + " has nothing to build" : std::string("Nothing to build, and no worker")); return; }
    OpenMenu(std::move(m), worker > 0 ? "Build with " + Labelled(worker) : std::string("Build"));
}
static void BuildKey() {
    if (open_) CloseMenu(); auto ws = Builders(); FindBase();
    V2 from{}; bool have = false; float h = 0; for (int id : ws) { V2 p; if (Pos(id, p)) { h = Floor(id, p).y; break; } }
    if (scanContext && pick > 0) { Repick(); from = pickPos; have = true; }
    if (!have) have = CentreGround(h, from);
    if (!have && haveBase) { from = base; have = true; }
    int best = -1; float bd = 0; for (int id : ws) { V2 p; if (!Pos(id, p)) continue; float d = have ? Dist(p, from) : 0; if (best < 0 || d < bd) { bd = d; best = id; } }
    Log(Fmt("BUILD key, %d workers, nearest %d", (int)ws.size(), best));
    if (best < 0) { OpenBuild(-1, 0); return; }
    auto s = Selected(); if (s.size() == 1 && s[0] == best) { OpenBuild(best, 10); return; }
    Select({ best }, true); WhenSelected({ best }, [best] { OpenBuild(best, 10); });
}

// ---------- Shift+Up / Shift+Down: the map's start positions ----------
// Every place a player can start on this map, from the scenario's playable battle slots (what the lobby's map shows):
// yours first, then the nearest to it. The camera and the mouse go there. Who starts at the others is not told.
struct Start { V2 pos; int slot; };
static std::vector<Start> starts; static int startAt = -1; static bool startsRead, flipStarts = true;   // the scenario's y is the map's z negated, as the simulation's
static Il2CppObject* Scenario() { Il2CppObject* s = CallName(c.game, "get_ScenarioConfig"); if (!s) { static MethodInfo* m = Method(Class("KingArt.BattleLib", "Battle"), "get_ScenarioConfig", 0); s = m ? Call(m, nullptr) : nullptr; } return s; }
static std::vector<std::pair<int, V2>> SlotStarts(Il2CppObject* scen) {
    std::vector<std::pair<int, V2>> v; Il2CppObject* bs = scen ? CallName(scen, "get_BattleSlotsConfig") : nullptr; if (!bs) return v;
    for (auto cfg : List(CallName(bs, "GetPlayableBattleSlotConfigs"))) {
        if (!cfg) continue; Il2CppObject* r = CallName(cfg, "get_CameraStartPosition"); if (!r) continue; V2 p = *(V2*)object_unbox(r);
        if (!std::isfinite(p.x) || !std::isfinite(p.y) || (p.x == 0 && p.y == 0)) continue; v.push_back({ IntOf(CallName(cfg, "get_BattleSlotId")), p });
    }
    return v;
}
static void LogAllStarts() {   // once a session: every map the game offers, to check that each has its start positions
    static bool done; if (done) return; done = true;
    Il2CppObject* cs = (Il2CppObject*)Ref(c.game, "_configService"); if (!cs) { Log("STARTS no config service"); return; }
    auto all = List((Il2CppObject*)Ref(cs, "_availableScenarioConfigs")); int none = 0;
    for (auto sc : all) { if (!sc) continue; auto v = SlotStarts(sc); if (v.empty()) none++; std::string l; for (auto& s : v) l += Fmt(" %d:%.0f,%.0f", s.first, s.second.x, s.second.y); Log("STARTS MAP " + CallStr(sc, "get_Identifier") + Fmt(", type %d, %d starts:", CallInt(sc, "get_ScenarioType", -1), (int)v.size()) + l); }
    Log(Fmt("STARTS MAPS %d, %d of them without start positions", (int)all.size(), none));
}
static void ReadStarts() {
    starts.clear(); startAt = -1; startsRead = true; FindBase(); LogAllStarts();
    Il2CppObject* scen = Scenario(); auto v = SlotStarts(scen); if (v.empty()) { Log(scen ? "STARTS none in the scenario" : "STARTS no scenario"); return; }
    V2 mine{}; bool own = false; for (auto& s : v) if (s.first == c.me) { mine = s.second; own = true; }
    if (own && haveBase && !baseIsSquad) { float a = Dist({ mine.x, -mine.y }, base), b = Dist(mine, base); flipStarts = a <= b; Log(Fmt("STARTS yours is %.0f from your base turned round, %.0f as it is", a, b)); }   // which way round: yours is at your base
    for (auto& s : v) { V2 p = flipStarts ? V2{ s.second.x, -s.second.y } : s.second; Start* same = nullptr; for (auto& q : starts) if (Dist(q.pos, p) < 5) same = &q; if (same) { if (s.first == c.me) same->slot = c.me; continue; } starts.push_back({ p, s.first }); }
    V2 from = own ? (flipStarts ? V2{ mine.x, -mine.y } : mine) : haveBase ? base : starts[0].pos;
    std::stable_sort(starts.begin(), starts.end(), [&](const Start& a, const Start& b) { bool ma = a.slot == c.me, mb = b.slot == c.me; if (ma != mb) return ma; return Dist(a.pos, from) < Dist(b.pos, from); });
    if (!starts.empty() && starts[0].slot == c.me) startAt = 0;   // the camera starts at yours: the first Shift+Down goes on to the next
    std::string l; for (auto& s : starts) l += Fmt(" slot %d at %.0f,%.0f;", s.slot, s.pos.x, s.pos.y); Log(Fmt("STARTS %d, %s:", (int)starts.size(), CallStr(scen, "get_Identifier").c_str()) + l);
}
static void StartKey(int dir) {
    if (open_) CloseMenu(); if (!startsRead) ReadStarts();
    if (starts.empty()) { Speak("No start positions on this map"); return; }
    int n = (int)starts.size(); startAt = startAt < 0 ? (dir > 0 ? 0 : n - 1) : (startAt + dir + n) % n; Start s = starts[startAt]; FindBase();
    V2 from = haveBase ? base : starts[0].pos; float d = Dist(from, s.pos); std::string say = Fmt("Start %d of %d", startAt + 1, n);
    if (s.slot == c.me) say += ", yours"; else if (d >= 2) say += Fmt(", %.0f ", d) + Direction(from, s.pos) + (haveBase && !baseIsSquad ? " of your base" : "");
    float h = 0; for (int id : Selectable()) { V2 p; if (SlotOf(id) == c.me && TypeOfEnt(id) == 2 && Pos(id, p)) { h = Floor(id, p).y; break; } }
    scanContext = false; LookAt({ s.pos.x, h, s.pos.y }); Speak(say); Log(Fmt("START %d of %d, slot %d", startAt + 1, n, s.slot));
}
static void Orders(std::vector<Entry>& m, int id, V2 p, bool enemy, bool point) {
    if (SelectionIsUnits()) {
        std::string who = Who(Selected());
        if (enemy) m.push_back(Act("Attack, with " + who + ", the default order", [id] { if (!Known(id)) { Speak("It is not visible any more"); return; } Attack(id); Speak("Attacking " + Labelled(id)); }));
        m.push_back(Act("Move here, " + who + (enemy || point ? "" : ", the default order"), [p, who] { Move(p); Speak(who + " moving"); }));
        m.push_back(Act("Attack move here, " + who, [p, who] { AttackMove(p); Speak(who + " attack moving"); }));
    }
    bool makers = SelectionIsBuildings(); if (makers) for (int b : Selected()) if (!LabelOf(b).empty()) makers = false;
    if (makers) m.push_back(Act("Set rally point here, " + Summary(Selected()), [p] { Rally(p); Speak("Rally point set"); }));
}
// Your point: selected, and its menu opened: the upgrades first, each with what it gives.
static void OwnPointMenu(int id, V2 p) {
    std::vector<int> had; if (SelectionIsUnits()) for (int u : Selected()) if (TypeOfEnt(u) == 0 && SlotOf(u) == c.me) had.push_back(u);
    Select({ id }, true); Log("SELECT POINT"); WhenSelected({ id }, [id, p, had] {
        target = id; targetPos = p; haveTarget = true; std::vector<Entry> m; int ups = 0;
        if (Il2CppObject* g = CallName(Panel(), "get_StructureActionGridModule")) {
            if (Il2CppObject* u = CallName(g, "get_StructureUpgradeModule")) for (auto o : Items(CallName(u, "get_UpgradeSlotItems"))) if (o && ClassName(o).find("EmptyInteractable") == std::string::npos && CallBool(o, "get_IsVisible", true)) AddSlotOptions(m, o, 0);
            ups = (int)m.size(); AddSkills(m, CallName(g, "get_Skills"));
        }
        if (Il2CppObject* prod = CallName(Panel(), "get_ProductionModule")) if (CallBool(prod, "get_IsVisible")) AddItems(m, CallName(prod, "get_ProductionUnits"));
        if (!had.empty()) {
            std::string who = Who(had); auto with = [had](std::function<void()> f) { std::vector<int> v; for (int u : had) if (Exists(u)) v.push_back(u); if (v.empty()) { Speak("They are gone"); return; } Select(v, true); WhenSelected(v, f); };
            m.push_back(Act("Move here, " + who, [with, p, who] { with([p, who] { Move(p); Speak(who + " moving"); }); })); m.push_back(Act("Attack move here, " + who, [with, p, who] { with([p, who] { AttackMove(p); Speak(who + " attack moving"); }); }));
        }
        std::vector<Entry> b; if (Il2CppObject* f = CallName(Panel(), "get_FactionConstruction")) AddItems(b, CallName(f, "get_ConstructionItems")); if (!b.empty()) m.push_back(SubMenu("Build near it", std::move(b)));
        m.push_back(Act("Information", [id] { SayInfo(id); }));
        std::vector<Entry> st; if (Il2CppObject* t = CallName(Panel(), "get_StratagemModule")) AddItems(st, CallName(t, "get_Skills")); if (!st.empty()) m.push_back(SubMenu("Stratagems here", std::move(st)));
        std::string title = Describe(id, TypeOfEnt(id), SlotOf(id), Ident(id), false), gives = GivesText(id); if (!gives.empty()) title += ", " + gives; if (!ups) title += ", no upgrades";
        OpenMenu(std::move(m), title); });
}
static void PickMenu() {
    Repick(); int id = pick; V2 p; int had = -1; for (auto& f : results) if (f.id == id) had = f.slot;
    if (!pickPoint && had != c.me && !Known(id)) { Speak("It is not visible any more"); scanContext = false; return; }
    if (IsPlace(id) && placeless.count(id)) { SayInfo(id); return; }
    if (!Exists(id) || !Pos(id, p)) { Speak("It is gone"); pick = -1; return; }
    int slot = SlotOf(id), type = TypeOfEnt(id); std::string ident = Ident(id); bool point = PointIdent(ident), mine = slot == c.me && !point;
    if (mine) {   // your unit or building: select it and open its actions
        std::vector<int> had_; if (SelectionIsUnits()) had_ = Selected(); if (std::find(had_.begin(), had_.end(), id) != had_.end()) had_.clear();
        Select({ id }, true); Log("SELECT " + NameOf(id)); WhenSelected({ id }, [id, had_] {
            std::vector<Entry> extra;   // garrisons, reviving and the like are the game's right click with squads selected
            if (!had_.empty() && TypeOfEnt(id) == 0) extra.push_back(Act("Select it together with " + Who(had_), [id, had_] { std::vector<int> v; for (int u : had_) if (Exists(u)) v.push_back(u); v.push_back(id); Select(v, true); WhenSelected(v, [v] { Speak(Summary(v)); }); }));
            else if (!had_.empty()) extra.push_back(Act("Send " + Who(had_) + " to it, the game's right click", [id, had_] { Select(had_, true); WhenSelected(had_, [id] { V2 q; if (!Pos(id, q)) { Speak("It is gone"); return; } std::string n = NameOf(id); LookAt(Floor(id, q), [n] { Click(true); Speak("Right click on " + n); }); }); }));
            SelectionMenu(std::move(extra)); }); return;
    }
    if (point && type == 2 && slot == c.me) { OwnPointMenu(id, p); return; }
    target = id; targetPos = p; haveTarget = true; std::vector<Entry> m;
    if (type == 14 && SelectionIsUnits()) m.push_back(Act("Pick it up, with " + Who(Selected()), [id, p] { if (!Known(id)) { Speak("It is not visible any more"); return; } std::string n = NameOf(id); LookAt(Floor(id, p), [n] { Click(true); Speak("Going to pick up " + n); }); }));
    if ((type == 9 || type == 13 || type == 4 || type == 6) && SelectionIsUnits()) {
        m.push_back(Act("Right click on it, with " + Who(Selected()) + ", the game's own", [id, p] { if (!Known(id)) { Speak("It is not visible any more"); return; } std::string n = NameOf(id); LookAt(Floor(id, p), [n] { Click(true); Speak("Right click on " + n); }); }));
        if (type == 9) m.push_back(Act("Attack it, with " + Who(Selected()), [id] { if (!Known(id)) { Speak("It is not visible any more"); return; } Attack(id); Speak("Attacking " + NameOf(id)); }));
    }
    if (IsCover(id)) {
        int best = -1; float bd = 1e9f; for (int u : Selected()) { V2 q; if (TypeOfEnt(u) == 0 && SlotOf(u) == c.me && Pos(u, q) && Dist(p, q) < bd) { bd = Dist(p, q); best = u; } }
        if (best < 0) { best = NearestSquad(p); V2 q; if (best > 0 && Pos(best, q)) bd = Dist(p, q); }
        if (best > 0) { int u = best; m.push_back(Act("Take cover, with " + NameOf(u) + Fmt(", %.0f away", bd), [u, id] { TakeCover(u, id); })); }
    }
    if (point && slot != c.me) {
        if (SelectionIsUnits()) m.push_back(Act("Capture, with " + Who(Selected()), [id] { Capture(id); Speak("Capturing " + Labelled(id)); }));
        int near_ = NearestSquad(p); V2 q; if (near_ > 0 && Pos(near_, q)) m.push_back(Act("Capture, with your nearest squad, " + NameOf(near_) + Fmt(", %.0f away", Dist(p, q)), [near_, id] { Select({ near_ }, true); WhenSelected({ near_ }, [near_, id] { Capture(id); Speak(NameOf(near_) + " capturing " + Labelled(id)); }); }));
    }
    if (point && type == 2 && ident.find("_com_") == std::string::npos && Enemy(slot) && Known(id) && SelectionIsUnits()) m.push_back(Act("Attack the enemy building on it, with " + Who(Selected()), [id] { if (!Known(id)) { Speak("It is not visible any more"); return; } Attack(id); Speak("Attacking " + Labelled(id)); }));
    Orders(m, id, p, Enemy(slot) && !point, point);
    if (!point && Enemy(slot) && !SelectionIsUnits()) {
        int near_ = NearestSquad(p); V2 q; if (near_ > 0 && Pos(near_, q)) m.insert(m.begin(), Act("Attack, with your nearest squad, " + NameOf(near_) + Fmt(", %.0f away", Dist(p, q)), [near_, id] { Select({ near_ }, true); WhenSelected({ near_ }, [near_, id] { if (!Known(id)) { Speak("It is not visible any more"); return; } Attack(id); Speak(NameOf(near_) + " attacking " + Labelled(id)); }); }));
        auto army = OwnUnits(false); if (army.size() > 1 && !m.empty()) m.insert(m.begin() + 1, Act(Fmt("Attack, with your whole army, %d squads", (int)army.size()), [army, id] { Select(army, true); WhenSelected(army, [id] { if (!Known(id)) { Speak("It is not visible any more"); return; } Attack(id); Speak("Army attacking " + Labelled(id)); }); }));
    }
    if (!point && type == 2 && !Enemy(slot) && SelectionIsUnits()) m.push_back(Act("Send " + Who(Selected()) + " to it, the game's right click", [id, p] { std::string n = NameOf(id); LookAt(Floor(id, p), [n] { Click(true); Speak("Right click on " + n); }); }));
    if (point && slot == c.me) { m.insert(m.begin(), Act("Select it and open its actions", [id] { Select({ id }, true); WhenSelected({ id }, [] { SelectionMenu(); }); })); }
    if (IsPlace(id) && SelectionIsUnits()) m.push_back(Act("Right click there, the game's own", [id, p] { LookAt(Floor(id, p), [] { Click(true); Speak("Right click"); }); }));
    if (SelectionIsUnits()) if (Il2CppObject* g = CallName(Panel(), "get_UnitActionGridModule")) {
        if (Il2CppObject* u = CallName(g, "get_UpgradeModule")) for (const char* sec : { "get_MainUpgradeSection", "get_SecondaryUpgradeSection" }) if (Il2CppObject* x = CallName(u, sec)) for (auto o : Items(CallName(x, "get_UpgradeSlotItems"))) if (o && IsAbilitySlot(o)) { Entry e; e.vm = o; e.h = gchandle_new(o, true); m.push_back(e); }
        AddItems(m, CallName(g, "get_Skills"));
    }
    if (point) { std::vector<Entry> b; if (Il2CppObject* f = CallName(Panel(), "get_FactionConstruction")) AddItems(b, CallName(f, "get_ConstructionItems")); if (!b.empty()) m.push_back(SubMenu("Build near it", std::move(b))); }
    m.push_back(Act("Information", [id] { SayInfo(id); }));
    std::vector<Entry> s; if (Il2CppObject* t = CallName(Panel(), "get_StratagemModule")) AddItems(s, CallName(t, "get_Skills")); if (!s.empty()) m.push_back(SubMenu("Stratagems here", std::move(s)));
    std::string title = Describe(id, type, slot, ident, false); if (point) { std::string g = GivesText(id); if (!g.empty()) title += ", " + g; }
    OpenMenu(std::move(m), title + (Enemy(slot) && !SelectionIsUnits() && OwnUnits(false).empty() ? ". You have no army units" : ""));
}

// ---------- placing a building ----------
// The spots are the ones the game would take: its own placement check is asked about places round each of your
// buildings, for the building being placed.
static std::vector<V2> candidates; static size_t candidateAt; static bool searching;
static Il2CppObject* PlaceMode() { Il2CppObject* m = Mode(); return m && ClassName(m).find("ConstructionPlacement") != std::string::npos ? m : nullptr; }
static V2 snapped;
static bool Allowed(Il2CppObject* mode, V2 p) {
    V3 w{ p.x, 0, p.y }; float dt = 0.02f; CallName(mode, "UpdateStructurePlacement", { &w, &dt }); Il2CppObject* sp = Ref(mode, "_structurePlacement"); if (!sp || !CallBool(sp, "get_AllowPlacing")) return false; if (Il2CppObject* s = CallName(sp, "get_StructureSnapPosition")) { snapped = *(V2*)object_unbox(s); snapped.y = -snapped.y; } else snapped = p; return true;
}
// The Adeptus Mechanicus build inside their Noosphere network: the range of their relays. A spot says whether it is in it.
static struct { bool on; float range; int points; } noo;
static Il2CppObject* NooActor() { Il2CppObject* m = PlaceMode(); return m && Method(object_get_class(m), "get_NoosphereNetworkSystemActor", 0) ? CallName(m, "get_NoosphereNetworkSystemActor") : nullptr; }
static void NooSetup() {
    noo = {}; Il2CppObject* m = PlaceMode(); if (!m || !Field(object_get_class(m), "_networkRange")) return;
    noo.range = Float(m, "_networkRange"); noo.points = Int(m, "_networdPoints"); bool any = noo.range > 0 || noo.points > 0;
    if (Il2CppObject* a = any ? nullptr : NooActor()) for (int id : Selectable()) if (TypeOfEnt(id) == 2 && SlotOf(id) == c.me && CallName(a, "GetNetworkRangeProviderActor", { &id })) { any = true; break; }
    noo.on = any; if (any) Log(Fmt("NOOSPHERE placing, range %.0f, points %d", noo.range, noo.points));
}
// 1 in the network, 0 outside it (by: how far beyond its edge), -1 not known. The game's own check first; the edge from its relays.
static int NooInside(V2 p, float& by) {
    by = 0; int inside = -1; static MethodInfo* get = Method(Class("KingArt.BattleLib", "Battle"), "get_NoosphereNetworkSystem", 0);
    if (Il2CppObject* sys = get ? Call(get, nullptr) : nullptr) { static MethodInfo* in = MethodT(object_get_class(sys), "IsInNetwork", { "Vectrics.Vector2D", "KingArt.BattleLib.Factions.BattleSlotId" }); if (in) { V2 s = Sim(p); int me = c.me; void* a[] = { &s, &me }; Il2CppObject* r = Call(in, sys, a); if (r && !callFailed) inside = BoolOf(r) ? 1 : 0; } }
    float edge = 1e9f; bool any = false;
    if (Il2CppObject* act = NooActor()) for (int id : Selectable()) if (TypeOfEnt(id) == 2 && SlotOf(id) == c.me) if (Il2CppObject* r = CallName(act, "GetNetworkRangeProviderActor", { &id })) {
        if (!CallBool(r, "get_IsActive", true)) continue; V2 q; float rg = CallFloat(r, "get_Range"); if (rg <= 0 || !Pos(id, q)) continue; any = true; edge = std::min(edge, Dist(p, q) - rg);
    }
    if (inside < 0 && any) inside = edge <= 0 ? 1 : 0;
    if (inside == 0 && any && edge > 0) by = edge;
    return inside;
}
static std::string NooText(V2 p) {
    if (!noo.on) return ""; float by; int in = NooInside(p, by); if (in < 0) return "";
    if (in) return ", in the Noosphere network"; return by >= 1 ? Fmt(", outside the Noosphere network, %.0f beyond its edge", by) : ", outside the Noosphere network";
}
static std::string NooIntro() {
    if (!noo.on) return ""; std::string s; if (noo.range > 0) s += Fmt(", spreads the Noosphere network %.0f around it", noo.range);
    if (noo.points > 0) s += Fmt(", gives %d Noosphere points inside the network", noo.points); return s;
}
// The Necrons build inside their Scarabified Realm: the circles of scarabs round their buildings. Ctrl+Down only offers
// spots the game's own realm check takes (`ScarabifiedRealmPlacementRule.IsLegal`), and each says whether it is in it.
static struct { bool on; float range, points; std::string ident; } realm; static int realmRefused;
static Il2CppObject* RealmActor() { Il2CppObject* m = PlaceMode(); Il2CppObject* a = m && Method(object_get_class(m), "get_ScarabifiedRealmSystemActor", 0) ? CallName(m, "get_ScarabifiedRealmSystemActor") : nullptr; return a ? a : CallName(c.view, "get_ScarabifiedRealmSystemActor"); }
// Your realm's circles, in the map's coordinates: the actor's StructureAreaOfEffect[] (EntityId, BattleSlotId, Revision, Vector2 Position, Radius...: 32 bytes).
static std::vector<std::pair<V2, float>> RealmCircles() {
    std::vector<std::pair<V2, float>> v; Il2CppObject* a = RealmActor(); if (!a || !Field(object_get_class(a), "_structures")) return v;
    auto arr = (Il2CppArray*)Ref(a, "_structures"); int n = Int(a, "_structureCount"); if (!arr || n <= 0) return v; if (n > (int)arr->length) n = (int)arr->length; if (n > 2000) return v;
    BYTE* d = (BYTE*)arr->data;
    for (int k = 0; k < n; k++) {
        BYTE* e = d + k * 32; int id = *(int*)e, slot = *(int*)(e + 4); V2 p = *(V2*)(e + 12); float r = *(float*)(e + 20);
        if ((slot != c.me && !Ally(slot)) || !std::isfinite(r) || r <= 0 || r > 1000 || !std::isfinite(p.x) || !std::isfinite(p.y)) continue;
        V2 q; if (id > 0 && Exists(id) && Pos(id, q) && Dist({ p.x, -p.y }, q) < Dist(p, q)) p.y = -p.y; else if (!(id > 0 && Exists(id))) p.y = -p.y;   // the building's own place says which way round
        v.push_back({ p, r });
    }
    return v;
}
static void RealmSetup() {
    realm = {}; Il2CppObject* m = PlaceMode(); if (!m) return; bool has = Field(object_get_class(m), "_hasScarabifiedRealm") && Bool(m, "_hasScarabifiedRealm");
    if (has) { realm.range = Float(m, "_scarabifiedRealmRange"); realm.points = Float(m, "_scarabifiedRealmPoints"); }
    if (auto d = (Il2CppObject*)Ref(m, "_structureData")) realm.ident = CallStr(d, "get_Identifier");
    realm.on = has || !RealmCircles().empty(); if (realm.on) Log(Fmt("REALM placing %s, range %.0f, points %.0f, %d circles of yours", realm.ident.c_str(), realm.range, realm.points, (int)RealmCircles().size()));
}
// The game's own rule for this building there: false only when it must be in the realm and is not.
static bool RealmLegal(V2 p) {
    if (!realm.on || realm.ident.empty()) return true; static MethodInfo* m = MethodT(Class("Assets.Code.Gameplay.Construction", "ScarabifiedRealmPlacementRule"), "IsLegal", { "KingArt.GameLib.Game", "System.String", "Vectrics.Vector2D" }); if (!m) return true;
    V2 s = Sim(p); void* a[] = { c.game, string_new(realm.ident.c_str()), &s }; Il2CppObject* r = Call(m, nullptr, a); return !r || callFailed || BoolOf(r);
}
// 1 in the realm, 0 outside it (by: how far beyond its edge), -1 not known.
static int RealmInside(V2 p, float& by) {
    by = 0; int inside = -1;
    if (Il2CppObject* a = RealmActor()) { static MethodInfo* in = MethodT(object_get_class(a), "IsInsideScarabifiedRealm", { "KingArt.BattleLib.Factions.TeamId", "Vectrics.Vector2D", "System.Boolean" }); int team = CallInt(a, "GetLocalTeamId", -1); if (in && team >= 0) { V2 s = Sim(p); bool no = false; void* x[] = { &team, &s, &no }; Il2CppObject* r = Call(in, a, x); if (r && !callFailed) inside = BoolOf(r) ? 1 : 0; } }
    float edge = 1e9f; bool any = false; for (auto& cr : RealmCircles()) { any = true; edge = std::min(edge, Dist(p, cr.first) - cr.second); }
    if (inside < 0 && any) inside = edge <= 0 ? 1 : 0;
    if (inside == 0 && any && edge > 0) by = edge;
    return inside;
}
static std::string RealmText(V2 p) {
    if (!realm.on) return ""; float by; int in = RealmInside(p, by); if (in < 0) return "";
    if (in) return ", in the Scarabified Realm"; return by >= 1 ? Fmt(", outside the Scarabified Realm, %.0f beyond its edge", by) : ", outside the Scarabified Realm";
}
static std::string RealmIntro() { return realm.on && realm.range > 0 ? Fmt(", spreads the Scarabified Realm %.0f around it", realm.range) : ""; }
static V2 spotFrom; static std::string spotNear; static int placed;   // placed one after the other with Shift
// A point or one of your buildings, picked with the scanner just now: the spots round it come first.
static bool NearPick() { return scanContext && pick > 0 && (pickPoint || (Exists(pick) && TypeOfEnt(pick) == 2 && SlotOf(pick) == c.me)); }
static void FindSpots() {
    spots.clear(); spot = -1; candidates.clear(); candidateAt = 0; realmRefused = 0; FindBase(); std::vector<V2> centres; spotFrom = base; spotNear.clear(); if (NearPick()) { Repick(); spotFrom = pickPos; spotNear = Labelled(pick); }
    for (int id : Selectable()) if (TypeOfEnt(id) == 2 && SlotOf(id) == c.me) { V2 p; if (Pos(id, p)) centres.push_back(p); }
    std::sort(centres.begin(), centres.end(), [](V2 a, V2 b) { return Dist(a, spotFrom) < Dist(b, spotFrom); }); if (centres.empty()) centres.push_back(base);
    if (!spotNear.empty()) for (float r : { 8.0f, 11.0f, 14.0f, 18.0f, 22.0f, 26.0f, 32.0f, 40.0f, 50.0f }) for (int k = 0; k < 16; k++) { float a = k * 3.14159265f / 8; candidates.push_back({ spotFrom.x + r * cosf(a), spotFrom.y + r * sinf(a) }); }
    for (auto& ctr : centres) for (float r : { 14.0f, 20.0f, 26.0f, 32.0f, 40.0f, 50.0f }) for (int k = 0; k < 16; k++) { float a = k * 3.14159265f / 8; candidates.push_back({ ctr.x + r * cosf(a), ctr.y + r * sinf(a) }); }
    searching = true; scanContext = false;
    MouseCentre(); placed = 0; NooSetup(); RealmSetup(); Speak("Placing " + awaitName + NooIntro() + RealmIntro() + (spotNear.empty() ? "" : " near " + spotNear) + ". Left bracket places in the middle of the screen, with Shift one after the other. Ctrl Down and Ctrl Up go through the clear spots, Enter places, Escape cancels");
}
static void SpotTick() {
    if (!searching) return; Il2CppObject* m = PlaceMode(); if (!m) { searching = false; return; }
    if (Bool(m, "_loadingPreviewStructure")) return;
    LARGE_INTEGER t0, t1, fq; QueryPerformanceFrequency(&fq); QueryPerformanceCounter(&t0);
    for (int k = 0; k < 10 && (QueryPerformanceCounter(&t1), (t1.QuadPart - t0.QuadPart) * 1000 < 4 * fq.QuadPart) && candidateAt < candidates.size() && spots.size() < 40; k++) { V2 p = candidates[candidateAt++]; bool close = false; for (auto& s : spots) if (Dist(s, p) < 6) close = true; if (close || !Allowed(m, p)) continue; if (Dist(snapped, p) > 25) continue; if (!RealmLegal(snapped)) { realmRefused++; continue; } for (auto& s : spots) if (Dist(s, snapped) < 5) close = true; if (!close) spots.push_back(snapped); }
    if (candidateAt >= candidates.size() || spots.size() >= 40) { searching = false; Log(Fmt("SPOTS %d of %d places", (int)spots.size(), (int)candidateAt) + (realm.on ? Fmt(", %d outside the realm left out", realmRefused) : std::string())); }
}
static void SpotKey(int dir) {
    if (NearPick() && Dist(pickPos, spotFrom) > 1) { FindSpots(); return; }
    scanContext = false;
    if (spots.empty()) { Speak(searching ? "Looking for clear spots" : (spotNear.empty() ? "No clear spot near your buildings" : "No clear spot there") + std::string(realmRefused ? " inside the Scarabified Realm" : "")); return; }
    spot = spot < 0 ? (dir > 0 ? 0 : (int)spots.size() - 1) : (spot + dir + (int)spots.size()) % (int)spots.size();
    V2 p = spots[spot]; LookAt({ p.x, GroundHeight(0), p.y }); Speak(Fmt("Spot %d of %d, %.0f ", spot + 1, (int)spots.size(), Dist(p, spotFrom)) + Direction(spotFrom, p) + (spotNear.empty() ? "" : " of " + spotNear) + NooText(p) + RealmText(p));
}
static int ownBuildings() { int n = 0; for (int id : Selectable()) if (TypeOfEnt(id) == 2 && SlotOf(id) == c.me) n++; return n; }
static V2 LastPlaced(Il2CppObject* m) { V2* p = m ? (V2*)FieldPtr(m, "_lastPlaceStructurePosition") : nullptr; return p ? *p : V2{ 0, 0 }; }
static void PlaceOver(const std::string& say) { awaiting = searching = false; spots.clear(); spot = -1; Log(std::string("PLACED ") + awaitName); Speak(say); }
// What became of the click: the mode ends once the building is ordered; with Shift it goes on, and remembers where it was.
static void PlaceResult(int before, V2 last, bool shift, int tries, std::string where) {
    Later(45, [=] {
        Il2CppObject* m = PlaceMode(); if (!m) { PlaceOver((placed ? Fmt("Placed, %d in all", placed + 1) : std::string("Placed")) + where); return; }
        V2 now = LastPlaced(m); bool done = now.x != last.x || now.y != last.y || ownBuildings() > before;
        if (done) { if (tries > 4 && !shift) { PlaceResult(before, last, shift, 4, where); return; } if (GetAsyncKeyState(VK_SHIFT) < 0 || shift) { placed++; Log(Fmt("PLACED %d with Shift", placed)); Speak(Fmt("Placed %d", placed) + where); } else PlaceOver("Placed" + where); return; }
        if (tries > 0) { PlaceResult(before, last, shift, tries - 1, where); return; }
        Log("PLACED not" + where); Speak("Can't place it here" + where);
    });
}
static void PlaceNow(bool shift = false) {
    searching = false; Later(40, [shift] {   // the search for spots moves the building about: one picture without it
        Il2CppObject* m = PlaceMode(); if (!m) { awaiting = false; Speak("Nothing is being placed"); return; }
        Il2CppObject* sp = Ref(m, "_structurePlacement"); bool ok = sp && CallBool(sp, "get_AllowPlacing"); POINT q; GetCursorPos(&q); Log(Fmt("PLACE at mouse %d,%d, allowed %d%s", q.x, q.y, ok, shift ? ", Shift" : ""));
        V3* pw = (V3*)FieldPtr(m, "_pickedWorldPosition"); std::string where = pw && noo.on ? NooText({ pw->x, pw->z }) : pw && realm.on ? RealmText({ pw->x, pw->z }) : "";
        PlaceResult(ownBuildings(), LastPlaced(m), shift, ok ? 24 : 8, where); Click(false);
    });
}
static void CancelMode() { bool a = false; CallName(c.battle, "ResetInputMode", { &a }); }
static void CancelAwait() {
    attaching = awaiting = false; searching = false; spots.clear(); spot = -1; bool yes = true, no = false; Il2CppObject* m = Mode(); std::string n = ModeName();
    if (m) { for (const char* f : { "CancelBuildingPlacement", "CancelAttackMove", "CancelDeployment", "Cancel" }) if (Method(object_get_class(m), f, 2)) { CallName(m, f, { &yes, &no }); break; } }
    Later(60, [] { if (Targeting(ModeName())) if (Il2CppObject* bi = CallName(c.battle, "ResetInputMode", {})) (void)bi; if (Targeting(ModeName())) { bool a = false; CallName(c.battle, "ResetInputMode", { &a }); } });
    Log("CANCEL " + n); Speak("Cancelled");
}

// ---------- chat ----------
Il2CppObject* BattleChat() { return c.hud && running ? CallName(c.hud, "get_ChatModule") : nullptr; }
static void OpenChat() {   // what the game's own Enter does; Enter itself is the mod's in a match
    Il2CppObject* chat = BattleChat(); if (!chat) { Speak("No chat here"); return; }
    bool yes = true, no = false; CallName(chat, "EnterInput", { &yes, &no }); Log("CHAT opened");
    Later(700, [] { if (!typing) Speak("The chat did not open. It is only there in multiplayer"); });
}

// ---------- keys ----------
static std::map<std::string, std::string> goals; static std::set<std::string> toldMarkers;
static DWORD tabAt; static void ForgetMap() { points.clear(); pointsFrom = GetTickCount(); haveBase = baseFixed = false; }
void StoryReset() { goals.clear(); toldMarkers.clear(); ForgetMap(); }
static void ResetState() { lastHealth.clear(); killedAt.clear(); killTries.clear(); noo = {}; attaching = false; attachTo.clear(); tabAt = 0; inCutscene = false; places.clear(); placeless.clear(); if (markersH) gchandle_free(markersH); markersH = nullptr; markers = nullptr; typing = false; for (void* h : tempHandles) gchandle_free(h); tempHandles.clear(); MouseUp(); pickPoint = false; lastIds.clear(); CloseMenu(); jobs.clear(); results.clear(); cat = -1; at = -1; pick = -1; sub.clear(); awaiting = searching = scanContext = false; spots.clear(); spot = -1; starts.clear(); startAt = -1; startsRead = false; flipStarts = true; realm = {}; }
static volatile int selCountFilter;   // how much is selected, for the keyboard filter
bool BattleWants(WPARAM vk, bool ctrl, bool shift) {   // keys the game must not see (asked from the keyboard filter: no calls into the game here)
    if (!c.hud || !running || typing || MenuOpen()) return false;
    if (vk == VK_PRIOR || vk == VK_NEXT) return true;
    if ((vk == VK_NUMPAD0 || vk == VK_NUMPAD1 || vk == VK_NUMPAD2) && !ctrl && !shift && setTrainerKeys) return true;   // the trainer's keys (Num Lock on)
    if (shift && !ctrl && vk == VK_RETURN) return true;
    if (!ctrl && !shift && (vk == VK_END || vk == VK_RETURN)) return true;
    if (!ctrl && (vk == VK_OEM_4 || vk == VK_OEM_6)) return true;
    if (!ctrl && !shift && vk == VK_OEM_5) return true;   // \ : the build menu
    if (shift && !ctrl && (vk == VK_UP || vk == VK_DOWN)) return true;   // the start positions
    if (ctrl && (vk == VK_F1 || vk == VK_F2 || vk == VK_F3 || vk == VK_F4 || vk == VK_F6 || vk == VK_F8 || vk == VK_F9 || vk == VK_HOME || vk == VK_END)) return true;
    if (open_ && !ctrl && (vk == VK_UP || vk == VK_DOWN || vk == VK_HOME || vk == VK_END || vk == VK_ESCAPE || vk == VK_F1 || vk == VK_F3 || vk == VK_SPACE)) return true;
    if (attaching && awaiting && vk == VK_TAB && !ctrl) return true;
    if (vk == VK_TAB && !ctrl && selCountFilter > 0) return true;   // the mod's own
    if (awaiting && (vk == VK_ESCAPE || (ctrl && (vk == VK_UP || vk == VK_DOWN)))) return true;
    return false;
}
// The game's own list of what is in a group: said at once, before the game has selected it.
static void SayGroup(int g) {
    std::vector<int> ids; bool have = false; EachEntry((Il2CppObject*)Ref(c.sel, "_quickGroupSelectUnits"), 24, 16, [&](int k, BYTE* v) { if (k != g && !(g == 0 && k == 10)) return; have = true; for (int id : Ints(*(Il2CppObject**)v)) if (Exists(id) && !Hollow(id)) ids.push_back(id); });
    if (open_) CloseMenu(); Log(Fmt("GROUP %d, %d in it", g, (int)ids.size()));
    if (ids.empty()) { Speak(Fmt("Group %d is empty", g)); return; }
    quietSelUntil = GetTickCount() + 500; std::string said = Counted(ids); Speak(Fmt("Group %d: ", g) + said);
    Later(300, [g, said] { auto s = Selected(); if (s.empty()) return; std::vector<int> have; for (int id : s) if (!Hollow(id)) have.push_back(id); std::sort(have.begin(), have.end()); std::string is = Counted(have); std::vector<std::string> x, y; auto split = [](const std::string& t) { std::vector<std::string> v; size_t p = 0, q; while ((q = t.find(", ", p)) != std::string::npos) { v.push_back(t.substr(p, q - p)); p = q + 2; } v.push_back(t.substr(p)); std::sort(v.begin(), v.end()); return v; }; if (split(said) != split(is)) { Log(Fmt("GROUP %d is ", g) + is); } });
}
// Tab and Shift+Tab go through the kinds of unit in the selection (through the squads when there is only one kind).
// The game takes a moment over it: the unit it went to is said as soon as it is there, for every press.
static int tabWant;
static bool TabPending() { return tabAt && GetTickCount() - tabAt < 600 && tabWant > 0 && MainSelected() != tabWant; }
static void TabPressed(int dir) {
    std::map<std::string, std::vector<int>> kinds; for (int id : Selected()) if (!Hollow(id) && Exists(id)) kinds[Ident(id)].push_back(id); if (kinds.empty()) return; for (auto& k : kinds) std::sort(k.second.begin(), k.second.end());
    std::vector<std::pair<std::string, std::string>> order; for (auto& k : kinds) { int t = TypeOfEnt(k.second[0]); order.push_back({ std::string(t != 0 ? "2" : SubOf(t, k.first) == "Commanders" ? "0" : "1") + Labelled(k.second[0]), k.first }); } std::sort(order.begin(), order.end());
    int cur = TabPending() ? tabWant : MainSelected(); std::string ci = Ident(cur), say; int to = -1;
    if (order.size() == 1) { auto& v = kinds.begin()->second; int n = (int)v.size(), at_ = (int)(std::find(v.begin(), v.end(), cur) - v.begin()); at_ = at_ >= n ? 0 : (at_ + dir + n) % n; to = v[at_]; say = Labelled(to) + (n > 1 ? Fmt(", %d of %d", at_ + 1, n) : std::string()); }
    else { int n = (int)order.size(), at_ = n; for (int i = 0; i < n; i++) if (order[i].second == ci) at_ = i; at_ = at_ >= n ? 0 : (at_ + dir + n) % n; auto& v = kinds[order[at_].second]; to = v[0]; say = (v.size() > 1 ? Fmt("%d ", (int)v.size()) : std::string()) + Labelled(to); }
    tabWant = to; tabAt = GetTickCount(); if (open_) CloseMenu(); Speak(say); if (to != cur) CallName(c.sel, "SetMainSelection", { &to }); Log("TAB " + say);   // the game's own Tab sends the same
}
static void OpenSelection(int tries = 30) { if (TabPending() && tries > 0) { Later(15, [tries] { OpenSelection(tries - 1); }); return; } if (TabPending()) Log("TAB not taken"); tabAt = 0; WhenPanel([] { if (!Selected().empty()) SelectionMenu(); }); }
void BattleJobs() { if (!c.hud || jobs.empty() || !InBattle()) return; RunJobs(); }
static void TrainerKey(); static void DamageKey(); static void TrainerOff();
bool BattleKey(WPARAM vk, bool ctrl, bool shift) {
    if (typing || MenuOpen() || !InBattle()) return false;
    if (ctrl && !shift) {
        if (vk == VK_HOME || vk == VK_END) { Zoom(vk == VK_HOME); Speak(vk == VK_HOME ? "Zooming in" : "Zooming out"); return true; }
        if (vk == VK_F6) { if (scanContext && pick > 0) { Repick(); SayInfo(pick); } else { int id = MainSelected(); if (id > 0) SayInfo(id); else Speak("Nothing selected"); } return true; }
        if (vk == VK_F2) { static DWORD resAt; static size_t step; DWORD t = GetTickCount(); auto v = ResourceParts(); step = resAt && t - resAt <= 1000 ? (step + 1) % v.size() : 0; resAt = t; Log("RESOURCES " + v[step]); Speak(v[step]); return true; }
        if (vk == VK_F8) { WorkMenu(); return true; }
        if (vk == VK_F9) { if (setTrainerKeys) TrainerKey(); else Speak("The trainer keys are off. Ctrl F1 turns them on"); return true; }
        if (vk == VK_F4) { std::string r = CapsText(); Log("CAPS " + r); Speak(r); return true; }
        if (vk == VK_F3) { auto a = OwnUnits(false); if (a.empty()) { Speak(OwnUnits(true).empty() ? "No army units" : "No army units, only builders"); return true; } Select(a, true); scanContext = false; Speak(Fmt(a.size() == 1 ? "Army, %d squad: " : "Army, %d squads: ", (int)a.size()) + Summary(a)); Log("SELECT ARMY"); return true; }
        if (awaiting && (vk == VK_DOWN || vk == VK_UP)) { if (PlaceMode()) SpotKey(vk == VK_DOWN ? 1 : -1); return true; }
        if (vk >= '0' && vk <= '9') {
            int g = (int)(vk - '0'); std::vector<int> ids;
            if (!scanContext && !lastIds.empty() && GetTickCount() - lastSelectAt < 500) { ids = lastIds; Later(100, [g, ids] { Select(ids, true); WhenSelected(ids, [g] { bool app = false; int gg = g; CallName(c.sel, "AssignSelectedEntitiesToGroup", { &gg, &app }); }); }); }   // the game has not taken the new selection yet
            else if (scanContext && pick > 0 && Exists(pick) && SlotOf(pick) == c.me) { int id = pick; ids = { id }; Later(100, [g, id] { Select({ id }, true); WhenSelected({ id }, [g] { bool app = false; int gg = g; CallName(c.sel, "AssignSelectedEntitiesToGroup", { &gg, &app }); }); }); }
            else for (int id : Selected()) if (SlotOf(id) == c.me) ids.push_back(id);
            if (ids.empty()) Speak("Nothing selected"); else Speak(Fmt("Group %d set: ", g) + Counted(ids)); Log(Fmt("GROUP %d set", g)); scanContext = false; return false;
        }
    }
    if ((vk == VK_NUMPAD0 || vk == VK_NUMPAD1 || vk == VK_NUMPAD2) && !ctrl && !shift && setTrainerKeys) { if (!keyRepeat) { if (vk == VK_NUMPAD1) TrainerKey(); else if (vk == VK_NUMPAD2) DamageKey(); else TrainerOff(); } return true; }
    if (ctrl && shift && vk == VK_F2) { std::string r = ResourcesText() + ". " + ResourcesHelp(); Log("RESOURCES " + r); Speak(r); return true; }
    if (attaching && !awaiting) attaching = false;
    if (attaching && !ctrl) {
        if (vk == VK_TAB) { AttachStep(shift ? -1 : 1); return true; }
        if (!shift && (vk == VK_PRIOR || vk == VK_NEXT)) { AttachStep(vk == VK_NEXT ? 1 : -1); return true; }
        if (!shift && vk == VK_RETURN) { AttachNow(); return true; }
    }
    if (vk == VK_PRIOR || vk == VK_NEXT) {
        attaching = false;   // the scanner's categories: then the order takes what the scanner picks
        if (open_) CloseMenu(); int d = vk == VK_NEXT ? 1 : -1;
        if (ctrl) Category(d); else if (shift) Subcategory(d); else ScanStep(d); return true;
    }
    if (shift && !ctrl && (vk == VK_UP || vk == VK_DOWN)) { StartKey(vk == VK_DOWN ? 1 : -1); return true; }
    if (!ctrl && !shift && vk == VK_OEM_5) { if (!keyRepeat) BuildKey(); return true; }
    if (open_ && !ctrl) {
        int n = (int)menu.size();
        switch (vk) {
        case VK_UP: confirmName.clear(); row = (row + n - 1) % n; SayRow(); return true;
        case VK_DOWN: confirmName.clear(); row = (row + 1) % n; SayRow(); return true;
        case VK_HOME: confirmName.clear(); row = 0; SayRow(); return true;
        case VK_END: confirmName.clear(); row = n - 1; SayRow(); return true;
        case VK_RETURN: case VK_SPACE: Choose(); return true;
        case VK_ESCAPE: Back(); return true;
        case VK_F1: Fill(menu[row]); Speak(menu[row].more.empty() ? "No description" : menu[row].more); return true;
        case VK_F3: menu[row].vm ? (menu[row].text.clear(), SayRow()) : SayRow(); return true;
        }
    }
    if (shift && !ctrl && vk == VK_RETURN) { OpenChat(); return true; }
    if (!ctrl && vk == VK_OEM_4) { Log(shift ? "LEFT CLICK with Shift" : "LEFT CLICK"); if (PlaceMode()) PlaceNow(shift); else { scanContext = false; Click(false); } return true; }   // Shift is held down by the player: the game queues
    if (!ctrl && vk == VK_OEM_6) { Log(shift ? "RIGHT CLICK with Shift" : "RIGHT CLICK"); Click(true); return true; }
    if (vk == VK_TAB && !ctrl) { scanContext = false; if (Selected().empty()) return false; TabPressed(shift ? -1 : 1); return true; }
    if (ctrl || shift) return false;
    if (vk == VK_ESCAPE && awaiting) { CancelAwait(); return true; }
    if (vk == VK_END) { GoTo(); return true; }
    if (vk == VK_RETURN) {
        if (awaiting && (GetTickCount() > awaitUntil || !Targeting(ModeName()))) awaiting = false;
        if (awaiting) {
            if (PlaceMode() && spot >= 0 && !(scanContext && pick > 0)) { PlaceNow(); return true; }
            Repick(); if (pick > 0) { V2 p = pickPos; int id = pick; if (!pickPoint && !Known(id)) { Speak("It is not visible any more. Pick another place, or Escape"); return true; } Pos(id, p); std::string mn = ModeName(); awaiting = PlaceMode() != nullptr; if (mn == "UnitAttackMoveInputMode") { AttackMove(p); CancelMode(); Speak("Attack moving to " + Labelled(id)); } else if (mn == "PlaceRallyPointInputMode") { Rally(p); CancelMode(); Speak("Rally point set at " + Labelled(id)); } else if (PlaceMode()) LookAt(Floor(id, p), [] { PlaceNow(); }); else if (mn == "DeployReserveInputMode") DeployNear(id, p, awaitName); else ClickOn(id, p, awaitName + ", " + Labelled(id)); return true; }
            if (PlaceMode()) { PlaceNow(); return true; }
            Speak("Pick a place with the scanner first"); return true;
        }
        if (scanContext && pick > 0) { PickMenu(); return true; }
        if (!Selected().empty()) { if (TabPending()) OpenSelection(); else SelectionMenu(); return true; }
        GlobalMenu(); return true;
    }
    if (vk >= '0' && vk <= '9') { SayGroup((int)(vk - '0')); scanContext = false; return false; }
    if (!open_ && !awaiting && !keyRepeat) HotkeySay(vk);
    if (vk == VK_OEM_COMMA || vk == VK_OEM_PERIOD || vk == VK_HOME) scanContext = false;
    return false;
}

// ---------- the story: objectives, the tutorial's pointers, cutscenes ----------
// What is said in the story is heard from the actors; the lines are kept for Ctrl+F7.
static std::vector<std::string> lines; static int lineAt = -1; static DWORD lineKey;
void AddLine(const std::string& s) { if (s.empty() || (!lines.empty() && lines.back() == s)) return; lines.push_back(s); if (lines.size() > 60) lines.erase(lines.begin()); lineAt = -1; }
void NoteLine(Il2CppObject* module) {
    if (!module || !CallBool(module, "get_IsVisible", true)) return; std::string who = CleanText(CallStr(module, "get_ActorName")), l = CleanText(CallStr(module, "get_DialogLine"));
    if (Method(object_get_class(module), "get_MainDialogEntries", 0)) for (auto e : Items(CallName(module, "get_MainDialogEntries"))) if (e) { who = CleanText(CallStr(e, "get_ActorName")); l = CleanText(CallStr(e, "get_DialogLine")); }
    if (l.empty() || LooksLikeId(l)) return; if (LooksLikeId(who)) { static std::map<std::string, std::string> known; auto k = known.find(who); if (k == known.end()) { std::string n = c.loca ? Loc(who) : ""; if (n.empty()) { std::string shown = CleanText(CallStr(module, "get_ActorName")); n = LooksLikeId(shown) ? "" : shown; } if (c.loca) known[who] = n; who = n; } else who = k->second; }
    std::string s = (who.empty() ? "" : who + ": ") + l; if (!lines.empty() && lines.back() == s) return; AddLine(s); Log("LINE " + s);
}
void SayLine(bool forward) {
    if (lines.empty()) { Speak("Nothing has been said"); return; } DWORD now = GetTickCount(); int n = (int)lines.size();
    if (lineAt < 0 || now - lineKey > 15000) lineAt = n - 1; else lineAt = forward ? std::min(n - 1, lineAt + 1) : std::max(0, lineAt - 1); lineKey = now; Speak(lines[lineAt]);
}
static void StoryTick() {
    static DWORD next; DWORD now = GetTickCount(); if (now < next) return; next = now + 200;
    static DWORD lookAt_; if (now >= lookAt_) {
        Il2CppObject* vm = nullptr; std::map<std::string, Il2CppObject*> w; bool listed = ShownWindows(w) && (w.count("InGameHudViewModel") || w.count("InGameSequenceHUDViewModel"));
        static bool said; if (!said) { said = true; std::string l; for (auto& x : w) l += " " + x.first; Log(std::string(listed ? "WINDOWS" : "WINDOWS not usable:") + l); }
        if (listed) { auto f = w.find("DynamicTutorialMarkerViewModel"); if (f != w.end()) vm = f->second; } else { auto v = AllOfType(Class("Assets.Code.UI.com.kingart.dow.ui.Views", "DynamicTutorialMarkerView")); for (auto o : v) if (AliveObj(o)) vm = CallName(o, "get_ViewModel"); }
        if (vm != markers) { if (markersH) gchandle_free(markersH); markers = vm; markersH = vm ? gchandle_new(vm, true) : nullptr; Log(vm ? "MARKERS found" : "MARKERS none"); }
        DWORD t = GetTickCount(); lookAt_ = t + (listed ? 600 : std::max<DWORD>(1500, (t - now) * 200));
    }
    static DWORD sceneAt; static Il2CppObject* sceneView; static void* sceneH; if (inCutscene && sceneView && !AliveObj(sceneView)) sceneAt = 0; if (now >= sceneAt) {
        bool is = false; std::map<std::string, Il2CppObject*> w; bool listed = ShownWindows(w) && (w.count("InGameHudViewModel") || w.count("InGameSequenceHUDViewModel"));
        if (listed) { auto f = w.find("InGameSequenceHUDViewModel"); if (f != w.end()) { is = true; NoteLine(CallName(f->second, "get_DialogModule")); } }
        else for (auto o : AllOfType(Class("Assets.Code.UI.com.kingart.dow.ui.Views", "InGameSequenceHUDView"))) if (AliveObj(o)) { is = true; if (o != sceneView) { if (sceneH) gchandle_free(sceneH); sceneView = o; sceneH = gchandle_new(o, true); } NoteLine(CallName(CallName(o, "get_ViewModel"), "get_DialogModule")); }
        if (!is && sceneH) { gchandle_free(sceneH); sceneH = nullptr; sceneView = nullptr; } if (is != inCutscene) { inCutscene = is; Log(is ? "CUTSCENE" : "CUTSCENE over"); if (is) { if (open_) CloseMenu(); awaiting = searching = false; spots.clear(); spot = -1; } Speak(is ? "Cutscene, Escape skips it" : "Cutscene over", false); }
        DWORD t = GetTickCount(); sceneAt = t + (listed ? 100 : std::max<DWORD>(600, (t - now) * 200));
    }
    NoteLine(CallName(c.hud, "get_DialogModule"));
    std::set<std::string> cur; for (auto o : MarkerItems()) {
        if (!o) continue; std::string t = MarkerText(o); if (t.empty() || !cur.insert(t).second) continue;
        if (!toldMarkers.count(t)) { std::string where; if (Method(object_get_class(o), "get_GroundPosition", 0)) if (Il2CppObject* r = CallName(o, "get_GroundPosition")) { V3 g = *(V3*)object_unbox(r); V2 p{ g.x, g.z }; FindBase(); V2 from = base; auto sel = Selected(); if (!sel.empty()) Pos(sel[0], from); if ((g.x || g.z) && std::isfinite(g.x) && std::isfinite(g.z)) where = Fmt(", %.0f ", Dist(p, from)) + Direction(from, p); } Log("TUTORIAL " + ClassName(o) + " " + t + where); Speak(t + where, false); AddLine(t); }
    }
    for (auto& t : cur) toldMarkers.insert(t);
    std::map<std::string, std::string> g; EachOutcome([&](Il2CppObject* o) {
        if (!CallBool(o, "get_IsVisible", true)) return; std::string n = GoalName(o); if (n.empty()) return;
        std::string count = GoalCount(n), pr = CleanText(CallStr(o, "get_ProgressText")); g[n] = GoalDone(o) ? "done" : CallBool(o, "get_Failed") ? "failed" : pr.empty() ? count : pr;
    });
    for (auto& x : g) {
        auto it = goals.find(x.first); bool over = x.second == "done" || x.second == "failed"; if (it != goals.end() && it->second == x.second) continue;
        bool fresh = it == goals.end() || ((it->second == "done" || it->second == "failed") && !over); bool first = it == goals.end(); goals[x.first] = x.second;
        if (first && over) continue; Log("OBJECTIVE " + x.first + " " + x.second);
        if (fresh) Speak("Objective: " + x.first + (x.second.empty() ? "" : ", " + x.second), false);
        else if (x.second == "done") SpeakAlert("Objective done: " + x.first); else if (x.second == "failed") SpeakAlert("Objective failed: " + x.first); else if (!x.second.empty()) Speak(x.first + ", " + x.second, false);
    }
}

// ---------- the trainer: infinite requisition, in the single player campaign only ----------
// Never in multiplayer (co-op campaign included), skirmish or Last Stand: the game's own checks say where it is.
static bool SoloCampaignNow() {
    static MethodInfo* mp = Method(Class("KingArt.BattleLib", "Battle"), "get_IsMultiplayerGame", 0); Il2CppObject* m = mp ? Call(mp, nullptr) : nullptr; if (!m || BoolOf(m) || CallBool(c.game, "get_IsMultiplayerGame", true)) return false;
    Il2CppClass* save = Class("Assets.Code.Serialization.SaveTypes", "AbstractSave"); static MethodInfo *type = Method(save, "GetCurrentGameType", 0), *camp = Method(save, "IsCampaignGame", 1); Il2CppObject* t = type ? Call(type, nullptr) : nullptr; if (!t || !camp) return false;
    int ft = IntOf(t, 0); void* a[] = { &ft }; return BoolOf(Call(camp, nullptr, a));
}
static bool SoloCampaign() {   // a match does not change what it is: asked again every few seconds only
    static DWORD at; static bool was; static Il2CppObject* hud; DWORD now = GetTickCount(); if (hud == c.hud && hud && now - at < 3000) return was;
    hud = c.hud; at = now; was = SoloCampaignNow(); return was;
}
static MethodInfo* DebugCtor(int count, const char* second, const char* third = nullptr) {
    Il2CppClass* k = Class("KingArt.BattleLib.Control.Commands", "DebugCommand"); void* i = nullptr; if (!k) return nullptr;
    while (MethodInfo* m = class_get_methods(k, &i)) {
        if (strcmp(method_get_name(m), ".ctor") || (int)method_get_param_count(m) != count) continue; char* a = type_get_name(method_get_param(m, 0)); char* b = type_get_name(method_get_param(m, 1)); bool ok = a && b && strstr(a, "DebugCommandType") && strstr(b, second); if (a) il::free(a); if (b) il::free(b);
        if (ok && third) { char* t = type_get_name(method_get_param(m, 2)); ok = t && strstr(t, third); if (t) il::free(t); } if (ok) return m;
    }
    return nullptr;
}
// The game's own number for a developer command, read by its name: a patch that adds one in between shifts nothing.
static int DebugType(const char* name) {
    static std::map<std::string, int> known; auto it = known.find(name); if (it != known.end()) return it->second;
    int v = -1; if (Il2CppClass* k = Class("KingArt.BattleLib.Control.Commands", "DebugCommand/DebugCommandType")) {
        if (FieldInfo* f = class_get_field_from_name(k, name)) { int x = -1; field_static_get_value(f, &x); if (x >= 0 && x < 256) v = x; }
        if (v < 0) { void* i = nullptr; int n = 0; while (FieldInfo* f = class_get_fields(k, &i)) { if (!strcmp(field_get_name(f), "value__")) continue; if (!strcmp(field_get_name(f), name)) { v = n; break; } n++; } }   // in the order the game declares them
    }
    Log(Fmt("TRAINER %s is the game's command number %d", name, v)); return known[name] = v;
}
static void GiveRequisition(float amount) {
    // The game's own developer command, carried out by the simulation like any order.
    static MethodInfo* ctor = DebugCtor(3, "ResourceType"); Il2CppClass* k = Class("KingArt.BattleLib.Control.Commands", "DebugCommand");
    static int works = -1; float before = ResourceNow(0); int add = DebugType("AddResource");
    if (ctor && k && add >= 0 && works != 0) {
        Il2CppObject* o = object_new(k); void* h = gchandle_new(o, true); int req = 0; void* a[] = { &add, &req, &amount }; Call(ctor, o, a); bool built = !callFailed;
        if (built) if (Il2CppObject* handler = CallName(c.game, "get_CommandHandler")) CallName(handler, "Request", { o }); gchandle_free(h);
        if (built && works == 1) return;
        if (built) { Later(1500, [before] { if (works < 0) { works = ResourceNow(0) > before + 1 ? 1 : 0; Log(Fmt("TRAINER the game's command %s", works ? "works" : "is not taken, the resource is set instead")); } }); return; }
    }
    // Else what the game's mission scripts do: set the resource.
    Il2CppClass* s = Class("KingArt.BattleLib.Control.Actions", "SetResourceAction"); MethodInfo* m = s ? Method(s, ".ctor", 4) : nullptr; if (!m) return;
    Il2CppObject* o = object_new(s); void* h = gchandle_new(o, true); int me = c.me, req = 0, cheat = 5; float to = before + amount; void* a[] = { &me, &req, &cheat, &to }; Call(m, o, a); if (!callFailed) CallName(o, "Execute"); gchandle_free(h);
}
static void TrainerTick() {
    static DWORD next; DWORD now = GetTickCount(); if (!setTrainer || !setTrainerKeys || now < next) return; next = now + 1000;
    if (!SoloCampaign()) return; float r = ResourceNow(0); if (r < 50000) { GiveRequisition(99999 - r); static bool told; if (!told) { told = true; Log(Fmt("TRAINER requisition %.0f topped up", r)); } }
}
// Your hits kill: an enemy that loses health, and whose strongest damage came from one of your units, is removed with
// the game's own developer command (Kill entity, told whether it is a unit or a building). Whatever that leaves standing
// and is hit again gets 9000 damage (more if it has more health) through the game's own combat.
static void KillTick() {
    static DWORD next; DWORD now = GetTickCount(); if (!setDamage || !setTrainerKeys || now < next) return; next = now + 150; if (!SoloCampaign()) return;
    static MethodInfo *getCs = Method(Class("KingArt.BattleLib", "Battle"), "get_CombatSystem", 0); Il2CppObject* cs = getCs ? Call(getCs, nullptr) : nullptr; if (!cs) return;
    static MethodInfo* strongest = Method(object_get_class(cs), "GetStrongestDamageCause", 1); static MethodInfo *kill3 = DebugCtor(3, "EntityType", "Int32"), *kill2 = DebugCtor(2, "Int32"); static int killType = DebugType("KillEntity");
    std::map<int, float> seen;
    for (int id : Selectable()) {
        int s = SlotOf(id); if (!Enemy(s)) continue; int dm = 0; if (!BoolOf(CallName(c.combat, "HasDamageModel", { &id, &dm }))) continue; Il2CppObject* hb = CallName(c.combat, "GetHealth", { &dm }); float h = hb ? *(float*)object_unbox(hb) : 0; seen[id] = h;
        auto was = lastHealth.find(id); if (was == lastHealth.end() || h >= was->second - 0.01f || h <= 0) continue;
        if (BoolOf(CallName(c.combat, "IsInvulnerable", { &dm }))) continue; auto k = killedAt.find(id); if (k != killedAt.end() && now - k->second < 1500) continue;
        Il2CppObject* idb = CallName(c.combat, "GetDamageModelId", { &dm }); if (!idb || !strongest) continue; int model = *(int*)object_unbox(idb); void* a[] = { &model }; Il2CppObject* cause = Call(strongest, cs, a); if (!cause || callFailed) continue;
        int by = *(int*)object_unbox(cause); if (by <= 0 || SlotOf(by) != c.me) continue;
        killedAt[id] = now; int tries = ++killTries[id]; if (tries == 1) Log(Fmt("TRAINER %s hit by %s", NameOf(id).c_str(), NameOf(by).c_str()));
        if (tries == 1 && killType >= 0 && (kill3 || kill2)) {
            Il2CppClass* kc = Class("KingArt.BattleLib.Control.Commands", "DebugCommand"); Il2CppObject* o = object_new(kc); void* hh = gchandle_new(o, true); int type = killType, what = TypeOfEnt(id), target = id;
            void* b3[] = { &type, &what, &target }; void* b2[] = { &type, &target }; Call(kill3 ? kill3 : kill2, o, kill3 ? b3 : b2); bool sent = !callFailed;
            if (sent) if (Il2CppObject* handler = CallName(c.game, "get_CommandHandler")) CallName(handler, "Request", { o }); gchandle_free(hh);
            if (sent) { static int told; if (told++ < 3) Later(1500, [id] { Log(Fmt("TRAINER the game's kill command %s %s", Exists(id) && !Hollow(id) && Health(id) > 0.01f ? "left standing" : "removed", NameOf(id).c_str())); }); continue; }
        }
        static MethodInfo* hurt = Method(object_get_class(cs), "ApplyNonHitDamage", 6); if (!hurt) continue;
        if (tries == 2) Log(Fmt("TRAINER 9000 damage on %s", NameOf(id).c_str()));
        float dmg = std::max(9000.0f, h * 2 + 1000), ap = 100, save = 1; int flags = 0; BYTE copy[0x60] = {}; memcpy(copy, object_unbox(cause), 0x48); void* d[] = { &model, &dmg, &ap, &save, &flags, copy }; Call(hurt, cs, d);
    }
    lastHealth.swap(seen);
    for (auto it = killTries.begin(); it != killTries.end();) { if (!lastHealth.count(it->first)) { killedAt.erase(it->first); it = killTries.erase(it); } else ++it; }
}
static void DamageKey() {
    if (!SoloCampaign()) { Speak(setDamage ? "Killing hits are on, but work only in the single player campaign, not here" : "Killing hits work only in the single player campaign"); return; }
    setDamage = !setDamage; lastHealth.clear(); SaveSettings(); Log(setDamage ? "TRAINER damage on" : "TRAINER damage off"); Speak(setDamage ? "9000 damage on, your units kill whatever they hit" : "9000 damage off");
}
static void TrainerOff() { setTrainer = setDamage = 0; lastHealth.clear(); SaveSettings(); Log("TRAINER all off"); Speak("Trainer off: infinite requisition and 9000 damage are both off"); }
static void TrainerKey() {
    if (!SoloCampaign()) { Speak(setTrainer ? "Infinite requisition is on, but works only in the single player campaign, not here" : "Infinite requisition works only in the single player campaign"); return; }
    setTrainer = !setTrainer; SaveSettings(); Log(setTrainer ? "TRAINER on" : "TRAINER off"); Speak(setTrainer ? "Infinite requisition on" : "Infinite requisition off"); if (setTrainer) TrainerTick();
}

// ---------- every tick ----------
static std::vector<int> lastSel; static DWORD selAt; static std::map<std::string, int> notes; static DWORD notesAt, watchAt, awaitGone;
void BattleTick() {
    static DWORD findAt, pollAt; DWORD now = GetTickCount();
    if (!c.hud) { if (MenuOpen() || now < findAt) return; bool found = Find(); DWORD t = GetTickCount(); findAt = t + (t - now < 8 ? 250 : std::max<DWORD>(1500, (t - now) * 50)); if (!found) return; if (!points.empty()) { int there = 0; for (auto& q : points) if (IdAt(q.pos) > 0) there++; if (there * 2 < (int)points.size()) ForgetMap(); } else ForgetMap(); lastSel = Selected(); std::sort(lastSel.begin(), lastSel.end()); notes.clear(); }
    if (!InBattle()) return;
    RunJobs(); if (!c.hud) return;
    SpotTick();
    static DWORD textAt; static std::string textWas;   // a mission's text in the middle of the screen
    if (now >= textAt) { textAt = now + 300; Il2CppObject* x = CallName(c.hud, "get_InfoTextDisplayViewModel"); std::string t = x && CallBool(x, "get_IsVisible") ? CleanText(CallStr(x, "get_Content")) : ""; if (LooksLikeId(t)) t = Loc(t); if (t != textWas) { textWas = t; if (!t.empty()) { Log("TEXT " + t); Speak(t, false); } } }
    if (now >= watchAt) { watchAt = now + 200; WatchPoints(); }
    TrainerTick(); KillTick();
    StoryTick();
    // An order that waited for a place and ended by other means (the mouse, the game's own Escape) waits no more.
    if (awaiting && !Targeting(ModeName())) { if (!awaitGone) awaitGone = now; else if (now - awaitGone > 1800) { awaiting = searching = false; spots.clear(); spot = -1; awaitGone = 0; Log("WAIT over"); } } else awaitGone = 0;
    NoticePlacing();
    if (now < pollAt) return; pollAt = now + 50;
    { bool t = !MenuOpen() && TypingInBox(); if (t != typing) { typing = t; if (t && open_) CloseMenu(); std::string ch; if (t) if (Il2CppObject* m = BattleChat()) ch = CleanText(CallStr(m, "get_PlaceholderText")); Speak(t ? (ch.empty() ? "Typing" : "Typing, " + ch) : "Typing closed", false); } }
    if (typing) { static std::string was; Il2CppObject* m = BattleChat(); std::string ch = m ? CleanText(CallStr(m, "get_PlaceholderText")) : ""; if (ch != was) { if (!was.empty() && !ch.empty()) Speak(ch); was = ch; } }   // Tab: to all or to the team
    auto s = Selected(); std::sort(s.begin(), s.end()); selCountFilter = (int)s.size();
    if (s != lastSel) { if (!selAt) selAt = now + 30; if (now >= selAt) {
        selAt = 0; bool fewer = !s.empty() && s.size() < lastSel.size(); for (int id : s) if (std::find(lastSel.begin(), lastSel.end(), id) == lastSel.end()) fewer = false;
        bool lost = fewer; if (fewer) for (int id : lastSel) if (std::find(s.begin(), s.end(), id) == s.end() && Exists(id) && !Hollow(id)) lost = false;   // only squads that died (or joined another): the game's own note tells that
        lastSel = s; if (now > quietSelUntil && !open_ && !lost) Speak(Counted(s), true); if (open_ && now > quietSelUntil && !fewer) CloseMenu(); } } else selAt = 0;
    if (now >= notesAt) {
        notesAt = now + 300; Il2CppObject* n = CallName(c.hud, "get_IngameNotificationsModule"); if (!n) return; std::map<std::string, int> cur;
        Il2CppObject* col = CallName(n, "get_Notifications"); if (!col) col = CallName(n, "get_IngameNotifications");
        for (auto o : Items(col)) {
            std::string t = CleanText(CallStr(o, "get_Title")), u = CleanText(CallStr(o, "get_SubTitle")); if (LooksLikeId(t)) t = Loc(t); if (LooksLikeId(u)) u = Loc(u);
            std::string all = t + (u.empty() ? "" : ", " + u); if (all.empty()) continue;
            int type = CallInt(o, "get_NotificationType", -1), ent = -1; if (Il2CppObject* pay = CallName(o, "get_Payload")) ent = CallInt(pay, "get_EntityId", -1);
            // A point won or lost is told by WatchPoints, with its number; the rest get the number in front.
            bool told = !points.empty() && (type == 10 || type == 11 || type == 13 || type == 14); std::string label = ent > 0 && Exists(ent) ? LabelOf(ent) : "";
            if (!label.empty() && (type == 2 || type == 3)) told = true;
            if (++cur[all] > notes[all]) { Log(Fmt("NOTE type %d entity %d ", type, ent) + label + (told ? " (told) " : " ") + all); if (!told) Speak(label.empty() ? all : type == 6 || type == 9 || type == 12 ? label + " under attack" : label + ", " + all, false); }
        }
        notes = cur;
    }
}

// ---------- Ctrl+F12 ----------
void BattleDump() {
    if (!InBattle()) { Log("BATTLE none"); return; }
    Log("BATTLE mode " + ModeName() + " selected " + Summary(Selected()) + Fmt(" yaw %.2f", Yaw()));
    { std::function<void(Il2CppObject*, int)> walk = [&](Il2CppObject* o, int d) { if (!o || d > 4) return; Log(std::string("  mode ") + std::string(d * 2, 32) + ShortName(o) + (CallBool(o, "get_Active", true) ? " active" : "")); if (ShortName(o).find("Compound") != std::string::npos) for (auto k : Array(Ref(o, "_modes"))) walk(k, d + 1); }; walk(Outer(), 0); }
    EachOutcome([](Il2CppObject* o) { auto a = (Il2CppObject*)Ref(o, "Outcome"); V2 p{ 0, 0 }; bool has = a && CallBool(a, "get_HasMiniMapMarker"); void* mp = a ? CallName(a, "get_MarkerPosition") : nullptr; if (mp) if (Il2CppObject* r = CallName(a, "GetMarkerPosition")) p = *(V2*)object_unbox(r); Log("  goal " + GoalName(o) + Fmt(", visible %d, state %d, marker %d %d at %.0f,%.0f, entity %d", CallBool(o, "get_IsVisible"), a ? Int(a, "<State>k__BackingField") : -1, has, mp != nullptr, p.x, p.y, a ? CallInt(a, "get_EntityId") : -1)); });
    FindPlaces(); for (auto& p : places) Log(Fmt("  place %d at %.0f,%.0f ", p.first - PLACES, p.second.first.x, p.second.first.y) + p.second.second);
    for (int id : Selectable()) { V2 p{}; Pos(id, p); int s = SlotOf(id); std::string i = Ident(id); Log(Fmt("  %d type %d slot %d vis %d seen %d sight %d at %.0f,%.0f ", id, TypeOfEnt(id), s, Visible(id), Seen(id), InSight(id), p.x, p.y) + i + " | " + NameOfIdent(i) + " | " + RoleOfIdent(i) + " | " + SubOf(TypeOfEnt(id), i)); }
    if (Il2CppObject* n = CallName(c.hud, "get_IngameNotificationsModule")) { void* i = nullptr; while (MethodInfo* m = class_get_methods(object_get_class(n), &i)) { std::string mn = method_get_name(m); if (mn.rfind("get_", 0) == 0) { char* t = type_get_name(method_get_return_type(m)); Log("  notifications " + mn + " " + (t ? t : "")); if (t) il::free(t); } } }
    if (Il2CppObject* g = CallName(Panel(), "get_UnitActionGridModule")) if (Il2CppObject* u = CallName(g, "get_UpgradeModule")) if (Il2CppObject* x = CallName(u, "get_MainUpgradeSection")) { void* i = nullptr; while (MethodInfo* m = class_get_methods(object_get_class(x), &i)) { std::string mn = method_get_name(m); if (mn.rfind("get_", 0) == 0) Log("  upgrade section " + mn); } }
    if (Il2CppObject* sys = CallName(c.view, "get_StructureSystemActor")) { void* i = nullptr; while (MethodInfo* m = class_get_methods(object_get_class(sys), &i)) Log(std::string("  structures ") + method_get_name(m)); }
    for (auto& e : menu) if (e.vm) { void* i = nullptr; Il2CppClass* k = object_get_class(e.vm); Log("  item " + ClassName(e.vm) + ": " + e.text); static std::set<Il2CppClass*> seen; if (seen.insert(k).second) while (MethodInfo* m = class_get_methods(k, &i)) if (method_get_param_count(m) <= 2) { std::string mn = method_get_name(m); if (mn.find("Click") != std::string::npos || mn.find("Press") != std::string::npos || mn.find("Produce") != std::string::npos || mn.find("Cancel") != std::string::npos) Log("     method " + mn); } }
}
