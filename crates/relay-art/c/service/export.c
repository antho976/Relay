// `export`: a recipe's files into a folder of the worktree, all or none, with a manifest that says what each is. src/service.rs, `duty_do_export`.
#include "service/body.h"
#include "decal/kinds.h"
#include "godot/godot.h"
#include "stages/said.h"
#include "service/effect.h"
#include "service/guard.h"
#include "service/small.h"
#include "far/said.h"
#include "others/abroad.h"
#include "service/packed.h"
#include "view/folder.h"
#include <errno.h>
#include <sys/stat.h>
#include <unistd.h>
void retarget_worded(const struct Figure *f, Tree *v);          // retarget/retarget.h, whose skeletons are not known here

/// The lists of a manifest, and what names an entry of each; what is put somewhere has no name.
static const char *const LISTS[][2] = {{"assets", "asset"}, {"figures", "figure"}, {"landscapes", "landscape"}, {"effects", "effect"}, {"placed", ""}, {"covers", "name"}, {"waters", "name"}, {"scenes", "scene"}, {"kits", "kit"}};
enum { LISTED = sizeof LISTS / sizeof *LISTS };

/// Every file is written under a temporary name first, then all are moved in at once. Files that were not moved in are removed again, however the
/// export ends.
typedef struct { const char *from, *to; } Staging;
LIST(Staging, Stagings);
typedef struct { const char *name; ShelfKey is; } StagedName;
LIST(StagedName, StagedNames);
typedef struct { Duty *a; const char *target; Stagings l; StagedNames names; } Staged;
static bool stage(Staged *s, const char *name, const void *p, size_t n) {
    Mem *m = s->a->m;
    const ShelfKey is = shelf_key(p, n);
    for (size_t i = 0; i < s->names.n; i++) if (!strcmp(s->names.p[i].name, name)) return !memcmp(&s->names.p[i].is, &is, sizeof is) || WRONG(s->a, "two things would both be written as %s with something else in them: give one another name (a model's sparser versions are its name with _LOD1, _LOD2)", name);
    PUSH(m, s->names, ((StagedName){name, is}));
    const char *to = jot_fmt(m, "%s/%s", s->target, name);
    struct stat st;
    // What lies there already, to the byte, stays: nobody has to look at it again. It is read in a room of its own, or a second export held all files twice.
    if (!stat(to, &st) && (uint64_t)st.st_size == n) {
        Mem own;
        Bytes b;
        mem_open(&own);
        const bool same = !service_read(&own, to, false, &b) && b.n == n && (!n || !memcmp(b.p, p, n));
        mem_close(&own);
        if (same) return true;
    }
    const char *tmp = jot_fmt(m, "%s/.%s.%s.tmp", s->target, name, service_unlike(m)), *why = duty_write_new(m, tmp, p, n);
    if (why) { unlink(tmp); return WRONG(s->a, "%s: %s", tmp, why); }
    PUSH(m, s->l, (Staging){tmp, to});
    return true;
}
static bool staged(const Staged *s, const char *name) { for (size_t i = 0; i < s->l.n; i++) if (!strcmp(strrchr(s->l.p[i].to, '/') + 1, name)) return true; return false; }
static void clear(Staged *s) { for (size_t i = 0; i < s->l.n; i++) unlink(s->l.p[i].from); }

static const Tree *list_of(const Tree *m, const char *key) { static const Tree NONE_ = {.kind = JSON_LIST}; const Tree *l = jot_get(m, key); return l->kind == JSON_LIST ? l : &NONE_; }
static void file_in(Mem *m, const Tree *v, Words *out) { Text t; if (jot_word(v, &t)) PUSH(m, *out, jot_word_of(m, t)); }
static void files_in(Mem *m, const Tree *of, Words *out) { for (size_t i = 0; of->kind == JSON_OBJECT && i < of->n; i++) file_in(m, of->p[i].is, out); }
/// Every file a manifest says its export made.
static Words made_files(Mem *m, const Tree *of) {
    Words o = {0};
    for (int k = 0; k < 3; k++) {
        const Tree *l = list_of(of, LISTS[k][0]);
        for (size_t i = 0; i < l->n; i++) {
            const Tree *e = l->p[i].is, *far = list_of(e, "lods"), *strands = jot_get(e, "strands");
            file_in(m, jot_get(e, "file"), &o);
            for (size_t n = 0; n < far->n; n++) file_in(m, jot_get(far->p[n].is, "file"), &o);
            file_in(m, jot_get(strands, "file"), &o);
            file_in(m, jot_get(strands, "list"), &o);
            file_in(m, jot_get(jot_get(strands, "guides"), "file"), &o);
        }
    }
    const Tree *l = list_of(of, "landscapes");
    for (size_t i = 0; i < l->n; i++) files_in(m, jot_get(l->p[i].is, "masks"), &o);
    l = list_of(of, "scenes");
    for (size_t i = 0; i < l->n; i++) {
        const Tree *c = list_of(l->p[i].is, "copies");
        for (size_t n = 0; n < c->n; n++) file_in(m, jot_get(c->p[n].is, "file"), &o);
        file_in(m, jot_get(jot_get(l->p[i].is, "sky"), "file"), &o);
    }
    const Tree *t = jot_get(of, "textures");
    for (size_t i = 0; t->kind == JSON_OBJECT && i < t->n; i++) { const Tree *f = list_of(t->p[i].is, "files"); for (size_t n = 0; n < f->n; n++) file_in(m, f->p[n].is, &o); }
    l = list_of(of, "effects");
    for (size_t i = 0; i < l->n; i++) files_in(m, jot_get(l->p[i].is, "pictures"), &o);
    return o;
}
/// A name with no folder in it: only such files are removed from an export folder.
static bool plain_file(const char *n) { return *n && *n != '.' && !strchr(n, '/') && !strchr(n, '\\') && strcmp(n, "manifest.json"); }

/// What an export has still to take away once its manifest is in place, for the next one to do where it was ended before: no manifest names those files any more.
static const char GOING[] = ".going.json";
static bool going_kept(Mem *m, const char *target, const Words *a, const Words *b, const char **why) {
    const char *at = jot_fmt(m, "%s/%s", target, GOING), *tmp = jot_fmt(m, "%s.tmp%s", at, service_unlike(m));
    Tree *l = jot_list(m);
    for (size_t i = 0; i < a->n; i++) jot_push(m, l, jot_words(m, jot_t(a->p[i])));
    for (size_t i = 0; i < b->n; i++) jot_push(m, l, jot_words(m, jot_t(b->p[i])));
    if (!l->n) { unlink(at); return true; }
    const Text t = jot_text(m, l, false);
    if ((*why = duty_write_new(m, tmp, t.p, t.n))) return false;
    if (rename(tmp, at)) { *why = service_os(m, errno); unlink(tmp); return false; }
    return true;
}
/// Those of the last one that are there still and that nobody makes now.
static void going_left(Mem *m, const char *target, const Tree *manifest, const Staged *s, Words *removed, Words *beside) {
    Bytes b;
    JsonWrong w;
    bool any;
    const Tree *l = NULL;
    if (!service_read_if(m, jot_fmt(m, "%s/%s", target, GOING), true, &b, &any) && any) l = jot_read(m, (Text){(const char *)b.p, b.n}, &w);
    if (!l || l->kind != JSON_LIST) return;
    Words now = made_files(m, manifest);
    const Tree *others = list_of(manifest, "beside");
    for (size_t i = 0; i < others->n; i++) file_in(m, others->p[i].is, &now);
    for (size_t i = 0; i < l->n; i++) {
        Text t;
        if (!jot_word(l->p[i].is, &t)) continue;
        const char *n = jot_word_of(m, t);
        if (plain_file(n) && !duty_among(&now, n) && !duty_among(removed, n) && !duty_among(beside, n) && !staged(s, n) && !access(jot_fmt(m, "%s/%s", target, n), F_OK)) PUSH(m, *removed, n);
    }
}

/// What a game's material needs to look so, for those of `mats` that say it.
static bool needed(Mem *m, Tree *v, const RStuffs *of, const Words *mats) {
    Tree *all = jot_object(m);
    for (size_t i = 0; i < of->n; i++) {
        const char *n = jot_word_of(m, of->p[i].name);
        if (!duty_among(mats, n)) continue;
        JsonOut o = json_out(m, false);
        JsonWrong w;
        stuff_doc_put(&o, stuff_needs(m, &of->p[i]));
        Tree *t = jot_read(m, (Text){(const char *)o.to.p, o.to.n}, &w);
        if (t) jot_set(m, all, n, t);
    }
    if (all->n) jot_set(m, v, "materials", all);
    return all->n;
}
static const char *hex(Mem *m, const uint8_t b[32]) { char t[65]; for (int i = 0; i < 32; i++) snprintf(t + 2 * i, 3, "%02x", b[i]); return jot_word_of(m, jot_t(t)); }
static Tree *words(Mem *m, const Words *l) { Tree *o = jot_list(m); for (size_t i = 0; i < l->n; i++) jot_push(m, o, jot_words(m, jot_t(l->p[i]))); return o; }
static Tree *said_by(Mem *m, const Way *way, const void *x) {
    JsonOut j = json_out(m, false);
    JsonWrong w;
    recipe_json(&j, way, x);
    Tree *t = jot_read(m, (Text){(const char *)j.to.p, j.to.n}, &w);
    return t ? t : jot_null(m);
}
/// What was written as JSON, to be put into more of it.
static Tree *back(Mem *m, const JsonOut *o) {
    JsonWrong w;
    Tree *t = jot_read(m, (Text){(const char *)o->to.p, o->to.n}, &w);
    if (!t) give_up("what was just written is no JSON");
    return t;
}
/// Whose an entry is, where it does not say so itself: `whose`.
static bool own(const Tree *e, const char *whose, const char *rel) { Text t; return jot_word(jot_get(e, "recipe"), &t) ? recipe_is(t, rel) : !strcmp(whose, rel); }
static void sign(Mem *m, Tree *e, const char *rel) { if (jot_none(jot_get(e, "recipe"))) jot_set(m, e, "recipe", jot_words(m, jot_t(rel))); }
/// What this folder held: what other recipes put there stays, each saying whose it is; of this one a partial export keeps the entries it did not
/// make, and a whole one removes the files it made last time and not now.
/// False: there is one that cannot be read, in which other recipes' entries may stand, so nothing is written over it.
static bool merge(Duty *a, const char *target, const char *rel, bool whole, Tree *manifest, Words *removed) {
    Mem *m = a->m;
    Bytes b;
    JsonWrong w;
    Text t;
    bool any;
    const char *why = service_read_if(m, jot_fmt(m, "%s/manifest.json", target), false, &b, &any);
    if (!any) return true;
    Tree *before = why ? NULL : jot_read(m, (Text){(const char *)b.p, b.n}, &w);
    if (!before) return WRONG(a, "%s/manifest.json cannot be read any more%s%s, and what other recipes put into this folder stands in it, so nothing is written: mend it, take it from git, or delete it to begin a new one", target, why ? ": " : "", why ? why : "");
    if ((!jot_same(jot_get(before, "for"), jot_get(manifest, "for")) && !jot_is(jot_get(before, "recipe"), rel))) return true;
    const char *whose = jot_word(jot_get(before, "recipe"), &t) ? jot_word_of(m, t) : "";
    bool shared = strcmp(whose, rel) != 0;
    for (int k = 0; k < LISTED; k++) { const Tree *l = list_of(before, LISTS[k][0]); for (size_t i = 0; i < l->n; i++) shared |= !own(l->p[i].is, whose, rel); }
    for (int k = 0; k < LISTED; k++) {
        const char *key = LISTS[k][1];
        const Tree *was = list_of(before, LISTS[k][0]), *is = list_of(manifest, LISTS[k][0]);
        Tree *fresh = jot_copy(m, is), *kept = jot_list(m);
        for (size_t i = 0; shared && i < fresh->n; i++) sign(m, fresh->p[i].is, rel);
        for (size_t i = 0; i < was->n; i++) {
            const Tree *e = was->p[i].is;
            if (e->kind != JSON_OBJECT) continue;                    // of a manifest somebody spoilt: it is nobody's
            bool stays = !own(e, whose, rel) || (*key && !whole);
            for (size_t n = 0; *key && stays && n < fresh->n; n++) stays = !jot_same(jot_get(fresh->p[n].is, key), jot_get(e, key));
            if (!stays) continue;
            Tree *c = jot_copy(m, e);
            if (strcmp(whose, rel)) sign(m, c, whose);
            jot_push(m, kept, c);
        }
        for (size_t i = 0; i < fresh->n; i++) jot_push(m, kept, fresh->p[i].is);
        if (kept->n) jot_set(m, manifest, LISTS[k][0], kept);
    }
    const Tree *was = jot_get(before, "textures"), *is = jot_get(manifest, "textures");
    Tree *fresh = is->kind == JSON_OBJECT ? jot_copy(m, is) : jot_object(m);
    for (size_t i = 0; shared && i < fresh->n; i++) sign(m, fresh->p[i].is, rel);
    for (size_t i = 0; was->kind == JSON_OBJECT && i < was->n; i++) {
        const Tree *e = was->p[i].is;
        bool there_ = false;
        for (size_t n = 0; n < fresh->n; n++) there_ |= jot_alike(fresh->p[n].key, was->p[i].key);
        if (e->kind != JSON_OBJECT || (own(e, whose, rel) && whole) || there_) continue;
        Tree *c = jot_copy(m, e);
        if (strcmp(whose, rel)) sign(m, c, whose);
        jot_set_text(m, fresh, was->p[i].key, c);
    }
    if (fresh->n) jot_set(m, manifest, "textures", fresh);
    if (!whole) return true;
    for (int k = 0; k <= LISTED; k++) {
        Tree *l = jot_there(before, k < LISTED ? LISTS[k][0] : "textures");
        if (!l || l->kind != (k < LISTED ? JSON_LIST : JSON_OBJECT)) continue;
        size_t to = 0;
        for (size_t i = 0; i < l->n; i++) if (own(l->p[i].is, whose, rel)) l->p[to++] = l->p[i];
        l->n = to;
    }
    Words now = made_files(m, manifest), then = made_files(m, before);
    for (size_t i = 0; i < then.n; i++) if (!duty_among(&now, then.p[i]) && !duty_among(removed, then.p[i]) && plain_file(then.p[i]) && !access(jot_fmt(m, "%s/%s", target, then.p[i]), F_OK)) PUSH(m, *removed, then.p[i]);
    return true;
}

static const Data *layer_of(const Mesh *m, const char *name, uint32_t kind) { const Layer *l = mesh_layer(m, name); return l && l->data.kind == kind ? &l->data : NULL; }
typedef struct { const char *stem; const Maps *of; } Pictured;
LIST(Pictured, Pictureds);
static void pictures_of(Mem *m, const Maps *x, bool godot, const char *front, Pictureds *out) {
    for (size_t i = 0; i <= x->others.n; i++) {
        const Maps *o = i ? &x->others.p[i - 1] : x;
        if (godot || o->out != OUT_GLB) PUSH(m, *out, (Pictured){jot_fmt(m, "T_%s%s", front, sheet_bare(o->material)), o});
    }
}
/// SM_Pistol and SK_Pistol are both painted with M_Pistol. Within a .glb they do not meet; for Godot the pictures lie side by side, and the figure's say whose they are,
/// also when it goes out alone.
/// Which assets are the states of one thing (`a.stages()`), in order, and the figure they change in; for Godot a scene that swaps them.
static bool staged_all(Mem *m, const RRecipe *r, const BuiltOnes *out, bool godot, Staged *s, Tree *manifest) {
    Tree *all = jot_list(m);
    for (size_t i = 0; i < r->assets.n; i++) {
        const RStage *of = r->assets.p[i].stage;
        if (!of || of->step != 1) continue;
        Tree *v = jot_object(m), *states = jot_list(m);
        Words names = {0};
        bool built = recipe_is(of->kind, "build"), there = true;
        const char *whole = jot_word_of(m, of->of), *kind = jot_word_of(m, of->kind);
        if (!built) PUSH(m, names, whole);
        for (size_t k = i; k < r->assets.n && names.n < of->steps + !built; k++) { const RStage *o = r->assets.p[k].stage; if (o && recipe_alike(o->of, of->of) && recipe_alike(o->kind, of->kind)) PUSH(m, names, jot_word_of(m, r->assets.p[k].name)); }
        if (built) PUSH(m, names, whole);
        for (size_t k = 0; k < names.n; k++) { bool is = false; for (size_t q = 0; q < out->n; q++) is |= !strcmp(out->p[q].name, names.p[k]); there &= is; jot_push(m, states, jot_words(m, jot_t(names.p[k]))); }
        if (!there) continue;
        jot_set(m, v, "of", jot_words(m, jot_t(whole)));
        jot_set(m, v, "kind", jot_words(m, jot_t(kind)));
        jot_set(m, v, "states", states);
        for (size_t k = 0; k < r->figures.n; k++) { const RStage *o = r->figures.p[k].stage; if (o && recipe_alike(o->of, of->of) && recipe_alike(o->kind, of->kind)) jot_set(m, v, "clip", jot_words(m, jot_t(jot_word_of(m, r->figures.p[k].name)))); }
        if (godot) {
            const char *scene = jot_fmt(m, "%s_%s.tscn", whole, kind);
            const Bytes b = stages_scene(m, jot_fmt(m, "%s_%s", whole, kind), names.p, names.n);
            if (!stage(s, scene, b.p, b.n)) return false;
            jot_set(m, v, "scene", jot_words(m, jot_t(scene)));
        }
        jot_push(m, all, v);
    }
    if (all->n) jot_set(m, manifest, "stages", all);
    return true;
}
static const char *front_of(const RRecipe *r, const char *figure, bool godot) {
    for (size_t i = 0; godot && !strncmp(figure, "SK_", 3) && i < r->assets.n; i++) {
        const RAssetRecipe *a = &r->assets.p[i];
        if (a->name.n == strlen(figure) && !memcmp(a->name.p, "SM_", 3) && !memcmp(a->name.p + 3, figure + 3, a->name.n - 3) && a->texture && !a->stage) return "SK_";
    }
    return "";
}
static bool same_files(const Maps *a, const Maps *b) {
    bool same = a->files.n == b->files.n;
    for (size_t i = 0; same && i < a->files.n; i++) { const Pic *x = &a->files.p[i], *y = &b->files.p[i]; same = x->is == y->is && x->png.n == y->png.n && !memcmp(x->png.p, y->png.p, x->png.n); }
    return same;
}

/// The first with the same name.
static size_t first_of(const Pictureds *l, size_t i) { size_t k = 0; while (k < i && strcmp(AT(*l, k).stem, AT(*l, i).stem)) k++; return k; }
LIST(SheetFiles, SheetFiless);
/// The files of each that is the first of its name.
typedef struct { Mem *m; const Pictureds *of; bool godot; unsigned threads; SheetFiless out; } Besides;
static void beside_some(void *of, size_t from, size_t to) {
    Besides *q = of;
    for (size_t i = from; i < to; i++) if (first_of(q->of, i) == i) AT(q->out, i) = sheet_beside(q->m, AT(*q->of, i).of, q->godot, grain_file, q->threads);
}

/// What became small of one of them: its file, and what the manifest says of it. `file`: NULL where another holds it too.
typedef struct { const char *name, *file; ServiceMade is; } Lighter;
LIST(Lighter, Lighters);
typedef struct { Made made; DutyBodies bodies; Words only; const char *rel, *dir, *target; bool godot, force, web, any; Sifted sifted; GodotKit *kit; ServiceSmall light; Lighters small; } Export;
static bool written(Duty *a, Export *x, Staged *s, Tree **answer);
static void recorded(Duty *a, const Export *x, Tree *v) {
    Mem *m = a->m;
    Words made = {0};
    for (size_t i = 0; i < x->made.ones.n; i++) PUSH(m, made, x->made.ones.p[i].name);
    for (size_t i = 0; i < x->bodies.n; i++) PUSH(m, made, x->bodies.p[i].name);
    Tree *passes = flaw_record(a, x->rel, &made, !x->only.n, &x->sifted);
    if (!passes) {
        Text why_ = {"", 0};
        jot_word(jot_get(jot_get(a->wrong, "error"), "message"), &why_);
        jot_set(m, v, "note", jot_say(m, "the files are written, but what was accepted is not recorded for ue_film: %.*s", TREE_T(why_)));
        a->wrong = NULL;
    } else if (passes->n) jot_set(m, v, "accepted_before_passes_now", passes);
    if (x->sifted.unused.n) jot_set(m, v, "accept_met_nothing", words(m, &x->sifted.unused));
    if (x->force) jot_set(m, v, "force", jot_words(m, jot_t("does nothing any more: no check failed that accept did not name")));
    const char *hint = x->godot ? NULL : duty_body_hint(a, x->rel, &x->bodies);
    if (hint) jot_set(m, v, "skill", jot_words(m, jot_t(hint)));
}
Tree *duty_do_export(Duty *a) {
    Mem *m = a->m;
    Export x = {.rel = duty_said(a, a->req, "recipe"), .dir = duty_said(a, a->req, "dir")};
    Accepts accepted;
    CheckConfig cfg;
    if (!x.rel) return WRONG(a, "export needs recipe");
    // Nowhere said: a folder of the recipe's own name, which the answer has as "dir".
    if (!x.dir) {
        const char *slash = strrchr(x.rel, '/'), *name = slash ? slash + 1 : x.rel, *dot = strrchr(name, '.');
        const size_t n = dot && dot > name ? (size_t)(dot - name) : strlen(name);
        if (!n || (n <= 2 && !strncmp(name, "..", n))) return WRONG(a, "export needs dir, inside the worktree");
        x.dir = jot_fmt(m, "export/%.*s", (int)n, name);
    }
    // What it was: every failing check waived at once, in silence.
    x.force = jot_yes(jot_get(a->req, "force"));
    if (!flaw_accepts(a, &accepted)) return NULL;
    const char *engine = duty_said(a, a->req, "engine");
    x.godot = engine && !strcmp(engine, "godot");
    x.web = engine && !strcmp(engine, "web");
    x.any = engine && !strcmp(engine, "any");
    if (engine && !x.godot && !x.web && !x.any && strcmp(engine, "unreal")) return WRONG(a, "engine is \"unreal\", \"godot\", \"web\" or \"any\", not %s", jot_quoted(m, jot_t(engine)));
    const char *no = service_small_ask(m, a->req, x.web, a->tool->threads, &x.light);
    if (no) return WRONG(a, "%s", no);
    if (x.light.together && !x.web) return WRONG(a, "together= is for engine=\"web\": an engine takes a file for each model");
    // Where it goes is known before anything is built: a wrong folder costs no build.
    if (!duty_config(a, &cfg) || !service_inside(m, a->root, jot_t(x.dir), &a->wrong)) return NULL;
    x.only = duty_names(a, "assets");
    if (!duty_made(a, x.rel, &x.only, &x.made)) return NULL;
    Flaws faults = {0};
    const CheckSaids said = duty_checked(a, &x.made, &cfg);
    for (size_t i = 0; i < said.n; i++) flaw_in(m, x.made.ones.p[i].name, NULL, check_findings(m, &said.p[i].findings), &faults);
    for (size_t i = 0; i < faults.n; i++) for (size_t k = 0; k < x.made.r.recipe->assets.n; k++) { const RAssetRecipe *q = &x.made.r.recipe->assets.p[k]; if (q->stage && recipe_is(q->name, faults.p[i].name)) faults.p[i].whole = jot_word_of(m, q->stage->of); }
    if (!duty_bodies(a, x.rel, &x.made, &x.only, false, &x.bodies)) return NULL;
    for (size_t i = 0; i < x.bodies.n; i++) duty_figure_faults(a, duty_measured(a, &x.bodies.p[i]), &faults);
    if (!duty_brief(a, x.rel, &x.made, &x.only, &faults)) return NULL;
    x.sifted = flaw_sift(m, faults, &accepted);
    if (x.sifted.left.n) { a->wrong = flaw_refusal(m, &x.sifted, x.force); return NULL; }
    if (!(x.target = service_inside(m, a->root, jot_t(x.dir), &a->wrong))) return NULL;
    const char *why = service_folder(m, x.target);
    // What a program left that was ended in the middle of writing.
    service_swept(m, x.target, 0, 0);
    service_swept(m, jot_fmt(m, "%s/.relay-art", a->root), 4, 0);
    if (why) return WRONG(a, "%s: %s", x.dir, why);
    Staged s = {a, x.target, {0}, {0}};
    // One export at a time into a folder: the manifest of the second is made of the first's, and not of the one before both.
    int held;
    if (!folder_hold_while(m, x.target, "manifest.json", duty_goes_on, a, &held, &why)) return WRONG(a, "%s", why ? why : "it was stopped");
    Tree *v = NULL;
    bool ok = written(a, &x, &s, &v);
    clear(&s);
    folder_let(held);
    // What was accepted stands in a file of the whole project, for which another folder is held: never two at a time.
    if (ok) recorded(a, &x, v);
    return ok ? v : NULL;
}

/// For any other program than a game's: each file whole, with all it wears in it (others/abroad.h). `beside`: what lies beside them for a game.
typedef struct { Mem *m; const Pictureds *beside; const RRecipe *r; bool *inked; } Abroad;
static bool stage_file(Staged *s, const Abroad *any, const char *name, const Bytes *b) {
    if (!any) return stage(s, name, b->p, b->n);
    static const PicIs IS[ABROAD_PICTURES] = {[ABROAD_COLOR] = PIC_COLOR, [ABROAD_NORMAL] = PIC_NORMAL, [ABROAD_ORM] = PIC_ORM, [ABROAD_GLOW] = PIC_GLOW};
    LIST(AbroadSheet, Sheets);
    Mem own;
    mem_open(&own);
    Sheets l = {0};
    for (size_t i = 0; i < any->beside->n; i++) {
        const Maps *of = any->beside->p[i].of;
        const char *stem = any->beside->p[i].stem;
        AbroadSheet k = {.material = of->over ? decal_mat(&own, jot_t(stem)) : stem, .over = of->over};
        for (size_t t = 0; t < any->r->tiles.n && !of->over; t++) if (recipe_is(any->r->tiles.p[t].name, k.material)) k.metres = any->r->tiles.p[t].metres;
        for (int q = 0; q < ABROAD_PICTURES; q++) { const Bytes *p = sheet_pic(of, IS[q]); if (p) { k.pic[q].p = p->p; k.pic[q].n = p->n; } }
        PUSH(&own, l, k);
    }
    Bytes out;
    *any->inked |= memmem(b->p, b->n, "\"ink\":true", 10) != NULL;
    const char *why = abroad_glb(&own, b->p, b->n, l.p, l.n, service_guess, &out);
    const bool ok = why ? WRONG(s->a, "%s: %s", name, why) != NULL : stage(s, name, out.p, out.n);
    mem_close(&own);
    return ok;
}
/// A stand-in that turns to the eye is a sheet of pictures to whoever has not its shader.
static bool turns(const RRecipe *r, const char *name) { const RAssetRecipe *q = duty_asset(r, name); return q && q->stand && (q->stand->is == RSTAND_IMPOSTOR || q->stand->is == RSTAND_TURNING); }
static bool effects(Duty *a, const Export *x, Staged *s, Tree *out) {
    Mem *m = a->m;
    const RRecipe *r = x->made.r.recipe;
    Words had = {0};
    EffectThings things = {0};
    for (size_t i = 0; i < x->made.ones.n && r->effects.n; i++) {
        const BuiltOne *o = &x->made.ones.p[i];
        const Built *b = o->built;
        const RAssetRecipe *is = duty_asset(r, o->name);
        const Data *part = layer_of(&b->mesh, "part", OF_U32), *mat = layer_of(&b->mesh, "mat", OF_U32);
        EffectThing t = {.name = o->name, .mesh = &b->mesh};
        size_t faces = faces_of(&b->mesh);
        if (is && part) {
            // Painted, it has one material; what each part of it was made of is in the recipe.
            for (size_t p = 0; p < is->parts.n; p++) {
                const RPart *q = &is->parts.p[p];
                const char *n[2] = {jot_word_of(m, q->mat), q->inside.is ? jot_word_of(m, q->inside.v) : NULL};
                for (int k = 0; k < 2; k++) if (n[k]) { bool there_ = false; for (size_t e = 0; e < t.mats.n; e++) there_ |= !strcmp(t.mats.p[e], n[k]); if (!there_) PUSH(m, t.mats, n[k]); }
            }
            for (size_t f = 0; f < faces; f++) {
                uint32_t p = AT(part->u32, f), of = UINT32_MAX;
                if (p < is->parts.n) { const char *n = jot_word_of(m, is->parts.p[p].mat); of = 0; for (size_t e = t.mats.n; e--;) if (!strcmp(t.mats.p[e], n)) of = (uint32_t)e; }
                PUSH(m, t.slot, of);
            }
        } else {
            for (size_t e = 0; e < b->mats.n; e++) PUSH(m, t.mats, b->mats.p[e]);
            for (size_t f = 0; mat && f < faces; f++) PUSH(m, t.slot, AT(mat->u32, f));
        }
        PUSH(m, things, t);
    }
    for (size_t i = 0; i < r->effects.n; i++) {
        const REffectRecipe *e = &r->effects.p[i];
        EffectFiles files = {0};
        const char *why;
        if (x->only.n && !duty_among(&x->only, jot_word_of(m, e->name))) continue;
        Tree *v = service_effect_out(m, &e->ask, e->name, &things, a->tool->threads, &files, &why);
        if (!v) return WRONG(a, "%s", why);
        for (size_t k = 0; k < files.n; k++) if (!duty_among(&had, files.p[k].name)) { PUSH(m, had, files.p[k].name); if (!stage(s, files.p[k].name, files.p[k].b.p, files.p[k].b.n)) return false; }
        jot_push(m, out, v);
    }
    return true;
}
/// The lamps of each asset that shines.
LIST(PlaceLamps, LampsOf);
typedef struct { Mem *m; const BuiltOnes *of; unsigned threads; LampsOf out; Flags lit; } Shining;
static void shining_some(void *of, size_t from, size_t to) {
    Shining *q = of;
    for (size_t i = from; i < to; i++) {
        const Built *b = AT(*q->of, i).built;
        const PlaceGlows g = level_glows(q->m, &b->glb);
        bool lit = false;
        for (size_t k = 0; k < g.n; k++) for (int c = 0; c < 3; c++) lit |= g.p[k].light.c[c] != 0.f;
        AT(q->lit, i) = lit;
        if (lit) AT(q->out, i) = stead_lamps(q->m, &b->mesh, &g, q->threads);
    }
}
/// The place itself: where each copy stands, its lights, and its sky. That is left as it was where the same one was written before.
static bool scene(Duty *a, const Export *x, const LevelAll *level, LevelFiles *files, Tree *manifest) {
    Mem *m = a->m;
    const RRecipe *r = x->made.r.recipe;
    const char *name = level_scene_name(m, x->rel);
    float low = 0.f;
    PlaceShines shines = {0};
    Shining s = {.m = m, .of = &x->made.ones, .threads = a->tool->threads};
    SIZED(m, s.out, x->made.ones.n);
    SIZED(m, s.lit, x->made.ones.n);
    share(s.out.n, 1, a->tool->threads, shining_some, &s);
    for (size_t i = 0; i < x->made.ones.n; i++) {
        const BuiltOne *o = &x->made.ones.p[i];
        if (s.lit.p[i]) PUSH(m, shines, ((PlaceShine){jot_t(o->name), s.out.p[i]}));
        if (recipe_is(r->place->land, o->name)) low = level_low(&o->built->mesh);
    }
    Bytes b;
    Json before;
    JsonWrong w;
    const Json *had = NULL, *l;
    if (!service_read(m, jot_fmt(m, "%s/manifest.json", x->target), false, &b) && json_read(m, b.p, b.n, &before, &w) && (l = json_get(&before, "scenes")) && l->kind == JSON_LIST) for (size_t i = 0; i < l->n && !had; i++) {
        const Json *e = &l->list[i], *is = json_get(e, "scene"), *sky = json_get(e, "sky"), *file = sky ? json_get(sky, "file") : NULL;
        struct stat st;
        if (is && json_is(is, name) && file && file->kind == JSON_TEXT && !stat(jot_fmt(m, "%s/%.*s", x->target, (int)file->n, file->text), &st) && S_ISREG(st.st_mode)) had = e;
    }
    JsonOut o = json_out(m, false);
    level_scene(m, x->rel, r, level, low, &shines, had, a->tool->threads, files, &o);
    Tree *all = jot_list(m);
    jot_push(m, all, back(m, &o));
    jot_set(m, manifest, "scenes", all);
    return true;
}
/// What is thrown on the level goes out as the skin it covers, a file for each sheet: both engines then have every mark where it was laid, a sheet is
/// drawn in one go, and none is cast at anything that moves. Each stands at the level's origin.
static bool marks(Duty *a, const Export *x, GodotKit *kit, const Abroad *any, Staged *s, LevelAll *level, Tree *assets) {
    // Above what was thinned for a distance, and under what a foot would show.
    enum { UNDER = 2 };
    Mem *m = a->m;
    const RRecipe *r = x->made.r.recipe;
    RPlaceds all = {0};
    for (size_t i = 0; i < level->placed.n; i++) PUSH(m, all, level->placed.p[i]);
    for (size_t i = 0; i < level->marks.n; i++) {
        const DecalLot *l = &level->marks.p[i];
        const char *sheet = jot_word_of(m, l->sheet);
        Words mats = {0};
        Meshes none = {0};
        static const RStuffs NOTHING;
        double metres = 1.;
        for (size_t k = 0; k < r->tiles.n; k++) if (recipe_alike(r->tiles.p[k].name, l->sheet)) metres = r->tiles.p[k].metres;
        PUSH(m, mats, decal_mat(m, l->sheet));
        const DecalSkins skins = decal_skins(m, l, metres, (float)UNDER * .001f);
        for (size_t k = 0; k < skins.n; k++) {
            const char *name = jot_fmt(m, "SM_%s_%s%s", level_scene_name(m, x->rel), mats.p[0], skins.n > 1 ? jot_fmt(m, "_%zu", k + 1) : ""), *why = NULL;
            PUSH(m, all, ((RPlaced){.mesh = recipe_words(name), .kind = recipe_words("marks")}));
            // Where each lies hangs on the whole level, so a few assets alone leave them as they are.
            if (x->only.n) continue;
            const Mesh skin = mesh_weld(m, &skins.p[k], 1e-6f, a->tool->threads);
            const Bytes glb = make_glb(m, name, &skin, mats, &none, NULL, &NOTHING, NULL, &why);
            GodotFiles files = {0};
            Tree *v = jot_object(m), *wears = NULL;
            if (why) return WRONG(a, "%s: %s", name, why);
            if (kit) wears = godot_model(kit, &(GodotModel){.name = name, .glb = &glb}, &files); else PUSH(m, files, (GodotFile){jot_fmt(m, "%s.glb", name), glb});
            for (size_t f = 0; f < files.n; f++) if (!stage_file(s, any, files.p[f].name, &files.p[f].b)) return false;
            jot_set(m, v, "asset", jot_words(m, jot_t(name)));
            jot_set(m, v, "file", jot_say(m, "%s.glb", name));
            jot_set(m, v, "key", jot_words(m, jot_t(hex(m, shelf_key(glb.p, glb.n).b))));
            jot_set(m, v, "tris", jot_whole(m, (int64_t)faces_of(&skin)));
            jot_set(m, v, "ucx", jot_whole(m, 0));
            jot_set(m, v, "marks", jot_words(m, jot_t(sheet)));
            jot_set(m, v, "level", jot_words(m, jot_t(level_scene_name(m, x->rel))));
            if (wears) jot_set(m, v, "wears", wears);
            jot_push(m, assets, v);
        }
    }
    level->placed = all;
    return true;
}
/// What a sheet of marks is cut into, for a game that throws one itself: each mark's left, top, right and lower edge, 0 to 1 from the upper left, and how
/// large it is in metres.
static Tree *cells(Mem *m, const RTile *t) {
    const RDecal *d = t->decal;
    const DecalKind is = decal_as(decal_kind(jot_word_of(m, d->kind)), d->like.is ? jot_word_of(m, d->like.v) : NULL);
    const DecalGrid g = decal_grid(d->n, d->wide, d->tall, is.runs);
    Tree *v = jot_object(m), *l = jot_list(m);
    for (uint32_t i = 0; i < d->n; i++) {
        double at[4];
        float c[4];
        decal_cell(&g, i, at);
        for (int k = 0; k < 4; k++) c[k] = (float)(k % 2 ? 1. - at[4 - k] : at[k]);
        jot_push(m, l, jot_reals32(m, c, 4));
    }
    jot_set(m, v, "kind", jot_words(m, d->kind));
    jot_set(m, v, "size", jot_reals32(m, (float[]){(float)g.wide, (float)g.high}, 2));
    jot_set(m, v, "cells", l);
    return v;
}
/// All of it made small before anything is written, each by itself or all in one file with one set of pictures.
static bool lightened(Duty *a, Export *x) {
    Mem *m = a->m;
    LIST(Bytes, Files);
    Files files = {0};
    Words names = {0};
    const char *why = NULL;
    if (!x->light.is) return true;
    for (size_t i = 0; i < x->made.ones.n; i++) { Bytes b; if (!duty_file(a, x->made.ones.p[i].built, &b)) return false; PUSH(m, files, b); PUSH(m, names, x->made.ones.p[i].name); }
    for (size_t i = 0; i < x->bodies.n; i++) {
        const size_t most_ = x->light.want.tris ? x->light.want.tris : slim_BUDGETS[x->light.want.class == SLIM_AUTO ? SLIM_FIGURE : x->light.want.class].tris;
        PUSH(m, files, service_for_small(m, &x->bodies.p[i].all, most_, x->light.want.tris ? most_ : most_ * 8 / 5));
        PUSH(m, names, x->bodies.p[i].name);
    }
    if (!files.n) return true;
    const bool all = x->light.together != NULL;
    for (size_t i = 0; i < files.n && !why; i++) {
        Lighter s = {.name = names.p[i], .file = all ? i ? NULL : jot_fmt(m, "%s.glb", x->light.together) : jot_fmt(m, "%s.glb", names.p[i])};
        if (!all || !i) why = service_small_of(m, &x->light, names.p + i, files.p + i, all ? files.n : 1, &s.is);
        PUSH(m, x->small, s);
    }
    return !why || WRONG(a, "%s", why);
}
static const Lighter *small_of(const Export *x, const char *name) { for (size_t i = 0; i < x->small.n; i++) if (!strcmp(x->small.p[i].name, name)) return &x->small.p[i]; return NULL; }
/// What a manifest says of one that was made small, over what it says of the whole.
static void said_small(Mem *m, const Export *x, const char *name, Tree *v) {
    const Lighter *s = small_of(x, name);
    if (!s) return;
    Tree *l = jot_list(m);
    jot_drop(v, "lods");
    if (x->light.together) {
        const Tree *all = jot_get(x->small.p[0].is.said, "models"), *own = jot_at(all, (size_t)(s - x->small.p));
        jot_set(m, v, "file", jot_words(m, jot_t(x->small.p[0].file)));
        jot_set(m, v, "node", jot_words(m, jot_t(name)));
        jot_set(m, v, "tris", jot_copy(m, jot_get(all->kind == JSON_LIST ? own : x->small.p[0].is.said, "tris")));
        if (s == x->small.p) jot_set(m, v, "small", jot_copy(m, s->is.said));
        return;
    }
    jot_set(m, v, "tris", jot_whole(m, (int64_t)s->is.tris[0]));
    for (int k = 0; k < 2; k++) if (s->is.far[k].n) { Tree *f = jot_object(m); jot_set(m, f, "file", jot_say(m, "%s_LOD%d.glb", name, k + 1)); jot_set(m, f, "tris", jot_whole(m, (int64_t)s->is.tris[k + 1])); jot_push(m, l, f); }
    if (l->n) jot_set(m, v, "lods", l);
    jot_set(m, v, "small", jot_copy(m, s->is.said));
}
static bool stage_small(Staged *s, const Abroad *any, const Lighter *q) {
    Mem *m = s->a->m;
    if (!q->file) return true;
    if (!stage_file(s, any, q->file, &q->is.glb)) return false;
    for (int k = 0; k < 2; k++) if (q->is.far[k].n && !stage_file(s, any, jot_fmt(m, "%s_LOD%d.glb", q->name, k + 1), &q->is.far[k])) return false;
    return true;
}
static bool written(Duty *a, Export *x, Staged *s, Tree **answer) {
    Mem *m = a->m;
    if (!lightened(a, x)) return false;
    const RRecipe *r = x->made.r.recipe;
    const BuiltOnes *out = &x->made.ones;
    const char *rel = x->rel;
    bool whole = !x->only.n;
    // For Godot, what its importer does not read goes worn_by the models (c/godot).
    GodotKit *kit = x->godot ? godot_kit(m, x->target, rel) : NULL;
    Pictureds tiles = {0}, pictures = {0};
    TileOnes painted = {0};
    // Of what is made small only the sheets of marks go by themselves: they lie on the level, not on a model.
    Words sheets = {0};
    for (size_t i = 0; i < r->tiles.n && x->light.is && !x->web; i++) if (r->tiles.p[i].decal && (whole || duty_among(&x->only, jot_word_of(m, r->tiles.p[i].name)))) PUSH(m, sheets, jot_word_of(m, r->tiles.p[i].name));
    if ((!x->light.is || sheets.n) && !duty_tiles(a, r, x->light.is ? &sheets : &x->only, &painted)) return false;
    for (size_t i = 0; i < painted.n; i++) {
        const TileOne *t = &painted.p[i];
        if (kit) godot_tile(kit, t->name, t->maps, t->t->metres, (size_t)(t->t - r->tiles.p));
        PUSH(m, tiles, (Pictured){t->name, t->maps});
    }
    // Whoever opens it with no game round it finds all in the file: what would lie beside it is gathered first.
    Pictureds worn_by = {0};
    if (x->any) {
        for (size_t i = 0; i < out->n && !x->light.is; i++) if (out->p[i].built->painted) pictures_of(m, &out->p[i].built->maps, true, "", &worn_by);
        for (size_t i = 0; i < x->bodies.n && !x->light.is; i++) if (x->bodies.p[i].maps) pictures_of(m, x->bodies.p[i].maps, true, "", &worn_by);
        for (size_t i = 0; i < tiles.n; i++) PUSH(m, worn_by, tiles.p[i]);
    }
    bool inked = false;
    const Abroad abroad = {m, &worn_by, r, &inked}, *any = x->any ? &abroad : NULL;
    Tree *left = jot_list(m);
    Tree *wears = jot_object(m), *assets = jot_list(m), *pictured = jot_object(m), *manifest = jot_object(m), *fx = jot_list(m);
    for (size_t i = 0; i < out->n; i++) {
        const BuiltOne *o = &out->p[i];
        const Built *b = o->built;
        const Lighter *small = small_of(x, o->name);
        GodotFiles files = {0}, far = {0};
        if (any && turns(r, o->name)) { jot_push(m, left, jot_words(m, jot_t(o->name))); continue; }
        if (small && !kit) { if (!stage_small(s, any, small)) return false; continue; }
        for (int k = 0; small && k < 2; k++) if (small->is.far[k].n) PUSH(m, far, ((GodotFile){jot_fmt(m, "%s_LOD%d.glb", o->name, k + 1), small->is.far[k]}));
        for (size_t k = 0; !small && k < b->far.n; k++) PUSH(m, far, (GodotFile){jot_fmt(m, "%s_LOD%zu.glb", o->name, k + 1), b->far.p[k].glb});
        if (kit) {
            const char *cut = o->is_piece ? jot_fmt(m, "%s", o->name) : NULL;
            char *at = NULL;
            for (char *p = (char *)(uintptr_t)cut; p && (p = strstr(p, "_S")); p++) at = p;
            if (at) *at = 0;
            jot_set(m, wears, o->name, godot_model(kit, &(GodotModel){.name = o->name, .glb = small ? &small->is.glb : &b->glb, .far = far, .maps = b->painted && !small ? &b->maps : NULL, .whole = at && !small ? cut : NULL, .stands = o->is_piece ? NULL : afar_said(m, duty_asset(r, o->name), &b->mesh)}, &files));
        } else {
            PUSH(m, files, (GodotFile){jot_fmt(m, "%s.glb", o->name), b->glb});
            for (size_t k = 0; k < far.n; k++) PUSH(m, files, far.p[k]);
        }
        for (size_t k = 0; k < files.n; k++) if (!stage_file(s, any, files.p[k].name, &files.p[k].b)) return false;
    }
    Tree *strands = jot_object(m);
    for (size_t i = 0; i < x->bodies.n; i++) {
        const DutyBody *b = &x->bodies.p[i];
        const Lighter *small = small_of(x, b->name);
        if (small && !kit) { if (!stage_small(s, any, small)) return false; continue; }
        FigFiles files = service_glbs(m, &b->all);
        if (kit) {
            GodotFiles far = {0}, out_ = {0};
            FigNotes sockets = {0};
            for (int k = 0; small && k < 2; k++) if (small->is.far[k].n) PUSH(m, far, ((GodotFile){jot_fmt(m, "%s_LOD%d.glb", b->name, k + 1), small->is.far[k]}));
            for (size_t k = 1; !small && k < files.n; k++) PUSH(m, far, ((GodotFile){files.p[k].name, files.p[k].b}));
            for (size_t k = 0; k < r->figures.n; k++) for (size_t q = 0; recipe_is(r->figures.p[k].name, b->name) && q < r->figures.p[k].bones.n; q++) if (r->figures.p[k].bones.p[q].socket) PUSH(m, sockets, jot_word_of(m, r->figures.p[k].bones.p[q].name));
            sockets = service_there(m, b->all.is, &sockets);
            const GodotBody body = godot_body(m, b->all.is, &sockets);
            retarget_worded(b->all.is, body.said);
            jot_set(m, wears, b->name, godot_model(kit, &(GodotModel){.name = b->name, .glb = small ? &small->is.glb : &files.p[0].b, .far = far, .maps = small ? NULL : b->maps, .body = &body, .front = front_of(r, b->name, true)}, &out_));
            for (size_t k = 0; k < out_.n; k++) if (!stage(s, out_.p[k].name, out_.p[k].b.p, out_.p[k].b.n)) return false;
            continue;
        }
        Tree *hair = any ? NULL : service_strands(m, b->all.is, a->tool->threads, &files);
        if (hair) jot_set(m, strands, b->name, hair);
        for (size_t k = 0; k < files.n; k++) if (!stage_file(s, any, files.p[k].name, &files.p[k].b)) return false;
    }
    // Pictures that go beside their models, and those that repeat. In Godot a model's sparser versions and its pieces wear them too, so there they
    // are all files.
    for (size_t i = 0; i < out->n; i++) if (out->p[i].built->painted && !x->light.is && !any) pictures_of(m, &out->p[i].built->maps, x->godot, "", &pictures);
    for (size_t i = 0; i < x->bodies.n; i++) if (x->bodies.p[i].maps && !x->light.is && !any) pictures_of(m, x->bodies.p[i].maps, x->godot, front_of(r, x->bodies.p[i].name, x->godot), &pictures);
    for (size_t i = 0; i < tiles.n && !any; i++) PUSH(m, pictures, tiles.p[i]);
    Besides by = {.m = m, .of = &pictures, .godot = x->godot, .threads = a->tool->threads};
    SIZED(m, by.out, pictures.n);
    share(pictures.n, 1, a->tool->threads, beside_some, &by);
    for (size_t i = 0; i < pictures.n; i++) {
        const Pictured *p = &pictures.p[i];
        size_t k = first_of(&pictures, i);
        // A lamp hung on a body has the pictures of the lamp by itself.
        if (k < i) {
            if (same_files(pictures.p[k].of, p->of)) continue;
            return WRONG(a, "two models would both write %s_*.png with other pictures in them: give one another name, SM_X and SK_X are both X to a picture", p->stem);
        }
        const SheetFiles l = by.out.p[i];
        Tree *all = jot_list(m), *v = jot_object(m);
        for (k = 0; k < l.n; k++) {
            const char *name = jot_fmt(m, "%s_%s", p->stem, l.p[k].end);
            if (!stage(s, name, l.p[k].b.p, l.p[k].b.n)) return false;
            if (kit) godot_picture(kit, name);
            jot_push(m, all, jot_words(m, jot_t(name)));
        }
        jot_set(m, v, "files", all);
        jot_set(m, v, "size", jot_whole(m, p->of->size));
        jot_set(m, v, "material", jot_words(m, jot_t(p->of->material)));
        jot_set(m, v, "green", jot_words(m, jot_t(x->godot || p->of->green == GREEN_GODOT ? "godot" : "unreal")));
        for (k = 0; k < r->tiles.n; k++) if (r->tiles.p[k].decal && recipe_is(r->tiles.p[k].name, p->stem)) jot_set(m, v, "marks", cells(m, &r->tiles.p[k]));
        jot_set(m, pictured, p->stem, v);
    }
    LevelFiles ground = {0};
    Tree *lands = NULL;
    for (size_t i = 0; i < r->lands.n && !x->web && !any; i++) {
        const RTextLand *l = &r->lands.p[i];
        const LevelAll *none;
        LevelMade *by;
        if (!whole && !duty_among(&x->only, jot_word_of(m, l->a))) continue;
        if (!duty_level(a, rel, &x->made, &none, &by)) return false;
        JsonOut o = json_out(m, false);
        const char *no = level_land(m, l, level_made_world(by), &ground, &o);
        if (no) return WRONG(a, "%.*s: %s", TREE_T(l->a), no);
        if (!lands) lands = jot_list(m);
        jot_push(m, lands, back(m, &o));
    }
    // Effects: the pictures they are made of, and in numbers what the game's particles are to be.
    if (!x->godot && !x->web && !any && !effects(a, x, s, fx)) return false;
    // The text as it lies there now, which is what whoever reads the hash compares.
    Bytes text;
    const char *path = service_inside(m, a->root, jot_t(rel), &a->wrong), *why;
    if (!path) return false;
    if ((why = duty_no_recipe(m, rel, path)) || (why = service_read(m, path, true, &text))) return WRONG(a, "%s: %s", rel, service_near(m, path, rel, why));
    ShelfKey hash = shelf_key(text.p, text.n);
    jot_set(m, manifest, "recipe", jot_words(m, jot_t(rel)));
    jot_set(m, manifest, "recipe_hash", jot_words(m, jot_t(hex(m, hash.b))));
    jot_set(m, manifest, "engine", jot_words(m, jot_t(TOLD_ENGINE)));
    jot_set(m, manifest, "for", jot_words(m, jot_t(x->godot ? "godot" : x->web ? "web" : x->any ? "any" : "unreal")));
    for (size_t i = 0; i < out->n; i++) {
        const BuiltOne *o = &out->p[i];
        const Built *b = o->built;
        if (any && turns(r, o->name)) continue;
        Tree *v = jot_object(m), *l = jot_list(m);
        jot_set(m, v, "asset", jot_words(m, jot_t(o->name)));
        jot_set(m, v, "file", jot_say(m, "%s.glb", o->name));
        jot_set(m, v, "key", jot_words(m, jot_t(hex(m, b->key))));
        jot_set(m, v, "tris", jot_whole(m, (int64_t)b->report.tris));
        jot_set(m, v, "ucx", jot_whole(m, any ? 0 : (int64_t)b->collision.n));
        for (size_t k = 0; k < b->far.n; k++) {
            Tree *f = jot_object(m);
            jot_set(m, f, "file", jot_say(m, "%s_LOD%zu.glb", o->name, k + 1));
            jot_set(m, f, "tris", jot_whole(m, (int64_t)b->far.p[k].tris));
            jot_push(m, l, f);
        }
        if (l->n) jot_set(m, v, "lods", l);
        said_small(m, x, o->name, v);
        if (!x->light.is) needed(m, v, &b->stuffs, &b->mats);
        Tree *far = o->is_piece ? NULL : afar_said(m, duty_asset(r, o->name), &b->mesh);
        if (far) jot_set(m, v, "far", far);
        if (kit) jot_set(m, v, "wears", jot_copy(m, jot_get(wears, o->name)));
        // Where a broken piece stood in the whole, to put it back there.
        if (o->is_piece) { float at[3]; for (int k = 0; k < 3; k++) at[k] = roundf(o->at.c[k] * 1e5f) / 1e5f; jot_set(m, v, "at", jot_reals32(m, at, 3)); }
        Tree *taken = flaw_accepted(m, &x->sifted, o->name);
        if (taken) jot_set(m, v, "accepted", taken);
        jot_push(m, assets, v);
    }
    jot_set(m, manifest, "assets", assets);
    if (left->n) jot_set(m, manifest, "left_out", jot_copy(m, left));
    // Where models that were not made here came from.
    Tree *origins = jot_list(m);
    for (size_t i = 0; i < r->files.n; i++) {
        const char *file = jot_word_of(m, r->files.p[i].a);
        const Tree *of = duty_origin(a, file);
        if (!of) continue;
        Tree *one = jot_object(m);
        jot_set(m, one, "file", jot_words(m, jot_t(file)));
        for (size_t k = 0; k < of->n; k++) if (!jot_alike(of->p[k].key, T("file"))) jot_set_text(m, one, of->p[k].key, jot_copy(m, of->p[k].is));
        jot_push(m, origins, one);
    }
    if (origins->n) jot_set(m, manifest, "origins", origins);
    if (!staged_all(m, r, out, x->godot, s, manifest)) return false;
    Tree *figures = jot_list(m);
    for (size_t i = 0; i < x->bodies.n; i++) {
        const DutyBody *b = &x->bodies.p[i];
        const FigureMesh is = service_mesh(b->all.is);
        Tree *v = jot_object(m), *holds = jot_object(m), *hair = jot_there(strands, b->name);
        Words mats = {0};
        jot_set(m, v, "figure", jot_words(m, jot_t(b->name)));
        jot_set(m, v, "file", jot_say(m, "%s.glb", b->name));
        jot_set(m, v, "key", jot_words(m, jot_t(hex(m, b->all.key))));
        for (size_t k = 0; k < is.many; k++) PUSH(m, mats, is.mats[k]);
        needed(m, holds, &b->all.worn, &mats);
        service_entry(duty_figures(a), &b->all, &(FigureWith){jot_there(holds, "materials"), hair, kit ? jot_copy(m, jot_get(wears, b->name)) : NULL, flaw_accepted(m, &x->sifted, b->name)}, v);
        said_small(m, x, b->name, v);
        if (x->light.is) jot_drop(v, "materials");
        jot_push(m, figures, v);
    }
    if (figures->n) jot_set(m, manifest, "figures", figures);
    if (pictured->n) jot_set(m, manifest, "textures", pictured);
    if (lands) jot_set(m, manifest, "landscapes", jot_copy(m, lands));
    if (fx->n) jot_set(m, manifest, "effects", jot_copy(m, fx));
    const LevelAll *level;
    if (!duty_level(a, rel, &x->made, &level, NULL)) return false;
    LevelAll with = *level;
    if (level->marks.n && !x->web && !marks(a, x, kit, any, s, &with, assets)) return false;
    level = &with;
    if (level->placed.n) {
        JsonOut o = json_out(m, false);
        level_placed(&o, &level->placed);
        jot_set(m, manifest, "placed", back(m, &o));
    }
    // Materials that are laid on by rule, and water: a file has only their plain colour, the engine's own material is made from this.
    Tree *covers = jot_list(m), *waters = jot_list(m);
    Words worn = {0};
    for (size_t i = 0; i < out->n; i++) for (size_t k = 0; k < out->p[i].built->mats.n; k++) PUSH(m, worn, out->p[i].built->mats.p[k]);
    for (size_t i = 0; i < x->bodies.n; i++) { const FigureMesh is = service_mesh(x->bodies.p[i].all.is); for (size_t k = 0; k < is.many; k++) PUSH(m, worn, is.mats[k]); }
    for (size_t i = 0; i < r->covers.n; i++) {
        const RCover *c = &r->covers.p[i];
        if (x->light.is || !duty_among(&worn, jot_word_of(m, c->name))) continue;
        Tree *v = said_by(m, recipe_way_RCover(), c), *color = jot_list(m);
        double n = (double)c->coats.n, sum[4] = {-0., -0., -0., -0.};
        for (int k = 0; k < 4; k++) for (size_t q = 0; q < c->coats.n; q++) sum[k] += (double)c->coats.p[q].mean.c[k] * (n == 1. ? 1. : !q ? 0.55 : 0.45 / (n - 1.));
        for (int k = 0; k < 3; k++) jot_push(m, color, jot_real(m, sum[k]));
        jot_set(m, v, "color", color);
        jot_set(m, v, "rough", jot_real(m, sum[3]));
        jot_push(m, covers, v);
    }
    for (size_t i = 0; i < r->waters.n && !x->light.is; i++) if (duty_among(&worn, jot_word_of(m, r->waters.p[i].name))) jot_push(m, waters, said_by(m, recipe_way_RWater(), &r->waters.p[i]));
    if (covers->n) jot_set(m, manifest, "covers", covers);
    if (waters->n) jot_set(m, manifest, "waters", waters);
    if (r->kits.n) { Tree *kits = duty_kits(m, r); if (kits->n) jot_set(m, manifest, "kits", kits); }
    if (r->place && whole && !x->godot && !x->web && !scene(a, x, level, &ground, manifest)) return false;
    if (!r->place && whole && !x->godot && !x->web && level->marks.n) {
        // Nothing but what stands and lies in it: told as a place, it is stood up in one go, its marks where they belong.
        Tree *all = jot_list(m), *one = jot_object(m);
        jot_set(m, one, "scene", jot_words(m, jot_t(level_scene_name(m, rel))));
        jot_push(m, all, one);
        jot_set(m, manifest, "scenes", all);
    }
    for (size_t i = 0; i < ground.n; i++) if (!stage(s, ground.p[i].name, ground.p[i].b.p, ground.p[i].b.n)) return false;
    Words removed = {0}, beside = {0};
    if (!merge(a, x->target, rel, whole, manifest, &removed)) return false;
    if (kit) {
        GodotFiles write = {0};
        Words gone = {0};
        Tree *list = godot_done(kit, whole, &write, &gone);
        for (size_t i = 0; i < write.n; i++) if (!stage(s, write.p[i].name, write.p[i].b.p, write.p[i].b.n)) return false;
        // What Godot was told of a file goes with it.
        for (size_t i = 0; i < removed.n; i++) PUSH(m, beside, jot_fmt(m, "%s.import", removed.p[i]));
        for (size_t i = 0; i < gone.n; i++) if (plain_file(gone.p[i]) && !duty_among(&removed, gone.p[i]) && !duty_among(&beside, gone.p[i]) && !staged(s, gone.p[i]) && !access(jot_fmt(m, "%s/%s", x->target, gone.p[i]), F_OK)) PUSH(m, removed, gone.p[i]);
        jot_set(m, manifest, "beside", list);
    }
    // The manifest is written before any file is moved in: a drive that is full says so while all is still as it was.
    const char *place = jot_fmt(m, "%s/manifest.json", x->target), *beside_it = jot_fmt(m, "%s/.manifest.json.%s.tmp", x->target, service_unlike(m));
    const Text t = jot_text(m, manifest, true);
    going_left(m, x->target, manifest, s, &removed, &beside);
    if ((why = duty_write_new(m, beside_it, t.p, t.n))) return WRONG(a, "%s: %s", place, why);
    const char *going = jot_fmt(m, "%s/%s", x->target, GOING), *here = access(going, F_OK) ? going : NULL;      // of this export alone: it goes if this is refused
    if (!going_kept(m, x->target, &removed, &beside, &why)) { unlink(beside_it); return WRONG(a, "%s: %s", going, why); }
    for (const size_t all = s->l.n; s->l.n; s->l.p++, s->l.n--) {
        // Those that are left are cleared away by whoever began this.
        const Staging *v = &s->l.p[0];
        if (!rename(v->from, v->to)) continue;
        why = service_os(m, errno);
        unlink(beside_it);
        if (here) unlink(here);
        return WRONG(a, "%s: %s%s", v->to, why, s->l.n < all ? jot_fmt(m, ". %zu of the %zu new files are in, beside the manifest of the last export: export again once this is mended", all - s->l.n, all) : "");
    }
    if (guard_trial) guard_trial("export", NULL);
    duty_names_kept(x->target);                                          // before a manifest speaks of them
    if (guard_trial) guard_trial("move", NULL);
    if (rename(beside_it, place)) { why = service_os(m, errno); unlink(beside_it); if (here) unlink(here); return WRONG(a, "%s: %s. The new files are in, and it is still that of the last export: export again once this is mended", place, why); }
    duty_names_kept(x->target);
    // What nobody makes any more goes last: whatever ends this before, each file that a manifest names is there.
    bool gone = true;
    for (int k = 0; k < 2; k++) for (size_t i = 0; i < (k ? &beside : &removed)->n; i++) gone &= !unlink(jot_fmt(m, "%s/%s", x->target, (k ? &beside : &removed)->p[i])) || errno == ENOENT;
    if (gone && removed.n + beside.n) unlink(going);

    Tree *v = jot_object(m), *names = jot_list(m), *pics = jot_list(m);
    for (size_t i = 0; i < out->n; i++) jot_push(m, names, jot_words(m, jot_t(out->p[i].name)));
    for (size_t i = 0; i < x->bodies.n; i++) jot_push(m, names, jot_words(m, jot_t(x->bodies.p[i].name)));
    for (size_t i = out->n; i < assets->n; i++) jot_push(m, names, jot_copy(m, jot_get(assets->p[i].is, "asset")));
    for (size_t i = 0; i < pictured->n; i++) { const Tree *f = jot_get(pictured->p[i].is, "files"); for (size_t k = 0; k < f->n; k++) jot_push(m, pics, jot_copy(m, f->p[k].is)); }
    jot_set(m, v, "dir", jot_words(m, jot_t(x->dir)));
    jot_set(m, v, "written", jot_whole(m, (int64_t)names->n));
    jot_set(m, v, "pictures", pictured->n ? pics : jot_null(m));
    jot_set(m, v, "assets", names);
    duty_warned(m, r, v);
    if (lands) jot_set(m, v, "landscapes", lands);
    const Tree *scenes = list_of(manifest, "scenes"), *own_ = NULL;
    for (size_t i = 0; i < scenes->n && !own_; i++) { const Tree *q = jot_get(scenes->p[i].is, "recipe"); if (jot_none(q) || jot_is(q, rel)) own_ = scenes->p[i].is; }
    if (own_) {
        Tree *o = jot_object(m), *many = jot_object(m);
        const Tree *c = list_of(own_, "copies");
        for (size_t i = 0; i < c->n; i++) { Text n = {"", 0}; jot_word(jot_get(c->p[i].is, "asset"), &n); jot_set(m, many, jot_word_of(m, n), jot_copy(m, jot_get(c->p[i].is, "n"))); }
        jot_set(m, o, "name", jot_copy(m, jot_get(own_, "scene")));
        jot_set(m, o, "puts", jot_whole(m, (int64_t)level->placed.n));
        jot_set(m, o, "copies", many);
        jot_set(m, o, "sky", jot_copy(m, jot_get(jot_get(own_, "sky"), "file")));
        jot_set(m, v, "scene", o);
    }
    if (fx->n) {
        Tree *l = jot_list(m), *slow = jot_list(m);
        for (size_t i = 0; i < fx->n; i++) {
            const Tree *e = fx->p[i].is, *f = jot_get(e, "findings");
            jot_push(m, l, jot_copy(m, jot_get(e, "effect")));
            if (f->kind != JSON_LIST) continue;
            Tree *o = jot_object(m);
            jot_set(m, o, "effect", jot_copy(m, jot_get(e, "effect")));
            jot_set(m, o, "findings", jot_copy(m, f));
            jot_push(m, slow, o);
        }
        jot_set(m, v, "effects", l);
        if (slow->n) jot_set(m, v, "effects_findings", slow);
    } else if (x->godot && r->effects.n) jot_set(m, v, "effects", jot_words(m, jot_t("made in the game for Unreal alone; for Godot, art_effect writes a flipbook of fire, smoke or water")));
    if (x->small.n) {
        // How small, and whether each keeps to what its class may have.
        Tree *l = jot_list(m);
        for (size_t i = 0; i < x->small.n; i++) if (x->small.p[i].file) { Tree *o = jot_object(m); jot_set(m, o, "file", jot_words(m, jot_t(x->small.p[i].file))); const Tree *t = x->small.p[i].is.said; for (size_t k = 0; k < t->n; k++) jot_set_text(m, o, t->p[k].key, jot_copy(m, t->p[k].is)); jot_push(m, l, o); }
        jot_set(m, v, "small", l);
        if (x->web) jot_set(m, v, "web", jot_words(m, jot_t("three.js: GLTFLoader with setMeshoptDecoder(MeshoptDecoder) and setKTX2Loader(..); Babylon.js reads them as they are. Each model is a node by its name; its LODs and UCX_ hulls are nodes outside the scene")));
        if (x->web && (r->place || r->lands.n || r->effects.n)) jot_set(m, v, "left_out", jot_words(m, jot_t("the place itself, its land and its effects: for the web only models are written")));
    }
    const bool scene = r->place || r->lands.n || r->effects.n;
    if (x->any && (left->n || scene || inked)) {
        const char *const what[3] = {left->n ? "stand-ins that turn to the eye" : NULL, scene ? "the place itself and effects" : NULL, inked ? "ink lines (black all over where a program draws both sides; web has them)" : NULL};
        const char *all = "";
        for (int k = 0; k < 3; k++) if (what[k]) all = jot_fmt(m, "%s%s%s", all, *all ? ", " : "", what[k]);
        jot_set(m, v, "left_out", jot_say(m, "what only a game shows right: %s", all));
    }
    if (removed.n) jot_set(m, v, "removed", words(m, &removed));
    if (kit) {
        const char *p = godot_project(m, a->root, x->target);
        size_t n = strlen(a->root);
        while (n > 1 && a->root[n - 1] == '/') n--;
        const char *in = p && strlen(p) > n + 1 ? p + n + 1 : ".";
        jot_set(m, v, "godot", p ? jot_say(m, "nothing to set by hand: the project's next import (the editor, or godot --headless --path %s --import) gives each model its materials, collision, clips with their events, and body", in)
            : jot_words(m, jot_t("copy the whole folder into the project, its .import files too; there is nothing to set by hand there. Exported straight into a project, what is changed there is kept")));
        Words kept = godot_kept(kit), notes = godot_notes(kit);
        if (kept.n) { jot_set(m, v, "kept", words(m, &kept)); jot_set(m, v, "kept_why", jot_words(m, jot_t("changed since they were exported, so left as they are; delete one to have the recipe's again"))); }
        // Said rather than left out in silence.
        if (r->place) PUSH(m, notes, "the place itself (its copies, sky, fog and where things stand) goes to Unreal only; Godot gets its models");
        if (r->covers.n || r->waters.n) PUSH(m, notes, "covers and water are Unreal materials; in Godot they are their plain colour");
        if (notes.n) jot_set(m, v, "notes", words(m, &notes));
    }
    if (x->sifted.taken.n) {
        Tree *l = jot_list(m);
        for (size_t i = 0; i < x->sifted.taken.n; i++) jot_push(m, l, jot_say(m, "%s (accepted: %s)", flaw_line(m, &x->sifted.taken.p[i].is), x->sifted.taken.p[i].why));
        jot_set(m, v, "accepted", l);
    }
    *answer = v;
    return true;
}
