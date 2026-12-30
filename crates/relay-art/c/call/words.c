// src/words.rs: a word a recipe uses that is not there, and where the thing it wanted is.
#include "call/in.h"
#include "call/names.h"

static const char *const ALSO[][2] = {{"cylinder", "cyl"}, {"sphere", "ball"}, {"cube", "box"}, {"plane", "rect"}, {"pipe", "tube"}, {"extrude", "sheet"}, {"revolve", "lathe"}, {"union", "join"}, {"subtract", "cut"},
    {"difference", "cut"}, {"intersect", "keep"}, {"material", "texture"}, {"paint", "texture"}, {"anim", "clip"}, {"animation", "clip"}, {"animate", "clip"}, {"armour", "armor"}, {"clothes", "wear"}, {"finish", "done"}};

static const CallNames *find(const CallNames *all, size_t n, Text name) { for (size_t i = 0; i < n; i++) if (recipe_is(name, all[i].name)) return &all[i]; return NULL; }
static bool has_(const CallNames *l, Text w) { for (size_t i = 0; l && i < l->n; i++) if (recipe_is(w, l->of[i])) return true; return false; }
static bool kind_has(const char *kind, Text w) { return has_(find(call_KINDS, call_N_KINDS, recipe_words(kind)), w); }
static bool space_has(const char *space, Text w) { return has_(find(call_SPACES, call_N_SPACES, recipe_words(space)), w); }

/// What stands in the `one`th pair of ticks, from 0.
static bool ticked(Text t, size_t one, Text *out) {
    size_t from = 0, k = 0;
    for (size_t i = 0; i <= t.n; i++) {
        if (i < t.n && t.p[i] != '`') continue;
        if (k == 2 * one + 1) { *out = (Text){t.p + from, i - from}; return true; }
        k++; from = i + 1;
    }
    return false;
}
static bool begins(Text t, const char *with) { size_t n = strlen(with); return t.n >= n && !memcmp(t.p, with, n); }
static bool holds(Text t, const char *what) { return memmem(t.p, t.n, what, strlen(what)) != NULL; }
#define SAY(...) recipe_words(call_say(s, __VA_ARGS__))
#define FIX(...) return (CallInstead){{true, SAY(__VA_ARGS__)}, {0}}

CallInstead call_instead(Star *s, Text message) {
    const CallInstead nothing = {0};
    Text of = {0}, name; bool attr = holds(message, "has no attribute");
    if (attr) ticked(message, 0, &of); else if (!begins(message, "Variable `")) return nothing;
    if (!ticked(message, attr ? 1 : 0, &name)) return nothing;
    const CallNames *own = find(call_KINDS, call_N_KINDS, of);
    bool asset = recipe_is(of, "Asset"), figure = recipe_is(of, "Figure"), clip = recipe_is(of, "clip"), solid = recipe_is(of, "solid");
    Text words[2] = {name}; size_t n = 1;
    for (size_t i = 0; i < COUNT(ALSO); i++) if (recipe_is(name, ALSO[i][0])) { words[n++] = recipe_words(ALSO[i][1]); break; }
    for (size_t i = 0; i < n; i++) {
        Text w = words[i]; int l = (int)w.n;
        if (has_(own, w)) FIX("use `%.*s`", l, w.p);
        const char *space = !asset && !figure ? NULL : space_has("solid", w) ? "solid" : space_has("cloth", w) ? "cloth" : NULL;
        if (space) FIX("%s.%.*s(..) makes it, and %s.add(%s.%.*s(..), \"Steel\"%s) puts it on", space, l, w.p, asset ? "a" : "f", space, l, w.p, asset ? "" : ", at=\"hand_r\"");
        if (figure && kind_has("clip", w)) FIX("on a clip: f.clip(\"Name\").%.*s(..)", l, w.p);
        if (clip && kind_has("Figure", w)) FIX("on the figure, not on its clip: f.%.*s(..)", l, w.p);
        if ((asset || figure) && kind_has("solid", w)) FIX("on a solid, before it is put on: solid.box(..).%.*s(..)", l, w.p);
        if (solid && kind_has("Asset", w)) FIX("on the asset it is put on: a.add(solid, \"Mat\"), then a.%.*s(..)", l, w.p);
        for (size_t k = 0; k < call_N_SPACES; k++) if (has_(&call_SPACES[k], w)) FIX("use `%s.%.*s`", call_SPACES[k].name, l, w.p);
    }
    if (!own) return nothing;
    const char *near = star_nearest(s, name, own->of, own->n);
    CallInstead o = {.fix.is = near != NULL};
    if (near) o.fix.v = SAY("use `%s`", near);
    Text list = call_listed(s, own->of, own->n);
    // All of a hundred names only where none of them is near.
    if (!near) o.there = SAY("; it has %.*s", (int)list.n, list.p);
    return o;
}

static size_t letter(const char *p, const char *end) { size_t n = 1; while (p + n < end && ((uint8_t)p[n] & 0xc0) == 0x80) n++; return n; }
static bool in_word(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || (uint8_t)c >= 0x80; }

/// The bracket that is still open where the reading stopped: it is told of the line after it, or of the end. `line` 0: none.
static char open_bracket(Text t, uint32_t line, uint32_t col, uint32_t *at) {
    enum { DEEP = 64 }; char open[DEEP]; uint32_t on[DEEP], now = 1, in = 1; size_t n = 0;
    for (const char *p = t.p, *end = t.p + t.n; p < end && (now < line || (now == line && in < col)); p++, in++) {
        if (*p == '\n') { now++; in = 0; }
        else if (*p == '#') { while (p + 1 < end && p[1] != '\n') p++; }
        else if (*p == '"' || *p == '\'') {
            const char q = *p; const bool three = end - p > 2 && p[1] == q && p[2] == q;
            if (three) p += 2;
            for (p++; p < end && (three ? !(*p == q && end - p > 2 && p[1] == q && p[2] == q) : *p != q && *p != '\n'); p++) { if (*p == '\\') p++; if (p < end && *p == '\n') { now++; in = 0; } else in++; }
            if (three && p < end) p += 2;
            if (p >= end) break;
            if (*p == '\n') { now++; in = 0; }
        }
        else if (strchr("([{", *p)) { if (n < DEEP) { open[n] = *p; on[n] = now; } n++; }
        else if (strchr(")]}", *p) && n) n--;
    }
    if (!n || n > DEEP) return 0;
    *at = on[n - 1];
    return open[n - 1];
}
RTextOpt call_python(Star *s, Text source, uint32_t line, uint32_t col) {
    const RTextOpt none = {0};
    if (!line) return none;
    uint32_t on = 0; const char open = open_bracket(source, line, col, &on);
    const RTextOpt left_ = open && on < line ? (RTextOpt){true, SAY("the `%c` of line %u is still open here, or a comma is missing", open, on)} : none;
    const char *p = source.p, *end = source.p + source.n;
    for (uint32_t i = 1; i < line; i++) { const char *nl = p < end ? memchr(p, '\n', (size_t)(end - p)) : NULL; if (!nl) return left_; p = nl + 1; }
    if (p >= end) return left_;
    const char *to = memchr(p, '\n', (size_t)(end - p)), *begin = p;
    if (!to) to = end; else if (to > p && to[-1] == '\r') to--;
    for (uint32_t i = 1; i < col && p < to; i++) p += letter(p, to);
    size_t n = 0, left = (size_t)(to - p);
#define SAID(t) return (RTextOpt){true, T(t)}
    if (left && *p == '*' && ((left > 1 && p[1] == '*') || (p > begin && p[-1] == '*'))) SAID("a power is math.pow(a, b); for a square, x * x");
    while (n < left && in_word(p[n])) n++;
    Text w = {p, n}; size_t k = n;
    while (k < left && (p[k] == ' ' || (p[k] >= '\t' && p[k] <= '\r'))) k++;
    bool set = k < left && p[k] == '=';
#define IS(x) recipe_is(w, x)
    if (IS("while")) SAID("there is no while: for i in range(n), with break");
    if ((IS("try") || IS("except") || IS("raise") || IS("assert")) && !set) SAID("there are no exceptions: fail(\"why\") stops a recipe");
    if (IS("import") || IS("from")) SAID("nothing is imported: solid, tex, cloth, physics, math and the rest are there, and a recipe is one file");
    if (IS("class")) SAID("there are no classes: struct(a=1, b=2), or a def that gives one");
    if (IS("is")) SAID("is None is == None");
    if (IS("global") || IS("nonlocal")) SAID("a def cannot change a name outside it: give the value back, or change a list");
    if (IS("with") && !set) SAID("a recipe opens no file: tex.picture(\"in/a.png\", ..), tex.own(\"w/paint.npz\") and solid.file(\"in/a.glb\") read theirs");
    if (IS("raise") || IS("as") || IS("del") || IS("yield") || IS("async") || IS("await") || IS("finally"))
        return (RTextOpt){true, SAY("`%.*s` is a word of the language and cannot name an option: `relay-art spec` names it otherwise", (int)w.n, w.p)};
    return left_;
}

// ---- what the Rust has and the C has not yet
Val call_later(Star *s, const char *name) { return star_fail(s, CALL_LATER "%s", name); }
Val call_missing(Star *s, const char *kind, Text name) {
    if (!kind_has(kind, name)) return (Val){0};
    return call_later(s, call_say(s, "%s.%.*s", kind, (int)name.n, name.p));
}
bool call_read(Star *s, const Way *w, Text from, void *out) { return recipe_read(store(s)->m, w, from, out); }
