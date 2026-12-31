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

#define TRML_API 8u   // 2: views, value_text; 3: hook; 4: text, all languages; 5: set_desc; 6: the page's desc in set_desc, a page in the page;
                      // 7: classic, write, box; 8: builds, build, hook_kept, a hook where the game first reads through rip

typedef struct TrmlMod TrmlMod;   // the mod itself, as the loader knows it

enum { TRML_GAME_TR1 = 1, TRML_GAME_TR2 = 2, TRML_GAME_TR3 = 4 };
// Since TRML_API 8: where the game is from. Steam's and GOG's are built from the same source, but they are not the same files: what is at
// an address in the DLL of one is at another address in the other's. What the structures look like is the same in both. A mod that goes
// by addresses has them for each build it is made for, and asks TrmlHost.build which one runs.
enum { TRML_BUILD_STEAM = 1, TRML_BUILD_GOG = 2 };
// Since TRML_API 8, for TrmlHost.hook_kept: what the hooked function gives back. Nothing; a whole number or a pointer; a float or a double.
enum { TRML_RESULT_NONE = 0, TRML_RESULT_INT = 1, TRML_RESULT_FLOAT = 2 };

enum {                    // TrmlRow.kind, and what its value means
    TRML_TOGGLE = 0,      // 0 off, 1 on
    TRML_CHOICE = 1,      // index into options
    TRML_SLIDER = 2,      // lo..hi in steps of step
    TRML_KEY = 3,         // a Windows virtual-key code, 0 = none, plus the TRML_CTRL... held with it; on_press when it is
                          // pressed while playing. The player can also give it a button of the controller: on_press is
                          // the same, and the value stays that of the keyboard
    TRML_BUTTON = 4,      // on_press when it is chosen
    TRML_INFO = 5,        // text on the right (unit, then set_text)
    TRML_HEADING = 6,     // a heading above the rows after it
    TRML_PAGE = 7         // since TRML_API 6: opens a page of its own, with the rows after it that have TRML_ON_PAGE; Esc goes back.
                          // unit: that page's title (none: the label). Its desc is also the text under that title, four lines at most
};

enum { TRML_CTRL = 0x100, TRML_SHIFT = 0x200, TRML_ALT = 0x400 };   // in a key's value
enum { TRML_SESSION = 1,                                     // TrmlRow.flags: never saved, starts at its default
       TRML_ON_PAGE = 2 };                                   // on the page of the last TRML_PAGE before it, not on the mod's own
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
    uint32_t builds;        // since TRML_API 8: TRML_BUILD_* bits, those it is made for; on another one the loader does not start it.
                            // A mod of an older api is for Steam's only
} TrmlModInfo;

typedef struct TrmlRow {
    uint32_t size;          // sizeof(TrmlRow)
    int32_t kind;           // TRML_TOGGLE...
    uint32_t flags;
    int32_t decimals;       // slider: digits after the point
    const char* id;         // a-z 0-9 _ ; unique in the mod; the key in the settings file (not needed by a heading)
    const char* label;
    const char* desc;       // one or two sentences, shown while the row is selected (may be null)
    const char* unit;       // slider: after the number; button: the text on it; info: its text; page: its title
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

// Since TRML_API 7: a text and a box as the games had them with their old graphics (TrmlHost.classic, write, box).
enum { TRML_LEFT = 0, TRML_CENTRE = 1, TRML_RIGHT = 2 };     // TrmlText.align: x is the text's left edge, middle or right edge
enum { TRML_PANEL = 0, TRML_TITLE = 1, TRML_SELECTED = 2 };  // the boxes of the game's menus: around a list, around its title, around what is selected
#define TRML_OWN 0x1000000u                                  // a colour for letters: TRML_OWN + n, their own colours, n parts of 100 as light

typedef struct TrmlText {
    uint32_t size;          // sizeof(TrmlText)
    const char* text;       // UTF-8, one line, in the language it is to be read in
    int32_t x, y;           // y: the middle of its digits
    int32_t digit;          // how tall a digit is, in pixels: about 7/10 of the size of a typeface
    int32_t align;          // TRML_LEFT...
    uint32_t colour;        // 0xRRGGBB, or TRML_OWN + n
    int32_t edge;           // so many pixels of shade around it, to be read on anything; 0 on a box
} TrmlText;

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
    // since TRML_API 8 the very first instruction may read through rip, if it is a mov or a lea of a 64-bit register
    // (7 bytes: 48 or 4C, 8B or 8D, the register, the distance): *original reads the same place.
    int (*hook)(TrmlMod*, uint32_t rva, const uint8_t* expect, int32_t size, const void* fn, void** original);
    // since TRML_API 4
    // An English text of the mod in the language now, for what a view draws; any thread. It is valid as long as `english` is.
    const char* (*text)(TrmlMod*, const char* english);
    // since TRML_API 5
    // Another text for the row's desc, also while the menu shows it. It is translated like the first one; what is put together
    // from pieces the mod asks for with text() and gives again when the language changes. "\n" begins a new line.
    // Since TRML_API 6 the id "" is the page itself: its text under the title, four lines at most. The list of the mods shows
    // only what comes before the first "\n". (A row without a desc leaves that place to the list, when the list is long.)
    int (*set_desc)(TrmlMod*, const char* id, const char* desc);
    // since TRML_API 7
    // Is the game being played with its old graphics? The player can change them at any time, so a view asks each time it is drawn, and draws
    // itself again when the answer is another one. The menu then looks as the games did: their own letters and boxes. A mod's page follows
    // without doing anything; what the mod draws itself can do the same with the next two, that work with either graphics. Any thread.
    int (*classic)(void);
    // Writes on a view's picture in the game's own letters. Returns how wide the text is, in pixels; frame null: it only says that. 0: it cannot
    // be written (classic is 0 then too: the game's files are not as expected).
    int (*write)(const TrmlFrame* frame, const TrmlText* text);
    // Draws a box as in the game's menus. alpha: 0..255, how little of what is behind it can be seen; the games have 128.
    int (*box)(const TrmlFrame* frame, const TrmlRect* rect, int32_t kind, int32_t alpha);
    // since TRML_API 8
    uint32_t (*build)(void);                       // TRML_BUILD_STEAM...: the game that runs; always one of the mod's TrmlModInfo.builds
    // As hook, for an fn that is an ordinary function (C or C++): it is called, not jumped to, with the function's arguments (up to twelve),
    // and when it returns every register that a function is free to change (rcx, rdx, r8 to r11, xmm0 to xmm5, rax) is again as the game's
    // caller left it, but for the one with the result (TRML_RESULT_...). The game is built knowing what each of its functions leaves
    // alone: where one does not touch a register, its caller may keep something in it across the call, and an fn that is only
    // jumped to would lose it. hook stays for an fn written in assembly, which looks after that itself.
    int (*hook_kept)(TrmlMod*, uint32_t rva, const uint8_t* expect, int32_t size, const void* fn, void** original, int32_t result);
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
// The same for the menu as it is with the old graphics. title, ink, bright, muted and faint are for TrmlText.colour; the others are 0xRRGGBB.
static inline const TrmlTheme* trml_classic_theme(uint32_t game) {
    static const TrmlTheme themes[3] = {
        {0xDCDCF0, 0xFFFFFF, 0x606070, TRML_OWN + 115, TRML_OWN + 100, TRML_OWN + 120, TRML_OWN + 76, TRML_OWN + 48, 0x000040, 0x000000},
        {0xFFD060, 0xFFE8A0, 0x806830, TRML_OWN + 120, TRML_OWN + 115, TRML_OWN + 130, TRML_OWN + 96, TRML_OWN + 58, 0x006000, 0x002000},
        {0xF0A040, 0xFFCC88, 0x8C5A2A, TRML_OWN + 106, TRML_OWN + 90, TRML_OWN + 106, TRML_OWN + 70, TRML_OWN + 46, 0x1C4C80, 0x081428}};
    return &themes[game == TRML_GAME_TR3 ? 2 : game == TRML_GAME_TR2 ? 1 : 0];
}

typedef const TrmlModInfo* (*TrmlModInfoFn)(void);
typedef int (*TrmlModInitFn)(const TrmlHost*, TrmlMod*);

#ifdef __cplusplus
}
#endif
