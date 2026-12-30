// A recipe's assets and tiles made: src/engine.rs `make`, and what of src/service.rs names the files of an export.
#include "make/in.h"
#include "place/place.h"
#include "make/figure.h"
#include "paint/again.h"
#include "level/made.h"

MakeTool *make_open(const MakeSet *set) {
    MakeTool *t = again_memory(sizeof *t, offsetof(MakeTool, mem));
    t->threads = set->threads ? set->threads : 1;
    t->shelf = (Shelf){.dir = set->shelf, .worth = SHELF_WORTH, .cap = set->cap ? set->cap : SHELF_CAP};
    t->kept = sheet_kept_new(set->shelf ? &t->shelf : NULL);
    t->hollows = hollow_open(&t->mem);
    grain_open(&t->tiles);
    t->kit = (StuffKit){.scans = scan_open(&t->mem), .tiles = &t->tiles};
    t->stuffs = stuff_ways(&t->kit);
    t->flat = flat_work(t->threads);
    t->fonts = make_fonts;
    make_turns(&t->turns);
    pthread_mutex_init(&t->asked_lock, NULL);
    wild_keep(&t->grown);
    t->grown.shelf = &t->shelf;
    t->levels = level_kept_new(&t->mem);
    t->help = make_help;
    t->help.threads = t->threads;
    stead_help(&t->help);
    return t;
}
void make_worth(MakeTool *t, double ms) { t->shelf.worth = ms; }
void make_close(MakeTool *t) {
    make_turns_done(&t->turns);
    make_asked_done(t, 0);
    pthread_mutex_destroy(&t->asked_lock);
    wild_forget(&t->grown);
    level_kept_done(t->levels);
    sheet_kept_done(t->kept);
    hollow_close(t->hollows);
    scan_close(t->kit.scans);
    grain_close(&t->tiles);
    again_gone(&t->mem);
}

/// `SM_Rock_S03` is a piece of `SM_Rock`.
static bool is_piece(const char *name, const char *of) {
    size_t n = strlen(of), k = 0;
    if (strncmp(name, of, n) || strncmp(name + n, "_S", 2)) return false;
    for (name += n + 2; *name; name++, k++) if (*name < '0' || *name > '9') return false;
    return k >= 2;
}
/// What a file of an asset is called without its end: its own name, for its sparser versions too.
static bool wanted(const MakeAsk *ask, const char *name) { for (size_t i = 0; i < ask->many; i++) if (!strcmp(ask->only[i], name) || is_piece(name, ask->only[i])) return true; return !ask->many; }
static bool any_of(const MakeAsk *ask, const char *asset) { for (size_t i = 0; i < ask->many; i++) if (!strcmp(ask->only[i], asset) || is_piece(ask->only[i], asset)) return true; return !ask->many; }

bool make_wrong(Mem *m, MakeWrong *w, RSpan at, const char *message) {
    char *end = NULL;
    const unsigned long line = !strncmp(message, "line ", 5) ? strtoul(message + 5, &end, 10) : 0;
    const uint32_t led = at.by && at.by != at.line ? at.by : 0;
    if (line && line < UINT32_MAX && (*end == ':' || *end == ',') && end[1] == ' ') {
        message = end + 2;
        if (line != at.line && line != led) { *w = (MakeWrong){(uint32_t)line, 1, at.line ? make_say(m, "%s (in the part of line %u)", message, led ? led : at.line) : make_say(m, "%s", message), NULL}; return false; }
        if (line == led) { *w = (MakeWrong){led, 1, make_say(m, "%s", message), NULL}; return false; }
    }
    *w = (MakeWrong){at.line, at.col, led ? make_say(m, "%s (called from line %u)", message, led) : make_say(m, "%s", message), NULL};
    return false;
}
static bool told(Mem *m, MakeWrong *w, RSpan at, const char *message) { return make_wrong(m, w, at, message); }

/// All that an asset came to, with the name of what each file is of: the asset, or one of its pieces.
typedef struct { const RAssetRecipe *a; const char *name; MakeFiles files; Why why; RSpan at; } One;
LIST(One, Ones);
typedef struct { MakeTool *t; Mem *m; MakeNeeds *needs; Ones *all; const Ids *which; } Making1;
static void make_some(void *of, size_t from, size_t to) {
    Making1 *w = of;
    for (size_t k = from; k < to; k++) {
        One *o = &AT(*w->all, AT(*w->which, k));
        double from_ = make_now();
        ShelfKey key = {{0}};
        bool kept = w->t->shelf.dir;
        if (kept) { Mem own; mem_open(&own); key = make_key(&own, o->a, &w->needs->files); mem_close(&own); }
        if (kept && !w->t->seen && make_had(w->m, &w->t->shelf, &key, &o->files)) continue;
        o->why = make_asset(w->t, w->m, o->a, w->needs, &o->files, &o->at);
        if (kept && !o->why && (make_now() - from_) * 1e3 >= w->t->shelf.worth) { Mem own; mem_open(&own); make_keep(&own, &w->t->shelf, &key, &o->files); mem_close(&own); }
    }
}
static const One *bad(const Ones *l) { for (size_t i = 0; i < l->n; i++) if (l->p[i].why) return &l->p[i]; return NULL; }
/// Two may write the same picture, if it is the same.
bool make_put(Mem *m, MakeFiles *out, const MakeFile *f, MakeWrong *wrong) {
    for (size_t i = 0; i < out->n; i++) {
        const MakeFile *o = &out->p[i];
        if (strcmp(o->name, f->name)) continue;
        if (o->b.n == f->b.n && !memcmp(o->b.p, f->b.p, f->b.n)) return true;
        const char *end = strrchr(f->name, '_');
        return told(m, wrong, (RSpan){0}, make_say(m, "two models would both write %.*s_*.png with other pictures in them: give one another name, SM_X and SK_X are both X to a picture", end ? (int)(end - f->name) : 0, f->name));
    }
    PUSH(m, *out, *f);
    return true;
}
static bool tiles(MakeTool *t, Mem *m, Mem *own, const RRecipe *r, const MakeAsk *ask, MakeFiles *out, MakeWrong *wrong) {
    for (size_t i = 0; i < r->tiles.n; i++) {
        const RTile *x = &r->tiles.p[i];
        const char *name = make_word(m, x->name);
        bool is = !ask->many;
        for (size_t k = 0; k < ask->many; k++) is |= !strcmp(ask->only[k], name);
        if (!is) continue;
        Maps maps;
        if (!make_tile(t, m, own, x, name, 0, &maps))       // of `m`: what is written beside is often the picture as it is
            return told(m, wrong, x->span, "it was stopped");
        make_guise_tile(m, x, t->threads, &maps);
        SheetFiles l = sheet_beside(m, &maps, false, grain_file, t->threads);
        for (size_t k = 0; k < l.n; k++) if (!make_put(m, out, &(MakeFile){make_say(m, "%s_%s", name, l.p[k].end), l.p[k].b}, wrong)) return false;
    }
    return true;
}

/// A recipe read, with the files it asks for.
static bool told_all(MakeTool *t, Mem *m, Mem *own, MakeNeeds *needs, const MakeAsk *ask, CallStore *said, MakeWrong *wrong) {
    CallWrong w = {0};
    StarRules rules = star_rules();
    rules.file = ask->file;
    const bool ran = call_eval(own, &rules, ask->text, ask->n, &t->help, said, &w);
    make_asked_done(t, said->id);
    if (!ran) {
        told(m, wrong, w.at, make_word(m, w.message));
        if (w.fix.is) wrong->fix = make_word(m, w.fix.v);
        return false;
    }
    RSpan at = {0};
    Why unread = make_files(t, own, ask->root, &said->recipe.files, &needs->files, &at);
    if (!unread) unread = make_own(t, said->m, ask->root, &said->recipe, NULL, &needs->files, &at);
    if (unread) return told(m, wrong, at, unread);
    make_cloths(needs, said);
    return true;
}
bool make_looked(MakeTool *t, Mem *m, const MakeAsk *ask, const char *name, const FigWant *want, Bytes *glb, FigNotes *unmade, MakeWrong *wrong) {
    MakeNeeds needs; Mem own; CallStore said; FigNotes left = {0}; Bytes b = {0};
    mem_open(&own);
    make_needs(&needs, t, t->threads);
    *wrong = (MakeWrong){0};
    bool ok = told_all(t, m, &own, &needs, ask, &said, wrong) && make_figure_file(&needs, &own, &said, name, want, &b, &left, wrong);
    if (ok) {
        SIZED(m, *glb, b.n);
        copy(glb->p, b.p, b.n);
        for (size_t i = 0; i < left.n; i++) PUSH(m, *unmade, make_word(m, (Text){left.p[i], strlen(left.p[i])}));
    } else *wrong = (MakeWrong){wrong->line, wrong->col, make_say(m, "%s", wrong->message), wrong->fix ? make_say(m, "%s", wrong->fix) : NULL};
    make_needs_done(&needs);
    mem_close(&own);
    return ok;
}
static bool make_in(MakeTool *t, Mem *m, Mem *own, MakeNeeds *needs, const MakeAsk *ask, MakeFiles *out, MakeNotes *notes, MakeWrong *wrong) {
    enum { PAINTED_AT_ONCE = 3 * 2048 * 2048 };
    CallStore said;
    if (!told_all(t, m, own, needs, ask, &said, wrong)) return false;
    const RRecipe *r = &said.recipe;
    for (size_t i = 0; i < r->warnings.n; i++) PUSH(m, *notes, make_say(m, "line %u: %.*s: %.*s", r->warnings.p[i].at.line, (int)r->warnings.p[i].message.n, r->warnings.p[i].message.p, (int)r->warnings.p[i].fix.n, r->warnings.p[i].fix.p));
    Ones all = {0};
    Ids plain = {0}, painted = {0};
    for (size_t i = 0; i < r->assets.n; i++) {
        const RAssetRecipe *a = &r->assets.p[i];
        const char *name = make_word(m, a->name);
        if (!a->done || !any_of(ask, name)) continue;
        if (a->texture) PUSH(own, painted, (uint32_t)all.n); else PUSH(own, plain, (uint32_t)all.n);
        PUSH(own, all, (One){.a = a, .name = name});
    }
    // Side by side where there are more of them than threads; a few are made one after another, each on all threads.
    Making1 job = {t, m, needs, &all, &plain};
    if (plain.n > t->threads) share(plain.n, 1, t->threads, make_some, &job);
    else for (size_t i = 0; i < plain.n && !bad(&all); i++) make_some(&job, i, i + 1);
    // Painted ones take a lot of memory: no more at once than fit in about three 2048 px pictures.
    job.which = &painted;
    for (size_t from = 0; from < painted.n && !bad(&all);) {
        size_t n = 0;
        uint64_t sum = 0;
        for (; from + n < painted.n; n++) {
            const RAssetRecipe *a = AT(all, painted.p[from + n]).a;
            uint64_t px = (uint64_t)a->texture->size * a->texture->size;
            RU32Opt tris;
            for (size_t k = 0; k < a->parts.n && a->texture->auto_; k++) if (recipe_fine(&a->parts.p[k].shape, &tris)) { px = 4096 * 4096; break; }
            if (n && sum + px > PAINTED_AT_ONCE) break;
            sum += px;
        }
        for (size_t i = from; i < from + n && !bad(&all); i++) make_some(&job, i, i + 1);
        from += n;
    }
    const One *no = bad(&all);
    if (no) return told(m, wrong, no->at, no->why);
    MakeFiles made = {0};
    for (size_t i = 0; i < all.n; i++) for (size_t k = 0; k < all.p[i].files.n; k++) {
        const MakeFile *f = &all.p[i].files.p[k];
        PUSH(own, made, *f);
        // The whole or some pieces of it, whichever were named; its pictures go with either.
        char name[512];
        if (snprintf(name, sizeof name, "%s", f->name) >= (int)sizeof name) return told(m, wrong, all.p[i].a->span, "a name too long for a file");
        char *end = strstr(name, ".glb");
        if (end) { *end = 0; char *lod = strstr(name, "_LOD"); if (lod && !strncmp(name, all.p[i].name, strlen(all.p[i].name)) && (size_t)(lod - name) == strlen(all.p[i].name)) *lod = 0; if (!wanted(ask, name)) continue; }
        if (!make_put(m, out, f, wrong)) return false;
    }
    return make_figures(needs, m, &said, ask, out, notes, wrong) && tiles(t, m, own, r, ask, out, wrong) && make_whole(t, m, own, r, ask, &made, out, wrong);
}
bool make_recipe(MakeTool *t, Mem *m, const MakeAsk *ask, MakeFiles *out, MakeNotes *notes, MakeWrong *wrong) {
    Mem own;
    mem_open(&own);
    MakeNeeds needs;
    make_needs(&needs, t, t->threads);
    *out = (MakeFiles){0};
    *notes = (MakeNotes){0};
    *wrong = (MakeWrong){0};
    bool ok = make_in(t, m, &own, &needs, ask, out, notes, wrong);
    if (!ok) *out = (MakeFiles){0};
    make_needs_done(&needs);
    mem_close(&own);
    return ok;
}
void *make_helped(MakeTool *t) { return &t->help; }
