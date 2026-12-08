// The menus. Dawn of War IV's interface is Unity UI with KING Art's own data bindings. The reader lists the game's
// live controls (UnityEngine.UI.Selectable), names them from their texts and their view models, and presses them
// through their own event handlers (the same ones a mouse click runs), so the real mouse is never needed.
#include "battle.h"
using namespace il;

// ---------- Unity ----------
struct Vec2 { float x, y; };
struct Vec3 { float x, y, z; };
static Il2CppClass *cSelectable, *cComponent, *cGameObject, *cView, *cText, *cScrollRect, *cPoolView, *cSettingVM, *cTooltip, *cButtonBinding,
    *cAbstractBinding, *cSlider, *cToggle, *cScrollbar, *cInput, *cDropdown, *cTmpDropdown, *cMultiDropdown, *cInteractableVM, *cCanvasGroup;
static Il2CppClass *cClickBinding, *cButton;
static MethodInfo *mGetInChildren, *mGetInParent, *mGetComp, *mGetComps, *mEventSystem, *mW2S, *mRaycastAll;
static bool ready, failed;
static Il2CppObject* TypeOf(Il2CppClass* k) {
    static std::map<Il2CppClass*, Il2CppObject*> cache; auto it = cache.find(k); if (it != cache.end()) return it->second;
    Il2CppObject* t = k ? type_get_object(class_get_type(k)) : nullptr; if (t) gchandle_new(t, true); return cache[k] = t;
}
static bool Alive(Il2CppObject* o) { return o && Ref(o, "m_CachedPtr"); }
static Il2CppObject* Go(Il2CppObject* c) { return Alive(c) ? CallName(c, "get_gameObject") : nullptr; }
static Il2CppObject* InParent(Il2CppObject* comp, Il2CppClass* k) {
    Il2CppObject* go = Go(comp); if (!go || !k) return nullptr;
    bool inactive = true; void* a[] = { TypeOf(k), &inactive }; Il2CppObject* r = Call(mGetInParent, go, a); return Alive(r) ? r : nullptr;
}
static Il2CppObject* Above(Il2CppObject* comp, Il2CppClass* k) {   // the same, starting from the parent
    Il2CppObject* tr = CallName(comp, "get_transform"); Il2CppObject* up = tr ? CallName(tr, "get_parent") : nullptr;
    return Alive(up) ? InParent(up, k) : nullptr;
}
static Il2CppObject* On(Il2CppObject* comp, Il2CppClass* k) {
    Il2CppObject* go = Go(comp); if (!go || !k) return nullptr;
    void* a[] = { TypeOf(k) }; Il2CppObject* r = Call(mGetComp, go, a); return Alive(r) ? r : nullptr;
}
static std::vector<Il2CppObject*> Components(Il2CppObject* go) { void* a[] = { TypeOf(cComponent) }; return Array(Call(mGetComps, go, a)); }
static std::vector<Il2CppObject*> InChildren(Il2CppObject* comp, Il2CppClass* k) {
    Il2CppObject* go = Go(comp); if (!go || !k) return {};
    bool inactive = false; void* a[] = { TypeOf(k), &inactive }; return Array(Call(mGetInChildren, go, a));
}
static std::string Name(Il2CppObject* o) { return Alive(o) ? CallStr(o, "get_name") : ""; }
static bool ActiveOn(Il2CppObject* c) { return Alive(c) && CallBool(c, "get_isActiveAndEnabled"); }
static float Alpha(Il2CppObject* graphic) {
    Il2CppObject* cr = CallName(graphic, "get_canvasRenderer"); return Alive(cr) ? CallFloat(cr, "GetInheritedAlpha", 1.0f) : 1.0f;
}
static Il2CppObject* OuterView(Il2CppObject* comp) {   // a view can hold another: the outermost one is the window
    Il2CppObject* v = InParent(comp, cView);
    for (int g = 0; v && g < 6; g++) { Il2CppObject* up = Above(v, cView); if (!up) break; v = up; }
    return v;
}

void MenuInit() {
    cSelectable = Class("UnityEngine.UI", "Selectable"); cComponent = Class("UnityEngine", "Component"); cGameObject = Class("UnityEngine", "GameObject");
    cView = Class("KingArt.Ui.Public.MVVM", "View"); cText = Class("TMPro", "TMP_Text"); cScrollRect = Class("UnityEngine.UI", "ScrollRect");
    cPoolView = Class("KingArt.Ui.Public.MVVM", "PoolableBindingView"); cSettingVM = Class("KingArt.UI.SettingsWindow", "AbstractSettingViewModel");
    cTooltip = Class("KingArt.Ui.Public.MVVM", "TooltipBinding"); cButtonBinding = Class("KingArt.Ui.Public.MVVM", "ButtonBinding");
    cAbstractBinding = Class("KingArt.Ui.Public.MVVM", "AbstractBinding"); cCanvasGroup = Class("UnityEngine", "CanvasGroup");
    cSlider = Class("UnityEngine.UI", "Slider"); cToggle = Class("UnityEngine.UI", "Toggle"); cScrollbar = Class("UnityEngine.UI", "Scrollbar");
    cInput = Class("TMPro", "TMP_InputField"); cDropdown = Class("KingArt.Ui.Public.Components", "SingleSelectDropdown"); cTmpDropdown = Class("TMPro", "TMP_Dropdown");
    cMultiDropdown = Class("Assets.Code.UI.com.kingart.dow.ui.Components", "MultiSelectDropdown"); cInteractableVM = Class("KingArt.UI.ViewModels", "BaseInteractableViewModel");
    cClickBinding = Class("KingArt.Ui.Public.MVVM", "ClickBinding"); cButton = Class("UnityEngine.UI", "Button");
    mGetInChildren = MethodT(cGameObject, "GetComponentsInChildren", { "System.Type", "System.Boolean" });
    mGetInParent = MethodT(cGameObject, "GetComponentInParent", { "System.Type", "System.Boolean" });
    mGetComp = MethodT(cGameObject, "GetComponent", { "System.Type" });
    mGetComps = MethodT(cGameObject, "GetComponents", { "System.Type" });
    mEventSystem = Method(Class("UnityEngine.EventSystems", "EventSystem"), "get_current", 0);
    mW2S = Method(Class("UnityEngine", "RectTransformUtility"), "WorldToScreenPoint", 2);
    mRaycastAll = Method(Class("UnityEngine.EventSystems", "EventSystem"), "RaycastAll", 2);
    ready = cSelectable && cView && cText && mGetInChildren && mGetInParent && mGetComp && mGetComps && mEventSystem;
    failed = !ready;
    Log(ready ? "Reader ready" : "ERROR the game's interface classes were not found: the reader is off");
}

// ---------- text ----------
// Rich text tags out, spaces and line breaks tidied, icon characters dropped.
static std::string Clean(const std::string& in) {
    std::string s;
    for (size_t i = 0; i < in.size(); i++) {
        char c = in[i];
        if (c == '<' && i + 1 < in.size() && (isalpha((unsigned char)in[i + 1]) || in[i + 1] == '/' || in[i + 1] == '#')) {
            size_t e = in.find('>', i); if (e != std::string::npos && e - i < 120) { i = e; if (!s.empty() && s.back() != ' ') s += ' '; continue; }
        }
        if (c == '\\' && i + 1 < in.size() && in[i + 1] == 'n') { i++; c = ' '; }
        if ((unsigned char)c < 32) c = ' ';
        if (c == ' ' && (s.empty() || s.back() == ' ')) continue;
        s += c;
    }
    std::string out;
    for (size_t i = 0; i < s.size(); i++) {
        unsigned char a = s[i], b = i + 1 < s.size() ? s[i + 1] : 0, c = i + 2 < s.size() ? s[i + 2] : 0;
        if (a == 0xC2 && b == 0xA0) { out += ' '; i++; continue; }
        if (a == 0xE2 && b == 0x80 && c == 0x8B) { i += 2; continue; }
        if (a == 0xEE || (a == 0xEF && b >= 0x80 && b <= 0xA3)) { i += 2; continue; }
        out += (char)a;
    }
    while (!out.empty() && out.back() == ' ') out.pop_back();
    while (!out.empty() && out[0] == ' ') out.erase(0, 1);
    return out;
}
static std::string TextOf(Il2CppObject* t) { return Clean(CallStr(t, "get_text")); }
static bool HasLetter(const std::string& s) { for (unsigned char c : s) if (isalnum(c) || c >= 0x80) return true; return false; }
// An internal name such as "campaign_ork", not meant for reading.
static bool IsId(const std::string& s) {
    if (s.find('_') == std::string::npos || s.find(' ') != std::string::npos) return false;
    for (unsigned char c : s) if (c >= 0x80 || isupper(c)) return false;
    return true;
}
// The shown texts under a component, in order, each once.
static bool keepNumbers;   // a table's numbers are said each time (the match result's statistics)
static bool OnlyNumber(const std::string& s) { for (unsigned char c : s) if (isalpha(c) || c >= 0x80) return false; return true; }
static std::vector<std::string> Texts(Il2CppObject* comp, bool blinking = false) {
    std::vector<std::string> out;
    for (auto t : InChildren(comp, cText)) {
        if (!ActiveOn(t) || (!blinking && Alpha(t) < 0.05f)) continue;
        std::string s = TextOf(t); if (!HasLetter(s) || IsId(s)) continue;
        if ((keepNumbers && OnlyNumber(s)) || std::find(out.begin(), out.end(), s) == out.end()) out.push_back(s);
    }
    return out;
}
static std::string Join(const std::vector<std::string>& v, const char* sep = ", ") { std::string s; for (auto& x : v) s += (s.empty() ? "" : sep) + x; return s; }
// "PreviousMapButton(Clone)" -> "Previous Map"
static std::string Pretty(std::string n) {
    size_t p = n.find('('); if (p != std::string::npos) n = n.substr(0, p);
    std::string o; for (size_t i = 0; i < n.size(); i++) {
        char c = n[i]; if (c == '_' || c == '-' || c == '.') c = ' ';
        if (i && isupper((unsigned char)c) && islower((unsigned char)n[i - 1])) o += ' ';
        o += c;
    }
    for (const char* w : { "Button", "Binding View", "View", "Prefab", "Btn" }) {
        size_t q; while ((q = o.find(w)) != std::string::npos && o.size() > strlen(w) + 1) o.erase(q, strlen(w));
    }
    return Clean(o);
}

std::string CleanText(const std::string& s) { return Clean(s); }
// The game's bullet points become sentences: a screen reader says the bullet sign itself.
static std::string Unbullet(std::string s) { size_t p; while ((p = s.find("\xE2\x80\xA2")) != std::string::npos) { size_t a = p, b = p + 3; while (a > 0 && s[a - 1] == ' ') a--; while (b < s.size() && s[b] == ' ') b++; bool stop = a > 0 && strchr(".:!?", s[a - 1]); s.replace(a, b - a, a == 0 ? "" : stop ? " " : ". "); } return s; }
bool LooksLikeId(const std::string& s) { return IsId(s); }
bool AliveObj(Il2CppObject* o) { return Alive(o); }
std::vector<std::string> ShownTexts(Il2CppObject* comp) { return Texts(comp); }
std::vector<Il2CppObject*> AllOfType(Il2CppClass* k) {
    static MethodInfo* find = MethodT(Class("UnityEngine", "Object"), "FindObjectsByType", { "System.Type", "UnityEngine.FindObjectsSortMode" });
    int sort = 0; void* a[] = { TypeOf(k), &sort }; Il2CppObject* arr = Call(find, nullptr, a); static void* held; if (held) gchandle_free(held); held = arr ? gchandle_new(arr, true) : nullptr; return Array(arr);
}

// ---------- the model ----------
enum Kind { TEXT, BUTTON, TOGGLE, SLIDER, DROPDOWN, EDIT, S_SLIDER, S_DROPDOWN, S_ONOFF, S_CHECK, S_RADIO, S_ROW };
struct Item {
    Il2CppObject* sel = nullptr; void* h = nullptr;     // the control, held so it cannot be collected while listed
    Il2CppObject* vm = nullptr; void* hv = nullptr;      // what it is bound to
    Kind kind = BUTTON; std::string name, path, view; bool settings = false;
    std::string label, fallback, group, id; Vec2 lo{}, hi{}; int pos = 0, count = 0, order = 0;   // place in its own list ("campaign 2 of 5")
    std::vector<std::pair<Il2CppObject*, int>> chain;   // every parent, outermost first, with its sibling index (while building)
};
struct ViewInfo { Il2CppObject* view; std::string name; int order; };
static bool keyboardOff, settingsOpen, editing; static DWORD keyboardOnAt, lostAt, pressedAt;
static std::vector<Item> items;
static Item closer;   // a pop-out menu's closer: while there is one, only that menu is listed and Escape closes it
static std::vector<ViewInfo> views;
static int focus = -1;
static DWORD storyAt; static std::string storyKey; static DWORD refreshWanted; static DWORD chatSayAt; static DWORD leaveEditAt; static void LeaveEdit(); static DWORD tabPressAt; static std::string tabPressView; static DWORD rebuildAt, sayAt, newsAt; static std::string sayKey, newsView; static std::set<std::string> newsBefore;
static std::string screenKey, screenView, lastSaid, pendingKey; static DWORD pendingSince;
static std::map<std::string, std::string> rememberedFocus;
static bool listOpen; static int listRow; static std::vector<std::string> listRows; static int listCurrent;
static void Drop(std::vector<Item>& v) { for (auto& i : v) { if (i.h) gchandle_free(i.h); if (i.hv) gchandle_free(i.hv); } v.clear(); }

// The settings row the control stands in, and the setting that row is bound to.
static Il2CppObject* RowTarget(Il2CppObject* sel, Il2CppObject** row) {
    Il2CppObject* p = InParent(sel, cPoolView);
    for (int guard = 0; p && guard < 8; guard++) {
        Il2CppObject* t = CallName(p, "get_BindingTarget");
        if (t && IsA(t, cSettingVM)) { if (row) *row = p; return t; }
        p = Above(p, cPoolView);
    }
    return nullptr;
}
static Il2CppObject* Target(Il2CppObject* sel) {
    Il2CppObject* b = On(sel, cButtonBinding); if (!b) b = On(sel, cAbstractBinding);
    Il2CppObject* t = b ? CallName(b, "get_Target") : nullptr;
    if (t) return t;
    Il2CppObject* p = InParent(sel, cPoolView); return p ? CallName(p, "get_BindingTarget") : nullptr;
}
// An order that sorts as the hierarchy does: the sibling index of every parent, outermost first.
static std::string PathOf(Il2CppObject* sel) {
    std::vector<int> idx; Il2CppObject* t = CallName(sel, "get_transform");
    for (int i = 0; Alive(t) && i < 60; i++) { idx.push_back(CallInt(t, "GetSiblingIndex")); t = CallName(t, "get_parent"); }
    std::string s; for (int i = (int)idx.size() - 1; i >= 0; i--) s += Fmt("%04d.", idx[i]); return s;
}
static bool SkipView(const std::string& n) {
    if (n == "CampaignIngameView") return InBattle();
    static const char* skip[] = { "InGameHudView", "DynamicOverhead", "DynamicTutorialMarker", "Tooltip", "Watermark", "InScreenInfo", "ParticipatingPlayers", "SequenceHUD", "WorldView", "BlackScreen", "PauseFeature", "Photomode" };
    for (auto s : skip) if (n.find(s) != std::string::npos) return true; return false;
}
static std::string ShortClass(Il2CppObject* o) { std::string n = ClassName(o); size_t p = n.rfind('.'); return p == std::string::npos ? n : n.substr(p + 1); }
static std::string ViewTitle(const std::string& n) {
    static const std::map<std::string, std::string> t = {
        { "MainMenuView", "Main menu" }, { "MainMenuNavigationView", "Tabs" }, { "PartyLobbyView", "Players and party" }, { "MenuFooterView", "Bottom bar" }, { "ScenarioSelectionView", "Choose a map" }, { "ScenarioSetupView", "Skirmish setup" },
        { "SettingsWindowView", "Settings" }, { "InGameMenuView", "Game menu" }, { "LoadSaveGameWindowView", "Load game" }, { "SaveGameWindowView", "Save game" },
        { "ControlsRemappingPopUpView", "Assign key" }, { "EULAPopUpView", "End user license agreement" }, { "ConfirmationPopUpView", "Confirm" }, { "ErrorPopUpView", "Error" }, { "HelpPopUpView", "Help" },
        { "TutorialVideoPopUpView", "Tutorial" }, { "CampaignIngameView", "Campaign" }, { "LastStandView", "Last Stand" }, { "CampaignSelectionView", "Campaigns" }, { "CampaignMissionSelectionView", "Campaign missions" }, { "CrusadeSelectionView", "Crusade" },
        { "MultiplayerLobbyBrowserView", "Multiplayer lobbies" }, { "MultiplayerLobbyView", "Multiplayer lobby" }, { "ProfileView", "Profile" }, { "ProfileBadgesView", "Profile badges" },
        { "LoadingMenuView", "Loading" }, { "LoadingCrusadeMenuView", "Loading" }, { "SplashScreenView", "Start screen" }, { "IISView", "Start screen" }, { "ArmyPainterView", "Army painter" } };
    auto f = t.find(n); if (f != t.end()) return f->second;
    return Pretty(n.substr(0, n.find('`')));
}
static bool IsPopup(const std::string& n) { return n == "ContentRevealMessageView" || n.find("PopUp") != std::string::npos || n.find("Popup") != std::string::npos; }
static bool IsFrame(const std::string& n) { return n == "MainMenuNavigationView" || n == "MenuFooterView" || n == "FriendListView" || n == "PartyLobbyView"; }

static std::string Sprites(Il2CppObject* sel) {
    std::string out; for (auto i : InChildren(sel, Class("UnityEngine.UI", "Image"))) { Il2CppObject* s = ActiveOn(i) ? CallName(i, "get_sprite") : nullptr; if (Alive(s)) out += (out.empty() ? "" : " ") + Name(s); }
    return out;
}
static bool MainTab(const Item& it) { return it.name.rfind("MainMenuNavigationButton", 0) == 0; }
static bool SubTab(const Item& it) { return it.name.rfind("SubMenuNavigationButton", 0) == 0; }
static bool Selected(const Item& it) { return it.vm && IsA(it.vm, cInteractableVM) && (Bool(it.vm, "_isSelected") || Bool(it.vm, "_isActive")); }
// A localisation key as the game shows it ("campaign_ork" is "The ..."); empty when it has no text.
static std::string Localised(Il2CppObject* vm, const std::string& key) {
    if (key.empty() || !IsId(key)) return key;
    Il2CppObject* l = vm ? Ref(vm, "_localization") : nullptr; if (!l) return "";
    std::string s = Clean(Str(CallName(l, "Localize", { string_new(key.c_str()), nullptr, nullptr })));
    return s == key || IsId(s) ? "" : s;
}
static std::string CampaignName(Item& it); static std::string ValueOf(const Item& it);
static Il2CppObject* ViewVm(const char* view) { for (auto& v : views) if (v.name == view && Alive(v.view)) return CallName(v.view, "get_ViewModel"); return nullptr; }
static bool InLobby() { for (auto& v : views) if (v.name == "MultiplayerLobbyView" || v.name == "CoOpLobbyView" || v.name == "ScenarioSetupView") return true; return false; }
static std::string FooterNote() {   // why a match can't start yet, or who is waited for
    Il2CppObject* f = ViewVm("MenuFooterView"); if (!f) return "";
    for (const char* g : { "get_FullSizeButtonInfoText", "get_StartButtonInfoText", "get_WaitingForPlayersText", "get_CancelButtonInfoText" }) { std::string s = Clean(CallStr(f, g)); if (HasLetter(s) && !IsId(s)) return s; }
    return "";
}
static std::string PlayerState(Il2CppObject* vm) { return std::string(CallBool(vm, "get_IsLocalUser") ? ", you" : "") + (CallBool(vm, "get_IsHost") ? ", host" : "") + (CallBool(vm, "get_IsAI") ? "" : CallBool(vm, "get_IsReady") ? ", ready" : ", not ready"); }
static std::string LocalText(const std::string& key) {   // any text key, through the game's own localisation
    if (key.empty() || key.find(' ') != std::string::npos || key.find('_') == std::string::npos) return key;
    static MethodInfo* get = Method(Class("KingArt.Ui.Public.MVVM", "WindowViewModel"), "get_LocalizationService", 0); Il2CppObject* l = get ? Call(get, nullptr) : nullptr; if (!l) return key;
    std::string s = Clean(Str(CallName(l, "Localize", { string_new(key.c_str()), nullptr, nullptr }))); return s.empty() || s == key ? "" : s;
}
static std::string DecisionText(Il2CppObject* option) {
    std::string who = LocalText(Clean(CallStr(option, "get_ActorName"))), line = LocalText(Clean(CallStr(option, "get_DialogLine"))), b; if (Il2CppObject* btn = CallName(option, "get_DecisionButton")) for (const char* g : { "get_ButtonText", "get_Title" }) if (b.empty()) b = LocalText(Clean(CallStr(btn, g)));
    if (line.empty()) line = b; else if (!b.empty() && b != line) line = b + ": " + line; return (who.empty() ? "" : who + ", ") + line;
}
static Il2CppObject* PlanetVm() { return ViewVm("CampaignIngameView"); }
static bool IsPlayer(const std::string& k) { return k == "LobbyMemberViewModel" || k == "LocalPlayerViewModel" || k == "PartyMemberViewModel" || k == "TLSLobbyMemberViewModel"; }
static bool FriendsOpen() { for (auto& it : items) if (it.view == "PartyLobbyView" && it.name == "InviteButton") return true; return false; }
static std::string CampaignName(Item& it) {
    if (!it.vm) return "";
    static const std::map<std::string, std::string> kNames = { { "campaign_tutorial", "Prologue" }, { "campaign_ork", "Orks" }, { "campaign_admech", "Adeptus Mechanicus" }, { "campaign_necron", "Necrons" }, { "campaign_spacemarines", "Space Marines" } };
    std::string raw = Clean(CallStr(it.vm, "get_Title")), rawF = Clean(CallStr(it.vm, "get_FactionTitle"));
    std::string own = IsId(raw) ? "" : raw; if (raw.empty() || IsId(raw)) { auto k = kNames.find(raw); if (k == kNames.end()) k = kNames.find(rawF); if (k != kNames.end()) own = k->second; }
    std::string s = Localised(it.vm, raw), f = Localised(it.vm, rawF);
    for (auto& x : { s, f }) if (!x.empty() && own.find(x) == std::string::npos) own += (own.empty() ? "" : ", ") + x;
    return own;
}
static std::string Tip(const Item& it);
static std::string LabelOf(Item& it) {
    std::string vmk = it.vm ? ShortClass(it.vm) : "";
    if (it.name == "PlanetSkipDialogue") return "Skip the dialogue";
    if (it.name.rfind("StatBarIconObject", 0) == 0) { std::string t = Tip(it), n = Join(Texts(it.sel)); t = t.substr(0, t.find(". ")); if (!t.empty() && t != n) return t + (n.empty() ? "" : " " + n); }
    if (it.name == "PlanetMission") { std::string n = LocalText(Clean(CallStr(it.vm, "get_MissionName"))); Il2CppObject* r = CallName(it.vm, "get_RegionVM"); return "Mission " + (n.empty() ? std::string("without a name") : n) + (CallBool(it.vm, "get_InMission") ? ", in progress" : "") + (CallBool(it.vm, "get_IsActive", true) ? "" : ", not open yet") + (r && CallBool(r, "get_IsSelected") ? ", selected" : ""); }
    if (it.view == "CampaignIngameView" && it.vm) if (Il2CppObject* p = PlanetVm()) {
        if (it.vm == CallName(p, "get_StartButton")) { auto t = Texts(it.sel); std::string n = LocalText(Clean(CallStr(p, "get_MissionName"))); return (t.empty() ? std::string("Start Mission") : t[0]) + (n.empty() ? "" : ", " + n); }
        if (Il2CppObject* d = CallName(p, "get_CampaignDecision")) for (const char* g : { "get_OptionLeft", "get_OptionRight" }) if (Il2CppObject* o = CallName(d, g)) if (it.vm == CallName(o, "get_DecisionButton") || it.vm == o) { std::string t = DecisionText(o); if (!t.empty()) return "Choice: " + t; }
        if (vmk == "CampaignSaveGameViewModel") { std::string t = Clean(CallStr(it.vm, "get_Title")), d = Clean(CallStr(it.vm, "get_Date")); return "Save " + t + (d.empty() ? "" : ", " + d) + (CallBool(it.vm, "get_Selected") ? ", selected" : ""); }
    }
    if (vmk == "SaveGameViewModel") {
        std::string s; for (const char* g : { "get_EditSaveGameName", "get_CampaignName", "get_MapName", "get_SaveGameType", "get_CompletionPercentage", "get_MatchTime", "get_Date" }) { std::string x = LocalText(Clean(CallStr(it.vm, g))); if (HasLetter(x) && s.find(x) == std::string::npos) s += (s.empty() ? "" : ", ") + x; }
        auto t = Texts(it.sel); if (!s.empty() && (t.empty() || it.name.find("SaveGame") != std::string::npos || t[0].size() > 14)) return s;
    }
    if (it.view == "CampaignSelectionView" && it.kind == BUTTON && vmk == "MenuButtonViewModel") {   // "Start Campaign, Orks, Normal"
        auto t = Texts(it.sel); if (t.empty()) return it.fallback; std::string who, dif; for (auto& x : items) { if (x.name.rfind("CampaignSelectionItem", 0) == 0 && ValueOf(x) == "selected") who = CampaignName(x); if (x.name.rfind("DifficultyDropdown", 0) == 0) dif = ValueOf(x); }
        return t[0] + (who.empty() ? "" : ", " + who) + (dif.empty() ? "" : ", " + dif);
    }
    if (it.view == "CampaignMissionSelectionView" && it.name == "StartButton") {
        auto t = Texts(it.sel); std::string who, dif; bool locked = false; for (auto& x : items) { if (x.name.rfind("ScenarioSelectionInteractable", 0) == 0 && Selected(x)) { who = Clean(CallStr(x.vm, "get_ScenarioTitle")); locked = Bool(x.vm, "_isLocked"); } if (x.name.rfind("DifficultyDropdown", 0) == 0) dif = ValueOf(x); }
        return (t.empty() ? std::string("Start Mission") : t[0]) + (who.empty() ? "" : ", " + who) + (locked ? " is locked: play the campaign up to it first" : dif.empty() ? "" : ", " + dif);
    }
    if (it.name.rfind("CampaignSelectionItem", 0) == 0) {
        std::string s = CampaignName(it); if (!s.empty()) { std::string c = Clean(CallStr(it.vm, "get_CompletionPercentage")); bool save = CallName(it.vm, "get_LastSaveGame") != nullptr; return s + (save ? ", in progress" : ", not started") + (save && HasLetter(c) && c != "0%" ? ", " + c + " complete" : ""); }
    }
    if (it.name.find("CampaignFilter") != std::string::npos) { std::string s = CampaignName(it); if (!s.empty()) return "Missions of " + s; }
    if (vmk == "BinaryCheckOptionViewModel") { std::string s = Localised(it.vm, Clean(CallStr(it.vm, "get_Title"))); if (s.empty() || IsId(s)) s = Clean(Str(Ref(it.vm, "_toolTipTitle"))); if (s.empty() || IsId(s)) { Il2CppObject* up = it.sel; for (int i = 0; i < 4 && Alive(up); i++) { up = CallName(CallName(up, "get_transform"), "get_parent"); if (!Alive(up)) break; auto t = Texts(up); if (!t.empty()) { s = t[0]; break; } } } if (HasLetter(s)) return s; }
    if (vmk == "LobbyBrowserSlotViewModel") {
        std::string n = Clean(CallStr(it.vm, "get_Name")), h = Clean(CallStr(it.vm, "get_HostUsername")), t = Clean(CallStr(it.vm, "get_GameMode")), p = Clean(CallStr(it.vm, "get_ScenarioName")), g = Clean(CallStr(it.vm, "get_Ping")); int a = CallInt(it.vm, "get_CurrentPlayerCount"), b = CallInt(it.vm, "get_MaxPlayerCount");
        std::string where; { auto x = Texts(it.sel); if (x.size() >= 3) where = ", " + x[x.size() - 2] + ", " + x.back(); else for (auto& y : { t, p }) { std::string z = IsId(y) || y.find('_') != std::string::npos ? Localised(it.vm, y) : y; if (!z.empty() && z.find('_') == std::string::npos) where += ", " + z; } }
        if (!n.empty()) return n + (h.empty() || n.rfind(h, 0) == 0 ? "" : ", hosted by " + h) + Fmt(", %d of %d players", a, b) + (CallBool(it.vm, "get_IsFull") || (b > 0 && a >= b) ? ", full" : "") + (CallBool(it.vm, "get_WrongVersion") ? ", other game version" : "") + where + (g.empty() || g == "0" ? "" : ", ping " + g);
    }
    if (it.name.rfind("LeaderboardSlot", 0) == 0) { auto t = Texts(it.sel); if (t.size() == 4) { size_t s = t[2].find('/'); return t[0] + ", " + t[1] + ", " + (s == std::string::npos ? t[2] : t[2].substr(0, s) + " won, " + t[2].substr(s + 1) + " lost") + ", rating " + t[3]; } }
    if (vmk == "LeaderboardSlotViewModel") {
        std::string n = Clean(CallStr(it.vm, "get_Number")), p = Clean(CallStr(it.vm, "get_Name")), w = Clean(CallStr(it.vm, "get_WinLossRatio")), r = Clean(CallStr(it.vm, "get_RankValue"));
        if (!p.empty()) { size_t s = w.find('/'); return n + ", " + p + (w.empty() || !CallBool(it.vm, "get_HasWinLossRatio", true) ? "" : s == std::string::npos ? ", " + w : ", " + w.substr(0, s) + " won, " + w.substr(s + 1) + " lost") + (r.empty() ? "" : ", " + r + " points"); }
    }
    if (vmk == "FriendViewModel") { std::string n = Clean(CallStr(it.vm, "get_Name")); if (!n.empty()) return n + (CallBool(it.vm, "get_IsIngame") ? ", in the game" : CallBool(it.vm, "get_IsOnline") ? ", online" : ", offline"); }
    if (vmk == "UnfoldButtonContainerViewModel" && it.view == "PartyLobbyView") return Join(Texts(it.sel)) + " friends, " + (CallBool(it.vm, "get_IsOpen") ? "open" : "closed");
    if (it.view.find("Leaderboard") != std::string::npos) {
        if (it.name == "GenericMenuIconButton" && it.path.size() > 5) return it.path.substr(it.path.size() - 5) == "0001." ? "Previous season" : "Next season";
        if (it.name == "DropDownElement") return "Season";
    }
    if (it.view == "PartyLobbyView") {
        if (it.name == "RenameIcon") return "Rename the lobby";
        if (it.name == "GenericMenuInteractableButtonActivateable") { auto t = Texts(it.sel); if (!t.empty()) return t[0] + " lobby"; }
        if (it.name == "CloseButton" && FriendsOpen()) return "Close friends list";
        if (IsPlayer(vmk) && it.name == "BattleSlotStateFlag") return "Status" + PlayerState(it.vm);
        if (IsPlayer(vmk) && it.name == "BattleslotLabelObject") { auto t = Texts(it.sel); if (!t.empty()) return t[0] + (InLobby() ? PlayerState(it.vm) : ""); }
        if (it.name == "BattleSlotStateFlag" && vmk == "MenuButtonViewModel" && InLobby()) return "Slot menu, invite a friend or add a computer player";
    }
    if (it.view == "MenuFooterView") {
        if (it.name == "MenuModule_ChatSocial_Simple") return "Open the chat";
        if (it.kind == EDIT) { Il2CppObject* ph = CallName(it.sel, "get_placeholder"); std::string p = Alive(ph) && IsA(ph, cText) ? TextOf(ph) : ""; return "Chat, " + p; }
        if (vmk == "MenuButtonViewModel") { auto t = Texts(it.sel); if (t.size() == 1 && t[0] == "Not Ready") return "Not Ready, you are ready now"; }
    }
    if (it.name == "PowerButton") return "Exit game";
    if (it.name == "BattleSlotStateFlag" && it.view == "PartyLobbyView") return it.vm && ShortClass(it.vm) == "AIPlayerViewModel" ? "Computer player's slot" : it.vm && ShortClass(it.vm) == "LocalPlayerViewModel" ? "Your slot" : "Invite a friend"; if (it.name == "ClosePartyIcon") return "Friends list, invite to your party";
    if (it.view == "PartyLobbyView") {
        if (it.name == "DropDownElementImageOverlapVariant") return "Starting position";
        if (it.name == "DropDownElementColorVariant") return "Colour";
        if (it.name == "DropDownElement") return "Team";
        if (it.name == "DropDownElementImageVariant") return "Faction";
        if (it.name == "DropDownElementHeroVariant") return "Commander";
        if (it.name == "BattleslotLabelObject") { auto t = Texts(it.sel); if (!t.empty()) return t[0] + (it.vm && ShortClass(it.vm) == "AIPlayerViewModel" ? ", menu" : ""); }
        if (it.name == "AdvancedAISettingsButton") return "AI settings";
    }
    if (it.kind == TEXT) return Join(Texts(it.sel));
    if (it.view == "ControlsRemappingPopUpView" && it.name.rfind("ControlMenuInteractableButton", 0) == 0) { std::string k = Join(Texts(it.sel)); return "Key, " + (k.empty() ? std::string("none") : k) + ", Enter to change it"; }
    std::string vmName = it.vm ? ShortClass(it.vm) : "";
    auto g = [&](const char* getter) { std::string s = it.vm ? Clean(CallStr(it.vm, getter)) : ""; return IsId(s) || !HasLetter(s) ? std::string() : s; };
    if (vmName == "ScenarioSelectionItemViewModel") {
        std::string s = g("get_ScenarioTitle"), t = g("get_MissionType"), n = g("get_SlotCount");
        if (t.empty()) t = Localised(it.vm, Clean(CallStr(it.vm, "get_MissionType")));
        if (!s.empty()) return s + (t.empty() ? "" : ", " + t) + (n.empty() ? "" : ", " + n + (n == "1" ? " player" : " players"));
    }
    if (vmName == "PlayerAvatarViewModel") {
        std::string u = it.vm ? Clean(CallStr(it.vm, "get_UnitIdentifier")) : ""; size_t p = u.find('_'); if (p != std::string::npos) u = u.substr(p + 1);
        std::string t = Join(Texts(it.sel)); u = Pretty(u); if (!u.empty()) u[0] = (char)toupper((unsigned char)u[0]);
        return "Portrait " + u + (t.empty() ? "" : ", " + t);
    }
    if (vmName == "StartingPositionViewModel") return "Starting position " + Join(Texts(it.sel));
    if (vmName == "CampaignViewModel" || vmName == "CampaignFactionFilterViewModel") { std::string s = CampaignName(it); if (!s.empty()) return s; }
    if (vmName == "LeaderboardPageViewModel") return "Page " + Join(Texts(it.sel));
    if (vmName == "MultiplayerLobbyBrowserListTabViewModel") return "Sort by " + Join(Texts(it.sel));
    if (it.kind == SLIDER || it.kind == TOGGLE || it.kind == DROPDOWN) { std::string n = g("get_Name"); if (!n.empty()) return n; }
    if (it.settings) {
        std::string n = Clean(CallStr(it.vm, "get_Name")), k = ShortClass(it.vm); std::vector<std::string> t = Texts(it.sel);
        t.erase(std::remove(t.begin(), t.end(), n), t.end());
        if (!n.empty() && it.kind == S_ROW) return k == "TelemetrySettingViewModel" ? n + (CallBool(it.vm, "get_Value") ? ", on" : ", off") : t.empty() ? n : n + ", " + Join(t);
        if (!n.empty() && it.kind != BUTTON) return n;
        if (!n.empty()) return n + ", " + (!t.empty() ? Join(t) : k == "KeyMappingSettingViewModel" ? "no key" : k.rfind("Color", 0) == 0 ? "colour picker" : "button");
    }
    if (it.kind == EDIT) {
        Il2CppObject* ph = CallName(it.sel, "get_placeholder"); std::string p = Alive(ph) && IsA(ph, cText) ? TextOf(ph) : "";
        if (it.name.find("(TMP)") != std::string::npos && it.view.find("SaveGame") != std::string::npos) return "Name of the save";
        return p.empty() ? it.fallback : p;
    }
    if (IsA(it.sel, cMultiDropdown)) return "Filter";
    if (it.kind == DROPDOWN || it.kind == SLIDER) {
        std::string s = it.fallback; size_t q;
        for (const char* w : { " Dropdown", " Drop Down", "Drop Down Element", " Component" }) if ((q = s.find(w)) != std::string::npos) s.erase(q, strlen(w));
        return Clean(s);
    }
    std::vector<std::string> t = Texts(it.sel, it.view == "IISView");
    if (t.empty() && it.vm && IsA(it.vm, cInteractableVM))
        for (const char* g : { "get_Title", "get_ButtonText" }) { std::string s = Clean(CallStr(it.vm, g)); if (HasLetter(s)) { t.push_back(s); break; } }
    if (t.empty() && it.kind == TOGGLE) {   // a toggle's text stands beside it
        Il2CppObject* tr = CallName(it.sel, "get_transform"); Il2CppObject* up = tr ? CallName(tr, "get_parent") : nullptr;
        if (Alive(up) && InChildren(up, cSelectable).size() <= 1) t = Texts(up);
    }
    if (it.view == "IISView" && t.size() > 1) t.erase(t.begin(), t.end() - 1);
    if (!t.empty()) return Join(t);
    // No text of its own: its tooltip's title, then its icon's name, then its own.
    if (Il2CppObject* tb = On(it.sel, cTooltip)) if (Il2CppObject* pl = CallName(tb, "GetTooltipPayload")) { std::string s = Clean(CallStr(pl, "get_Title")); if (HasLetter(s) && s.size() < 60) return s; }
    if (it.name == "GenericMenuIconButton" && it.vm) {
        std::string i = Lower(Clean(CallStr(it.vm, "get_Icon")));
        if (i.find("close") != std::string::npos || i.find("cancel") != std::string::npos || i.find("exit") != std::string::npos || i.find("_x") != std::string::npos) return "Close";
        if (i.find("left") != std::string::npos || i.find("prev") != std::string::npos) return "Previous";
        if (i.find("right") != std::string::npos || i.find("next") != std::string::npos) return "Next";
        if (HasLetter(i)) return Pretty(i);
    }
    {
        std::string i = Lower(Sprites(it.sel));
        for (auto& w : std::vector<std::pair<const char*, const char*>>{ { "close", "Close" }, { "cancel", "Close" }, { "cross", "Close" }, { "exit", "Close" }, { "leftarrow", "Previous" }, { "arrow_left", "Previous" }, { "arrowleft", "Previous" }, { "prev", "Previous" }, { "arrow_right", "Next" }, { "arrowright", "Next" }, { "next", "Next" } })
            if (it.name.rfind("GenericMenuIconButton", 0) == 0 && i.find(w.first) != std::string::npos) return w.second;
        if (it.name.rfind("GenericMenuIconButton", 0) == 0 && (it.view == "SettingsWindowView" || it.view == "LoadSaveGameWindowView" || it.view == "SaveGameWindowView")) return "Close";
    }
    return it.fallback;
}
static std::vector<std::string> Options(const Item& it, int& cur);
static std::string ColourName(float r, float g, float b);
static std::string ValueOf(const Item& it) {
    switch (it.kind) {
    case TOGGLE: if (Alive(CallName(it.sel, "get_group"))) return CallBool(it.sel, "get_isOn") ? "selected" : ""; return CallBool(it.sel, "get_isOn") ? "checked" : "not checked";
    case SLIDER: { if (it.vm) { std::string s = Clean(CallStr(it.vm, "get_ValueText")); if (HasLetter(s)) return s; } float lo = CallFloat(it.sel, "get_minValue"), hi = CallFloat(it.sel, "get_maxValue", 1), v = CallFloat(it.sel, "get_value");
        return CallBool(it.sel, "get_wholeNumbers") || hi - lo > 5 ? Fmt("%.0f", v) : Fmt("%.0f percent", hi > lo ? (v - lo) / (hi - lo) * 100 : 0); }
    case DROPDOWN: { if (IsA(it.sel, cMultiDropdown)) return Join(Texts(it.sel)); { int cur; auto o = Options(it, cur); if (cur >= 0 && cur < (int)o.size() && !o[cur].empty()) return o[cur]; } Il2CppObject* c = CallName(it.sel, "get_captionText"); std::string s = Alive(c) ? TextOf(c) : ""; return s.empty() ? Join(Texts(it.sel)) : s; }
    case EDIT: { if (it.settings) {   // a colour setting: its code and what that looks like
            std::string s = Clean(CallStr(it.sel, "get_text")); if (s.empty()) s = Clean(CallStr(it.vm, "get_HexPlaceHolderText")); if (s.empty()) s = Clean(CallStr(it.vm, "get_PlaceHolderText"));
            if (s.size() == 6 && s.find_first_not_of("0123456789ABCDEFabcdef") == std::string::npos) { unsigned c = strtoul(s.c_str(), nullptr, 16); return ColourName((c >> 16) / 255.0f, (c >> 8 & 255) / 255.0f, (c & 255) / 255.0f) + ", " + s; }
            if (!s.empty()) return s;
        }
        std::string s = Clean(CallStr(it.sel, "get_text")); return s.empty() ? "empty" : s; }
    case S_RADIO: case S_SLIDER: return Clean(CallStr(it.vm, "get_ValueText"));
    case S_DROPDOWN: return Clean(CallStr(it.vm, "get_Item"));
    case S_ONOFF: case S_CHECK: return CallBool(it.vm, "get_Value") ? "on" : "off";
    default: return "";
    }
}
static const char* RoleOf(const Item& it) {
    if (MainTab(it) || SubTab(it) || it.name.find("TabButton") != std::string::npos || it.name == "GenericMenuInteractableButtonActivateable") return it.view == "PartyLobbyView" ? "radio button" : "tab"; if (it.vm && ShortClass(it.vm) == "FoldoutElementViewModel") return "heading"; switch (it.kind) { case TOGGLE: if (Alive(CallName(it.sel, "get_group"))) return ""; return "check box"; case S_CHECK: return "check box"; case SLIDER: case S_SLIDER: return "slider"; case DROPDOWN: case S_DROPDOWN: case S_RADIO: return "combo box"; case EDIT: return "edit"; default: return ""; }
}
static bool Enabled(const Item& it) { if (it.kind == TEXT) return true; return Alive(it.sel) && CallBool(it.sel, "IsInteractable", true); }
static std::string Tip(const Item& it) {
    if (it.name.rfind("Planet", 0) == 0 && it.view == "CampaignIngameView") return "";
    if (it.settings) { std::string c = Clean(CallStr(it.vm, "get_Content")); if (HasLetter(c)) return c; }
    if (it.vm && ShortClass(it.vm) == "CampaignViewModel") { std::string c = Localised(it.vm, Clean(CallStr(it.vm, "get_CampaignDescription"))); if (HasLetter(c)) return c; }
    Il2CppObject* tb = On(it.sel, cTooltip);
    if (!tb) { auto v = InChildren(it.sel, cTooltip); if (!v.empty()) tb = v[0]; }
    std::string s;
    auto both = [&](const std::string& a, const std::string& b) { s = HasLetter(a) ? a : ""; if (HasLetter(b) && b != a) s += (s.empty() ? "" : ". ") + b; };
    if (tb) if (Il2CppObject* pl = CallName(tb, "GetTooltipPayload")) both(Clean(CallStr(pl, "get_Title")), Clean(CallStr(pl, "get_Content")));
    if (s.empty() && it.vm && IsA(it.vm, cInteractableVM)) both(Clean(Str(Ref(it.vm, "_toolTipTitle"))), Clean(Str(Ref(it.vm, "_toolTipContent"))));
    return s;
}
static std::string Describe(Item& it, int i, int n) {
    it.label = LabelOf(it);
    std::string s = it.label, v = ValueOf(it), r = RoleOf(it);
    if (!v.empty() && v != s) s += (s.empty() ? "" : ", ") + v;
    if (it.vm && IsA(it.vm, cInteractableVM) && it.kind == BUTTON && !it.settings) {
        if (Selected(it)) s += ", selected";
        if (Bool(it.vm, "_isLocked")) s += ", locked";
        if (Bool(it.vm, "_isCompleted")) s += ", completed";
    }
    if (!r.empty()) s += ", " + r;
    if (!Enabled(it)) { s += ", unavailable"; if (it.view == "MenuFooterView") { std::string w = FooterNote(); if (!w.empty()) s += ": " + w; } }
    return s + (it.count ? Fmt(", %d of %d", it.pos, it.count) : Fmt(", %d of %d", i + 1, n));
}

// ---------- what covers what ----------
static bool ScreenRect(Il2CppObject* sel, Il2CppObject* view, Vec2& lo, Vec2& hi) {
    static Il2CppArray* corners; static MethodInfo* gwc = Method(Class("UnityEngine", "RectTransform"), "GetWorldCorners", 1);
    if (!corners) { corners = array_new(Class("UnityEngine", "Vector3"), 4); gchandle_new(corners, true); }
    Il2CppObject* tr = CallName(sel, "get_transform"); if (!tr || !IsA(tr, Class("UnityEngine", "RectTransform"))) return false;
    void* a[] = { corners }; Call(gwc, tr, a);
    Vec3* c = (Vec3*)corners->data; Vec3 one = c[0], two = c[2];
    Il2CppObject* cam = nullptr;
    if (view) { Il2CppObject* canvas = CallName(view, "get_Canvas"); if (Alive(canvas) && CallInt(canvas, "get_renderMode") != 0) { cam = CallName(canvas, "get_worldCamera"); if (!Alive(cam)) cam = nullptr; } }
    void* b[] = { cam, &one }; Il2CppObject* r = Call(mW2S, nullptr, b); if (!r) return false; lo = *(Vec2*)object_unbox(r);
    b[1] = &two; r = Call(mW2S, nullptr, b); if (!r) return false; hi = *(Vec2*)object_unbox(r);
    if (lo.x > hi.x) std::swap(lo.x, hi.x);
    if (lo.y > hi.y) std::swap(lo.y, hi.y);
    return true;
}
static bool ScreenPoint(Il2CppObject* sel, Il2CppObject* view, Vec2& out) {
    Vec2 lo, hi; if (!ScreenRect(sel, view, lo, hi)) return false;
    out = { (lo.x + hi.x) / 2, (lo.y + hi.y) / 2 }; return true;
}
static Il2CppObject* EventSystem() { Il2CppObject* e = Call(mEventSystem, nullptr); return Alive(e) ? e : nullptr; }
static Il2CppObject* NewPointer(Il2CppObject* es) {
    Il2CppClass* k = Class("UnityEngine.EventSystems", "PointerEventData"); Il2CppObject* p = object_new(k); void* a[] = { es };
    Call(Method(k, ".ctor", 1), p, a); return p;
}
// The event says the pointer is over this object: the game's buttons do nothing otherwise.
static void Aim(Il2CppObject* p, Il2CppObject* go) {
    for (const char* f : { "<pointerCurrentRaycast>k__BackingField", "<pointerPressRaycast>k__BackingField", "<pointerEnter>k__BackingField", "<pointerClick>k__BackingField", "<rawPointerPress>k__BackingField" })
        if (void* at = FieldPtr(p, f)) gc_wbarrier_set_field(p, (void**)at, go);
}
static void SetVec2(Il2CppObject* o, const char* field, Vec2 v) { if (void* p = FieldPtr(o, field)) *(Vec2*)p = v; }
// The object on top at a point of the screen, the one a click there goes to.
static Il2CppObject* ObjectAt(Vec2 pt) {
    Il2CppObject* es = EventSystem(); if (!es) return nullptr;
    Il2CppObject* mod = CallName(es, "get_currentInputModule"); Il2CppObject* list = Alive(mod) ? Ref(mod, "m_RaycastResultCache") : nullptr; if (!list) return nullptr;
    Il2CppObject* p = NewPointer(es); SetVec2(p, "<position>k__BackingField", pt);
    void* a[] = { p, list }; Call(mRaycastAll, es, a);
    if (Int(list, "_size") <= 0) return nullptr;
    auto arr = (Il2CppArray*)Ref(list, "_items"); if (!arr) return nullptr;
    Il2CppObject* go = arr->data[0]; if (!Alive(go)) return nullptr;
    return go;
}
// A click at the control's middle (or a little beside it) reaches it.
static std::vector<std::string> rejected; static bool explain;   // for Ctrl+F12
static bool Reachable(Il2CppObject* sel, Vec2 lo, Vec2 hi) {
    static MethodInfo* childOf = Method(Class("UnityEngine", "Transform"), "IsChildOf", 1);
    Il2CppObject* tr = CallName(sel, "get_transform"); float w = hi.x - lo.x, h = hi.y - lo.y;
    for (float fx : { 0.5f, 0.15f, 0.85f, 0.95f, 0.05f }) {
        Il2CppObject* go = ObjectAt({ lo.x + w * fx, lo.y + h * 0.5f }); if (!go) continue;
        Il2CppObject* t = CallName(go, "get_transform"); void* a[] = { tr }; Il2CppObject* r = t ? Call(childOf, t, a) : nullptr;
        if (r && *(bool*)object_unbox(r)) return true;
        if (t && On(t, cPoolView)) { void* b[] = { t }; r = Call(childOf, tr, b); if (r && *(bool*)object_unbox(r) && InChildren(t, cSelectable).size() <= 2) return true; }   // its own row takes the click
        if (explain && fx == 0.5f) { std::string p; Il2CppObject* x = t; for (int i = 0; Alive(x) && i < 5; i++) { p = Name(x) + "/" + p; x = CallName(x, "get_parent"); } rejected.push_back(Name(sel) + Fmt(" (%.0f,%.0f to %.0f,%.0f) is under ", lo.x, lo.y, hi.x, hi.y) + p); }
    }
    return false;
}
static bool ReachableAt(Il2CppObject* sr, Vec2 lo, Vec2 hi) {   // some point of the list's window belongs to the list
    static MethodInfo* childOf = Method(Class("UnityEngine", "Transform"), "IsChildOf", 1);
    Il2CppObject* tr = CallName(sr, "get_transform");
    for (float fy : { 0.5f, 0.25f, 0.75f, 0.1f, 0.9f }) for (float fx : { 0.5f, 0.2f }) {
        Il2CppObject* go = ObjectAt({ lo.x + (hi.x - lo.x) * fx, lo.y + (hi.y - lo.y) * fy }); if (!go) continue;
        Il2CppObject* t = CallName(go, "get_transform"); void* a[] = { tr }; Il2CppObject* r = t ? Call(childOf, t, a) : nullptr;
        if (r && *(bool*)object_unbox(r)) return true;
    }
    return false;
}
// Pure decoration: a bare Selectable nothing happens on.
static bool Inert(Il2CppObject* sel) {
    std::string k = ClassName(sel);
    if ((k != "UnityEngine.UI.Selectable" && k != "UnityEngine.UI.Button") || On(sel, cButtonBinding) || On(sel, cClickBinding)) return false;
    if (k == "UnityEngine.UI.Selectable") return true;
    Il2CppObject* ev = CallName(sel, "get_onClick"); if (!ev) return false;
    Il2CppObject* calls = Ref(ev, "m_Calls"); Il2CppObject* rt = calls ? Ref(calls, "m_RuntimeCalls") : nullptr;
    return CallInt(ev, "GetPersistentEventCount") == 0 && (!rt || Int(rt, "_size") == 0);
}

// ---------- building the list ----------
// The campaign pages in the order they are used: what to play, then the difficulty, then the start buttons.
static void ArrangeCampaign(std::vector<Item*>& v) {
    bool camp = false, mis = false; for (auto* it : v) { if (it->view == "CampaignSelectionView") camp = true; if (it->view == "CampaignMissionSelectionView") mis = true; }
    if (!camp && !mis) return;
    std::vector<Il2CppObject*> order; for (auto* it : v) if (it->vm && ShortClass(it->vm) == "CampaignSelectionViewModel") { Il2CppObject* c = CallName(it->vm, "get_Campaigns"); Il2CppObject* l = c ? (Il2CppObject*)Ref(c, "items") : nullptr; if (l) order = List(l); break; }
    for (auto* it : v) {
        if (it->name.rfind("CampaignSelectionItem", 0) == 0) { size_t p = std::find(order.begin(), order.end(), it->vm) - order.begin(); it->order = p < order.size() ? (int)(order.size() - p) : 1 + (int)('9' - (it->path.size() > 1 ? it->path[it->path.size() - 2] : '0')); if (it->order > 9) it->order = 9; }   // the game keeps them last to first
        else if (it->name.find("CampaignFilter") != std::string::npos) it->order = 10;
        else if (it->name.rfind("ScenarioSelectionInteractable", 0) == 0) it->order = 20;
        else if (it->name.rfind("DifficultyDropdown", 0) == 0) it->order = 30;
        else if (it->name.find("Continue") != std::string::npos) it->order = 31;
        else if (it->name.find("Start") != std::string::npos) it->order = 32;
        else it->order = 33;
    }
    std::stable_sort(v.begin(), v.end(), [](Item* a, Item* b) { return a->order < b->order; });
    for (int kind : { 0, 10, 20 }) { std::vector<Item*> g; for (auto* it : v) if (kind ? it->order == kind : it->order < 10 && it->name.rfind("CampaignSelectionItem", 0) == 0) g.push_back(it); for (int i = 0; i < (int)g.size(); i++) { g[i]->pos = i + 1; g[i]->count = (int)g.size(); } }
}
static std::vector<Il2CppObject*> Selectables() {
    std::vector<Il2CppObject*> v; auto arr = (Il2CppArray*)StaticRef(cSelectable, "s_Selectables"); FieldInfo* f = Field(cSelectable, "s_SelectableCount");
    int n = 0; if (f) field_static_get_value(f, &n); if (!arr) return v;
    for (int i = 0; i < n && i < (int)arr->length; i++) if (arr->data[i]) v.push_back(arr->data[i]); return v;
}
static size_t Signature() {
    size_t s = 1469598103934665603ull; for (auto p : Selectables()) s = (s ^ (size_t)p) * 1099511628211ull; return s;
}
static bool ShownControl(Il2CppObject* sel) {
    if (!ActiveOn(sel)) return false;
    // A hidden group (a window fading or closed) hides everything in it.
    Il2CppObject* grp = InParent(sel, cCanvasGroup);
    for (int guard = 0; grp && guard < 12; guard++) {
        if (CallFloat(grp, "get_alpha", 1) < 0.05f) return false;
        if (CallBool(grp, "get_ignoreParentGroups")) break;
        grp = Above(grp, cCanvasGroup);
    }
    return true;
}
// Items in the order they are seen: at every level of the hierarchy the parts are taken row by row, left to right.
static void Arrange(std::vector<Item*>& v, size_t depth) {
    if (v.size() < 2 || depth > 60) return;
    struct Part { int index; std::vector<Item*> items; float lx, ly, hx, hy; };
    std::vector<Part> parts; std::vector<Item*> own;
    for (auto* it : v) {
        if (depth >= it->chain.size()) { own.push_back(it); continue; }
        Part* p = nullptr; for (auto& q : parts) if (q.items[0]->chain[depth].first == it->chain[depth].first) { p = &q; break; }
        if (!p) { parts.push_back({ it->chain[depth].second, {}, it->lo.x, it->lo.y, it->hi.x, it->hi.y }); p = &parts.back(); }
        p->items.push_back(it); p->lx = std::min(p->lx, it->lo.x); p->ly = std::min(p->ly, it->lo.y); p->hx = std::max(p->hx, it->hi.x); p->hy = std::max(p->hy, it->hi.y);
    }
    for (auto& p : parts) Arrange(p.items, depth + 1);
    std::stable_sort(parts.begin(), parts.end(), [](const Part& a, const Part& b) { return a.hy != b.hy ? a.hy > b.hy : a.index < b.index; });
    std::vector<Part> rows; 
    for (size_t i = 0; i < parts.size();) {
        size_t j = i + 1;   // one row: the parts beside the first one
        while (j < parts.size()) { float over = parts[i].hy < parts[j].hy ? parts[i].hy - parts[j].ly : parts[j].hy - std::max(parts[i].ly, parts[j].ly), h = std::min(parts[i].hy - parts[i].ly, parts[j].hy - parts[j].ly); if (over < h * 0.5f) break; j++; }
        std::stable_sort(parts.begin() + i, parts.begin() + j, [](const Part& a, const Part& b) { return a.lx < b.lx; });
        i = j;
    }
    v = own; for (auto& p : parts) for (auto* it : p.items) v.push_back(it);
}
// The planet between missions. Its missions are places on the globe, not buttons: they are listed here, and pressing
// one does what a click on its marker does (CampaignMissionOverheadViewModel.FocusPosition).
static Il2CppObject* planet; static void* planetH;
static Il2CppObject* PlanetView() {
    if (InBattle()) return nullptr; if (planet && ActiveOn(planet)) return planet;
    static DWORD next; DWORD now = GetTickCount(); if (now < next) return nullptr; next = now + 700;
    std::map<std::string, Il2CppObject*> w; static DWORD slowAt; if (ShownWindows(w)) { if (!w.count("CampaignIngameViewModel")) { if (now < slowAt) return nullptr; slowAt = now + 15000; } } else next = now + 4000;
    if (planetH) { gchandle_free(planetH); planetH = nullptr; } planet = nullptr;
    for (auto v : AllOfType(Class("Assets.Code.UI.com.kingart.dow.ui.Views", "CampaignIngameView"))) if (ActiveOn(v)) { planet = v; planetH = gchandle_new(v, true); Log("PLANET found"); }
    return planet;
}
static std::vector<Il2CppObject*> PlanetMissions(Il2CppObject* vm) {
    std::vector<Il2CppObject*> v; Il2CppObject* mod = CallName(CallName(vm, "get_CampaignDynamicOverheadInfoWindow"), "get_DynamicOverheadInfoModule"); Il2CppObject* c = mod ? (Il2CppObject*)Ref(mod, "_elements") : nullptr; Il2CppObject* l = c ? (Il2CppObject*)Ref(c, "items") : nullptr;
    if (l) for (auto o : List(l)) if (o && ShortClass(o) == "CampaignMissionOverheadViewModel" && !Clean(CallStr(o, "get_MissionName")).empty()) v.push_back(o); return v;
}
static void AddPlanet(std::vector<std::pair<Item, Il2CppObject*>>& all, std::map<Il2CppObject*, ViewInfo>& byView) {
    Il2CppObject* pv = PlanetView(); if (!pv) return; Il2CppObject* vm = CallName(pv, "get_ViewModel"); if (!vm) return;
    if (!byView.count(pv)) { Il2CppObject* canvas = CallName(pv, "get_Canvas"); byView[pv] = { pv, "CampaignIngameView", Alive(canvas) ? CallInt(canvas, "get_sortingOrder") : 0 }; }
    Il2CppObject* talk = CallName(vm, "get_CampaignDialog"); int i = 0;
    if (talk && CallBool(vm, "get_IsDialogPlaying")) { Item it; it.sel = pv; it.vm = talk; it.name = "PlanetSkipDialogue"; it.view = "CampaignIngameView"; it.path = "9998.0000."; it.order = 30; all.push_back({ it, pv }); }
    auto ms = PlanetMissions(vm); for (auto m : ms) { Item it; it.sel = pv; it.vm = m; it.name = "PlanetMission"; it.view = "CampaignIngameView"; it.path = Fmt("9999.%04d.", i); it.order = 20; it.pos = ++i; it.count = (int)ms.size(); all.push_back({ it, pv }); }
}
static bool IsPlanet(const Item& it) { return it.name == "PlanetMission" || it.name == "PlanetSkipDialogue"; }
static void Build(std::vector<Item>& out, std::vector<ViewInfo>& vs) {
    std::set<Il2CppObject*> rows; std::map<Il2CppObject*, ViewInfo> byView; std::vector<std::pair<Item, Il2CppObject*>> all;
    for (auto sel : Selectables()) {
        if (!Alive(sel) || IsA(sel, cScrollbar) || !ShownControl(sel) || Inert(sel)) continue;
        Il2CppObject* view = OuterView(sel); std::string vn = view ? ShortClass(view) : "";
        if (SkipView(vn) || Name(sel) == "PhotosensitivityDisclaimer" || Name(sel).rfind("EmptyInteractable", 0) == 0) continue;
        Item it; it.sel = sel; it.name = Name(sel); it.view = vn; it.fallback = Pretty(it.name);
        if (vn == "PartyLobbyView" && it.name == "AdvancedAISettingsButton") continue;   // the slot's own button opens the same menu
        if (vn == "PartyLobbyView" && it.name == "BattleSlotStateFlag") { Il2CppObject* t = Target(sel); std::string tn = t ? ShortClass(t) : ""; if (tn == "AIPlayerViewModel" || tn == "LocalPlayerViewModel") continue; }
        Il2CppObject* row = nullptr; Il2CppObject* svm = RowTarget(sel, &row);
        if (svm) {
            // One item per setting. Other controls of its row (the arrows, the row itself) are left out, except a
            // colour's picker and a key's bindings, which are items of their own.
            std::string k = ShortClass(svm); Kind sk = BUTTON; bool rowItself = Name(sel).rfind("SettingListItem", 0) == 0;
            if (k == "SliderSettingViewModel") sk = S_SLIDER; else if (k == "DropdownSettingViewModel" || k == "LanguageSettingViewModel") sk = S_DROPDOWN;
            else if (k == "BinaryButtonSettingViewModel") sk = S_ONOFF; else if (k == "BinaryCheckSettingViewModel") sk = S_CHECK;
            else if (k == "RadioSelectionSettingViewModel") sk = S_RADIO; else if (k == "InfoTextSettingViewModel" || k == "TelemetrySettingViewModel") sk = S_ROW;
            else if (rowItself || (k == "KeyMappingSettingViewModel" && Name(sel).rfind("ControlMenuInteractableButton", 0) != 0)) continue;
            it.vm = svm; it.settings = true; it.kind = sk;
            if (sk != BUTTON) {
                if (!rows.insert(row).second) {   // the row's own slider or drop-down speaks for it, whichever control came first
                    bool better = (sk == S_SLIDER && IsA(sel, cSlider)) || (sk == S_DROPDOWN && (IsA(sel, cDropdown) || IsA(sel, cTmpDropdown))) || (sk == S_CHECK && IsA(sel, cToggle)) || (sk == S_ROW && rowItself);
                    if (better) for (auto& a : all) if (a.first.vm == svm) { a.first.sel = sel; a.first.name = it.name; a.first.path = PathOf(sel); }
                    continue;
                }
            }
        } else it.vm = Target(sel);
        if (it.kind == BUTTON) {
            if (IsA(sel, cInput)) it.kind = EDIT; else if (svm) ; else if (IsA(sel, cInput)) it.kind = EDIT; else if (IsA(sel, cDropdown) || IsA(sel, cTmpDropdown) || IsA(sel, cMultiDropdown)) it.kind = DROPDOWN;
            else if (IsA(sel, cSlider)) it.kind = SLIDER; else if (IsA(sel, cToggle)) it.kind = TOGGLE;
        }
        if (it.kind == BUTTON && it.vm && ShortClass(it.vm) == "BinaryCheckOptionViewModel") continue;   // its check box is listed
        if (it.vm && ShortClass(it.vm) == "LobbyBrowserSlotViewModel") it.id = CallStr(it.vm, "get_Id");
        if (vn == "CampaignSelectionView" && (it.name == "PreviousButton" || it.name == "NextButton")) continue;   // the list has them all
        if (vn == "CampaignMissionSelectionView" && (it.name == "PreviousButton" || it.name == "NextButton" || it.name == "RandomButton" || it.name.rfind("StartingPosition", 0) == 0)) continue;
        if (vn == "MatchResultView" && it.name.find("Banner") != std::string::npos && Texts(sel).empty()) continue;
        it.path = PathOf(sel);
        if (view && !byView.count(view)) {
            Il2CppObject* canvas = CallName(view, "get_Canvas"); byView[view] = { view, vn, Alive(canvas) ? CallInt(canvas, "get_sortingOrder") : 0 };
        }
        all.push_back({ it, view });
    }
    for (auto& v : byView) {   // rows that are only text, such as a leaderboard's
        const std::string& n = v.second.name; bool yes = false;
        for (const char* w : { "Leaderboard", "Profile", "Result", "Credits" }) if (n.find(w) != std::string::npos) yes = true;
        if (!yes) continue;
        std::vector<Il2CppObject*> taken;
        for (auto p : InChildren(v.first, cPoolView)) {
            if (!Alive(p) || !InParent(p, cScrollRect) || !ShownControl(p) || !InChildren(p, cSelectable).empty()) continue;
            bool inside = false; for (Il2CppObject* up = Above(p, cPoolView); up && !inside; up = Above(up, cPoolView)) inside = std::find(taken.begin(), taken.end(), up) != taken.end();
            if (inside || Texts(p).empty()) continue;
            taken.push_back(p); if (taken.size() > 250) break;
            Item it; it.sel = p; it.kind = TEXT; it.name = Name(p); it.view = n; it.path = PathOf(p); all.push_back({ it, v.first });
        }
    }
    AddPlanet(all, byView);
    bool popup = false; for (auto& v : byView) if (IsPopup(v.second.name)) popup = true;
    RECT rc; GetClientRect(gameWnd, &rc); { Il2CppClass* sc = Class("UnityEngine", "Screen"); Il2CppObject *w = Call(Method(sc, "get_width", 0), nullptr), *h = Call(Method(sc, "get_height", 0), nullptr); if (w && h) { rc.right = *(int*)object_unbox(w); rc.bottom = *(int*)object_unbox(h); } }
    std::map<Il2CppObject*, bool> listOk;
    for (auto& a : all) {
        Item& it = a.first; Vec2 lo, hi;
        if (popup && !IsPopup(it.view)) continue;
        if (it.kind == TEXT) { ScreenRect(it.sel, a.second, it.lo, it.hi); out.push_back(it); continue; }
        if (IsPlanet(it)) { out.push_back(it); continue; }
        if (it.name.rfind("CampaignSelectionItem", 0) == 0) { out.push_back(it); continue; }   // the banners slide: one out of the picture is still there
        if (ScreenRect(it.sel, a.second, lo, hi)) {
            it.lo = lo; it.hi = hi;
            if (hi.x - lo.x < 2 || hi.y - lo.y < 2) continue;
            Vec2 pt = { (lo.x + hi.x) / 2, (lo.y + hi.y) / 2 };
            bool off = pt.x < 0 || pt.y < 0 || pt.x > rc.right || pt.y > rc.bottom, away = false;
            // A row scrolled out of its list is still there; scrolling brings it in. Lists that slide sideways (the
            // news) show one page at a time, so what is outside of those is left out.
            if (Il2CppObject* sr = InParent(it.sel, cScrollRect)) {
                Il2CppObject* vp = CallName(sr, "get_viewport"); Vec2 vl, vh; if (!Alive(vp)) vp = CallName(sr, "get_transform");
                if (Alive(vp) && ScreenRect(vp, a.second, vl, vh) && vh.x - vl.x > 2 && vh.y - vl.y > 2 && pt.x >= vl.x && pt.x <= vh.x && CallBool(sr, "get_vertical"))
                    if (pt.y < vl.y + 2 || pt.y > vh.y - 2) {   // only when the list's own window can be reached itself
                        auto c = listOk.find(sr); if (c == listOk.end()) c = listOk.emplace(sr, ReachableAt(sr, vl, vh)).first;
                        if (!c->second) continue;
                        away = true;
                    }
            }
            if (off && !away) { if (explain) rejected.push_back(it.name + Fmt(" is off screen at %.0f,%.0f", pt.x, pt.y)); continue; }
            if (!away && !Reachable(it.sel, lo, hi)) continue;
        }
        out.push_back(it);
    }
    for (auto& v : byView) vs.push_back(v.second);
    std::sort(vs.begin(), vs.end(), [](const ViewInfo& x, const ViewInfo& y) { return x.order != y.order ? x.order < y.order : x.name < y.name; });
    std::map<std::string, int> rank; int r = 0;
    for (auto& v : vs) { if (v.name == "MainMenuNavigationView") rank[v.name] = -1000; else if (v.name == "PartyLobbyView" || v.name == "FriendListView") rank[v.name] = 900; else if (v.name == "MenuFooterView") rank[v.name] = 1000; else rank[v.name] = r++; }
    std::map<int, std::vector<Item*>> byRank; for (auto& it : out) byRank[rank[it.view]].push_back(&it);
    std::vector<Item> sorted;
    for (auto& g : byRank) {
        for (auto* it : g.second) {
            Il2CppObject* t = CallName(it->sel, "get_transform");
            for (int i = 0; Alive(t) && i < 60; i++) { it->chain.push_back({ t, CallInt(t, "GetSiblingIndex") }); t = CallName(t, "get_parent"); }
            std::reverse(it->chain.begin(), it->chain.end());
        }
        Arrange(g.second, 0);
        // A long list comes after the controls round it, however far it is scrolled.
        std::stable_partition(g.second.begin(), g.second.end(), [](Item* it) { return it->name.rfind("LeaderboardSlot", 0) != 0 && it->name.rfind("LobbyBrowserSlot", 0) != 0; });
        ArrangeCampaign(g.second); std::stable_partition(g.second.begin(), g.second.end(), [](Item* it) { return it->name == "PlanetMission"; });
        for (auto* it : g.second) { it->chain.clear(); sorted.push_back(*it); }
    }
    out.swap(sorted);
    // Whose player slot a control belongs to: the name in the same row.
    std::map<std::string, std::string> who; std::vector<std::string> slots;
    auto rowOf = [](const Item& it) { size_t p = it.view == "PartyLobbyView" ? it.path.find(".0003.0004.0000.0002.") : std::string::npos; if (p != std::string::npos) p += 15; return p == std::string::npos || it.path.size() < p + 10 ? std::string() : it.path.substr(0, p + 10); };
    for (auto& it : out) { std::string r = rowOf(it); if (r.empty()) continue; if (std::find(slots.begin(), slots.end(), r) == slots.end()) slots.push_back(r); if (it.name == "BattleslotLabelObject") { auto t = Texts(it.sel); if (!t.empty()) who[r] = it.vm && ShortClass(it.vm) == "MenuButtonViewModel" ? std::string("empty") : t[0]; } }
    for (auto& it : out) { std::string r = rowOf(it); if (!r.empty() && who.count(r)) it.group = Fmt("Player %d, ", (int)(std::find(slots.begin(), slots.end(), r) - slots.begin()) + 1) + who[r]; }
    for (auto& it : out) if (it.name == "Blocker" || it.name == "ContextMenuCloser") for (auto& x : out) x.group.clear();
    Item found; bool menu = false;
    for (auto& it : out) if (it.name == "Blocker" || it.name == "ContextMenuCloser") { found = it; menu = true; }
    if (menu) out.erase(std::remove_if(out.begin(), out.end(), [](const Item& it) { return it.name == "Blocker" || it.name == "ContextMenuCloser" || it.name == "BattleslotLabelObject"; }), out.end());
    if (closer.h) gchandle_free(closer.h);
    closer = Item(); if (menu) { closer = found; closer.h = gchandle_new(closer.sel, true); closer.hv = nullptr; closer.vm = nullptr; }
    for (auto& it : out) { it.h = gchandle_new(it.sel, true); if (it.vm) it.hv = gchandle_new(it.vm, true); }
}
static std::string KeyOf(const Item& it) { if (!it.id.empty()) return it.view + "|LOBBY|" + it.id; return it.view + "|" + it.path + "|" + it.name; }

// ---------- speaking ----------
// What the mouse would do over it: highlight, details panels. Not the tooltip (F1 reads that at once).
static void Hover(Item& it, bool in) {
    if (IsPlanet(it)) return;
    Il2CppObject* es = EventSystem(); Il2CppObject* go = Go(it.sel); if (!es || !go) return;
    Il2CppObject* p = NewPointer(es); void* h = gchandle_new(p, true); Aim(p, go); Vec2 pt;
    if (ScreenPoint(it.sel, OuterView(it.sel), pt)) SetVec2(p, "<position>k__BackingField", pt);
    for (auto c : Components(go)) if (Alive(c) && !IsA(c, cTooltip)) CallName(c, in ? "OnPointerEnter" : "OnPointerExit", { p });
    gchandle_free(h);
}
static std::string lastView, lastGroup;
static void SpeakFocus(bool interrupt) {
    if (focus < 0 || focus >= (int)items.size()) return;
    Item& it = items[focus]; std::string s = Describe(it, focus, (int)items.size());
    lastSaid = s;
    if (setDescriptions != 2) {
        std::string t = it.name.rfind("CampaignSelectionItem", 0) == 0 ? std::string() : Tip(it);
        if (t == it.label) t = ""; else if (t.rfind(it.label + ". ", 0) == 0) t = t.substr(it.label.size() + 2);
        if (setDescriptions == 1) { size_t e = t.find(". "); if (e != std::string::npos) t = t.substr(0, e + 1); }
        if (!t.empty()) s += ". " + t;
    }
    if (it.view != lastView && !lastView.empty() && !IsPopup(it.view)) s = ViewTitle(it.view) + ". " + s;
    lastView = it.view;
    if (!it.group.empty() && it.group != lastGroup) s = it.group + ". " + s;
    lastGroup = it.group;
    Speak(s, interrupt);
}
// A row out of its list's window is scrolled into it.
static void ScrollTo(Item& it) {
    Il2CppObject* sr = InParent(it.sel, cScrollRect); if (!sr) return;
    Il2CppObject *content = CallName(sr, "get_content"), *vp = CallName(sr, "get_viewport"), *tr = CallName(it.sel, "get_transform");
    if (!Alive(content) || !Alive(vp) || !tr) return;
    static MethodInfo* itp = MethodT(Class("UnityEngine", "Transform"), "InverseTransformPoint", { "UnityEngine.Vector3" });
    Il2CppObject *pos = CallName(tr, "get_position"), *rv = CallName(vp, "get_rect"), *rc = CallName(content, "get_rect");
    if (!pos || !rv || !rc || !itp) return;
    Vec3 w = *(Vec3*)object_unbox(pos); void* a[] = { &w }; Il2CppObject *lo = Call(itp, vp, a), *lc = Call(itp, content, a); if (!lo || !lc) return;
    float *V = (float*)object_unbox(rv), *C = (float*)object_unbox(rc);   // x, y, width, height
    float y = ((Vec3*)object_unbox(lo))->y, cy = ((Vec3*)object_unbox(lc))->y;
    if ((y < V[1] + 20 || y > V[1] + V[3] - 20) && C[3] > V[3]) {
        float norm = (cy - C[1] - V[3] / 2) / (C[3] - V[3]); norm = norm < 0 ? 0 : norm > 1 ? 1 : norm;
        CallName(sr, "set_verticalNormalizedPosition", { &norm });
    }
}
static void SetFocus(int i) {
    lostAt = 0;
    if (items.empty()) { if (Il2CppObject* es = EventSystem()) if (!CallBool(es, "get_sendNavigationEvents", true)) { bool on = true; CallName(es, "set_sendNavigationEvents", { &on }); }
        if (keyboardOff && !keyboardOnAt && !settingsOpen) keyboardOnAt = GetTickCount() + 200; focus = -1; return; }
    int n = (int)items.size(), old = focus;
    focus = ((i % n) + n) % n;
    rememberedFocus[screenKey] = KeyOf(items[focus]);
    SpeakFocus(true);      // speech first, then the rest
    if (old >= 0 && old < n && old != focus && Alive(items[old].sel)) Hover(items[old], false);
    if (Alive(items[focus].sel)) { Hover(items[focus], true); ScrollTo(items[focus]); }
}

// ---------- pressing ----------

static void Press(Item& it) {
    if (IsPlanet(it)) {
        Log("PRESS " + it.name + " \"" + it.label + "\""); DWORD t = GetTickCount(); rebuildAt = t + 200; pressedAt = t;
        if (it.name == "PlanetSkipDialogue") { CallName(it.vm, "Skip"); Speak("Dialogue skipped"); return; }
        newsView = screenView; newsBefore.clear(); for (auto& v : views) if (v.name == screenView && Alive(v.view)) for (auto& x : Texts(v.view)) newsBefore.insert(x);
        CallName(it.vm, "FocusPosition"); sayAt = t + 300; sayKey = KeyOf(it); newsAt = t + 900; return;
    }
    Il2CppObject* es = EventSystem(); Il2CppObject* go = Go(it.sel); if (!es || !go) return;
    if (!Enabled(it)) { Speak("unavailable"); return; }
    Il2CppObject* p = NewPointer(es); void* h = gchandle_new(p, true); Aim(p, go); Vec2 pt;
    if (ScreenPoint(it.sel, OuterView(it.sel), pt)) { SetVec2(p, "<position>k__BackingField", pt); SetVec2(p, "<pressPosition>k__BackingField", pt); }
    bool yes = true; int one = 1; CallName(p, "set_eligibleForClick", { &yes }); CallName(p, "set_clickCount", { &one }); CallName(p, "set_pointerPress", { go });
    if (MainTab(it) || SubTab(it) || it.name == "SettingsButton") { tabPressAt = GetTickCount(); tabPressView = screenView; }
    newsView = screenView; newsBefore.clear(); for (auto& v : views) if (v.name == screenView && Alive(v.view)) for (auto& t : Texts(v.view)) newsBefore.insert(t);
    Log(Fmt("PRESS \"%s\" (%s in %s)", it.label.c_str(), it.name.c_str(), it.view.c_str()));
    auto comps = Components(go); std::vector<void*> hs; for (auto c : comps) if (c) hs.push_back(gchandle_new(c, true));
    for (const char* m : { "OnPointerDown", "OnPointerUp", "OnPointerClick" })
        for (auto c : comps) if (Alive(c) && !IsA(c, cTooltip)) CallName(c, m, { p });
    for (auto x : hs) gchandle_free(x);
    gchandle_free(h);
    DWORD now = GetTickCount(); rebuildAt = now + 120; sayAt = now + 250; sayKey = KeyOf(it); pressedAt = now; newsAt = std::string(RoleOf(it)) == "tab" ? 0 : now + 700; if (it.name.rfind("CampaignSelectionItem", 0) == 0) { newsAt = 0; storyAt = now + 500; storyKey = KeyOf(it); }
}
static void PointerUp(Item& it) {   // a slider's value is kept when the mouse lets go
    Il2CppObject* es = EventSystem(); Il2CppObject* go = Go(it.sel); if (!es || !go) return;
    Il2CppObject* p = NewPointer(es); void* h = gchandle_new(p, true); Aim(p, go);
    for (auto c : Components(go)) if (Alive(c)) CallName(c, "OnPointerUp", { p });
    gchandle_free(h);
}
static std::string ColourName(float r, float g, float b) {
    float mx = std::max(r, std::max(g, b)), mn = std::min(r, std::min(g, b)), d = mx - mn;
    if (mx < 0.12f) return "black";
    if (d < 0.1f * mx) return mx > 0.85f ? "white" : mx > 0.4f ? "grey" : "dark grey";
    float h = mx == r ? fmodf((g - b) / d + 6, 6) : mx == g ? (b - r) / d + 2 : (r - g) / d + 4; h *= 60;
    const char* n = h < 12 ? "red" : h < 38 ? "orange" : h < 65 ? "yellow" : h < 90 ? "lime" : h < 155 ? "green" : h < 195 ? "light blue" : h < 250 ? "blue" : h < 290 ? "purple" : h < 345 ? "pink" : "red";
    std::string s = n; if (s == "orange" && mx < 0.6f) s = "brown";
    return (mx < 0.45f && s != "brown" ? "dark " : d < 0.35f * mx ? "pale " : "") + s;
}
// A drop-down entry: its text, or what its tooltip calls it, or its colour.
static std::string OptionText(Il2CppObject* o) {
    std::string s = Clean(CallStr(o, "get_text")), t = Clean(CallStr(o, "get_TooltipTitle"));
    if (HasLetter(s) && !IsId(s)) return s;
    if (HasLetter(t) && !IsId(t)) return t;
    if (!HasLetter(s)) if (float* c = (float*)FieldPtr(o, "m_Color")) return ColourName(c[0], c[1], c[2]);
    return Pretty(s);
}
static std::vector<std::string> Options(const Item& it, int& cur) {
    std::vector<std::string> v; cur = -1;
    if (it.kind == S_DROPDOWN || it.kind == S_RADIO) {
        Il2CppObject* col = CallName(it.vm, "get_ListItem"); std::string now = CallStr(it.vm, it.kind == S_RADIO ? "get_ValueText" : "get_Item");
        for (auto s : List(col ? Ref(col, "items") : nullptr)) { if (Str(s) == now) cur = (int)v.size(); v.push_back(Clean(Str(s))); }
        if (it.kind == S_RADIO) cur = CallInt(it.vm, "get_Index", cur);
    } else if (it.kind == DROPDOWN && !IsA(it.sel, cMultiDropdown)) {
        for (auto o : List(CallName(it.sel, "get_options"))) v.push_back(OptionText(o));
        cur = CallInt(it.sel, "get_value", -1);
    } else if (it.kind == S_ONOFF) { v = { "off", "on" }; cur = CallBool(it.vm, "get_Value") ? 1 : 0; }
    else if ((it.kind == SLIDER || it.kind == S_SLIDER) && IsA(it.sel, cSlider)) {
        if (it.kind == SLIDER && CallBool(it.sel, "get_wholeNumbers")) {   // a few named steps (the skirmish settings)
            int a = (int)CallFloat(it.sel, "get_minValue"), b = (int)CallFloat(it.sel, "get_maxValue", 1); if (b - a > 20) return v;
            std::string lo = it.vm ? Clean(CallStr(it.vm, "get_MinValueText")) : "", mid = it.vm ? Clean(CallStr(it.vm, "get_MidValueText")) : "", hi = it.vm ? Clean(CallStr(it.vm, "get_MaxValueText")) : "", now = it.vm ? Clean(CallStr(it.vm, "get_ValueText")) : "";
            cur = (int)lroundf(CallFloat(it.sel, "get_value")) - a;
            for (int i = a; i <= b; i++) { std::string t = i - a == cur ? now : i == a ? lo : i == b ? hi : (i - a) * 2 == b - a ? mid : ""; v.push_back(HasLetter(t) ? t : Fmt("step %d", i - a + 1)); }
            return v;
        }
        for (int i = 0; i <= 10; i++) v.push_back(Fmt("%d percent", i * 10));        float lo = CallFloat(it.sel, "get_minValue"), hi = CallFloat(it.sel, "get_maxValue", 1), x = CallFloat(it.sel, "get_value"); if (hi > lo) cur = (int)lroundf((x - lo) / (hi - lo) * 10);
    }
    return v;
}
static void Choose(Item& it, int row) {
    Log(Fmt("PRESS choice %d for \"%s\"", row, it.label.c_str()));
    if (it.kind == S_DROPDOWN) {
        Il2CppObject* col = CallName(it.vm, "get_ListItem"); auto v = List(col ? Ref(col, "items") : nullptr);
        if (row < (int)v.size()) CallName(it.vm, "set_Item", { v[row] });
    } else if (it.kind == S_RADIO) CallName(it.vm, "set_Index", { &row });
    else if (it.kind == DROPDOWN) CallName(it.sel, "set_value", { &row });
    else if (it.kind == S_ONOFF) CallName(it.vm, row ? "On" : "Off");
    else {
        float lo = CallFloat(it.sel, "get_minValue"), hi = CallFloat(it.sel, "get_maxValue", 1), x = it.kind == SLIDER && CallBool(it.sel, "get_wholeNumbers") ? lo + row : lo + (hi - lo) * row / 10;
        CallName(it.sel, "set_value", { &x }); PointerUp(it);
    }
    sayAt = GetTickCount() + 120;
}
static void Adjust(Item& it, int dir) {   // Left / Right on a setting
    if (!Enabled(it)) { Speak("unavailable"); return; }
    if (it.kind == S_SLIDER || it.kind == S_RADIO) CallName(it.vm, dir > 0 ? "Plus" : "Mines");
    else if (it.kind == S_ONOFF) CallName(it.vm, dir > 0 ? "On" : "Off");
    else if (it.kind == S_DROPDOWN || it.kind == DROPDOWN) {
        int cur; auto v = Options(it, cur); if (v.empty()) return;
        int n = std::max(0, std::min((int)v.size() - 1, cur + dir)); if (n != cur) Choose(it, n);
    } else if (it.kind == SLIDER) {
        float lo = CallFloat(it.sel, "get_minValue"), hi = CallFloat(it.sel, "get_maxValue", 1), x = CallFloat(it.sel, "get_value");
        float step = CallBool(it.sel, "get_wholeNumbers") ? std::max(1.0f, floorf((hi - lo) / 20)) : (hi - lo) / 20;
        x = std::max(lo, std::min(hi, x + dir * step)); CallName(it.sel, "set_value", { &x }); PointerUp(it);
    } else return;
    Speak(ValueOf(it)); lastSaid = Describe(it, focus, (int)items.size());
}

// ---------- the game's own keyboard ----------
// While a list of choices or the mod's settings are open the game must not see the keys (Escape would leave the
// screen underneath), so its Input System keyboard is switched off meanwhile.
static void* keyboardHandle;
static Il2CppObject* keyboard;
static void GameKeyboard(bool on) {
    if (on == !keyboardOff) return;
    Il2CppClass* is = Class("UnityEngine.InputSystem", "InputSystem");
    if (on) { void* a[] = { keyboard }; Call(Method(is, "EnableDevice", 1), nullptr, a); gchandle_free(keyboardHandle); keyboard = nullptr; keyboardOff = false; }
    else {
        keyboard = Call(Method(Class("UnityEngine.InputSystem", "Keyboard"), "get_current", 0), nullptr); if (!keyboard) return;
        keyboardHandle = gchandle_new(keyboard, true); bool keep = false; void* a[] = { keyboard, &keep }; Call(Method(is, "DisableDevice", 2), nullptr, a); keyboardOff = true;
    }
    Log(on ? "Game keyboard on" : "Game keyboard off");
}

// ---------- Ctrl+F12 writes what the mod sees to the log ----------
static void Dump(const char* why) {
    Log(Fmt("ITEMS %s: screen '%s', %d items", why, screenKey.c_str(), (int)items.size()));
    for (auto& v : views) Log(Fmt("  view %s order %d", v.name.c_str(), v.order));
    for (int i = 0; i < (int)items.size(); i++) {
        Item& it = items[i]; std::string d = Describe(it, i, (int)items.size()), t = Tip(it);
        Log("  " + d + " | " + it.name + " | " + it.view + " | " + it.path + " | " + ClassName(it.sel) + (it.vm && IsA(it.vm, cInteractableVM) ? " icon " + CallStr(it.vm, "get_Icon") + (it.name.find("Icon") != std::string::npos ? " [" + Sprites(it.sel) + "]" : "") : "") + " | vm " + (it.vm ? ClassName(it.vm) : "-") + " | tip: " + t);
    }
}
static std::string AllText() {
    std::vector<std::string> out; std::set<std::string> seen;
    for (int i = (int)views.size() - 1; i >= 0; i--) {
        bool listed = false; for (auto& it : items) if (it.view == views[i].name) listed = true;
        if (!listed || !Alive(views[i].view)) continue;
        keepNumbers = views[i].name == "MatchResultView"; for (auto& t : Texts(views[i].view)) if (seen.insert(t).second || (keepNumbers && OnlyNumber(t))) out.push_back(t); keepNumbers = false;
    }
    if (IsFrame(screenView)) {
        static MethodInfo* find = MethodT(Class("UnityEngine", "Object"), "FindObjectsByType", { "System.Type", "UnityEngine.FindObjectsSortMode" });
        int sort = 0; void* a[] = { TypeOf(cView), &sort }; Il2CppObject* arr = Call(find, nullptr, a); void* h = arr ? gchandle_new(arr, true) : nullptr;
        for (auto v : Array(arr)) { std::string n = ShortClass(v); if (Alive(v) && !IsFrame(n) && !SkipView(n)) for (auto& t : Texts(v)) if (seen.insert(t).second) out.push_back(t); }
        if (h) gchandle_free(h);
    }
    return Join(out, ". ");
}

// ---------- loading screens ----------
// They have no controls. Their texts (the map, what it is about, the tip) are read when one comes up, then the
// progress at each quarter; "Match started" when it is gone.
static std::vector<Il2CppObject*> ViewsNow(void*& h) {
    static MethodInfo* find = MethodT(Class("UnityEngine", "Object"), "FindObjectsByType", { "System.Type", "UnityEngine.FindObjectsSortMode" });
    int sort = 0; void* a[] = { TypeOf(cView), &sort }; Il2CppObject* arr = Call(find, nullptr, a); h = arr ? gchandle_new(arr, true) : nullptr; return Array(arr);
}
static DWORD startedWait; static DWORD loadWatchUntil; static bool loading; static int loadQuarter; static std::set<std::string> loadSaid;
// Films and the story screens between missions: what they write on the screen, and the lines for Ctrl+F7.
static bool film, scene; static int loadPercent;
static void StoryViews() {
    void* h = nullptr; bool f = false, sc = false;
    for (auto v : ViewsNow(h)) {
        if (!Alive(v)) continue; std::string n = ShortClass(v);
        if (n == "MoviePlayerWindowView") { f = true; Il2CppObject* vm = CallName(v, "get_ViewModel"); static std::string chy, sub; std::string c = Clean(CallStr(vm, "get_CurrentChyronsText")), s = Clean(CallStr(vm, "get_CurrentSubtitleText")); if (c != chy) { chy = c; if (!c.empty()) { Log("CHYRON " + c); Speak(c, false); } } if (s != sub) { sub = s; if (!s.empty()) Log("SUBTITLE " + s); } }
        else if (n == "InGameSequenceHUDView") { sc = true; NoteLine(CallName(CallName(v, "get_ViewModel"), "get_DialogModule")); }
    }
    if (h) gchandle_free(h);
    if (f != film) { film = f; Log(f ? "FILM" : "FILM over"); Speak(f ? "Film, Escape skips it" : "Film over", false); }
    if (sc != scene) { scene = sc; Log(sc ? "SCENE" : "SCENE over"); if (sc) Speak("Cutscene, Escape skips it", false); }
}
static void LoadingTick() {
    static DWORD next; DWORD now = GetTickCount(); if (now < next) return; if (!loadWatchUntil) { if (!items.empty() || InBattle()) return; loadWatchUntil = now + 20000; } next = now + 500; struct Pace { DWORD t0, &n; ~Pace() { DWORD t = GetTickCount(); n = t + std::max<DWORD>(500, (t - t0) * 30); } } pace{ now, next };   // never more than a few percent of the loading time
    if (!items.empty()) { loadWatchUntil = 0; loading = false; return; }
    if (InBattle() && !loading && !film && !scene) {   // in a match the game's own list tells whether there is anything to look for
        std::map<std::string, Il2CppObject*> w; if (ShownWindows(w)) { bool any = false; for (auto& x : w) for (const char* p : { "Loading", "MoviePlayer", "SequenceHUD" }) if (x.first.find(p) != std::string::npos) any = true; if (!any) { loadWatchUntil = 0; return; } }
    }
    void* h = nullptr; bool seen = false; std::string say; int percent = -1;
    for (auto v : ViewsNow(h)) {
        if (!Alive(v) || ShortClass(v).find("Loading") == std::string::npos || !ActiveOn(v)) continue;
        auto t = Texts(v); if (t.empty()) continue;
        seen = true;
        for (auto& s : t) {
            if (s.size() <= 5 && s.back() == '%') { percent = atoi(s.c_str()); loadPercent = percent; continue; }
            if (s.size() > 2 && loadSaid.insert(s).second) say += (say.empty() ? "" : ". ") + s;
        }
    }
    if (h) gchandle_free(h);
    if (seen) {
        loadWatchUntil = now + 8000;
        if (!loading) { loading = true; loadQuarter = 0; StoryReset(); film = scene = false; Log("SCREEN loading"); Speak("Loading" + (say.empty() ? "" : ". " + say), true); }
        else if (!say.empty()) Speak(say, false);
        if (percent >= 0 && percent / 25 > loadQuarter) { loadQuarter = percent / 25; if (loadQuarter < 4) Speak(Fmt("%d percent", percent), false); }
    } else if (loading) { loading = false; loadWatchUntil = now + 3000; loadSaid.clear(); Log("SCREEN loaded"); startedWait = now + 8000; }
    else { if (now > loadWatchUntil) { loadWatchUntil = 0; loadSaid.clear(); } StoryViews(); }
}

// ---------- every tick ----------
// The part of the page an item belongs to: the tabs, a list, the controls round it, the party, the bottom bar.
static std::string Section(const Item& it) {
    if (MainTab(it)) return "tabs"; if (SubTab(it)) return "subtabs"; if (it.view == "MainMenuNavigationView") return "buttons";
    if (it.order) return Fmt("campaign %d", it.order < 10 ? 1 : it.order < 30 ? it.order : 30);
    if (!it.id.empty()) return it.view + " rows"; if (it.name.rfind("LeaderboardSlot", 0) == 0 || it.name.rfind("ScenarioSelectionInteractable", 0) == 0) return it.view + " list";
    if (it.view == "PartyLobbyView" && !it.group.empty()) return it.group;
    return it.view;
}
// Windows the game does not close with Escape: what closes them. A slot's menu is closed by its own button.
static bool escapeOurs;
static int SlotMenuItem() { if (closer.sel) return -1; for (int i = 0; i < (int)items.size(); i++) if (items[i].name == "GenericMenuInteractableButton_BattleSlotItem(Clone)") return i; return -1; }
static int EscapeItem() {
    int s = SlotMenuItem();
    if (s >= 0) { std::string p = items[s].path; for (int i = 0; i < (int)items.size(); i++) if (items[i].name == "BattleSlotStateFlag" && p.compare(0, items[i].path.size() - 5, items[i].path, 0, items[i].path.size() - 5) == 0) return i; }
    if (screenView == "MatchmakingPopupView") for (int i = 0; i < (int)items.size(); i++) if (items[i].view == screenView && items[i].name == "CancelButton") return i;
    if (FriendsOpen()) for (int i = 0; i < (int)items.size(); i++) if (items[i].view == "PartyLobbyView" && items[i].name == "CloseButton") return i;
    return -1;
}
static void CloseSlotMenus() { Il2CppObject* c = CallName(ViewVm("PartyLobbyView"), "get_PlayerSlots"); Il2CppObject* l = c ? (Il2CppObject*)Ref(c, "items") : nullptr; bool no = false; if (l) for (auto s : List(l)) for (const char* g : { "get_EmptySlot", "get_AssignedPlayer" }) if (Il2CppObject* x = CallName(s, g)) if (CallBool(x, "get_ContextMenuVisible")) CallName(x, "set_ContextMenuVisible", { &no }); }
static std::string MainView() {   // the window in front that is not the frame around it
    std::string best;
    for (auto& v : views) {
        bool listed = false; for (auto& it : items) if (it.view == v.name) { listed = true; break; }
        if (listed && (best.empty() || !IsFrame(v.name))) best = v.name;
    }
    return best;
}
// The page: the window, and in the main menu the tabs that are selected.
static std::string PageTitle(const std::string& mv) {
    if (closer.sel) return "Menu";
    if (mv == "MatchResultView") for (auto& v : views) if (v.name == mv && Alive(v.view)) {   // who won, and on which map
        Il2CppObject* vm = CallName(v.view, "get_ViewModel"); std::string r = CallBool(vm, "get_MatchDraw") ? "Draw" : CallBool(vm, "get_LocalPlayerIsWinner") ? "Victory" : "Defeat"; auto t = Texts(v.view); return r + (t.empty() ? "" : ". " + t[0]);
    }
    if (FriendsOpen()) return "Friends list";
    if (mv == "MultiplayerLobbyView") return "Multiplayer lobby";
    std::string a, b; for (auto& it : items) { if (MainTab(it) && Selected(it)) a = LabelOf(it); if (SubTab(it) && Selected(it)) b = LabelOf(it); }
    if (mv == "CampaignIngameView") if (Il2CppObject* p = PlanetVm()) { std::string t = LocalText(Clean(CallStr(p, "get_FactionTitle"))), q = LocalText(Clean(CallStr(p, "get_Title"))); return "Campaign map" + (t.empty() ? "" : ", " + t) + (q.empty() || q == t ? "" : ", " + q); }
    if (a.empty() && b.empty()) return ViewTitle(mv);
    return a.empty() ? b : b.empty() ? a : a + ", " + b;
}
static std::set<std::string> popupSaid;
static void Rebuild(bool quietly = false) {
    std::vector<Item> now; std::vector<ViewInfo> vs; Build(now, vs);
    bool had = focus >= 0 && focus < (int)items.size();
    std::string oldKey = had ? KeyOf(items[focus]) : "", oldLabel = had ? items[focus].label : "";
    int oldCount = (int)items.size(); std::set<std::string> oldKeys; for (auto& it : items) oldKeys.insert(KeyOf(it));
    std::string oldView = had ? items[focus].view : "", oldPath = had ? items[focus].path : "";
    items.swap(now); Drop(now); views = vs;
    std::string mv = MainView();
    if (items.empty()) { if (Il2CppObject* es = EventSystem()) if (!CallBool(es, "get_sendNavigationEvents", true)) { bool on = true; CallName(es, "set_sendNavigationEvents", { &on }); }
        if (keyboardOff && !keyboardOnAt && !settingsOpen) keyboardOnAt = GetTickCount() + 200; focus = -1; if (!screenKey.empty()) { loadWatchUntil = GetTickCount() + 20000; loadSaid.clear(); Log("SCREEN none"); screenKey.clear(); lastView.clear(); } if (listOpen) { listOpen = false; keyboardOnAt = GetTickCount() + 200; } return; }
    if (Il2CppObject* es = EventSystem()) if (CallBool(es, "get_sendNavigationEvents")) { bool off = false; CallName(es, "set_sendNavigationEvents", { &off }); }
    std::string key = mv + "|" + (IsPopup(mv) ? "" : PageTitle(mv));
    if (key != screenKey && !quietly) {
        // A page builds itself up over a few frames: wait until it has been the same for a moment.
        if (key != pendingKey) { pendingKey = key; pendingSince = GetTickCount(); }
        bool oldPage = tabPressAt && GetTickCount() - tabPressAt < 1500 && mv == tabPressView && !IsPopup(mv) && mv != "ArmyPainterView";
        if (closer.sel) oldPage = false;
        if (oldPage || GetTickCount() - pendingSince < (IsFrame(mv) && !closer.sel ? 1200u : InBattle() ? 90u : 180u)) { focus = -1; if (!oldKey.empty()) for (int i = 0; i < (int)items.size(); i++) if (KeyOf(items[i]) == oldKey) focus = i; if (focus < 0) focus = 0; return; }
        if (closer.sel) { GameKeyboard(false); keyboardOnAt = 0; } else if (keyboardOff && !keyboardOnAt) keyboardOnAt = GetTickCount() + 200;
        pendingKey.clear(); tabPressAt = 0; lostAt = 0; screenKey = key; screenView = mv; lastView.clear(); focus = -1;
        if (listOpen) { listOpen = false; keyboardOnAt = GetTickCount() + 200; }
        Log(Fmt("SCREEN %s: %d items", key.c_str(), (int)items.size()));
        if (IsPopup(mv)) {   // a dialog reads its title and message first
            std::vector<std::string> msg; std::set<std::string> labels; for (auto& it : items) labels.insert(LabelOf(it));
            for (auto& v : views) if (v.name == mv && Alive(v.view)) for (auto& t : Texts(v.view)) if (!labels.count(t)) msg.push_back(t);
            if (mv == "TutorialVideoPopUpView") if (Il2CppObject* vm = ViewVm("TutorialVideoPopUpView")) { std::string b = Clean(CallStr(vm, "get_EndCardBulletpointText")); Log("VIDEO " + Clean(CallStr(vm, "get_SourceURL")) + " | " + b); b = KeyNames(b); msg.erase(std::remove_if(msg.begin(), msg.end(), [](const std::string& t) { return t.compare(0, 3, "\xE2\x80\xA2") == 0; }), msg.end()); if (!b.empty()) msg.push_back(b); msg.insert(msg.begin(), "Tutorial"); AddLine(Join(msg, ". ")); }
            if (mv == "ContentRevealMessageView") msg.erase(std::remove_if(msg.begin(), msg.end(), [](const std::string& t) { return OnlyNumber(t); }), msg.end());   // the card's little numbers mean nothing alone
            std::string m = Unbullet(Join(msg, ". ")); if (m.size() > 1500) m = m.substr(0, 1500) + " ... F2 reads all of it";
            popupSaid.clear(); for (auto& t : msg) popupSaid.insert(t);
            Speak(m.empty() ? ViewTitle(mv) : m, true);
        } else { std::string none; if (mv == "LoadSaveGameWindowView") if (Il2CppObject* vm = ViewVm("LoadSaveGameWindowView")) if (CallBool(vm, "get_NoSaveGames")) none = ". No saves"; Speak(PageTitle(mv) + none, true); }
        int start = -1; auto r = rememberedFocus.find(key);
        if (r != rememberedFocus.end()) for (int i = 0; i < (int)items.size(); i++) if (KeyOf(items[i]) == r->second) start = i;
        if (closer.sel) { start = 0; for (int i = 0; i < (int)items.size(); i++) if (Selected(items[i])) { start = i; break; } }
        if (start < 0 && !IsFrame(mv)) for (int i = 0; i < (int)items.size(); i++) if (items[i].view == mv) { if (start < 0) start = i; if ((items[i].kind == BUTTON && Selected(items[i])) || (items[i].kind == TOGGLE && ValueOf(items[i]) == "selected")) { start = i; break; } }
        if (mv == "MainMenuView" && r == rememberedFocus.end()) for (int i = 0; i < (int)items.size(); i++) if (MainTab(items[i]) && Selected(items[i])) { start = i; break; }
        for (int pass = 0; pass < 2 && start < 0; pass++) for (int i = 0; i < (int)items.size(); i++) if ((pass ? MainTab(items[i]) : SubTab(items[i])) && Selected(items[i])) { start = i; break; }
        focus = start < 0 ? 0 : start; rememberedFocus[key] = KeyOf(items[focus]);
        SpeakFocus(false); Dump("new screen");
        return;
    }
    if (key == screenKey) pendingKey.clear();
    if (key == screenKey && IsPopup(mv)) {   // text that faded in later
        std::set<std::string> labels; for (auto& it : items) labels.insert(LabelOf(it));
        for (auto& v : views) if (v.name == mv && Alive(v.view)) for (auto& t : Texts(v.view)) if (!labels.count(t) && !(mv == "TutorialVideoPopUpView" && t.compare(0, 3, "\xE2\x80\xA2") == 0) && popupSaid.insert(t).second && !(mv == "ContentRevealMessageView" && OnlyNumber(t))) Speak(Unbullet(t), false);
    }
    int idx = -1; for (int i = 0; i < (int)items.size(); i++) if (KeyOf(items[i]) == oldKey) { idx = i; break; }
    if (idx < 0 && !oldLabel.empty()) for (int i = 0; i < (int)items.size(); i++) if (LabelOf(items[i]) == oldLabel) { idx = i; break; }
        if (idx >= 0) {
        focus = idx;
        if (!listOpen && !sayAt) {   // its text changed by itself ("Loading" to "Press any key"); a running clock does not count
            auto bare = [](const std::string& s) { std::string o; for (char c : s) if (!isdigit((unsigned char)c)) o += c; return o; };
            std::string d = Describe(items[idx], idx, (int)items.size()), old = lastSaid; lastSaid = d;
            if ((items[idx].view == "IISView" || items[idx].view.find("Loading") != std::string::npos) && !old.empty() && bare(d.substr(0, d.rfind(','))) != bare(old.substr(0, old.rfind(',')))) Speak(d, true);
        }
        return;
    }
    if (listOpen) { listOpen = false; keyboardOnAt = GetTickCount() + 200; }
    if (oldKey.find("|LOBBY|") != std::string::npos) Speak("That lobby is gone");
    // The focused item is gone. New ones in its window: the selected or the first of them (a panel it opened). None:
    // the item nearest to where it was. Never just the same number, which could be "Start Match".
    int start = -1, best = -1;
    for (int pass = 0; pass < 2 && start < 0; pass++) for (int i = 0; i < (int)items.size(); i++)
        if (items[i].view == oldView && !oldKeys.count(KeyOf(items[i])) && (pass || (items[i].kind == BUTTON && Selected(items[i])))) { start = i; break; }
    for (int i = 0; i < (int)items.size() && start < 0; i++) {
        if (items[i].view != oldView) continue;
        size_t same = 0; while (same < oldPath.size() && same < items[i].path.size() && oldPath[same] == items[i].path[same]) same++;
        if ((int)same > best) best = (int)same;
    }
    if (start < 0 && best >= 0) for (int i = 0; i < (int)items.size(); i++) {
        if (items[i].view != oldView) continue;
        size_t same = 0; while (same < oldPath.size() && same < items[i].path.size() && oldPath[same] == items[i].path[same]) same++;
        if ((int)same == best) { start = i; break; }
    }
    if (start < 0) for (int i = 0; i < (int)items.size(); i++) if (items[i].view == mv) { start = i; break; }
    focus = start < 0 ? 0 : start;
    // Right after a press the page is usually on its way out: the new page speaks. Only if none comes is the item said.
    if (GetTickCount() - pressedAt < 1500 && start >= 0 && items[focus].view == oldView && !oldKeys.count(KeyOf(items[focus]))) lostAt = GetTickCount() + 600;
    else if (GetTickCount() - pressedAt < 1500) lostAt = GetTickCount() + 1200; else SpeakFocus(true);
}
static DWORD remapPressAt, remapUntil; static void MultiplayerTick(); static void ChatTick();
// The planet's dialogue (heard from the actors, kept for Ctrl+F7), its choices and its progress text.
static void PlanetTick() {
    static DWORD next; DWORD now = GetTickCount(); if (now < next) return; next = now + 400; static bool talking, deciding; static std::string progress;
    if (!planet || InBattle() || !ActiveOn(planet)) { talking = deciding = false; progress.clear(); return; }
    Il2CppObject* vm = CallName(planet, "get_ViewModel"); if (!vm) return;
    if (Il2CppObject* d = CallName(vm, "get_CampaignDialog")) NoteLine(d);
    bool talk = CallBool(vm, "get_IsDialogPlaying"); if (talk != talking) { talking = talk; rebuildAt = now + 100; Log(talk ? "DIALOGUE" : "DIALOGUE over"); Speak(talk ? "Dialogue" : "Dialogue over", false); }
    Il2CppObject* dec = CallName(vm, "get_CampaignDecision"); bool des = dec && CallBool(dec, "get_IsVisible") && CallBool(vm, "get_IsDecisionPending", true);
    if (des != deciding) { deciding = des; rebuildAt = now + 100; if (des) { std::string t = LocalText(Clean(CallStr(dec, "get_Title"))), s = "Decision" + (t.empty() ? "" : ", " + t); int i = 0; for (const char* g : { "get_OptionLeft", "get_OptionRight" }) if (Il2CppObject* o = CallName(dec, g)) s += Fmt(". Choice %d: ", ++i) + DecisionText(o); Log(s); AddLine(s); Speak(s, false); } }
    std::string pr = LocalText(Clean(CallStr(vm, "get_CampaignProgressText"))); if (pr != progress) { progress = pr; if (!pr.empty() && setDescriptions != 2) { AddLine(pr); Speak(pr, false); } }
}
void MenuTick() {
    static DWORD initAt = GetTickCount() + 1000; DWORD now = GetTickCount();
    if (!ready) { if (failed || now < initAt) return; MenuInit(); return; }
    if (keyboardOff && keyboardOnAt && now >= keyboardOnAt) { keyboardOnAt = 0; GameKeyboard(true); }
    editing = focus >= 0 && focus < (int)items.size() && items[focus].kind == EDIT && Alive(items[focus].sel) && CallBool(items[focus].sel, "get_isFocused");
    if (remapPressAt && now >= remapPressAt && GetAsyncKeyState(VK_RETURN) >= 0 && GetAsyncKeyState(VK_SPACE) >= 0) {
        remapPressAt = 0;
        if (screenView == "ControlsRemappingPopUpView" && focus >= 0 && focus < (int)items.size()) { Press(items[focus]); sayAt = 0; remapUntil = now + 15000; Speak("Press the new key"); }
    }
    if (leaveEditAt && now >= leaveEditAt) { leaveEditAt = 0; LeaveEdit(); if (focus >= 0 && focus < (int)items.size() && items[focus].kind == EDIT) SpeakFocus(true); }
    BattleJobs();
    static DWORD next; if (now < next) return; next = now + 45;
    DWORD p0 = GetTickCount(); BattleTick(); DWORD p1 = GetTickCount(); ChatTick(); DWORD p2 = GetTickCount(); LoadingTick(); DWORD p3 = GetTickCount(); if (p3 - p0 > 45) Log(Fmt("SLOW battle %u, chat %u, loading %u ms", p1 - p0, p2 - p1, p3 - p2));
    if (startedWait) {   // a match it is when its interface or its opening scene is there; the way back to the menus is none
        std::map<std::string, Il2CppObject*> w; bool listed = ShownWindows(w); bool match = InBattle() || w.count("InGameHudViewModel") || w.count("InGameSequenceHUDViewModel");
        if (match || (!listed && items.empty())) { startedWait = 0; Speak("Match started", true); } else if (!items.empty() || now > startedWait) startedWait = 0;
    }
    PlanetTick();
    static size_t sig; static DWORD settleAt[3]; static DWORD periodicAt, matchAt;
    size_t s = Signature();
    if (s != sig) { sig = s; settleAt[0] = now + 60; settleAt[1] = now + 350; settleAt[2] = now + 1000; }
    static size_t winSig; size_t ws = WindowsStamp(); bool opened = ws != winSig; if (opened) { winSig = ws; settleAt[0] = now + 60; settleAt[1] = now + 200; settleAt[2] = now + 600; matchAt = 0; }   // a window opened or closed: look at once
    bool due = opened;
    for (auto& t : settleAt) if (t && now >= t) { t = 0; due = true; }
    if (rebuildAt && now >= rebuildAt) { rebuildAt = 0; due = true; }
    // In a match the interface changes all the time and nothing of it is listed: look only now and then.
    if (items.empty() && pendingKey.empty()) { if (due && now < matchAt) { due = false; settleAt[2] = matchAt; } if (due) matchAt = now + 400; }
    if (!pendingKey.empty()) due = true;
    if (now >= periodicAt) { periodicAt = now + 700; due = true; }   // a window that only faded changes no control
    if (due) { LARGE_INTEGER q0, q1, qf; QueryPerformanceFrequency(&qf); QueryPerformanceCounter(&q0); Rebuild(); QueryPerformanceCounter(&q1); DWORD took = (DWORD)((q1.QuadPart - q0.QuadPart) * 1000 / qf.QuadPart); periodicAt = std::max<DWORD>(periodicAt, GetTickCount() + std::min<DWORD>(2000, took * 50)); if (items.empty()) { matchAt = std::max<DWORD>(matchAt, GetTickCount() + std::min<DWORD>(1000, std::max<DWORD>(400, took * 25))); periodicAt = std::max<DWORD>(periodicAt, matchAt); } static DWORD worst; if (took > worst + 10) { worst = took; Log(Fmt("Reading the screen took %u ms", took)); } }
    if (storyAt && now >= storyAt) { storyAt = 0; for (auto& x : items) if (KeyOf(x) == storyKey && ValueOf(x) == "selected" && setDescriptions != 2) { std::string t = Tip(x); Speak(t + (t.empty() || strchr(".!?", t.back()) ? " " : ". ") + "Enter again for the start button", false); } }
    if (!items.empty()) MultiplayerTick(); else escapeOurs = false;
    if (lostAt && now >= lostAt) { lostAt = 0; if (pendingKey.empty()) SpeakFocus(true); }
    // What a press changed on the page (a map's description, a campaign's story), read after the item itself.
    if (newsAt && now >= newsAt) {
        newsAt = 0;
        if (newsView == screenView && pendingKey.empty() && !IsPopup(screenView) && !closer.sel) {
            std::set<std::string> labels; for (auto& it : items) { labels.insert(LabelOf(it)); for (auto& t : it.kind == TEXT ? std::vector<std::string>() : Texts(it.sel)) labels.insert(t); }
            std::string say; bool table = screenView == "MatchResultView"; keepNumbers = table;
            for (auto& v : views) if (v.name == screenView && Alive(v.view)) for (auto& t : Texts(v.view)) {
                bool letters = !OnlyNumber(t);
                if (!letters && table && !say.empty()) say += " " + t;
                if (letters && !labels.count(t) && !newsBefore.count(t)) say += (say.empty() ? "" : ". ") + t;
            }
            keepNumbers = false; if (say.size() > 800) say = say.substr(0, 800);
            Speak(say, false);
        }
    }
    // Say the focused item again when what it says changed because of a press ("off" to "on").
    if (sayAt && now >= sayAt && focus >= 0 && focus < (int)items.size() && !listOpen) {
        sayAt = 0; if (!pendingKey.empty() || (!sayKey.empty() && sayKey != KeyOf(items[focus]))) { sayKey.clear(); return; } sayKey.clear(); std::string d = Describe(items[focus], focus, (int)items.size());
        if (d != lastSaid) { lastSaid = d; Speak(d, true); }
    }
}

// ---------- multiplayer ----------
static std::vector<Il2CppObject*> Col(Il2CppObject* c) { Il2CppObject* l = c ? (Il2CppObject*)Ref(c, "items") : nullptr; return l ? List(l) : std::vector<Il2CppObject*>(); }
static void MultiplayerTick() {
    static DWORD next; DWORD now = GetTickCount();
    if (chatSayAt && now >= chatSayAt) { chatSayAt = 0; if (focus >= 0 && focus < (int)items.size() && items[focus].kind == EDIT) Speak(LabelOf(items[focus])); }
    if (now < next) return; next = now + 400;
    escapeOurs = EscapeItem() >= 0;
    // A slot's menu that opened: to its first entry.
    static bool hadMenu; int s = SlotMenuItem(); if (s >= 0 && !hadMenu) { Speak("Menu"); SetFocus(s); lastSaid.clear(); } hadMenu = s >= 0;
    // The list of lobbies. The game rebuilds it from scratch every ten seconds and stands still for two or three while
    // it does; the first time it waits as long. Here a waiting answer is taken at once when the list is empty or Refresh
    // was pressed, and else only once a minute. All of it is the window's own business: nothing goes over the network.
    for (const char* n : { "MultiplayerLobbyBrowserView", "LastStandLobbyBrowserView" }) {
        Il2CppObject* vm = ViewVm(n); if (!vm || screenView != n) continue;
        static int lobbies; static DWORD asked; static bool searching; float* every = (float*)FieldPtr(vm, "_secondsUntilNextUpdate");
        int count = (int)Col(CallName(vm, "get_LobbySlots")).size(); bool first = count == 0;
        if (every && *every > 0 && *every < 59) *every = 60;
        if (pressedAt && now - pressedAt < 600 && focus >= 0 && focus < (int)items.size() && items[focus].name == "RefreshButton" && asked != pressedAt) { asked = pressedAt; refreshWanted = now + 15000; Speak("Refreshing", false); }
        Il2CppObject* answer = (Il2CppObject*)Ref(vm, "_retrieveLobbiesResponse");
        if (answer && Int(answer, "_size") > 0 && (first || now < refreshWanted)) {
            CallName(vm, "ApplyLobbyBrowserResponses", { answer }); if (void** f = (void**)FieldPtr(vm, "_retrieveLobbiesResponse")) if (*f == answer) *f = nullptr;
            bool no = false; CallName(vm, "set_UpdatingLobbies", { &no }); CallName(vm, "RefreshFilters"); count = (int)Col(CallName(vm, "get_LobbySlots")).size(); refreshWanted = 0; lobbies = count; rebuildAt = now + 100; Log(Fmt("LOBBIES %d taken", count)); Speak(Fmt(count == 1 ? "%d lobby" : "%d lobbies", count), false);
        }
        bool look = CallBool(vm, "get_LookingForQuickMatch"); if (look != searching) { searching = look; Speak(look ? "Searching for a match" : "The search has stopped", false); }
    }
    // Inside a lobby: chat lines, who is ready, and why the match can't start.
    static std::string note; static std::map<std::string, std::string> players; bool lobby = false; for (auto& v : views) if (v.name == "MultiplayerLobbyView" || v.name == "CoOpLobbyView") lobby = true;
    Il2CppObject* chat = CallName(ViewVm("MenuFooterView"), "get_BaseChatModel");
    if (!lobby || !chat) { if (!lobby) { note.clear(); players.clear(); } return; }
    std::string w = FooterNote(); if (w != note) { note = w; if (!w.empty()) Speak(w, false); }
    std::map<std::string, std::string> cur; for (auto& it : items) if (it.name == "BattleslotLabelObject" && !it.group.empty()) { std::string l = LabelOf(it); cur[it.group.substr(0, it.group.find(','))] = l; }
    if (!players.empty()) for (auto& p : cur) if (players.count(p.first) && players[p.first] != p.second) Speak(p.first + ": " + p.second, false);
    if (!cur.empty()) players = cur;
    for (auto& it : items) if (it.vm && ShortClass(it.vm) == "TimerMenuButtonViewModel" && CallBool(it.vm, "get_HasActiveTimer")) { static std::string was; std::string t = Clean(CallStr(it.vm, "get_TimerText")); if (!t.empty() && t != was) { was = t; Speak(t, false); } }
}

// ---------- chat ----------
// Every chat line (yours come back from the server too) goes into one list of the game's chat client, whatever screen
// is open: lobby, loading, match. What is new in it is read out. The last line read is held, so a list that was
// emptied or made anew is told from one that only grew.
static std::vector<std::string> chatLines; static int chatBack = -1; static DWORD chatBackAt;
static Il2CppObject* chatModel_;
static std::string ChatText(Il2CppObject* msg, const std::string& me) {
    std::string id = Str((Il2CppString*)Ref(msg, "Id")), user = Clean(Str((Il2CppString*)Ref(msg, "User"))), text = Clean(Str((Il2CppString*)Ref(msg, "Msg"))); int type = Int(msg, "Type", 0);
    if (type == 3) {   // "joined", "left": a word of the game's own
        Il2CppObject* l = chatModel_ ? CallName(chatModel_, "get_Localization") : nullptr; std::string s = l && !text.empty() ? Clean(Str(CallName(l, "Localize", { string_new(text.c_str()), nullptr, nullptr }))) : "";
        if (s.empty() || (IsId(s) && IsId(text))) s = text.find("join") != std::string::npos ? "joined" : text.find("le") != std::string::npos && IsId(text) ? "left" : text;
        return user.empty() ? s : user + " " + s;
    }
    if (text.empty()) return "";
    bool mine = !me.empty() && id == me; return std::string(type == 1 ? "Team, " : type == 2 ? "Private, " : "") + (mine ? "You" : user.empty() ? "Someone" : user) + ": " + text;
}
static void ChatTick() {
    static DWORD next; DWORD now = GetTickCount(); if (now < next) return; next = now + 200;
    static Il2CppObject *client, *last; static void *hClient, *hLast, *hModel; static std::string me; static DWORD lookAt;
    if (now >= lookAt) {   // the client stays the same; looked for again now and then
        lookAt = now + (client ? 2000 : 600); Il2CppObject* model = CallName(ViewVm("MenuFooterView"), "get_BaseChatModel"); if (!model) model = BattleChat();
        Il2CppObject* km = model ? CallName(model, "get_KaosManager") : nullptr;
        for (const char* v : { "MultiplayerLobbyBrowserView", "LastStandLobbyBrowserView" }) if (!km) if (Il2CppObject* vm = ViewVm(v)) km = (Il2CppObject*)Ref(vm, "_kaosManager");
        if (model && model != chatModel_) { if (hModel) gchandle_free(hModel); hModel = gchandle_new(model, true); chatModel_ = model; }
        Il2CppObject* c = km ? CallName(km, "get_Chat") : nullptr;
        if (km) { std::string id = CallStr(km, "get_UserId"); if (!id.empty()) me = id; }
        if (c && c != client) {   // what was there before is old news
            if (hClient) gchandle_free(hClient); hClient = gchandle_new(c, true); client = c; if (hLast) { gchandle_free(hLast); hLast = nullptr; } last = nullptr;
            auto v = List((Il2CppObject*)Ref(client, "_chatMessages")); if (!v.empty() && v.back()) { last = v.back(); hLast = gchandle_new(last, true); } Log(Fmt("CHAT client found, %d lines in it", (int)v.size()));
        }
    }
    if (!client) return;
    auto v = List((Il2CppObject*)Ref(client, "_chatMessages")); if (!v.empty() && v.back() == last) return; if (v.empty() && !last) return;
    int from = 0; if (last) { int at = -1; for (int i = (int)v.size() - 1; i >= 0 && at < 0; i--) if (v[i] == last) at = i; from = at >= 0 ? at + 1 : std::max(0, (int)v.size() - 5); }
    for (int i = from; i < (int)v.size(); i++) {
        if (!v[i]) continue; std::string s = ChatText(v[i], me); if (s.empty()) continue;
        chatLines.push_back(s); if (chatLines.size() > 100) chatLines.erase(chatLines.begin()); chatBack = -1; SpeakAlert(s);
    }
    if (hLast) { gchandle_free(hLast); hLast = nullptr; } last = v.empty() ? nullptr : v.back(); if (last) hLast = gchandle_new(last, true);
}
static void ChatHistory(bool newer) {   // Ctrl+F5: the last line, again: the one before; Shift: forward
    if (chatLines.empty()) { Speak("No chat yet"); return; }
    int n = (int)chatLines.size(); DWORD now = GetTickCount(); if (now - chatBackAt > 8000) chatBack = -1; chatBackAt = now;
    if (chatBack < 0) chatBack = n - 1; else if (newer) chatBack = std::min(n - 1, chatBack + 1); else chatBack = std::max(0, chatBack - 1);
    Speak(chatLines[chatBack] + Fmt(", %d of %d", chatBack + 1, n));
}

// ---------- the mod's settings, Ctrl+F1 ----------
static int settingsRow; static const int kRows = 4;
static const char* kRowName[kRows] = { "Speech speed", "Speech volume", "Descriptions in menus", "Trainer keys, Numpad 0, 1 and 2" };
static volatile int& RowValue(int r) { return r == 0 ? setRate : r == 1 ? setVolume : r == 2 ? setDescriptions : setTrainerKeys; }
static std::string RowText(int r) { int v = RowValue(r); if (r == 3) return v ? "on" : "off, the trainer does nothing"; return r == 2 ? (v == 0 ? "full" : v == 1 ? "short, the first sentence" : "off") : Fmt("%d percent", v) + (v == 100 ? ", as NVDA" : ""); }
static std::string RowLine(int r) { return std::string(kRowName[r]) + ", " + RowText(r) + Fmt(", %d of %d", r + 1, kRows); }
// Assigning a key: the game listens for it only after its key field is pressed. The field is pressed a moment after
// Enter is up again (or Enter itself would be taken as the new key), and the next key goes to the game alone.
static bool SettingsKey(WPARAM vk, bool ctrl) {
    if (vk == VK_F1 && ctrl) {
        settingsOpen = !settingsOpen; SaveSettings(); Log(settingsOpen ? "SETTINGS opened" : "SETTINGS closed");
        if (settingsOpen) { GameKeyboard(false); keyboardOnAt = 0; Speak("Settings. " + RowLine(settingsRow)); } else { keyboardOnAt = GetTickCount() + 200; Speak("Settings closed"); }
        return true;
    }
    if (!settingsOpen) return false;
    switch (vk) {
    case VK_UP: settingsRow = (settingsRow + kRows - 1) % kRows; Speak(RowLine(settingsRow)); break;
    case VK_DOWN: settingsRow = (settingsRow + 1) % kRows; Speak(RowLine(settingsRow)); break;
    case VK_LEFT: case VK_RIGHT: {
        int d = vk == VK_RIGHT ? 1 : -1; volatile int& v = RowValue(settingsRow); int x = v;
        x = settingsRow == 0 ? std::max(50, std::min(300, x + d * 10)) : settingsRow == 1 ? std::max(10, std::min(100, x + d * 10)) : settingsRow == 3 ? (d > 0 ? 1 : 0) : std::max(0, std::min(2, x + d));
        v = x; SaveSettings(); Speak(RowText(settingsRow)); break; }
    case VK_ESCAPE: settingsOpen = false; SaveSettings(); keyboardOnAt = GetTickCount() + 200; Speak("Settings closed"); break;
    }
    return true;
}

static void OpenList(Item& it) {
    listRows = Options(it, listCurrent);
    if (listRows.empty()) { Press(it); return; }
    GameKeyboard(false); keyboardOnAt = 0;
    listOpen = true; listRow = listCurrent >= 0 && listCurrent < (int)listRows.size() ? listCurrent : 0;
    Speak(it.label + Fmt(", %d choices. ", (int)listRows.size()) + listRows[listRow] + Fmt(", %d of %d", listRow + 1, (int)listRows.size()) + (listRow == listCurrent ? ", current" : ""));
}
static void CloseList() { listOpen = false; keyboardOnAt = GetTickCount() + 200; }

static void LeaveEdit() {
    if (focus < 0 || focus >= (int)items.size() || items[focus].kind != EDIT || !Alive(items[focus].sel)) return;
    if (CallBool(items[focus].sel, "get_isFocused")) { bool clear = false; CallName(items[focus].sel, "DeactivateInputField", { &clear }); }
    if (Il2CppObject* es = EventSystem()) { void* none = nullptr; CallName(es, "SetSelectedGameObject", { none }); }
}
bool TypingInBox(); static bool BusyKey(WPARAM vk);
bool MenuKey(WPARAM vk) {
    if (!ready) return false;
    bool ctrl = GetKeyState(VK_CONTROL) < 0, shift = GetKeyState(VK_SHIFT) < 0, alt = GetKeyState(VK_MENU) < 0;
    if (remapUntil) {
        if (GetTickCount() > remapUntil || screenView != "ControlsRemappingPopUpView") remapUntil = 0;
        else { if (vk != VK_CONTROL && vk != VK_SHIFT && vk != VK_MENU) { remapUntil = 0; sayKey.clear(); lastSaid.clear(); sayAt = GetTickCount() + 400; } return false; }
    }
    if (alt) return false;
    if (vk == VK_F12 && ctrl) { explain = true; rejected.clear(); Rebuild(true); explain = false; Dump("Ctrl+F12"); if (items.empty()) BattleDump(); { void* vh = nullptr; for (auto v : ViewsNow(vh)) if (Alive(v)) { std::string t = Join(Texts(v), " / "); Log("  window " + ShortClass(v) + (ActiveOn(v) ? "" : " (off)") + ": " + t.substr(0, 700)); } if (vh) gchandle_free(vh); } for (auto& r : rejected) Log("  left out: " + r); Log("TEXT " + AllText()); Speak("Screen written to the log"); return true; }
    if (vk == VK_F7 && ctrl) { if (!keyRepeat) SayLine(shift); return true; }
    if (vk == VK_F5 && ctrl) { if (!keyRepeat) ChatHistory(shift); return true; }
    // A held key moves through lists, but never presses, orders or clicks again and again.
    bool pressing = vk == VK_RETURN || vk == VK_SPACE || vk == VK_OEM_4 || vk == VK_OEM_6 || (vk >= '0' && vk <= '9') || (vk >= VK_F1 && vk <= VK_F12);
    if (keyRepeat && pressing && !editing && !TypingInBox()) return BattleWants(vk, ctrl, shift) || MenuWants(vk, ctrl, shift);
    if (SettingsKey(vk, ctrl)) return true;
    if (BusyKey(vk)) return inCutscene || scene || vk != VK_RETURN;
    if (BattleKey(vk, ctrl, shift)) return true;
    if (ctrl || items.empty() || focus < 0 || focus >= (int)items.size()) return false;
    Item& it = items[focus]; int n = (int)items.size();
    if (!Alive(it.sel)) { Rebuild(true); return true; }
    if (it.kind == EDIT && CallBool(it.sel, "get_isFocused")) {   // typing: every key goes to the box
        if (vk == VK_RETURN) { leaveEditAt = GetTickCount() + 150; return false; }   // Enter goes to the game (it may be its "send"), then the box is left
        if (vk == VK_TAB && it.view == "MenuFooterView") { chatSayAt = GetTickCount() + 250; return false; }   // the game's own: to all, or to the team
        if (vk == VK_TAB || vk == VK_UP || vk == VK_DOWN) { LeaveEdit(); SetFocus(focus + (vk == VK_UP || (vk == VK_TAB && shift) ? -1 : 1)); return true; }
        return false;
    }
    if (listOpen) {
        int c = (int)listRows.size();
        auto say = [&]() { Speak(listRows[listRow] + Fmt(", %d of %d", listRow + 1, c) + (listRow == listCurrent ? ", current" : "")); };
        switch (vk) {
        case VK_UP: listRow = std::max(0, listRow - 1); say(); break;
        case VK_DOWN: listRow = std::min(c - 1, listRow + 1); say(); break;
        case VK_PRIOR: listRow = std::max(0, listRow - 10); say(); break;
        case VK_NEXT: listRow = std::min(c - 1, listRow + 10); say(); break;
        case VK_HOME: listRow = 0; say(); break;
        case VK_END: listRow = c - 1; say(); break;
        case VK_RETURN: case VK_SPACE:
            CloseList(); lastSaid.clear();
            if (listRow == listCurrent) Speak(listRows[listRow] + ", unchanged"); else Choose(it, listRow);
            break;
        case VK_ESCAPE: case VK_TAB: CloseList(); if (closer.sel) keyboardOnAt = 0; Speak("Unchanged"); SpeakFocus(false); break;
        case VK_F3: say(); break;
        }
        return true;
    }
    switch (vk) {
    case VK_ESCAPE: if (closer.sel && Alive(closer.sel)) { Press(closer); Speak("Closed"); return true; } { int e = EscapeItem(); if (e >= 0) { if (items[e].name == "BattleSlotStateFlag") { CloseSlotMenus(); Speak("Closed"); SetFocus(e); rebuildAt = GetTickCount() + 100; } else Press(items[e]); return true; } } return false;
    case VK_UP: SetFocus(focus - 1); return true;
    case VK_DOWN: SetFocus(focus + 1); return true;
    case VK_TAB: SetFocus(focus + (shift ? -1 : 1)); return true;
    case VK_HOME: SetFocus(0); return true;
    case VK_PRIOR: case VK_NEXT: {
        int here = focus; std::string s = Section(items[here]);
        auto Best = [&](int i) { std::string t = Section(items[i]); for (int k = i; k < n && Section(items[k]) == t; k++) if (Selected(items[k]) || ValueOf(items[k]) == "selected") return k; return i; };
        if (vk == VK_NEXT) { int i = here; while (i < n && Section(items[i]) == s) i++; if (i >= n) i = 0; SetFocus(Best(i)); }
        else { int i = here; while (i > 0 && Section(items[i - 1]) == s) i--; if (i == here) { i = here - 1; if (i < 0) i = n - 1; std::string t = Section(items[i]); while (i > 0 && Section(items[i - 1]) == t) i--; } SetFocus(Best(i)); }
        return true; }
    case VK_END: SetFocus(n - 1); return true;
    case VK_LEFT: case VK_RIGHT:
        if (it.kind == TEXT || it.kind == BUTTON || it.kind == S_ROW || it.kind == TOGGLE || it.kind == S_CHECK || it.kind == EDIT) return false;
        Adjust(it, vk == VK_RIGHT ? 1 : -1); return true;
    case VK_RETURN: case VK_SPACE:
        if (!Enabled(it)) { std::string w = it.view == "MenuFooterView" ? FooterNote() : ""; Speak(w.empty() ? "unavailable" : "unavailable: " + w); return true; }
        if (it.kind == TEXT) { SpeakFocus(true); return true; }
        if (it.name.rfind("CampaignSelectionItem", 0) == 0 && ValueOf(it) == "selected") { for (int i = 0; i < n; i++) if (items[i].view == it.view && items[i].order >= 31 && items[i].order <= 32 && Enabled(items[i])) { SetFocus(i); return true; } Speak("It is selected, but it can't be started now"); return true; }
        if (it.view == "CampaignMissionSelectionView" && it.order == 20 && Selected(it)) { for (int i = 0; i < n; i++) if (items[i].view == it.view && items[i].name == "StartButton") { SetFocus(i); return true; } }
        if (it.id.size() && Selected(it)) { Il2CppObject* b = CallName(ViewVm(it.view.c_str()), "get_JoinButton"); for (int i = 0; b && i < n; i++) if (items[i].vm == b) { SetFocus(i); return true; } }
        if (it.kind == EDIT) { CallName(it.sel, "Select"); CallName(it.sel, "ActivateInputField"); Speak("Editing " + it.label); return true; }
        if (it.kind == S_CHECK) { bool v = !CallBool(it.vm, "get_Value"); CallName(it.vm, "set_Value", { &v }); sayAt = GetTickCount() + 60; return true; }
        if (it.kind != BUTTON && it.kind != TOGGLE && it.kind != S_ROW) { OpenList(it); return true; }
        if (it.view == "ControlsRemappingPopUpView" && it.name.rfind("ControlMenuInteractableButton", 0) == 0) { remapPressAt = GetTickCount() + 60; return true; }
        Press(it); return true;
    case VK_F1: { std::string t = Tip(it); Speak(t.empty() ? "No description" : t); return true; }
    case VK_F2: Speak(PageTitle(screenView) + ". " + AllText()); return true;
    case VK_F3: Speak(PageTitle(screenView)); SpeakFocus(false); return true;
    }
    return false;
}

// A key while nothing can be done: what the game is busy with.
static bool BusyKey(WPARAM vk) {
    if (!items.empty() || (InBattle() && !inCutscene)) return false;
    bool asks = (vk >= VK_PRIOR && vk <= VK_DOWN) || vk == VK_RETURN || vk == VK_TAB || vk == VK_SPACE || vk == VK_F2 || vk == VK_F3 || (vk >= '0' && vk <= '9'); if (!asks) return false;
    if (inCutscene || scene) Speak("Cutscene, Escape skips it"); else if (loading) Speak(Fmt("Loading, %d percent", loadPercent)); else if (film) Speak("Film, Escape skips it"); else Speak("Loading"); return true;
}
bool MenuOpen() { return !items.empty(); }
bool TypingInBox() {   // a text box has the keyboard (the chat in a match)
    if (!ready) return false; Il2CppObject* es = EventSystem(); Il2CppObject* go = es ? CallName(es, "get_currentSelectedGameObject") : nullptr; if (!Alive(go)) return false;
    void* a[] = { TypeOf(cInput) }; Il2CppObject* f = Call(mGetComp, go, a); return Alive(f) && CallBool(f, "get_isFocused");
}
// Keys of the menus the game must not see as well. Asked from the keyboard filter: no calls into the game here.
bool MenuWants(WPARAM vk, bool ctrl, bool shift) {
    if (vk == VK_F12 && ctrl) return true;
    if ((vk == VK_F1 || vk == VK_F5 || vk == VK_F7) && ctrl) return true;
    if (settingsOpen) return true;
    if (items.empty() || ctrl || remapUntil || editing) return false;
    switch (vk) { case VK_UP: case VK_DOWN: case VK_HOME: case VK_END: case VK_TAB: case VK_RETURN: case VK_SPACE: case VK_F1: case VK_F2: case VK_F3: case VK_PRIOR: case VK_NEXT: return true;
    case VK_LEFT: case VK_RIGHT: return focus >= 0 && focus < (int)items.size() && items[focus].kind != BUTTON;
    case VK_ESCAPE: return listOpen || closer.sel || escapeOurs; }
    return listOpen;
}
