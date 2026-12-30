// A model far too fine for the game that came as a file: what somebody sculpted with a program of their own. `solid.file()` has it bare and as it is;
// here it becomes what `solid.adopt()` makes of one, but where it lies and as large as it is: mended, thinned as done(tris=) says, its fine form baked,
// its own look on it where nobody painted it. What is no finer than its asset asks for stays the plain mesh it is.
#include "make/in.h"
#include "file/json.h"

enum { OWN_LEAST = 20000, OWN_BUDGET = 120000, OWN_OUTDOORS = 1500000, OWN_USUAL = 40000 };     // under the first it is a mesh of the recipe's, however few are asked for; the others: c/check

// ---- a file, by its list of what is in it alone
typedef struct { size_t tris; bool look; } Glance;
static const Json *in(const Json *j, const char *key) { return j ? json_get(j, key) : NULL; }
static bool there(const Json *j) { return j && j->kind != JSON_NULL; }
static size_t many_of(const Json *accessors, const Json *which) { uint64_t i = 0, n = 0; if (!which || !json_u64(which, &i)) return 0; const Json *a = json_at(accessors, i), *c = in(a, "count"); return c && json_u64(c, &n) && n <= UINT32_MAX ? n : 0; }
static Glance glance(const MakeRead *r, const RTextOpt *only) {
    Glance o = {.tris = mesh_tris(&r->mesh), .look = !r->plain};
    if (r->bytes.n < 20 || memcmp(r->bytes.p, "glTF", 4)) return o;
    Mem own;
    Json doc;
    JsonWrong wrong;
    mem_open(&own);
    uint32_t n;
    memcpy(&n, r->bytes.p + 12, 4);
    if (n <= r->bytes.n - 20 && json_read(&own, r->bytes.p + 20, n, &doc, &wrong)) {
        const Json *meshes = in(&doc, "meshes"), *mats = in(&doc, "materials"), *all = in(&doc, "accessors");
        o = (Glance){0};
        for (size_t i = 0; meshes && meshes->kind == JSON_LIST && i < meshes->n; i++) {
            const Json *mesh = json_at(meshes, i), *prims = in(mesh, "primitives"), *name = in(mesh, "name");
            if (name && name->kind == JSON_TEXT && name->n >= 4 && !memcmp(name->text, "UCX_", 4)) continue;
            for (size_t k = 0; prims && prims->kind == JSON_LIST && k < prims->n; k++) {
                const Json *p = json_at(prims, k), *at = in(p, "attributes"), *which = in(p, "material"), *mat = NULL;
                uint64_t m;
                if (which && json_u64(which, &m)) mat = json_at(mats, m);
                const Json *called = in(mat, "name"), *pbr = in(mat, "pbrMetallicRoughness");
                if (only->is && !(called && called->kind == JSON_TEXT && recipe_alike((Text){called->text, called->n}, only->v))) continue;
                o.tris += many_of(all, there(in(p, "indices")) ? in(p, "indices") : in(at, "POSITION")) / 3;
                // One that says nothing of its stuff is white metal by the letter of glTF, and by nobody's wish.
                o.look |= there(in(at, "COLOR_0")) || there(in(pbr, "baseColorTexture")) || there(in(pbr, "baseColorFactor"));
            }
        }
    }
    mem_close(&own);
    return o;
}
static const MakeRead *read_of(const MakeReads *l, Text path) { for (size_t i = 0; i < l->n; i++) if (recipe_alike(l->p[i].path, path)) return &l->p[i]; return NULL; }

// ---- which of them, and what they become
typedef struct { Mem *m; const MakeReads *read; bool act, whole, look; size_t tris; RTexts of; } Refiling;
static RShape refiled(void *of, const RSolidFile *f, const RShape *as) {
    Refiling *w = of;
    const MakeRead *r = read_of(w->read, f->path);
    const Glance g = r ? glance(r, &f->only) : (Glance){0};
    if (g.tris < OWN_LEAST) return *as;
    w->tris += g.tris;
    w->look |= g.look;
    if (!w->act) return *as;
    size_t i = 0;
    while (i < w->of.n && !recipe_alike(w->of.p[i], f->path)) i++;
    if (i == w->of.n) PUSH(w->m, w->of, f->path);
    ROp *op = NEW(w->m, ROp, {.is = OP_ADOPT, .adopt = {.path = f->path, .up = recipe_words("z"), .front = recipe_words("-y"), .only = f->only, .own = true, .whole = w->whole}});
    return (RShape){.is = R_SHAPE_SOLID, .solid = NEW(w->m, RSolid, {.is = SOLID_MODEL, .model = op})};
}

// ---- its look, as call/tex.c and call/settle.c give it to one that is adopted
static bool painted(const RTexture *t, Text mat) { for (size_t i = 0; t && i < t->mats.n; i++) if (recipe_alike(t->mats.p[i].a, mat)) return true; return false; }
static bool ends(Text name, Text with) { return name.n >= with.n && recipe_alike((Text){name.p + name.n - with.n, with.n}, with); }
static bool said_of(const RRecipe *r, const RAssetRecipe *a, Text mat) {
    if (painted(a->texture, mat)) return true;
    for (size_t i = 0; i < a->stuffs.n; i++) if (recipe_alike(a->stuffs.p[i].name, mat)) return true;
    for (size_t i = 0; i < r->tiles.n; i++) if (!r->tiles.p[i].decal && ends(r->tiles.p[i].name, mat)) return true;
    for (size_t i = 0; i < r->covers.n; i++) if (recipe_alike(r->covers.p[i].name, mat)) return true;
    return false;
}
static RField *own_of(Mem *m, Text of, RAdoptIs is) { return NEW(m, RField, {.is = FIELD_ADOPT, .adopt = {.of = of, .is_ = is}}); }
static RLayers looks(Mem *m, const RTexts *files) {
    RLayers o = {0};
    for (size_t i = 0; i < files->n; i++) {
        const Text of = files->p[i];
        RLayer l = {.color = NEW(m, RPaint, {.is = RPAINT_ADOPT, .adopt = {.of = of, .by = .15}}), .rough = own_of(m, of, ADOPT_IS_ROUGH), .metal = own_of(m, of, ADOPT_IS_METAL)};
        l.lean = NEW(m, RField3, {{*own_of(m, of, ADOPT_IS_X), *own_of(m, of, ADOPT_IS_Y), *own_of(m, of, ADOPT_IS_Z)}});
        if (i) l.mask = own_of(m, of, ADOPT_IS_OWN);
        PUSH(m, o, l);
    }
    return o;
}
static void paint(Mem *m, RAssetRecipe *a, Text mat, const RTexts *files, bool look) {
    RTexture t = {.size = 2048, .margin = 8, .auto_ = true, .grain = 1., .span = a->span};
    if (a->texture) t = *a->texture;
    RTextMat one = {.a = mat};
    const MatsLook usual = mats_usual();
    // With no look of its own it is of what it is called, if there is such a stuff.
    if (look || !mats_paint(m, mat, &usual, &one.b.layers)) one.b.layers = looks(m, files);
    RTextMats all = {0};
    for (size_t i = 0; i < t.mats.n; i++) PUSH(m, all, t.mats.p[i]);
    PUSH(m, all, one);
    t.mats = all;
    a->texture = NEW(m, RTexture, t);
}

typedef struct { RPart part; size_t tris; RTexts of; bool said, look, bare; } Part1;
LIST(Part1, Parts1);
static Why owned(MakeTool *t, Mem *m, const char *root, const RRecipe *r, RAssetRecipe *a, const MakeReads *read, RSpan *at) {
    if (!a->done) return NULL;
    uint64_t budget = OWN_BUDGET;
    bool closed = false, any = false;
    size_t sum = 0;
    Parts1 all = {0};
    for (size_t i = 0; i < a->parts.n; i++) {
        const RPart *p = &a->parts.p[i];
        Refiling w = {.m = m, .read = read};
        Part1 one = {.part = *p, .said = recipe_said(&p->shape), .bare = !said_of(r, a, p->mat)};
        (void)recipe_refiled(m, &p->shape, true, one.bare, refiled, &w);
        one.tris = w.tris; one.look = w.look;
        any |= w.tris > 0;
        if (!one.said) sum += w.tris;
        PUSH(m, all, one);
    }
    if (!any) return NULL;
    if (t->limits && root) t->limits(root, make_word(m, a->name), &budget, &closed);
    if (a->scenic && budget < OWN_OUTDOORS) budget = OWN_OUTDOORS;
    if (!a->done->full && a->done->tris.is && a->done->tris.v > budget && sum > budget) {
        *at = a->span;
        return make_say(m, "done(tris=%llu) is over the budget of %llu: ask for no more, or give its class in art.toml a larger budget", (unsigned long long)a->done->tris.v, (unsigned long long)budget);
    }
    const uint64_t limit = a->done->tris.is ? a->done->tris.v : budget;
    if (a->done->full) {
        if (sum <= budget) return NULL;
        *at = a->span;
        return make_say(m, "%zu triangles of files are kept whole by done(full=True), over the budget of %llu: done(tris=56000) thins them and bakes their fine form; or give its class in art.toml a larger budget", sum, (unsigned long long)budget);
    }
    RParts parts = {0};
    RTexts files = {0};
    for (size_t i = 0; i < all.n; i++) {
        Part1 *one = &all.p[i];
        // One with a .fewer() of its own is thinned by that: it matters only where there are pictures to have its fine form.
        if (one->tris && (one->said ? a->texture || a->done->tris.is || (one->bare && one->look) : sum > limit)) {
            Refiling w = {.m = m, .read = read, .act = true, .whole = closed};
            one->part.shape = recipe_refiled(m, &one->part.shape, true, one->bare, refiled, &w);
            one->of = w.of;
            for (size_t k = 0; k < w.of.n; k++) PUSH(m, files, w.of.p[k]);
        }
        PUSH(m, parts, one->part);
    }
    if (!files.n) return NULL;
    a->parts = parts;
    // Nobody said how many: as many as a sculpted thing gets (make/asset.c), and no more than there may be.
    if (!a->done->tris.is && budget < OWN_USUAL) {
        RDone done = *a->done;
        done.tris = (RU32Opt){true, (uint32_t)budget};
        a->done = NEW(m, RDone, done);
    }
    for (size_t i = 0; i < all.n; i++) if (all.p[i].of.n && all.p[i].bare && !painted(a->texture, all.p[i].part.mat)) paint(m, a, all.p[i].part.mat, &all.p[i].of, all.p[i].look);
    // What is baked from itself needs no second one laid over it.
    if (a->texture && a->texture->high.n) {
        RTexture tex = *a->texture;
        tex.high = (RParts){0};
        for (size_t i = 0; i < a->texture->high.n; i++) {
            const RPart *p = &a->texture->high.p[i];
            const RSolid *s = p->shape.is == R_SHAPE_SOLID ? p->shape.solid : NULL;
            while (s && s->is == SOLID_MOVED && s->moved.of.is == R_SHAPE_SOLID) s = s->moved.of.solid;
            bool same = false;
            for (size_t k = 0; s && s->is == SOLID_FILE && k < files.n; k++) same |= recipe_alike(files.p[k], s->file.path);
            if (!same) PUSH(m, tex.high, *p);
        }
        a->texture = NEW(m, RTexture, tex);
    }
    return NULL;
}
Why make_own(MakeTool *t, Mem *m, const char *root, const RRecipe *r, RAssetRecipe *one, const MakeReads *read, RSpan *at) {
    if (!read->n) return NULL;
    if (one) return owned(t, m, root, r, one, read, at);
    // A recipe is its caller's until it is made: what is changed in it here is changed before anybody asks for it.
    Why why = NULL;
    for (size_t i = 0; i < r->assets.n && !why; i++) why = owned(t, m, root, r, (RAssetRecipe *)(uintptr_t)&r->assets.p[i], read, at);
    return why;
}

// ---- what was wrong with one as it came
enum { PLACES = 3 };
typedef struct { size_t n; float longest; V3 at[PLACES]; size_t told; } Faults1;
static void fault(Faults1 *f, const Mesh *m, Edge e, float apart) {
    const V3 a = AT(m->at, e.v[0]), b = AT(m->at, e.v[1]), mid = lerp(a, b, .5f);
    f->n++;
    f->longest = mostf(f->longest, len(sub(a, b)));
    for (size_t i = 0; i < f->told; i++) if (len(sub(f->at[i], mid)) < apart) return;
    if (f->told < PLACES) f->at[f->told++] = mid;
}
static const char *fault_said(Mem *m, const Faults1 *f) {
    const char *l = "";
    for (size_t i = 0; i < f->told; i++) l = make_say(m, "%s%s[%.4g, %.4g, %.4g]", l, i ? ", " : " at ", (double)f->at[i].c[0], (double)f->at[i].c[1], (double)f->at[i].c[2]);
    return make_say(m, "%s%s", l, f->n > f->told ? " .." : "");
}
void make_own_said(MakeNeeds *n, Mem *m, const RAssetRecipe *a, Words *out) {
    RTexts files = {0}, cloth = {0};
    for (size_t i = 0; i < a->parts.n; i++) recipe_files(m, &a->parts.p[i].shape, &cloth);
    for (size_t i = 0; i < cloth.n; i++) {
        const MakeRead *r = read_of(&n->files, cloth.p[i]);
        for (size_t k = 0; r && k < r->told.n; k++) PUSH(m, *out, make_say(m, "%s, as it fell: %s", make_word(m, recipe_file_path(cloth.p[i])), r->told.p[k]));
    }
    bool fine = false, filed = false;
    RU32Opt tris;
    for (size_t i = 0; i < a->parts.n; i++) { fine |= recipe_fine(&a->parts.p[i].shape, &tris); filed |= recipe_filed(&a->parts.p[i].shape); }
    if (filed && !fine && a->done && a->done->tris.is && !a->done->full) PUSH(m, *out, make_say(m, "done(tris=%llu) has no say: a file under %d triangles, or one that is no finer than asked for, stays as it is", (unsigned long long)a->done->tris.v, OWN_LEAST));
    for (size_t i = 0; i < a->parts.n; i++) {
        RTexts of = {0};
        recipe_adopted(m, &a->parts.p[i].shape, &of);
        // Only what this file put there: one that was adopted by name was told of when it was.
        for (size_t k = 0; k < of.n; k++) {
            bool had = !read_of(&n->files, of.p[k]);
            for (size_t j = 0; j < files.n; j++) had |= recipe_alike(files.p[j], of.p[k]);
            const RAdopt *is = recipe_adopt(&a->parts.p[i].shape);
            if (!had && !(is && !is->own)) PUSH(m, files, of.p[k]);
        }
    }
    for (size_t i = 0; i < files.n; i++) {
        const MakeRead *r = read_of(&n->files, files.p[i]);
        const Text path = recipe_file_path(files.p[i]);
        Mem own;
        Box3 b;
        if (!mesh_box(&r->mesh, &b)) continue;
        mem_open(&own);
        const float size = len(sub(b.hi, b.lo));
        const Mesh w = mesh_weld(&own, &r->mesh, mostf(size * 2e-5f, 1e-9f), n->by.threads);
        const EdgeMap e = edges_of(&own, &w, n->by.threads);
        Faults1 f[3] = {{0}};
        for (size_t k = 0; k < e.ends.n; k++) {
            const EdgeKind is = edge_kind(&e, &w, k);
            if (is == EDGE_OPEN || is == EDGE_CROWDED || is == EDGE_FLIPPED) fault(&f[is == EDGE_OPEN ? 0 : is == EDGE_CROWDED ? 1 : 2], &w, e.ends.p[k], size * .02f);
        }
        const char *l = "";
        static const char *const IS[3] = {"open edges", "edges with three faces or more", "edges whose two faces are turned over against each other"};
        for (int k = 0; k < 3; k++) if (f[k].n) l = make_say(&own, "%s%s%zu %s (longest %.2g mm)%s", l, *l ? "; " : "", f[k].n, IS[k], (double)f[k].longest * 1e3, fault_said(&own, &f[k]));
        if (*l) PUSH(m, *out, make_say(m, "%s came with %s", make_word(&own, path), l));
        mem_close(&own);
    }
}
