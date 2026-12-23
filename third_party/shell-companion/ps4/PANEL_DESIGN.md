# Lava Deck own quick-menu browser — build design

Our own library browser (Queue / All Songs / Liked / Albums, tap-to-play) built with Sony's PUI widgets and
attached to the generic MusicApp now-playing card, so it shows under our title (LAVA09998) with no Spotify. Synthesised
from three code dumps (methods5.map / code5.bin: PlayStationMusic classes; MainMenuPanel + ListPanelBase + widgets).
All runtime addresses below are from one boot (ASLR); resolve by name through Mono at run time, never hardcode.

## 1. Attach (where our list goes)
- The generic now-playing card is `Sce.Vsh.ShellUI.QuickMenu.MusicAppOptionsPanel` (NOT "MusicPanel"). The root
  `MainMenuPanel.CreateNormalMenuItemList` builds the per-entry panel: core title `== "CUSA01780"` -> MainMenuType
  0x15 (PSMusic) -> `PlayStationMusicPanel`; `!= "CUSA01780"` -> MainMenuType 3 (MusicApp) -> `MusicAppOptionsPanel`.
  LAVA09998 != CUSA01780, so the MusicApp card is built every time. MainMenuData: `+0x10` = create-child delegate,
  `+0x70` = MainMenuType.
- ANCHOR (no further dumps): `Widget.AppendChild(MainMenuPanel_this, ourList)`, as a sibling of the entry list
  `MainMenuListPanel` at `MainMenuPanel + 0x2b0`. (Tighter alternative: the focused card panel at
  `MainMenuPanel + 0x288` when `*(int*)(*(this+0x280)+0x70)==3`; wants the MusicAppOptionsPanel internals dumped.)
- Inject at `MainMenuPanel.CreateNormalMenuItemList` return (open); tear down at `MainMenuPanel.DisposeSelf`
  (`DisposeChildMenu`). The existing `g_qk.panel` open-detect is PSMusic-only and will NOT fire under our title ->
  detect via a MainMenuPanel hook instead.

## 2. Widgets (build the list)
- MANUAL list, definitive: Sony's `ListPanelBase` is a virtualised abstract list whose rows come from an overridable
  `OnListItemCreate`/`_itemCreator` delegate we cannot mint from native (no `mono_delegate_ctor`). So build a fixed
  viewport `Panel` with ~6-8 POOLED row `Panel`s; scroll = bump a top-index and repopulate each row's text/cover/Y;
  no clip needed (rows never leave the viewport). Highlight = `set_BackgroundColor` on the focused row.
- Confirmed via mono_class_from_name + mono_class_get_method_from_name (invoke via mono_runtime_invoke):
  `Panel.ctor()`, `Panel.set_BackgroundColor(UIColor)`; `Label.ctor()`, `Label.set_Text(string)` (a real method,
  text lives in LabelElement@0x268), `set_TextColor(UIColor)`, `set_Font(UIFont)`; `ImageBox` (as the proven g_row
  recipe: ctor/set_ImageScaleType/LoadAsync); positioning from `UINode` (`set_X/Y/Width/Height`, `set_Visible`);
  tree from `Widget` (`AppendChild`, `RemoveFromParent`). One method handle works on all widget types because the
  plugin's `rowCall` does `mono_object_get_virtual_method` first.
- Value types: int/enum/float -> `&value`; string -> MonoString*; object -> ptr; `UIColor` = 20-byte struct
  {R,G,B,A floats, int code@16} -> `&blob`; `UIFont` ~32-byte -> clone via `get_Font`+unbox or use the default.
- Thread/GC: build + mutate ONLY on `g_uiThread` (Label.UpdateSize asserts main thread). Hold STRONG gchandles
  (`mono_gchandle_new(obj, FALSE)`) on our viewport + pooled rows for their whole life; free at teardown. (g_row's
  weak handles work only because those widgets are rooted in shell widgets.)

## 3. Input / focus / lifecycle
- Hook `Sce.Vsh.ShellUI.QuickMenu.MenuPanelBase.OnKeyEventReceived(object sender, KeyEventArgs e)` (base of every
  quick-menu panel; MainMenuPanel does NOT override it, so it fires for the plain card). Calling convention matches
  the existing hooks: `this=gpr[0], sender=gpr[1], e=gpr[2]`. Register it in `want[]` so module_stop's hookRemove
  un-hooks it on unload.
- KeyEventArgs: `KeyType` (`<KeyType>k__BackingField`) at `+0x28`; `handled` byte at `+0x34` (write 1 to consume,
  same as `qkKey`); KeyEventType press = 1. Key codes: **Up=2, Down=4, Left=1, Right=3, Cross/select=5,
  Circle/back=6** (Square=7, Triangle=8).
- Navigation: our own LOCAL highlight index (never touch Sony's FocusIndex). Up/Down move the highlight (consume
  2/4); Cross plays (consume 5); Circle closes/back (consume 6); leave Left/Right to the shell unless browsing.
- Play: `sendPlayer("pick=<listId>:<index>\n")` straight to the bgm player (mcw.c sendPlayer @~646; this is what the
  PlaySpUri hook already builds). listId in {queue, all, liked, albumN}; index = our highlight.
- Lifecycle: build-once-per-card-open guard; gate active on (built && live root && this==our card). Teardown on
  g_uiThread: clear built, cancel animations, `RemoveFromParent`, free all gchandles.

## Validation still open (cheap, milestone 1)
- Confirm `MenuPanelBase.OnKeyEventReceived` fires for the MusicApp card with KeyType 2/4/5 left unhandled, and
  confirm Up/Down orientation, by logging key+handled+this from the hook. (Milestone 1 does exactly this.)

## Dev loop (no reboot, no reinstall)
- module_stop un-hooks + unloads cleanly (done); GoldHEN PROCESS_PRX_UNLOAD (cmd 7) via scUnload; test builds
  scReload on open. `loadModule` prefers a dev prx at `SC_BGM_DIR/sc_companion.prx.dev` over the app package, so the
  loop is: build prx -> FTP it to that path -> close+reopen the app. One package install bootstraps this.
