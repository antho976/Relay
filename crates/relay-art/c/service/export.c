// `export`: a recipe's files into a folder of the worktree, all or none, with a manifest that says what each is. src/service.rs, `duty_do_export`.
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
typedef struct { Duty *a; const char *target; Stagings l; } Staged;
static bool stage(Staged *s, const char *name, const void *p, size_t n) {
    Mem *m = s->a->m;
    const char *to = jot_fmt(m, "%s/%s", s->target, name);
    struct stat st;
    Bytes b;
    // What lies there already, to the byte, stays: nobody has to look at it again.
    if (!stat(to, &st) && (uint64_t)st.st_size == n && !service_read(m, to, false, &b) && b.n == n && !memcmp(b.p, p, n)) return true;
    const char *tmp = jot_fmt(m, "%s/.%s.%s.tmp", s->target, name, service_unlike(m)), *why = duty_write_new(m, tmp, p, n);
    if (why) { unlink(tmp); return WRONG(s->a, "%s: %s", tmp, why); }
    PUSH(m, s->l, (Staging){tmp, to});
    return true;
}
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
    Tree *v = jot_object(m), *a = jot_list(m), *b = jot_list(m);
    for (int i = 0; i < 3; i++) jot_push(m, a, jot_real(m, near6(where[i])));
    for (int i = 0; i < 4; i++) jot_push(m, b, jot_real(m, near6(quat[i])));
    jot_set(m, v, "location", a);
    jot_set(m, v, "quat", b);
    return v;
}

/// Whose an entry is, where it does not say so itself: `whose`.
static bool own(const Tree *e, const char *whose, const char *rel) { Text t; return jot_word(jot_get(e, "recipe"), &t) ? recipe_is(t, rel) : !strcmp(whose, rel); }
static void sign(Mem *m, Tree *e, const char *rel) { if (jot_none(jot_get(e, "recipe"))) jot_set(m, e, "recipe", jot_words(m, jot_t(rel))); }
/// What this folder held: what other recipes put there stays, each saying whose it is; of this one a partial export keeps the entries it did not
/// make, and a whole one removes the files it made last time and not now.
static void merge(Mem *m, const char *target, const char *rel, bool whole, Tree *manifest, Words *removed) {
    Bytes b;
    JsonWrong w;
    Text t;
    if (service_read(m, jot_fmt(m, "%s/manifest.json", target), false, &b)) return;
    Tree *before = jot_read(m, (Text){(const char *)b.p, b.n}, &w);
    if (!before || (!jot_same(jot_get(before, "for"), jot_get(manifest, "for")) && !jot_is(jot_get(before, "recipe"), rel))) return;
    const char *whose = jot_word(jot_get(before, "recipe"), &t) ? jot_word_of(m, t) : "";
    bool shared = strcmp(whose, rel) != 0;
    for (int k = 0; k < 8; k++) { const Tree *l = list_of(before, LISTS[k][0]); for (size_t i = 0; i < l->n; i++) shared |= !own(l->p[i].is, whose, rel); }
    for (int k = 0; k < 8; k++) {
        const char *key = LISTS[k][1];
        const Tree *was = list_of(before, LISTS[k][0]), *is = list_of(manifest, LISTS[k][0]);
        Tree *fresh = jot_copy(m, is), *kept = jot_list(m);
        for (size_t i = 0; shared && i < fresh->n; i++) sign(m, fresh->p[i].is, rel);
        for (size_t i = 0; i < was->n; i++) {
            const Tree *e = was->p[i].is;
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
        if ((own(e, whose, rel) && whole) || there_) continue;
        Tree *c = jot_copy(m, e);
        if (strcmp(whose, rel)) sign(m, c, whose);
        jot_set_text(m, fresh, was->p[i].key, c);
    }
    if (fresh->n) jot_set(m, manifest, "textures", fresh);
    if (!whole) return;
    for (int k = 0; k < 9; k++) {
        Tree *l = jot_there(before, k < 8 ? LISTS[k][0] : "textures");
        if (!l || l->kind != (k < 8 ? JSON_LIST : JSON_OBJECT)) continue;
        size_t to = 0;
        for (size_t i = 0; i < l->n; i++) if (own(l->p[i].is, whose, rel)) l->p[to++] = l->p[i];
        l->n = to;
    }
    Words now = made_files(m, manifest), then = made_files(m, before);
    for (size_t i = 0; i < then.n; i++) if (!duty_among(&now, then.p[i]) && plain_file(then.p[i]) && !unlink(jot_fmt(m, "%s/%s", target, then.p[i]))) PUSH(m, *removed, then.p[i]);
}

static const Data *layer_of(const Mesh *m, const char *name, uint32_t kind) { const Layer *l = mesh_layer(m, name); return l && l->data.kind == kind ? &l->data : NULL; }
typedef struct { const char *stem; const Maps *of; } Pictured;
LIST(Pictured, Pictureds);
static void pictures_of(Mem *m, const Maps *x, bool godot, Pictureds *out) {
    for (size_t i = 0; i <= x->others.n; i++) {
        const Maps *o = i ? &x->others.p[i - 1] : x;
        if (godot || o->out != OUT_GLB) PUSH(m, *out, (Pictured){jot_fmt(m, "T_%s", sheet_bare(o->material)), o});
    }
}
static bool same_files(const Maps *a, const Maps *b) {
    bool same = a->files.n == b->files.n;
    for (size_t i = 0; same && i < a->files.n; i++) { const Pic *x = &a->files.p[i], *y = &b->files.p[i]; same = x->is == y->is && x->png.n == y->png.n && !memcmp(x->png.p, y->png.p, x->png.n); }
    return same;
}

typedef struct { Made made; Words only; const char *rel, *dir, *target; bool godot, force; Sifted sifted; GodotKit *kit; } Export;
static bool written(Duty *a, Export *x, Staged *s, Tree **answer);
Tree *duty_do_export(Duty *a) {
    Mem *m = a->m;
    Export x = {.rel = duty_said(a, a->req, "recipe"), .dir = duty_said(a, a->req, "dir")};
    Accepts accepted;
    CheckConfig cfg;
    if (!x.rel) return WRONG(a, "export needs recipe");
    if (!x.dir) return WRONG(a, "export needs dir, inside the worktree");
    // What it was: every failing check waived at once, in silence.
    x.force = jot_yes(jot_get(a->req, "force"));
    if (!flaw_accepts(a, &accepted)) return NULL;
    const char *engine = duty_said(a, a->req, "engine");
    x.godot = engine && !strcmp(engine, "godot");
    if (engine && !x.godot && strcmp(engine, "unreal")) return WRONG(a, "engine is \"unreal\" or \"godot\", not %s", jot_quoted(m, jot_t(engine)));
    // Where it goes is known before anything is built: a wrong folder costs no build.
    if (!duty_config(a, &cfg) || !service_inside(m, a->root, jot_t(x.dir), &a->wrong)) return NULL;
    x.only = duty_names(a, "assets");
    if (!duty_made(a, x.rel, &x.only, &x.made)) return NULL;
    const RRecipe *r = x.made.r.recipe;
    Flaws faults = {0};
    for (size_t i = 0; i < x.made.ones.n; i++) {
        const BuiltOne *o = &x.made.ones.p[i];
        CheckSaid c = check_asset(m, o->built, duty_asset(r, o->name), check_rules(&cfg, o->name), a->tool->threads);
        flaw_in(m, o->name, NULL, check_findings(m, &c.findings), &faults);
    }
    if (duty_later_in(a, &x.made, &x.only, true)) return NULL;
    for (size_t i = 0; i < r->lands.n; i++) if (!x.only.n || duty_among(&x.only, jot_word_of(m, r->lands.p[i].a))) return duty_do_not_yet(a, "the files of lands");
    // A brief holds an export back until all it asks for is there, which nothing here can tell yet: so it holds back whatever it speaks of.
    Bytes b;
    JsonWrong w;
    if (!service_read(m, jot_fmt(m, "%s/art.brief.json", a->root), false, &b)) {
        const Tree *all = jot_read(m, (Text){(const char *)b.p, b.n}, &w);
        if (!all || all->kind != JSON_OBJECT) return WRONG(a, "art.brief.json is not JSON as art_brief writes it: mend it by hand or take it from git");
        if (jot_get(all, x.rel)->kind == JSON_OBJECT) return duty_do_not_yet(a, "brief (this recipe has one in art.brief.json)");
    }
    x.sifted = flaw_sift(m, faults, &accepted);
    if (x.sifted.left.n) { a->wrong = flaw_refusal(m, &x.sifted, x.force); return NULL; }
    if (!(x.target = service_inside(m, a->root, jot_t(x.dir), &a->wrong))) return NULL;
    const char *why = service_folder(m, x.target);
    if (why) return WRONG(a, "%s: %s", x.dir, why);
    Staged s = {a, x.target, {0}};
    Tree *v = NULL;
    bool ok = written(a, &x, &s, &v);
    clear(&s);
    return ok ? v : NULL;
}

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
static bool written(Duty *a, Export *x, Staged *s, Tree **answer) {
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
        const char *name = jot_word_of(m, t->name);
        bool cached;
        if (!whole && !duty_among(&x->only, name)) continue;
        Maps *maps = NEW(m, Maps, {0});
        if (!duty_tile(a, t, maps, &cached)) return false;
        if (kit) godot_tile(kit, name, maps, t->metres);
        PUSH(m, tiles, (Pictured){name, maps});
    }
    Tree *wears = jot_object(m), *assets = jot_list(m), *pictured = jot_object(m), *manifest = jot_object(m), *fx = jot_list(m);
    for (size_t i = 0; i < out->n; i++) {
        const BuiltOne *o = &out->p[i];
        const Built *b = o->built;
        GodotFiles files = {0}, far = {0};
        for (size_t k = 0; k < b->far.n; k++) PUSH(m, far, (GodotFile){jot_fmt(m, "%s_LOD%zu.glb", o->name, k + 1), b->far.p[k].glb});
        if (kit) {
            const char *cut = o->is_piece ? jot_fmt(m, "%s", o->name) : NULL;
            char *at = NULL;
            for (char *p = (char *)(uintptr_t)cut; p && (p = strstr(p, "_S")); p++) at = p;
            if (at) *at = 0;
            jot_set(m, wears, o->name, godot_model(kit, &(GodotModel){.name = o->name, .glb = &b->glb, .far = far, .maps = b->painted ? &b->maps : NULL, .whole = at ? cut : NULL}, &files));
        } else {
            PUSH(m, files, (GodotFile){jot_fmt(m, "%s.glb", o->name), b->glb});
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
        jot_set(m, pictured, p->stem, v);
    }
    // Effects: the pictures they are made of, and in numbers what the game's particles are to be.
    if (!x->godot && !effects(a, x, s, fx)) return false;
    // The text as it lies there now, which is what whoever reads the hash compares.
    Bytes text;
    const char *path = service_inside(m, a->root, jot_t(rel), &a->wrong), *why;
    if (!path) return false;
    if ((why = service_read(m, path, true, &text))) return WRONG(a, "%s: %s", rel, why);
    ShelfKey hash = shelf_key(text.p, text.n);
    jot_set(m, manifest, "recipe", jot_words(m, jot_t(rel)));
    jot_set(m, manifest, "recipe_hash", jot_words(m, jot_t(hex(m, hash.b))));
    jot_set(m, manifest, "engine", jot_words(m, jot_t(TOLD_ENGINE)));
    jot_set(m, manifest, "for", jot_words(m, jot_t(x->godot ? "godot" : "unreal")));
    for (size_t i = 0; i < out->n; i++) {
        const BuiltOne *o = &out->p[i];
        const Built *b = o->built;
        Tree *v = jot_object(m), *l = jot_list(m);
        jot_set(m, v, "asset", jot_words(m, jot_t(o->name)));
        jot_set(m, v, "file", jot_say(m, "%s.glb", o->name));
        jot_set(m, v, "key", jot_words(m, jot_t(hex(m, b->key))));
        jot_set(m, v, "tris", jot_whole(m, (int64_t)b->report.tris));
        jot_set(m, v, "ucx", jot_whole(m, (int64_t)b->collision.n));
        for (size_t k = 0; k < b->far.n; k++) {
            Tree *f = jot_object(m);
            jot_set(m, f, "file", jot_say(m, "%s_LOD%zu.glb", o->name, k + 1));
            jot_set(m, f, "tris", jot_whole(m, (int64_t)b->far.p[k].tris));
            jot_push(m, l, f);
        }
        if (l->n) jot_set(m, v, "lods", l);
        needed(m, v, &b->stuffs, &b->mats);
        if (kit) jot_set(m, v, "wears", jot_copy(m, jot_get(wears, o->name)));
        // Where a broken piece stood in the whole, to put it back there.
        if (o->is_piece) { float at[3]; for (int k = 0; k < 3; k++) at[k] = roundf(o->at.c[k] * 1e5f) / 1e5f; jot_set(m, v, "at", jot_reals32(m, at, 3)); }
        Tree *taken = flaw_accepted(m, &x->sifted, o->name);
        if (taken) jot_set(m, v, "accepted", taken);
        jot_push(m, assets, v);
    }
    jot_set(m, manifest, "assets", assets);
    if (pictured->n) jot_set(m, manifest, "textures", pictured);
    if (fx->n) jot_set(m, manifest, "effects", jot_copy(m, fx));
    if (r->placed.n) {
        Tree *l = jot_list(m);
        for (size_t i = 0; i < r->placed.n; i++) {
            const RPlaced *p = &r->placed.p[i];
            const Tree *all = said_by(m, recipe_way_RPlaced(), p);
            static const char *const KEYS[] = {"at", "rot", "kind", "props"};
            Tree *v = jot_object(m);
            jot_set(m, v, "asset", jot_words(m, p->mesh));
            for (int k = 0; k < 4; k++) jot_set(m, v, KEYS[k], jot_copy(m, jot_get(all, KEYS[k])));
            jot_set(m, v, "unreal", stands(m, d3(p->at.c[0], p->at.c[1], p->at.c[2]), d3(p->rot.c[0], p->rot.c[1], p->rot.c[2])));
            jot_push(m, l, v);
        }
        jot_set(m, manifest, "placed", l);
    }
    // Materials that are laid on by rule, and water: a file has only their plain colour, the engine's own material is made from this.
    Tree *covers = jot_list(m), *waters = jot_list(m);
    Words worn = {0};
    for (size_t i = 0; i < out->n; i++) for (size_t k = 0; k < out->p[i].built->mats.n; k++) PUSH(m, worn, out->p[i].built->mats.p[k]);
    for (size_t i = 0; i < r->covers.n; i++) {
        const RCover *c = &r->covers.p[i];
        if (!duty_among(&worn, jot_word_of(m, c->name))) continue;
        Tree *v = said_by(m, recipe_way_RCover(), c), *color = jot_list(m);
        double n = (double)c->coats.n, sum[4] = {-0., -0., -0., -0.};
        for (int k = 0; k < 4; k++) for (size_t q = 0; q < c->coats.n; q++) sum[k] += (double)c->coats.p[q].mean.c[k] * (n == 1. ? 1. : !q ? 0.55 : 0.45 / (n - 1.));
        for (int k = 0; k < 3; k++) jot_push(m, color, jot_real(m, sum[k]));
        jot_set(m, v, "color", color);
        jot_set(m, v, "rough", jot_real(m, sum[3]));
        jot_push(m, covers, v);
    }
    for (size_t i = 0; i < r->waters.n; i++) if (duty_among(&worn, jot_word_of(m, r->waters.p[i].name))) jot_push(m, waters, said_by(m, recipe_way_RWater(), &r->waters.p[i]));
    if (covers->n) jot_set(m, manifest, "covers", covers);
    if (waters->n) jot_set(m, manifest, "waters", waters);
    Words removed = {0};
    merge(m, x->target, rel, whole, manifest, &removed);
    if (kit) {
        GodotFiles write = {0};
        Words gone = {0};
        Tree *list = godot_done(kit, whole, &write, &gone);
        for (size_t i = 0; i < write.n; i++) if (!stage(s, write.p[i].name, write.p[i].b.p, write.p[i].b.n)) return false;
        // What Godot was told of a file goes with it.
        for (size_t i = 0; i < removed.n; i++) unlink(jot_fmt(m, "%s/%s.import", x->target, removed.p[i]));
        for (size_t i = 0; i < gone.n; i++) if (plain_file(gone.p[i]) && !unlink(jot_fmt(m, "%s/%s", x->target, gone.p[i]))) PUSH(m, removed, gone.p[i]);
        jot_set(m, manifest, "beside", list);
    }
    while (s->l.n) {
        // Those that are left are cleared away by whoever began this.
        const Staging *v = &s->l.p[0];
        if (rename(v->from, v->to)) return WRONG(a, "%s: %s", v->to, service_os(m, errno));
        s->l.p++;
        s->l.n--;
    }
    Text t = jot_text(m, manifest, true);
    if ((why = service_write(m, jot_fmt(m, "%s/manifest.json", x->target), t.p, t.n))) return WRONG(a, "%s", why);

    Tree *v = jot_object(m), *names = jot_list(m), *pics = jot_list(m);
    Words made = {0};
    for (size_t i = 0; i < out->n; i++) { jot_push(m, names, jot_words(m, jot_t(out->p[i].name))); PUSH(m, made, out->p[i].name); }
    for (size_t i = 0; i < pictured->n; i++) { const Tree *f = jot_get(pictured->p[i].is, "files"); for (size_t k = 0; k < f->n; k++) jot_push(m, pics, jot_copy(m, f->p[k].is)); }
    jot_set(m, v, "dir", jot_words(m, jot_t(x->dir)));
    jot_set(m, v, "written", jot_whole(m, (int64_t)out->n));
    jot_set(m, v, "pictures", pictured->n ? pics : jot_null(m));
    jot_set(m, v, "assets", names);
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
        if (r->covers.n || r->waters.n) PUSH(m, notes, "covers and water are Unreal materials; in Godot they are their plain colour");
        if (notes.n) jot_set(m, v, "notes", words(m, &notes));
    }
    if (x->sifted.taken.n) {
        Tree *l = jot_list(m);
        for (size_t i = 0; i < x->sifted.taken.n; i++) jot_push(m, l, jot_say(m, "%s (accepted: %s)", flaw_line(m, &x->sifted.taken.p[i].is), x->sifted.taken.p[i].why));
        jot_set(m, v, "accepted", l);
    }
    Tree *passes = flaw_record(a, rel, &made, whole, &x->sifted);
    if (!passes) {
        Text why_ = {"", 0};
        jot_word(jot_get(jot_get(a->wrong, "error"), "message"), &why_);
        jot_set(m, v, "note", jot_say(m, "the files are written, but what was accepted is not recorded for ue_film: %.*s", TREE_T(why_)));
        a->wrong = NULL;
    } else if (passes->n) jot_set(m, v, "accepted_before_passes_now", passes);
    if (x->sifted.unused.n) jot_set(m, v, "accept_met_nothing", words(m, &x->sifted.unused));
    if (x->force) jot_set(m, v, "force", jot_words(m, jot_t("does nothing any more: no check failed that accept did not name")));
    *answer = v;
    return true;
}
