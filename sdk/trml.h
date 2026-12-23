// The interface between the loader and a mod. Plain C, so a mod can be built with any compiler. C++ mods normally
// include trml.hpp instead, which wraps this.
//
// A mod is a 64-bit DLL in the game's <game>\mods folder with two exports:
//     const TrmlModInfo* trml_mod_info(void);
//     int trml_mod_init(const TrmlHost* host, TrmlMod* self);      // 1 = ready, 0 = the mod cannot run
//
// A mod describes its page of the menu as a list of rows; the loader draws it, reads the keys, the mouse and the pad,
// holds the game still meanwhile, and keeps the values in mods\<id>.ini.
//
// A mod may also have views: pictures of its own over the game. A HUD is a small one while playing; a screen fills the
// window, and while it is open the game stands still and the keys, the mouse and the pad are the screen's. The loader has
// the windows, their thread and the input; the mod fills in the pixels.
//
// Threads: trml_mod_init and every callback run on the game's own thread, between two ticks, but for a view's callbacks,
// which run on the loader's drawing thread (the mod guards what both use). Rows and views can only be added during
// trml_mod_init. The host's other functions may be called from any thread.
//
// Compatibility: structs only ever grow at the end and start with their size; a loader runs every mod built for its own
// TRML_API or an older one. A mod must not call a host function past host->size (none are, for the API it was built for).
//
// All text is UTF-8. The loader copies every string it is given.
//
// Languages: a mod gives all its texts in English, and the loader shows them in the language the game is set to, also when
// that changes while playing. What they are in another language is in a text file, a line for each: English = Italiano (UTF-8;
// a line with ; is a comment). The files are in the DLL as resources of the type LANG, named by their language, so the .rc
// has a line for each:  it LANG "../lang/it.txt"  The game has en de fr it es cs fi el hu nl pl pt ru uk sk sv tr da ja zh.
// A text that is not found stays as it is. What a view draws itself it asks for with host->text.
#pragma once
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define TRML_API 4u   // 2: views, value_text; 3: hook; 4: text, all languages

typedef struct TrmlMod TrmlMod;   // the mod itself, as the loader knows it

enum { TRML_GAME_TR1 = 1, TRML_GAME_TR2 = 2, TRML_GAME_TR3 = 4 };

enum {                    // TrmlRow.kind, and what its value means
    TRML_TOGGLE = 0,      // 0 off, 1 on
    TRML_CHOICE = 1,      // index into options
    TRML_SLIDER = 2,      // lo..hi in steps of step
    TRML_KEY = 3,         // a Windows virtual-key code, 0 = none; on_press when it is pressed while playing
    TRML_BUTTON = 4,      // on_press when it is chosen
    TRML_INFO = 5,        // text on the right (unit, then set_text)
    TRML_HEADING = 6      // a heading above the rows after it
};

enum { TRML_SESSION = 1 };                                   // TrmlRow.flags: never saved, starts at its default
// A page's colour. GOLD is the game's own: gold in Tomb Raider I, green in II, orange on blue in III (trml_theme).
enum { TRML_GOLD = 0, TRML_MOSS = 1, TRML_CRIMSON = 2 };
enum { TRML_TICK_PRE = 0, TRML_TICK_POST = 1 };              // before / after the game moves Lara (30 ticks a second)

enum { TRML_HUD = 0, TRML_SCREEN = 1 };                      // TrmlView.kind

typedef void (*TrmlChangeFn)(void* user, const char* id, double value);
typedef void (*TrmlPressFn)(void* user, const char* id);
typedef void (*TrmlTickFn)(void* user, int phase);

typedef struct TrmlModInfo {
    uint32_t size;          // sizeof(TrmlModInfo)
    uint32_t api;           // TRML_API
    const char* id;         // a-z 0-9 _ ; names the settings file
    const char* name;
    const char* version;
    const char* author;
    uint32_t games;         // TRML_GAME_* bits
} TrmlModInfo;

typedef struct TrmlRow {
    uint32_t size;          // sizeof(TrmlRow)
    int32_t kind;           // TRML_TOGGLE...
    uint32_t flags;
    int32_t decimals;       // slider: digits after the point
    const char* id;         // a-z 0-9 _ ; unique in the mod; the key in the settings file (not needed by a heading)
    const char* label;
    const char* desc;       // one or two sentences, shown while the row is selected (may be null)
    const char* unit;       // slider: after the number; button: the text on it; info: its text
    double value;           // the default
    double lo, hi, step;    // slider
    const char* const* options;   // choice
    int32_t option_count;
    TrmlChangeFn on_change; // the player changed it (not called for the value read at the start, nor for set)
    TrmlPressFn on_press;
    void* user;
} TrmlRow;

typedef struct TrmlRect { int32_t x, y, w, h; } TrmlRect;

typedef struct TrmlInput {  // what an open screen gets
    uint32_t size;
    float dt;               // seconds since the last frame, 0.1 at most
    const uint8_t* keys;    // [256] by virtual-key code: bit 0 = held, bit 1 = pressed since the last frame
    int32_t mouse_dx, mouse_dy, wheel;               // pixels moved; notches (+ = away from the player)
    int32_t left_held, left_pressed, right_pressed;  // the mouse's buttons
    float stick_x, stick_y, look_x, look_y;          // the pad's left and right stick, -1..1, + = right / up
    float trigger_l, trigger_r;                      // 0..1
    uint32_t pad_held, pad_pressed;                  // XINPUT_GAMEPAD_* bits
} TrmlInput;

typedef struct TrmlFrame {
    uint32_t size;
    int32_t w, h;           // the picture
    uint32_t* pixels;       // w * h, top row first, BGRA with premultiplied alpha; still as the mod left them
    int32_t fresh;          // 1 = new or of another size, all transparent: it has to be drawn
    uint64_t now_ms;        // GetTickCount64
    const TrmlInput* input; // a screen's; null for a HUD
} TrmlFrame;

typedef struct TrmlView {
    uint32_t size;          // sizeof(TrmlView)
    int32_t kind;           // TRML_HUD, TRML_SCREEN
    const char* id;         // a-z 0-9 _ ; unique among the mod's views
    const char* key;        // screen: the id of a TRML_KEY row, added before, that opens and closes it (may be null).
                            // Esc and the pad's B close it too, and so does opening the menu.
    // May it be shown now? A HUD also says where, in pixels of the game's window; it is only asked while a level is being
    // played with nothing over it. A screen fills the window (rect is null); it closes when the answer turns to 0.
    int (*place)(void* user, int32_t window_w, int32_t window_h, TrmlRect* rect);
    int (*draw)(void* user, const TrmlFrame*);   // about 60 times a second while shown; 1 = pixels has changed
    void (*shown)(void* user, int open);         // screen: just opened (before its first frame) / closed; may be null
    void* user;
} TrmlView;

typedef struct TrmlHost {
    uint32_t size;
    uint32_t api;
    void (*log)(TrmlMod*, const char* text);                                       // a line in loader.log
    int (*page)(TrmlMod*, const char* title, const char* desc, int32_t accent);   // names the mod's page (optional)
    int (*row)(TrmlMod*, const TrmlRow*);          // adds a row; 0 = refused, loader.log says why
    double (*get)(TrmlMod*, const char* id);       // the value now (from the first call on: the saved one); 0 = no such row
    int (*set)(TrmlMod*, const char* id, double value);
    int (*set_text)(TrmlMod*, const char* id, const char* text);                  // info rows
    int (*set_enabled)(TrmlMod*, const char* id, int enabled);                    // 0 = greyed, cannot be changed
    int (*on_tick)(TrmlMod*, TrmlTickFn fn, void* user);                          // one per mod, during init
    int (*in_level)(void);                         // a level is being played (also while the menu holds it)
    uint32_t (*game)(void);                        // TRML_GAME_TR1...
    uint8_t* (*game_base)(void);                   // where the game's own DLL is loaded
    const char* (*language)(void);                 // the language now: "en", "it"...
    // since TRML_API 2
    int (*view)(TrmlMod*, const TrmlView*);        // adds a view; 0 = refused, loader.log says why
    int (*show)(TrmlMod*, const char* id, int on); // opens (closing the menu or another screen) or closes a screen
    int (*value_text)(TrmlMod*, const char* id, char* out, int size);   // a row's value as the menu shows it: "F11", "50%"
    // since TRML_API 3
    // fn runs instead of the game's function at game_base() + rva; *original behaves as that one did. Only during
    // trml_mod_init. The function's first size bytes (5 to 16, whole instructions that do not depend on where they are)
    // must equal expect: 0 = they do not (another mod was there first), and nothing was changed. The hook stays until the
    // game ends, also when the mod is off or has failed: fn then has to call *original.
    int (*hook)(TrmlMod*, uint32_t rva, const uint8_t* expect, int32_t size, const void* fn, void** original);
    // since TRML_API 4
    // An English text of the mod in the language now, for what a view draws; any thread. It is valid as long as `english` is.
    const char* (*text)(TrmlMod*, const char* english);
} TrmlHost;

// The colours of the menu in each game, taken from its own title screen and lettering; for what a mod draws itself. 0xRRGGBB.
typedef struct TrmlTheme {
    uint32_t base, hi, dim;                  // lines and headings; what is selected; the darker end of a line
    uint32_t title, ink, bright;             // the title; text; text that is selected
    uint32_t muted, faint;                   // less important text; what cannot be used
    uint32_t top, bottom;                    // a panel, from its top to its bottom
} TrmlTheme;
static inline const TrmlTheme* trml_theme(uint32_t game) {
    static const TrmlTheme themes[3] = {
        {0xC9A35E, 0xECD29A, 0x7D6740, 0xEFE6D6, 0xEFE6D6, 0xFFF6E2, 0xA39886, 0x6F675B, 0x16130F, 0x0A0907},
        {0x5CBB5C, 0xAFE8AF, 0x35703A, 0xDDF2D6, 0xE0ECDC, 0xF2FFEE, 0x93AB90, 0x64785F, 0x122A16, 0x060F08},
        {0xE59032, 0xFFC27A, 0x8C5A2A, 0xFFD29C, 0xE4EDF5, 0xFFF4E4, 0x9DB2C8, 0x70869D, 0x1D3F63, 0x0A1628}};
    return &themes[game == TRML_GAME_TR3 ? 2 : game == TRML_GAME_TR2 ? 1 : 0];
}

typedef const TrmlModInfo* (*TrmlModInfoFn)(void);
typedef int (*TrmlModInitFn)(const TrmlHost*, TrmlMod*);

#ifdef __cplusplus
}
#endif
