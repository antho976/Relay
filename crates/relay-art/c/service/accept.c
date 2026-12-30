// A model goes out with a check that fails only when the export names that problem and says why it may stay: src/accept.rs. What was accepted
// stands in the manifest and in `.relay-art/accepted.json` of the worktree, where `ue_film` finds it, until an export passes that check.
#include "service/in.h"
#include <unistd.h>
#include <errno.h>

#define RECORD ".relay-art/accepted.json"
static const char *word(Mem *m, const Tree *t, const char *or) { Text w; return jot_word(t, &w) ? jot_word_of(m, w) : or; }

void flaw_in(Mem *m, const char *name, const char *clip, const Tree *found, Flaws *out) {
    for (size_t i = 0; found->kind == JSON_LIST && i < found->n; i++) if (jot_is(jot_get(found->p[i].is, "severity"), "error")) PUSH(m, *out, (Flaw){name, clip, found->p[i].is, NULL});
}
static unsigned seen(const Flaw *f) { Text t; return check_seen(jot_word(jot_get(f->found, "check"), &t) ? t : jot_t("")); }
/// What a viewer sees first; what is alike stays in its order.
void flaw_worst_first(Mem *m, Flaws *l) {
    Flaws o = {0};
    for (unsigned k = 0; k < 4; k++) for (size_t i = 0; i < l->n; i++) if ((seen(&l->p[i]) < 3 ? seen(&l->p[i]) : 3) == k) PUSH(m, o, l->p[i]);
    *l = o;
}
static const char *place_of(Mem *m, const Flaw *f) { return f->clip ? jot_fmt(m, "%s %s", f->name, f->clip) : f->name; }
const char *flaw_line(Mem *m, const Flaw *f) { return jot_fmt(m, "%s: %s: %s", place_of(m, f), word(m, jot_get(f->found, "check"), ""), word(m, jot_get(f->found, "message"), "")); }

static bool same(Text a, const char *b) { return a.n == strlen(b) && (!a.n || !strncasecmp(a.p, b, a.n)); }
/// Whether a letter or digit of any script stands at `at`, `k` bytes long.
static bool lettered(Text t, size_t at, size_t k) { return at < t.n && star_plain_name((Text){t.p + at, k}, ""); }
/// Whether `of` means this one: the model, the clip, or a word its message names (a material, a bone).
static bool is(Mem *m, const Flaw *f, const char *of) {
    // What may stay on the whole one may stay on its states.
    if (same(jot_t(f->name), of) || (f->whole && same(jot_t(f->whole), of)) || (f->clip && same(jot_t(f->clip), of)) || same(jot_t(place_of(m, f)), of)) return true;
    char *slashed = (char *)(uintptr_t)jot_word_of(m, jot_t(place_of(m, f)));
    for (char *p = slashed; *p; p++) if (*p == ' ') *p = '/';
    if (same(jot_t(slashed), of)) return true;
    const Tree *l = jot_get(f->found, "of");
    Text t;
    for (size_t i = 0; l->kind == JSON_LIST && i < l->n; i++) if (jot_word(l->p[i].is, &t) && same(t, of)) return true;
    if (!jot_word(jot_get(f->found, "message"), &t)) return false;
    size_t from = 0, k;
    for (size_t at = 0; at <= t.n; at += k) {
        k = 1;
        uint32_t c = at < t.n ? jot_letter(t, at, &k) : ' ';
        if (c == '_' || lettered(t, at, k)) continue;
        if (same((Text){t.p + from, at - from}, of)) return true;
        from = at + k;
    }
    return false;
}
static Tree *said(Mem *m, const Flaw *f) {
    Tree *v = jot_object(m);
    jot_set(m, v, "name", jot_words(m, jot_t(f->name)));
    if (f->clip) jot_set(m, v, "clip", jot_words(m, jot_t(f->clip)));
    jot_set(m, v, "check", jot_copy(m, jot_get(f->found, "check")));
    jot_set(m, v, "says", jot_copy(m, jot_get(f->found, "message")));
    return v;
}

/// Words that say nothing about the model: a reason made only of these is none.
static const char *const EMPTY[] = {"a", "accept", "accepted", "all", "already", "an", "and", "any", "anyway", "are", "as", "asked", "at", "be", "because", "been", "but", "by", "can", "check", "checks", "do", "does", "done", "enough", "error", "errors",
    "export", "exported", "exporting", "fail", "failed", "failing", "fails", "false", "fine", "finding", "first", "fix", "fixed", "for", "force", "forced", "go", "good", "have", "i", "ignore", "ignored", "in", "intended", "is", "issue", "it", "its", "just",
    "known", "later", "matter", "matters", "me", "minor", "my", "n", "na", "needed", "needs", "no", "none", "not", "now", "of", "ok", "okay", "on", "one", "only", "please", "positive", "problem", "reason", "required", "same", "skip", "small", "so", "some", "still",
    "temporary", "test", "testing", "that", "the", "them", "then", "there", "these", "this", "those", "to", "todo", "true", "tbd", "understood", "user", "want", "warning", "was", "we", "well", "whatever", "why", "will", "with", "x", "yes", "yet"};
static bool says_nothing(Mem *m, const char *why) {
    StarRules rules = star_rules();
    Star *s = star_open(m, &rules);
    Text t = jot_t(why);
    size_t words = 0, from = 0, k;
    bool in = false;
    Words had = {0};
    for (size_t at = 0; at <= t.n; at += k) {
        k = 1;
        uint32_t c = at < t.n ? jot_letter(t, at, &k) : ' ';
        bool white = jot_white(c);
        words += !white && !in;
        in = !white;
        if (lettered(t, at, k)) continue;
        const char *w = jot_word_of(m, star_lower(s, (Text){t.p + from, at - from}));
        from = at + k;
        bool empty = strlen(w) < 2;
        for (size_t i = 0; i < sizeof EMPTY / sizeof *EMPTY; i++) empty |= !strcmp(EMPTY[i], w);
        if (!empty && !duty_among(&had, w)) PUSH(m, had, w);
    }
    return words < 4 || had.n < 2;
}
static const char *text_of(Mem *m, const Tree *a, const char *key) { Text t; if (!jot_word(jot_get(a, key), &t)) return NULL; t = jot_trim(t); return t.n ? jot_word_of(m, t) : NULL; }
bool flaw_accepts(Duty *a, Accepts *out) {
#define HOW "accept is a list: [{\"check\": \"poke\", \"of\": \"Robe\", \"why\": \"...\"}]"
    Mem *m = a->m;
    const Tree *l = jot_get(a->req, "accept");
    *out = (Accepts){0};
    if (jot_none(l)) return true;
    if (l->kind != JSON_LIST && l->kind != JSON_OBJECT) return WRONG(a, HOW);
    for (size_t i = 0; i < (l->kind == JSON_LIST ? l->n : 1); i++) {
        const Tree *one = l->kind == JSON_LIST ? l->p[i].is : l;
        for (size_t k = 0; one->kind == JSON_OBJECT && k < one->n; k++) {
            Text key = one->p[k].key;
            if (!recipe_is(key, "check") && !recipe_is(key, "of") && !recipe_is(key, "why")) return WRONG(a, "accept has no %s; %s", jot_quoted(m, key), HOW);
        }
        Accept x = {text_of(m, one, "check"), text_of(m, one, "of"), text_of(m, one, "why")};
        if (!x.check) return WRONG(a, "each accept names its check; %s", HOW);
        if (!x.why) x.why = "";
        if (says_nothing(m, x.why)) return WRONG(a, "accept %s: why %s is no reason: four words or more, two of them about this model. Say what a player will see of it and why it may stay so, \"the back lies against the wall, nobody sees its open edge\"; the film and your report repeat it. Unfinished work needs no export: view and build show it", x.check, jot_quoted(m, jot_t(x.why)));
        PUSH(m, *out, x);
    }
    return true;
}

static size_t count(const Flaws *l, const char *check) { size_t n = 0; for (size_t i = 0; i < l->n; i++) n += jot_is(jot_get(l->p[i].found, "check"), check); return n; }
/// Without `of` it is clear which one is meant only when that check fails once.
static bool meant(Mem *m, const Flaws *all, const Accept *a, const Flaw *f) { return jot_is(jot_get(f->found, "check"), a->check) && (a->of ? is(m, f, a->of) : count(all, a->check) == 1); }
Sifted flaw_sift(Mem *m, Flaws all, const Accepts *by) {
    Sifted o = {0};
    flaw_worst_first(m, &all);
    for (size_t i = 0; i < all.n; i++) {
        size_t k = 0;
        while (k < by->n && !meant(m, &all, &by->p[k], &all.p[i])) k++;
        if (k < by->n) PUSH(m, o.taken, (Taken){all.p[i], by->p[k].why}); else PUSH(m, o.left, all.p[i]);
    }
    for (size_t k = 0; k < by->n; k++) {
        const Accept *a = &by->p[k];
        bool any = false;
        for (size_t i = 0; i < all.n; i++) any |= meant(m, &all, a, &all.p[i]);
        if (any) continue;
        const char *which = a->of ? jot_fmt(m, " of %s", a->of) : "";
        size_t n = count(&all, a->check);
        PUSH(m, o.unused, !n ? jot_fmt(m, "%s%s: that check does not fail here", a->check, which)
            : !a->of ? jot_fmt(m, "%s: it fails in %zu places, so say which with of (a model, a clip, a material)", a->check, n) : jot_fmt(m, "%s%s: it fails, but not there", a->check, which));
    }
    return o;
}
/// The refusal: only what is left, the most visible first, each with the way to mend it.
Tree *flaw_refusal(Mem *m, const Sifted *s, bool force) {
    size_t n = s->left.n;
    const Flaw *first = &AT(s->left, 0);
    Tree *such = jot_object(m), *failed = jot_list(m);
    jot_set(m, such, "check", jot_words(m, jot_t(word(m, jot_get(first->found, "check"), ""))));
    jot_set(m, such, "of", jot_words(m, jot_t(word(m, jot_at(jot_get(first->found, "of"), 0), first->clip ? first->clip : first->name))));
    jot_set(m, such, "why", jot_words(m, jot_t("what a player sees of it, and why it may stay")));
    Tree *v = service_fail(m, "%s%zu %s, so nothing was written. Mend %s. One that may stay is named with its reason, accept=[%s], and is repeated by ue_film", force ? "force no longer waives checks. " : "", n, n == 1 ? "check fails" : "checks fail",
        n == 1 ? "it" : "them", jot_word_of(m, jot_text(m, such, false)));
    for (size_t i = 0; i < n; i++) {
        const Flaw *f = &s->left.p[i];
        Tree *o = said(m, f);
        for (int k = 0; k < 2; k++) { const char *key = k ? "at" : "fix"; const Tree *x = jot_get(f->found, key); if (!jot_none(x)) jot_set(m, o, key, jot_copy(m, x)); }
        jot_push(m, failed, o);
    }
    jot_set(m, v, "failed", failed);
    if (s->unused.n) { Tree *l = jot_list(m); for (size_t i = 0; i < s->unused.n; i++) jot_push(m, l, jot_words(m, jot_t(s->unused.p[i]))); jot_set(m, v, "accept_met_nothing", l); }
    return v;
}
static Tree *entry(Mem *m, const Taken *t) {
    Tree *v = said(m, &t->is);
    const Tree *of = jot_get(t->is.found, "of");
    if (!jot_none(of)) jot_set(m, v, "of", jot_copy(m, of));
    jot_set(m, v, "why", jot_words(m, jot_t(t->why)));
    return v;
}
Tree *flaw_accepted(Mem *m, const Sifted *s, const char *name) {
    Tree *l = jot_list(m);
    for (size_t i = 0; i < s->taken.n; i++) if (!strcmp(s->taken.p[i].is.name, name)) { Tree *e = entry(m, &s->taken.p[i]); jot_drop(e, "name"); jot_push(m, l, e); }
    return l->n ? l : NULL;
}
Tree *flaw_record(Duty *a, const char *recipe, const Words *made, bool whole, const Sifted *now) {
    Mem *m = a->m;
    const char *path = service_inside(m, a->root, jot_t(RECORD), &a->wrong), *why = NULL;
    if (!path) return NULL;
    Tree *passes = jot_list(m), *all = jot_list(m), *fresh = jot_list(m), *none = jot_list(m);
    const Tree *before = none;
    Bytes b;
    JsonWrong w;
    // Two exports at once: the second reads what the first wrote.
    int held;
    bool is;
    if (!duty_alone(a, SERVICE_RECORDS, RECORD, &held)) return NULL;
    why = service_read_if(m, path, false, &b, &is);
    if (is) {
        const Tree *v = why ? NULL : jot_read(m, (Text){(const char *)b.p, b.n}, &w);
        // One that cannot be read holds the reasons somebody gave: it is not written over.
        if (!v || v->kind != JSON_OBJECT) { duty_alone_done(a, SERVICE_RECORDS, held); return WRONG(a, "%s cannot be read any more, so nothing is written over it: mend it by hand, or move it away to begin a new one", RECORD); }
        if (jot_get(v, "accepted")->kind == JSON_LIST) before = jot_get(v, "accepted");
    }
    for (size_t i = 0; i < now->taken.n; i++) { Tree *e = entry(m, &now->taken.p[i]); jot_set(m, e, "recipe", jot_words(m, jot_t(recipe))); jot_push(m, fresh, e); }
    for (size_t i = 0; i < before->n; i++) {
        const Tree *e = before->p[i].is;
        Text name;
        bool own = false, still = false;
        if (jot_word(jot_get(e, "name"), &name)) for (size_t k = 0; k < made->n; k++) own |= recipe_is(name, made->p[k]);
        for (size_t k = 0; k < fresh->n; k++) { const Tree *f = fresh->p[k].is; still |= jot_same(jot_get(f, "name"), jot_get(e, "name")) && jot_same(jot_get(f, "clip"), jot_get(e, "clip")) && jot_same(jot_get(f, "check"), jot_get(e, "check")); }
        if (own && !still) { const char *clip = word(m, jot_get(e, "clip"), NULL); jot_push(m, passes, jot_say(m, "%s%s%s: %s", word(m, jot_get(e, "name"), ""), clip ? " " : "", clip ? clip : "", word(m, jot_get(e, "check"), ""))); }
        if (!own && !(whole && jot_is(jot_get(e, "recipe"), recipe))) jot_push(m, all, jot_copy(m, e));
    }
    for (size_t i = 0; i < fresh->n; i++) jot_push(m, all, fresh->p[i].is);
    if (!jot_same(all, before)) {
        if (!all->n) { if (unlink(path)) why = service_os(m, errno); }
        else { Tree *v = jot_object(m); jot_set(m, v, "accepted", all); Text t = jot_text(m, v, true); why = service_write(m, path, t.p, t.n); }
    }
    duty_alone_done(a, SERVICE_RECORDS, held);
    return why ? WRONG(a, "%s: %s", RECORD, why) : passes;
}
