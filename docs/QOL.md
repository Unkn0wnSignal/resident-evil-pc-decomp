# Quality-of-life options

Port-added, no original address. All live in `config.ini` under `[QoL]` (plus
`[Video] Preset`), are read at start-up and can be set in the game, in the
**title screen OPTIONS menu** (not the in-game one): DISPLAY has the PS1 look,
GAME has SKIP INTROS / SKIP DOORS (AUTO) / QUICK SAVE, BONUS has UNLOCK ALL
COSTUMES at the top. Leaving the options menu writes them back to
`config.ini` (and empties `Preset`, so the menu's explicit `Downsample` / `CRT`
values win). They are still safe to edit by hand. Everything defaults to off:
with the keys absent or `0` the game behaves exactly as before.

DISPLAY's PS1 DOWNSCALE, INTERNAL SCALE and CRT FILTER need a restart
(APPLY AND RESTART, there and on GAME); SCANLINES / SHADOW MASK / CURVATURE are
live, in steps of 10. SKIP INTROS only matters at the next start.

| Key | What it does | Where |
|---|---|---|
| `[QoL] SkipIntros=1` (was `SkipLogos`, still read) | Leaves out the three things before the menu: the Capcom logo movie (FMV 23; `logos_state` goes straight to `title_state`), the opening movie (FMV 0; `title_state` skips its request) and the PRESS ANY BUTTON screen (`title_state` opens in mode 1 / state 2, the same writes a button press makes). The cursor starts where it normally would: LOAD GAME when there are saves, NEW GAME otherwise. | `LogosScreen.cpp`, `TitleScreen.cpp` |
| `[QoL] AutoSkipDoors=1` | Door animations skip themselves after the same 10-frame setup the manual skip waits for. Still holds while the room's HD pictures decode (`MarniHd_DeferredPending`), because the door is the load screen they decode behind. | `DoorSystem.cpp` (`DoorAnimLoopBody`) |
| `[QoL] QuickSave=1` | **F5** quick-saves, **F7** quick-loads (keyboard only; F9 is the soft reset). Slot 100 (`savedat100.dat`) - outside the 16 the save screen lists. No ink ribbon, does not bump the save counter, only while the player is in control (the same gate `game_loop` uses to open a menu, and no door / death fade / debug overlay). Shows `QUICK SAVED` / `NO QUICK SAVE` top-left. | `DebugSaveLoad.cpp` (`QuickSave_Update`), called from `GameLoop.cpp` |
| `[QoL] QuickTurn=1` | Hold **Down + Run** (either one freshly pressed, Up not held) to spin 180 degrees in 8 game frames instead of the ~21 a held turn takes. Uses the turn-in-place animation and behaviour 4, so it ends like a normal turn. Not while aiming; anything that changes the behaviour (a door, a grab, a script) cancels it. Works the same from keyboard or pad, since it reads the remapped input word. **Config only**: the OPTIONS > GAME page already fills the screen (14 rows, the last touches the help line), so it has no menu row; the menu leaves the key alone when it saves. | `PlayerAnimations.cpp` (`player_quick_turn_step`, trigger in `player_input_to_behavior`, driven from `player_ctrl_frame0`) |
| `[QoL] UnlockAllCostumes=1` | Every outfit whose model file is present is selectable on OPTIONS > BONUS. Nothing is written to `bonus.dat`; turning it off hides them again. | `Bonus.cpp` (`bonus_outfit_available`) |
| `[Video] Preset=PS1` | Switches `Downsample` and `CRT` on whatever those keys say. Scale and CRT strengths stay yours. See `docs/POST_FX.md`. | `ConfigFile.cpp` |

Not an option, a fix: in the in-game OPTIONS menu, pressing the key/button that
opened it (SELECT, raw `0x900`) again now closes the whole menu from any page,
except while a key is being captured or the BACK TO TITLE prompt is up
(`NAV_CLOSE` in `GameOptions.cpp`).

## Notes and limits

* A quick load re-enters the saved room like any load: the room script and
  enemy state are not in the file, so enemies restart from the room's initial
  state, at the position and facing you saved in.
* Outfits from the DC / Saturn need the models the asset migrator copies into
  the base tree; without them they are not offered even with
  `UnlockAllCostumes=1`. Rebecca only has the DC outfit.
* The quick-save F-keys exist in both platform layers (`VK_F5` / `VK_F7` in
  `platform/types.h`, `SDL_SCANCODE_F5` / `F7` in `platform/linux/platform.cpp`).
