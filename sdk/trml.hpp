// The mod side of trml.h for C++20. One source file of the mod includes it:
//
//     #include "trml.hpp"
//     TRML_MOD("hello", "Hello", "1.0", "me", TRML_GAME_TR1, TRML_BUILD_STEAM | TRML_BUILD_GOG)
//     static trml::Value on;
//     bool mod_init(trml::Mod& mod) {
//         mod.page("Hello", "Says hello");
//         on = mod.toggle("on", "Say hello", true, {.changed = [](double v) { trml::log("now %g", v); }});
//         return true;
//     }
#pragma once
#include <cstdarg>
#include <cstdio>
#include <deque>
#include <initializer_list>
#include <string>
#include <type_traits>
#include <vector>

#include "trml.h"

namespace trml {

struct Screen {
    const char* key = nullptr;                  // the id of the key row, added before, that opens and closes it
    bool (*ready)() = nullptr;                  // may it be open now? (none: always)
    bool (*draw)(const TrmlFrame&) = nullptr;   // true = the pixels have changed
    void (*shown)(bool open) = nullptr;
};
struct Hud {
    bool (*place)(int window_w, int window_h, TrmlRect& rect) = nullptr;   // false = not now
    bool (*draw)(const TrmlFrame&) = nullptr;
};

namespace detail {
inline const TrmlHost* host = nullptr;
inline TrmlMod* self = nullptr;
struct Handler {
    void (*changed)(double) = nullptr;
    void (*pressed)() = nullptr;
};
inline std::deque<Handler> handlers;   // (a deque: the loader keeps pointers to them)
inline void (*tick)(int) = nullptr;
inline std::deque<Screen> screens;
inline std::deque<Hud> huds;
// What a function gives back, for TrmlHost.hook_kept.
template <class F> struct Result;
template <class R, class... A> struct Result<R(A...)> {
    static constexpr int32_t kind = std::is_void_v<R> ? TRML_RESULT_NONE : std::is_floating_point_v<R> ? TRML_RESULT_FLOAT : TRML_RESULT_INT;
};
}  // namespace detail

inline void log(const char* fmt, ...) {
    char b[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(b, sizeof b, fmt, ap);
    va_end(ap);
    detail::host->log(detail::self, b);
}

inline void show(const char* screen, bool on = true) { detail::host->show(detail::self, screen, on); }
inline bool in_level() { return detail::host->in_level() != 0; }
inline uint32_t game() { return detail::host->game(); }          // the one that runs: TRML_GAME_TR1...
inline bool classic() { return detail::host->classic() != 0; }    // with its old graphics (see trml.h); it can change at any time
inline const TrmlTheme& theme() { return *trml_theme(game()); }     // the menu's colours in it, and those it has with the old graphics
inline const TrmlTheme& classic_theme() { return *trml_classic_theme(game()); }
inline uint8_t* game_base() { return detail::host->game_base(); }
inline uint32_t build() { return detail::host->build(); }        // Steam's or GOG's: TRML_BUILD_STEAM... Their addresses are not the same

// The language now ("en", "it"...), and an English text of the mod in it, from its lang\*.txt (see trml.h). Only for what a
// view draws, and for texts put together from pieces: the texts of the rows are given in English, the loader does the rest.
inline const char* language() { return detail::host->language(); }
inline const char* tr(const char* english) { return detail::host->text(detail::self, english); }

// In the game's own letters, on what a view draws (TrmlHost.write, .box). Both return how wide the text is, 0 = it cannot be written.
struct Style {
    int digit;                          // how tall a digit is, in pixels
    uint32_t colour = TRML_OWN + 100;   // one of classic_theme()
    int align = TRML_LEFT;
    int edge = 0;                       // of shade around it
};
inline int write(const TrmlFrame& f, const char* text, int x, int y, const Style& s) {   // y: the middle of its digits
    const TrmlText t = {sizeof(TrmlText), text, x, y, s.digit, s.align, s.colour, s.edge};
    return detail::host->write(&f, &t);
}
inline int written_width(const char* text, int digit) {
    const TrmlText t = {sizeof(TrmlText), text, 0, 0, digit, TRML_LEFT, TRML_OWN + 100, 0};
    return detail::host->write(nullptr, &t);
}
inline void box(const TrmlFrame& f, const TrmlRect& r, int kind = TRML_PANEL, int alpha = 200) { detail::host->box(&f, &r, kind, alpha); }

// Another text for the page, under its title (the first one is Mod::page's): put together from pieces, as said in trml.h.
inline void page_desc(const char* t) { detail::host->set_desc(detail::self, "", t); }

// A row's value; reads what the player has set.
class Value {
public:
    Value() = default;
    explicit Value(std::string id) : id_(std::move(id)) {}
    double get() const { return id_.empty() ? 0.0 : detail::host->get(detail::self, id_.c_str()); }
    int index() const { return static_cast<int>(get()); }
    explicit operator bool() const { return get() != 0.0; }
    void set(double v) const { detail::host->set(detail::self, id_.c_str(), v); }
    void text(const char* t) const { detail::host->set_text(detail::self, id_.c_str(), t); }
    void desc(const char* t) const { detail::host->set_desc(detail::self, id_.c_str(), t); }
    std::string shown() const {         // as the menu shows it: "F11", "50%"
        char b[128] = "";
        if (!id_.empty()) detail::host->value_text(detail::self, id_.c_str(), b, sizeof b);
        return b;
    }
    void enable(bool on) const { detail::host->set_enabled(detail::self, id_.c_str(), on); }

private:
    std::string id_;
};

struct Opt {
    const char* desc = nullptr;
    bool session = false;               // never saved: back to its default at every start
    void (*changed)(double) = nullptr;
    void (*pressed)() = nullptr;        // key, button
};

struct Range {
    double lo, hi, step;
    int decimals = 0;
    const char* unit = "";
};

class Mod {
public:
    void page(const char* title, const char* desc, int accent = TRML_GOLD) {
        detail::host->page(detail::self, title, desc, accent);
    }
    void heading(const char* label) {
        TrmlRow r = base(TRML_HEADING, nullptr, label, 0, {});
        detail::host->row(detail::self, &r);
    }
    Value toggle(const char* id, const char* label, bool def, const Opt& o = {}) {
        return add(base(TRML_TOGGLE, id, label, def ? 1 : 0, o));
    }
    Value choice(const char* id, const char* label, std::initializer_list<const char*> options, int def, const Opt& o = {}) {
        TrmlRow r = base(TRML_CHOICE, id, label, def, o);
        r.options = options.begin();
        r.option_count = static_cast<int32_t>(options.size());
        return add(r);
    }
    Value slider(const char* id, const char* label, const Range& range, double def, const Opt& o = {}) {
        TrmlRow r = base(TRML_SLIDER, id, label, def, o);
        r.lo = range.lo;
        r.hi = range.hi;
        r.step = range.step;
        r.decimals = range.decimals;
        r.unit = range.unit;
        return add(r);
    }
    Value key(const char* id, const char* label, int def_vk, const Opt& o = {}) {
        return add(base(TRML_KEY, id, label, def_vk, o));
    }
    Value button(const char* id, const char* label, const char* text, const Opt& o = {}) {
        TrmlRow r = base(TRML_BUTTON, id, label, 0, o);
        r.unit = text;
        return add(r);
    }
    Value info(const char* id, const char* label, const char* text, const Opt& o = {}) {
        TrmlRow r = base(TRML_INFO, id, label, 0, o);
        r.unit = text;
        return add(r);
    }
    // A row that opens a page of its own, with the rows that `rows` adds; Esc goes back. o.desc is also the text under its title.
    template <class F> Value subpage(const char* id, const char* label, const char* title, const Opt& o, F&& rows) {
        TrmlRow r = base(TRML_PAGE, id, label, 0, o);
        r.unit = title;
        const Value v = add(r);
        on_page_ = TRML_ON_PAGE;
        rows();
        on_page_ = 0;
        return v;
    }
    // Views: their functions run on the loader's drawing thread, not on the game's (see trml.h).
    void screen(const char* id, const Screen& s) {
        detail::screens.push_back(s);
        TrmlView v = {};
        v.size = sizeof v;
        v.kind = TRML_SCREEN;
        v.id = id;
        v.key = s.key;
        v.user = &detail::screens.back();
        if (s.ready) v.place = [](void* u, int32_t, int32_t, TrmlRect*) { return static_cast<Screen*>(u)->ready() ? 1 : 0; };
        if (s.draw) v.draw = [](void* u, const TrmlFrame* f) { return static_cast<Screen*>(u)->draw(*f) ? 1 : 0; };
        if (s.shown) v.shown = [](void* u, int open) { static_cast<Screen*>(u)->shown(open != 0); };
        detail::host->view(detail::self, &v);
    }
    void hud(const char* id, const Hud& h) {
        detail::huds.push_back(h);
        TrmlView v = {};
        v.size = sizeof v;
        v.kind = TRML_HUD;
        v.id = id;
        v.user = &detail::huds.back();
        if (h.place) v.place = [](void* u, int32_t w, int32_t ht, TrmlRect* r) { return static_cast<Hud*>(u)->place(w, ht, *r) ? 1 : 0; };
        if (h.draw) v.draw = [](void* u, const TrmlFrame* f) { return static_cast<Hud*>(u)->draw(*f) ? 1 : 0; };
        detail::host->view(detail::self, &v);
    }
    // fn instead of the function of the game at rva, whose first bytes must be expect (see TrmlHost.hook_kept: the game's caller
    // finds its registers as it left them, whatever fn does).
    template <class F> bool hook(uint32_t rva, std::initializer_list<uint8_t> expect, F* fn, F** original) {
        return detail::host->hook_kept(detail::self, rva, expect.begin(), static_cast<int32_t>(expect.size()),
                                       reinterpret_cast<const void*>(fn), reinterpret_cast<void**>(original), detail::Result<F>::kind) != 0;
    }
    // The same for an fn written in assembly, which is jumped to as the game's function was called (see TrmlHost.hook).
    template <class F> bool hook_bare(uint32_t rva, std::initializer_list<uint8_t> expect, F* fn, F** original) {
        return detail::host->hook(detail::self, rva, expect.begin(), static_cast<int32_t>(expect.size()),
                                  reinterpret_cast<const void*>(fn), reinterpret_cast<void**>(original)) != 0;
    }
    void on_tick(void (*fn)(int phase)) {
        detail::tick = fn;
        detail::host->on_tick(detail::self, [](void*, int phase) { detail::tick(phase); }, nullptr);
    }

private:
    uint32_t on_page_ = 0;              // inside subpage
    TrmlRow base(int kind, const char* id, const char* label, double def, const Opt& o) const {
        TrmlRow r = {};
        r.size = sizeof r;
        r.kind = kind;
        r.flags = (o.session ? TRML_SESSION : 0) | on_page_;
        r.id = id;
        r.label = label;
        r.desc = o.desc;
        r.value = def;
        if (o.changed || o.pressed) {
            detail::handlers.push_back({o.changed, o.pressed});
            r.user = &detail::handlers.back();
            if (o.changed) r.on_change = [](void* u, const char*, double v) { static_cast<detail::Handler*>(u)->changed(v); };
            if (o.pressed) r.on_press = [](void* u, const char*) { static_cast<detail::Handler*>(u)->pressed(); };
        }
        return r;
    }
    static Value add(const TrmlRow& r) { return detail::host->row(detail::self, &r) ? Value(r.id) : Value(); }
};

}  // namespace trml

bool mod_init(trml::Mod& mod);   // the mod's own: describe the page, start; false = it cannot run

// BUILDS: those of the game the mod is made for, TRML_BUILD_STEAM | TRML_BUILD_GOG: on another one the loader does not start it.
#define TRML_MOD(ID, NAME, VERSION, AUTHOR, GAMES, BUILDS)                                            \
    extern "C" __declspec(dllexport) const TrmlModInfo* trml_mod_info(void) {                         \
        static const TrmlModInfo i = {sizeof(TrmlModInfo), TRML_API, ID, NAME, VERSION, AUTHOR, GAMES, BUILDS}; \
        return &i;                                                                                    \
    }                                                                                           \
    extern "C" __declspec(dllexport) int trml_mod_init(const TrmlHost* h, TrmlMod* s) {               \
        trml::detail::host = h;                                                                       \
        trml::detail::self = s;                                                                       \
        static trml::Mod mod;                                                                         \
        return mod_init(mod) ? 1 : 0;                                                                 \
    }
