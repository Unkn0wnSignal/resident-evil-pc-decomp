// ConfigFile.cpp - config.ini as the single settings store (both builds).
// See ConfigFile.h for the contract.
#include "ConfigFile.h"

#include "../Globals.h"
#include "../DebugPrint.h"
#include "../platform/platform.h"
#include "AssetPath.h"   // SetAssetBase / SetSaveRoot / SetAssetVersion
#include "HdTextures.h"  // HdTextures_Configure

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CONFIG_NAME "config.ini"
#define MAX_LINE    1024
#define MAX_LINES   512

#if defined(_WIN32)
#define kPathSep '\\'
#else
#define kPathSep '/'
#endif

namespace {

char s_path[260];
BOOL s_pathResolved = FALSE;

// The keys the game owns and rewrites on exit; everything else in the file is
// the player's and is left alone.
struct OwnedKey {
    const char* section;
    const char* key;
};

const OwnedKey kOwnedKeys[] = {
    { "Display", "FullScreen" },
    { "Display", "Width" },
    { "Display", "Height" },
    { "Display", "BitDepth" },
    { "Display", "VSync" },
    { "Player",  "PlayCount" },
    { "Player",  "ClearCount" },
    { "Input",   "KeyDef" },
    { "Input",   "SideDef" },
};
const int kOwnedKeyCount = (int)(sizeof(kOwnedKeys) / sizeof(kOwnedKeys[0]));

// The keys the title-screen options menu edits. They are the player's, so the
// exit-time save above leaves them alone; ConfigFile_SaveGameSettings() writes
// them when the menu is left. Kept apart for a second reason: a Battle Game run
// from OG/DC borrows Saturn mode by changing g_GameMode for its duration, and a
// save on exit in the middle of one must not record that as the player's choice.
const OwnedKey kGameKeys[] = {
    { "Assets", "Version" },
    { "Game",   "Mode" },
    { "Game",   "Ps1EndingCredits" },
    { "Game",   "Ps1FmvSubtitles" },
    { "Game",   "SkipUnskippableFmv" },
    { "Game",   "BattleGame" },
    { "Game",   "WesternDifficulty" },
    { "Textures", "HdTextures" },
    // GAME and DISPLAY pages (GameOptions.cpp). Preset is written empty: the explicit
    // Downsample / CRT keys below are the menu's, and a leftover Preset=PS1
    // would force them back on at every start.
    { "QoL",    "SkipIntros" },
    { "QoL",    "AutoSkipDoors" },
    { "QoL",    "QuickSave" },
    { "QoL",    "UnlockAllCostumes" },
    { "Video",  "Preset" },
    { "Video",  "Downsample" },
    { "Video",  "InternalScale" },
    { "Video",  "CRT" },
    { "Video",  "CRTScanlines" },
    { "Video",  "CRTMask" },
    { "Video",  "CRTCurvature" },
    // Appended after the original block so the indices above stay put.
    { "QoL",    "RunInBackground" },
    { "QoL",    "ShowFps" },
    { "Video",  "LivePostFx" },
    { "Hotkeys", "Crt" },
    { "Hotkeys", "Fps" },
    { "Hotkeys", "QuickSave" },
    { "Hotkeys", "QuickLoad" },
    { "Hotkeys", "SlotPrev" },
    { "Hotkeys", "SlotNext" },
    { "Hotkeys", "Reset" },
    { "PadHotkeys", "Crt" },
    { "PadHotkeys", "Fps" },
    { "PadHotkeys", "QuickSave" },
    { "PadHotkeys", "QuickLoad" },
    { "PadHotkeys", "SlotPrev" },
    { "PadHotkeys", "SlotNext" },
    { "PadHotkeys", "Reset" },
    { "QoL",    "QuickTurn" },          // appended last so no index above moves
    { "Hotkeys",    "QuickKnife" },     // 37: the QUICK KNIFE hotkey, keyboard
    { "PadHotkeys", "QuickKnife" },     // 38: ... and gamepad
    { "QoL",    "QuickKnife" },         // 39: the switch
    { "QoL",    "SkipDialogue" },       // 40: appended last, after QuickKnife (the other agent first used 37)
    { "QoL",    "Cheats" },             // 41: only whether EXTRAS shows the cheat rows; the cheats themselves are never saved
    { "Hotkeys",    "Fullscreen" },     // 42: FULLSCREEN hotkey, keyboard
    { "Hotkeys",    "OptionsMenu" },    // 43: OPEN OPTIONS hotkey, keyboard
    { "PadHotkeys", "Fullscreen" },     // 44: ... gamepad
    { "PadHotkeys", "OptionsMenu" },    // 45
    { "Input",  "PadStyle" },           // 46: auto / xbox / playstation / nintendo - only the NAMES of the pad buttons
    { "", "" },                         // 47: free (an empty entry is skipped when saving, so 48 keeps its index)
    { "Video",  "FmvAspect" },          // 48: 0 = FMV in 4:3 (original), 1 = stretched to the display (the other agent's)
};
// The first QoL key in the table: ConfigFile_SaveQol writes from here on.
const int kFirstQolKey = 8;
// The in-game GAME page also changes these three (Ps1EndingCredits,
// Ps1FmvSubtitles, SkipUnskippableFmv), so the QoL-only save writes them too.
// Mode, region, battle game, Western difficulty and HD mode stay out of it:
// they are not on the in-game page.
const int kFirstInGameGameKey = 2;
const int kLastInGameGameKey  = 4;
const char* const kHotkeyKeyNames[HK_COUNT] = {
    "Crt", "Fps", "QuickSave", "QuickLoad", "SlotPrev", "SlotNext", "Reset", "QuickKnife",
    "Fullscreen", "OptionsMenu",
};
// Where a hotkey sits in kGameKeys / the game[] array. The first seven were laid
// out as 22+h and 29+h; QUICK KNIFE, added later, is appended at the end so that
// no index above moves.
inline int HotkeyKeyIndex(int h) { return h < 7 ? 22 + h : h == 7 ? 37 : 42 + (h - 8); }   // Fullscreen 42, OptionsMenu 43
inline int HotkeyPadIndex(int h) { return h < 7 ? 29 + h : h == 7 ? 38 : 44 + (h - 8); }   // Fullscreen 44, OptionsMenu 45

// -1 = not chosen in the menu: write what is running.
int s_hdTexturesPending = -1;
const int kGameKeyCount = (int)(sizeof(kGameKeys) / sizeof(kGameKeys[0]));

BOOL FileExists(const char* path)
{
    FILE* f = fopen(path, "r");
    if (f == NULL) return FALSE;
    fclose(f);
    return TRUE;
}

void HexEncode(const BYTE* src, int count, char* out)
{
    static const char* kDigits = "0123456789ABCDEF";
    for (int i = 0; i < count; ++i) {
        out[i * 2]     = kDigits[src[i] >> 4];
        out[i * 2 + 1] = kDigits[src[i] & 0x0F];
    }
    out[count * 2] = '\0';
}

int HexNibble(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

void HexDecode(const char* src, BYTE* dst, int count)
{
    for (int i = 0; i < count; ++i) {
        const int hi = HexNibble(src[i * 2]);
        const int lo = HexNibble(src[i * 2 + 1]);
        if (hi < 0 || lo < 0) return;   // leave the rest at their current value
        dst[i] = (BYTE)((hi << 4) | lo);
    }
}

// Trim leading/trailing whitespace in place; returns the trimmed start.
char* Trim(char* s)
{
    while (*s == ' ' || *s == '\t') ++s;
    size_t n = strlen(s);
    while (n > 0 && (s[n - 1] == '\n' || s[n - 1] == '\r' ||
                     s[n - 1] == ' '  || s[n - 1] == '\t')) {
        s[--n] = '\0';
    }
    return s;
}

// Read `key` from `section`. Sections are tracked by the caller's scan.
BOOL ReadValue(const char* path, const char* section, const char* key,
               char* out, size_t outSize)
{
    FILE* f = fopen(path, "r");
    if (f == NULL) return FALSE;

    char line[MAX_LINE];
    char current[128] = "";
    BOOL found = FALSE;

    while (fgets(line, sizeof(line), f) != NULL) {
        char* p = Trim(line);
        if (*p == ';' || *p == '#' || *p == '\0') continue;

        if (*p == '[') {
            char* end = strchr(p, ']');
            if (end != NULL) {
                size_t n = (size_t)(end - p - 1);
                if (n >= sizeof(current)) n = sizeof(current) - 1;
                memcpy(current, p + 1, n);
                current[n] = '\0';
            }
            continue;
        }

        if (strcmp(current, section) != 0) continue;

        char* eq = strchr(p, '=');
        if (eq == NULL) continue;
        *eq = '\0';
        if (strcmp(Trim(p), key) != 0) continue;

        char* v = Trim(eq + 1);
        strncpy(out, v, outSize - 1);
        out[outSize - 1] = '\0';
        found = TRUE;
        break;
    }
    fclose(f);
    return found;
}

int ReadInt(const char* path, const char* section, const char* key, int fallback)
{
    char buf[64];
    if (!ReadValue(path, section, key, buf, sizeof(buf))) return fallback;
    return atoi(buf);
}

// Resolve a configured folder against the executable's directory. Absolute
// paths - including Windows drive and UNC forms, so a config.ini written on one
// machine still reads sensibly on the other platform - are used as written;
// everything else is joined onto `exeDir`. With no anchor the value is left
// relative to the working directory.
const char* ResolveConfiguredPath(const char* exeDir, const char* value,
                                  char* out, size_t outSize)
{
    if (!plat_path_is_absolute(value) && exeDir != NULL && exeDir[0] != '\0') {
        snprintf(out, outSize, "%s%c%s", exeDir, kPathSep, value);
        return out;
    }
    strncpy(out, value, outSize - 1);
    out[outSize - 1] = '\0';
    return out;
}

// Static line pool for keys that have to be inserted rather than replaced.
#define NEW_LINE_POOL 48
char s_newLine[NEW_LINE_POOL][700];
int  s_newLineUsed = 0;

void SetValue(const char* section, const char* key, const char* value,
              char** lines, int* count)
{
    char current[128] = "";
    int sectionHeader = -1;     // index of our section's [header]
    int sectionEnd = -1;        // index of the next section's header, if any

    for (int i = 0; i < *count; ++i) {
        char* p = Trim(lines[i]);
        if (*p == '[') {
            char* end = strchr(p, ']');
            if (end != NULL) {
                size_t n = (size_t)(end - p - 1);
                if (n >= sizeof(current)) n = sizeof(current) - 1;
                memcpy(current, p + 1, n);
                current[n] = '\0';
            }
            if (strcmp(current, section) == 0) {
                sectionHeader = i;
            } else if (sectionHeader >= 0 && sectionEnd < 0) {
                sectionEnd = i;
            }
            continue;
        }

        if (strcmp(current, section) != 0) continue;
        char* eq = strchr(p, '=');
        if (eq == NULL) continue;

        // Compare the key WITHOUT touching the line: an earlier version wrote
        // '\0' over the '=' while scanning, which silently ate the '=value'
        // part of every comment line and of the keys it passed over.
        char* keyEnd = eq;
        while (keyEnd > p && (keyEnd[-1] == ' ' || keyEnd[-1] == '\t')) --keyEnd;
        const size_t keyLen = strlen(key);
        if ((size_t)(keyEnd - p) != keyLen || strncmp(p, key, keyLen) != 0) continue;

        // Replace in place.
        if (s_newLineUsed < NEW_LINE_POOL) {
            snprintf(s_newLine[s_newLineUsed], sizeof(s_newLine[0]), "%s=%s", key, value);
            lines[i] = s_newLine[s_newLineUsed++];
        }
        return;
    }

    if (*count + 3 >= MAX_LINES || s_newLineUsed + 3 > NEW_LINE_POOL) return;

    if (sectionHeader < 0) {
        // Unknown section: append it whole.
        snprintf(s_newLine[s_newLineUsed], sizeof(s_newLine[0]), "%s", "");
        lines[(*count)++] = s_newLine[s_newLineUsed++];
        snprintf(s_newLine[s_newLineUsed], sizeof(s_newLine[0]), "[%s]", section);
        lines[(*count)++] = s_newLine[s_newLineUsed++];
        snprintf(s_newLine[s_newLineUsed], sizeof(s_newLine[0]), "%s=%s", key, value);
        lines[(*count)++] = s_newLine[s_newLineUsed++];
        return;
    }

    // Insert the key at the end of its section.
    const int at = (sectionEnd >= 0) ? sectionEnd : *count;
    snprintf(s_newLine[s_newLineUsed], sizeof(s_newLine[0]), "%s=%s", key, value);
    char* newLine = s_newLine[s_newLineUsed++];
    for (int i = *count; i > at; --i) lines[i] = lines[i - 1];
    lines[at] = newLine;
    (*count)++;
}

}  // namespace

// ---------------------------------------------------------------------------
const char* ConfigFile_Find(void)
{
    if (s_pathResolved) return s_path;

    // Next to the executable first - that is the folder the asset and save
    // paths default to, so the settings file belongs there too. The
    // working-directory candidates stay as a fallback for launching the
    // development build from the repository root.
    char exeDir[240] = "";
    char exePath[300] = "";
    if (plat_exe_dir(exeDir, sizeof(exeDir))) {
        snprintf(exePath, sizeof(exePath), "%s%c%s", exeDir, kPathSep, CONFIG_NAME);
        if (FileExists(exePath)) {
            strncpy(s_path, exePath, sizeof(s_path) - 1);
            s_path[sizeof(s_path) - 1] = '\0';
            s_pathResolved = TRUE;
            return s_path;
        }
    }

    static const char* kCandidates[] = {
        "./" CONFIG_NAME, CONFIG_NAME, "../" CONFIG_NAME, "../../" CONFIG_NAME,
    };

    for (int i = 0; i < 4; ++i) {
        if (FileExists(kCandidates[i])) {
            strncpy(s_path, kCandidates[i], sizeof(s_path) - 1);
            s_path[sizeof(s_path) - 1] = '\0';
            s_pathResolved = TRUE;
            return s_path;
        }
    }

    // Nothing to read: a fresh file is created next to the executable when we
    // know where that is, otherwise in the working directory.
    const char* target = (exePath[0] != '\0') ? exePath : "./" CONFIG_NAME;
    strncpy(s_path, target, sizeof(s_path) - 1);
    s_path[sizeof(s_path) - 1] = '\0';
    s_pathResolved = TRUE;
    return s_path;
}

// ---------------------------------------------------------------------------
// ---------------------------------------------------------------------------
// [Game] Mode <-> GAME_MODE_*.
//
// The name doubles as the asset overlay's folder name (SetAssetMode), so these
// two functions are the only place a mode name is spelled out. An unknown or
// missing name falls back to OG rather than refusing to start: a typo should
// give the stock game, not a black screen.
// ---------------------------------------------------------------------------
static const char* const kGameModeNames[] = { "OG", "DC", "SATURN", "DS" };
static const int kGameModeCount =
    (int)(sizeof(kGameModeNames) / sizeof(kGameModeNames[0]));

static const char* GameModeName(int mode)
{
    if (mode < 0 || mode >= kGameModeCount) {
        return kGameModeNames[GAME_MODE_OG];
    }
    return kGameModeNames[mode];
}

static int ParseGameMode(const char* name)
{
    if (name == NULL || name[0] == '\0') {
        return GAME_MODE_OG;
    }
    for (int i = 0; i < kGameModeCount; i++) {
        const char* a = name;
        const char* b = kGameModeNames[i];
        while (*a != '\0' && *b != '\0') {
            char ca = (*a >= 'a' && *a <= 'z') ? (char)(*a - 32) : *a;
            if (ca != *b) break;
            a++;
            b++;
        }
        if (*a == '\0' && *b == '\0') {
            return i;
        }
    }
    return GAME_MODE_OG;
}

void ConfigFile_EnsureExists(void)
{
    const char* path = ConfigFile_Find();
    if (FileExists(path)) return;

    FILE* f = fopen(path, "w");
    if (f == NULL) {
        dbg_printf("[CONFIG] could not create %s\n", path);
        return;
    }

    char keyHex[32 * 2 + 1];
    char sideHex[128 * 2 + 1];
    HexEncode(g_keyBindingData, (int)sizeof(g_keyBindingData), keyHex);
    HexEncode(g_joystickBindingData, (int)sizeof(g_joystickBindingData), sideHex);

    fprintf(f,
        "; config.ini - Resident Evil PC decomp configuration.\n"
        ";\n"
        "; The [Display], [Player] and [Input] values below are rewritten by the\n"
        "; game on exit. Everything else is yours to edit; comments are kept.\n"
        "\n"
        "[Display]\n"
        "; 0 = windowed, 1 = fullscreen\n"
        "FullScreen=%d\n"
        "; Resolution width\n"
        "Width=%u\n"
        "; Resolution height\n"
        "Height=%u\n"
        "; Bits per pixel (16 or 32)\n"
        "BitDepth=%u\n"
        "; Wait for vblank on present. 0 = off (default, and what the original did\n"
        "; in a window): the engine paces itself to 33 ms per tick in software.\n"
        "VSync=%d\n"
        "\n"
        "[Assets]\n"
        "; Folder that holds the USA/ and JPN/ data trees. Relative paths are\n"
        "; resolved from the game binary's own directory. Leave it empty to use\n"
        "; that directory itself, i.e. put USA/ next to the executable.\n"
        "Path=\n"
        "; Which tree to run. USA = North American/GOG, JPN = Japanese PC\n"
        "; (Biohazard). Selects the subfolder of Path that every asset uses.\n"
        "Version=%s\n"
        "\n"
        "[Save]\n"
        "; Folder holding savedat*.dat, relative to the binary's directory unless\n"
        "; written absolute. Leave it empty for <Assets Path>/SAVE: with the\n"
        "; default [Assets] Path that is SAVE/ beside the executable, the layout\n"
        "; the original used, and an existing save/ or Save/ is found as well.\n"
        "Path=\n"
        "\n"
        "[Game]\n"
        "; Which release's content to run. This one key selects BOTH the code\n"
        "; branches and the asset overlay folder searched ahead of the [Assets]\n"
        "; tree, so the two can never disagree.\n"
        ";   OG     = the PC release (the original PS1 game's content). Default,\n"
        ";            and the only mode that uses no overlay folder at all.\n"
        ";   DC     = Director's Cut (Japanese MediaKite / SLUS_005.51). Needs a\n"
        ";            DC/ folder beside USA/ holding only the files it changes or\n"
        ";            adds; anything it does not carry falls back to the tree\n"
        ";            [Assets] Version selects.\n"
        ";   SATURN = the Sega Saturn release, which adds the Tick, Zombie Wesker\n"
        ";            and the Battle Game on top of the campaign. Needs a SATURN/\n"
        ";            folder beside USA/ holding ONLY what the Saturn adds; the\n"
        ";            rooms, data and everything else it shares with the PC\n"
        ";            release fall back to the tree [Assets] Version selects.\n"
        ";   DS     = folder name reserved; no code behind it yet.\n"
        "Mode=%s\n"
        "; 1 = use the PS1 staff-credit overlay in the ending FMVs. DC enables it\n"
        "; automatically; OG leaves it off unless this key is set.\n"
        "Ps1EndingCredits=%d\n"
        "; 1 = draw the JPN PS1 subtitle lines over the prologue FMV, as the\n"
        "; Biohazard Director's Cut disc does. Needs the JPN asset tree; the USA\n"
        "; disc has no such subtitles.\n"
        "Ps1FmvSubtitles=%d\n"
        "; 1 = let every FMV be skipped with the usual buttons. The original's\n"
        "; per-movie mask leaves the endings, the staff rolls and two of the\n"
        "; cutscenes unskippable; set this to 1 to make those skippable too.\n"
        "SkipUnskippableFmv=%d\n"
        "; 1 = offer the Sega Saturn's BATTLE GAME item on the title screen even\n"
        "; without having cleared a game. The Saturn unlocks it with any ending\n"
        "; or a port-2 X+Y+Z+Start code; this is a read-time override for players\n"
        "; who would rather not do either, and it never writes the unlock into a\n"
        "; save. Works in every Mode (OG and DC included) but needs the SATURN/\n"
        "; folder imported with the asset migrator; without it the item is hidden.\n"
        "BattleGame=%d\n"
        "; 1 = play the PC release with the rules the PS1 / Saturn USA releases and\n"
        "; the Director's Cut ship: second-playthrough enemies from the first run,\n"
        "; no auto-aim, 2 ink ribbons per pick-up. Always on in Mode=SATURN and in\n"
        "; Mode=DC (except TRAINING), so it only matters for Mode=OG.\n"
        "WesternDifficulty=%d\n"
        "\n"
        "[Textures]\n"
        "; 1 = use the high-resolution replacements in the HD/ folder beside\n"
        "; USA/: a file HD/<hash>.webp is drawn in place of the texture whose\n"
        "; pixels hash to that name, at whatever resolution it has. Costs\n"
        "; nothing while the folder does not exist. See docs/HD_TEXTURES.md.\n"
        "HdTextures=1\n"
        "; 1 = write every texture the game uploads to HD/dump/<hash>.png, once\n"
        "; each - the originals a replacement set is made from. Leave it off for\n"
        "; normal play.\n"
        "DumpTextures=0\n"
        "\n"
        "[QoL]\n"
        "; Quality-of-life options. Set them in the title screen OPTIONS menu\n"
        "; (written here when you leave it) or edit them by hand.\n"
        "; 1 = skip the Capcom logo, the opening movie and PRESS ANY BUTTON.\n"
        "SkipIntros=0\n"
        "; 1 = door animations skip themselves (otherwise hold a direction or\n"
        "; the cancel button to skip one by hand).\n"
        "AutoSkipDoors=0\n"
        "; 1 = quick saves, keyboard only (hotkeys under [Hotkeys]: F5 save, F9\n"
        "; load, F6 / F7 previous / next slot). Ten slots, savedat100.dat ..\n"
        "; savedat109.dat, no ink ribbon, not counted as a save. Works only while\n"
        "; you are in control: not in menus, doors, cutscenes or when attacked.\n"
        "QuickSave=0\n"
        "; 1 = hold Down + Run to spin 180 degrees in about a quarter of a second.\n"
        "; Also under OPTIONS > GAME.\n"
        "QuickTurn=0\n"
        "; 1 = keep running when the window is not the one in focus (input is\n"
        "; ignored meanwhile). 0 = pause, as the original does.\n"
        "; 1 = the QUICK KNIFE hotkey (a pad button, L2 by default; see [Hotkeys] and\n"
        "; [PadHotkeys]) slashes with the knife, then puts your weapon back.\n"
        "QuickKnife=0\n"
        "; 1 = a press of Action or Cancel finishes the text being typed; on a timed\n"
        "; page (cutscene dialogue) it moves on at once. Also on OPTIONS > GAME.\n"
        "SkipDialogue=0\n"
        "; 1 = OPTIONS > EXTRAS shows the cheat rows (invincible, infinite ammo, full\n"
        "; health, room select); 0 hides them and turns them off. Only this is saved.\n"
        "Cheats=0\n"
        "RunInBackground=0\n"
        "; 1 = show the frame rate (hotkey below).\n"
        "ShowFps=0\n"
        "; 1 = every outfit (RE1, Alt, PC, DC, Saturn) can be chosen from the\n"
        "; start, without the unlock having been earned. Nothing is written to\n"
        "; bonus.dat, so turning this off hides them again.\n"
        "UnlockAllCostumes=0\n"
        "\n"
        "[Hotkeys]\n"
        "; Keyboard hotkeys (F1-F12, a letter or a digit). Rebind them on\n"
        "; OPTIONS > INPUT. F4 is the debug menu (debug only).\n"
        "Crt=F2\n"
        "Fps=F10\n"
        "QuickSave=F5\n"
        "QuickLoad=F9\n"
        "SlotPrev=F7\n"
        "SlotNext=F6\n"
        "Reset=F8\n"
        "QuickKnife=NONE\n"
        "Fullscreen=F11\n"
        "OptionsMenu=F1\n"
        "; Any of them can be NONE.\n"
        "\n"
        "[PadHotkeys]\n"
        "; The same hotkeys on the gamepad: default, none, or a pad button number as\n"
        "; shown on OPTIONS > INPUT. default = L3 for QuickSave, R3 for QuickLoad,\n"
        "; nothing for the others.\n"
        "Crt=default\n"
        "Fps=default\n"
        "QuickSave=default\n"
        "QuickLoad=default\n"
        "SlotPrev=default\n"
        "SlotNext=default\n"
        "Reset=default\n"
        "QuickKnife=default\n"
        "Fullscreen=default\n"
        "OptionsMenu=default\n"
        "\n"
        "[Debug]\n"
        "; Master switch for the port-added debug features: F4 debug menu, F3\n"
        "; texture viewer, F12 collision overlay. 0 = off, 1 = on.\n"
        "EnableDebug=%d\n"
        "\n"
        "[Player]\n"
        "PlayCount=%u\n"
        "ClearCount=%u\n"
        "\n"
        "[Input]\n"
        "; 32 keyboard virtual-key codes, then 128 bytes of pad bindings, as hex.\n"
        "KeyDef=%s\n"
        "SideDef=%s\n",
        g_bFullScreen ? 1 : 0,
        (unsigned)g_dwScreenWidth, (unsigned)g_dwScreenHeight,
        (unsigned)g_dwBitDepth, g_bVSync ? 1 : 0,
        (GetAssetVersion() == 1) ? "JPN" : "USA",
        GameModeName(g_GameMode),
        g_bPs1EndingCredits ? 1 : 0,
        g_bPs1FmvSubtitles ? 1 : 0,
        g_bSkipUnskippableFmv ? 1 : 0,
        g_bSaturnBattleGame ? 1 : 0,
        g_bWesternDifficultyOption ? 1 : 0,
#ifdef _DEBUG
        1,
#else
        0,
#endif
        (unsigned)g_dwPlayCount, (unsigned)g_dwClearCount,
        keyHex, sideHex);

    fclose(f);
    dbg_printf("[CONFIG] created %s\n", path);
}

// ---------------------------------------------------------------------------
BOOL ConfigFile_Load(void)
{
    // Anchor everything to the executable's own folder before looking at the
    // file: with no [Assets]/[Save] path configured that directory IS the base,
    // so the game no longer depends on the working directory. See the note in
    // AssetPath.h for why the compile-time roots still exist.
    char exeDir[240] = "";
    plat_exe_dir(exeDir, sizeof(exeDir));
    SetAssetBase(exeDir);
    SetSaveRoot(NULL);

    const char* path = ConfigFile_Find();
    if (!FileExists(path)) return FALSE;

    g_bFullScreen    = ReadInt(path, "Display", "FullScreen", g_bFullScreen ? 1 : 0) ? TRUE : FALSE;
    g_dwScreenWidth  = (DWORD)ReadInt(path, "Display", "Width", (int)g_dwScreenWidth);
    g_dwScreenHeight = (DWORD)ReadInt(path, "Display", "Height", (int)g_dwScreenHeight);
    g_dwBitDepth     = (DWORD)ReadInt(path, "Display", "BitDepth", (int)g_dwBitDepth);
    g_bVSync         = ReadInt(path, "Display", "VSync", g_bVSync ? 1 : 0) ? TRUE : FALSE;

    // Port-added post-processing. Player-owned: never rewritten on exit.
    g_iPostDownsample = ReadInt(path, "Video", "Downsample",    g_iPostDownsample) ? 1 : 0;
    g_iPostScale      = ReadInt(path, "Video", "InternalScale", g_iPostScale);
    g_iPostCrt        = ReadInt(path, "Video", "CRT",           g_iPostCrt) ? 1 : 0;
    g_iCrtScanlines   = ReadInt(path, "Video", "CRTScanlines",  g_iCrtScanlines);
    g_iCrtMask        = ReadInt(path, "Video", "CRTMask",       g_iCrtMask);
    g_iCrtCurvature   = ReadInt(path, "Video", "CRTCurvature",  g_iCrtCurvature);
    // [Video] Preset=PS1: the look of a PS1 emulator with box downscaling and a
    // CRT shader, in one key. It switches Downsample and CRT on whatever those
    // two keys say; the scale and the CRT strengths stay the player's.
    {
        char preset[16] = "";
        if (ReadValue(path, "Video", "Preset", preset, sizeof(preset)) &&
            (preset[0] == 'P' || preset[0] == 'p') && (preset[1] == 'S' || preset[1] == 's') &&
            preset[2] == '1' && preset[3] == '\0') {
            g_iPostDownsample = 1;
            g_iPostCrt = 1;
        }
    }
    g_iPostDownStart = g_iPostDownsample;       // for the menu's "needs a restart" test
    g_iPostCrtStart  = g_iPostCrt;
    if (g_iPostScale < 1) g_iPostScale = 1;
    if (g_iPostScale > 8) g_iPostScale = 8;
    if (g_iCrtScanlines < 0) g_iCrtScanlines = 0;  if (g_iCrtScanlines > 100) g_iCrtScanlines = 100;
    if (g_iCrtMask      < 0) g_iCrtMask = 0;       if (g_iCrtMask      > 100) g_iCrtMask = 100;
    if (g_iCrtCurvature < 0) g_iCrtCurvature = 0;  if (g_iCrtCurvature > 100) g_iCrtCurvature = 100;

    // Same clamps the Windows build applied.
    if (g_dwScreenWidth < 320) g_dwScreenWidth = 640;
    if (g_dwScreenHeight < 240) g_dwScreenHeight = 480;
    if (g_dwScreenWidth > 3840) g_dwScreenWidth = 3840;
    if (g_dwScreenHeight > 2160) g_dwScreenHeight = 2160;
    if (g_dwBitDepth != 16 && g_dwBitDepth != 32) g_dwBitDepth = 32;

    g_dwPlayCount  = (DWORD)ReadInt(path, "Player", "PlayCount", (int)g_dwPlayCount);
    g_dwClearCount = (DWORD)ReadInt(path, "Player", "ClearCount", (int)g_dwClearCount);

    char buf[128 * 2 + 1];
    if (ReadValue(path, "Input", "KeyDef", buf, sizeof(buf))) {
        HexDecode(buf, g_keyBindingData, (int)sizeof(g_keyBindingData));
    }
    if (ReadValue(path, "Input", "SideDef", buf, sizeof(buf))) {
        HexDecode(buf, g_joystickBindingData, (int)sizeof(g_joystickBindingData));
    }
    // The gamepad layout the title screen's options menu saved. Only a
    // complete value is taken: a short one would leave half a table behind.
    if (ReadValue(path, "Input", "PadDef", buf, sizeof(buf)) &&
        strlen(buf) == sizeof(g_JoyRemapTbl[1]) * 2) {
        HexDecode(buf, (BYTE*)g_JoyRemapTbl[1], (int)sizeof(g_JoyRemapTbl[1]));
    }

    // Asset and save folders. [Assets] Path is the folder that holds the USA/
    // and JPN/ trees; [Save] Path is where savedat*.dat goes. Both are relative
    // to the executable's directory unless written absolute.
    char value[240];
    char resolved[320];
    if (ReadValue(path, "Assets", "Path", value, sizeof(value)) && value[0] != '\0') {
        SetAssetBase(ResolveConfiguredPath(exeDir, value, resolved, sizeof(resolved)));
    }
    if (ReadValue(path, "Save", "Path", value, sizeof(value)) && value[0] != '\0') {
        SetSaveRoot(ResolveConfiguredPath(exeDir, value, resolved, sizeof(resolved)));
    }

    char version[16];
    if (ReadValue(path, "Assets", "Version", version, sizeof(version))) {
        SetAssetVersion(version);
    }

    dbg_printf("[CONFIG] assets=%s save=%s\n", GetAssetRoot(), GetSaveRoot());

    g_debugFeaturesEnabled = ReadInt(path, "Debug", "EnableDebug",
#ifdef _DEBUG
                                     1
#else
                                     0
#endif
                                     );

    // Content mode. [Game] Mode is the single switch: it sets g_GameMode AND
    // the asset overlay folder.
    char modeName[16];
    if (ReadValue(path, "Game", "Mode", modeName, sizeof(modeName))) {
        g_GameMode = ParseGameMode(modeName);
    } else {
        // Pre-Mode config files said [Game] DcMode=1. Honour it rather than
        // silently booting OG against a config the user believes selects the
        // Director's Cut; writing the file back replaces it with Mode=.
        g_GameMode = ReadInt(path, "Game", "DcMode", 0) ? GAME_MODE_DC
                                                        : GAME_MODE_OG;
    }
    // OG uses no overlay; every other mode overlays a folder of its own name.
    SetAssetMode(g_GameMode == GAME_MODE_OG ? "" : GameModeName(g_GameMode));
    g_bPs1EndingCredits = ReadInt(path, "Game", "Ps1EndingCredits", 0) != 0;
    // JPN FMV subtitle overlay. Off by default: the assets only exist in the
    // JPN tree, and the USA build has no equivalent.
    g_bPs1FmvSubtitles = ReadInt(path, "Game", "Ps1FmvSubtitles", 0) != 0;
    // Port-added: overrides the per-FMV skip mask so the movies the original
    // marks unskippable can be skipped too. Off unless the key is set.
    g_bSkipUnskippableFmv = ReadInt(path, "Game", "SkipUnskippableFmv", 0) != 0;
    // Saturn Battle Game title item, forced on without an ending. The unlock
    // itself still lives in the save block; this only overrides the test.
    g_bSaturnBattleGame = ReadInt(path, "Game", "BattleGame", 0) != 0;
    // Western difficulty for the PC release and the DC (not TRAINING); the USA Saturn forces it.
    g_bWesternDifficultyOption = ReadInt(path, "Game", "WesternDifficulty", 0) != 0;
    // Port-added quality-of-life switches. Player-owned: read here, never
    // rewritten by ConfigFile_Save.
    // SkipIntros used to be called SkipLogos (it only left out the Capcom logo).
    g_bQolSkipIntros        = ReadInt(path, "QoL", "SkipIntros",
                                      ReadInt(path, "QoL", "SkipLogos", 0)) != 0;
    g_bQolAutoSkipDoors     = ReadInt(path, "QoL", "AutoSkipDoors",     0) != 0;
    g_bQolQuickSave         = ReadInt(path, "QoL", "QuickSave",         0) != 0;
    g_bQolQuickTurn         = ReadInt(path, "QoL", "QuickTurn",         0) != 0;
    g_bQolQuickKnife        = ReadInt(path, "QoL", "QuickKnife",        0) != 0;
    g_bQolSkipDialogue      = ReadInt(path, "QoL", "SkipDialogue",      0) != 0;
    g_bCheatsUnlocked       = ReadInt(path, "QoL", "Cheats",            0) != 0;
    {
        char style[16] = "";
        g_iPadStyle = 0;
        if (ReadValue(path, "Input", "PadStyle", style, sizeof(style))) {
            const char* t = Trim(style);
            if (_stricmp(t, "xbox") == 0)                                   g_iPadStyle = 1;
            else if (_stricmp(t, "playstation") == 0 || _stricmp(t, "ps") == 0) g_iPadStyle = 2;
            else if (_stricmp(t, "nintendo") == 0)                          g_iPadStyle = 3;
        }
    }
    g_bQolRunInBackground   = ReadInt(path, "QoL", "RunInBackground",   0) != 0;
    g_bQolShowFps           = ReadInt(path, "QoL", "ShowFps",           0) != 0;
    g_iPostLive             = ReadInt(path, "Video", "LivePostFx",      0);
    g_iFmvAspect            = ReadInt(path, "Video", "FmvAspect",       0) ? 1 : 0;
    for (int h = 0; h < HK_COUNT; ++h) {
        char text[24] = "";
        if (ReadValue(path, "Hotkeys", kHotkeyKeyNames[h], text, sizeof(text))) {
            const int vk = ConfigFile_ParseKey(Trim(text));
            if (vk > 0) g_QolHotkeys[h] = (unsigned char)vk;
            else if (vk < 0) g_QolHotkeys[h] = 0;               // NONE
        }
        char padText[24] = "";
        if (ReadValue(path, "PadHotkeys", kHotkeyKeyNames[h], padText, sizeof(padText))) {
            const char* t = Trim(padText);
            if (_stricmp(t, "none") == 0)         g_QolPadHotkeys[h] = QOL_PADHK_NONE;
            else if (_stricmp(t, "default") == 0 || t[0] == '\0') g_QolPadHotkeys[h] = QOL_PADHK_DEFAULT;
            else {
                const int bit = atoi(t);
                g_QolPadHotkeys[h] = (short)((bit >= 0 && bit < 32) ? bit : QOL_PADHK_NONE);
            }
        }
    }
    g_bQolUnlockAllCostumes = ReadInt(path, "QoL", "UnlockAllCostumes", 0) != 0;
    // Port-added: high-resolution texture replacement and the dump that feeds
    // it (system/HdTextures.h).
    HdTextures_Configure(ReadInt(path, "Textures", "HdTextures", 1) != 0,
                         ReadInt(path, "Textures", "DumpTextures", 0) != 0);
    dbg_printf("[CONFIG] mode=%s overlay=%s ps1_credits=%d\n", GameModeName(g_GameMode),
               GetAssetModeName()[0] ? GetAssetModeName() : "(none)",
               g_bPs1EndingCredits ? 1 : 0);

    // The port always renders in hardware; the original's adapter picker is gone.
    g_dwSelectedDisplayAdapterID = 1;
    g_dwSelectedDisplayModeID = 0;

    dbg_printf("[CONFIG] loaded %s (%ux%u, %s)\n", path,
               (unsigned)g_dwScreenWidth, (unsigned)g_dwScreenHeight,
               g_bFullScreen ? "fullscreen" : "windowed");
    return TRUE;
}

// ---------------------------------------------------------------------------
static void SaveKeys(BOOL gameSettings, int gameMode, int regionJpn, int firstGameKey = 0)
{
    const char* path = ConfigFile_Find();

    // Slurp the file into lines so unknown keys, comments and section order
    // survive; only the keys we own are replaced. Inserted lines come from the
    // static pool, so only the ones recorded here may be freed.
    char* lines[MAX_LINES];
    char* malloced[MAX_LINES];
    int mallocedCount = 0;
    int count = 0;
    s_newLineUsed = 0;

    FILE* f = fopen(path, "r");
    if (f != NULL) {
        char buf[MAX_LINE];
        while (count < MAX_LINES && fgets(buf, sizeof(buf), f) != NULL) {
            size_t n = strlen(buf);
            while (n > 0 && (buf[n - 1] == '\n' || buf[n - 1] == '\r')) buf[--n] = '\0';
            lines[count] = (char*)malloc(n + 1);
            if (lines[count] == NULL) break;
            memcpy(lines[count], buf, n + 1);
            malloced[mallocedCount++] = lines[count];
            count++;
        }
        fclose(f);
    }

    char values[kOwnedKeyCount][600];
    char keyHex[32 * 2 + 1];
    char sideHex[128 * 2 + 1];
    HexEncode(g_keyBindingData, (int)sizeof(g_keyBindingData), keyHex);
    HexEncode(g_joystickBindingData, (int)sizeof(g_joystickBindingData), sideHex);

    snprintf(values[0], sizeof(values[0]), "%d", g_bFullScreen ? 1 : 0);
    snprintf(values[1], sizeof(values[1]), "%u", (unsigned)g_dwScreenWidth);
    snprintf(values[2], sizeof(values[2]), "%u", (unsigned)g_dwScreenHeight);
    snprintf(values[3], sizeof(values[3]), "%u", (unsigned)g_dwBitDepth);
    snprintf(values[4], sizeof(values[4]), "%d", g_bVSync ? 1 : 0);
    snprintf(values[5], sizeof(values[5]), "%u", (unsigned)g_dwPlayCount);
    snprintf(values[6], sizeof(values[6]), "%u", (unsigned)g_dwClearCount);
    snprintf(values[7], sizeof(values[7]), "%s", keyHex);
    snprintf(values[8], sizeof(values[8]), "%s", sideHex);

    for (int i = 0; i < kOwnedKeyCount; ++i) {
        SetValue(kOwnedKeys[i].section, kOwnedKeys[i].key, values[i], lines, &count);
    }

    // Static: this runs on a game task's stack when the options menu saves.
    static char padHex[32 * 4 * 2 + 1];
    if (gameSettings) {
        char game[kGameKeyCount][16];
        snprintf(game[0], sizeof(game[0]), "%s", regionJpn ? "JPN" : "USA");
        snprintf(game[1], sizeof(game[1]), "%s", GameModeName(gameMode));
        snprintf(game[2], sizeof(game[2]), "%d", g_bPs1EndingCredits ? 1 : 0);
        snprintf(game[3], sizeof(game[3]), "%d", g_bPs1FmvSubtitles ? 1 : 0);
        snprintf(game[4], sizeof(game[4]), "%d", g_bSkipUnskippableFmv ? 1 : 0);
        snprintf(game[5], sizeof(game[5]), "%d", g_bSaturnBattleGame ? 1 : 0);
        snprintf(game[6], sizeof(game[6]), "%d", g_bWesternDifficultyOption ? 1 : 0);
        snprintf(game[7], sizeof(game[7]), "%d",
                 s_hdTexturesPending >= 0 ? s_hdTexturesPending : (HdTextures_ReplaceEnabled() ? 1 : 0));
        snprintf(game[8],  sizeof(game[8]),  "%d", g_bQolSkipIntros ? 1 : 0);
        snprintf(game[9],  sizeof(game[9]),  "%d", g_bQolAutoSkipDoors ? 1 : 0);
        snprintf(game[10], sizeof(game[10]), "%d", g_bQolQuickSave ? 1 : 0);
        snprintf(game[11], sizeof(game[11]), "%d", g_bQolUnlockAllCostumes ? 1 : 0);
        snprintf(game[12], sizeof(game[12]), "%s", "");
        snprintf(game[13], sizeof(game[13]), "%d", g_iPostDownsample ? 1 : 0);
        snprintf(game[14], sizeof(game[14]), "%d", g_iPostScale);
        snprintf(game[15], sizeof(game[15]), "%d", g_iPostCrt ? 1 : 0);
        snprintf(game[16], sizeof(game[16]), "%d", g_iCrtScanlines);
        snprintf(game[17], sizeof(game[17]), "%d", g_iCrtMask);
        snprintf(game[18], sizeof(game[18]), "%d", g_iCrtCurvature);
        snprintf(game[19], sizeof(game[19]), "%d", g_bQolRunInBackground ? 1 : 0);
        snprintf(game[20], sizeof(game[20]), "%d", g_bQolShowFps ? 1 : 0);
        snprintf(game[21], sizeof(game[21]), "%d", g_iPostLive);
        for (int h = 0; h < HK_COUNT; ++h) {
            ConfigFile_KeyName(g_QolHotkeys[h], game[HotkeyKeyIndex(h)], sizeof(game[HotkeyKeyIndex(h)]));
        }
        for (int h = 0; h < HK_COUNT; ++h) {
            const int v = g_QolPadHotkeys[h];
            char* out = game[HotkeyPadIndex(h)];
            const size_t outSize = sizeof(game[HotkeyPadIndex(h)]);
            if (v == QOL_PADHK_DEFAULT)   snprintf(out, outSize, "default");
            else if (v < 0)               snprintf(out, outSize, "none");
            else                          snprintf(out, outSize, "%d", v);
        }
        snprintf(game[36], sizeof(game[36]), "%d", g_bQolQuickTurn ? 1 : 0);
        snprintf(game[39], sizeof(game[39]), "%d", g_bQolQuickKnife ? 1 : 0);
        snprintf(game[40], sizeof(game[40]), "%d", g_bQolSkipDialogue ? 1 : 0);
        snprintf(game[41], sizeof(game[41]), "%d", g_bCheatsUnlocked ? 1 : 0);
        {
            static const char* const kStyle[4] = { "auto", "xbox", "playstation", "nintendo" };
            snprintf(game[46], sizeof(game[46]), "%s", kStyle[(g_iPadStyle >= 0 && g_iPadStyle < 4) ? g_iPadStyle : 0]);
        }
        snprintf(game[48], sizeof(game[48]), "%d", g_iFmvAspect ? 1 : 0);
        for (int i = 0; i < kGameKeyCount; ++i) {
            if (i < firstGameKey &&
                !(i >= kFirstInGameGameKey && i <= kLastInGameGameKey)) {
                continue;       // QoL-only save: skip the keys the in-game menu cannot change
            }
            if (kGameKeys[i].key[0] == '\0') {
                continue;       // a reserved index, nothing to save
            }
            SetValue(kGameKeys[i].section, kGameKeys[i].key, game[i], lines, &count);
        }
    }

    // The gamepad layout: g_JoyRemapTbl[1], 32 little-endian dwords. A key
    // of its own - SideDef above is the 1997 installer's blob, which the
    // game reads and writes back but never applies to the live table.
    // Written by the title menu's full save, as before, AND whenever the layout was
    // edited (g_bPadLayoutDirty): OPTIONS > INPUT is in the in-game menu too, whose
    // save and the exit save never wrote it, so a pad layout changed in game was lost
    // on restart. Not written otherwise: the table can hold the auto-installed
    // default of whichever pad was plugged in, which must not stick to another pad.
    if ((gameSettings && firstGameKey == 0) || g_bPadLayoutDirty) {
        HexEncode((const BYTE*)g_JoyRemapTbl[1], (int)sizeof(g_JoyRemapTbl[1]), padHex);
        SetValue("Input", "PadDef", padHex, lines, &count);
        g_bPadLayoutDirty = FALSE;
    }

    f = fopen(path, "w");
    if (f == NULL) {
        dbg_printf("[CONFIG] could not write %s\n", path);
    } else {
        for (int i = 0; i < count; ++i) {
            fprintf(f, "%s\n", lines[i]);
        }
        fclose(f);
    }

    for (int i = 0; i < mallocedCount; ++i) {
        free(malloced[i]);
    }
}

void ConfigFile_Save(void)
{
    SaveKeys(FALSE, 0, 0);
}

void ConfigFile_SaveGameSettings(int gameMode, int regionJpn)
{
    SaveKeys(TRUE, gameMode, regionJpn);
}

void ConfigFile_SaveQol(void)
{
    // Mode and region are not written from this index on, so 0 is never used.
    SaveKeys(TRUE, 0, 0, kFirstQolKey);
}

const char* ConfigFile_KeyName(int vk, char* buf, size_t size)
{
    if (vk == 0) {
        snprintf(buf, size, "NONE");
    } else if (vk >= 0x70 && vk <= 0x7B) {
        snprintf(buf, size, "F%d", vk - 0x70 + 1);
    } else if ((vk >= '0' && vk <= '9') || (vk >= 'A' && vk <= 'Z')) {
        snprintf(buf, size, "%c", vk);
    } else if (vk == 0x0D) {
        snprintf(buf, size, "ENTER");
    } else if (vk == 0x20) {
        snprintf(buf, size, "SPACE");
    } else {
        snprintf(buf, size, "0x%02X", vk & 0xFF);
    }
    return buf;
}

int ConfigFile_ParseKey(const char* text)
{
    if (text == NULL || text[0] == '\0') return 0;
    if (_stricmp(text, "none") == 0) return -1;         // explicitly no key
    char t[16];
    size_t n = 0;
    for (; text[n] != '\0' && n < sizeof(t) - 1; ++n) {
        const char c = text[n];
        t[n] = (c >= 'a' && c <= 'z') ? (char)(c - 'a' + 'A') : c;
    }
    t[n] = '\0';

    if (t[0] == 'F' && t[1] >= '1' && t[1] <= '9') {
        const int f = atoi(t + 1);
        if (f >= 1 && f <= 12) return 0x70 + f - 1;
    }
    if (n == 1 && ((t[0] >= '0' && t[0] <= '9') || (t[0] >= 'A' && t[0] <= 'Z'))) return t[0];
    if (strcmp(t, "ENTER") == 0) return 0x0D;
    if (strcmp(t, "SPACE") == 0) return 0x20;
    const long v = strtol(t, NULL, 0);          // 0x77 or 119
    return (v > 0 && v < 255) ? (int)v : 0;
}

void ConfigFile_SetHdTextures(int enabled)
{
    s_hdTexturesPending = enabled ? 1 : 0;
}

const char* ConfigFile_GameModeName(int mode)
{
    return GameModeName(mode);
}
