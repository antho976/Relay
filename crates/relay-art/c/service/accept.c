// A model goes out with a check that fails only when the export names that problem and says why it may stay: src/accept.rs. What was accepted
// stands in the manifest and in `.relay-art/accepted.json` of the worktree, where `ue_film` finds it, until an export passes that check.
#include "service/in.h"
#include <unistd.h>
#include <errno.h>

#define RECORD ".relay-art/accepted.json"
static const char *word(Mem *m, const Tree *t, const char *or) { Text w; return tree_word(t, &w) ? tree_word_of(m, w) : or; }

void fault_in(Mem *m, const char *name, const char *clip, const Tree *found, Faults *out) {
    for (size_t i = 0; found->kind == JSON_LIST && i < found->n; i++) if (tree_is(tree_get(found->p[i].is, "severity"), "error")) PUSH(m, *out, (Fault){name, clip, found->p[i].is});
}
static unsigned seen(const Fault *f) { Text t; return check_seen(tree_word(tree_get(f->found, "check"), &t) ? t : tree_t("")); }
/// What a viewer sees first; what is alike stays in its order.
void fault_worst_first(Mem *m, Faults *l) {
    Faults o = {0};
    for (unsigned k = 0; k < 4; k++) for (size_t i = 0; i < l->n; i++) if ((seen(&l->p[i]) < 3 ? seen(&l->p[i]) : 3) == k) PUSH(m, o, l->p[i]);
    *l = o;
}
static const char *place_of(Mem *m, const Fault *f) { return f->clip ? tree_fmt(m, "%s %s", f->name, f->clip) : f->name; }
const char *fault_line(Mem *m, const Fault *f) { return tree_fmt(m, "%s: %s: %s", place_of(m, f), word(m, tree_get(f->found, "check"), ""), word(m, tree_get(f->found, "message"), "")); }

static bool same(Text a, const char *b) { return a.n == strlen(b) && (!a.n || !strncasecmp(a.p, b, a.n)); }
/// Whether a letter or digit of any script stands at `at`, `k` bytes long.
static bool lettered(Text t, size_t at, size_t k) { return at < t.n && star_plain_name((Text){t.p + at, k}, ""); }
/// Whether `of` means this one: the model, the clip, or a word its message names (a material, a bone).
static bool is(Mem *m, const Fault *f, const char *of) {
    if (same(tree_t(f->name), of) || (f->clip && same(tree_t(f->clip), of)) || same(tree_t(place_of(m, f)), of)) return true;
    char *slashed = (char *)(uintptr_t)tree_word_of(m, tree_t(place_of(m, f)));
    for (char *p = slashed; *p; p++) if (*p == ' ') *p = '/';
    if (same(tree_t(slashed), of)) return true;
    const Tree *l = tree_get(f->found, "of");
    Text t;
    for (size_t i = 0; l->kind == JSON_LIST && i < l->n; i++) if (tree_word(l->p[i].is, &t) && same(t, of)) return true;
    if (!tree_word(tree_get(f->found, "message"), &t)) return false;
    size_t from = 0, k;
    for (size_t at = 0; at <= t.n; at += k) {
        k = 1;
        uint32_t c = at < t.n ? tree_letter(t, at, &k) : ' ';
        if (c == '_' || lettered(t, at, k)) continue;
        if (same((Text){t.p + from, at - from}, of)) return true;
        from = at + k;
    }
    return false;
}
static Tree *said(Mem *m, const Fault *f) {
    Tree *v = tree_object(m);
    tree_set(m, v, "name", tree_words(m, tree_t(f->name)));
    if (f->clip) tree_set(m, v, "clip", tree_words(m, tree_t(f->clip)));
    tree_set(m, v, "check", tree_copy(m, tree_get(f->found, "check")));
    tree_set(m, v, "says", tree_copy(m, tree_get(f->found, "message")));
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
    Text t = tree_t(why);
    size_t words = 0, from = 0, k;
    bool in = false;
    Words had = {0};
    for (size_t at = 0; at <= t.n; at += k) {
        k = 1;
        uint32_t c = at < t.n ? tree_letter(t, at, &k) : ' ';
        bool white = tree_white(c);
        words += !white && !in;
        in = !white;
        if (lettered(t, at, k)) continue;
        const char *w = tree_word_of(m, star_lower(s, (Text){t.p + from, at - from}));
        from = at + k;
        bool empty = strlen(w) < 2;
        for (size_t i = 0; i < sizeof EMPTY / sizeof *EMPTY; i++) empty |= !strcmp(EMPTY[i], w);
        if (!empty && !ask_among(&had, w)) PUSH(m, had, w);
    }
    return words < 4 || had.n < 2;
}
static const char *text_of(Mem *m, const Tree *a, const char *key) { Text t; if (!tree_word(tree_get(a, key), &t)) return NULL; t = tree_trim(t); return t.n ? tree_word_of(m, t) : NULL; }
bool fault_accepts(Ask *a, Accepts *out) {
#define HOW "accept is a list: [{\"check\": \"poke\", \"of\": \"Robe\", \"why\": \"...\"}]"
    Mem *m = a->m;
    const Tree *l = tree_get(a->req, "accept");
    *out = (Accepts){0};
    if (tree_none(l)) return true;
    if (l->kind != JSON_LIST && l->kind != JSON_OBJECT) return WRONG(a, HOW);
    for (size_t i = 0; i < (l->kind == JSON_LIST ? l->n : 1); i++) {
        const Tree *one = l->kind == JSON_LIST ? l->p[i].is : l;
        for (size_t k = 0; one->kind == JSON_OBJECT && k < one->n; k++) {
            Text key = one->p[k].key;
            if (!recipe_is(key, "check") && !recipe_is(key, "of") && !recipe_is(key, "why")) return WRONG(a, "accept has no %s; %s", tree_quoted(m, key), HOW);
        }
        Accept x = {text_of(m, one, "check"), text_of(m, one, "of"), text_of(m, one, "why")};
        if (!x.check) return WRONG(a, "each accept names its check; %s", HOW);
        if (!x.why) x.why = "";
        if (says_nothing(m, x.why)) return WRONG(a, "accept %s: why %s is no reason. Say what a player will see of it and why it may stay so, in a sentence: the film and your report repeat it", x.check, tree_quoted(m, tree_t(x.why)));
        PUSH(m, *out, x);
    }
    return true;
}

static size_t count(const Faults *l, const char *check) { size_t n = 0; for (size_t i = 0; i < l->n; i++) n += tree_is(tree_get(l->p[i].found, "check"), check); return n; }
/// Without `of` it is clear which one is meant only when that check fails once.
static bool meant(Mem *m, const Faults *all, const Accept *a, const Fault *f) { return tree_is(tree_get(f->found, "check"), a->check) && (a->of ? is(m, f, a->of) : count(all, a->check) == 1); }
Sifted fault_sift(Mem *m, Faults all, const Accepts *by) {
    Sifted o = {0};
    fault_worst_first(m, &all);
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
        const char *which = a->of ? tree_fmt(m, " of %s", a->of) : "";
        size_t n = count(&all, a->check);
        PUSH(m, o.unused, !n ? tree_fmt(m, "%s%s: that check does not fail here", a->check, which)
            : !a->of ? tree_fmt(m, "%s: it fails in %zu places, so say which with of (a model, a clip, a material)", a->check, n) : tree_fmt(m, "%s%s: it fails, but not there", a->check, which));
    }
    return o;
}
/// The refusal: only what is left, the most visible first, each with the way to mend it.
Tree *fault_refusal(Mem *m, const Sifted *s, bool force) {
    size_t n = s->left.n;
    const Fault *first = &AT(s->left, 0);
    Tree *such = tree_object(m), *failed = tree_list(m);
    tree_set(m, such, "check", tree_words(m, tree_t(word(m, tree_get(first->found, "check"), ""))));
    tree_set(m, such, "of", tree_words(m, tree_t(word(m, tree_at(tree_get(first->found, "of"), 0), first->clip ? first->clip : first->name))));
    tree_set(m, such, "why", tree_words(m, tree_t("what a player sees of it, and why it may stay")));
    Tree *v = service_fail(m, "%s%zu %s, so nothing was written. Mend %s. One that may stay is named with its reason, accept=[%s], and is repeated by ue_film", force ? "force no longer waives checks. " : "", n, n == 1 ? "check fails" : "checks fail",
        n == 1 ? "it" : "them", tree_word_of(m, tree_text(m, such, false)));
    for (size_t i = 0; i < n; i++) {
        const Fault *f = &s->left.p[i];
        Tree *o = said(m, f);
        for (int k = 0; k < 2; k++) { const char *key = k ? "at" : "fix"; const Tree *x = tree_get(f->found, key); if (!tree_none(x)) tree_set(m, o, key, tree_copy(m, x)); }
        tree_push(m, failed, o);
    }
    tree_set(m, v, "failed", failed);
    if (s->unused.n) { Tree *l = tree_list(m); for (size_t i = 0; i < s->unused.n; i++) tree_push(m, l, tree_words(m, tree_t(s->unused.p[i]))); tree_set(m, v, "accept_met_nothing", l); }
    return v;
}
static Tree *entry(Mem *m, const Taken *t) {
    Tree *v = said(m, &t->is);
    const Tree *of = tree_get(t->is.found, "of");
    if (!tree_none(of)) tree_set(m, v, "of", tree_copy(m, of));
    tree_set(m, v, "why", tree_words(m, tree_t(t->why)));
    return v;
}
Tree *fault_accepted(Mem *m, const Sifted *s, const char *name) {
    Tree *l = tree_list(m);
    for (size_t i = 0; i < s->taken.n; i++) if (!strcmp(s->taken.p[i].is.name, name)) { Tree *e = entry(m, &s->taken.p[i]); tree_drop(e, "name"); tree_push(m, l, e); }
    return l->n ? l : NULL;
}
Tree *fault_record(Ask *a, const char *recipe, const Words *made, bool whole, const Sifted *now) {
    Mem *m = a->m;
    const char *path = service_inside(m, a->root, tree_t(RECORD), &a->wrong), *why = NULL;
    if (!path) return NULL;
    Tree *passes = tree_list(m), *all = tree_list(m), *fresh = tree_list(m), *none = tree_list(m);
    const Tree *before = none;
    Bytes b;
    JsonWrong w;
    // Two exports of one daemon at once: the second reads what the first wrote.
    pthread_mutex_lock(&a->s->records);
    if (!service_read(m, path, false, &b)) { const Tree *v = tree_read(m, (Text){(const char *)b.p, b.n}, &w); if (v && tree_get(v, "accepted")->kind == JSON_LIST) before = tree_get(v, "accepted"); }
    for (size_t i = 0; i < now->taken.n; i++) { Tree *e = entry(m, &now->taken.p[i]); tree_set(m, e, "recipe", tree_words(m, tree_t(recipe))); tree_push(m, fresh, e); }
    for (size_t i = 0; i < before->n; i++) {
        const Tree *e = before->p[i].is;
        Text name;
        bool own = false, still = false;
        if (tree_word(tree_get(e, "name"), &name)) for (size_t k = 0; k < made->n; k++) own |= recipe_is(name, made->p[k]);
        for (size_t k = 0; k < fresh->n; k++) { const Tree *f = fresh->p[k].is; still |= tree_same(tree_get(f, "name"), tree_get(e, "name")) && tree_same(tree_get(f, "clip"), tree_get(e, "clip")) && tree_same(tree_get(f, "check"), tree_get(e, "check")); }
        if (own && !still) { const char *clip = word(m, tree_get(e, "clip"), NULL); tree_push(m, passes, tree_say(m, "%s%s%s: %s", word(m, tree_get(e, "name"), ""), clip ? " " : "", clip ? clip : "", word(m, tree_get(e, "check"), ""))); }
        if (!own && !(whole && tree_is(tree_get(e, "recipe"), recipe))) tree_push(m, all, tree_copy(m, e));
    }
    for (size_t i = 0; i < fresh->n; i++) tree_push(m, all, fresh->p[i].is);
    if (!tree_same(all, before)) {
        if (!all->n) { if (unlink(path)) why = service_os(m, errno); }
        else { Tree *v = tree_object(m); tree_set(m, v, "accepted", all); Text t = tree_text(m, v, true); why = service_write(m, path, t.p, t.n); }
    }
    pthread_mutex_unlock(&a->s->records);
    return why ? WRONG(a, "%s: %s", RECORD, why) : passes;
}
