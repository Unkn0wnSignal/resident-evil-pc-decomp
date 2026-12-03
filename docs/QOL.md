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
| F2 | `Crt` | CRT filter on / off, on any screen |
| F3 | `Fps` | frame-rate counter on / off |
| F5 | `QuickSave` | quick save |
| F9 | `QuickLoad` | quick load |
| F6 / F7 | `SlotPrev` / `SlotNext` | previous / next quick slot (1-10, wraps) |
| none (pad: L2) | `QuickKnife` | slash with the knife, then the weapon is back (needs `QuickKnife=1`) |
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

F1 is the debug menu. F10 is left alone (Windows treats it as the window-menu
key), F4 is free, and the debug-only tools moved to F11 (texture viewer) and
F12 (collision overlay) so nothing doubles up. A hotkey only counts while the
window has focus. The binding page refuses a key a game input already uses,
and swaps with another hotkey that has it.

## Options

| Key | What it does | Where |
|---|---|---|
| `[QoL] SkipIntros=1` (was `SkipLogos`, still read) | Leaves out the Capcom logo movie, the opening movie and PRESS ANY BUTTON. | `LogosScreen.cpp`, `TitleScreen.cpp` |
| `[QoL] AutoSkipDoors=1` | Door animations skip themselves after the same 10-frame setup the manual skip waits for. Still holds while the room's HD pictures decode. | `DoorSystem.cpp` |
| `[QoL] QuickSave=1` | Ten quick slots, `savedat100.dat` .. `savedat109.dat` - outside the 16 the save screen lists, so the real save system is untouched. No ink ribbon, does not count as a save, only while the player is in control. Messages: `QUICK SAVED (SLOT 3)`, `QUICK LOADING (SLOT 3)`, `QUICK SLOT 4 (USED / EMPTY)`, `SLOT 4 IS EMPTY`. Off by default. The selected slot is not remembered between runs. | `DebugSaveLoad.cpp` (`QuickSave_Update`) |
| `[QoL] SkipDialogue=1` | In-engine text (cutscene dialogue and every other message): a press of **Action or Cancel** finishes the page being typed; the next press moves on a timed page break or an auto-dismissing message at once, and still dismisses a wait-for-button one as before. A held button does nothing, so holding RUN when a cutscene starts skips nothing. Also on OPTIONS > GAME. (Contributed by the other agent; merged into v6.) | `Rendering.cpp` (`UpdateMessageDisplay`: `qolSkipPress`, `qolBurst`, states 1, 3, 6) |
| `[QoL] QuickTurn=1` | Hold **Down + Run**: a 180 degree turn in 8 game frames. Not while aiming. | `PlayerAnimations.cpp` |
| `[QoL] QuickKnife=1` | The QUICK KNIFE hotkey (**L2** on the pad, no key by default) swaps the knife in - the same two calls the pause menu makes (`menu_update_equipped_weapon`, `LoadEquippedWeaponAnimation`) - then drives the game's own knife states by feeding the aim bit and one attack pulse (draw 0x12 -> hold 0x13 -> swing 0x14 -> hold -> holster 0x15), and swaps the previous weapon back. The knife's animation, sound, hit test and auto-aim are the game's. Each swap reads the weapon's files from disk, so expect a short hitch; if the player is hit, a script takes over, or 240 frames pass, the weapon is put back at once. Quick save is refused while it runs. Needs the knife in the inventory (`NO KNIFE` otherwise). Not tried in game yet. | `PlayerAnimations.cpp` (`quick_knife_step`, trigger in `player_input_to_behavior`), `DebugSaveLoad.cpp` (hotkey), `InputSystem.cpp` |
| `[QoL] RunInBackground=1` | The game keeps running when the window loses focus. Input is ignored meanwhile (keyboard, pad), sounds and an FMV are not paused. | `win32/main.cpp`, `linux/main.cpp`, `window_proc.cpp`, `InputSystem.cpp` (`ReadPadBoth`), `win32/platform.cpp` (`plat_key_state`) |
| `[QoL] ShowFps=1` | Counts `main_loop` calls - one game tick and one drawn frame each: 30 a second in the game, 60 in menus, whatever the display's refresh. | `DebugSaveLoad.cpp` (`QolOverlay_Draw`) |
| `[QoL] UnlockAllCostumes=1` | Every outfit whose model file is present is selectable. Nothing is written to `bonus.dat`. | `Bonus.cpp` |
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
INFINITE AMMO are read every frame. With the cheats unlocked the **F1** debug menu
(L1 + R1 on a pad) also opens without `[Debug] EnableDebug=1`, so its inventory,
flag editor and quick-access entries are available too. F11 / F12 (texture viewer,
collision overlay) still need `EnableDebug`.
