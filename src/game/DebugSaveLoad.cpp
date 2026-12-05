// DebugSaveLoad.cpp - port-added slot save/load for the F1 debug menu
// (DebugMenu.cpp's QUICK ACCESS save/load lists, driven by GameLoop.cpp's
// quick-access load machine).
//
// Not in the original binary. Deliberately self-contained so that
// SaveLoadScreen.cpp stays a faithful port of the original 0x00493310 state
// machine: the save-file layout below is a COPY of what that file does
// (STATE_PERFORM_SAVE's assembly and RestoreSaveBlock, original
// 0x0049392B-0x004939EC / 0x00493D47-0x00493E3C) and has to be mirrored here if
// the format ever changes.
//
// Two deliberate differences from the real paths, both because the quick load
// restarts gameplay in place (GameLoop.cpp chains game_start from inside
// game_loop, so game_loop never returns and game_start's end-of-game resets
// never run):
//
//   1. DebugAdoptLoadedCharacter() sets OR clears MSF_CHAR_VARIANT from the
//      loaded card. The original's load handler (0x00493E83) only ever sets it,
//      which is safe there because game_start zeroes g_main_state_flags when
//      game_loop returns (0x0048072D) - the only way back to the title screen
//      short of the F9 reset. A quick load skips that, so without the clear a
//      Chris card loaded after a Jill session kept the Jill RDT variant
//      ("Jill events with Chris").
//   2. The quick load applies game_start's msf2 mask
//      (`and [0xbe41c4], 0x20080000` at 0x00480745/0x0048075C). RoomInit only
//      ever SETS MSF2_COSTUME_VARIANT (0x00477888) and LoadEntityEMD then
//      forces the alternate-outfit EMD (g_bCostumeVariant + 0x33) for any
//      character, so a stale bit made a regular-outfit save come back in the
//      previous session's costume.
//
// The quick save also writes the full 0xA82 file image rather than just the
// 0x800 bio-card block: RestoreSaveBlock size-gates everything past 0x800, so
// a short file could not restore the pad bindings, room BGM state or costume
// variant.
// ============================================================================
#include "../Globals.h"
#include "../DebugPrint.h"
#include "../system/AssetPath.h"
#include "../platform/platform.h"     // plat_key_state, plat_time_ms
#include "../system/ConfigFile.h"      // ConfigFile_SaveQol
#include "saturn/SaturnBattle.h"
#include <cstdio>
#include <cstdarg>
#include <cstring>

// ============================================================================
// Save file layout - copies of SaveLoadScreen.cpp's constants. The file is
// 0xA82 = 2690 bytes; the first 0x800 are the original's bio-card block, which
// the port models as g_BioCard plus the input-config globals that follow it.
// ============================================================================
#define DBG_SAVE_FILE_SIZE      0xA86   // 0xA82 + the port timestamp (SAVE_OFFSET_TIMESTAMP)
#define DBG_SAVE_BLOCK_SIZE     0x800
#define DBG_OFFSET_PAD_REMAP    0x41C   // 32 bytes  (g_padRemapSubTable3)
#define DBG_OFFSET_CONTROLLER   0x43C   // 1 byte    (g_controllerConfig)
#define DBG_OFFSET_KEY_BINDINGS 0x800   // 32 bytes  (g_keyBindingData)
#define DBG_OFFSET_JOY_REMAP    0x820   // 256 bytes (g_JoyRemapTbl)
#define DBG_OFFSET_JOY_BACKUP   0x8A0   // 128 bytes (g_joyRemapBackupJoy)
#define DBG_OFFSET_ROOM_BGM     0x920   // 224 bytes (g_roomBgmState)
#define DBG_OFFSET_SIDEWINDER   0xA00   // 1 byte    (g_bPadConnected)
#define DBG_OFFSET_COSTUME      0xA01   // 1 byte    (g_bCostumeVariant)
#define DBG_OFFSET_KEY_BACKUP   0xA02   // 128 bytes (g_joyRemapBackupKey)

// Copy of SaveLoadScreen.cpp's JoyRemapTableIsEmpty - see that file for why a
// pre-pad save can carry an all-zero joy table.
static bool DebugJoyRemapTableIsEmpty(const void* table)
{
    const DWORD* p = (const DWORD*)table;
    for (int i = 0; i < 32; i++) {
        if (p[i] != 0) {
            return false;
        }
    }
    return true;
}

// Restore a save file buffer into the bio card / input-config globals.
// Mirror of SaveLoadScreen.cpp's RestoreSaveBlock (same size gates, same
// pre-pad-save guards) so a debug quick load lands in exactly the state a real
// load would.
static void DebugRestoreSaveBlock(const char* fileBuffer, int fileSize)
{
    DWORD liveJoyRemap[32];
    memcpy(liveJoyRemap, g_JoyRemapTbl[1], sizeof(liveJoyRemap));

    memcpy(g_BioCardData, fileBuffer, sizeof(BioCardLayout));
    memcpy(g_padRemapSubTable3, fileBuffer + DBG_OFFSET_PAD_REMAP,
           sizeof(g_padRemapSubTable3));
    g_controllerConfig = fileBuffer[DBG_OFFSET_CONTROLLER];
    if (fileSize > DBG_SAVE_BLOCK_SIZE) {
        memcpy(g_keyBindingData, fileBuffer + DBG_OFFSET_KEY_BINDINGS, 0x20);
        memcpy(g_JoyRemapTbl, fileBuffer + DBG_OFFSET_JOY_REMAP, 0x100);
        InitInputKeyBindings();
        if (fileSize > 0x920) {
            memcpy(g_roomBgmState, fileBuffer + DBG_OFFSET_ROOM_BGM, 0xE0);
            if (fileSize > 0xA00) {
                // file[0xA00] holds the saved sidewinder flag; the original
                // loads it into a dead stack local.
                memcpy(&g_bCostumeVariant, fileBuffer + DBG_OFFSET_COSTUME, 1);
                if (fileSize > 0xA02) {
                    memcpy(g_joyRemapBackupKey,
                           fileBuffer + DBG_OFFSET_KEY_BACKUP, 0x80);
                    memcpy(g_joyRemapBackupJoy,
                           fileBuffer + DBG_OFFSET_JOY_BACKUP, 0x80);
                    memcpy(g_JoyRemapTbl[1],
                           g_bPadConnected
                               ? g_joyRemapBackupJoy : g_joyRemapBackupKey,
                           0x80);
                }
            }
        }

        if (DebugJoyRemapTableIsEmpty(g_JoyRemapTbl[1])) {
            const void* pOther = g_bPadConnected
                               ? (const void*)g_joyRemapBackupKey
                               : (const void*)g_joyRemapBackupJoy;
            if (!DebugJoyRemapTableIsEmpty(pOther)) {
                memcpy(g_JoyRemapTbl[1], pOther, 0x80);
            } else {
                memcpy(g_JoyRemapTbl[1], liveJoyRemap, 0x80);
            }
        }

        InstallPadDefaultBindings();
    }
}

// Assemble the full 0xA82 save file image. Mirror of STATE_PERFORM_SAVE's
// assembly; the live joy remap goes in first and the saved backup overwrites
// its upper half (DBG_OFFSET_JOY_BACKUP == DBG_OFFSET_JOY_REMAP + 0x80).
static void DebugAssembleSaveFile(char* fileBuffer)
{
    memcpy(g_bPadConnected ? g_joyRemapBackupJoy : g_joyRemapBackupKey,
           g_JoyRemapTbl[1], 0x80);

    memset(fileBuffer, 0, DBG_SAVE_FILE_SIZE);
    // Same Saturn mark as the save screen (see SAVE_MODE_SATURN_FLAG).
    if (g_bSaturnMode && !saturn_mode_is_borrowed()) {
        g_DcGameMode |= SAVE_MODE_SATURN_FLAG;
    }
    memcpy(fileBuffer + 0x000, g_BioCardData, sizeof(BioCardLayout));
    memcpy(fileBuffer + DBG_OFFSET_PAD_REMAP, g_padRemapSubTable3,
           sizeof(g_padRemapSubTable3));
    fileBuffer[DBG_OFFSET_CONTROLLER] = g_controllerConfig;
    memcpy(fileBuffer + DBG_OFFSET_KEY_BINDINGS, g_keyBindingData, 0x20);
    memcpy(fileBuffer + DBG_OFFSET_JOY_REMAP, g_JoyRemapTbl, 0x100);
    memcpy(fileBuffer + DBG_OFFSET_ROOM_BGM, g_roomBgmState, 0xE0);
    fileBuffer[DBG_OFFSET_SIDEWINDER] = (char)g_bPadConnected;
    fileBuffer[DBG_OFFSET_COSTUME]    = (char)g_bCostumeVariant;
    memcpy(fileBuffer + DBG_OFFSET_JOY_BACKUP, g_joyRemapBackupJoy, 0x80);
    memcpy(fileBuffer + DBG_OFFSET_KEY_BACKUP, g_joyRemapBackupKey, 0x80);
    unsigned int stamp = SaveTimestampNow();
    for (int b = 0; b < 4; b++) {
        fileBuffer[SAVE_OFFSET_TIMESTAMP + b] = (char)(stamp >> (8 * b));
    }
}

// Adopt the character recorded in the restored card: player entity id plus
// MSF_CHAR_VARIANT, which LoadRoomRdt (RoomInit.cpp 0x00477d90) turns into the
// RDT filename's variant digit (0 = Chris, 1 = Jill). Set OR clear, unlike the
// original's 0x00493E75 which only sets - see the file header.
static void DebugAdoptLoadedCharacter(void)
{
    g_playerEntityPointer.id = g_SelectedCharactedId;
    if ((g_SelectedCharactedId & 3) != 0) {
        g_main_state_flags |= MSF_CHAR_VARIANT;
    } else {
        g_main_state_flags &= ~MSF_CHAR_VARIANT;
    }
}

// Write the current game to savedat<slot+1>.dat. Mirrors STATE_PERFORM_SAVE's
// player snapshot and file image; no ink ribbon is consumed (the debug menu is
// frozen over the game, so nothing else can be running).
void DebugQuick_SaveSlot(int slot)
{
    g_PlayerPosXCopy         = (short)g_playerEntity.scaMatrixData.localMatrix.t[0];
    g_PlayerPosZCopy         = (short)g_playerEntity.scaMatrixData.localMatrix.t[2];
    g_SelectedCharactedId    = g_playerEntity.id;
    g_PlayerHealthStatusCopy = g_playerEntity.healthStatusFlags;
    g_PlayerDirAngleCopy     = g_playerEntity.directionAngle;

    EnsureDirectoryExists(GetSaveRoot());
    sprintf(g_saveFileName, "%ssavedat%d.dat", GetSaveRoot(), slot + 1);

    char fileBuffer[DBG_SAVE_FILE_SIZE + 8];
    DebugAssembleSaveFile(fileBuffer);
    int written = FileWrite(g_saveFileName, fileBuffer, DBG_SAVE_FILE_SIZE);
    if (g_SavesCounter + 1 < 100) {
        g_SavesCounter = g_SavesCounter + 1;
    }

    dbg_printf("[debugmenu] quick save: slot %d -> '%s' (%s, %d bytes)\n",
               slot + 1, g_saveFileName, (written < 0) ? "FAILED" : "OK", written);
}

// Restore savedat<slot+1>.dat and arm the continue path. The caller
// (GameLoop.cpp's quick-access load machine) then chains game_start, whose
// InitializeGame continue branch rebuilds the saved stage from the card.
// Returns 1 when the slot was restored, 0 when it was refused (missing file, or
// a DC TRAINING/ADVANCED save in OG mode) - the caller must not chain
// game_start on 0.
int DebugQuick_LoadSlot(int slot)
{
    char fileBuffer[DBG_SAVE_FILE_SIZE + 8];
    sprintf(g_saveFileName, "%ssavedat%d.dat", GetSaveRoot(), slot + 1);
    int fileSize = ReadSaveFile(g_saveFileName, fileBuffer);
    if (fileSize < 0x200) {
        dbg_printf("[debugmenu] quick load: slot %d has no valid save\n", slot + 1);
        return 0;
    }
    // Port-only: in OG mode a DC TRAINING/ADVANCED save cannot be loaded (its
    // rules do not exist here). Refuse before touching any live state; the debug
    // list greys these out, this is the belt-and-braces backstop.
    if (!g_bDcMode && (((unsigned char)fileBuffer[0x233] & 3) != DC_DIFFICULTY_STANDARD)) {
        dbg_printf("[debugmenu] quick load: slot %d is a DC mode-%d save; "
                   "refused in OG mode\n",
                   slot + 1, (unsigned char)fileBuffer[0x233] & 3);
        return 0;
    }
    DebugRestoreSaveBlock(fileBuffer, fileSize);
    g_main_state_flags |= MSF_CONTINUE_GAME;   // InitializeGame continue branch
    DebugAdoptLoadedCharacter();
    g_main_state_flags2 &= MSF2_RESET_KEEP_MASK;
    dbg_printf("[debugmenu] quick load: slot %d restored from '%s' (%d bytes), "
               "char %d variant %d\n",
               slot + 1, g_saveFileName, fileSize, g_SelectedCharactedId,
               (g_main_state_flags & MSF_CHAR_VARIANT) ? 1 : 0);
    return 1;
}

// ============================================================================
// [QoL] hotkeys, on-screen messages, FPS counter and quick saves
// ============================================================================
// Port-added; none of it has an original address.
//
// HOTKEYS ([Hotkeys] in config.ini, rebindable on OPTIONS > INPUT; the defaults
// are F2 CRT, F3 FPS, F5 quick save, F9 quick load, F6 / F7 quick slot -/+, F8
// reset). F1 is the debug menu; F10 is left alone because Windows treats it as
// the window-menu key. A hotkey only counts while the window has focus.
//
// QUICK SAVE ([QoL] QuickSave=1): ten slots, savedat100.dat .. savedat109.dat.
// The save screen lists savedat1..16, so these never overwrite or appear among
// the real saves, and the real save system is untouched. A quick save costs no
// ink ribbon and does not count towards the ending's save counter (the live
// counter is put back after the write). The room script and enemy state are not
// in the file, so a quick load re-enters the saved room like any load: enemies
// restart from the room's initial state, at the position and facing you saved.

// --- cheats (OPTIONS > EXTRAS; docs/QOL.md) ----------------------------------
// Invincible: damage is taken back. update_entities() is where enemies, traps and
// room scripts hurt the player, and update_player_anim() right after it is what
// starts the death animation when health < 0, so the health seen at the start of the
// frame is put back between the two. Scripted instant kills that set the death
// animation themselves are not covered.
static short s_cheatHealthPre = 0;

void QolCheats_FrameStart(void)
{
    s_cheatHealthPre = (short)g_playerEntity.health;
}

void QolCheats_AfterEntities(void)
{
    if (!g_bCheatsUnlocked || !g_bCheatInvincible) return;
    if (s_cheatHealthPre > 0 && (short)g_playerEntity.health < s_cheatHealthPre) {
        g_playerEntity.health = s_cheatHealthPre;
    }
}

void QolCheats_FullHealth(void)
{
    g_playerEntity.health = g_playerEntity.maxHealth;
}

// --- toast ------------------------------------------------------------------
static char  s_toastText[64] = "";
static DWORD s_toastUntilMs = 0;

void Qol_Toast(const char* fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    vsnprintf(s_toastText, sizeof(s_toastText), fmt, args);
    va_end(args);
    s_toastUntilMs = plat_time_ms() + 2200;
    if (s_toastUntilMs == 0) s_toastUntilMs = 1;
}

// --- FPS counter -------------------------------------------------------------
// Counts main_loop calls: one game tick and one drawn frame each, 30 a second
// in the game and 60 in menus, whatever the display's refresh is.
static int   s_fpsFrames = 0;
static DWORD s_fpsSinceMs = 0;
static int   s_fpsShown = 0;

// SkipDialogue: a path that reacted to this frame's press calls this. With debug or the
// cheats unlocked it also says which one (the trace), so a scene that does not skip can be
// told apart from a setting that is off.
void QolSkip_Note(const char* what)
{
    g_qolSkipConsumed = 1;
    if (g_debugFeaturesEnabled || g_bCheatsUnlocked) Qol_Toast("%s", what);
}

void QolOverlay_Draw(void)
{
    const DWORD now = plat_time_ms();

    // SkipDialogue trace (debug / cheats only): a press that was not in control of the
    // player and that no skip path handled. Prints the numbers to report: the message
    // state counter and the message flags.
    if (g_bQolSkipDialogue && (g_debugFeaturesEnabled || g_bCheatsUnlocked) &&
        (g_PlayerDpadPressed & 0xC000) != 0 && g_qolSkipConsumed == 0) {
        const int playerFree = ((g_message_flags & 0x100) != 0) && ((g_message_flags & 0x40) != 0);
        if (!playerFree) {
            Qol_Toast("SKIP: NO HANDLER M%d F%04X", (int)g_MessageStateCounter, (unsigned)(g_message_flags & 0xFFFF));
        }
    }
    g_qolSkipConsumed = 0;

    s_fpsFrames++;
    if (s_fpsSinceMs == 0) s_fpsSinceMs = now;
    if (now - s_fpsSinceMs >= 500) {
        s_fpsShown = (int)((s_fpsFrames * 1000 + (int)(now - s_fpsSinceMs) / 2) /
                           (int)(now - s_fpsSinceMs));
        s_fpsFrames = 0;
        s_fpsSinceMs = now;
    }

    if (g_bQolShowFps) {
        sprintf(PRINT_TEXT_BUFFER, "FPS %d", s_fpsShown);
        PrintText8x8(264, 8, 0, 0);
    }
    if (s_toastUntilMs != 0) {
        if ((int)(s_toastUntilMs - now) > 0) {
            sprintf(PRINT_TEXT_BUFFER, "%s", s_toastText);
            PrintText8x8(8, 8, 0, 0);
        } else {
            s_toastUntilMs = 0;
        }
    }
}

// --- hotkey polling ------------------------------------------------------------
// The pad half of a hotkey. A pad bit that a game input has been bound to does
// not count (the button would do both), and neither does an unfocused window.
static int PadHotkeyDown(int which)
{
    const int bit = QolPadHotkeyBit(which);
    if (bit < 0 || !g_bPadConnected || !g_bWindowFocused) return 0;
    if (g_JoyRemapTbl[1][bit] != 0) return 0;
    return (read_sidewinder_pad() >> bit) & 1;
}

static int HotkeyDown(int which)
{
    return ((plat_key_state(g_QolHotkeys[which]) & 0x8000) != 0) || PadHotkeyDown(which);
}

// Called once per main_loop: the hotkeys that work on every screen.
void QolHotkeys_Update(void)
{
    static int prevCrt = 0, prevFps = 0, prevReset = 0, prevResetKey = 0, prevKnife = 0, prevFull = 0, prevOpts = 0;
    if (!g_bWindowFocused) { prevCrt = prevFps = prevReset = prevResetKey = prevKnife = prevFull = prevOpts = 1; g_bQolKnifeHeld = false; return; }   // no edge on regaining focus
    const int capturing = Options_IsCapturing();     // a key is being bound: nothing may act on it

    // RESET on the pad: the keyboard key is handled by the window itself
    // (OnKeyDown), so only the pad half is polled here, and it feeds the same
    // handler: first press opens the "return to title / exit" prompt, a second
    // one confirms, any other key cancels - exactly as with the key.
    const int reset = PadHotkeyDown(HK_RESET);
    if (reset && !prevReset && !capturing) {
        plat_inject_key_down(QOL_VK_PAD_RESET);
    }
    prevReset = reset;

    // Where the window does not handle the reset key itself (Linux), poll it.
    if (plat_keyboard_reset_is_polled() && g_QolHotkeys[HK_RESET] != 0) {
        const int resetKey = (plat_key_state(g_QolHotkeys[HK_RESET]) & 0x8000) != 0;
        if (resetKey && !prevResetKey && !capturing) plat_inject_key_down(QOL_VK_PAD_RESET);
        prevResetKey = resetKey;
    }

    // QUICK KNIFE: a press leaves a request that stays valid for a few frames; the
    // player code takes it the first frame it can act (PlayerAnimations.cpp).
    const int knife = HotkeyDown(HK_QKNIFE);
    g_bQolKnifeHeld = (knife != 0) && g_bQolQuickKnife && !capturing;   // held = stance on; released = weapon back
    if (knife && !prevKnife && g_bQolQuickKnife && !capturing) {
        g_iQolQkRequest = 8;
    } else if (g_iQolQkRequest > 0) {
        g_iQolQkRequest--;
    }
    prevKnife = knife;

    // QUICK KNIFE is on but its button is a game input in the saved pad layout (an older
    // layout has L2 = RUN): the hotkey stands down - say so instead of doing nothing.
    {
        static int prevBlocked = 0;
        const int kbit = QolPadHotkeyBit(HK_QKNIFE);
        if (g_bQolQuickKnife && !capturing && g_bPadConnected && kbit >= 0 && g_JoyRemapTbl[1][kbit] != 0) {
            const int down = (read_sidewinder_pad() >> kbit) & 1;
            if (down && !prevBlocked) Qol_Toast("KNIFE BUTTON IN USE: RESET GAMEPAD");
            prevBlocked = down;
        } else {
            prevBlocked = 0;
        }
    }

    // FULLSCREEN: the same switch OPTIONS > DISPLAY > WINDOW MODE sets, applied at once.
    const int full = HotkeyDown(HK_FULLSCREEN);
    if (full && !prevFull && !capturing) {
        g_bFullScreen = !g_bFullScreen;
        plat_display_request_apply();
        Qol_Toast("FULLSCREEN %s", g_bFullScreen ? "ON" : "OFF");
    }
    prevFull = full;

    // OPEN OPTIONS: a press leaves a short-lived request; GameLoop opens the in-game
    // options menu the first frame the player could open any menu (like the Select chord).
    const int opts = HotkeyDown(HK_OPTIONS);
    if (opts && !prevOpts && !capturing) {
        g_qolOptionsRequest = 8;
    } else if (g_qolOptionsRequest > 0) {
        g_qolOptionsRequest--;
    }
    prevOpts = opts;

    const int crt = HotkeyDown(HK_CRT);
    const int fps = HotkeyDown(HK_FPS);
    const int crtEdge = crt && !prevCrt;
    const int fpsEdge = fps && !prevFps;
    prevCrt = crt;
    prevFps = fps;

    if (crtEdge && !capturing) {
        g_iPostCrt = g_iPostCrt ? 0 : 1;
        if (g_bPostChainActive || !g_iPostCrt) {
            Qol_Toast("CRT %s", g_iPostCrt ? "ON" : "OFF");
        } else {
            Qol_Toast("CRT ON (NEEDS A RESTART)");
        }
        ConfigFile_SaveQol();
    }
    if (fpsEdge && !capturing) {
        g_bQolShowFps = !g_bQolShowFps;
        Qol_Toast("FPS COUNTER %s", g_bQolShowFps ? "ON" : "OFF");
        ConfigFile_SaveQol();
    }
}

// --- quick saves -----------------------------------------------------------------
#define QUICKSAVE_SLOT_BASE     99      // slot index -> savedat100.dat
#define QUICKSAVE_SLOT_COUNT    10
#define QUICKSAVE_COOLDOWN      90

static int s_qsSlot = 0;                // 0..9, shown as 1..10
static int s_qsPrev[4] = { 1, 1, 1, 1 };
static int s_qsCooldown = 0;

static int QuickSave_SlotIndex(void) { return QUICKSAVE_SLOT_BASE + s_qsSlot; }

// 1 when the slot holds something DebugQuick_LoadSlot would accept. The load
// machine fades to black BEFORE it restores the file, so a refusal there would
// strand a black screen: everything that can refuse is checked up front.
static int QuickSave_FileUsable(int slotIndex)
{
    char fileBuffer[DBG_SAVE_FILE_SIZE + 8];
    char path[512];
    sprintf(path, "%ssavedat%d.dat", GetSaveRoot(), slotIndex + 1);
    const int fileSize = ReadSaveFile(path, fileBuffer);
    if (fileSize < 0x200) return 0;
    if (!g_bDcMode && (((unsigned char)fileBuffer[0x233] & 3) != DC_DIFFICULTY_STANDARD)) return 0;
    return 1;
}

// The game's own "can the player open a menu right now" test (game_loop's
// menu-button detection), plus no menu, door, death fade or debug overlay.
static int QuickSave_PlayerFree(void)
{
    if (g_playerEntity.isBeingAttackedFlag != 0) return 0;
    if ((g_message_flags & 0x100) == 0 || (g_message_flags & 0x40) == 0) return 0;
    if ((g_main_state_flags & (MSF_MENU_ACTIVE | MSF_ROOM_TRANSITION | MSF_PLAYER_DEAD)) != 0) return 0;
    if (g_openMenuFlag != 0 || g_loadSaveStateFlag != 0) return 0;
    if (g_debugMenuOpen != 0 || g_debugOpenLoadScreenFlag != 0) return 0;
    if (QuickKnife_Active()) return 0;      // the knife is "equipped" only for the length of the slash
    return 1;
}

// Called once per gameplay frame from game_loop.
void QuickSave_Update(void)
{
    if (!g_bQolQuickSave) return;

    const int now[4] = { HotkeyDown(HK_QSAVE), HotkeyDown(HK_QLOAD),
                         HotkeyDown(HK_QSLOT_PREV), HotkeyDown(HK_QSLOT_NEXT) };
    int edge[4];
    for (int i = 0; i < 4; i++) {
        edge[i] = now[i] && !s_qsPrev[i] && g_bWindowFocused;
        s_qsPrev[i] = now[i];
    }
    if (s_qsCooldown > 0) s_qsCooldown--;

    // F6 / F7: pick the slot. Allowed whenever the game is running.
    if (edge[2] || edge[3]) {
        s_qsSlot = (s_qsSlot + QUICKSAVE_SLOT_COUNT + (edge[3] ? 1 : -1)) % QUICKSAVE_SLOT_COUNT;
        Qol_Toast("QUICK SLOT %d (%s)", s_qsSlot + 1,
                  QuickSave_FileUsable(QuickSave_SlotIndex()) ? "USED" : "EMPTY");
        return;
    }

    if (s_qsCooldown != 0 || (!edge[0] && !edge[1]) || !QuickSave_PlayerFree()) return;

    if (edge[0]) {
        const unsigned char counter = g_SavesCounter;
        DebugQuick_SaveSlot(QuickSave_SlotIndex());
        g_SavesCounter = counter;
        if (QuickSave_FileUsable(QuickSave_SlotIndex())) {
            Qol_Toast("QUICK SAVED (SLOT %d)", s_qsSlot + 1);
        } else {
            Qol_Toast("QUICK SAVE FAILED (SLOT %d)", s_qsSlot + 1);
        }
        s_qsCooldown = 15;
    } else if (QuickSave_FileUsable(QuickSave_SlotIndex())) {
        g_debugLoadSlot = QuickSave_SlotIndex();
        g_debugOpenLoadScreenFlag = 1;      // game_loop fades out, restores, restarts
        Qol_Toast("QUICK LOADING (SLOT %d)", s_qsSlot + 1);
        s_qsCooldown = QUICKSAVE_COOLDOWN;
    } else {
        Qol_Toast("SLOT %d IS EMPTY", s_qsSlot + 1);
        s_qsCooldown = 15;
    }
}
