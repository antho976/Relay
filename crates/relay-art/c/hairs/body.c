// See hairs.h.
#include "hairs/hairs.h"
#include "other/blake3/blake3.h"
#include "view/folder.h"
#include <strings.h>
#include <sys/stat.h>

#define SAY(...) ask_say(m, __VA_ARGS__)
#define NEW(m, T, ...) ({ size_t cap_ = 0; T *new_ = mem_grow(m, NULL, &cap_, 1, sizeof(T)); *new_ = (T)__VA_ARGS__; new_; })
enum { GROUPS = 64, POINTS = 32, SOME = 4000, SOMES = 3, LOOKED = 40000 };       // kinds of hair, points of a hair, hairs that are asked how far off all are, points of each of those, and hairs that are looked at for what a bend does
/// One kind of hair: its strands, all of as many points, and where a few of them are.
typedef struct { Tress t; V3s some; HairsHeld held, held_some; DrawGroom is; } HairsKind;
LIST(HairsKind, HairsKinds);
/// `keep`: which triangles of `bare` are no strips; `point`: which of its points each of what is left is.
typedef struct { const DrawModel *bare; HairsKinds of; Flags keep; Ids point; unsigned threads; const char *amiss; } Body;

// ---- what lies there
static bool stamped(blake3_hasher *h, Mem *m, const char *root, const char *rel) {
    const char *path, *why;
    struct stat s;
    if (!folder_inside(m, root, rel, &path, &why) || stat(path, &s) || !S_ISREG(s.st_mode)) return false;
    // Its size and when it was written: a hundred megabytes are not read to know that they are the same.
    const int64_t is[4] = {(int64_t)s.st_size, (int64_t)s.st_mtim.tv_sec, (int64_t)s.st_mtim.tv_nsec, (int64_t)s.st_ino};
    blake3_hasher_update(h, is, sizeof is);
    return true;
}
bool hairs_beside(Mem *m, const char *root, const char *path, HairsFile *out, const char **why) {
    const size_t n = strlen(path);
    blake3_hasher h;
    bool is;
    *out = (HairsFile){0};
    *why = NULL;
    if (n < 5 || strcasecmp(path + n - 4, ".glb")) return false;
    const char *list = SAY("%.*s_Groom.json", (int)(n - 4), path);
    blake3_hasher_init(&h);
    if (!stamped(&h, m, root, list)) return false;
    if (!folder_json(m, root, list, false, &out->said, &is, why)) return false;
    if (!is) { *why = NULL; return false; }
    // By the model's own name, wherever the two were copied to.
    out->file = SAY("%.*s_Groom.abc", (int)(n - 4), path);
    if (!stamped(&h, m, root, out->file)) { *why = SAY("%s is not there", out->file); return false; }
    const Json *l = json_get(&out->said, "strips");
    for (size_t i = 0; l->kind == JSON_LIST && i < l->n && i < GROUPS; i++) { const Json *t = json_at(l, i); if (t->kind == JSON_TEXT && t->n) PUSH(m, out->strips, SAY("%.*s", (int)t->n, t->text)); }
    blake3_hasher_finalize(&h, out->key, sizeof out->key);
    return true;
}

// ---- its strands
/// Its lines from the `from`-th on, `n` points each: as they are where they have as many, else evenly along each.
typedef struct { const HairsLines *l; const Ids *which, *first; Tress *t; } Evening;
/// Held to Cycles' picture of the same hairs in the same light: render/hair.c is as smooth as a combed head's hair, and this makes of its .175 the .33 an engine and Blender have for any; and
/// what it reckons in place of the light that goes on from hair to hair is a little more than all of it.
#define DULL .35f
#define LIFT 1.1f
/// The colour that render/hair.c makes this one of. There a colour is a word of a recipe, and each hair is made darker than it, and less strong, for a head of them to come out as what is
/// said; these are what each hair is to be, as an engine and Blender take them (Chiang's, by its colour), and brown fur came out black.
static V3 meant(V3 c) {
    enum { ROUNDS = 6 };
    const float stain = .84f;
    c = mul(c, powf(mostf(lum(c), 1e-5f), LIFT - 1.f));
    V3 x = c;
    float l = mostf(lum(c), 1e-6f);
    for (int i = 0; i < ROUNDS; i++) {
        for (int k = 0; k < 3; k++) x.c[k] = l * powf(mostf(c.c[k], 1e-5f) / (l * (.6f + .4f * l)), 1.f / stain);
        l = mostf(lum(x), 1e-6f);
    }
    for (int k = 0; k < 3; k++) x.c[k] = withinf(x.c[k], 0.f, 1.f);
    return x;
}
static void even_some(void *of, size_t from, size_t to) {
    const Evening *a = of;
    const size_t n = a->t->points;
    for (size_t i = from; i < to; i++) {
        const uint32_t k = AT(*a->which, i);
        const size_t many = AT(a->l->counts, k), first = AT(*a->first, k);
        const V3 *line = SPAN(a->l->at, first, many), *color = SPAN(a->l->color, first, many);
        const float *w = SPAN(a->l->wide, first, many);
        V3 *o = SPAN(a->t->at, i * n, n);
        float wide_ = 0.f;
        for (size_t j = 0; j < many; j++) wide_ = mostf(wide_, w[j]);
        for (size_t j = 0; j < n; j++) {
            const float x = (float)j / (float)(n - 1) * (float)(many - 1);
            size_t b = place((double)x);
            if (b + 2 > many) b = many - 2;
            o[j] = many == n ? line[j] : lerp(line[b], line[b + 1], x - (float)b);
        }
        AT(a->t->wide, i) = wide_ / 2.f;
        AT(a->t->which, i) = (uint32_t)i;
        AT(a->t->lock, i) = 0;
        AT(a->t->tones, i) = meant(color[0]);
        AT(a->t->tips, i) = meant(color[many - 1]);
    }
}
static float real_of(const Json *j, const char *key, float usual, float lo, float hi) { double x; return json_f64(json_get(j, key), &x) ? withinf((float)x, lo, hi) : usual; }
static HairsKind kind_of(Mem *m, const HairsLines *l, const Ids *which, const Ids *first, const Json *said, const Mesh *skin, const Flags *keep, HairsHow how, const char **amiss) {
    const unsigned threads = how.threads;
    const bool held = how.moves || how.now;
    HairsKind o = {.t = {.look = HAIR_PLAIN, .seed = 1}};
    Tress *t = &o.t;
    const size_t many = which->n;
    double sum[4] = {0.};
    for (size_t i = 0; i < many; i++) { const size_t n = AT(l->counts, which->p[i]); if (n > t->points) t->points = n; }
    if (t->points > POINTS) t->points = POINTS;
    SIZED(m, t->at, many * t->points);
    SIZED(m, t->wide, many);
    SIZED(m, t->which, many);
    SIZED(m, t->lock, many);
    SIZED(m, t->tones, many);
    SIZED(m, t->tips, many);
    share(many, 1024, threads, even_some, &(Evening){l, which, first, t});
    for (size_t i = 0; i < many; i++) { for (int k = 0; k < 3; k++) sum[k] += (double)(t->tones.p[i].c[k] + t->tips.p[i].c[k]) / 2.; sum[3] += (double)t->wide.p[i]; }
    // What one hair differs from the next by is in its own colour already, as is its grey.
    t->look.vary = 0.f;
    for (int k = 0; k < 3; k++) t->look.color.c[k] = (float)(sum[k] / (double)many);
    t->look.shine = real_of(said, "shine", 1.f, 0.f, 4.f) * DULL;
    t->look.wet = real_of(said, "wet", 0.f, 0.f, 1.f);
    // `thin` says that a head has few of them, and makes each darker for it; each of these is as dark as it is to be.
    t->thin = 0.f;
    const Json *g = json_get(said, "glow");
    double x[4];
    bool glows = g->kind == JSON_LIST && g->n == 4;
    for (size_t k = 0; k < 4 && glows; k++) glows = json_f64(json_at(g, k), &x[k]) && x[k] >= 0. && x[k] < 1e4;
    if (glows) { t->look.glow = (MaybeV3){true, v3((float)x[0], (float)x[1], (float)x[2])}; t->look.glows = (float)x[3]; }
    if (held) o.held = hairs_held(m, &skin->at, &skin->corners, keep, &t->at, t->points, threads);
    const size_t by = many / SOME + 1;
    if (how.now) {
        HairsSome s = {.rest = &skin->at, .now = &how.now->at, .corners = &skin->corners, .keep = keep, .n = t->points};
        const size_t step = many / LOOKED + 1;
        for (size_t i = 0; i < many; i += step) { PUSH(m, s.tri, AT(o.held.tri, i)); for (size_t k = 0; k < s.n; k++) PUSH(m, s.was, AT(t->at, i * s.n + k)); }
        hairs_carry(&o.held, skin, how.now, &t->at, t->points, 1, threads);
        for (size_t i = 0; i < many; i += step) for (size_t k = 0; k < s.n; k++) PUSH(m, s.is, AT(t->at, i * s.n + k));
        const char *no = hairs_amiss(m, &s, threads);
        if (no) *amiss = *amiss ? SAY("%s; %s", *amiss, no) : no;
    }
    for (size_t i = 0; i < many; i += by) { const V3 *p = SPAN(t->at, i * t->points, t->points); PUSH(m, o.some, p[t->points - 1]); PUSH(m, o.some, p[t->points / 2]); PUSH(m, o.some, p[0]); if (held) { PUSH(m, o.held_some.tri, AT(o.held.tri, i)); PUSH(m, o.held_some.foot, AT(o.held.foot, i)); } }
    o.is = (DrawGroom){.varied = json_get(said, "coat")->kind != JSON_FALSE, .cm = .01f, .wide = mostf((float)(sum[3] / (double)many) * 1e6f, .1f), .roots = many};
    return o;
}

// ---- as a picture asks it
static bool joint(const void *of, Text name, uint32_t *which) { const DrawModel *a = ((const Body *)of)->bare; return a->body && a->body->joint && a->body->joint(a->of, name, which); }
static V3 bone(const void *of, DrawPose at, uint32_t which) { const DrawModel *a = ((const Body *)of)->bare; return a->body->bone(a->of, at, which); }
static bool mount(const void *of, DrawPose at, Text name, uint32_t which, V3 *out, Mem *m, const char **why) { const DrawModel *a = ((const Body *)of)->bare; return a->body->mount(a->of, at, name, which, out, m, why); }
static DrawGroom groom(const void *of, size_t i) { return AT(((const Body *)of)->of, i).is; }
static bool mesh(const void *of, Mem *m, DrawPose at, Mesh *out) {
    const Body *b = of;
    Mem own;
    Mesh all;
    mem_open(&own);
    const bool is = b->bare->body->mesh(b->bare->of, &own, at, &all);
    if (is) *out = mesh_keep(m, &all, b->keep);
    mem_close(&own);
    return is;
}
static uint32_t holds(const void *of, uint32_t point) { const Body *b = of; return b->bare->body->holds(b->bare->of, AT(b->point, point)); }
static void points(const void *of, Mem *m, DrawPose at, const uint32_t *some, size_t n, V3 *out) {
    const Body *b = of;
    Ids which = {0};
    for (size_t i = 0; i < n; i++) PUSH(m, which, AT(b->point, some[i]));
    b->bare->body->points(b->bare->of, m, at, which.p, n, out);
}
static Floats moments(const void *of, Mem *m, int clip, uint32_t most_) { const DrawModel *a = ((const Body *)of)->bare; return a->body->moments(a->of, m, clip, most_); }
/// `lines` as they are at a moment.
static void moved(const Body *b, DrawPose at, const HairsHeld *h, V3s *lines, size_t n, size_t by) {
    Mem own;
    Mesh now;
    if (!h->tri.n || (at.clip < 0 && !b->bare->poses)) return;
    mem_open(&own);
    if (b->bare->body->mesh(b->bare->of, &own, at, &now)) hairs_carry(h, &b->bare->mesh, &now, lines, n, by, b->threads);
    mem_close(&own);
}
static V3s guides(const void *of, Mem *m, DrawPose at, size_t i) {
    const HairsKind *k = &AT(((const Body *)of)->of, i);
    V3s o = {0};
    SIZED(m, o, k->some.n);
    copy(o.p, k->some.p, o.n * sizeof *o.p);
    moved(of, at, &k->held_some, &o, SOMES, 1);
    return o;
}
static void strands(const void *of, Mem *m, DrawPose at, size_t i, size_t fewer, Tress *out) {
    const HairsKind *a = &AT(((const Body *)of)->of, i);
    const Tress *t = &a->t;
    const size_t many = (t->wide.n + fewer - 1) / fewer, n = t->points;
    *out = *t;
    out->at = (V3s){0};
    out->wide = (Floats){0};
    out->which = out->lock = (Ids){0};
    SIZED(m, out->at, many * n);
    SIZED(m, out->wide, many);
    SIZED(m, out->which, many);
    SIZED(m, out->lock, many);
    for (size_t k = 0; k < many; k++) {
        copy(SPAN(out->at, k * n, n), SPAN(t->at, k * fewer * n, n), n * sizeof(V3));
        AT(out->wide, k) = AT(t->wide, k * fewer);
        AT(out->which, k) = (uint32_t)(k * fewer);
        AT(out->lock, k) = 0;
    }
    moved(of, at, &a->held, &out->at, n, fewer);
}
size_t hairs_many(const DrawModel *a) { size_t n = 0; for (size_t i = 0; a->body && a->body->strands == strands && i < a->body->grooms; i++) n += groom(a->of, i).roots; return n; }
V3s hairs_ends(Mem *m, const DrawModel *a) {
    V3s o = {0};
    for (size_t i = 0; a && i < a->body->grooms; i++) { const V3s *p = &AT(((const Body *)a->of)->of, i).some; for (size_t k = 0; k < p->n; k++) PUSH(m, o, p->p[k]); }
    return o;
}
const char *hairs_said(Mem *m, const DrawModel *a, const char *why, bool strips, bool lit) {
    if (!a) return SAY("strips: %s", why);
    if (strips || !lit) return SAY("strips, what a game shows far off; near by its %zu real hairs", hairs_many(a));
    const char *no = ((const Body *)a->of)->amiss;
    return SAY("its %zu real hairs, as a game has them near by; hair=\"strips\": far off%s%s", hairs_many(a), no ? ". " : "", no ? no : "");
}

const DrawModel *hairs_on(Mem *m, const char *root, const DrawModel *bare, const HairsFile *f, HairsHow how, const char **why) {
    const Layer *mat = mesh_layer(&bare->mesh, "mat");
    Mem own;
    HairsLines l;
    Bytes b;
    Flags keep = {0};
    size_t left = 0, all = faces_of(&bare->mesh);
    mem_open(&own);
    // Strips of another name than the list's belong to an older or a newer coat than the hairs do.
    SIZED(&own, keep, all);
    for (size_t t = 0; t < all; t++) {
        const uint32_t k = mat && mat->data.kind == OF_U32 ? AT(mat->data.u32, t) : 0;
        bool strip = false;
        for (size_t i = 0; k < bare->mats.n && i < f->strips.n && !strip; i++) strip = !strcmp(bare->mats.p[k], f->strips.p[i]);
        keep.p[t] = !strip;
        left += !strip;
    }
    if (left == all) { *why = SAY("%s is of another model: no material of this one is called %s", f->file, f->strips.n ? f->strips.p[0] : "as its strips"); mem_close(&own); return NULL; }
    const char *no;
    if (!folder_read(&own, root, f->file, &b, &no) || !hairs_read(&own, b.p, b.n, &l, &no)) { *why = SAY("%s: %s", f->file, no); mem_close(&own); return NULL; }
    if (!l.counts.n) { *why = SAY("%s has no hairs", f->file); mem_close(&own); return NULL; }
    how.moves = how.moves && !how.now && bare->body && bare->body->mesh;
    if (how.now && (how.now->at.n != bare->mesh.at.n || faces_of(how.now) != all)) give_up("the skin at a moment is of another mesh");
    Body *o = NEW(m, Body, {.bare = bare, .threads = how.threads});
    DrawBody *by = NEW(m, DrawBody, {0});
    DrawModel *a = NEW(m, DrawModel, *bare);
    Ids first = {0}, which[GROUPS] = {{0}};
    size_t from = 0;
    for (size_t i = 0; i < l.counts.n; i++) { PUSH(&own, first, (uint32_t)from); from += l.counts.p[i]; const size_t g = l.group.p[i]; PUSH(&own, SPOT(which, g < GROUPS ? g : GROUPS - 1), (uint32_t)i); }
    const Json *said = json_get(&f->said, "groups");
    for (size_t g = 0; g < GROUPS; g++) if (which[g].n) PUSH(m, o->of, kind_of(m, &l, &which[g], &first, json_at(said, g), &bare->mesh, &keep, how, &o->amiss));
    a->mesh = mesh_keep(m, how.now ? how.now : &bare->mesh, keep);
    a->of = o;
    a->body = by;
    // Its bones can be asked where they are, standing as well.
    *by = (DrawBody){.joint = joint, .bone = bone, .mount = mount, .grooms = o->of.n, .groom = groom, .guides = guides, .strands = strands};
    if (how.moves) {
        SIZED(m, o->keep, all);
        copy(o->keep.p, keep.p, all * sizeof *keep.p);
        SIZED(m, o->point, a->mesh.at.n);
        for (size_t t = 0, c = 0; t < all; t++) if (keep.p[t]) for (size_t k = 0; k < 3; k++) AT(o->point, AT(a->mesh.corners, c++)) = AT(bare->mesh.corners, t * 3 + k);
        by->mesh = mesh;
        by->holds = holds;
        by->points = points;
        by->moments = moments;
    } else {
        a->poses = false;
        a->clips = (DrawClips){0};
    }
    mem_close(&own);
    return a;
}
