// A recipe's assets made, each with all that is said of it (built.h): `Engine::make` and `recipe` of src/engine.rs.
#include "built/built.h"
#include <unistd.h>

static bool told(Mem *m, MakeWrong *w, RSpan at, const char *message) { return make_wrong(m, w, at, message); }
bool built_read(MakeTool *t, Mem *m, const char *file, const char *text, size_t n, BuiltRecipe *out, MakeWrong *wrong) {
    CallWrong w = {0};
    StarRules rules = star_rules();
    rules.file = file;
    *out = (BuiltRecipe){.file = file, .text = {text, n}};
    if (!call_eval(m, &rules, text, n, &t->help, &out->said, &w)) {
        told(m, wrong, w.at, jot_word_of(m, w.message));
        if (w.fix.is) wrong->fix = jot_word_of(m, w.fix.v);
        return false;
    }
    out->recipe = &out->said.recipe;
    return true;
}
bool built_is_piece(const char *name, const char *of) {
    size_t n = strlen(of), k = 0;
    if (strncmp(name, of, n) || strncmp(name + n, "_S", 2)) return false;
    for (name += n + 2; *name; name++, k++) if (*name < '0' || *name > '9') return false;
    return k >= 2;
}

typedef struct { const RAssetRecipe *a; const Built *b; bool cached; double ms; Why why; RSpan at; } One;
LIST(One, Ones);
/// `kept`: only those that were kept are taken, the rest are left for a second time round, where nobody looks for them again.
typedef struct { MakeTool *t; Mem *m; MakeNeeds *needs; const BuiltHow *how; Ones *all; const Ids *which; bool kept; } Job1;
static void make_some(void *of, size_t from, size_t to) {
    Job1 *w = of;
    for (size_t k = from; k < to; k++) {
        One *o = &AT(*w->all, AT(*w->which, k));
        if (o->b || (w->kept && w->how && w->how->texels)) continue;
        if (w->how && w->how->go_on && !w->how->go_on(w->how->of)) { o->why = "it was stopped"; o->at = o->a->span; continue; }
        double begun = make_now();
        ShelfKey key = {{0}};
        Mem own, its;                   // `its`: what stays
        mem_open(&own);
        mem_open(&its);
        // What is kept is looked for first, in memory and on the shelf: nothing need be made, in whatever process.
        const BuiltHow *how = w->how;
        if (w->t->shelf.dir || (how && how->had)) {
            Bytes there;
            Built *b = NEW(&its, Built, {0});
            RStuffs stuffs = stuff_worn(&its, make_dressed_as(o->a), o->a->texture, &o->a->stuffs);
            built_key(&own, o->a, &w->needs->files, key.b);
            key = shelf_key_with(&key, stuffs.n ? "stuffs" : "", stuffs.n ? 6 : 0);
            for (size_t i = 0; i < stuffs.n; i++) { JsonOut j = json_out(&own, false); recipe_json(&j, recipe_way_RStuff(), &stuffs.p[i]); key = shelf_key_with(&key, j.to.p, j.to.n); }
            bool had = w->kept && how && how->had && how->had(how->of, &own, key.b, &there);
            if (w->kept && (had || (w->t->shelf.dir && shelf_get(&own, &w->t->shelf, "whole", &key, &there))) && built_back(&its, there.p, there.n, &stuffs, w->t->threads, b)) {
                o->b = b;
                o->cached = true;
                if (!had && how && how->keep) how->keep(how->of, key.b, &there);
            }
        }
        if (!o->b && !w->kept) {
            uint64_t said = how && how->begins ? how->begins(how->of, jot_word_of(&its, o->a->name)) : 0;
            o->b = built_asset(w->t, &its, o->a, w->needs, &o->at, &o->why);
            if (how && how->ends) how->ends(how->of, said);
            // Every call on the recipe wants it whole, a picture as well as a build: worth keeping sooner than a step of it.
            bool worth = w->t->shelf.dir && (make_now() - begun) * 1e3 >= w->t->shelf.worth / 5.;
            if (o->b && (worth || (how && how->keep))) {
                // Written once, as the shelf has it: what is kept is all of that but its head.
                Bytes all;
                shelf_begin(&own, &all, 0);
                const size_t head = all.n;
                built_write(&own, &all, o->b);
                if (how && how->keep) { const Bytes b = {all.p + head, all.n - head, all.n - head}; how->keep(how->of, key.b, &b); }
                if (worth) shelf_end(&own, &w->t->shelf, "whole", &key, &all);
            }
        }
        if (o->b && how && how->said_only) {
            Built *b = (Built *)(uintptr_t)o->b;
            b->glb = (Bytes){0};
            for (size_t i = 0; i < b->far.n; i++) b->far.p[i].glb = (Bytes){0};
            for (size_t i = 0; i < b->pieces.n; i++) ((Built *)(uintptr_t)b->pieces.p[i].is)->glb = (Bytes){0};
            MEM_SIFT(&its, MEM_ROOT(*o), MEM_ROOT(*b));
        }
        mem_over(w->m, &its);
        mem_close(&its);
        // A draft of it wears these pictures from now on, and is not laid out and painted anew on small ones (make/kept.c).
        if (o->b) make_sized_put(&w->t->shelf, o->a, &w->needs->files);
        mem_close(&own);
        o->ms += (make_now() - begun) * 1e3;
    }
}
/// One is wrong: the other assets nobody got to yet are tried too, only their shape, with no paint and no sparser ones, so that all mistakes there are
/// come at once. What took long of it lies on the shelf for when they are made. Each mistake once, by its line; none is begun
/// after ten seconds, for whoever waits to mend the first.
static const char *others(const Job1 *w, const One *first) {
    enum { MOST = 8 };
    const char *more = "";
    size_t n = 0, left = 0;
    RSpan told_[MOST] = {0};
    const double from = make_now();
    for (size_t i = 0; i < w->all->n; i++) {
        One *o = &AT(*w->all, i);
        if (o == first || o->b) continue;
        if (!o->why) {
            if (w->how && w->how->go_on && !w->how->go_on(w->how->of)) break;
            if (make_now() - from > 10.) continue;
            Mem own;
            mem_open(&own);
            RAssetRecipe a = *o->a;
            RDone d = *a.done;
            d.lods = (Reals){0};
            d.shatter = NULL;
            a.done = &d;
            a.texture = NULL;
            Why why = NULL;
            uint64_t said = w->how && w->how->begins ? w->how->begins(w->how->of, jot_word_of(w->m, a.name)) : 0;
            if (!built_asset(w->t, &own, &a, w->needs, &o->at, &why)) o->why = jot_word_of(w->m, jot_t(why));
            if (w->how && w->how->ends) w->how->ends(w->how->of, said);
            mem_close(&own);
        }
        bool old = !o->why || (o->at.line && o->at.line == first->at.line && o->at.col == first->at.col);
        for (size_t k = 0; k < n && !old; k++) old = o->at.line && told_[k].line == o->at.line && told_[k].col == o->at.col;
        if (old) continue;
        if (n == MOST) { left++; continue; }
        told_[n++] = o->at;
        if (!strncmp(o->why, "line ", 5)) { more = jot_fmt(w->m, "%s%s%s", more, n > 1 ? "; " : "", o->why); continue; }
        more = jot_fmt(w->m, "%s%s%s: %s", more, n > 1 ? "; " : "", o->at.line ? jot_fmt(w->m, "line %u", o->at.line) : jot_word_of(w->m, o->a->name), o->why);
    }
    return left ? jot_fmt(w->m, "%s; and %zu more", more, left) : more;
}
static const One *bad(const Ones *l) { for (size_t i = 0; i < l->n; i++) if (l->p[i].why) return &l->p[i]; return NULL; }

bool built_make(MakeTool *t, Mem *m, const BuiltRecipe *r, const char *root, const char *const *only, size_t many, const BuiltHow *how, BuiltOnes *out, MakeWrong *wrong) {
    MakeNeeds needs;
    Ones all = {0};
    Ids plain = {0}, painted = {0};
    RSpan at = {0};
    *out = (BuiltOnes){0};
    *wrong = (MakeWrong){0};
    // Whether an asset is painted may hang on the files it is made of.
    make_needs(&needs, t, t->threads);
    needs.texels = how ? how->texels : NULL;
    const RTextSpans *files = &r->recipe->files;
    RTextSpans there = {0};
    // The paint that is still to be made after these places need not be there yet.
    if (needs.texels) {
        for (size_t i = 0; i < files->n; i++) if (!root || !access(jot_fmt(m, "%s/%s", root, jot_word_of(m, recipe_file_path(files->p[i].a))), F_OK)) PUSH(m, there, files->p[i]);
        files = &there;
    }
    Why unread = make_files(t, m, root, files, &needs.files, &at);
    if (unread) { make_needs_done(&needs); return told(m, wrong, at, unread); }
    for (size_t i = 0; i < r->recipe->assets.n; i++) {
        const RAssetRecipe *a = &r->recipe->assets.p[i];
        const char *name = jot_word_of(m, a->name);
        bool is = !many;
        for (size_t k = 0; k < many; k++) is |= !strcmp(only[k], name) || built_is_piece(only[k], name);
        if (!a->done || !is) continue;
        // The recipe was read for this call, and is no one else's.
        unread = make_own(t, r->said.m, root, r->recipe, (RAssetRecipe *)(uintptr_t)a, &needs.files, &at);
        if (unread) { make_needs_done(&needs); return told(m, wrong, at, unread); }
        if (a->texture) PUSH(m, painted, (uint32_t)all.n); else PUSH(m, plain, (uint32_t)all.n);
        PUSH(m, all, (One){.a = a});
    }
    make_cloths(&needs, &r->said);
    Job1 job = {t, m, &needs, how, &all, &plain, true};
    if (t->shelf.dir || (how && how->had)) {
        Ids every = {0};
        for (size_t i = 0; i < all.n; i++) PUSH(m, every, (uint32_t)i);
        job.which = &every;
        share(every.n, 1, t->threads, make_some, &job);
        job.which = &plain;
    }
    job.kept = false;
    // Side by side where there are more of them than threads; a few are made one after another, each on all threads.
    // As many as there is room for: a tree or a weathered wall takes up to half a gigabyte while it is made.
    if (plain.n > t->threads) share(plain.n, 1, make_at_once(t->threads, (size_t)512 << 20), make_some, &job);
    else for (size_t i = 0; i < plain.n && !bad(&all); i++) make_some(&job, i, i + 1);
    // Painted ones take a lot of memory: one by one.
    job.which = &painted;
    for (size_t i = 0; i < painted.n && !bad(&all); i++) {
        make_some(&job, i, i + 1);
        // Half a gigabyte of one of 2048 px. The last one's stays: it is what whoever tries colours paints again.
        bool more = false;
        for (size_t k = i + 1; k < painted.n; k++) more |= !AT(all, AT(painted, k)).b;
        if (more) sheet_kept_shed(t->kept);
    }
    const One *no = bad(&all);
    const char *more = no ? others(&job, no) : "";
    make_needs_done(&needs);
    if (no) return told(m, wrong, no->at, *more ? jot_fmt(m, "%s. Also %s", no->why, more) : no->why);
    for (size_t i = 0; i < all.n; i++) {
        const One *o = &all.p[i];
        size_t parts = o->a->parts.n;
        for (size_t k = 0; k <= o->b->pieces.n; k++) {
            BuiltOne one = {.name = o->b->name, .built = o->b, .recipe = o->a, .cached = o->cached, .made = o->cached ? 0 : parts, .kept = o->cached ? parts : 0, .ms = o->ms};
            if (k) one = (BuiltOne){.name = o->b->pieces.p[k - 1].is->name, .built = o->b->pieces.p[k - 1].is, .cached = o->cached, .is_piece = true, .at = o->b->pieces.p[k - 1].at};
            bool is = !many;
            for (size_t w = 0; w < many; w++) is |= !strcmp(only[w], one.name) || built_is_piece(one.name, only[w]);
            if (is) PUSH(m, *out, one);
        }
    }
    return true;
}
bool built_draft(MakeTool *t, Mem *m, const BuiltRecipe *r, const char *root, const RAssetRecipe *a, uint32_t look, const SolidClose *close, Mesh *out, Words *mats, MakeWrong *wrong) {
    MakeNeeds needs;
    RSpan at = {0};
    *wrong = (MakeWrong){0};
    make_needs(&needs, t, t->threads);
    Why why = make_files(t, m, root, &r->recipe->files, &needs.files, &at);
    // One that took long, land or a tree, is kept for the next look from another side; a close-up is of its own place each time.
    const bool keeps = !why && !close && t->shelf.dir;
    const double begun = make_now();
    ShelfKey key = {{0}};
    Built form = {.name = "form"};
    Bytes there;
    Mem own;
    mem_open(&own);
    if (keeps) {
        built_key(&own, a, &needs.files, key.b);
        key = shelf_key_with(&key, &look, sizeof look);
        if (shelf_get(&own, &t->shelf, "form", &key, &there) && built_back(m, there.p, there.n, &(RStuffs){0}, t->threads, &form)) {
            *out = form.mesh; *mats = form.mats;
            mem_close(&own);
            make_needs_done(&needs);
            return true;
        }
    }
    if (!why) { make_cloths(&needs, &r->said); why = make_draft(m, a, &needs, look, close, out, mats, &at); }
    if (!why && keeps && (make_now() - begun) * 1e3 >= t->shelf.worth) {
        Bytes b = {0};
        form = (Built){.name = "form", .mesh = *out, .mats = *mats};
        built_write(&own, &b, &form);
        if (b.n <= SHELF_MOST) shelf_put(&t->shelf, "form", &key, &b);
    }
    mem_close(&own);
    if (why) told(m, wrong, at, why);
    make_needs_done(&needs);
    return !why;
}
const BuiltFar *built_far(const Built *b, size_t *n) { *n = b->far.n; return b->far.p; }
size_t built_size(void) { return sizeof(BuiltRecipe); }
