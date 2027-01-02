/* Ringmaster launcher: the settings table, reading and writing the game's files, backups and
 * the Check tab's checks. Everything here comes from docs/settings-audit.md. */
#ifdef _WIN32
#include <windows.h>
#else
#include "test/winshim.h"   /* native unit tests (test/test_settings.c) */
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "settings.h"
#include "bindings.h"

char g_game[260];

#define A(tab, grp, label, help, key, type, def, ch, mn, mx, fl) \
    { tab, grp, label, help, SRC_AUTOEXEC, NULL, key, NULL, type, def, ch, mn, mx, fl, {0}, {0}, 0, {0}, {0}, 0, 0, {0}, {0}, {0}, {0} }
#define R(tab, grp, label, help, sec, key, type, def, ch, mn, mx, fl) \
    { tab, grp, label, help, SRC_REN, sec, key, NULL, type, def, ch, mn, mx, fl, {0}, {0}, 0, {0}, {0}, 0, 0, {0}, {0}, {0}, {0} }
#define P(tab, grp, label, help, key, type, def, ch, mn, mx, fl) \
    { tab, grp, label, help, SRC_PROXY, "Proxy", key, NULL, type, def, ch, mn, mx, fl, {0}, {0}, 0, {0}, {0}, 0, 0, {0}, {0}, {0}, {0} }
#define C(tab, grp, label, help, key, type, def, ch, mn, mx, fl) \
    { tab, grp, label, help, SRC_PROXY, "Controller", key, NULL, type, def, ch, mn, mx, fl, {0}, {0}, 0, {0}, {0}, 0, 0, {0}, {0}, {0}, {0} }
#define S(tab, grp, label, help, key, type, def, ch, mn, mx, fl) \
    { tab, grp, label, help, SRC_PROXY, "Sound", key, NULL, type, def, ch, mn, mx, fl, {0}, {0}, 0, {0}, {0}, 0, 0, {0}, {0}, {0}, {0} }
#define G(tab, grp, label, help, key, type, def, ch, mn, mx, fl) \
    { tab, grp, label, help, SRC_PROXY, "Game", key, NULL, type, def, ch, mn, mx, fl, {0}, {0}, 0, {0}, {0}, 0, 0, {0}, {0}, {0}, {0} }
#define LATER(tab, grp, label, help) \
    { tab, grp, label, help, SRC_NONE, NULL, NULL, NULL, ST_COMBO, "", "=Coming in a later Ringmaster version", 0, 0, F_LATER, {0}, {0}, 0, {0}, {0}, 0, 0, {0}, {0}, {0}, {0} }
#define NOTE(tab, grp, label) \
    { tab, grp, label, NULL, SRC_NONE, NULL, NULL, NULL, ST_NOTE, "", NULL, 0, 0, 0, {0}, {0}, 0, {0}, {0}, 0, 0, {0}, {0}, {0}, {0} }

#define ONOFF  "1|0"
#define ONOFFF "1.0|0.0"

Setting g_settings[] = {
    /* ---- Display */
    A(TAB_DISPLAY, "Screen", "Mode", "Fullscreen covers the whole monitor (a borderless window). Windowed uses the window size below.",
      "Windowed", ST_COMBO, "0", "0=Fullscreen (borderless)|1=Windowed", 0, 0, 0),
    R(TAB_DISPLAY, "Screen", "Monitor", "Which monitor the game uses. Primary follows whichever monitor Windows "
      "has as the main one. If a chosen monitor isn't connected, the game uses the primary monitor. On a "
      "portrait monitor the picture is 4:3 and fills the width, with black above and below.",
      "Display", "Monitor", ST_MONITOR, "", NULL, 0, 0, 0),
    { TAB_DISPLAY, "Screen", "Window size",
      "Only for windowed mode. Fullscreen always covers the monitor; the 3D view's own resolution is on the Graphics tab, the HUD's size below.", SRC_AUTOEXEC, NULL, "ScreenWidth", "ScreenHeight", ST_RES, NULL, NULL,
      0, 0, 0, {0}, {0}, 0, {0}, {0}, 0, 0, {0}, {0}, {0}, {0} },
    R(TAB_DISPLAY, "Screen", "Picture shape", "Fill the screen, or keep one shape and leave black bars where the screen has another: "
      "16:9 on an ultrawide monitor has bars left and right. 4:3 is the original game's shape.",
      "Display", "PictureShape", ST_COMBO, "0", "0=Fill the screen|16:9=16:9|16:10=16:10|4:3=4:3 (as the original)", 0, 0, 0),
    R(TAB_DISPLAY, "Menus and HUD", "HUD size", "Percent. 100 = the size at 1280 x 720. Larger numbers make the HUD, crosshair "
      "and pop-up messages bigger; 150 is as big as the original game at 640 x 480. With crisp pixels, sizes close to an even enlargement of the artwork are adjusted to it; at 1920 x 1080, 133 is one. The menus always fill the screen's height.",
      "Display", "HudSize", ST_NUMBER, "100", NULL, 50, 150, 0),
    R(TAB_DISPLAY, "Menus and HUD", "HUD on ultrawide screens", "Where the score, time and other side panels go on screens wider than "
      "16:9. Near the middle: where they'd be on a 16:9 screen. At the edges: the far left and right.",
      "Display", "HudMiddle", ST_COMBO, "1", "1=Near the middle|0=At the screen's edges", 0, 0, F_ADVANCED),
    R(TAB_DISPLAY, "Menus and HUD", "Menu and HUD scaling", "How the game's low-resolution 2D artwork is enlarged. Smooth: rounded edges, no visible "
      "pixels. Crisp pixels: every pixel of the artwork becomes a clean, hard-edged block.",
      "Display", "UiFilter", ST_COMBO, "2", "1=Smooth|2=Crisp pixels", 0, 0, F_ADVANCED),
    R(TAB_DISPLAY, "View", "Widescreen view", "Fill: keep the 4:3 vertical view and show more at the sides. "
      "Original: the game's own field of view (crops the top and bottom on wide screens).",
      "Display", "HorPlus", ST_COMBO, "1", "1=Fill the screen (Hor+)|0=Original", 0, 0, F_ADVANCED),
    A(TAB_DISPLAY, "View", "Field of view", "Degrees across a 4:3 screen (the game's setting; 90 is the default). "
      "With Fill, wider screens see more at the sides.", "c_FOV", ST_NUMBER, "90", NULL, 60, 130, 0),
    R(TAB_DISPLAY, "View", "Weapon field of view", "The first-person weapon's own field of view, in degrees across a 4:3 "
      "screen. 0 = the same as the view (as the original). A value below the view's keeps the weapon from stretching and "
      "showing its unmodelled back at wide fields of view; 75-90 suits most weapons.",
      "Display", "WeaponFOV", ST_NUMBER, "0", NULL, 0, 170, F_ADVANCED),
    R(TAB_DISPLAY, "Timing", "VSync", "On: in step with the monitor's refresh, no tearing. Off: as fast as possible.",
      "Display", "VSync", ST_COMBO, "1", "1=On|0=Off|-1=Driver decides", 0, 0, 0),
    R(TAB_DISPLAY, "Timing", "Frame-rate cap", "Frames per second, 0 = no cap. With a G-Sync or FreeSync screen, set it a few "
      "frames below the screen's highest refresh rate (117 for 120 Hz, for example): frames then reach the screen sooner. "
      "Ringmaster's own cap holds the rate exactly (the engine's MaxFPS lands 5-15 fps short); the Check tab makes sure MaxFPS is off.",
      "Display", "FrameCap", ST_NUMBER, "0", NULL, 0, 1000, 0),
    R(TAB_DISPLAY, "Timing", "Reduce black flashes", "For large black flashes with a checkered edge, seen now and then with some graphics "
      "drivers. On: the screen is cleared at the last moment, so a frame shown too early holds the previous picture "
      "and not black. The finished picture is the same either way.",
      "Display", "LateClear", ST_CHECK, "1", ONOFF, 0, 0, F_ADVANCED),
    G(TAB_DISPLAY, "Timing", "Smooth turning", "Characters turn smoothly in cutscenes and in play. The original smooths how they move, but "
      "turns them in up to 30 jumps a second.", "SmoothTurns", ST_CHECK, "1", ONOFF, 0, 0, F_ADVANCED),
    R(TAB_DISPLAY, "Switching away", "Overscan by one pixel", "On: the fullscreen window is one pixel taller than the "
      "screen, so the graphics driver never treats it as exclusive fullscreen; without it the first alt-tab "
      "can leave the game's picture on screen. Off: exactly the screen.",
      "Display", "Overscan", ST_CHECK, "1", ONOFF, 0, 0, F_ADVANCED),
    R(TAB_DISPLAY, "Switching away", "Minimise when switched away", "Fullscreen only, as the original game did.",
      "Display", "MinimizeOnSwitch", ST_CHECK, "1", ONOFF, 0, 0, F_ADVANCED),

    /* ---- Graphics */
    A(TAB_GRAPHICS, "Picture", "Brightness", "The game's own brightness (its Gamma setting), on the same 0-100 "
      "scale as the slider in the game's options; 50 is the normal picture. Also changes live from the game's "
      "menu. Ringmaster brightens only the game's picture, never the rest of the screen.",
      "Gamma", ST_COMBO, "1.0",
      "2.0=0 (darkest)|1.8=10|1.6=20|1.4=30|1.2=40|1.0=50 (normal)|0.8=60|0.6=70|0.4=80|0.2=90|0.05=100 (brightest)",
      0, 0, 0),
    R(TAB_GRAPHICS, "Picture", "3D resolution", "The size the 3D view is drawn at. Menus, HUD and text always keep the screen's "
      "full resolution. Above 100%: drawn larger and averaged down, for smoother edges and finer detail; 200% is four times "
      "the work for the graphics card. Below 100%: lighter for slow machines. The sizes in lines (480p...) are for an "
      "old-school look. Takes effect the next time the game starts.",
      "Display", "Resolution3D", ST_COMBO, "100",
      "400=400%|300=300%|200=200%|175=175%|150=150%|125=125%|100=100%, the screen's own|85=85%|75=75%|67=67%|50=50%|"
      "720p=720 lines|480p=480 lines|360p=360 lines|240p=240 lines", 0, 0, F_3DSIZE),
    R(TAB_GRAPHICS, "Picture", "Low-resolution scaling", "How the 3D view is enlarged when its resolution is below the screen's. "
      "Smooth: soft, no visible pixels. Crisp pixels: every pixel becomes a clean square block, as on an old monitor. "
      "No effect at 100% and above.",
      "Display", "Filter3D", ST_COMBO, "1", "1=Smooth|2=Crisp pixels", 0, 0, F_ADVANCED),
    R(TAB_GRAPHICS, "Picture", "Anti-aliasing", "Smooths jagged edges in the 3D view, including grates, fences and other textures "
      "with holes. More samples look smoother and need a stronger graphics card. Works together with 3D resolution; at 200% or "
      "more, 2x is plenty. Takes effect the next time the game starts.",
      "Display", "Antialiasing", ST_COMBO, "2", "0=Off|2=2x|4=4x|8=8x", 0, 0, 0),
    R(TAB_GRAPHICS, "Picture", "Dithering", "Hides the visible steps in dark fog and shading. Takes effect the next time the game starts.",
      "Display", "Dithering", ST_CHECK, "1", ONOFF, 0, 0, F_ADVANCED),
    R(TAB_GRAPHICS, "Picture", "Texture filtering", "How the game's textures are smoothed. Nearest: blocky "
      "pixels. Bilinear: the original game's look, with visible steps between detail levels on floors. "
      "Trilinear: smooth with no steps. Anisotropic: trilinear, and floors and walls also stay sharp at shallow "
      "angles; higher is sharper and costs a little more. Takes effect the next time the game starts.",
      "Display", "TextureFilter", ST_COMBO, "5",
      "0=Nearest|1=Bilinear (original)|2=Trilinear|3=Anisotropic 2x|4=Anisotropic 4x|5=Anisotropic 8x|6=Anisotropic 16x",
      0, 0, 0),
    A(TAB_GRAPHICS, "Detail (the game's own options)", "Global detail", "The level last chosen in the game's own options, which sets the options below there. Here it changes nothing by itself.",
      "c_GlobalDetail", ST_COMBO, "2.0", "0.0=Low|1.0=Medium|2.0=High|3.0=Custom", 0, 0, F_ADVANCED),
    A(TAB_GRAPHICS, "Detail (the game's own options)", "Particles", "How many. The game's own options call 0.75 High and keep it there.", "c_DetailParticles", ST_COMBO, "1.0", "0.0=None|0.25=Low|0.5=Medium|0.75=High|1.0=All", 0, 0, F_ADVANCED),
    A(TAB_GRAPHICS, "Detail (the game's own options)", "Special effects", NULL, "c_DetailSpecialFX", ST_CHECK, "1.0", ONOFFF, 0, 0, F_ADVANCED),
    A(TAB_GRAPHICS, "Detail (the game's own options)", "Weapon effects", "First-person weapon effects.", "c_DetailFirstPersonWeaponFX", ST_CHECK, "1.0", ONOFFF, 0, 0, F_ADVANCED),
    A(TAB_GRAPHICS, "Detail (the game's own options)", "Head bobbing", NULL, "c_DetailHeadBob", ST_CHECK, "1.0", ONOFFF, 0, 0, 0),
    A(TAB_GRAPHICS, "Detail (the game's own options)", "Screen flashes", "The game's \"flash blending\" (screen flashes when hit or picking things up).",
      "c_DetailFlashblend", ST_CHECK, "1.0", ONOFFF, 0, 0, 0),
    A(TAB_GRAPHICS, "Detail (the game's own options)", "Water ripples", "Rippling liquid surfaces (polygrids), such as the rising poison.", "c_DetailPolyGrids", ST_CHECK, "1.0", ONOFFF, 0, 0, F_ADVANCED),
    A(TAB_GRAPHICS, "Detail (the game's own options)", "Blood", "Also needed for blood splats.", "c_AllowBlood", ST_CHECK, "1.0", ONOFFF, 0, 0, 0),
    A(TAB_GRAPHICS, "Detail (the game's own options)", "Gib detail", "The game's default is 5; 0 = no gibs.", "GibDetail", ST_NUMBER, "5.0", NULL, 0, 10, F_ADVANCED),
    A(TAB_GRAPHICS, "Original effects (Ringmaster; on = as the original game drew it, off = left out, for comparison)",
      "Fog", "Fog where the level asks for it. The same switch as Enable Fog in the game's own options.", "c_EnableFog", ST_CHECK, "1", ONOFF, 0, 0, F_ADVANCED),
    A(TAB_GRAPHICS, "Original effects (Ringmaster; on = as the original game drew it, off = left out, for comparison)",
      "Mirrors and portals", "The same switch as Draw Mirrors in the game's own options.", "c_DrawPortals", ST_CHECK, "1", ONOFF, 0, 0, F_ADVANCED),
    A(TAB_GRAPHICS, "Original effects (Ringmaster; on = as the original game drew it, off = left out, for comparison)",
      "Chrome", "Moving metal reflection on the sword, black diamonds and other shiny models. The same switch as Environment Mapping in the game's own options.", "c_EnableEnvMap", ST_CHECK, "1", ONOFF, 0, 0, F_ADVANCED),
    R(TAB_GRAPHICS, "Original effects (Ringmaster; on = as the original game drew it, off = left out, for comparison)",
      "Dynamic lights", "Muzzle flashes, fireballs and other moving lights.", "Display", "DynamicLights", ST_CHECK, "1", ONOFF, 0, 0, F_ADVANCED),
    R(TAB_GRAPHICS, "Original effects (Ringmaster; on = as the original game drew it, off = left out, for comparison)",
      "Blob shadows", "Soft shadow under the player (cutscenes, mirrors).", "Display", "BlobShadows", ST_CHECK, "1", ONOFF, 0, 0, F_ADVANCED),
    R(TAB_GRAPHICS, "Original effects (Ringmaster; on = as the original game drew it, off = left out, for comparison)",
      "Sharp sky", "Keeps the small stars bright.", "Display", "SkySharp", ST_CHECK, "1", ONOFF, 0, 0, F_ADVANCED),
    R(TAB_GRAPHICS, "Ringmaster fixes and options", "Chrome on levels missing it",
      "Four levels ask for a chrome texture that doesn't exist, so chrome weapons lose their shine there (in the original "
      "too). On: use the game's own default chrome (Textures\\metal2.dtx) on those levels.",
      "Display", "ChromeFallback", ST_CHECK, "1", ONOFF, 0, 0, F_ADVANCED),
    R(TAB_GRAPHICS, "Ringmaster fixes and options", "Black-keyed splats", "Some blood splats have no transparency in their "
      "texture and showed as black cards; on: their black is treated as see-through.",
      "Display", "KeyFlatSprites", ST_CHECK, "1", ONOFF, 0, 0, F_ADVANCED),
    R(TAB_GRAPHICS, "Ringmaster fixes and options", "Scale thin lines with resolution", "Beams drawn as single lines get "
      "thicker at high resolutions, as they looked at 640x480.", "Display", "LineScale", ST_CHECK, "1", ONOFF, 0, 0, F_ADVANCED),
    R(TAB_GRAPHICS, "Ringmaster fixes and options", "Blood splats kept", "How many splats and marks stay on walls and "
      "floors (the oldest go first).", "Display", "Decals", ST_NUMBER, "1024", NULL, 0, 4096, F_ADVANCED),

    /* ---- Sound */
    A(TAB_SOUND, "Sound", "Sound", NULL, "c_DisableSound", ST_CHECK, "0", "0|1", 0, 0, 0),
    A(TAB_SOUND, "Sound", "Sound volume", "0-100", "c_SoundVolume", ST_NUMBER, "80", NULL, 0, 100, 0),
    A(TAB_SOUND, "Sound", "Speech", NULL, "c_SpeechEnabled", ST_CHECK, "1", ONOFF, 0, 0, 0),
    A(TAB_SOUND, "Sound", "Subtitles", NULL, "c_Subtitles", ST_CHECK, "1", ONOFF, 0, 0, 0),
    S(TAB_SOUND, "Sound", "Smooth panning", "Keeps the volume and left / right position of sounds up to date as you turn; the original moves them only ten times a second.",
      "SmoothPanning", ST_CHECK, "1", ONOFF, 0, 0, F_ADVANCED),
    A(TAB_SOUND, "Music and movies", "Music", NULL, "c_DisableMusic", ST_CHECK, "0", "0|1", 0, 0, 0),
    A(TAB_SOUND, "Music and movies", "Music volume", "0-100", "c_MusicVol", ST_NUMBER, "50", NULL, 0, 100, 0),
    S(TAB_SOUND, "Music and movies", "Music quality", "The music is played live by a synthesizer. The original leaves it at 22 kHz; 44 kHz can sound clearer.",
      "MusicRate", ST_COMBO, "44100", "44100=High (44 kHz)|0=Original (22 kHz)", 0, 0, F_ADVANCED),
    S(TAB_SOUND, "Music and movies", "Music player", "Ringmaster's plays the game's own music files by itself. Windows' own is the original way; on the Steam Deck and Linux "
      "it crashes the game.", "MusicPlayer", ST_COMBO, "0", "0=Ringmaster's|2=Windows' own (DirectMusic)", 0, 0, F_ADVANCED),
    A(TAB_SOUND, "Music and movies", "Skip intro movies", "Goes straight to the menu when the game starts. The movie at the end of the game still plays.", "c_DisableMovies", ST_CHECK, "0", ONOFF, 0, 0, 0),

    /* ---- Controls */
    A(TAB_CONTROLS, "Mouse", "Mouse sensitivity", "Lower is slower. The original's default, 2.5, is fast with a modern mouse.", "c_MouseSensitivity", ST_NUMBER, "1.0", NULL, 0.05, 20, F_FLOAT),
    A(TAB_CONTROLS, "Mouse", "Invert mouse", NULL, "c_MouseInvert", ST_CHECK, "0.0", ONOFFF, 0, 0, 0),
    A(TAB_CONTROLS, "Mouse", "Mouse look", NULL, "c_MouseLook", ST_CHECK, "1.0", ONOFFF, 0, 0, F_ADVANCED),
    A(TAB_CONTROLS, "Movement", "Always walk", NULL, "c_AlwaysWalk", ST_CHECK, "0.0", ONOFFF, 0, 0, F_ADVANCED),
    C(TAB_CONTROLS, "Controller", "Use a controller", "Xbox-type, PS4 and PS5 controllers, the Steam Deck, and anything Steam presents as an Xbox one. "
      "It can be plugged in at any time. Its buttons are on the Bindings tab.", "Enabled", ST_CHECK, "1", ONOFF, 0, 0, 0),
    C(TAB_CONTROLS, "Controller", "Work the menus too", "D-pad or stick to move, A to choose, B to go back, Start for the menu, "
      "and A to skip a cutscene.", "MenuControl", ST_CHECK, "1", ONOFF, 0, 0, F_ADVANCED),
    C(TAB_CONTROLS, "Controller", "Look speed, sideways", "Degrees per second with the stick fully tilted. 360 = a full turn in one second.",
      "LookSpeedX", ST_NUMBER, "220", NULL, 10, 1000, 0),
    C(TAB_CONTROLS, "Controller", "Look speed, up and down", "Degrees per second with the stick fully tilted.",
      "LookSpeedY", ST_NUMBER, "140", NULL, 10, 1000, 0),
    C(TAB_CONTROLS, "Controller", "Look response", "How the look stick speeds up as you tilt it. Finer: more control for small movements.",
      "LookCurve", ST_COMBO, "200", "100=Even|150=Slightly finer near the centre|200=Finer near the centre|300=Much finer near the centre", 0, 0, F_ADVANCED),
    C(TAB_CONTROLS, "Controller", "Invert look", NULL, "InvertLook", ST_CHECK, "0", ONOFF, 0, 0, 0),
    C(TAB_CONTROLS, "Controller", "Swap the sticks", "Move with the right stick and look with the left.", "SwapSticks", ST_CHECK, "0", ONOFF, 0, 0, 0),
    C(TAB_CONTROLS, "Controller", "Move stick dead zone (%)", "How far the stick moves before it counts. Raise it if you drift.",
      "MoveDeadZone", ST_NUMBER, "24", NULL, 0, 90, F_ADVANCED),
    C(TAB_CONTROLS, "Controller", "Look stick dead zone (%)", "How far the stick moves before it counts. Raise it if the view drifts.",
      "LookDeadZone", ST_NUMBER, "15", NULL, 0, 90, F_ADVANCED),
    C(TAB_CONTROLS, "Controller", "Trigger point (%)", "How far a trigger is pulled before it counts as pressed.", "TriggerPoint", ST_NUMBER, "25", NULL, 1, 95, F_ADVANCED),
    C(TAB_CONTROLS, "Controller", "Walk with a gentle tilt (%)", "Tilting the move stick less than this walks instead of running (the "
      "game has no speeds in between). 0 = always run.", "GentleTilt", ST_NUMBER, "50", NULL, 0, 95, F_ADVANCED),

    /* ---- Game */
    A(TAB_GAME, "Play", "Crosshair", "The game's own two, Ringmaster's, and any you add: each folder in interface\\crosshairs with a neutral.pcx is one.",
      "c_Crosshair", ST_COMBO, "1", "0=None|1=Default|2=Triangle", 0, 0, 0),
    A(TAB_GAME, "Play", "Auto-switch weapons", NULL, "c_AutoSwitch", ST_CHECK, "1", ONOFF, 0, 0, 0),
    A(TAB_GAME, "Play", "Auto-aim", NULL, "c_AutoAim", ST_CHECK, "0", ONOFF, 0, 0, 0),
    A(TAB_GAME, "Play", "Hint time (seconds)", NULL, "c_HintBoxTime", ST_NUMBER, "3.0", NULL, 0, 30, F_FLOAT | F_ADVANCED),
    A(TAB_GAME, "HUD", "Health", NULL, "c_HudHealth", ST_CHECK, "1", ONOFF, 0, 0, F_ADVANCED),
    A(TAB_GAME, "HUD", "Ammo", NULL, "c_HudAmmo", ST_CHECK, "1", ONOFF, 0, 0, F_ADVANCED),
    A(TAB_GAME, "HUD", "Armour", NULL, "c_HudArmor", ST_CHECK, "1", ONOFF, 0, 0, F_ADVANCED),
    A(TAB_GAME, "HUD", "Weapons", NULL, "c_HudWeapons", ST_CHECK, "1", ONOFF, 0, 0, F_ADVANCED),
    A(TAB_GAME, "HUD", "Player state", NULL, "c_HudPlayerState", ST_CHECK, "1", ONOFF, 0, 0, F_ADVANCED),
    A(TAB_GAME, "HUD", "Clues", NULL, "c_HudClues", ST_CHECK, "1", ONOFF, 0, 0, F_ADVANCED),
    A(TAB_GAME, "HUD", "Score", NULL, "c_HudScore", ST_CHECK, "1", ONOFF, 0, 0, F_ADVANCED),
    A(TAB_GAME, "HUD", "Time", NULL, "c_HudTime", ST_CHECK, "1", ONOFF, 0, 0, F_ADVANCED),
    A(TAB_GAME, "HUD", "Stats", NULL, "c_HudStats", ST_CHECK, "1", ONOFF, 0, 0, F_ADVANCED),
    A(TAB_GAME, "HUD", "Damage bars", "Which enemies get a damage bar when you fight them (single player).", "DamageBars", ST_COMBO, "0",
      "0=All enemies|1=All but the horde|2=Bosses only|3=None", 0, 0, F_ADVANCED),

    /* ---- Testing */
    R(TAB_TESTING, "Frame monitor", "Frame monitor at start", "Shown from the start (otherwise toggled in game with the key below).",
      "Display", "FrameMonitor", ST_CHECK, "0", ONOFF, 0, 0, 0),
    R(TAB_TESTING, "Frame monitor", "Frame monitor key", "Windows key code (121 = F10).", "Display", "FrameMonitorKey", ST_NUMBER, "121", NULL, 1, 254, 0),
    R(TAB_TESTING, "Frame monitor", "Frame trace key", "Writes the next 600 frames to the log (145 = Scroll Lock).", "Display", "FrameTraceKey", ST_NUMBER, "145", NULL, 1, 254, 0),
    R(TAB_TESTING, "Renderer debugging", "Snapshots (F11)", "Writes game memory to ringmaster_snapshot.bin (100-200 MB each).", "Debug", "Snapshot", ST_CHECK, "0", ONOFF, 0, 0, 0),
    R(TAB_TESTING, "Renderer debugging", "Draw models", NULL, "Debug", "Models", ST_CHECK, "1", ONOFF, 0, 0, 0),
    R(TAB_TESTING, "Renderer debugging", "Leave out what isn't in view", "Off: draw everything in the level, in view or not. Slower; for finding things that go missing at the edges of the picture.", "Debug", "ViewCulling", ST_CHECK, "1", ONOFF, 0, 0, 0),
    R(TAB_TESTING, "Renderer debugging", "Move doors and lifts", "Off: draw them where they started.", "Debug", "DoorTransform", ST_CHECK, "1", ONOFF, 0, 0, 0),
    R(TAB_TESTING, "Renderer, for comparison",
      "Lens flares", "Off: drawn as ordinary sprites.", "Display", "LensFlares", ST_CHECK, "1", ONOFF, 0, 0, 0),
    R(TAB_TESTING, "Renderer, for comparison",
      "Model lighting", "On: models take the light of the spot they stand in (the level's light grid). Off: the old Ringmaster method.",
      "Display", "ModelLighting", ST_CHECK, "1", ONOFF, 0, 0, 0),
    R(TAB_TESTING, "Renderer, for comparison",
      "Sprite lighting", "Smoke, frost and similar take on the level's light.", "Display", "SpriteLighting", ST_CHECK, "1", ONOFF, 0, 0, 0),
    R(TAB_TESTING, "Renderer, for comparison",
      "Sky", "Off: the sky is left black.", "Display", "Sky", ST_CHECK, "1", ONOFF, 0, 0, 0),
    R(TAB_TESTING, "Renderer, for comparison",
      "Sky parallax", "Sky layers move against each other as you move.", "Display", "SkyParallax", ST_CHECK, "1", ONOFF, 0, 0, 0),
    R(TAB_TESTING, "Renderer, for comparison",
      "Game-drawn effects", "Blood splats and spray, fire, frost (canvases).", "Display", "Canvases", ST_CHECK, "1", ONOFF, 0, 0, 0),
    R(TAB_TESTING, "Renderer, for comparison",
      "Sprite blending", NULL, "Display", "SpriteBlend", ST_COMBO, "0", "0=As the original (glows added)|1=Normal transparency for all", 0, 0, 0),
    R(TAB_TESTING, "Renderer, for comparison", "Hide model back faces", "Keeps the inside of models (the crystal ball) "
      "from showing through their front.", "Display", "ModelCulling", ST_CHECK, "1", ONOFF, 0, 0, 0),
    R(TAB_TESTING, "Renderer, for comparison", "Tell the game when switched away", "Windows' OpenGL layer can hold back the "
      "message that tells the game you switched away; Ringmaster then tells it itself.",
      "Display", "FocusFallback", ST_CHECK, "1", ONOFF, 0, 0, 0),
    P(TAB_TESTING, "Input proxy", "Device mode", "Must be 2: this is what fixed the startup crash.", "Mode", ST_COMBO, "2",
      "2=Keyboard and mouse only|1=Scan keyboards and mice|0=Pass everything through", 0, 0, F_REQUIRED),
    P(TAB_TESTING, "Input proxy", "Raw Input mouse", "Needed for smooth turning.", "MouseRaw", ST_CHECK, "1", ONOFF, 0, 0, F_REQUIRED),
    P(TAB_TESTING, "Input proxy", "Mouse merging", "2 is needed for smooth turning.", "MouseCoalesce", ST_COMBO, "2",
      "2=Merged, game frame clock|1=Merged|0=As Windows sends them", 0, 0, F_REQUIRED),
    P(TAB_TESTING, "Input proxy", "1 ms game clock", "Needed for smooth turning above 64 fps.", "PreciseTimer", ST_CHECK, "1", ONOFF, 0, 0, F_REQUIRED),
    P(TAB_TESTING, "Input proxy", "Proxy log", "dinput_proxy.log", "Log", ST_CHECK, "1", ONOFF, 0, 0, 0),
    P(TAB_TESTING, "Input proxy", "Mouse lines logged", "Frames of mouse data logged in full.", "DrainLogLines", ST_NUMBER, "6000", NULL, 0, 1000000, 0),

    /* ---- hidden: values Ringmaster needs, and dead switches that should sit at their defaults */
    G(TAB_HIDDEN, NULL, "Crosshair folder", NULL, CROSSHAIR_KEY, ST_COMBO, "", NULL, 0, 0, 0),      /* goes with c_Crosshair 2 */
    A(TAB_HIDDEN, NULL, "Renderer file", "Must be d3d.ren (Ringmaster's renderer).", "RenderDLL", ST_COMBO, "d3d.ren", NULL, 0, 0, F_REQUIRED),
    A(TAB_HIDDEN, NULL, "Joysticks switched off in the game", "Controllers are switched on and off by Controls > Use a controller; "
      "this must be off for them to work.", "c_DisableJoystick", ST_CHECK, "0", ONOFF, 0, 0, F_REQUIRED),
    A(TAB_HIDDEN, NULL, "Game's own joystick dead zone", "Ringmaster has its own; a large value here would swallow slow turns.",
      "c_JoyDeadZone", ST_NUMBER, "0.01", NULL, 0, 1, F_STALE | F_FLOAT),
    A(TAB_HIDDEN, NULL, "Old launcher: optimized surfaces", "Only the original renderer used it.", "c_EnableOptSurf", ST_CHECK, "1", ONOFF, 0, 0, F_STALE),
    A(TAB_HIDDEN, NULL, "Old launcher: light maps", "Only the original renderer used it.", "c_EnableLightmap", ST_CHECK, "1", ONOFF, 0, 0, F_STALE),
    A(TAB_HIDDEN, NULL, "Old launcher: triple buffering", "Only the original renderer used it.", "c_EnableTripBuf", ST_CHECK, "1", ONOFF, 0, 0, F_STALE),
    A(TAB_HIDDEN, NULL, "Old launcher: poly gap fixing", "Only the original renderer used it.", "c_EnableTJuncs", ST_CHECK, "1", ONOFF, 0, 0, F_STALE),
    A(TAB_HIDDEN, NULL, "Old launcher: DirectX 6 commands", "Only the original renderer used it.", "c_EnableDx6Cmds", ST_CHECK, "1", ONOFF, 0, 0, F_STALE),
    A(TAB_HIDDEN, NULL, "Old launcher: DirectX 7 commands", "Only the original renderer used it.", "c_EnableDx7Cmds", ST_CHECK, "1", ONOFF, 0, 0, F_STALE),
    A(TAB_HIDDEN, NULL, "Old launcher: beams", "Only the original renderer used it.", "c_EnableLines", ST_CHECK, "1", ONOFF, 0, 0, F_STALE),
    A(TAB_HIDDEN, NULL, "Old launcher: skin fullbrights", "Only the original renderer used it.", "c_EnableModelFB", ST_CHECK, "1", ONOFF, 0, 0, F_STALE),
    A(TAB_HIDDEN, NULL, "Old launcher: pixel doubling", "Only the original renderer used it.", "c_EnablePixDub", ST_CHECK, "1", ONOFF, 0, 0, F_STALE),
    A(TAB_HIDDEN, NULL, "Old launcher: multitexturing", "Only the original renderer used it.", "c_EnableMultiTex", ST_CHECK, "1", ONOFF, 0, 0, F_STALE),
    R(TAB_HIDDEN, NULL, "Ringmaster's own switch: fog", "Use Graphics > Fog instead: it is the game's own switch, so both menus agree.", "Display", "Fog", ST_CHECK, "1", ONOFF, 0, 0, F_STALE),
    R(TAB_HIDDEN, NULL, "Ringmaster's own switch: chrome", "Use Graphics > Chrome instead: it is the game's own switch, so both menus agree.", "Display", "Chrome", ST_CHECK, "1", ONOFF, 0, 0, F_STALE),
    R(TAB_HIDDEN, NULL, "Ringmaster's own switch: mirrors and portals", "Use Graphics > Mirrors instead: it is the game's own switch, so both menus agree.", "Display", "Mirrors", ST_CHECK, "1", ONOFF, 0, 0, F_STALE),
    A(TAB_HIDDEN, NULL, "Texture quality", "Only the original renderer used it.", "MaxTextureSize", ST_NUMBER, "16384.0", NULL, 0, 1e9, F_STALE),
};
int g_nsettings = sizeof g_settings / sizeof g_settings[0];

/* ------------------------------------------------------------ helpers */
static void path_of(char *out, size_t len, const char *name) { snprintf(out, len, "%s\\%s", g_game, name); }

static void trim(char *s)
{
    char *p = s;
    while (*p == ' ' || *p == '\t') p++;
    if (p != s) memmove(s, p, strlen(p) + 1);
    size_t n = strlen(s);
    while (n && (s[n - 1] == ' ' || s[n - 1] == '\t' || s[n - 1] == '\r' || s[n - 1] == '\n')) s[--n] = 0;
}

static int parse_num(const char *s, double *v)
{
    char *e;
    if (!*s) return 0;
    *v = strtod(s, &e);
    while (*e == ' ') e++;
    return *e == 0;
}

int val_equal(const char *a, const char *b)
{
    char x[RM_VAL], y[RM_VAL];
    snprintf(x, sizeof x, "%s", a ? a : ""); snprintf(y, sizeof y, "%s", b ? b : "");
    trim(x); trim(y);
    double p, q;
    if (parse_num(x, &p) && parse_num(y, &q)) return fabs(p - q) < 1e-6;
    return _stricmp(x, y) == 0;
}

static int g_mon_w = 1920, g_mon_h = 1080;
void settings_set_monitor_default(int w, int h) { g_mon_w = w; g_mon_h = h; }

const char *setting_default(const Setting *s)
{
    if (s->type == ST_RES) { snprintf(((Setting *)s)->defbuf, RM_VAL, "%d", g_mon_w); return s->defbuf; }
    return s->def ? s->def : "";
}
const char *setting_default2(const Setting *s)
{
    if (s->type == ST_RES) { snprintf(((Setting *)s)->defbuf2, RM_VAL, "%d", g_mon_h); return s->defbuf2; }
    return "";
}

int setting_differs(const Setting *s)
{
    if (s->src == SRC_NONE || s->type == ST_NOTE) return 0;
    if (!val_equal(s->cur, setting_default(s))) return 1;
    if (s->type == ST_RES && !val_equal(s->cur2, setting_default2(s))) return 1;
    return 0;
}

void setting_reset(Setting *s)
{
    if (s->src == SRC_NONE) return;
    snprintf(s->cur, RM_VAL, "%s", setting_default(s));
    if (s->type == ST_RES) snprintf(s->cur2, RM_VAL, "%s", setting_default2(s));
}

/* ------------------------------------------------------------ autoexec.cfg / default.cfg */
static TextFile g_ae, g_dc, g_pf;
char g_profile[64];
static char g_profile_rel[160];     /* "profiles\\<name>.cfg" */
int profile_in_use(void) { return g_pf.exists; }

const char *src_file(Src s)
{
    static char both[128];
    switch (s) {
    case SRC_AUTOEXEC:
        if (g_profile_rel[0] && g_pf.exists) { snprintf(both, sizeof both, "autoexec.cfg + %s", g_profile_rel); return both; }
        return "autoexec.cfg";
    case SRC_REN: return "ringmaster_ren.ini";
    case SRC_PROXY: return "dinput_proxy.ini";
    case SRC_SELF: return "ringmaster.ini";
    default: return "";
    }
}

static int g_cfg_fix[4096];
int g_cfg_fix_pending;
int g_bin_fix_pending;

static void tf_free(TextFile *t)
{
    for (int i = 0; i < t->n; i++) free(t->line[i]);
    free(t->line);
    memset(t, 0, sizeof *t);
}

static void tf_push(TextFile *t, const char *s, size_t len)
{
    if (t->n == t->cap) { t->cap = t->cap ? t->cap * 2 : 256; t->line = realloc(t->line, sizeof(char *) * t->cap); }
    char *c = malloc(len + 1); memcpy(c, s, len); c[len] = 0;
    t->line[t->n++] = c;
}

void tf_insert(TextFile *t, int at, const char *s)
{
    tf_push(t, "", 0);
    char *spare = t->line[t->n - 1];
    memmove(&t->line[at + 1], &t->line[at], sizeof(char *) * (size_t)(t->n - 1 - at));
    free(spare); t->line[at] = _strdup(s);
}
void tf_replace(TextFile *t, int at, const char *s) { free(t->line[at]); t->line[at] = _strdup(s); }

static int tf_load(TextFile *t, const char *name)
{
    tf_free(t);
    char p[MAX_PATH]; path_of(p, sizeof p, name);
    FILE *f = fopen(p, "rb");
    if (!f) return 0;
    fseek(f, 0, SEEK_END); long len = ftell(f); fseek(f, 0, SEEK_SET);
    char *buf = malloc(len + 1);
    len = (long)fread(buf, 1, len, f); buf[len] = 0; fclose(f);
    t->exists = 1;
    t->crlf = strstr(buf, "\r\n") != NULL;
    char *s = buf;
    while (*s) {
        char *e = strchr(s, '\n');
        size_t l = e ? (size_t)(e - s) : strlen(s);
        size_t k = l; if (k && s[k - 1] == '\r') k--;
        tf_push(t, s, k);
        if (!e) break;
        s = e + 1;
    }
    free(buf);
    return 1;
}

/* write via a temporary file, so a failure can't leave half a file */
static int tf_save(TextFile *t, const char *name)
{
    char p[MAX_PATH], tmp[MAX_PATH]; path_of(p, sizeof p, name);
    snprintf(tmp, sizeof tmp, "%s.ringmaster-tmp", p);
    FILE *f = fopen(tmp, "wb");
    if (!f) return 0;
    for (int i = 0; i < t->n; i++) { fputs(t->line[i], f); fputs(t->crlf || !t->exists ? "\r\n" : "\n", f); }
    if (fclose(f) != 0) { DeleteFileA(tmp); return 0; }
    if (!MoveFileExA(tmp, p, MOVEFILE_REPLACE_EXISTING)) { DeleteFileA(tmp); return 0; }
    return 1;
}

/* a "name" "value" line? */
static int var_line(const char *line, char *name, int nlen, char *val, int vlen)
{
    const char *s = line;
    while (*s == ' ' || *s == '\t') s++;
    if (*s != '"') return 0;
    const char *e = strchr(s + 1, '"');
    if (!e) return 0;
    snprintf(name, nlen, "%.*s", (int)(e - s - 1), s + 1);
    s = e + 1;
    while (*s == ' ' || *s == '\t') s++;
    if (*s != '"') return 0;
    e = strchr(s + 1, '"');
    if (!e) return 0;
    snprintf(val, vlen, "%.*s", (int)(e - s - 1), s + 1);
    return 1;
}

static int tf_find(TextFile *t, const char *key, char *val, int vlen)
{
    char n[128], v[RM_VAL];
    for (int i = 0; i < t->n; i++)
        if (var_line(t->line[i], n, sizeof n, v, sizeof v) && _stricmp(n, key) == 0) {
            if (val) snprintf(val, vlen, "%s", v);
            return i;
        }
    return -1;
}

static void tf_set(TextFile *t, const char *key, const char *val)
{
    char buf[256];
    snprintf(buf, sizeof buf, "\"%s\" \"%s\"", key, val);
    int i = tf_find(t, key, NULL, 0);
    if (i >= 0) { free(t->line[i]); t->line[i] = _strdup(buf); return; }
    /* new variable: after the last variable line, before the bindings */
    int at = 0;
    char n[128], v[RM_VAL];
    for (int k = 0; k < t->n; k++) if (var_line(t->line[k], n, sizeof n, v, sizeof v)) at = k + 1;
    tf_push(t, "", 0);
    memmove(&t->line[at + 1], &t->line[at], sizeof(char *) * (t->n - 1 - at));
    t->line[at] = _strdup(buf);
}

/* ------------------------------------------------------------ ini files */
static int ini_get(Src src, const char *sec, const char *key, char *out, int len)
{
    char p[MAX_PATH]; path_of(p, sizeof p, src_file(src));
    GetPrivateProfileStringA(sec, key, "\x01", out, len, p);
    if (out[0] == 1) { out[0] = 0; return 0; }
    return 1;
}

int self_get_int(const char *key, int def)
{
    char p[MAX_PATH]; path_of(p, sizeof p, src_file(SRC_SELF));
    return (int)GetPrivateProfileIntA("Launcher", key, def, p);
}

void self_set_int(const char *key, int v)
{
    char p[MAX_PATH], b[32]; path_of(p, sizeof p, src_file(SRC_SELF));
    snprintf(b, sizeof b, "%d", v);
    WritePrivateProfileStringA("Launcher", key, b, p);
}

/* ------------------------------------------------------------ load / save */
static const char *effective(const Setting *s);
static const char *effective2(const Setting *s);
int settings_load(void)
{
    tf_load(&g_ae, "autoexec.cfg");
    tf_load(&g_dc, "default.cfg");
    g_profile[0] = 0; g_profile_rel[0] = 0; tf_free(&g_pf);
    if (tf_find(&g_ae, "c_ProfileName", g_profile, sizeof g_profile) >= 0 && g_profile[0]
        && !strpbrk(g_profile, "\\/:*?\"<>|")) {
        snprintf(g_profile_rel, sizeof g_profile_rel, "profiles\\%s.cfg", g_profile);
        tf_load(&g_pf, g_profile_rel);
    }
    memset(g_cfg_fix, 0, sizeof g_cfg_fix); g_cfg_fix_pending = 0;
    for (int i = 0; i < g_nsettings; i++) {
        Setting *s = &g_settings[i];
        s->file_val[0] = s->file_val2[0] = 0; s->present = 0;
        if (s->src == SRC_NONE) { s->cur[0] = 0; continue; }
        s->sync = 0; s->ae_val[0] = s->ae_val2[0] = 0; s->ae_present = 0;
        if (s->src == SRC_AUTOEXEC) {
            s->ae_present = tf_find(&g_ae, s->key, s->ae_val, RM_VAL) >= 0;
            if (s->key2) tf_find(&g_ae, s->key2, s->ae_val2, RM_VAL);
            if (g_pf.exists && tf_find(&g_pf, s->key, s->file_val, RM_VAL) >= 0) {
                s->present = 1;     /* the profile's value is what applies in play */
                if (s->key2 && tf_find(&g_pf, s->key2, s->file_val2, RM_VAL) < 0) snprintf(s->file_val2, RM_VAL, "%s", s->ae_val2);
            } else {
                s->present = s->ae_present;
                snprintf(s->file_val, RM_VAL, "%s", s->ae_val);
                snprintf(s->file_val2, RM_VAL, "%s", s->ae_val2);
            }
        } else {
            s->present = ini_get(s->src, s->section, s->key, s->file_val, RM_VAL);
            /* until launcher test 29 Ringmaster's player had two values: 0 automatic, 1 always */
            if (!strcmp(s->key, "MusicPlayer") && !strcmp(s->file_val, "1")) strcpy(s->file_val, "0");
        }
        snprintf(s->cur, RM_VAL, "%s", effective(s));
        if (s->type == ST_RES) snprintf(s->cur2, RM_VAL, "%s", effective2(s));
    }
    /* fog, mirrors and chrome were Ringmaster's own switches until 0.9.1; now they are the game's, and an "off" moves over */
    static const char *const moved[][2] = { { "Fog", "c_EnableFog" }, { "Mirrors", "c_DrawPortals" }, { "Chrome", "c_EnableEnvMap" } };
    for (unsigned k = 0; k < sizeof moved / sizeof moved[0]; k++) {
        Setting *from = NULL, *to = NULL;
        for (int i = 0; i < g_nsettings; i++) { Setting *s = &g_settings[i]; if (s->src == SRC_REN && !strcmp(s->key, moved[k][0])) from = s; if (s->src == SRC_AUTOEXEC && !strcmp(s->key, moved[k][1])) to = s; }
        if (from && to && !val_equal(from->cur, "1")) { strcpy(from->cur, "1"); strcpy(to->cur, "0"); }
    }
    char pad[1024], p[MAX_PATH]; path_of(p, sizeof p, src_file(SRC_SELF));
    GetPrivateProfileStringA("Controller", "Layout", "", pad, sizeof pad, p);
    bindings_also(bindings_in_file(&g_pf) ? &g_ae : NULL);
    bindings_load(bindings_in_file(&g_pf) ? &g_pf : &g_ae, &g_dc, pad, controller_on());
    return g_ae.exists;
}

/* Controls > Use a controller, as shown (maybe not saved yet) */
int controller_on(void)
{
    for (int i = 0; i < g_nsettings; i++)
        if (g_settings[i].src == SRC_PROXY && !strcmp(g_settings[i].key, "Enabled")) return val_equal(g_settings[i].cur, "1");
    return 0;
}

/* bindings to bring up to date even though the player changed nothing: the first controller layout,
   one the game lost, or cleared default keys (bindings.c, apply) */
int settings_new_autoexec(void)
{
    TextFile t; memset(&t, 0, sizeof t); tf_load(&t, "autoexec.cfg");
    if (t.exists) { tf_free(&t); return 0; }
    for (int i = 0; i < g_nsettings; i++) {
        const Setting *s = &g_settings[i];
        if (s->src != SRC_AUTOEXEC || s->type == ST_NOTE || (s->flags & F_LATER)) continue;
        tf_set(&t, s->key, setting_default(s));
        if (s->key2) tf_set(&t, s->key2, setting_default2(s));
    }
    t.crlf = 1; int ok = tf_save(&t, "autoexec.cfg"); tf_free(&t);
    return ok;
}
int settings_upkeep(void)
{
    if (!g_ae.exists && !g_dc.exists) return 0;
    return bindings_needs(&g_ae) || (bindings_in_file(&g_pf) && bindings_needs(&g_pf));
}

/* what the game uses now: the file's value; when absent, the game's built-in default (for the
   resolution that is 640 x 480, not the monitor's size that Ringmaster suggests) */
static const char *effective(const Setting *s)
{
    if (s->present) return s->file_val;
    return s->type == ST_RES ? "640" : setting_default(s);
}
static const char *effective2(const Setting *s) { return s->file_val2[0] ? s->file_val2 : "480"; }

static int setting_changed(const Setting *s)
{
    if (s->src == SRC_NONE || s->type == ST_NOTE) return 0;
    if (!val_equal(s->cur, effective(s))) return 1;
    return s->type == ST_RES && !val_equal(s->cur2, effective2(s));
}

/* autoexec.cfg holds a different value from the one shown (the profile's) */
static int ae_out_of_step(const Setting *s)
{
    if (!g_pf.exists || s->src != SRC_AUTOEXEC) return 0;
    const char *a = s->ae_present ? s->ae_val : (s->type == ST_RES ? "640" : setting_default(s));
    if (!val_equal(s->cur, a)) return 1;
    return s->type == ST_RES && !val_equal(s->cur2, s->ae_val2[0] ? s->ae_val2 : "480");
}

int settings_dirty(void)
{
    if (g_cfg_fix_pending || g_bin_fix_pending || bindings_dirty()) return 1;
    for (int i = 0; i < g_nsettings; i++)
        if (setting_changed(&g_settings[i]) || (g_settings[i].sync && ae_out_of_step(&g_settings[i]))) return 1;
    return 0;
}

/* backups: "Ringmaster backups\<date time>\", once per session, last 20 kept */
static char g_backup_dir[MAX_PATH];

/* a new launcher session: the next save gets its own backup folder (used by the tests) */
void settings_new_session(void) { g_backup_dir[0] = 0; }

static int cmp_str(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }

static void prune_backups(const char *root)
{
    char pat[MAX_PATH]; snprintf(pat, sizeof pat, "%s\\*", root);
    WIN32_FIND_DATAA fd; HANDLE h = FindFirstFileA(pat, &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    char *names[512]; int n = 0;
    do {
        if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && fd.cFileName[0] != '.' && n < 512) names[n++] = _strdup(fd.cFileName);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    qsort(names, n, sizeof names[0], cmp_str);
    for (int i = 0; i < n - 20; i++) {
        char dir[MAX_PATH], fp[MAX_PATH];
        snprintf(dir, sizeof dir, "%s\\%s", root, names[i]);
        snprintf(pat, sizeof pat, "%s\\*", dir);
        h = FindFirstFileA(pat, &fd);
        if (h != INVALID_HANDLE_VALUE) {
            do {
                if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) { snprintf(fp, sizeof fp, "%s\\%s", dir, fd.cFileName); DeleteFileA(fp); }
            } while (FindNextFileA(h, &fd));
            FindClose(h);
        }
        RemoveDirectoryA(dir);
    }
    for (int i = 0; i < n; i++) free(names[i]);
}

static int backup_file(const char *name)
{
    char src[MAX_PATH]; path_of(src, sizeof src, name);
    if (GetFileAttributesA(src) == INVALID_FILE_ATTRIBUTES) return 1;   /* nothing to keep */
    if (!g_backup_dir[0]) {
        char root[MAX_PATH]; path_of(root, sizeof root, "Ringmaster backups");
        CreateDirectoryA(root, NULL);
        SYSTEMTIME st; GetLocalTime(&st);
        snprintf(g_backup_dir, sizeof g_backup_dir, "%s\\%04d-%02d-%02d %02d%02d%02d", root,
                 st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
        if (!CreateDirectoryA(g_backup_dir, NULL) && GetLastError() != ERROR_ALREADY_EXISTS) { g_backup_dir[0] = 0; return 0; }
        prune_backups(root);
    }
    char flat[MAX_PATH]; snprintf(flat, sizeof flat, "%s", name);
    for (char *c = flat; *c; c++) if (*c == '\\') *c = ' ';     /* profiles\\x.cfg -> "profiles x.cfg" */
    char dst[MAX_PATH]; snprintf(dst, sizeof dst, "%s\\%s", g_backup_dir, flat);
    if (GetFileAttributesA(dst) != INVALID_FILE_ATTRIBUTES) return 1;   /* already backed up this session */
    return CopyFileA(src, dst, TRUE) != 0;
}

static int bin_apply(char *err, int errlen);
int settings_save(char *err, int errlen)
{
    int need[5] = { 0 }, need_pf = 0;
    for (int i = 0; i < g_nsettings; i++) {
        Setting *s = &g_settings[i];
        if (setting_changed(s)) { need[s->src] = 1; if (s->src == SRC_AUTOEXEC && g_pf.exists) need_pf = 1; }
        if (s->sync && ae_out_of_step(s)) need[SRC_AUTOEXEC] = 1;
    }
    int need_dc = g_cfg_fix_pending;
    if (controller_on()) bindings_pad_on(NULL);      /* just switched on: give it a layout */
    int binds = settings_upkeep(), bk = bindings_dirty() || bindings_pending();
    if (binds && bk) { need[SRC_AUTOEXEC] = 1; if (bindings_in_file(&g_pf)) need_pf = 1; }
    /* back up everything first */
    for (int s = SRC_AUTOEXEC; s <= SRC_PROXY; s++)
        if (need[s] && !backup_file(src_file((Src)s))) { snprintf(err, errlen, "Couldn't back up %s; nothing was changed.", src_file((Src)s)); return 0; }
    if (need_dc && !backup_file("default.cfg")) { snprintf(err, errlen, "Couldn't back up default.cfg; nothing was changed."); return 0; }
    if (need_pf && !backup_file(g_profile_rel)) { snprintf(err, errlen, "Couldn't back up %s; nothing was changed.", g_profile_rel); return 0; }

    int pf_binds = bindings_in_file(&g_pf) > 0;
    if (need[SRC_AUTOEXEC] || binds) {
        for (int i = 0; i < g_nsettings; i++) {
            Setting *s = &g_settings[i];
            if (s->src != SRC_AUTOEXEC || !(setting_changed(s) || (s->sync && ae_out_of_step(s)))) continue;
            tf_set(&g_ae, s->key, s->cur);
            if (s->key2) tf_set(&g_ae, s->key2, s->cur2);
        }
        if (binds) bindings_apply(&g_ae);
        if (!g_ae.exists) g_ae.crlf = 1;
        if (!tf_save(&g_ae, "autoexec.cfg")) { snprintf(err, errlen, "Couldn't write autoexec.cfg (is the game running?)."); return 0; }
    }
    if (need_pf || (binds && pf_binds)) {
        for (int i = 0; i < g_nsettings; i++) {
            Setting *s = &g_settings[i];
            if (s->src != SRC_AUTOEXEC || !setting_changed(s)) continue;
            tf_set(&g_pf, s->key, s->cur);
            if (s->key2) tf_set(&g_pf, s->key2, s->cur2);
        }
        if (binds && pf_binds) bindings_apply(&g_pf);
        if (!tf_save(&g_pf, g_profile_rel)) { snprintf(err, errlen, "Couldn't write %s (is the game running?).", g_profile_rel); return 0; }
    }
    for (int i = 0; i < g_nsettings; i++) {
        Setting *s = &g_settings[i];
        if ((s->src != SRC_REN && s->src != SRC_PROXY) || !setting_changed(s)) continue;
        char p[MAX_PATH]; path_of(p, sizeof p, src_file(s->src));
        if (!WritePrivateProfileStringA(s->section, s->key, s->cur, p)) {
            snprintf(err, errlen, "Couldn't write %s.", src_file(s->src)); return 0;
        }
    }
    if (controller_on() && bk) {
        char lay[1024], p[MAX_PATH]; path_of(p, sizeof p, src_file(SRC_SELF));
        bindings_pad_layout(lay, sizeof lay);
        WritePrivateProfileStringA("Controller", "Layout", lay, p);
    }
    if (g_bin_fix_pending) {
        if (!bin_apply(err, errlen)) return 0;
        g_bin_fix_pending = 0;
    }
    if (need_dc) {
        for (int i = 0; i < g_dc.n && i < 4096; i++)
            if (g_cfg_fix[i]) {
                char buf[512]; snprintf(buf, sizeof buf, "// [Ringmaster: removed] %s", g_dc.line[i]);
                free(g_dc.line[i]); g_dc.line[i] = _strdup(buf);
            }
        if (!tf_save(&g_dc, "default.cfg")) { snprintf(err, errlen, "Couldn't write default.cfg."); return 0; }
    }
    settings_load();
    return 1;
}

/* ------------------------------------------------------------ binary patches (binpatches/) */
/* client_frame_time.md: client.exe's built-in server counts every frame as at least 10 ms, so
   game time (cutscenes, scripts) runs fast above 100 fps; the fix lowers that floor to 1 ms by
   repointing two references from a 0.01 constant to an existing 0.001 one. */
static const struct { const char *file; long off; unsigned char old[4], fix[4]; } k_bin[] = {
    { "CLIENT.EXE", 0x664ba, { 0xc0, 0x78, 0xd3, 0x01 }, { 0xf4, 0x74, 0xd3, 0x01 } },
    { "CLIENT.EXE", 0x664cf, { 0xc0, 0x78, 0xd3, 0x01 }, { 0xf4, 0x74, 0xd3, 0x01 } },
};
#define NBIN ((int)(sizeof k_bin / sizeof k_bin[0]))
/* 0 = original (fix not applied), 1 = applied, 2 = neither (another client.exe), -1 = unreadable */
static int bin_state(void)
{
    char p[MAX_PATH]; path_of(p, sizeof p, k_bin[0].file);
    FILE *f = fopen(p, "rb");
    if (!f) return -1;
    int orig = 0, fixed = 0;
    for (int i = 0; i < NBIN; i++) {
        unsigned char b[4];
        if (fseek(f, k_bin[i].off, SEEK_SET) || fread(b, 1, 4, f) != 4) { fclose(f); return -1; }
        if (!memcmp(b, k_bin[i].old, 4)) orig++;
        else if (!memcmp(b, k_bin[i].fix, 4)) fixed++;
    }
    fclose(f);
    return orig == NBIN ? 0 : fixed == NBIN ? 1 : 2;
}
static int bin_apply(char *err, int errlen)
{
    if (bin_state() != 0) return 1;            /* already applied, or not a file we know: leave it */
    if (!backup_file(k_bin[0].file)) { snprintf(err, errlen, "Couldn't back up %s; it was not changed.", k_bin[0].file); return 0; }
    char p[MAX_PATH]; path_of(p, sizeof p, k_bin[0].file);
    FILE *f = fopen(p, "r+b");
    if (!f) { snprintf(err, errlen, "Couldn't open %s for the frame-time fix (is the game running?).", k_bin[0].file); return 0; }
    int ok = 1;
    for (int i = 0; i < NBIN && ok; i++)
        ok = !fseek(f, k_bin[i].off, SEEK_SET) && fwrite(k_bin[i].fix, 1, 4, f) == 4;
    if (fclose(f) != 0) ok = 0;
    if (!ok || bin_state() != 1) { snprintf(err, errlen, "Couldn't write the frame-time fix into %s; the backup is in Ringmaster backups.", k_bin[0].file); return 0; }
    return 1;
}

/* ------------------------------------------------------------ checks */
static int add_row(CheckRow *rows, int *n, int max, int kind, const char *what, const char *file,
                   const char *cur, const char *want, const char *why, int setting, int line)
{
    if (*n >= max) return 0;
    CheckRow *r = &rows[(*n)++];
    memset(r, 0, sizeof *r);
    r->kind = kind; r->setting = setting; r->cfg_line = line;
    snprintf(r->what, sizeof r->what, "%s", what);
    snprintf(r->file, sizeof r->file, "%s", file);
    snprintf(r->cur, sizeof r->cur, "%s", cur ? cur : "");
    snprintf(r->want, sizeof r->want, "%s", want ? want : "");
    snprintf(r->why, sizeof r->why, "%s", why ? why : "");
    return 1;
}

/* the label a combo or check value shows */
Setting *crosshair_folder(void)
{
    for (int i = 0; i < g_nsettings; i++) if (g_settings[i].src == SRC_PROXY && !strcmp(g_settings[i].key, CROSSHAIR_KEY)) return &g_settings[i];
    return NULL;
}

static void value_label(const Setting *s, const char *v, char *out, int len)
{
    if (s->key && !strcmp(s->key, "c_Crosshair") && val_equal(v, "2") && crosshair_folder()->cur[0]) { snprintf(out, len, "%s", crosshair_folder()->cur); return; }
    if (s->type == ST_RES) { snprintf(out, len, "%s x %s", v, s->cur2); return; }
    if (s->type == ST_MONITOR) { snprintf(out, len, "%s", *v ? v : "the primary monitor"); return; }
    if (s->type == ST_CHECK && s->choices) {
        char on[RM_VAL]; const char *bar = strchr(s->choices, '|');
        snprintf(on, sizeof on, "%.*s", bar ? (int)(bar - s->choices) : (int)strlen(s->choices), s->choices);
        snprintf(out, len, "%s", val_equal(v, on) ? "on" : "off");
        return;
    }
    if (s->type == ST_COMBO && s->choices) {
        const char *c = s->choices;
        while (c && *c) {
            const char *eq = strchr(c, '='), *bar = strchr(c, '|');
            if (!eq || (bar && eq > bar)) break;
            char val[RM_VAL]; snprintf(val, sizeof val, "%.*s", (int)(eq - c), c);
            if (val_equal(val, v)) { snprintf(out, len, "%.*s", bar ? (int)(bar - eq - 1) : (int)strlen(eq + 1), eq + 1); return; }
            c = bar ? bar + 1 : NULL;
        }
    }
    snprintf(out, len, "%s", v);
}

static const struct { const char *key; const char *bad; const char *why; } k_bad_cfg[] = {
    { "c_DisableSound", "1", "left from crash testing: no sound if autoexec.cfg is reset" },
    { "c_DisableMusic", "1", "left from crash testing: no music if autoexec.cfg is reset" },
    { "c_DisableMovies", "1", "left from crash testing: no intro movies if autoexec.cfg is reset" },
    { "c_DisableJoystick", "1", "left from crash testing" },
    { "RenderDebug", NULL, "only the original renderer used it" },
    { "LodOffset", NULL, "only the original renderer used it" },
    { "CanvasParticles", "0", "blood splats and spray need it on" },
    { "DrawPortals", "0", "mirrors are Ringmaster's Mirrors option now" },
    { "c_DrawPortals", "0", "mirrors are Ringmaster's Mirrors option now" },
    { "MaxFPS", "!0", "the engine's frame cap waits in whole milliseconds (5-15 fps under its target) and works against "
      "Ringmaster's precise one (Display > Frame-rate cap); with the line removed the engine's cap is off" },
};

int checks_run(CheckRow *rows, int max)
{
    int n = 0;
    char ren[128], px[128], buf[256];
    static const char *need[] = { "CLIENT.EXE", "psycho.rez", "KPCPatch.rez", "d3d.ren", "dinput.dll", "cshell.dll" };
    for (unsigned i = 0; i < sizeof need / sizeof need[0]; i++) {
        char p[MAX_PATH]; path_of(p, sizeof p, need[i]);
        if (GetFileAttributesA(p) == INVALID_FILE_ATTRIBUTES)
            add_row(rows, &n, max, 2, "Missing game file", need[i], "missing", "present", "The game can't start without it.", -1, -1);
    }
    module_versions(ren, sizeof ren, px, sizeof px);
    add_row(rows, &n, max, strstr(ren, "Ringmaster") ? 3 : 2, "Renderer", "d3d.ren", ren, "Ringmaster",
            strstr(ren, "Ringmaster") ? "" : "The original renderer is installed: copy Ringmaster's d3d.ren into the game folder.", -1, -1);
    add_row(rows, &n, max, strstr(px, "proxy") ? 3 : 2, "Input proxy", "dinput.dll", px, "Ringmaster",
            strstr(px, "proxy") ? "" : "Ringmaster's dinput.dll isn't installed: the game may crash at startup.", -1, -1);
    {
        int bs = bin_state();
        if (bs == 0 && !g_bin_fix_pending) {
            if (add_row(rows, &n, max, 1, "Game time fix not applied", "CLIENT.EXE", "10 ms frame floor", "1 ms",
                        "Above 100 fps the game's clock runs fast (20% at 120 fps): cutscenes hurry, voice lines overlap and "
                        "animations cut short. Fix: two 4-byte changes to CLIENT.EXE (binpatches/client_frame_time.md), "
                        "backed up first.", -1, -1)) rows[n - 1].bin_fix = 1;
        } else if (bs == 2)
            add_row(rows, &n, max, 3, "Game time fix", "CLIENT.EXE", "unknown version", "US 1.13",
                    "CLIENT.EXE isn't the US 1.13 file the fix was made for, so it's left alone.", -1, -1);
    }
    if (!g_ae.exists)
        add_row(rows, &n, max, 3, "autoexec.cfg not found", "autoexec.cfg", "", "",
                "The game creates it on its first exit; Save creates it now with the values shown.", -1, -1);

    for (int i = 0; i < g_nsettings; i++) {
        Setting *s = &g_settings[i];
        if (!(s->flags & (F_REQUIRED | F_STALE)) || !setting_differs(s)) continue;
        char cl[RM_VAL], wl[RM_VAL];
        value_label(s, s->cur, cl, sizeof cl); value_label(s, setting_default(s), wl, sizeof wl);
        add_row(rows, &n, max, 1, s->label, src_file(s->src), cl, wl, s->help, i, -1);
    }
    if (g_pf.exists)
        for (int i = 0; i < g_nsettings; i++) {
            Setting *s = &g_settings[i];
            if (s->src != SRC_AUTOEXEC || s->sync || setting_changed(s) || !ae_out_of_step(s)) continue;
            char what[160], cl[RM_VAL], wl[RM_VAL], why[256];
            snprintf(what, sizeof what, "%s: autoexec.cfg differs from profile %s", s->label, g_profile);
            if (s->type == ST_RES) snprintf(cl, sizeof cl, "%s x %s", s->ae_present ? s->ae_val : "640", s->ae_val2[0] ? s->ae_val2 : "480");
            else value_label(s, s->ae_present ? s->ae_val : setting_default(s), cl, sizeof cl);
            value_label(s, s->cur, wl, sizeof wl);
            snprintf(why, sizeof why, "The game starts with autoexec.cfg's value, then switches to the profile's when %s is picked "
                     "(a resolution switch crashed the game on 18 Dec). Fix: copy the profile's value into autoexec.cfg.", g_profile);
            if (add_row(rows, &n, max, 1, what, "autoexec.cfg", cl, wl, why, i, -1)) rows[n - 1].sync_fix = 1;
        }
    for (int i = 0; i < g_dc.n && i < 4096; i++) {
        char nm[128], v[RM_VAL];
        if (g_cfg_fix[i] || !var_line(g_dc.line[i], nm, sizeof nm, v, sizeof v)) continue;
        for (unsigned k = 0; k < sizeof k_bad_cfg / sizeof k_bad_cfg[0]; k++)
            if (_stricmp(nm, k_bad_cfg[k].key) == 0 &&
                (!k_bad_cfg[k].bad || (k_bad_cfg[k].bad[0] == '!' ? !val_equal(v, k_bad_cfg[k].bad + 1) : val_equal(v, k_bad_cfg[k].bad)))) {
                snprintf(buf, sizeof buf, "default.cfg line %d: %s", i + 1, nm);
                add_row(rows, &n, max, 1, buf, "default.cfg", v, "line removed", k_bad_cfg[k].why, -1, i);
            }
    }
    for (int i = 0; i < g_nsettings; i++) {
        Setting *s = &g_settings[i];
        if (s->tab == TAB_HIDDEN || (s->flags & (F_REQUIRED | F_STALE | F_LATER)) || !setting_differs(s)) continue;
        char cl[RM_VAL], wl[RM_VAL];
        value_label(s, s->cur, cl, sizeof cl);
        if (s->type == ST_RES) snprintf(wl, sizeof wl, "%s x %s", setting_default(s), setting_default2(s));
        else value_label(s, setting_default(s), wl, sizeof wl);
        add_row(rows, &n, max, 0, s->label, src_file(s->src), cl, wl, NULL, i, -1);
    }
    return n;
}

void checks_fix(const CheckRow *r)
{
    if (r->setting >= 0 && r->sync_fix) g_settings[r->setting].sync = 1;
    else if (r->setting >= 0) setting_reset(&g_settings[r->setting]);
    if (r->cfg_line >= 0 && r->cfg_line < 4096) { g_cfg_fix[r->cfg_line] = 1; g_cfg_fix_pending = 1; }
    if (r->bin_fix) g_bin_fix_pending = 1;
}

/* ------------------------------------------------------------ launching */
int missing_game_file(char *name, int len)
{
    static const char *need[] = { "CLIENT.EXE", "psycho.rez", "KPCPatch.rez" };
    for (unsigned i = 0; i < sizeof need / sizeof need[0]; i++) {
        char p[MAX_PATH]; path_of(p, sizeof p, need[i]);
        if (GetFileAttributesA(p) == INVALID_FILE_ATTRIBUTES) { snprintf(name, len, "%s", need[i]); return 1; }
    }
    return 0;
}

/* the original launcher's command line (docs/launcher-plan.md, step 1) */
int build_command_line(char *out, int len)
{
    int n = snprintf(out, len,
        "\"%s\\CLIENT.EXE\" -windowtitle \"The Nightmare Child\" -exedir \"%s\" -rez \"%s\\psycho.rez\" -rez \"%s\" -rez \"%s\\KPCPatch.rez\"",
        g_game, g_game, g_game, g_game, g_game);
    return n > 0 && n < len;
}

/* the version strings built into our modules */
static void find_string(const char *file, const char *prefix, char *out, int len, const char *none)
{
    snprintf(out, len, "%s", none);
    char p[MAX_PATH]; path_of(p, sizeof p, file);
    FILE *f = fopen(p, "rb");
    if (!f) { snprintf(out, len, "missing"); return; }
    fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
    if (sz <= 0 || sz > 64 * 1024 * 1024) { fclose(f); return; }
    char *b = malloc(sz + 1); sz = (long)fread(b, 1, sz, f); b[sz] = 0; fclose(f);
    size_t pl = strlen(prefix);
    for (long i = 0; i + (long)pl < sz; i++)
        if (memcmp(b + i, prefix, pl) == 0) {
            long e = i; while (e < sz && b[e] >= 32 && b[e] < 127 && b[e] != '%' && e - i < len - 1) e++;
            /* "kpc_dinput proxy v13 loaded into..." -> "kpc_dinput proxy v13" */
            if (prefix[pl - 1] == 'v') { e = i + (long)pl; while (e < sz && b[e] >= '0' && b[e] <= '9') e++; }
            snprintf(out, len, "%.*s", (int)(e - i), b + i);
            break;
        }
    free(b);
}

void module_versions(char *ren, int rlen, char *proxy, int plen)
{
    find_string("d3d.ren", "Ringmaster renderer", ren, rlen, "original (not Ringmaster)");
    find_string("dinput.dll", "kpc_dinput proxy v", proxy, plen, "not Ringmaster's");
}
