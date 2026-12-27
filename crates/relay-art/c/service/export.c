// `export`: a recipe's files into a folder of the worktree, all or none, with a manifest that says what each is. src/service.rs, `op_export`.
#include "service/in.h"
#include "godot/godot.h"
#include "service/effect.h"
#include <errno.h>
#include <sys/stat.h>
#include <unistd.h>

/// The lists of a manifest, and what names an entry of each; what is put somewhere has no name.
static const char *const LISTS[8][2] = {{"assets", "asset"}, {"figures", "figure"}, {"landscapes", "landscape"}, {"effects", "effect"}, {"placed", ""}, {"covers", "name"}, {"waters", "name"}, {"scenes", "scene"}};

/// Every file is written under a temporary name first, then all are moved in at once. Files that were not moved in are removed again, however the
/// export ends.
typedef struct { const char *from, *to; } Staging;
LIST(Staging, Stagings);
typedef struct { Ask *a; const char *target; Stagings l; } Staged;
static bool stage(Staged *s, const char *name, const void *p, size_t n) {
    Mem *m = s->a->m;
    const char *to = tree_fmt(m, "%s/%s", s->target, name);
    struct stat st;
    Bytes b;
    // What lies there already, to the byte, stays: nobody has to look at it again.
    if (!stat(to, &st) && (uint64_t)st.st_size == n && !service_read(m, to, false, &b) && b.n == n && !memcmp(b.p, p, n)) return true;
    const char *tmp = tree_fmt(m, "%s/.%s.%s.tmp", s->target, name, service_unlike(m)), *why = ask_write_new(m, tmp, p, n);
    if (why) { unlink(tmp); return WRONG(s->a, "%s: %s", tmp, why); }
    PUSH(m, s->l, (Staging){tmp, to});
    return true;
}
static void clear(Staged *s) { for (size_t i = 0; i < s->l.n; i++) unlink(s->l.p[i].from); }

static const Tree *list_of(const Tree *m, const char *key) { static const Tree NONE_ = {.kind = JSON_LIST}; const Tree *l = tree_get(m, key); return l->kind == JSON_LIST ? l : &NONE_; }
static void file_in(Mem *m, const Tree *v, Words *out) { Text t; if (tree_word(v, &t)) PUSH(m, *out, tree_word_of(m, t)); }
static void files_in(Mem *m, const Tree *of, Words *out) { for (size_t i = 0; of->kind == JSON_OBJECT && i < of->n; i++) file_in(m, of->p[i].is, out); }
/// Every file a manifest says its export made.
static Words made_files(Mem *m, const Tree *of) {
    Words o = {0};
    for (int k = 0; k < 3; k++) {
        const Tree *l = list_of(of, LISTS[k][0]);
        for (size_t i = 0; i < l->n; i++) {
            const Tree *e = l->p[i].is, *far = list_of(e, "lods"), *strands = tree_get(e, "strands");
            file_in(m, tree_get(e, "file"), &o);
            for (size_t n = 0; n < far->n; n++) file_in(m, tree_get(far->p[n].is, "file"), &o);
            file_in(m, tree_get(strands, "file"), &o);
            file_in(m, tree_get(tree_get(strands, "guides"), "file"), &o);
        }
    }
    const Tree *l = list_of(of, "landscapes");
    for (size_t i = 0; i < l->n; i++) files_in(m, tree_get(l->p[i].is, "masks"), &o);
    l = list_of(of, "scenes");
    for (size_t i = 0; i < l->n; i++) {
        const Tree *c = list_of(l->p[i].is, "copies");
        for (size_t n = 0; n < c->n; n++) file_in(m, tree_get(c->p[n].is, "file"), &o);
        file_in(m, tree_get(tree_get(l->p[i].is, "sky"), "file"), &o);
    }
    const Tree *t = tree_get(of, "textures");
    for (size_t i = 0; t->kind == JSON_OBJECT && i < t->n; i++) { const Tree *f = list_of(t->p[i].is, "files"); for (size_t n = 0; n < f->n; n++) file_in(m, f->p[n].is, &o); }
    l = list_of(of, "effects");
    for (size_t i = 0; i < l->n; i++) files_in(m, tree_get(l->p[i].is, "pictures"), &o);
    return o;
}
/// A name with no folder in it: only such files are removed from an export folder.
static bool plain_file(const char *n) { return *n && *n != '.' && !strchr(n, '/') && !strchr(n, '\\') && strcmp(n, "manifest.json"); }

/// What a game's material needs to look so, for those of `mats` that say it.
static bool needed(Mem *m, Tree *v, const RStuffs *of, const Words *mats) {
    Tree *all = tree_object(m);
    for (size_t i = 0; i < of->n; i++) {
        const char *n = tree_word_of(m, of->p[i].name);
        if (!ask_among(mats, n)) continue;
        JsonOut o = json_out(m, false);
        JsonWrong w;
        stuff_doc_put(&o, stuff_needs(m, &of->p[i]));
        Tree *t = tree_read(m, (Text){(const char *)o.to.p, o.to.n}, &w);
        if (t) tree_set(m, all, n, t);
    }
    if (all->n) tree_set(m, v, "materials", all);
    return all->n;
}
static const char *hex(Mem *m, const uint8_t b[32]) { char t[65]; for (int i = 0; i < 32; i++) snprintf(t + 2 * i, 3, "%02x", b[i]); return tree_word_of(m, tree_t(t)); }
static Tree *words(Mem *m, const Words *l) { Tree *o = tree_list(m); for (size_t i = 0; i < l->n; i++) tree_push(m, o, tree_words(m, tree_t(l->p[i]))); return o; }
static Tree *said_by(Mem *m, const Way *way, const void *x) {
    JsonOut j = json_out(m, false);
    JsonWrong w;
    recipe_json(&j, way, x);
    Tree *t = tree_read(m, (Text){(const char *)j.to.p, j.to.n}, &w);
    return t ? t : tree_null(m);
}
static double near6(double x) { double y = round(x * 1e6) / 1e6; return y == 0. ? 0. : y; }
/// Where a thing that is put stands, as Unreal has it: centimetres, and a quaternion x y z w. src/place/out.rs, `there`.
static Tree *stands(Mem *m, D3 at, D3 rot) {
    Xf f = xf_at(at, rot);
    D3 col[2], turn[3];
    for (int k = 0; k < 2; k++) col[k] = d3(f.m[0][k], f.m[1][k], f.m[2][k]);
#define CROSS(a, b) d3((a).c[1] * (b).c[2] - (a).c[2] * (b).c[1], (a).c[2] * (b).c[0] - (a).c[0] * (b).c[2], (a).c[0] * (b).c[1] - (a).c[1] * (b).c[0])
#define ONE_LONG(v) ({ D3 v_ = (v); double l_ = fmax(sqrt(v_.c[0] * v_.c[0] + v_.c[1] * v_.c[1] + v_.c[2] * v_.c[2]), 1e-12); d3(v_.c[0] / l_, v_.c[1] / l_, v_.c[2] / l_); })
    turn[0] = ONE_LONG(col[0]);
    turn[2] = ONE_LONG(CROSS(turn[0], col[1]));
    turn[1] = CROSS(turn[2], turn[0]);
#define R(i, k) turn[k].c[i]
    // From the largest of its four, so that nothing is divided by next to nothing.
    double four[4] = {1. + R(0, 0) - R(1, 1) - R(2, 2), 1. - R(0, 0) + R(1, 1) - R(2, 2), 1. - R(0, 0) - R(1, 1) + R(2, 2), 1. + R(0, 0) + R(1, 1) + R(2, 2)};
    int most_ = 0;
    for (int b = 0; b < 4; b++) if (four[b] > four[most_]) most_ = b;
    double q[4][4] = {{four[0], R(0, 1) + R(1, 0), R(0, 2) + R(2, 0), R(2, 1) - R(1, 2)}, {R(0, 1) + R(1, 0), four[1], R(1, 2) + R(2, 1), R(0, 2) - R(2, 0)},
        {R(0, 2) + R(2, 0), R(1, 2) + R(2, 1), four[2], R(1, 0) - R(0, 1)}, {R(2, 1) - R(1, 2), R(0, 2) - R(2, 0), R(1, 0) - R(0, 1), four[3]}};
    double k = 0.5 / sqrt(fmax(four[most_], 1e-12));
    // In a mirror that turns Y round, a turn about Y stays and the other two go the other way.
    double where[3] = {f.m[0][3] * 100., -f.m[1][3] * 100., f.m[2][3] * 100.}, quat[4] = {-q[most_][0] * k, q[most_][1] * k, -q[most_][2] * k, q[most_][3] * k};
    Tree *v = tree_object(m), *a = tree_list(m), *b = tree_list(m);
    for (int i = 0; i < 3; i++) tree_push(m, a, tree_real(m, near6(where[i])));
    for (int i = 0; i < 4; i++) tree_push(m, b, tree_real(m, near6(quat[i])));
    tree_set(m, v, "location", a);
    tree_set(m, v, "quat", b);
    return v;
}

/// Whose an entry is, where it does not say so itself: `whose`.
static bool own(const Tree *e, const char *whose, const char *rel) { Text t; return tree_word(tree_get(e, "recipe"), &t) ? recipe_is(t, rel) : !strcmp(whose, rel); }
static void sign(Mem *m, Tree *e, const char *rel) { if (tree_none(tree_get(e, "recipe"))) tree_set(m, e, "recipe", tree_words(m, tree_t(rel))); }
/// What this folder held: what other recipes put there stays, each saying whose it is; of this one a partial export keeps the entries it did not
/// make, and a whole one removes the files it made last time and not now.
static void merge(Mem *m, const char *target, const char *rel, bool whole, Tree *manifest, Words *removed) {
    Bytes b;
    JsonWrong w;
    Text t;
    if (service_read(m, tree_fmt(m, "%s/manifest.json", target), false, &b)) return;
    Tree *before = tree_read(m, (Text){(const char *)b.p, b.n}, &w);
    if (!before || (!tree_same(tree_get(before, "for"), tree_get(manifest, "for")) && !tree_is(tree_get(before, "recipe"), rel))) return;
    const char *whose = tree_word(tree_get(before, "recipe"), &t) ? tree_word_of(m, t) : "";
    bool shared = strcmp(whose, rel) != 0;
    for (int k = 0; k < 8; k++) { const Tree *l = list_of(before, LISTS[k][0]); for (size_t i = 0; i < l->n; i++) shared |= !own(l->p[i].is, whose, rel); }
    for (int k = 0; k < 8; k++) {
        const char *key = LISTS[k][1];
        const Tree *was = list_of(before, LISTS[k][0]), *is = list_of(manifest, LISTS[k][0]);
        Tree *fresh = tree_copy(m, is), *kept = tree_list(m);
        for (size_t i = 0; shared && i < fresh->n; i++) sign(m, fresh->p[i].is, rel);
        for (size_t i = 0; i < was->n; i++) {
            const Tree *e = was->p[i].is;
            bool stays = !own(e, whose, rel) || (*key && !whole);
            for (size_t n = 0; *key && stays && n < fresh->n; n++) stays = !tree_same(tree_get(fresh->p[n].is, key), tree_get(e, key));
            if (!stays) continue;
            Tree *c = tree_copy(m, e);
            if (strcmp(whose, rel)) sign(m, c, whose);
            tree_push(m, kept, c);
        }
        for (size_t i = 0; i < fresh->n; i++) tree_push(m, kept, fresh->p[i].is);
        if (kept->n) tree_set(m, manifest, LISTS[k][0], kept);
    }
    const Tree *was = tree_get(before, "textures"), *is = tree_get(manifest, "textures");
    Tree *fresh = is->kind == JSON_OBJECT ? tree_copy(m, is) : tree_object(m);
    for (size_t i = 0; shared && i < fresh->n; i++) sign(m, fresh->p[i].is, rel);
    for (size_t i = 0; was->kind == JSON_OBJECT && i < was->n; i++) {
        const Tree *e = was->p[i].is;
        bool there_ = false;
        for (size_t n = 0; n < fresh->n; n++) there_ |= tree_alike(fresh->p[n].key, was->p[i].key);
        if ((own(e, whose, rel) && whole) || there_) continue;
        Tree *c = tree_copy(m, e);
        if (strcmp(whose, rel)) sign(m, c, whose);
        tree_set_text(m, fresh, was->p[i].key, c);
    }
    if (fresh->n) tree_set(m, manifest, "textures", fresh);
    if (!whole) return;
    for (int k = 0; k < 9; k++) {
        Tree *l = tree_there(before, k < 8 ? LISTS[k][0] : "textures");
        if (!l || l->kind != (k < 8 ? JSON_LIST : JSON_OBJECT)) continue;
        size_t to = 0;
        for (size_t i = 0; i < l->n; i++) if (own(l->p[i].is, whose, rel)) l->p[to++] = l->p[i];
        l->n = to;
    }
    Words now = made_files(m, manifest), then = made_files(m, before);
    for (size_t i = 0; i < then.n; i++) if (!ask_among(&now, then.p[i]) && plain_file(then.p[i]) && !unlink(tree_fmt(m, "%s/%s", target, then.p[i]))) PUSH(m, *removed, then.p[i]);
}

static const Data *layer_of(const Mesh *m, const char *name, uint32_t kind) { const Layer *l = mesh_layer(m, name); return l && l->data.kind == kind ? &l->data : NULL; }
typedef struct { const char *stem; const Maps *of; } Pictured;
LIST(Pictured, Pictureds);
static void pictures_of(Mem *m, const Maps *x, bool godot, Pictureds *out) {
    for (size_t i = 0; i <= x->others.n; i++) {
        const Maps *o = i ? &x->others.p[i - 1] : x;
        if (godot || o->out != OUT_GLB) PUSH(m, *out, (Pictured){tree_fmt(m, "T_%s", sheet_bare(o->material)), o});
    }
}
static bool same_files(const Maps *a, const Maps *b) {
    bool same = a->files.n == b->files.n;
    for (size_t i = 0; same && i < a->files.n; i++) { const Pic *x = &a->files.p[i], *y = &b->files.p[i]; same = x->is == y->is && x->png.n == y->png.n && !memcmp(x->png.p, y->png.p, x->png.n); }
    return same;
}

typedef struct { Made made; Words only; const char *rel, *dir, *target; bool godot, force; Sifted sifted; GodotKit *kit; } Export;
static bool written(Ask *a, Export *x, Staged *s, Tree **answer);
Tree *op_export(Ask *a) {
    Mem *m = a->m;
    Export x = {.rel = ask_said(a, a->req, "recipe"), .dir = ask_said(a, a->req, "dir")};
    Accepts accepted;
    CheckConfig cfg;
    if (!x.rel) return WRONG(a, "export needs recipe");
    if (!x.dir) return WRONG(a, "export needs dir, inside the worktree");
    // What it was: every failing check waived at once, in silence.
    x.force = tree_yes(tree_get(a->req, "force"));
    if (!fault_accepts(a, &accepted)) return NULL;
    const char *engine = ask_said(a, a->req, "engine");
    x.godot = engine && !strcmp(engine, "godot");
    if (engine && !x.godot && strcmp(engine, "unreal")) return WRONG(a, "engine is \"unreal\" or \"godot\", not %s", tree_quoted(m, tree_t(engine)));
    // Where it goes is known before anything is built: a wrong folder costs no build.
    if (!ask_config(a, &cfg) || !service_inside(m, a->root, tree_t(x.dir), &a->wrong)) return NULL;
    x.only = ask_names(a, "assets");
    if (!ask_made(a, x.rel, &x.only, &x.made)) return NULL;
    const RRecipe *r = x.made.r.recipe;
    Faults faults = {0};
    for (size_t i = 0; i < x.made.ones.n; i++) {
        const BuiltOne *o = &x.made.ones.p[i];
        CheckSaid c = check_asset(m, o->built, ask_asset(r, o->name), check_rules(&cfg, o->name), a->tool->threads);
        fault_in(m, o->name, NULL, check_findings(m, &c.findings), &faults);
    }
    if (ask_later_in(a, &x.made, &x.only, true)) return NULL;
    for (size_t i = 0; i < r->lands.n; i++) if (!x.only.n || ask_among(&x.only, tree_word_of(m, r->lands.p[i].a))) return op_not_yet(a, "the files of lands");
    // A brief holds an export back until all it asks for is there, which nothing here can tell yet: so it holds back whatever it speaks of.
    Bytes b;
    JsonWrong w;
    if (!service_read(m, tree_fmt(m, "%s/art.brief.json", a->root), false, &b)) {
        const Tree *all = tree_read(m, (Text){(const char *)b.p, b.n}, &w);
        if (!all || all->kind != JSON_OBJECT) return WRONG(a, "art.brief.json is not JSON as art_brief writes it: mend it by hand or take it from git");
        if (tree_get(all, x.rel)->kind == JSON_OBJECT) return op_not_yet(a, "brief (this recipe has one in art.brief.json)");
    }
    x.sifted = fault_sift(m, faults, &accepted);
    if (x.sifted.left.n) { a->wrong = fault_refusal(m, &x.sifted, x.force); return NULL; }
    if (!(x.target = service_inside(m, a->root, tree_t(x.dir), &a->wrong))) return NULL;
    const char *why = service_folder(m, x.target);
    if (why) return WRONG(a, "%s: %s", x.dir, why);
    Staged s = {a, x.target, {0}};
    Tree *v = NULL;
    bool ok = written(a, &x, &s, &v);
    clear(&s);
    return ok ? v : NULL;
}

static bool effects(Ask *a, const Export *x, Staged *s, Tree *out) {
    Mem *m = a->m;
    const RRecipe *r = x->made.r.recipe;
    Words had = {0};
    EffectThings things = {0};
    for (size_t i = 0; i < x->made.ones.n && r->effects.n; i++) {
        const BuiltOne *o = &x->made.ones.p[i];
        const Built *b = o->built;
        const RAssetRecipe *is = ask_asset(r, o->name);
        const Data *part = layer_of(&b->mesh, "part", OF_U32), *mat = layer_of(&b->mesh, "mat", OF_U32);
        EffectThing t = {.name = o->name, .mesh = &b->mesh};
        size_t faces = faces_of(&b->mesh);
        if (is && part) {
            // Painted, it has one material; what each part of it was made of is in the recipe.
            for (size_t p = 0; p < is->parts.n; p++) {
                const RPart *q = &is->parts.p[p];
                const char *n[2] = {tree_word_of(m, q->mat), q->inside.is ? tree_word_of(m, q->inside.v) : NULL};
                for (int k = 0; k < 2; k++) if (n[k]) { bool there_ = false; for (size_t e = 0; e < t.mats.n; e++) there_ |= !strcmp(t.mats.p[e], n[k]); if (!there_) PUSH(m, t.mats, n[k]); }
            }
            for (size_t f = 0; f < faces; f++) {
                uint32_t p = AT(part->u32, f), of = UINT32_MAX;
                if (p < is->parts.n) { const char *n = tree_word_of(m, is->parts.p[p].mat); of = 0; for (size_t e = t.mats.n; e--;) if (!strcmp(t.mats.p[e], n)) of = (uint32_t)e; }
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
        if (x->only.n && !ask_among(&x->only, tree_word_of(m, e->name))) continue;
        Tree *v = service_effect_out(m, &e->ask, e->name, &things, a->tool->threads, &files, &why);
        if (!v) return WRONG(a, "%s", why);
        for (size_t k = 0; k < files.n; k++) if (!ask_among(&had, files.p[k].name)) { PUSH(m, had, files.p[k].name); if (!stage(s, files.p[k].name, files.p[k].b.p, files.p[k].b.n)) return false; }
        tree_push(m, out, v);
    }
    return true;
}
static bool written(Ask *a, Export *x, Staged *s, Tree **answer) {
    Mem *m = a->m;
    const RRecipe *r = x->made.r.recipe;
    const BuiltOnes *out = &x->made.ones;
    const char *rel = x->rel;
    bool whole = !x->only.n;
    // For Godot, what its importer does not read goes beside the models (c/godot).
    GodotKit *kit = x->godot ? godot_kit(m, x->target, rel) : NULL;
    Pictureds tiles = {0}, pictures = {0};
    for (size_t i = 0; i < r->tiles.n; i++) {
        const RTile *t = &r->tiles.p[i];
        const char *name = tree_word_of(m, t->name);
        bool cached;
        if (!whole && !ask_among(&x->only, name)) continue;
        Maps *maps = NEW(m, Maps, {0});
        if (!ask_tile(a, t, maps, &cached)) return false;
        if (kit) godot_tile(kit, name, maps, t->metres);
        PUSH(m, tiles, (Pictured){name, maps});
    }
    Tree *wears = tree_object(m), *assets = tree_list(m), *pictured = tree_object(m), *manifest = tree_object(m), *fx = tree_list(m);
    for (size_t i = 0; i < out->n; i++) {
        const BuiltOne *o = &out->p[i];
        const Built *b = o->built;
        GodotFiles files = {0}, far = {0};
        for (size_t k = 0; k < b->far.n; k++) PUSH(m, far, (GodotFile){tree_fmt(m, "%s_LOD%zu.glb", o->name, k + 1), b->far.p[k].glb});
        if (kit) {
            const char *cut = o->is_piece ? tree_fmt(m, "%s", o->name) : NULL;
            char *at = NULL;
            for (char *p = (char *)(uintptr_t)cut; p && (p = strstr(p, "_S")); p++) at = p;
            if (at) *at = 0;
            tree_set(m, wears, o->name, godot_model(kit, &(GodotModel){.name = o->name, .glb = &b->glb, .far = far, .maps = b->painted ? &b->maps : NULL, .whole = at ? cut : NULL}, &files));
        } else {
            PUSH(m, files, (GodotFile){tree_fmt(m, "%s.glb", o->name), b->glb});
            for (size_t k = 0; k < far.n; k++) PUSH(m, files, far.p[k]);
        }
        for (size_t k = 0; k < files.n; k++) if (!stage(s, files.p[k].name, files.p[k].b.p, files.p[k].b.n)) return false;
    }
    // Pictures that go beside their models, and those that repeat. In Godot a model's sparser versions and its pieces wear them too, so there they
    // are all files.
    for (size_t i = 0; i < out->n; i++) if (out->p[i].built->painted) pictures_of(m, &out->p[i].built->maps, x->godot, &pictures);
    for (size_t i = 0; i < tiles.n; i++) PUSH(m, pictures, tiles.p[i]);
    for (size_t i = 0; i < pictures.n; i++) {
        const Pictured *p = &pictures.p[i];
        size_t k = 0;
        while (k < i && strcmp(pictures.p[k].stem, p->stem)) k++;
        // A lamp hung on a body has the pictures of the lamp by itself.
        if (k < i) {
            if (same_files(pictures.p[k].of, p->of)) continue;
            return WRONG(a, "two models would both write %s_*.png with other pictures in them: give one another name, SM_X and SK_X are both X to a picture", p->stem);
        }
        SheetFiles l = sheet_beside(m, p->of, x->godot, grain_file, a->tool->threads);
        Tree *all = tree_list(m), *v = tree_object(m);
        for (k = 0; k < l.n; k++) {
            const char *name = tree_fmt(m, "%s_%s", p->stem, l.p[k].end);
            if (!stage(s, name, l.p[k].b.p, l.p[k].b.n)) return false;
            if (kit) godot_picture(kit, name);
            tree_push(m, all, tree_words(m, tree_t(name)));
        }
        tree_set(m, v, "files", all);
        tree_set(m, v, "size", tree_whole(m, p->of->size));
        tree_set(m, v, "material", tree_words(m, tree_t(p->of->material)));
        tree_set(m, v, "green", tree_words(m, tree_t(x->godot || p->of->green == GREEN_GODOT ? "godot" : "unreal")));
        tree_set(m, pictured, p->stem, v);
    }
    // Effects: the pictures they are made of, and in numbers what the game's particles are to be.
    if (!x->godot && !effects(a, x, s, fx)) return false;
    // The text as it lies there now, which is what whoever reads the hash compares.
    Bytes text;
    const char *path = service_inside(m, a->root, tree_t(rel), &a->wrong), *why;
    if (!path) return false;
    if ((why = service_read(m, path, true, &text))) return WRONG(a, "%s: %s", rel, why);
    ShelfKey hash = shelf_key(text.p, text.n);
    tree_set(m, manifest, "recipe", tree_words(m, tree_t(rel)));
    tree_set(m, manifest, "recipe_hash", tree_words(m, tree_t(hex(m, hash.b))));
    tree_set(m, manifest, "engine", tree_words(m, tree_t(TOLD_ENGINE)));
    tree_set(m, manifest, "for", tree_words(m, tree_t(x->godot ? "godot" : "unreal")));
    for (size_t i = 0; i < out->n; i++) {
        const BuiltOne *o = &out->p[i];
        const Built *b = o->built;
        Tree *v = tree_object(m), *l = tree_list(m);
        tree_set(m, v, "asset", tree_words(m, tree_t(o->name)));
        tree_set(m, v, "file", tree_say(m, "%s.glb", o->name));
        tree_set(m, v, "key", tree_words(m, tree_t(hex(m, b->key))));
        tree_set(m, v, "tris", tree_whole(m, (int64_t)b->report.tris));
        tree_set(m, v, "ucx", tree_whole(m, (int64_t)b->collision.n));
        for (size_t k = 0; k < b->far.n; k++) {
            Tree *f = tree_object(m);
            tree_set(m, f, "file", tree_say(m, "%s_LOD%zu.glb", o->name, k + 1));
            tree_set(m, f, "tris", tree_whole(m, (int64_t)b->far.p[k].tris));
            tree_push(m, l, f);
        }
        if (l->n) tree_set(m, v, "lods", l);
        needed(m, v, &b->stuffs, &b->mats);
        if (kit) tree_set(m, v, "wears", tree_copy(m, tree_get(wears, o->name)));
        // Where a broken piece stood in the whole, to put it back there.
        if (o->is_piece) { float at[3]; for (int k = 0; k < 3; k++) at[k] = roundf(o->at.c[k] * 1e5f) / 1e5f; tree_set(m, v, "at", tree_reals32(m, at, 3)); }
        Tree *taken = fault_accepted(m, &x->sifted, o->name);
        if (taken) tree_set(m, v, "accepted", taken);
        tree_push(m, assets, v);
    }
    tree_set(m, manifest, "assets", assets);
    if (pictured->n) tree_set(m, manifest, "textures", pictured);
    if (fx->n) tree_set(m, manifest, "effects", tree_copy(m, fx));
    if (r->placed.n) {
        Tree *l = tree_list(m);
        for (size_t i = 0; i < r->placed.n; i++) {
            const RPlaced *p = &r->placed.p[i];
            const Tree *all = said_by(m, recipe_way_RPlaced(), p);
            static const char *const KEYS[] = {"at", "rot", "kind", "props"};
            Tree *v = tree_object(m);
            tree_set(m, v, "asset", tree_words(m, p->mesh));
            for (int k = 0; k < 4; k++) tree_set(m, v, KEYS[k], tree_copy(m, tree_get(all, KEYS[k])));
            tree_set(m, v, "unreal", stands(m, d3(p->at.c[0], p->at.c[1], p->at.c[2]), d3(p->rot.c[0], p->rot.c[1], p->rot.c[2])));
            tree_push(m, l, v);
        }
        tree_set(m, manifest, "placed", l);
    }
    // Materials that are laid on by rule, and water: a file has only their plain colour, the engine's own material is made from this.
    Tree *covers = tree_list(m), *waters = tree_list(m);
    Words worn = {0};
    for (size_t i = 0; i < out->n; i++) for (size_t k = 0; k < out->p[i].built->mats.n; k++) PUSH(m, worn, out->p[i].built->mats.p[k]);
    for (size_t i = 0; i < r->covers.n; i++) {
        const RCover *c = &r->covers.p[i];
        if (!ask_among(&worn, tree_word_of(m, c->name))) continue;
        Tree *v = said_by(m, recipe_way_RCover(), c), *color = tree_list(m);
        double n = (double)c->coats.n, sum[4] = {-0., -0., -0., -0.};
        for (int k = 0; k < 4; k++) for (size_t q = 0; q < c->coats.n; q++) sum[k] += (double)c->coats.p[q].mean.c[k] * (n == 1. ? 1. : !q ? 0.55 : 0.45 / (n - 1.));
        for (int k = 0; k < 3; k++) tree_push(m, color, tree_real(m, sum[k]));
        tree_set(m, v, "color", color);
        tree_set(m, v, "rough", tree_real(m, sum[3]));
        tree_push(m, covers, v);
    }
    for (size_t i = 0; i < r->waters.n; i++) if (ask_among(&worn, tree_word_of(m, r->waters.p[i].name))) tree_push(m, waters, said_by(m, recipe_way_RWater(), &r->waters.p[i]));
    if (covers->n) tree_set(m, manifest, "covers", covers);
    if (waters->n) tree_set(m, manifest, "waters", waters);
    Words removed = {0};
    merge(m, x->target, rel, whole, manifest, &removed);
    if (kit) {
        GodotFiles write = {0};
        Words gone = {0};
        Tree *list = godot_done(kit, whole, &write, &gone);
        for (size_t i = 0; i < write.n; i++) if (!stage(s, write.p[i].name, write.p[i].b.p, write.p[i].b.n)) return false;
        // What Godot was told of a file goes with it.
        for (size_t i = 0; i < removed.n; i++) unlink(tree_fmt(m, "%s/%s.import", x->target, removed.p[i]));
        for (size_t i = 0; i < gone.n; i++) if (plain_file(gone.p[i]) && !unlink(tree_fmt(m, "%s/%s", x->target, gone.p[i]))) PUSH(m, removed, gone.p[i]);
        tree_set(m, manifest, "beside", list);
    }
    while (s->l.n) {
        // Those that are left are cleared away by whoever began this.
        const Staging *v = &s->l.p[0];
        if (rename(v->from, v->to)) return WRONG(a, "%s: %s", v->to, service_os(m, errno));
        s->l.p++;
        s->l.n--;
    }
    Text t = tree_text(m, manifest, true);
    if ((why = service_write(m, tree_fmt(m, "%s/manifest.json", x->target), t.p, t.n))) return WRONG(a, "%s", why);

    Tree *v = tree_object(m), *names = tree_list(m), *pics = tree_list(m);
    Words made = {0};
    for (size_t i = 0; i < out->n; i++) { tree_push(m, names, tree_words(m, tree_t(out->p[i].name))); PUSH(m, made, out->p[i].name); }
    for (size_t i = 0; i < pictured->n; i++) { const Tree *f = tree_get(pictured->p[i].is, "files"); for (size_t k = 0; k < f->n; k++) tree_push(m, pics, tree_copy(m, f->p[k].is)); }
    tree_set(m, v, "dir", tree_words(m, tree_t(x->dir)));
    tree_set(m, v, "written", tree_whole(m, (int64_t)out->n));
    tree_set(m, v, "pictures", pictured->n ? pics : tree_null(m));
    tree_set(m, v, "assets", names);
    if (fx->n) {
        Tree *l = tree_list(m), *slow = tree_list(m);
        for (size_t i = 0; i < fx->n; i++) {
            const Tree *e = fx->p[i].is, *f = tree_get(e, "findings");
            tree_push(m, l, tree_copy(m, tree_get(e, "effect")));
            if (f->kind != JSON_LIST) continue;
            Tree *o = tree_object(m);
            tree_set(m, o, "effect", tree_copy(m, tree_get(e, "effect")));
            tree_set(m, o, "findings", tree_copy(m, f));
            tree_push(m, slow, o);
        }
        tree_set(m, v, "effects", l);
        if (slow->n) tree_set(m, v, "effects_findings", slow);
    } else if (x->godot && r->effects.n) tree_set(m, v, "effects", tree_words(m, tree_t("made in the game for Unreal alone; for Godot, art_effect writes a flipbook of fire, smoke or water")));
    if (removed.n) tree_set(m, v, "removed", words(m, &removed));
    if (kit) {
        const char *p = godot_project(m, a->root, x->target);
        size_t n = strlen(a->root);
        while (n > 1 && a->root[n - 1] == '/') n--;
        const char *in = p && strlen(p) > n + 1 ? p + n + 1 : ".";
        tree_set(m, v, "godot", p ? tree_say(m, "nothing to set by hand: the project's next import (the editor, or godot --headless --path %s --import) gives each model its materials, collision, clips with their events, and body", in)
            : tree_words(m, tree_t("copy the whole folder into the project, its .import files too; there is nothing to set by hand there. Exported straight into a project, what is changed there is kept")));
        Words kept = godot_kept(kit), notes = godot_notes(kit);
        if (kept.n) { tree_set(m, v, "kept", words(m, &kept)); tree_set(m, v, "kept_why", tree_words(m, tree_t("changed since they were exported, so left as they are; delete one to have the recipe's again"))); }
        // Said rather than left out in silence.
        if (r->covers.n || r->waters.n) PUSH(m, notes, "covers and water are Unreal materials; in Godot they are their plain colour");
        if (notes.n) tree_set(m, v, "notes", words(m, &notes));
    }
    if (x->sifted.taken.n) {
        Tree *l = tree_list(m);
        for (size_t i = 0; i < x->sifted.taken.n; i++) tree_push(m, l, tree_say(m, "%s (accepted: %s)", fault_line(m, &x->sifted.taken.p[i].is), x->sifted.taken.p[i].why));
        tree_set(m, v, "accepted", l);
    }
    Tree *passes = fault_record(a, rel, &made, whole, &x->sifted);
    if (!passes) {
        Text why_ = {"", 0};
        tree_word(tree_get(tree_get(a->wrong, "error"), "message"), &why_);
        tree_set(m, v, "note", tree_say(m, "the files are written, but what was accepted is not recorded for ue_film: %.*s", TREE_T(why_)));
        a->wrong = NULL;
    } else if (passes->n) tree_set(m, v, "accepted_before_passes_now", passes);
    if (x->sifted.unused.n) tree_set(m, v, "accept_met_nothing", words(m, &x->sifted.unused));
    if (x->force) tree_set(m, v, "force", tree_words(m, tree_t("does nothing any more: no check failed that accept did not name")));
    *answer = v;
    return true;
}
