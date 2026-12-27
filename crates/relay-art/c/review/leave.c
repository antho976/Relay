// See leave.h.
#include "review/leave.h"
#include "ask/look.h"
#include "render/opts.h"
#include <strings.h>

static Text text_of(const char *s) { return (Text){s, strlen(s)}; }
/// Of a word: what is not ASCII is taken for a letter.
static bool letter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || (c & 0x80); }
static bool space(char c) { return c == ' ' || (c >= '\t' && c <= '\r'); }
/// Whether `t` is one of the words between spaces in `all`.
static bool among_(const char *all, Text t) {
    for (const char *p = all; *p; ) { size_t n = strcspn(p, " "); if (n == t.n && !memcmp(p, t.p, n)) return true; p += n; p += *p == ' '; }
    return false;
}
/// Words that say nothing about the model: a reason made only of these is none.
static const char EMPTY[] = "a accept accepted all already an and any anyway are as asked at be because been but by can check checks do does done enough error errors "
    "export exported exporting fail failed failing fails false fine finding first fix fixed for force forced go good have i ignore ignored in intended is issue it its just "
    "known later matter matters me minor my n na needed needs no none not now of ok okay on one only please positive problem reason required same skip small so some still "
    "temporary test testing that the them then there these this those to todo true tbd understood user want warning was we well whatever why will with x yes yet";
bool leave_nothing(Mem *m, Star *s, const char *why) {
    LIST(Text, Texts);
    Texts own = {0};
    size_t spaced = 0;
    for (const char *p = why; *p; ) { while (space(*p)) p++; if (!*p) break; spaced++; while (*p && !space(*p)) p++; }
    if (spaced < 4) return true;
    for (const char *p = why; *p; ) {
        size_t n = 0, k = 0;
        while (p[n] && letter(p[n])) n++;
        if (!n) { p++; continue; }
        Text w = star_lower(s, (Text){p, n});
        p += n;
        if (w.n < 2 || among_(EMPTY, w)) continue;
        while (k < own.n && (own.p[k].n != w.n || memcmp(own.p[k].p, w.p, w.n))) k++;
        if (k == own.n) PUSH(m, own, w);
    }
    return own.n < 2;
}
/// What a text under a key says, without the spaces round it; NULL for none.
static const char *said(Mem *m, const Json *a, const char *k) {
    const Json *j = json_get(a, k);
    if (!j || j->kind != JSON_TEXT) return NULL;
    const char *p = j->text;
    size_t n = j->n;
    while (n && space(*p)) { p++; n--; }
    while (n && space(p[n - 1])) n--;
    return n ? ask_say(m, "%.*s", (int)n, p) : NULL;
}
static const char HOW[] = "accept is a list: [{\"check\": \"poke\", \"of\": \"Robe\", \"why\": \"...\"}]";
static const char *quoted(Mem *m, Star *s, Text t) { Text q = opts_quoted(s, t); return ask_say(m, "%.*s", (int)q.n, q.p); }
bool leave_read(Mem *m, Star *s, const Json *req, Leaves *out, const char **why) {
    const Json *a = json_get(req, "accept");
    *out = (Leaves){0};
    if (!a || a->kind == JSON_NULL) return true;
    if (a->kind != JSON_LIST && a->kind != JSON_OBJECT) { *why = HOW; return false; }
    for (size_t i = 0; i < (a->kind == JSON_LIST ? a->n : 1); i++) {
        const Json *x = a->kind == JSON_LIST ? &a->list[i] : a;
        if (x->kind == JSON_OBJECT) for (size_t k = 0; k < x->n; k++) {
            Text key = {x->pairs[k].key, x->pairs[k].len};
            if (!among_("check of why", key)) { *why = ask_say(m, "accept has no %s; %s", quoted(m, s, key), HOW); return false; }
        }
        Leave l = {said(m, x, "check"), said(m, x, "of"), said(m, x, "why")};
        if (!l.check) { *why = ask_say(m, "each accept names its check; %s", HOW); return false; }
        if (!l.why) l.why = "";
        if (leave_nothing(m, s, l.why)) { *why = ask_say(m, "accept %s: why %s is no reason. Say what a player will see of it and why it may stay so, in a sentence: the film and your report repeat it", l.check, quoted(m, s, text_of(l.why))); return false; }
        PUSH(m, *out, l);
    }
    return true;
}
bool leave_stands(const Leaves *all, const char *name, const char *check, const char *part, const char *text) {
    for (size_t i = 0; i < all->n; i++) {
        const Leave *a = &all->p[i];
        if (strcmp(a->check, check)) continue;
        if (!a->of || !strcasecmp(a->of, name) || !strcasecmp(a->of, part)) return true;
        // Of a model's place its spaces may be strokes.
        size_t n = strlen(name), k = 0;
        while (k < n && a->of[k] && (name[k] == ' ' ? a->of[k] == '/' : !strncasecmp(&name[k], &a->of[k], 1))) k++;
        if (k == n && !a->of[k]) return true;
        for (const char *p = text; ; ) {
            size_t w = 0;
            while (p[w] && (letter(p[w]) || p[w] == '_')) w++;
            if (w == strlen(a->of) && !strncasecmp(p, a->of, w)) return true;
            if (!p[w]) break;
            p += w + 1;
        }
    }
    return false;
}
