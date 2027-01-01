// What an agent reads of an answer: the same facts in as few words as they need. The daemon's lines stay whole for programs; at the door (the command
// line, MCP) an agent gets this. What goes: what it said itself, how long parts took unless it was long, digits below a tenth of a millimetre, a
// word for each thing that is well, what is said twice. A finding is one line: what is wrong, where, what to do. `--full` or RELAY_ART_FULL=1: all of it.
#include "base/vec.h"
#include "service/in.h"
#include "check/check.h"
#include <math.h>
#include <stdlib.h>

enum { LEAN_LONG_MS = 5000, LEAN_FIX = 24 };
LIST(const Tree *, Nodes);
/// `fixes`: what was said to do already; `moved`: findings said at the top.
typedef struct { Mem *m; const Tree *req; const char *op, *file; Words fixes; Nodes moved; } Lean;

bool service_in_full(void) { const char *s = getenv("RELAY_ART_FULL"); return s && *s && strcmp(s, "0"); }

static bool among(Text key, const char *const *l) { for (; *l; l++) if (jot_alike(key, jot_t(*l))) return true; return false; }
static bool only(const Tree *o, const char *const *l) { for (size_t i = 0; i < o->n; i++) if (!among(o->p[i].key, l)) return false; return true; }
static const char *text_at(Mem *m, const Tree *o, const char *key) { Text t; return o->kind == JSON_OBJECT && jot_word(jot_get(o, key), &t) && t.n ? jot_word_of(m, t) : NULL; }
static bool has(const Tree *of, const char *key) { return of->kind == JSON_OBJECT && jot_get(of, key)->kind != JSON_NULL; }

/// Three digits behind the point from one on, four below it, and of what is smaller still three that count.
static const char *number(Mem *m, const Tree *t) {
    double x, a;
    if (t->kind != JSON_NUMBER) return jot_word_of(m, jot_text(m, t, false));
    const char *s = jot_word_of(m, t->text);
    if (!strpbrk(s, ".eE") || !jot_f64(t, &x) || !isfinite(x)) return s;
    if ((a = fabs(x)) < 1e-6) return "0";
    if (a >= 1e15) return s;
    char *o = (char *)(uintptr_t)jot_fix(m, x, a >= 1000. ? 0 : a >= 100. ? 2 : a >= 1. ? 3 : a >= .1 ? 4 : (int)ceil(-log10(a)) + 2), *point = strchr(o, '.');
    if (point) { char *e = o + strlen(o); while (e[-1] == '0') e--; if (e[-1] == '.') e--; *e = 0; }
    return strcmp(o, "-0") ? o : "0";
}
static bool is_span(const Tree *t) { static const char *const OF[] = {"file", "line", "col", NULL}; uint64_t n; return t->kind == JSON_OBJECT && t->n && only(t, OF) && jot_u64(jot_get(t, "line"), &n); }
/// `line 5` of the recipe that was asked of, `kit.star:5` of another.
static const char *span(const Lean *l, const Tree *t) {
    uint64_t n = 0;
    const char *file = text_at(l->m, t, "file");
    jot_u64(jot_get(t, "line"), &n);
    return file && !(l->file && !strcmp(file, l->file)) ? jot_fmt(l->m, "%s:%llu", file, (unsigned long long)n) : jot_fmt(l->m, "line %llu", (unsigned long long)n);
}
static const char *stopped(const char *s) { size_t n = strlen(s); return n && strchr(".!?:", s[n - 1]) ? "" : "."; }
/// ` Fix: ..`; the second time something long is to be done it is not spelt out again.
static const char *fix(Lean *l, const char *is) {
    if (!is) return "";
    for (size_t i = 0; i < l->fixes.n; i++) if (!strcmp(l->fixes.p[i], is)) return " Fix: as above";
    if (strlen(is) > LEAN_FIX) PUSH(l->m, l->fixes, is);
    return jot_fmt(l->m, " Fix: %s", is);
}
static bool is_finding(const Tree *t) { return t->kind == JSON_OBJECT && (has(t, "check") || has(t, "kind")) && (has(t, "message") || has(t, "says") || has(t, "sees")); }
/// One line of a finding: `2. stops: buried plate_l, line 7: what is wrong. Fix: what to do. Also: where else`.
static const char *finding(Lean *l, const Tree *f, bool named) {
    static const char *const SAID[] = {"n", "check", "kind", "severity", "message", "says", "sees", "fix", "at", "put", "of", "part", "stops", "name", "also", "items", NULL};
    Mem *m = l->m;
    const char *said = text_at(m, f, "message"), *check = text_at(m, f, "check"), *name = text_at(m, f, "name"), *part = text_at(m, f, "part"), *of = text_at(m, f, "of"), *o = "", *also = text_at(m, f, "also");
    uint64_t n;
    if (!said) said = text_at(m, f, "says");
    if (!said) said = text_at(m, f, "sees");
    if (!check) check = text_at(m, f, "kind");
    if (jot_u64(jot_get(f, "n"), &n)) o = jot_fmt(m, "%llu. ", (unsigned long long)n);
    if (jot_yes(jot_get(f, "stops"))) o = jot_fmt(m, "%sstops: ", o);
    if (jot_is(jot_get(f, "severity"), "error") && !named) o = jot_fmt(m, "%sERROR ", o);
    if (name) o = jot_fmt(m, "%s%s: ", o, name);
    o = jot_fmt(m, "%s%s", o, check ? check : "");
    if (of) o = jot_fmt(m, "%s %s", o, of);
    if (part) o = jot_fmt(m, "%s %s", o, part);
    if (is_span(jot_get(f, "at"))) o = jot_fmt(m, "%s, %s", o, span(l, jot_get(f, "at")));
    o = jot_fmt(m, "%s: %s", o, said ? said : "");
    // Which things, where the words do not name them.
    const Tree *items = jot_get(f, "items");
    const char *rest = "";
    Text t;
    for (size_t i = 0; items->kind == JSON_LIST && i < items->n; i++)
        if (!jot_word(items->p[i].is, &t) || jot_find(jot_t(said ? said : ""), jot_word_of(m, t)) == SIZE_MAX) rest = jot_fmt(m, "%s%s%s", rest, *rest ? ", " : "", jot_word_of(m, jot_word(items->p[i].is, &t) ? t : jot_text(m, items->p[i].is, false)));
    if (*rest) o = jot_fmt(m, "%s (%s)", o, rest);
    if (is_span(jot_get(f, "put"))) o = jot_fmt(m, "%s; put at %s", o, span(l, jot_get(f, "put")));
    // What a finding says that no other does is not lost.
    for (size_t i = 0; i < f->n; i++) {
        const Tree *is = f->p[i].is;
        const bool placed = (jot_alike(f->p[i].key, jot_t("at")) || jot_alike(f->p[i].key, jot_t("put"))) && !is_span(is), listed = jot_alike(f->p[i].key, jot_t("of")) && is->kind != JSON_TEXT;
        if (is->kind != JSON_NULL && (placed || listed || !among(f->p[i].key, SAID))) o = jot_fmt(m, "%s; %.*s %s", o, TREE_T(f->p[i].key), jot_word_of(m, jot_word(is, &t) ? t : jot_text(m, is, false)));
    }
    const char *to = fix(l, text_at(m, f, "fix"));
    if (*to || also) o = jot_fmt(m, "%s%s%s", o, stopped(o), to);
    return also ? jot_fmt(m, "%s%s Also: %s", o, stopped(o), also) : o;
}
/// `bad.star:2:1: what is wrong. Fix: what to write`.
static const char *told_wrong(Lean *l, const Tree *e) {
    Mem *m = l->m;
    const char *said = text_at(m, e, "message"), *to = text_at(m, e, "fix");
    const Tree *at = jot_get(e, "at");
    uint64_t col = 0;
    if (!said) said = "";
    const size_t os = jot_find(jot_t(said), " (os error ");
    if (os != SIZE_MAX && jot_ends(jot_t(said), ")")) said = jot_word_of(m, (Text){said, os});
    // ``did you mean `bev`?`` says it already.
    if (to && !strncmp(to, "use `", 5) && strstr(said, jot_fmt(m, "did you mean %s?", to + 4))) to = NULL;
    const char *o = said;
    if (is_span(at)) { jot_u64(jot_get(at, "col"), &col); const char *file = text_at(m, at, "file"); uint64_t n = 0; jot_u64(jot_get(at, "line"), &n); o = jot_fmt(m, "%s:%llu:%llu: %s", file ? file : "line", (unsigned long long)n, (unsigned long long)col, said); }
    return to ? jot_fmt(m, "%s%s Fix: %s", o, stopped(o), to) : o;
}
static const char *listed(const Lean *l, const Tree *t) { const char *o = ""; for (size_t i = 0; t->kind == JSON_LIST && i < t->n; i++) o = jot_fmt(l->m, "%s %s", o, t->p[i].is->kind == JSON_NUMBER ? number(l->m, t->p[i].is) : jot_word_of(l->m, jot_text(l->m, t->p[i].is, false))); return o; }
/// `Walk 1.2 s, loop, 1.4 m/s`.
static const char *clip(const Lean *l, const Tree *c) {
    Mem *m = l->m;
    const char *o = jot_fmt(m, "%s %s s", text_at(m, c, "clip"), number(m, jot_get(c, "seconds")));
    double fps;
    if (jot_f64(jot_get(c, "fps"), &fps) && fps != 30.) o = jot_fmt(m, "%s, %s fps", o, number(m, jot_get(c, "fps")));
    if (jot_yes(jot_get(c, "looped"))) o = jot_fmt(m, "%s, loop", o);
    if (has(c, "ground_speed")) o = jot_fmt(m, "%s, %s m/s", o, number(m, jot_get(c, "ground_speed")));
    if (has(c, "goes")) o = jot_fmt(m, "%s, goes%s m", o, listed(l, jot_get(c, "goes")));
    if (has(c, "turn_rate")) o = jot_fmt(m, "%s, turns %s deg/s", o, number(m, jot_get(c, "turn_rate")));
    return jot_no(jot_get(c, "ok")) ? jot_fmt(m, "%s, FAILS", o) : o;
}
static double took(const Tree *o) { double ms; return jot_f64(jot_get(o, "ms"), &ms) && ms >= (double)LEAN_LONG_MS ? least(ms, 1e12) / 1e3 : 0.; }
/// `SM_Crate 216 tris, LODs 108 54`.
static const char *asset(const Lean *l, const Tree *a) {
    Mem *m = l->m;
    const char *o = jot_fmt(m, "%s %s tris", text_at(m, a, "asset"), number(m, jot_get(a, "tris")));
    if (has(a, "large")) o = jot_fmt(m, "%s, %s large", o, text_at(m, a, "large"));
    if (has(a, "lods")) o = jot_fmt(m, "%s, LODs%s", o, listed(l, jot_get(a, "lods")));
    if (took(a) > 0.) o = jot_fmt(m, "%s, took %.0f s", o, took(a));
    return jot_no(jot_get(a, "ok")) ? jot_fmt(m, "%s, FAILS", o) : o;
}
/// `front 0.49 x 0.6 m, at 0 0, 384 x 384 px`: how large a pane's part of the world is, and where it lies in the picture.
static const char *pane(const Lean *l, const Tree *p) {
    Mem *m = l->m;
    const char *o = text_at(m, p, "view"), *wide = has(p, "across") ? number(m, jot_get(p, "across")) : NULL, *high = has(p, "up") ? number(m, jot_get(p, "up")) : wide;
    const Tree *a = jot_get(p, "area");
    if (wide) o = jot_fmt(m, "%s %s x %s m", o, wide, high);
    return a->kind == JSON_LIST && a->n == 4 ? jot_fmt(m, "%s, at %s %s, %s x %s px", o, number(m, a->p[0].is), number(m, a->p[1].is), number(m, a->p[2].is), number(m, a->p[3].is)) : o;
}

/// A bone's line, `hand_l < lowerarm_l [0.57 -0.00 1.00]`, in its words.
typedef struct { Text name, on, at[3]; } BoneLine;
static Text plain_digits(Text t) {
    if (memchr(t.p, '.', t.n)) { while (t.n && t.p[t.n - 1] == '0') t.n--; if (t.n && t.p[t.n - 1] == '.') t.n--; }
    return t.n == 2 && !memcmp(t.p, "-0", 2) ? (Text){t.p + 1, 1} : t;
}
static bool bone_line(const Tree *t, BoneLine *o) {
    Text s;
    if (!jot_word(t, &s) || !jot_ends(s, "]")) return false;
    const size_t lt = jot_find(s, " < "), open = jot_find(s, " [");
    if (lt == SIZE_MAX || open == SIZE_MAX || open < lt + 3) return false;
    *o = (BoneLine){.name = {s.p, lt}, .on = {s.p + lt + 3, open - lt - 3}};
    size_t at = open + 2;
    for (int k = 0; k < 3; k++) {
        size_t from = at;
        while (at < s.n - 1 && s.p[at] != ' ') at++;
        if (at == from) return false;
        o->at[k] = plain_digits((Text){s.p + from, at - from});
        at++;
    }
    return at == s.n;
}
static bool mirrored(Text l, Text r) { return l.n == r.n && l.n > 2 && !memcmp(l.p + l.n - 2, "_l", 2) && !memcmp(r.p + r.n - 2, "_r", 2) && !memcmp(l.p, r.p, l.n - 2); }
/// Of two bones that are each other's mirror one line: `hand_l|_r < lowerarm [+-0.57 0 1]`.
static Tree *bones(Lean *l, const Tree *t) {
    Mem *m = l->m;
    Tree *o = jot_list(m);
    for (size_t i = 0; i < t->n; i++) {
        BoneLine a, b;
        if (!bone_line(t->p[i].is, &a)) { jot_push(m, o, jot_copy(m, t->p[i].is)); continue; }
        const bool pair = i + 1 < t->n && bone_line(t->p[i + 1].is, &b) && mirrored(a.name, b.name) && (jot_alike(a.on, b.on) || mirrored(a.on, b.on)) && b.at[0].n == a.at[0].n + 1 && b.at[0].p[0] == '-' && !memcmp(b.at[0].p + 1, a.at[0].p, a.at[0].n) && jot_alike(a.at[1], b.at[1]) && jot_alike(a.at[2], b.at[2]);
        if (pair && !jot_alike(a.on, b.on)) a.on.n -= 2;
        jot_push(m, o, jot_say(m, "%.*s%s < %.*s [%s%.*s %.*s %.*s]", TREE_T(a.name), pair ? "|_r" : "", TREE_T(a.on), pair ? "+-" : "", TREE_T(a.at[0]), TREE_T(a.at[1]), TREE_T(a.at[2])));
        i += pair;
    }
    return o;
}
static Tree *whose(Mem *m, const Tree *t) {             // `100STYLE` of its name, whose it is, where and by which licence
    Text s;
    if (!jot_word(t, &s)) return jot_copy(m, t);
    const size_t n = jot_find(s, " (");
    return jot_words(m, n == SIZE_MAX || !n ? s : (Text){s.p, n});
}

static Tree *leaner(Lean *l, const char *key, const Tree *t);
static bool is_moved(const Lean *l, const Tree *t) { for (size_t i = 0; i < l->moved.n; i++) if (l->moved.p[i] == t) return true; return false; }
static Tree *list(Lean *l, const char *key, const Tree *t) {
    Mem *m = l->m;
    Tree *o = jot_list(m);
    if (!strcmp(key, "tree")) return bones(l, t);
    for (size_t i = 0; i < t->n; i++) {
        const Tree *is = t->p[i].is;
        if (is_moved(l, is)) continue;
        if (!strcmp(key, "credits") && strcmp(l->op, "rig")) { jot_push(m, o, whose(m, is)); continue; }
        if (!strcmp(key, "busiest") && i >= 3) break;
        jot_push(m, o, leaner(l, key, is));
    }
    return o;
}
/// A thing in a list of things: one line, with what else there is of it beside that.
static Tree *headed(Lean *l, const Tree *t, const char *key, const char *head, const char *const *in_head) {
    Mem *m = l->m;
    Tree *rest = jot_object(m);
    for (size_t i = 0; i < t->n; i++) if (!among(t->p[i].key, in_head)) jot_set_text(m, rest, t->p[i].key, t->p[i].is);
    Tree *more = leaner(l, "", rest);
    if (more->kind != JSON_OBJECT) { Tree *same = jot_object(m); jot_set(m, same, "said", more); more = same; }
    if (!more->n) return jot_words(m, jot_t(head));
    Tree *o = jot_object(m);
    jot_set(m, o, key, jot_words(m, jot_t(head)));
    for (size_t i = 0; i < more->n; i++) jot_set_text(m, o, more->p[i].key, more->p[i].is);
    return o;
}
static Tree *object(Lean *l, const char *key, const Tree *t) {
    static const char *const NEVER[] = {"ms", "eval_ms", "paint_ms", "draw_ms", "render_ms", "encode_ms", "cached", "scene_mb", "tokens", "memory_mb", "memory_mb_all", "coverage", "worst_stretch", "missed", NULL};
    static const char *const WELL[] = {"ok", "rig_ok", "clip_ok", NULL};
    static const char *const CLIP[] = {"clip", "seconds", "fps", "ok", "looped", "ground_speed", "goes", "turn_rate", NULL}, *const ASSET[] = {"asset", "ok", "tris", "large", "lods", "cached", "ms", NULL}, *const NAMED[] = {"asset", NULL};
    static const char *const PANE[] = {"view", "across", "up", "area", NULL}, *const WARNED[] = {"at", "message", "fix", NULL}, *const PICTURED[] = {"samples", "noise", "noise_worst", NULL};
    Mem *m = l->m;
    if (is_span(t)) return jot_words(m, jot_t(span(l, t)));
    if (is_finding(t)) return jot_words(m, jot_t(finding(l, t, false)));
    if (t->n && only(t, WARNED) && text_at(m, t, "message")) {
        const char *at = is_span(jot_get(t, "at")) ? jot_fmt(m, "%s: ", span(l, jot_get(t, "at"))) : "", *said = text_at(m, t, "message"), *to = fix(l, text_at(m, t, "fix"));
        return jot_say(m, "%s%s%s%s", at, said, *to ? stopped(said) : "", to);
    }
    if (!strcmp(key, "clips") && text_at(m, t, "clip") && has(t, "seconds")) return headed(l, t, "clip", clip(l, t), CLIP);
    if (!strcmp(key, "assets") && text_at(m, t, "asset") && has(t, "tris")) return only(t, ASSET) ? jot_words(m, jot_t(asset(l, t))) : headed(l, t, "asset", text_at(m, t, "asset"), NAMED);
    if (!strcmp(key, "panes") && text_at(m, t, "view") && only(t, PANE)) return jot_words(m, jot_t(pane(l, t)));
    const bool changed = !strcmp(key, "changed"), clean = jot_is(jot_get(t, "stopped_by"), "clean");
    Tree *o = jot_object(m);
    for (size_t i = 0; i < t->n; i++) {
        const Text k = t->p[i].key;
        const Tree *is = t->p[i].is;
        Text w;
        // How many strands lead the others; where it is no number it names the file that holds them.
        if (jot_alike(k, jot_t("guides")) && is->kind == JSON_NUMBER) continue;
        if (among(k, NEVER) || (among(k, WELL) && is->kind == JSON_TRUE) || (clean && among(k, PICTURED))) continue;
        if (is->kind == JSON_NULL && strcmp(l->op, "query")) continue;
        if (jot_word(is, &w) && !w.n) continue;
        // `SM_Lid@0,0,.06` is of SM_Lid.
        if (jot_alike(k, jot_t("asset")) && jot_word(is, &w) && has(t, "item") && jot_starts(jot_t(text_at(m, t, "item") ? text_at(m, t, "item") : ""), jot_fmt(m, "%.*s@", TREE_T(w)))) continue;
        uint64_t line;
        if (is_span(is) && jot_ends(k, "line") && l->file && jot_is(jot_get(is, "file"), l->file) && jot_u64(jot_get(is, "line"), &line)) { jot_set_text(m, o, k, jot_copy(m, jot_get(is, "line"))); continue; }
        // What did not change in a comparison.
        if (changed && is->kind == JSON_LIST && is->n == 2 && jot_same(is->p[0].is, is->p[1].is)) continue;
        if (jot_alike(k, jot_t("recorded"))) { jot_set_text(m, o, k, whose(m, is)); continue; }
        Tree *new = leaner(l, jot_word_of(m, k), is);
        if ((new->kind == JSON_LIST || new->kind == JSON_OBJECT) && !new->n && strcmp(l->op, "query")) continue;
        jot_set_text(m, o, k, new);
    }
    if (took(t) > 0.) jot_set(m, o, "ms", jot_whole(m, (int64_t)round(took(t) * 1e3)));
    return o;
}
static Tree *leaner(Lean *l, const char *key, const Tree *t) {
    if (t->kind == JSON_OBJECT) return object(l, key, t);
    if (t->kind == JSON_LIST) return list(l, key, t);
    if (t->kind != JSON_NUMBER) return jot_copy(l->m, t);
    Tree *o = jot_copy(l->m, t);
    o->text = jot_t(number(l->m, t));
    return o;
}
/// All findings that stop an export, wherever they stand.
static void errors(Lean *l, const Tree *t, Nodes *out) {
    if (is_finding(t)) { if (jot_is(jot_get(t, "severity"), "error")) PUSH(l->m, *out, t); return; }
    for (size_t i = 0; (t->kind == JSON_LIST || t->kind == JSON_OBJECT) && i < t->n; i++) errors(l, t->p[i].is, out);
}
/// `fails` names the worst first; there each is said whole, and not once more at its model.
static Tree *fails(Lean *l, const Tree *v) {
    Mem *m = l->m;
    const Tree *said = jot_get(v, "fails");
    Nodes all = {0};
    Tree *o = jot_list(m);
    errors(l, v, &all);
    for (size_t i = 0; said->kind == JSON_LIST && i < said->n; i++) {
        Text s;
        size_t k = 0;
        if (!jot_word(said->p[i].is, &s)) continue;
        for (; k < all.n; k++) {
            const Tree *f = all.p[k];
            const char *end = jot_fmt(m, ": %s: %s", text_at(m, f, "check") ? text_at(m, f, "check") : "", text_at(m, f, "message") ? text_at(m, f, "message") : "");
            if (is_moved(l, f) || !jot_ends(s, end) || strlen(end) >= s.n) continue;
            PUSH(m, l->moved, f);
            jot_push(m, o, jot_say(m, "%.*s: %s", (int)(s.n - strlen(end)), s.p, finding(l, f, true)));
            break;
        }
        if (k == all.n) jot_push(m, o, jot_words(m, s));
    }
    return o;
}
/// Whether something found has a place, and whose it is: the first that stops an export, of a file any at all.
static bool placed(Mem *m, const Tree *t, bool any, const char **whose_) {
    static const char *const NAMES[] = {"asset", "figure", "name"};
    V3 at;
    Text w;
    // Of a file each finding is a line already.
    if (any && jot_word(t, &w)) return check_place(jot_word_of(m, w), &at);
    if (is_finding(t)) {
        const char *said = text_at(m, t, "message");
        const Tree *is = jot_get(t, "at");
        return (any || jot_is(jot_get(t, "severity"), "error")) && ((said && check_place(said, &at)) || (is->kind == JSON_LIST && is->n));
    }
    for (size_t i = 0; (t->kind == JSON_LIST || t->kind == JSON_OBJECT) && i < t->n; i++) if (placed(m, t->p[i].is, any, whose_)) {
        for (size_t k = 0; !*whose_ && k < 3; k++) *whose_ = text_at(m, t, NAMES[k]);
        return true;
    }
    return false;
}
static bool echoed(const Lean *l, const char *key, Text w) {
    static const char *const FILES[] = {"path", "recipe"};
    if (jot_is(jot_get(l->req, key), jot_word_of(l->m, w))) return true;
    for (int i = 0; i < 2; i++) for (int k = 0; k < 2; k++) if (!strcmp(key, FILES[i]) && jot_is(jot_get(l->req, FILES[k]), jot_word_of(l->m, w))) return true;
    return false;
}
/// `seen`: its picture goes along, so a smaller one on the disk is of no use; `mcp`: whether it went well is told beside it.
Tree *service_lean(Mem *m, const Tree *req, const Tree *v, bool seen, bool mcp) {
    static const char *const ERROR[] = {"at", "message", "fix", NULL};
    Lean l = {.m = m, .req = req, .op = text_at(m, req, "op")};
    if (v->kind != JSON_OBJECT) return jot_copy(m, v);
    if (!l.op) l.op = "";
    l.file = text_at(m, req, "recipe");
    if (!l.file) l.file = text_at(m, req, "path");
    // What programs ask of the daemon itself.
    if (!strcmp(l.op, "spec") || !strcmp(l.op, "stats") || !strcmp(l.op, "shutdown")) return jot_copy(m, v);
    Tree *top = jot_object(m), *o = jot_object(m), *first = has(v, "fails") ? fails(&l, v) : NULL;
    const Tree *e = jot_get(v, "error");
    const bool plain = e->kind == JSON_OBJECT && only(e, ERROR) && text_at(m, e, "message");
    for (size_t i = 0; i < v->n; i++) {
        const char *k = jot_word_of(m, v->p[i].key);
        const Tree *is = v->p[i].is;
        Text w;
        if (!strcmp(k, "id") || !strcmp(k, "ok") || (!strcmp(k, "s") && has(v, "ms")) || (seen && !strcmp(k, "preview"))) continue;
        // A maker's program reads `out` from the answer of these three whether it named it or not.
        const bool read_ = !strcmp(k, "out") && (!strcmp(l.op, "settle") || !strcmp(l.op, "taut") || !strcmp(l.op, "rays"));
        if (!read_ && jot_word(is, &w) && echoed(&l, k, w)) continue;
        uint64_t none;
        if (!strcmp(k, "failed") && jot_u64(is, &none) && !none) continue;
        if (!strcmp(k, "unfinished") && jot_word(is, &w) && jot_find(w, ": cut shapes with") != SIZE_MAX) {
            jot_set(m, top, k, jot_say(m, "%.*s: cut shapes and repeating tiles only. If seen close: art_spec(\"sculpt\"); if never: close = false in art.toml", (int)jot_find(w, ": cut shapes with"), w.p));
            continue;
        }
        if (!strcmp(k, "drawn_by") && jot_word(is, &w) && jot_starts(w, "processor: RELAY_ART_GPU")) { jot_set(m, top, k, jot_words(m, jot_t("processor"))); continue; }
        jot_set_text(m, top, v->p[i].key, first && !strcmp(k, "fails") ? first : !strcmp(k, "error") && plain ? jot_words(m, jot_t(told_wrong(&l, is))) : (Tree *)(uintptr_t)is);
    }
    if (has(v, "ms")) jot_set(m, top, "ms", jot_copy(m, jot_get(v, "ms")));
    // `time` tells of its seconds already.
    if (has(v, "time")) jot_drop(top, "ms");
    const Tree *thin = object(&l, "", top), *found = jot_get(v, "findings");
    if (thin->kind != JSON_OBJECT) thin = top;
    // Whether it went well comes first, and that nothing was found is an answer.
    if (jot_no(jot_get(v, "ok")) || !mcp) jot_set(m, o, "ok", jot_copy(m, jot_get(v, "ok")));
    for (size_t i = 0; i < thin->n; i++) jot_set_text(m, o, thin->p[i].key, thin->p[i].is);
    if (found->kind == JSON_LIST && !found->n) jot_set(m, o, "findings", jot_list(m));
    // How to see where, when something is wrong: no picture is made unasked.
    const bool file = l.file && duty_figure_file(l.file), checks = !strcmp(l.op, "check") || !strcmp(l.op, "build");
    const char *whose_ = NULL;
    uint64_t failed = 0;
    if (checks && (file || jot_no(jot_get(v, "ok")) || (jot_u64(jot_get(v, "failed"), &failed) && failed)) && placed(m, file && jot_get(v, "findings")->n ? jot_get(v, "findings") : v, file, &whose_)) jot_set(m, o, "see_where", !file && whose_ ? jot_say(m, "art_view asset=\"%s\" overlay=\"faults\"", whose_) : jot_say(m, "art_view overlay=\"faults\""));
    if (!o->n) jot_set(m, o, "ok", jot_bool(m, true));
    return o;
}
