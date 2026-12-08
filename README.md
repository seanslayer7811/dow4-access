# DoW4 Access

Makes Warhammer 40,000: Dawn of War IV playable from the keyboard and speaks it through NVDA (the Windows voice if NVDA is not running). Version 0.18 covers the menus, the campaign, pop-ups, loading screens, skirmish matches and the match result.

## Keys (in menus)

The keys are those of DoW Access for Dawn of War 1.

- **Up / Down**: previous or next item. The list wraps. **Home / End**: first or last item. **Tab / Shift+Tab**: also next or previous.
- **Enter or Space**: press the item.
- **Combo boxes and sliders**: Enter lists the choices. Up, Down, Page Up, Page Down, Home and End move, Enter sets one, Escape leaves it unchanged. **Left / Right** change it directly.
- **Edit boxes**: Enter starts typing. Enter, Tab, Up or Down leave the box.
- **Escape**: closes a pop-out menu (a filter, a computer player's menu). Otherwise it is the game's own Escape.
- **F1**: the item's description. **F2**: all the text on the screen. **F3**: the screen name and the item again.
- **Ctrl+F1**: the mod's settings (speech speed, speech volume, descriptions full, short or off). Up / Down pick, Left / Right change, Escape closes.
- **Ctrl+F12**: write everything the mod sees to the log (for fixing problems).

What is spoken:
- The page when it changes, named after its tabs ("Skirmish, New Skirmish"), then the item it starts on: the page's selected item, or where you were last time.
- Pop-ups read their title and message first, also text that appears later (the help videos' captions).
- Each item: label, value, role, "selected", "locked", "unavailable", and "3 of 20", then its description.
- After a press, the text it changed on the page (a map's description).
- The main menu's tabs come first in every list: Home, Campaign, Skirmish, Last Stand, Multiplayer, Painter, then the tabs of that page, Settings and Exit game, then the page itself.
- Loading: the map, its story and the tip, then the progress, then "Match started".

**Page Up / Page Down** jump between the parts of a page (tabs, lists, settings, bottom bar).

## Campaign menu

- Campaign page: the campaigns in order ("Orks, Da Biggest Boss, not started, 2 of 5"), then Difficulty, then Start. Enter chooses one and reads its story; Enter again goes to the Start button, which says what it starts.
- Mission page: "Missions of Orks, selected, 2 of 5", the missions with "locked", then Start, which says why when it can't be pressed.
- The planet between missions ("Campaign map"): its missions first ("Mission Ork Hunt, selected, 1 of 2"; Enter chooses one and its text is read), then the Start button with the mission's name, saves and the rest. The missions are places on the globe, not buttons: the mod lists them from the game's overhead markers and presses them with `FocusPosition`. Dialogue has "Skip the dialogue"; a decision is read with both choices, which are then buttons ("Choice: ...").
- Films and cutscenes: "Film, Escape skips it", "Cutscene, Escape skips it". A key while one plays or while a mission loads says so.
- **Ctrl+F7**: the last dialogue line or tutorial text again; again: the one before. **Ctrl+Shift+F7**: forward. Dialogue itself is left to the actors.
- Tutorial videos: their points are read at once ("Tutorial. Unit Stats & Abilities. ..."), Enter closes.

## Multiplayer menus

- Lobby rows: name, host if the name does not say it, "3 of 4 players", "full", "other game version", match type, map, ping. Enter selects one and reads its map; Enter again goes to Join (it does not join by itself).
- A list that is being read stays on the same lobby when the game rebuilds it; "That lobby is gone" if it closed.
- The game rebuilds the list every ten seconds and freezes for two to three while it does (also without the mod: measured). The mod makes that once a minute, and takes the answer at once when Refresh is pressed ("Refreshing", "53 lobbies"). It only changes `_secondsUntilNextUpdate` of the window.
- Quick Match, the friends list and a slot's menu close with Escape.
- In a lobby: slots are said as "Player 1, name, you, host, ready" or "Player 2, empty". Chat lines, joins, ready changes, the countdown and why the match can't start are spoken by themselves. In the chat box, Tab switches between all and team, Enter sends, Up or Down leave.
- Leaderboard: the controls first, then the rows: "1, name, 10 won, 0 lost, rating 2023".

## Chat

- Every line is read out wherever you are (lobby, loading, match): "You: hello", "Name: hello", "Team, Name: hello", "Private, Name: hello", "Name joined".
- **Ctrl+F5**: the last line again; again: the one before. **Ctrl+Shift+F5**: forward. 100 lines are kept.
- Lobby: Enter on the chat box, type, Enter sends, Up or Down leave. Match: **Shift+Enter** opens the box (Enter alone is the mod's menu), Enter sends, Escape leaves. In the box, Tab switches between all and team, and the mod says which.
- Read from `ChatClient._chatMessages` (`ChatTick` in menu.cpp): the one list all the game's chat windows are filled from; the server sends your own lines back into it.

## Keys (in a match)

As in DoW Access for Dawn of War 1.

Scanner:
- **Ctrl+Page Down / Ctrl+Page Up**: category: Objectives, Resources, Buildings, Units (only yours), Enemies (only enemies; their buildings are the subcategory Buildings), Allies, Objects, Cover. An empty one is skipped, except Objectives and Enemies ("Enemies, none in sight").
- **Shift+Page Down / Shift+Page Up**: subcategory. **Page Down / Page Up**: next or previous result, nearest to your base first.
- A result says its name, owner, models or building progress, health if hurt, distance and direction from your base, and "2 of 9". The order and the distances start from your first HQ for the whole match, also if it is destroyed.
- Points are numbered from closest to farthest: **R1**, R2... requisition points, **P1**, P2... power nodes. They are said by number and owner: "P1 neutral", "P1 yours", "P1 enemy", "P1 allied", with who is capturing them in percent, and the building on them ("R6 enemy, Listenin' Shack I"). A number stays with its place all match.
- Objectives: every open objective with its progress and timer, also those without a place ("no place marked"), the missions' minimap markers and the tutorial's markers. Enter moves, attack moves or right clicks there, Ctrl+F6 reads all of its text. New, done and failed objectives and new tutorial texts are spoken by themselves.
- Objects: pickups, downed heroes, things that can be destroyed. Cover: Enter sends the nearest selected squad in ("Cover, enemy in it" only when that squad can be seen).
- Without a base of your own (many missions) distances and order start from the selected squad.
- **Ctrl+Home / Ctrl+End**: zoom in and out (a Prologue step asks for it).
- **Shift+Down / Shift+Up**: the map's start positions, every place a player can start: "Start 2 of 4, 310 north east of your base"; yours is "Start 1 of 4, yours", so the first Shift+Down goes to the next one. The camera and the mouse go there (**[** and **]** click there). Who starts at the others is not told. Read from the scenario's playable battle slots (`BattleSlotsConfig.GetPlayableBattleSlotConfigs`, `CameraStartPosition`), the same places the lobby's map shows; `STARTS` in dow4access.log lists them, and once a session every map the game offers (`STARTS MAP`).
- **End**: camera and mouse to the result. **[** and **]**: left and right click there.
- Only what the game shows you is told. Enemy units and buildings out of sight, and stealthed units, are not listed, and it is not told whether a lost-sight enemy died. Points are the game's own exception: it draws them, their owner, capture and buildings through the fog, so those are told, with "in the fog" for a building there.

Army:
- **Ctrl+1 to 0**: make a group (of the scanner's squad if you just picked one, otherwise of the selection). **1 to 0**: select it; what is in it is said at once. **Tab / Shift+Tab** (the mod's, sending what the game's own Tab sends) go through the kinds of unit in the selection and say each ("3 Cadian Shock Troops"; with one kind only, the squad: "Cadian Shock Troops, 2 of 3"). The game's own letter keys (T, Y, R, abilities) say what they do, or why they can't.
- **Numpad 2**: 9000 damage: an enemy that loses health, whose strongest damage came from your unit, is removed with the game's own developer command `DebugCommand KillEntity`, told the entity type (a building needs it); what still stands when hit again gets `CombatSystem.ApplyNonHitDamage` 9000 (or twice its health). The command numbers are read by name from `DebugCommandType`. **Numpad 0**: the whole trainer off. **Ctrl+F1**, last row: the trainer keys off altogether (then the numpad keys are the game's again). Same rules as Numpad 1.
- **Numpad 1** (Num Lock on; Ctrl+F9 too): infinite requisition (kept at 99999), in the single player campaign only; never in multiplayer, co-op, skirmish or Last Stand (`Battle.IsMultiplayerGame`, `AbstractSave.IsCampaignGame`). It sends the game's own developer command `DebugCommand AddResource`; if the game does not take it, `SetResourceAction`. Remembered in settings.txt.
- **\\** (the key below Backspace): the build menu, for every faction. Where buildings come from a worker (Orks and the like), the worker nearest to the scanner's pick, or else to the middle of the screen, is selected and its buildings are listed ("Build with Gretchin"); what the faction builds without one follows. Up / Down go through them, Enter begins placing (Ctrl+Down / Ctrl+Up the clear spots, Enter places, Escape cancels). The workers are the game's own list (`BuildingButtonViewModel._constructorEntityIds`).
- **Ctrl+F3**: select the whole army. **Ctrl+F2**: requisition; tapped again within a second power, then supply cost, then the rest (Waaagh!). **Ctrl+Shift+F2**: all of it with the game's help. **Ctrl+F4**: population, command points, reserve.
- **Ctrl+Shift+F2**: all the resources and the game's help on them.
- **Ctrl+F6**: information on the scanner's pick, or on the selection: role, health, armour of contempt, armour, armour penetration, invulnerable save, models, veterancy and experience, attached commander, equipped wargear, damage against each kind of target, what a point or generator brings in a minute, strengths and description. Out of sight only what is known of it. Also the entry "Information" in the Enter menus.

**Enter** opens a menu (Up, Down, Home, End, Enter, Escape):
- On your own unit or building: selects it and lists its actions: production, research, skills, abilities, wargear or upgrades, stances, demolish, rally point, what is being produced (Enter cancels one), then Build, Stratagems, Reserve production, Units in reserve. (Objectives are only in the scanner.) Each has its cost, time, shortcut and, if unavailable, why.
- On your own point: selects it; its upgrades come first, each with what it does and gives ("Gives 100 requisition a minute instead of 65"), cost and time, then move and attack move with the squads you had selected, Build near it, Information, stratagems. An upgrade being made says how far it is; Enter cancels it.
- On another point, which says what it would give: capture with the selection or the nearest squad, move, attack move, set the rally point, abilities, stratagems.
- On an enemy: attack (first), move, attack move, abilities, stratagems. With no squad selected: attack with the nearest squad, or with the whole army.
- On your own building while squads were selected, the last entry sends those squads to it with the game's right click (garrisons and the like).
- Units in reserve also lists those still being produced; Enter on one cancels it. Necrons: Restoration. The mission's timer and counters are in the scanner's Objectives.
- With nothing picked: the selection's actions, or the general ones.
- Something that needs a place says "Pick a place with the scanner and press Enter"; Escape cancels. An order the game refuses there says "Not possible there" and is dropped.
- A building: **Ctrl+Down / Ctrl+Up** go through the clear spots near your buildings, **Enter** places, Escape cancels.
- A reserve unit lands next to the picked thing; ground that is blocked is skipped.
- Demolish needs Enter twice.
- An ability that can go on by itself (Reinforce) is followed by an entry for it: "Reinforce, automatic off, Enter turns it on" (the game's right click on the button).
- "Select all 3 Intercessors" selects every squad of that kind (the game's double click, on the whole map). Enter on a squad while others are selected offers "Select it together with ..." at the end.
- Build entries say what the building produces, units their upkeep; **F1** adds the damage numbers and how an upgrade changes them.
- **Attach** (the commander's menu, or V): the squads it can attach to are listed, nearest first: **Page Up / Page Down** or **Tab / Shift+Tab** go through them, **Enter** attaches, **Escape** cancels; "Captain attached to Intercessor Squad" is said when they are together. Ctrl+Page Down goes back to the scanner for it.
- Adeptus Mechanicus: placing says what the building does for the Noosphere network (its spread, its points), each spot and each placing says "in the Noosphere network" or "outside ..., N beyond its edge" (`NoosphereNetworkSystem.IsInNetwork`, the edge from the relays' `NoosphereNetworkRangeProviderActor` ranges).
- Necrons: Ctrl+Down / Ctrl+Up only offer spots the game's realm check takes (`ScarabifiedRealmPlacementRule.IsLegal`), each saying "in the Scarabified Realm" or "outside ..., N beyond its edge" (`ScarabifiedRealmSystemActor.IsInsideScarabifiedRealm`, the edge from the actor's circles round your and your allies' buildings); placing says how far the building spreads the realm, and a placing is told the same way. `REALM` in dow4access.log, and `SPOTS ... outside the realm left out`.
- While a building waits to be placed the mouse is in the middle of the screen: **[** places there like a click, **Shift+[** places and keeps the building for the next one (the game's queue); Shift+] queues an order the same way. **End** puts the scanner's pick and the mouse in the middle (`LookStep` corrects the game's camera jump, which left places near the bottom edge, under the panel).
- **Queues and progress**: a building's line and menu title say what it works on ("Mega Bossbunka, 5 in queue, Slugga Boyz 40 percent, 8 seconds left"); each unit says how many of it are in the queue, research and upgrades how far they are. After Enter the game's answer is said ("Slugga Boyz, 3 in queue"), or why it was not taken. **Queue** lists them; Enter cancels one and the list stays. **Ctrl+F8**: everything in production, research and upgrades, then the idle buildings; Enter opens one.
- What can't be done says why right after its name ("can't: needs 53 more requisition"); `WhyNot` asks the tooltip, the ability, the option's conditions and locks, in that order (`NOREASON` in the log when none had a reason).
- Building near something: pick a point or one of your buildings with the scanner while placing, then **Ctrl+Down**: the spots round it come first ("Spot 1 of 20, 11 north of P1"). A point's menu also has "Build near it".

Spoken by itself: "P1 lost to the enemy", "R1 captured", "P1 under attack" (a lost point is said again if a key cuts it off), a mission's text on the screen, the game's other notifications (under attack, unit ready, research completed), what a click or group key selected, "Match started", and at the end "Victory" or "Defeat" with the map, then the result pages.

While a text box is open (the chat) the mod says "Typing" and leaves every key to it.

The game's own keys still work, except the ones above: the game's zoom on Page Up / Page Down is off, and while a menu of the mod is open its keys do not reach the game.

## How it works

- `version.dll` next to `DawnOfWar4.exe` is a proxy that UnityPlayer.dll loads by itself; every VERSION function goes on to the one in System32 (`src\proxy.asm`).
- The game is Unity 6000.3 IL2CPP (metadata 39, too new for the BepInEx builds of 2026). The mod uses the il2cpp functions GameAssembly.dll exports and finds classes, methods and fields by name (`src\il2cpp.cpp`). GC handles are 64-bit in this version.
- The interface is Unity UI with KING Art's data bindings. Controls come from `Selectable.s_Selectables`; names from their texts and their view models (`ButtonBinding.get_Target`, `PoolableBindingView.BindingTarget`); descriptions from `TooltipBinding.GetTooltipPayload`. Only what a click would reach is listed (`EventSystem.RaycastAll`), in the order it is seen.
- Pressing runs the control's own `OnPointerDown`, `OnPointerUp` and `OnPointerClick`. The game's `ButtonBinding` acts only when the event's `pointerCurrentRaycast` is that very object, so the mod fills it in (`Aim`). The real mouse is not used.
- Keys are read with a message hook on the game's window thread; a timer there runs the rest on Unity's main thread. The game reads the keyboard itself (Input System), so its keyboard is switched off while a list or menu of the mod is open, and its arrow-key navigation is off in menus.

- Matches (`src\battle.cpp`): everything is read from the game's services behind `InGameHudView`'s view model. Orders are the game's own commands (`CommandHandler.Request`). The simulation's Y is the map's Z negated (`Sim`), building snap positions too. The minimap and command panel view models are made again during loading, so they are fetched fresh.
- Command panel items are pressed through `DeployReserve`, `ProduceUnit`, `OnClick`, their own `Execute`, or `OnHotKeyPressed`, in that order; their help comes from the panel's tooltip, which hovering fills at once.
- Input modes are usually inside a `CompoundInputMode`. `AidTarget` and `ConstructionSite` modes are always active and are not targeting.
- The keys the mod uses are blanked in UnityPlayer's raw input (`HookRawInput`), so the game never sees them.
- The game renders at another size than its window: screen points are scaled, and the mouse gets a one-pixel nudge so the game notices it.

- Fog of war: `EntityInfoActor.Visible` and `InFogOfWar` (stealth included) decide what is known; `VisionService.IsPositionKnown` is the fog map. Points are flagged always visible in the game's data. The game's own notice for a lost power node does not always come, so `WatchPoints` watches the owners; a captured point is a new entity, so points are told apart by place.
- Speed (0.13): the timer runs every 15 ms and runs what waits for the game (`BattleJobs`) each time; the list of windows is `UiService._viewModels` with each view model's `_prepared` (what `IsWindowShown` returns), so nothing searches the scene; `WindowsStamp` makes a window's opening or closing seen at once; groups are read from `SelectionManager._quickGroupSelectUnits`; menus wait for the panel to show the selection (`PanelReady`), not for a fixed time.
- Upgrades: `EffectWords` reads `UpgradeOptionActor.UpgradeEffects` (a new production amount, a structure it becomes, generators it builds) and compares with the point's income now. `EFFECT`, `BECOMES` lines in the log name what was met.
- Fog in the campaign's categories: cover is part of the map and always listed, but who is in it goes by that squad's own visibility (`UnitManableStructureInputMode` asks the same) and a destroyed one by sight. Objects and pickups are listed only while shown. Objectives are at the place the game marks (marker, visible minimap ring, tutorial pointer), or at their target while the fog shows it, else without a place.
- The production panel keeps the last building's buttons while it is hidden (`get_IsVisible` false).

## Multiplayer, speed and safety

Audited in the game's code (build 6938.118397) on 2026-11-30, not yet in a multiplayer match:
- Reads go to the display side (`EntitySystemActor`, `SpatialService`, `ConquerSystemActor`...), never into the simulation, which runs on its own thread. Orders are the game's own commands through `CommandHandler.Request`, carried out by every player's game the same way. One whose constructor does not run to its end, or whose place is not a number, is not sent.
- The version checksum players compare (`ChecksumService`) covers the configuration, scenario and battle plan files, no DLLs. The game folder has no anti-cheat.
- A held key never repeats an order, press or click. The mouse is only used while the game is in front.
- The log is written by a thread of its own. Reading the screen while a match runs, looking for the match and reading the loading screen pace themselves by what they cost; building spots take at most 4 ms a tick. `PERF` in dow4access.log says once a minute what the mod costs.
- A game method that crashed once is not called again, ticks stop after 50 failures, nothing runs while another tick does or once the window is gone, and handles of a match are freed when it ends.

## Install

Build with `build.cmd` (Visual Studio 2022 Build Tools, x64), then run `install.ps1` with the game closed. `install.ps1 -Uninstall` removes the mod.

Logs are in the game's `DawnOfWar4\DoW4 Access` folder: `activity.log` (keys, speech, errors) and `dow4access.log` (development). They are not under AppData, where the Claude app would see its own copy.

`tools\restart.ps1` closes the game, installs the build and starts it; `tools\log.ps1` prints what was logged since it was last run. `analysis\types.txt` lists every class of build 6938.118397 (`il::DumpTypes`); the game's 1 December 2026 patch moved the code, so its addresses are stale (names still match: every name the mod uses was checked against the patched global-metadata.dat).

## Not tested

Multiplayer: a lobby with another player in it (their chat, joining, ready, kicking), joining a lobby, the countdown, Quick Match and ranked searching, invites, the Last Stand and co-op lobbies.

Screens that need other players (inside a lobby, matchmaking, friends), the Last Stand loadout, Crusade, loading a save (there were none), making a paint scheme.

In matches: only Space Marines on Cinder's Pit against a Very Easy AI were played. Not tried: other races (Waaagh!, Necron reserves), attaching a commander, vehicles, the Thunderhawk stratagems, campaign missions, winning a match.

Added in 0.4 from the game's code and not yet heard in a match: the chat guard, reserve units in production, Restoration, Noosphere and Last Stand lines (Ctrl+F4), timers and mission text, sending squads into a building, attacking with the nearest squad or the army.

Not tested in 0.5: a multiplayer match, and the PERF numbers (the mod was only started in a stand-in program).

`STALL` in dow4access.log is a pause of the game itself; an empty `quiet.txt` in the mod's folder makes the mod do nothing, to compare.

0.10 was played in the Prologue (training and first location: objectives, tutorial texts and videos, cover, pickups, grenades, automatic abilities, Ctrl+F6, zoom, skipping with Escape). Not run, from the game's code: all of 0.13 (written from the log of the player's own campaign test of 0.12: two missions won); of 0.11 and 0.12 what that test did not touch (the fog audit; objectives without a place and minimap markers, Enemies and Objectives always listed, Objects, the planet, decisions, dialogue skipping, save names, reading the game's window list instead of searching the scene: `WINDOWS` in dow4access.log says whether it works).

0.9 was checked against a beginner's guide video's list of mechanics and written from the game's code, not run: Ctrl+F6, the second Ctrl+F2, automatic abilities, same-kind and added selection, spots near the pick, the tooltip numbers. Attaching a commander: the Attach entry, then the scanner's pick and Enter.

0.18 (the \ build menu, the start positions on Shift+Up / Shift+Down, the Necrons' Scarabified Realm for building spots) was written from the game's code and not run: which way round the scenario's positions lie is found from your own start and your HQ (`STARTS yours is ...` in the log).

Chat (0.7) was written from the game's code and not run: the reading, Shift+Enter, the channel names.
