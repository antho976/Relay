// A project's art.toml (check.h): `Config::parse` of src/check.rs, with what serde says of a file that is none.
#include "check/check.h"
#include "check/toml.h"

typedef struct { Mem *m; TomlWrong *w; } To;
static const char *seen_as(Mem *m, const Toml *t) {
    switch (t->kind) {
        case TOML_TEXT: return jot_fmt(m, "string %s", jot_quoted(m, t->text));
        case TOML_WHOLE: {
            if (t->whole >= INT64_MIN && t->whole <= INT64_MAX) return jot_fmt(m, "integer `%lld`", (long long)t->whole);
            if (t->whole > 0 && t->whole <= UINT64_MAX) return jot_fmt(m, "integer `%llu`", (unsigned long long)t->whole);
            char b[48];
            size_t i = sizeof b;
            b[--i] = 0;
            for (TomlLong v = t->whole; v; v /= 10) { int d = (int)(v % 10); b[--i] = (char)('0' + (d < 0 ? -d : d)); }
            return jot_fmt(m, "integer `%s%s` as i128", t->whole < 0 ? "-" : "", b + i);
        }
        case TOML_REAL: { const char *s = jot_r64(m, t->real); return jot_fmt(m, "floating point `%s%s`", s, isfinite(t->real) && !strchr(s, '.') ? ".0" : ""); }
        case TOML_BOOL: return jot_fmt(m, "boolean `%s`", t->yes ? "true" : "false");
        case TOML_LIST: return "sequence";
        default: return "map";
    }
}
static bool no(To *to, const Toml *t, const char *message) { if (!to->w->is) *to->w = (TomlWrong){true, t->a, t->b, message}; return false; }
static bool not_a(To *to, const Toml *t, const char *wants) {
    if (t->over) return no(to, t, t->kind == TOML_REAL ? "floating-point number overflowed" : "integer number overflowed");
    return no(to, t, jot_fmt(to->m, "invalid type: %s, expected %s", seen_as(to->m, t), wants));
}
static bool count(To *to, const Toml *t, uint64_t *out, uint64_t top, const char *wants) {
    if (t->kind != TOML_WHOLE || t->over || t->whole > UINT64_MAX || t->whole < INT64_MIN) return not_a(to, t, wants);
    if (t->whole < 0 || t->whole > top) return no(to, t, jot_fmt(to->m, "invalid value: %s, expected %s", seen_as(to->m, t), wants));
    *out = (uint64_t)t->whole;
    return true;
}
static bool number(To *to, const Toml *t, float *out) {
    if (t->over || (t->kind != TOML_REAL && t->kind != TOML_WHOLE) || (t->kind == TOML_WHOLE && (t->whole > UINT64_MAX || t->whole < INT64_MIN))) return not_a(to, t, "f32");
    *out = t->kind == TOML_REAL ? (float)t->real : t->whole < 0 ? (float)(int64_t)t->whole : (float)(uint64_t)t->whole;
    return true;
}
static bool text(To *to, const Toml *t, const char **out) {
    if (t->kind != TOML_TEXT) return not_a(to, t, "a string");
    *out = jot_word_of(to->m, t->text);
    return true;
}
static bool truth(To *to, const Toml *t, bool *out) { if (t->kind != TOML_BOOL) return not_a(to, t, "a boolean"); *out = t->yes; return true; }
static bool texts(To *to, const Toml *t, Words *out) {
    if (t->kind != TOML_LIST) return not_a(to, t, "a sequence");
    *out = (Words){0};
    for (size_t i = 0; i < t->list.n; i++) { const char *w = ""; if (!text(to, t->list.p[i], &w)) return false; PUSH(to->m, *out, w); }
    return true;
}
static bool row(To *to, const Toml *t, float *out, size_t n) {
    if (t->kind != TOML_LIST) return not_a(to, t, jot_fmt(to->m, "an array of length %zu", n));
    for (size_t i = 0; i < n; i++) {
        if (i >= t->list.n) return no(to, t, jot_fmt(to->m, "invalid length %zu, expected an array of length %zu", i, n));
        if (!number(to, t->list.p[i], &out[i])) return false;
    }
    return true;
}

/// One of a struct's fields by its place, from a table by name or from a list by order.
typedef bool (*Setter)(To *to, void *of, size_t i, const Toml *t);
static bool fields(To *to, const Toml *t, const char *name, const char *const *names, size_t n, Setter set, void *of, uint32_t *seen) {
    if (t->kind == TOML_LIST) { for (size_t i = 0; i < n && i < t->list.n; i++) { if (!set(to, of, i, t->list.p[i])) return false; *seen |= 1u << i; } return true; }
    if (t->kind != TOML_TABLE) return not_a(to, t, jot_fmt(to->m, "struct %s", name));
    for (size_t k = 0; k < t->pairs.n; k++) {
        const TomlPair *p = &t->pairs.p[k];
        size_t i = 0;
        while (i < n && !jot_alike(p->key, jot_t(names[i]))) i++;
        if (i < n) { if (!set(to, of, i, p->is)) return false; *seen |= 1u << i; continue; }
        Bytes all = {0};
        for (i = 0; i < n; i++) { const char *one = jot_fmt(to->m, "%s`%s`", i ? n == 2 ? " or " : ", " : "", names[i]); bytes_put(to->m, &all, one, strlen(one)); }
        bytes_put(to->m, &all, "", 1);
        if (!to->w->is) *to->w = (TomlWrong){true, p->a, p->b, jot_fmt(to->m, "unknown field `%s`, expected %s%s", jot_word_of(to->m, p->key), n > 2 ? "one of " : "", (const char *)all.p)};
        return false;
    }
    return true;
}
static const char *const RULES[] = {"match", "name", "budget", "max_materials", "max_hull_verts", "closed", "size_min", "size_max", "pivot", "name_prefix", "collision", "texel", "texels", "texture_max", "texture_mb", "close"};
static bool rule(To *to, void *of, size_t i, const Toml *t) {
    CheckRules *r = of;
    uint64_t n = 0;
    switch (i) {
        case 0: return texts(to, t, &r->matches);
        case 1: return text(to, t, &r->name);
        case 2: return count(to, t, &r->budget, UINT64_MAX, "usize");
        case 3: return count(to, t, &r->max_materials, UINT64_MAX, "usize");
        case 4: return count(to, t, &r->max_hull_verts, UINT64_MAX, "usize");
        case 5: return truth(to, t, &r->closed);
        case 6: return row(to, t, r->size_min, 3);
        case 7: return row(to, t, r->size_max, 3);
        case 8: return text(to, t, &r->pivot);
        case 9: return text(to, t, &r->name_prefix);
        case 10: return text(to, t, &r->collision);
        case 11: return number(to, t, &r->texel);
        case 12: return row(to, t, r->texels, 2);
        case 13: if (!count(to, t, &n, UINT32_MAX, "u32")) return false; r->texture_max = (uint32_t)n; return true;
        case 14: return number(to, t, &r->texture_mb);
        default: r->has_close = true; return truth(to, t, &r->close);
    }
}
static bool rules(To *to, const Toml *t, CheckRules *r) { uint32_t seen = 0; return fields(to, t, "Rules", RULES, 16, rule, r, &seen); }
static bool room(To *to, void *of, size_t i, const Toml *t) { return row(to, t, ((V3 *)of)[i].c, 3); }
static bool layout(To *to, void *of, size_t i, const Toml *t) { CheckConfig *c = of; if (!i) return texts(to, t, &c->embed); c->has_gap = true; return number(to, t, &c->gap); }
static bool generate(To *to, void *of, size_t i, const Toml *t) {
    CheckGenerate *g = of;
    uint64_t n = 0;
    switch (i) {
        case 0: return text(to, t, &g->command);
        case 1: return text(to, t, &g->name);
        case 2: return text(to, t, &g->licence);
        case 3: return number(to, t, &g->seconds);
        default: if (!count(to, t, &n, 16, "from 1 to 16")) return false; g->seeds = n ? (uint32_t)n : 1; return true;
    }
}
/// [look] as the call that says the same (c/call/guise.c), which tells what is wrong in it.
static bool look(To *to, const Toml *t, const char **out) {
    if (t->kind != TOML_TABLE) return not_a(to, t, "struct Look");
    Bytes all = {0};
    bytes_put(to->m, &all, "look(", 5);
    for (size_t k = 0; k < t->pairs.n; k++) {
        const TomlPair *p = &t->pairs.p[k];
        for (size_t i = 0; i < p->key.n || !i; i++) if (!p->key.n || !((p->key.p[i] >= 'a' && p->key.p[i] <= 'z') || p->key.p[i] == '_')) { if (!to->w->is) *to->w = (TomlWrong){true, p->a, p->b, jot_fmt(to->m, "[look] has kind, and what else look() takes: %s is none of it", jot_quoted(to->m, p->key))}; return false; }
        const bool list = p->is->kind == TOML_LIST;
        const char *lead = jot_fmt(to->m, "%s%.*s=%s", k ? ", " : "", (int)p->key.n, p->key.p, list ? "[" : "");
        bytes_put(to->m, &all, lead, strlen(lead));
        for (size_t i = 0; i < (list ? p->is->list.n : 1); i++) {
            const Toml *v = list ? p->is->list.p[i] : p->is;
            const char *one = NULL;
            if (v->kind == TOML_TEXT) one = jot_quoted(to->m, v->text);
            else if (v->kind == TOML_WHOLE && !v->over && v->whole >= -1000000 && v->whole <= 1000000000) one = jot_fmt(to->m, "%lld", (long long)v->whole);
            else if (v->kind == TOML_REAL && isfinite(v->real)) one = jot_r64(to->m, v->real);
            else if (v->kind == TOML_BOOL) one = v->yes ? "True" : "False";
            if (!one) return not_a(to, v, "a word, a number or a list of words");
            if (i) bytes_put(to->m, &all, ", ", 2);
            bytes_put(to->m, &all, one, strlen(one));
        }
        if (list) PUSH(to->m, all, ']');
    }
    PUSH(to->m, all, ')');
    PUSH(to->m, all, 0);
    *out = (const char *)all.p;
    return true;
}
static bool part(To *to, void *of, size_t i, const Toml *t) {
    CheckConfig *c = of;
    uint32_t seen = 0;
    switch (i) {
        case 0: return rules(to, t, &c->defaults);
        case 1:
            if (t->kind != TOML_LIST) return not_a(to, t, "a sequence");
            for (size_t k = 0; k < t->list.n; k++) { CheckRules one = check_usual(); if (!rules(to, t->list.p[k], &one)) return false; }
            return true;
        case 2:
            c->has_room = true;
            if (!fields(to, t, "Room", (const char *const[]){"min", "max"}, 2, room, c->room, &seen)) return false;
            if (seen == 3) return true;
            if (t->kind == TOML_LIST) return no(to, t, jot_fmt(to->m, "invalid length %d, expected struct Room with 2 elements", (int)(seen & 1)));
            return no(to, t, jot_fmt(to->m, "missing field `%s`", seen & 1 ? "max" : "min"));
        case 5: return look(to, t, &c->look);
        case 4: return fields(to, t, "Generate", (const char *const[]){"command", "name", "licence", "seconds", "seeds"}, 5, generate, &c->generate, &seen);
        default: return fields(to, t, "LayoutRules", (const char *const[]){"embed", "gap"}, 2, layout, c, &seen);
    }
}
const char *check_config(Mem *m, Text in, CheckConfig *out) {
    // The words for what is wrong are put together letter by letter, and so of letters only.
    if (utf8_good((const uint8_t *)in.p, in.n) != in.n) return "stream did not contain valid UTF-8";
    TomlWrong w = {0};
    To to = {m, &w};
    uint32_t seen = 0;
    *out = check_plain();
    Toml *t = toml_read(m, in, &w);
    if (!w.is) fields(&to, t, "Config", (const char *const[]){"defaults", "class", "room", "layout", "generate", "look"}, 6, part, out, &seen);
    if (w.is) return jot_fmt(m, "art.toml: %s", toml_said(m, in, &w));
    // A class starts from [defaults] for what it leaves out.
    for (size_t i = 0; i < t->pairs.n; i++) if (jot_alike(t->pairs.p[i].key, jot_t("class"))) for (size_t k = 0; k < t->pairs.p[i].is->list.n; k++) {
        CheckRules one = out->defaults;
        const Toml *c = t->pairs.p[i].is->list.p[k];
        if (c->kind == TOML_TABLE) rules(&to, c, &one);
        PUSH(m, out->classes, one);
    }
    return NULL;
}

static Tree *all_of(Mem *m, const Words *w) { Tree *l = jot_list(m); for (size_t i = 0; i < w->n; i++) jot_push(m, l, jot_words(m, jot_t(w->p[i]))); return l; }
Tree *check_rules_tree(Mem *m, const CheckRules *r) {
    Tree *o = jot_object(m);
    jot_set(m, o, "match", all_of(m, &r->matches));
    jot_set(m, o, "name", jot_words(m, jot_t(r->name)));
    jot_set(m, o, "budget", jot_whole(m, (int64_t)r->budget));
    jot_set(m, o, "max_materials", jot_whole(m, (int64_t)r->max_materials));
    jot_set(m, o, "max_hull_verts", jot_whole(m, (int64_t)r->max_hull_verts));
    jot_set(m, o, "closed", jot_bool(m, r->closed));
    jot_set(m, o, "size_min", jot_reals32(m, r->size_min, 3));
    jot_set(m, o, "size_max", jot_reals32(m, r->size_max, 3));
    jot_set(m, o, "pivot", jot_words(m, jot_t(r->pivot)));
    jot_set(m, o, "name_prefix", jot_words(m, jot_t(r->name_prefix)));
    jot_set(m, o, "collision", jot_words(m, jot_t(r->collision)));
    jot_set(m, o, "texel", jot_real32(m, r->texel));
    jot_set(m, o, "texels", jot_reals32(m, r->texels, 2));
    jot_set(m, o, "texture_max", jot_whole(m, r->texture_max));
    jot_set(m, o, "texture_mb", jot_real32(m, r->texture_mb));
    if (r->has_close) jot_set(m, o, "close", jot_bool(m, r->close));
    return o;
}
const char *check_look(Mem *m, Text toml) { CheckConfig c; return check_config(m, toml, &c) ? NULL : c.look; }
/// All that was read of one, or why it is none.
Tree *check_config_said(Mem *m, Text toml);
Tree *check_config_said(Mem *m, Text toml) {
    CheckConfig c;
    const char *why = check_config(m, toml, &c);
    if (why) return jot_words(m, jot_t(why));
    Tree *o = jot_object(m), *l = jot_list(m), *r = jot_null(m), *y = jot_object(m);
    for (size_t i = 0; i < c.classes.n; i++) jot_push(m, l, check_rules_tree(m, &c.classes.p[i]));
    if (c.has_room) { r = jot_object(m); jot_set(m, r, "min", jot_reals32(m, c.room[0].c, 3)); jot_set(m, r, "max", jot_reals32(m, c.room[1].c, 3)); }
    jot_set(m, y, "embed", all_of(m, &c.embed));
    jot_set(m, y, "gap", c.has_gap ? jot_real32(m, c.gap) : jot_null(m));
    jot_set(m, o, "defaults", check_rules_tree(m, &c.defaults));
    jot_set(m, o, "class", l);
    jot_set(m, o, "room", r);
    jot_set(m, o, "layout", y);
    return o;
}
