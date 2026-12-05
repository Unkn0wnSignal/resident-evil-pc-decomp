# Quality-of-life options

Port-added, no original address. Everything is in `config.ini` (`[QoL]`,
`[Hotkeys]`, and `[Video]` for the PS1 look), is read at start-up, and can be
changed from the options menus - **title screen and in game**. Leaving a menu
writes the settings back (and empties `[Video] Preset`, so the menu's explicit
`Downsample` / `CRT` values win). The keys stay safe to edit by hand. The in-game
menu writes back only what its pages can change: the QoL, PS1-look and hotkey
keys, and `Ps1EndingCredits`, `Ps1FmvSubtitles` and `SkipUnskippableFmv`. Mode,
region, HD mode, Battle Game and Western difficulty are only written by the title
menu, which is the only place they can be changed.
Everything defaults to off: with a key absent or `0` the game behaves exactly
as before.

## The menus

| Page | Title menu | In-game menu |
|---|---|---|
| DISPLAY | window mode, resolution, vsync, PS1 look (downscale, internal scale, CRT, scanlines, mask, curvature), SHOW FPS | same, minus INTERNAL SCALE and APPLY AND RESTART (a restart would lose the game); SHOW FPS is saved at once |
| INPUT | GAME: the nine inputs; OPTIONS: the seven hotkeys; reset rows | same |
| GAME (17 rows, scrolls) | mode, region, PS1 credits, subtitles, SKIP ANY FMV, Battle Game, Western difficulty, HD mode, then SKIP INTROS, SKIP DOORS (AUTO), QUICK SAVE, QUICK TURN, QUICK KNIFE, SKIP DIALOGUE, RUN IN BACKGROUND | PS1 credits, subtitles, SKIP ANY FMV, SKIP DOORS (AUTO), QUICK SAVE, QUICK TURN, QUICK KNIFE, SKIP DIALOGUE, RUN IN BACKGROUND (mode, region, HD, difficulty and SKIP INTROS are fixed when a game starts) |
| BONUS | outfits, bonus weapons, UNLOCK ALL | title only (its model preview would overwrite the live player model) |
| EXTRAS (cheats only) | CHEATS lock row; when unlocked: INVINCIBLE, INFINITE AMMO | the same plus FULL HEALTH and ROOM SELECT (they need a running game) |
| EXIT GAME | yes / no prompt | yes / no prompt |

Every page scrolls when it has more rows than fit (13): the window follows the
cursor and a `^` / `v` in the left margin says there is more above / below; the
INPUT page scrolls its own list the same way. While OPTIONS > INPUT waits for a
key to bind, the reset key and the CRT / FPS hotkeys do nothing, so the key
being bound is never also acted on.

The title screen's own menu has a fourth row, **EXIT GAME** (fifth when the
Saturn Battle Game is offered), with the same yes / no prompt. Select again closes the in-game
menu from any page (`NAV_CLOSE`), except while a key is being captured or a
yes / no prompt is up.

## Hotkeys ([Hotkeys], rebindable on OPTIONS > INPUT, keyboard only)

| Default | Key name | Does |
|---|---|---|
| F1 | `OptionsMenu` | opens the in-game options menu (the Select chord still works). Listed first on the INPUT page |
| F2 | `Crt` | CRT filter on / off, on any screen |
| F10 | `Fps` | frame-rate counter on / off |
| F11 | `Fullscreen` | fullscreen / windowed, the same switch as OPTIONS > DISPLAY > WINDOW MODE, applied at once |
| F5 | `QuickSave` | quick save |
| F9 | `QuickLoad` | quick load |
| F7 / F6 | `SlotPrev` / `SlotNext` | slot - / slot + (1-10, wraps) |
| none (pad: L2) | `QuickKnife` | **hold** for the knife stance, let go for your weapon back (needs `QuickKnife=1`) |
| F8 | `Reset` | the original's F9: press twice to return to the title (in game) or to exit (title). The prompt names whatever key it is bound to |

On the gamepad (`[PadHotkeys]`, GAMEPAD column on the same rows) **quick save is
L3 and quick load is R3** by default - the stick clicks, which are button 9 / 10
on an XInput or SDL pad and 11 / 12 on a plain HID pad; the menu names them L3 /
R3 either way. Everything else, **reset included, is blank** on the pad until
you bind it. A pad hotkey acts only while the window has focus, and a button a
game input already uses is refused (and, if you bind a game input to it later,
the hotkey stands down). A pad RESET press goes through the same prompt as the
key: once to ask, again to confirm, any other key to cancel. DEL or BACKSPACE
while rebinding clears the binding (keyboard or pad).

The reset also works on Linux, where the game polls the key (and the pad button)
itself: it opens the in-game "return to title?" prompt, and a second press
confirms. (The Win32 handler also covers the exit prompt on the title screen.)

L2 is **no longer Run** in the default pad layouts (XInput LT and HID L2), to leave
it free for quick knife; B / Circle still runs. A pad layout saved earlier still
has L2 = Run, and then the quick-knife hotkey stands down (a button a game input
uses is not a hotkey): press RESET GAMEPAD on OPTIONS > INPUT once.

The debug-only tools moved so F1 and F11 could be hotkeys: the debug menu is now **F4**,
the texture viewer **F3** and the collision overlay **F12**. F10 is a hotkey too: Windows
sends it as a "system key" and would stall the game in its window-menu mode, so the
window handler swallows it (`WM_SYSKEYDOWN` / `WM_SYSKEYUP` in `window_proc.cpp`). A hotkey only counts while the
window has focus. The binding page refuses a key a game input already uses,
and swaps with another hotkey that has it.

## Options

| Key | What it does | Where |
|---|---|---|
| `[QoL] SkipIntros=1` (was `SkipLogos`, still read) | Leaves out the Capcom logo movie, the opening movie and PRESS ANY BUTTON. | `LogosScreen.cpp`, `TitleScreen.cpp` |
| `[QoL] AutoSkipDoors=1` | Door animations skip themselves after the same 10-frame setup the manual skip waits for. Still holds while the room's HD pictures decode. | `DoorSystem.cpp` |
| `[QoL] QuickSave=1` | Ten quick slots, `savedat100.dat` .. `savedat109.dat` - outside the 16 the save screen lists, so the real save system is untouched. No ink ribbon, does not count as a save, only while the player is in control. Messages: `QUICK SAVED (SLOT 3)`, `QUICK LOADING (SLOT 3)`, `QUICK SLOT 4 (USED / EMPTY)`, `SLOT 4 IS EMPTY`. Off by default. The selected slot is not remembered between runs. | `DebugSaveLoad.cpp` (`QuickSave_Update`) |
| `[QoL] SkipDialogue=1` | In-engine text (cutscene dialogue and every other message): a press of **Action or Cancel** finishes the page being typed; the next press moves on a timed page break or an auto-dismissing message at once, and still dismisses a wait-for-button one as before. A held button does nothing, so holding RUN when a cutscene starts skips nothing. Also on OPTIONS > GAME. Also ends a cutscene's **voice line** (a fresh press stops it the way the voice finishing would, so the script moves on): intro-style dialogue is mostly voice with no text box, and the script waits for it at opcode 0xF7 (`RoomEvents.cpp`). Line by line, never the whole scene. Untested; if a scene does not wait with 0xF7 the press will not reach it. **Timed waits too (v10):** a cutscene script's gaps between lines are timers (event opcodes 0xF8 / 0xF9, and counted loops 0xFB); while the player is NOT in control (the two bits `game_loop` tests before opening a menu are not both set) a fresh press now ends such a wait at once. **Trace:** with `EnableDebug=1` or the cheats unlocked, each skip says what reacted (`SKIP: TEXT` / `PAGE` / `AUTO` / `VOICE` / `WAIT` / `LOOP`), and a press in a cutscene that nothing handled shows `SKIP: NO HANDLER M<message state> F<message flags>` - the numbers to report for a scene that still does not skip. (Contributed by the other agent; merged into v6 and v9; waits and trace added in v10.) | `Rendering.cpp` (`UpdateMessageDisplay`: `qolSkipPress`, `qolBurst`, states 1, 3, 6) |
| `[QoL] QuickTurn=1` | Hold **Down + Run**: a 180 degree turn in 8 game frames. Not while aiming. | `PlayerAnimations.cpp` |
| `[QoL] QuickKnife=1` | **Hold** the QUICK KNIFE hotkey (**L2** on the pad, no key by default): the knife is swapped in - the same two calls the pause menu makes (`menu_update_equipped_weapon`, `LoadEquippedWeaponAnimation`) - and the aim bit is held for you, so you are in the knife stance: Action slashes, you can turn and lock on. **Let go**: the knife holsters and the previous weapon is swapped back in once you are idle. If you are hit, die, load, or something else takes over, it ends at once and the weapon is put back (a load does not touch the new game's weapon). Each swap reads the weapon's files from disk, so expect a short hitch. Quick save is refused while it runs. Needs the knife in the inventory (`NO KNIFE` otherwise). v1 hooked its per-frame step into `player_dispatch_anim_fn`, which only runs in states 5-7; control (and the knife stance) is state 1, so the step never ran and the sequence wedged - it now runs from `update_player_anim`. Not tried in game yet. | `PlayerAnimations.cpp` (`quick_knife_step`, trigger in `player_input_to_behavior`, hook in `update_player_anim`), `DebugSaveLoad.cpp` (hotkey held flag), `InputSystem.cpp` |
| `[QoL] RunInBackground=1` | The game keeps running when the window loses focus. Input is ignored meanwhile (keyboard, pad), sounds and an FMV are not paused. | `win32/main.cpp`, `linux/main.cpp`, `window_proc.cpp`, `InputSystem.cpp` (`ReadPadBoth`), `win32/platform.cpp` (`plat_key_state`) |
| `[QoL] ShowFps=1` | Counts `main_loop` calls - one game tick and one drawn frame each: 30 a second in the game, 60 in menus, whatever the display's refresh. | `DebugSaveLoad.cpp` (`QolOverlay_Draw`) |
| `[QoL] UnlockAllCostumes=1` | Every outfit whose model file is present is selectable. Nothing is written to `bonus.dat`. | `Bonus.cpp` |
| `[Video] FmvAspect=0\|1` | How a movie fills the window: 4:3 with black bars (0, the default, the original shape) or stretched to the display (1). Applied when a movie starts. On OPTIONS > DISPLAY (FMV ASPECT). By the other agent; the renderer already keeps the picture 4:3 (`SetAspectLock`), so this only lifts the lock for `1`. **Open:** if movies still look stretched with 0, something else is lifting the lock - send a screenshot with the window size and whether the PS1 look is on. | `VideoPlayback.cpp` (`FmvClose` puts the lock back), `ConfigFile.cpp` |
| `[Video] Preset=PS1` | Switches `Downsample` and `CRT` on. | `ConfigFile.cpp` |
| `[Video] LivePostFx=1` | See below. | `MarniDX.cpp`, `MarniDX_GL.cpp` |

## PS1 look, live

Once the renderer has built its post chain, the downsample, the CRT switch and
the three CRT strengths are read every frame (F2 and the menus apply at once).
The chain is built when `Downsample` or `CRT` is on at start-up, **or** when
`[Video] LivePostFx=1`. Without either, the first switch-on needs a restart
(the menu says so). The internal scale always needs a restart. With
`LivePostFx=1` and both effects off, the picture is rendered at
InternalScale x 320x240 and scaled to the window, which is a little softer than
drawing straight to it - that is why it is opt-in. The CRT strengths now step
by 1 (5 and then 10 when a key is held).

## Not done

* **Unlocked frame rate.** The game's logic and drawing both happen inside
  `main_loop`, once per tick. See the discussion in the commit / issue.
* **RetroArch (.slangp) shaders.** Needs a SPIR-V / Slang compiler and a
  multi-pass runner in both renderer backends.
* **Costumes in game.** The outfit is applied when the player's model loads.

## Notes and limits

* A quick load re-enters the saved room like any load: the room script and
  enemy state are not in the file.
* DC / Saturn outfits need the models the asset migrator copies into the base
  tree; without them they are not offered even with `UnlockAllCostumes=1`.

## Cancel answers NO on yes/no prompts

Not an option, a fix (contributed by the other agent): on a yes/no prompt (take
the item? use the key?) the cancel button (RUN/CANCEL: B on an Xbox pad, V / CTRL /
ESC on the keyboard by default, or whatever it is bound to) now answers **No** and
closes the prompt, as the confirm button does for the highlighted answer. It sets
the cursor's bit in `g_menu_choice_id` and takes the confirm path (`Rendering.cpp`,
message state 4). The original ignored the cancel button there. It is always on -
there is no setting for it.

## EXTRAS: cheats (contributed by the other agent; merged into v7)

**OPTIONS > EXTRAS** (title screen and in-game menus). It is a locked submenu: it
shows one row, **CHEATS**, until you set it to UNLOCKED. Then the rest appear;
setting it back to LOCKED hides them and turns them off. Only that unlock is
saved (`[QoL] Cheats`); the cheats themselves start off every run.

| Row | What it does | Live in game |
| --- | --- | --- |
| INVINCIBLE | Damage is taken back each frame (the health at the start of the frame is restored after `update_entities()`, before the death check), so enemies, poison and traps do nothing. A scripted instant kill that starts its own death animation is not covered. | yes |
| INFINITE AMMO | The weapon in hand is topped up to a full clip whenever the game asks whether it may fire (clip size = `g_ItemMaxQty` of its ammo item). Not the knife, the flamethrower or the special weapons, which already have their own rules. | yes |
| FULL HEALTH | Sets health to the maximum now (in-game menu only). | action |
| ROOM SELECT | Closes OPTIONS and opens the debug menu on its ROOM CHANGE list (in-game menu only): pick a stage and room, ENTER to jump. | action |

All of them work from the in-game menu without a restart; INVINCIBLE and
INFINITE AMMO are read every frame. With the cheats unlocked the **F4** debug menu
(L1 + R1 on a pad) also opens without `[Debug] EnableDebug=1`, so its inventory,
flag editor and quick-access entries are available too. F3 / F12 (texture viewer,
collision overlay) still need `EnableDebug`.

## OPTIONS > INPUT

* **CONTROLLER** (top row): how the pad buttons are *named* - AUTO, XBOX, PLAYSTATION or
  NINTENDO (`[Input] PadStyle`, saved). It changes labels only, never what a button does.
  Each button is named by its physical role: the bottom face button is A / CROSS / B, the
  right one B / CIRCLE / A, the left one X / SQUARE / Y, the top one Y / TRIANGLE / X;
  LB RB LT RT / L1 R1 L2 R2 / L R ZL ZR; the stick clicks LS RS / L3 R3 / LS RS; the two
  centre buttons VIEW MENU / SHARE OPTIONS / - +. AUTO uses Xbox names for an XInput / SDL
  pad and PlayStation names for a plain HID pad. Replaces the old B2, B3, B12 labels.
* **DEL / BACKSPACE** clears the selected input or hotkey, in the column the cursor is in -
  directly on the row, no ENTER first. This now works on the nine original game inputs too.
* While capturing an original input, pressing a key or button it **already has removes just
  that one** (so you can drop L2 = RUN and keep B); DEL clears all of them. Press RESET
  KEYBOARD / RESET GAMEPAD to restore the defaults.
* The hotkeys are listed in this order: OPEN OPTIONS, CRT, FPS, FULLSCREEN, QUICK SAVE,
  QUICK LOAD, QUICK SLOT -, QUICK SLOT +, QUICK KNIFE, RESET.

## Items: DISCARD (other agent, merged in v9)

A fourth action in the item menu, for **herbs (red, green, blue and every mix), ink ribbons and
ammunition** only (`menu_item_discardable` in `MainMenu.cpp`: 0x0B-0x12, 0x2F, 0x43-0x4B; never
weapons, keys, sprays or anything else; the rocket launcher at 0x0A is not ammunition). Down
moves to it; Action opens "DISCARD? ACTION: YES CANCEL: NO"; YES removes the whole stack and
`rearrange_item_slots()` fixes the equipped slot and the slot bitmask. The original action box
is three baked-in texture rows with no art for a fourth, so the row is printed with the 8x8
font under the box (`DISCARD_ROW_X/Y/COLOR_*` at the top of the block). **Untested on screen:
position, colour and layering need a look.** Using a healing item at full health is unchanged
(still refused).

## Save slots: 99 (other agent, merged in v9)

Real saves are `savedat1.dat` .. `savedat99.dat` (`SAVE_SLOT_TOTAL` in `Globals.h`); the save and
load screens scroll through them and LEFT / RIGHT jump a page of 8. 99 is the ceiling: the "NN/NN"
counter is two digits, and the quick saves (`savedat100.dat` .. `savedat109.dat`) must stay outside
the real range. The files carry no slot number, so there is no other limit. Opening either screen
reads up to 99 small files (about 2.7 KB each). The title's LOAD GAME test scans all 99.

## Pad layout is saved wherever it is edited (v10)

`[Input] PadDef` (the pad layout) was only written by the **title** menu's full save. OPTIONS >
INPUT is in the in-game menu too, but that menu's save and the exit save never wrote it, so a pad
layout changed in game (a rebind, DEL, RESET GAMEPAD) was lost on restart - which is why quick
knife on L2 worked in the session where the user reset the pad and died after a restart (the old
saved layout had L2 = Run again, and a button a game input uses is not a hotkey). Now every
edit sets `g_bPadLayoutDirty`, and any config save writes `PadDef` while it is set. It is
deliberately NOT written on every save: the table can hold the auto-installed default of the pad
that was plugged in, which must not stick to a different pad. If the knife button is a game input
in the saved layout, pressing it now shows `KNIFE BUTTON IN USE: RESET GAMEPAD` instead of
silently doing nothing.
