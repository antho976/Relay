// What a model from anywhere lacks for a game, worst first, and all of it done. It is one way for both: what is only looked at is made just the same and then not written, so that what is
// said to be done is what would be.
#include <stdlib.h>
#include <strings.h>
#include "probe/pack.h"
#include "ready/ready.h"
#include "small/small.h"
#include "solid/solid.h"

const ReadyBudget ready_BUDGETS[READY_KINDS] = {
    {"any", 0, 4, READY_PIECES, 0, 0, 0., 0.f}, {"hero", 150000, 6, 24, 4096, 1024, .03, 32.f}, {"prop", 30000, 2, 16, 2048, 512, .06, 16.f}, {"background", 5000, 1, 4, 512, 128, .15, 4.f}};
enum { MOST_LIT = 300000, MOST_ONE = 300000, LEAVES = 40 };
typedef struct { Mem *m; const ReadyAsk *ask; ReadyModel t; ReadyTold *o; const char *name; Box3 box; V3 size; double large; } Made;
#define FIND(k, check, worth, does, ...) ready_find((k)->m, &(k)->o->finds, check, worth, does, __VA_ARGS__)

static size_t many(const Tree *l) { return l->kind == JSON_LIST ? l->n : 0; }
/// As one says it: 12 mm, 1.4 m.
static const char *metres(Mem *m, double x) { return fabs(x) < .0995 ? jot_fmt(m, "%.*f mm", fabs(x) < .00995 ? 1 : 0, x * 1000.) : jot_fmt(m, "%.*f m", fabs(x) < 9.995 ? 2 : fabs(x) < 99.95 ? 1 : 0, x); }
/// How far something is off, as one says it.
static const char *off_by(Mem *m, double x) { return x < 5e-4 ? "right on it" : jot_fmt(m, "%s off it at most", metres(m, x)); }
static const char *spot(Mem *m, V3 p) { return jot_fmt(m, "[%.2f, %.2f, %.2f]", (double)p.c[0] + 0., (double)p.c[1] + 0., (double)p.c[2] + 0.); }
static void measured(Made *k) {
    if (!mesh_box(&k->t.body, &k->box)) k->box = (Box3){0};
    k->size = sub(k->box.hi, k->box.lo);
    k->large = (double)mostf(k->size.c[0], mostf(k->size.c[1], k->size.c[2]));
}

// ---- where it stands
/// How much of its box's side it touches a plane with that lies on it there: what it would stand on.
static double stands(const Made *k, int axis, bool high) {
    enum { WAYS = 48 };
    const float end = high ? k->box.hi.c[axis] : k->box.lo.c[axis], near_ = mostf(k->size.c[axis] * .01f, (float)k->large * .002f);
    const int a = (axis + 1) % 3, b = (axis + 2) % 3;
    double p[WAYS][2], best[WAYS], area = 0.;
    for (int w = 0; w < WAYS; w++) best[w] = -1e30;
    for (size_t i = 0; i < k->t.body.at.n; i++) {
        const V3 q = k->t.body.at.p[i];
        if (fabsf(q.c[axis] - end) > near_) continue;
        for (int w = 0; w < WAYS; w++) { const double turn = w * 2. * M_PI / (double)WAYS, x = (double)q.c[a] * cos(turn) + (double)q.c[b] * sin(turn); if (x > best[w]) { best[w] = x; p[w][0] = (double)q.c[a]; p[w][1] = (double)q.c[b]; } }
    }
    if (best[0] < -1e29) return 0.;
    for (int w = 0; w < WAYS; w++) { const int v = (w + 1) % WAYS; area += (p[w][0] - p[0][0]) * (p[v][1] - p[0][1]) - (p[v][0] - p[0][0]) * (p[w][1] - p[0][1]); }
    const double all = (double)k->size.c[a] * (double)k->size.c[b];
    return all > 0. ? fabs(area) / 2. / all : 0.;
}
static bool way_of(const char *s, V3 *out) {
    const bool less = s && *s == '-';
    if (!s || !s[less] || s[less + 1] || s[less] < 'x' || s[less] > 'z') return false;
    *out = v3(0.f, 0.f, 0.f);
    out->c[s[less] - 'x'] = less ? -1.f : 1.f;
    return true;
}
static const char *stood_up(Made *k) {
    const ReadyAsk *a = k->ask;
    V3 up = v3(0.f, 0.f, 1.f), front = v3(0.f, -1.f, 0.f);
    if (a->up && !way_of(a->up, &up)) return "up is which way its top looks as it lies now: \"x\", \"-x\", \"y\", \"-y\", \"z\" or \"-z\"";
    if (a->front && !way_of(a->front, &front)) return "front is which way its front looks as it lies now: \"x\", \"-x\", \"y\", \"-y\", \"z\" or \"-z\"";
    if (fabsf(dot(up, front)) > .5f) { if (a->front) return "up and front are two ways, not one along the other"; front = v3(0.f, 0.f, up.c[1] > 0.f ? 1.f : -1.f); }
    if (a->up || a->front) {
        // Its front comes to -Y, its top to Z.
        const V3 side = cross(up, front);
        const V3 rows[3] = {side, v3(-front.c[0], -front.c[1], -front.c[2]), up};
        Xf by = xf_none();
        for (int i = 0; i < 3; i++) for (int q = 0; q < 3; q++) by.m[i][q] = (double)rows[i].c[q];
        ready_moved(k->m, &k->t, &by);
        measured(k);
        return NULL;
    }
    if (k->t.moves) return NULL;
    static const char *const WAY[4] = {"x", "-x", "y", "-y"};
    const double under = stands(k, 2, false);
    if (under > .03 || (double)k->size.c[2] < .05 * k->large) return NULL;
    int best = -1;
    double most_ = .6;
    for (int i = 0; i < 4; i++) { const double x = stands(k, i / 2, !(i & 1)); if (x > most_ && (double)k->size.c[i / 2] > .02 * k->large) { most_ = x; best = i; } }
    // What lies flat on this side of it has its top the other way.
    if (best >= 0) FIND(k, "axes", .45, NULL, "it touches the ground with next to nothing, and is flat on its %s side: it lies there (up=\"%s\"), or hangs on a wall (pivot=\"back\", front=\"%s\")", WAY[best], WAY[best ^ 1], WAY[best ^ 1]);
    return NULL;
}
static const char *sized(Made *k) {
    const ReadyAsk *a = k->ask;
    double by = 1.;
    if ((a->height > 0.) + (a->size > 0.) + (a->scale > 0.) > 1) return "one of height, size and scale says how large it is";
    if (a->scale > 0.) by = a->scale;
    if (a->size > 0.) by = a->size / k->large;
    if (a->height > 0.) { if (!((double)k->size.c[2] > 0.)) return "it is flat, so it has no height: size is its longest side"; by = a->height / (double)k->size.c[2]; }
    if (by != 1.) {
        if (!(by > 1e-7 && by < 1e7)) return "that is no size for it";
        Xf x = xf_none();
        for (int i = 0; i < 3; i++) x.m[i][i] = by;
        ready_moved(k->m, &k->t, &x);
        measured(k);
        return NULL;
    }
    if (a->height > 0. || a->size > 0. || a->scale > 0.) return NULL;
    const char *is = jot_fmt(k->m, "%s x %s x %s", metres(k->m, (double)k->size.c[0]), metres(k->m, (double)k->size.c[1]), metres(k->m, (double)k->size.c[2]));
    const double x = k->large;
    const V3 mid = mul(add(k->box.lo, k->box.hi), .5f);
    // Who builds by hand has round numbers on its other sides too.
    int odd = 0;
    for (int i = 0; i < 3; i++) { const double q = (double)k->size.c[i] * 200.; odd += fabs(q - round(q)) > .02; }
    const bool one = odd > 1 && (fabs(x - 1.) < 1e-3 || fabs(x - 2.) < 2e-3), centred = (double)len(mid) < .02 * x;
    if (x > 99.) FIND(k, "size", .8, NULL, "it is %s: if it is no building and no land, its numbers are centimetres or millimetres told as metres (scale=.01 makes it %s high, scale=.001 %s)", is, metres(k->m, (double)k->size.c[2] * .01), metres(k->m, (double)k->size.c[2] * .001));
    else if (x < .004) FIND(k, "size", .95, NULL, "it is %s: too small to be meant so (scale=100 makes it %s high, scale=1000 %s)", is, metres(k->m, (double)k->size.c[2] * 100.), metres(k->m, (double)k->size.c[2] * 1000.));
    else if (one && centred && !k->t.ours) FIND(k, "size", .5, NULL, "it is exactly %s long, with its middle at 0: a program has fitted it into a box, its true size is lost (height= says it)", metres(k->m, round(x)));
    return NULL;
}
static const char *rooted(Made *k) {
    const ReadyAsk *a = k->ask;
    const V3 lo = k->box.lo, hi = k->box.hi, mid = mul(add(lo, hi), .5f), base = v3(mid.c[0], mid.c[1], lo.c[2]);
    const char *to = a->pivot;
    V3 at = base;
    if (a->pivot_said) at = mul(a->pivot_at, 1.f);
    else if (to) {
        if (!strcmp(to, "keep")) return NULL;
        if (!strcmp(to, "top")) at.c[2] = hi.c[2];
        else if (!strcmp(to, "centre") || !strcmp(to, "center")) at = mid;
        else if (!strcmp(to, "corner")) at = lo;
        else if (!strcmp(to, "back")) at = v3(mid.c[0], hi.c[1], mid.c[2]);
        else if (strcmp(to, "base")) return "pivot is \"base\", \"top\", \"centre\", \"corner\", \"back\" (for what hangs on a wall), \"keep\" or [x, y, z]";
    } else {
        const float over = (float)k->large * .25f;
        bool out = false, middle = true;
        for (int i = 0; i < 3; i++) { out |= lo.c[i] > over || hi.c[i] < -over; middle &= fabsf(mid.c[i]) < (float)k->large * .01f; }
        if (out) { float far = 0.f; for (int i = 0; i < 3; i++) { const float d = mostf(lo.c[i], -hi.c[i]); if (d > 0.f) far += d * d; } FIND(k, "pivot", .7, "moved to the middle of its base", "it lies %s away from its own pivot: it turns and scales about a place beside it", metres(k->m, sqrt((double)far))); }
        else if (middle && stands(k, 2, false) > .2 && k->size.c[2] > (float)k->large * .15f && leastf(k->size.c[0], k->size.c[1]) > k->size.c[2] * .15f) FIND(k, "pivot", .4, "moved to the middle of its base", "its pivot is in its middle, so it stands half in the ground: %s of it", metres(k->m, -(double)lo.c[2]));
        else return NULL;
    }
    Xf by = xf_none();
    for (int i = 0; i < 3; i++) by.m[i][3] = -(double)at.c[i];
    ready_moved(k->m, &k->t, &by);
    measured(k);
    return NULL;
}

// ---- how much there is of it
static const char *thinned(Made *k) {
    const ReadyBudget *b = &ready_BUDGETS[k->ask->kind];
    const size_t n = faces_of(&k->t.body), want = k->ask->tris ? k->ask->tris : b->tris;
    if (!want || n <= want) return NULL;
    const bool said = k->ask->tris > 0;
    if (n <= want + want / 10 && !said) return NULL;
    Mesh less;
    const char *why = NULL;
    Mem own;
    mem_open(&own);
    why = solid_fewer(&own, &k->t.body, want, 0.f, &less);
    if (!why && faces_of(&less) < n) {
        // Directions along the UVs are the engine's to make anew.
        for (size_t i = 0; i < less.layers.n;) { if (!strncmp(less.layers.p[i].name, "tan", 3)) less.layers.p[i] = less.layers.p[--less.layers.n]; else i++; }
        k->t.body = mesh_copy(k->m, &less);
    }
    mem_close(&own);
    const size_t now = faces_of(&k->t.body);
    if (!said) FIND(k, "triangles", .5, why ? NULL : jot_fmt(k->m, "thinned to %zu", now), "%zu triangles, and a %s has %zu", n, b->name, want);
    if (now > want + want / 5) FIND(k, "triangles", .4, NULL, "it could not be thinned below %zu triangles: its seams and pieces hold it", now);
    return NULL;
}
static bool sees_through(const Tree *mat) { return jot_is(jot_get(mat, "alphaMode"), "BLEND") || !jot_none(jot_get(jot_get(mat, "extensions"), "KHR_materials_transmission")); }
/// A file of the body alone, and what is made of it on as few sheets as it goes.
static bool joined(Made *k, const ReadyPics *pics, size_t mats, uint32_t side) {
    Mem own;
    mem_open(&own);
    ReadyModel alone = k->t, one;
    Bytes file = {0}, out = {0}, far[2] = {{0}};
    SlimReport said = {0};
    alone.far.n = 0;
    bool good = false;
    const size_t tris = faces_of(&k->t.body);
    const char *why = ready_written(&own, &alone, k->name, &(ReadyHulls){0}, &(ReadySpots){0}, pics, &file);
    if (!why) why = slim_glb(&own, &(SlimFile){k->name, file.p, file.n}, 1, &(SlimWant){.class = SLIM_HERO, .tris = tris + tris / 8 + 12, .kb = 100000, .side = side, .plain = true, .name = jot_fmt(&own, "M_%s", k->name + 3), .threads = k->ask->threads}, &out, far, &said);
    if (!why && said.draws < mats) {
        Bytes kept = {0};
        bytes_put(k->m, &kept, out.p, out.n);
        why = ready_read(k->m, kept.p, kept.n, SIZE_MAX, k->ask->threads, &one);
        if (!why && faces_of(&one.body) + tris / 50 >= tris) {
            // The one glass there is stays what it was: on a sheet it would be a thin colour, and bend no light.
            const Tree *was = jot_get(k->t.doc, "materials"), *glass = NULL;
            size_t clear = 0;
            for (size_t i = 0; i < many(was); i++) if (sees_through(was->p[i].is)) { clear++; glass = was->p[i].is; }
            Tree *now = jot_there(one.doc, "materials");
            if (clear == 1 && now && jot_find(jot_text(&own, glass, false), "Texture\":") == SIZE_MAX) for (size_t i = 0; i < many(now); i++) if (sees_through(now->p[i].is)) now->p[i].is = jot_copy(k->m, glass);
            k->t.doc = one.doc; k->t.bin = one.bin; k->t.bin_n = one.bin_n; k->t.body = one.body;
            good = true;
        }
    }
    mem_close(&own);
    return good;
}
/// How many of its materials could lie on one sheet: nobody sees through them, and none is laid many times over.
static size_t may_join(const Made *k, Mem *m) {
    const Tree *mats = jot_get(k->t.doc, "materials");
    const Layer *uv = mesh_layer(&k->t.body, "uv"), *mat = mesh_layer(&k->t.body, "mat");
    LIST(Box3, Boxes);
    Boxes b = {0};
    size_t n = 0;
    for (size_t i = 0; i < many(mats); i++) PUSH(m, b, ((Box3){v3(1e30f, 1e30f, 0.f), v3(-1e30f, -1e30f, 0.f)}));
    for (size_t c = 0; uv && mat && c < uv->data.v2.n; c++) { const uint32_t w = mat->data.u32.p[c / 3]; if (w >= b.n) continue; for (int q = 0; q < 2; q++) { const float x = uv->data.v2.p[c].c[q]; b.p[w].lo.c[q] = leastf(b.p[w].lo.c[q], x); b.p[w].hi.c[q] = mostf(b.p[w].hi.c[q], x); } }
    for (size_t i = 0; i < b.n; i++) {
        const Tree *x = mats->p[i].is, *base = jot_get(jot_get(x, "pbrMetallicRoughness"), "baseColorTexture");
        const bool pictured = !jot_none(base) || !jot_none(jot_get(x, "normalTexture")), tiles = pictured && (b.p[i].hi.c[0] - b.p[i].lo.c[0] > 4.f || b.p[i].hi.c[1] - b.p[i].lo.c[1] > 4.f);
        n += !sees_through(x) && !tiles;
    }
    return n;
}

// ---- what it is bumped into by
static uint32_t top(Ids *l, uint32_t i) { while (AT(*l, i) != i) { l->p[i] = l->p[l->p[i]]; i = l->p[i]; } return i; }
/// Which of its materials are leaves: cut out, and on many small cards that look every way. A fence of one card is none.
static Flags leaves_of(Mem *m, const Made *k) {
    static const char *const WORD[] = {"leaf", "leaves", "foliage", "branch", "grass", "fern", "ivy", "flower", "needle", "petal", "frond", "feather", "hair", "fur", "bush", "moss", "twig"};
    const Tree *mats = jot_get(k->t.doc, "materials");
    const Layer *mat = mesh_layer(&k->t.body, "mat");
    Flags o = {0};
    SIZED(m, o, many(mats)); FILL(o, 0);
    for (size_t i = 0; i < o.n; i++) {
        Text t;
        if (!jot_is(jot_get(mats->p[i].is, "alphaMode"), "MASK") && !jot_is(jot_get(mats->p[i].is, "alphaMode"), "BLEND")) continue;
        const char *name = jot_word(jot_get(mats->p[i].is, "name"), &t) ? jot_word_of(m, t) : "";
        for (size_t w = 0; w < sizeof WORD / sizeof *WORD; w++) if (strcasestr(name, WORD[w])) o.p[i] = 1;
        if (o.p[i] || !jot_is(jot_get(mats->p[i].is, "alphaMode"), "MASK")) continue;
        Ids of = {0};
        double lean[3] = {0.}, all = 0.;
        size_t pieces = 0;
        SIZED(m, of, k->t.body.at.n);
        for (size_t p = 0; p < of.n; p++) of.p[p] = (uint32_t)p;
        for (size_t f = 0; f < mat->data.u32.n; f++) if (mat->data.u32.p[f] == i) {
            const uint32_t *c = &AT(k->t.body.corners, f * 3);
            const V3 w = face_way(&k->t.body, f);
            for (int q = 0; q < 3; q++) lean[q] += fabs((double)w.c[q]);
            all += (double)len(w);
            for (int q = 1; q < 3; q++) { const uint32_t x = top(&of, c[0]), y = top(&of, c[q]); if (x != y) of.p[x] = y; }
        }
        Flags had = {0};
        SIZED(m, had, of.n); FILL(had, 0);
        for (size_t f = 0; f < mat->data.u32.n; f++) if (mat->data.u32.p[f] == i) { const uint32_t r = top(&of, AT(k->t.body.corners, f * 3)); pieces += !had.p[r]; had.p[r] = 1; }
        const double most_ = most(lean[0], most(lean[1], lean[2]));
        o.p[i] = pieces >= LEAVES && most_ < .85 * all;
    }
    return o;
}
static bool right_name(const char *hull, const char *of) {
    const size_t n = of ? strlen(of) : 0;
    return n && strlen(hull) >= 4 && hull[3] == '_' && !strncmp(hull + 4, of, n) && (!hull[4 + n] || hull[4 + n] == '_');
}
/// What is wrong with how hulls lie on it, or NULL.
static const char *lie_ill(const Made *k, const ReadyLies *l, double *worth) {
    Mem *m = k->m;
    const double deep = l->near * l->near * l->near * 1000., all = (double)k->size.c[0] * (double)k->size.c[1] * (double)k->size.c[2] * 1000.;
    if (l->shut > most(2., most(4. * deep, .02 * all)) && l->out > 1.5 * l->near) { *worth = .75; return jot_fmt(m, "its own collision fills what is open: %.0f litres, up to %s off the model at %s", l->shut, metres(m, l->out), spot(m, l->out_at)); }
    if (l->bare > most(2. * l->near, .1 * k->large)) { *worth = .65; return jot_fmt(m, "its own collision leaves out what stands %s beyond it at %s", metres(m, l->bare), spot(m, l->bare_at)); }
    if (l->out > most(3. * l->near, .15 * k->large)) { *worth = .5; return jot_fmt(m, "its own collision stands %s off the model at %s", metres(m, l->out), spot(m, l->out_at)); }
    return NULL;
}
static void bumped(Made *k) {
    const ReadyAsk *a = k->ask;
    const ReadyBudget *b = &ready_BUDGETS[a->kind];
    ReadyTold *o = k->o;
    Mem *m = k->m, own;
    if (!a->collision) return;
    mem_open(&own);
    const Flags leaf = leaves_of(&own, k);
    const Layer *mat = mesh_layer(&k->t.body, "mat");
    Tris tris = {0};
    size_t left = 0;
    for (size_t f = 0; f < faces_of(&k->t.body); f++) {
        const uint32_t w = AT(mat->data.u32, f), *c = &AT(k->t.body.corners, f * 3);
        if (w < leaf.n && leaf.p[w]) { left++; continue; }
        PUSH(&own, tris, ((Tri){{c[0], c[1], c[2]}}));
    }
    if (!tris.n) { FIND(k, "collision", .2, NULL, "it is all leaves, so there is nothing to bump into (collision=8 makes eight pieces of them all the same)"); left = 0; if (!a->pieces) { mem_close(&own); return; } for (size_t f = 0; f < faces_of(&k->t.body); f++) { const uint32_t *c = &AT(k->t.body.corners, f * 3); PUSH(&own, tris, ((Tri){{c[0], c[1], c[2]}})); } }
    const ReadyBump bump = {.most = a->pieces ? a->pieces : a->kind ? b->hulls : 0, .near = b->near * k->large, .threads = a->threads};
    bool good = false, wrong = false;
    size_t bad = 0;
    const char *said = NULL;
    double worth = 0.;
    if (k->t.hulls.n) {
        for (size_t i = 0; i < k->t.hulls.n; i++) {
            ReadyHull h;
            if (!ready_hull_of(m, k->t.hulls.p[i].at, &h)) { bad++; continue; }
            PUSH(m, o->hulls, h);
            wrong |= !right_name(k->t.hulls.p[i].name, k->t.name);
        }
        if (o->hulls.n && ready_hulls_lie(m, k->t.body.at, tris, &o->hulls, &(ReadyBump){.near = bump.near, .threads = a->threads}, &o->lies)) said = lie_ill(k, &o->lies, &worth);
        if (!o->hulls.n) { said = "what it has to be bumped into by is flat or empty: an engine drops it"; worth = .8; }
        good = !said || a->keep;
        if (good && wrong && !k->t.ours) FIND(k, "collision", .6, "named after it", "its own collision has names Unreal does not take for it (%s): that comes in as something to see", k->t.hulls.p[0].name);
        if (good && bad) FIND(k, "collision", .3, "left out", "%zu of its %zu pieces of collision %s flat or empty", bad, k->t.hulls.n, bad == 1 ? "is" : "are");
    }
    if (a->collision > 0 && !a->keep && a->pieces) good = false;
    if (!good && !k->t.ours) {
        const ReadyHulls had = o->hulls;
        const ReadyLies lay = o->lies;
        o->hulls = (ReadyHulls){0};
        const char *why = ready_hulls(m, k->t.body.at, tris, &bump, &o->hulls, &o->lies);
        const char *does = why ? NULL : jot_fmt(m, "%zu convex piece%s, %s", o->hulls.n, o->hulls.n == 1 ? "" : "s", off_by(m, o->lies.out));
        double ill = 0.;
        const char *still = why ? NULL : lie_ill(k, &o->lies, &ill);
        // New ones that have the same fault are no better: those it has stay.
        if (still && said && had.n && ill >= worth) { o->hulls = had; o->lies = lay; mem_close(&own); return; }
        if (still && ill == .65) FIND(k, "collision", .4, NULL, "what stands %s beyond it at %s is left out of the collision: too small beside the rest", metres(m, o->lies.bare), spot(m, o->lies.bare_at));
        if (why) FIND(k, "collision", .7, NULL, "nothing to bump into can be made for it: %s", why);
        else if (said) FIND(k, "collision", worth, does, "%s", said);
        else if (!k->t.hulls.n) FIND(k, "collision", .9, does, "there is nothing to bump into: one walks and shoots through it");
        if (!why && o->lies.shut > most(20. * o->lies.near * o->lies.near * o->lies.near * 1000., .02 * (double)k->size.c[0] * (double)k->size.c[1] * (double)k->size.c[2] * 1000.)) FIND(k, "collision", .4, NULL, "%zu pieces still fill what is open in it, up to %s off the model at %s: a land or a house to walk about in wants Use Complex Collision As Simple on its mesh in Unreal", o->hulls.n, metres(m, o->lies.out), spot(m, o->lies.out_at));
    } else if (!good) { if (said) FIND(k, "collision", worth, NULL, "%s", said); else FIND(k, "collision", .9, NULL, "there is nothing to bump into: a.done(collide=\"mesh\") in its recipe"); }
    if (left && o->hulls.n && !k->t.hulls.n) PUSH(m, o->facts, jot_fmt(m, "its leaves are left out of the collision"));
    mem_close(&own);
}

// ---- light that is baked
static void lit(Made *k) {
    static const char *const SETS[READY_SETS] = {"uv", "uv1", "uv2", "uv3", "uv4", "uv5"};
    const ReadyAsk *a = k->ask;
    ReadyTold *o = k->o;
    Mesh *b = &k->t.body;
    o->light_set = -1;
    if (!a->light) return;
    int first = -1, had = 0;
    ReadyLit best = {0}, bad = {0};
    for (int i = 1; i <= READY_SETS && first < 0 && a->light < 1; i++) {
        const int s = i % READY_SETS;                                       // one of its own before the one it wears
        const ReadyLit l = ready_light_of(k->m, b, SETS[s]);
        if (s && l.there) had++;
        if (l.side && l.twice <= .002 && !l.out && (l.side <= 512 || a->kind == READY_HERO)) { first = s; best = l; } else if (l.there && (s || !had)) bad = l;
    }
    if (first >= 0) { o->light_set = first; o->light_side = best.side; return; }
    // Those nothing wears go, or the new one would be the seventh.
    Text said = jot_text(k->m, jot_get(k->t.doc, "materials"), false);
    const bool more = jot_find(said, "\"texCoord\":1") != SIZE_MAX || jot_find(said, "\"texCoord\":2") != SIZE_MAX || jot_find(said, "\"texCoord\":3") != SIZE_MAX;
    const char *how = had ? bad.out ? "its second set of UVs leaves the square" : bad.twice > .002 ? jot_fmt(k->m, "%.0f%% of its second set of UVs lies on itself", within(bad.twice * 100., 1., 100.)) : "the pieces of its second set of UVs touch" : bad.there ? "it has no second set of UVs, and the first lies on itself or beyond the square" : "it has no UVs";
    if (bad.there && !had && !bad.out && bad.twice <= .002) how = "it has no second set of UVs, and in the first the pieces touch";
    const size_t n = faces_of(b);
    if (k->t.ours) { FIND(k, "light", .3, NULL, "%s: light baked onto it is spotted (a.texture(.., lightmap=True) in its recipe; Lumen wants none)", how); return; }
    if (n > MOST_LIT && a->light < 1) { PUSH(k->m, o->facts, jot_fmt(k->m, "no UVs for baked light are made for more than %d triangles (light=True does; Lumen wants none)", MOST_LIT)); return; }
    if (!more) for (size_t i = 0; i < b->layers.n;) { if (!strncmp(b->layers.p[i].name, "uv", 2) && b->layers.p[i].name[2]) b->layers.p[i] = b->layers.p[--b->layers.n]; else i++; }
    uint32_t side = 0;
    size_t pieces = 0;
    const double density = a->kind ? (double)ready_BUDGETS[a->kind].light : 16.;
    const char *why = ready_light(k->m, b, density, a->threads, &side, &pieces);
    if (why) { FIND(k, "light", .35, NULL, "%s: light baked onto it is spotted, and %s", how, why); return; }
    int sets = 0;
    for (int s = 0; s < READY_SETS; s++) sets += mesh_layer(b, SETS[s]) != NULL;
    // One without any is lit by its first: there must be a first.
    o->light_set = sets;
    o->light_side = side;
    if (a->light < 1) FIND(k, "light", .35, jot_fmt(k->m, "a set of their own at index %d, %zu piece%s", sets, pieces, pieces == 1 ? "" : "s"), "%s: light baked onto it is spotted (Lumen wants none)", how);
}

// ---- places with a name
static const char *placed_in(Made *k, ReadySpots *out) {
    const char *names = NULL;
    size_t n = 0;
    for (size_t i = 0; i < k->t.spots.n; i++) {
        ReadySpot s = k->t.spots.p[i];
        bool said = false;
        for (size_t q = 0; q < k->ask->sockets.n; q++) said |= !strcasecmp(k->ask->sockets.p[q].name, s.name);
        if (said) continue;
        if (!s.named) { n++; names = names ? n < 4 ? jot_fmt(k->m, "%s, %s", names, s.name) : names : s.name; }
        const char *q = ready_name(k->m, "", s.name);
        s.name = *s.name == *q ? q : jot_fmt(k->m, "%c%s", *s.name, q + 1);
        PUSH(k->m, *out, s);
    }
    if (n && !k->t.ours) FIND(k, "sockets", .25, "named so", "%zu empty node%s mark%s a place (%s%s): Unreal makes a socket only of SOCKET_ and a name", n, n == 1 ? "" : "s", n == 1 ? "s" : "", names, n > 3 ? ", .." : "");
    for (size_t i = 0; i < k->ask->sockets.n; i++) if (k->ask->sockets.p[i].named) PUSH(k->m, *out, k->ask->sockets.p[i]);
    for (size_t i = 0; i < out->n; i++) {
        double off = 0.;
        for (int c = 0; c < 3; c++) { const double x = out->p[i].at.m[c][3], d = most((double)k->box.lo.c[c] - x, x - (double)k->box.hi.c[c]); if (d > 0.) off += d * d; }
        if (sqrt(off) > k->large) FIND(k, "sockets", .3, NULL, "the socket %s lies %s off the model", out->p[i].name, metres(k->m, sqrt(off)));
    }
    return NULL;
}

/// Things that stand beside each other and do not touch: a kit in one file.
static size_t apart(const ReadyThings *l) {
    if (l->n < 2 || l->n > 1000) return 0;
    for (size_t i = 0; i < l->n; i++) for (size_t k = 0; k < i; k++) {
        const Box3 *a = &l->p[i].box, *b = &l->p[k].box;
        float gap = -3e38f, large = 0.f;
        for (int c = 0; c < 3; c++) { gap = mostf(gap, mostf(a->lo.c[c] - b->hi.c[c], b->lo.c[c] - a->hi.c[c])); large = mostf(large, leastf(a->hi.c[c] - a->lo.c[c], b->hi.c[c] - b->lo.c[c])); }
        if (!(gap > large * .02f)) return 0;
    }
    return l->n;
}
static int by_worth(const void *a, const void *b) { const ReadyFind *x = a, *y = b; return x->worth < y->worth ? 1 : x->worth > y->worth ? -1 : 0; }
const char *ready_made(Mem *m, const uint8_t *file, size_t n, const ReadyAsk *ask, Bytes *out, ReadyTold *o) {
    Made k = {.m = m, .ask = ask, .o = o};
    *o = (ReadyTold){.light_set = -1};
    *out = (Bytes){0};
    const char *why = ready_read(m, file, n, ask->only, ask->threads, &k.t);
    if (why) return why;
    measured(&k);
    if (!(k.large > 0.)) return "it has no size";
    Layer *seen = ask->screen ? mesh_layer(&k.t.body, "color") : NULL;
    for (size_t i = 0; seen && i < seen->data.v3.n; i++) for (int c = 0; c < 3; c++) { float *x = &seen->data.v3.p[i].c[c]; *x = *x <= .04045f ? *x / 12.92f : powf((*x + .055f) / 1.055f, 2.4f); }
    ReadyModel *t = &k.t;
    o->ours = t->ours; o->moves = t->moves;
    const char *thing = ask->only != SIZE_MAX ? AT(t->things, ask->only).name : NULL, *own = thing && !ready_plain_name(thing) ? thing : t->name, *front = t->moves ? "SK_" : "SM_";
    const bool bare = ready_plain_name(own);
    k.name = o->name = ask->name ? ready_name(m, front, ask->name) : !bare ? ready_name(m, front, own) : ask->only != SIZE_MAX ? ready_name(m, front, jot_fmt(m, "%s_%zu", ask->stem, ask->only + 1)) : ready_name(m, front, ask->stem);
    if (bare && !ask->name && !t->ours && ask->names) FIND(&k, "names", .2, jot_fmt(m, "called %s", o->name), "it has no name that says anything%s", own ? jot_fmt(m, " (%s)", own) : "");
    const bool forms = ask->up || ask->front || ask->pivot || ask->pivot_said || ask->height > 0. || ask->size > 0. || ask->scale > 0. || ask->tris || ask->sockets.n || ask->collision > 0 || ask->light > 0 || ask->one > 0;
    if (t->moves && forms) return "it has bones, clips or shapes, which stay as they are: only its names and pictures are made ready here (art_convert(path, out, scale=..) for its size; collision and sockets of bones are made in Unreal)";
    if (ask->only == SIZE_MAX && !t->moves) {
        o->things = apart(&t->things);
        for (size_t i = 0; i < o->things && i < 4; i++) { const char *q = t->things.p[i].name; o->of_things = o->of_things ? jot_fmt(m, "%s, %s", o->of_things, q ? q : "-") : q ? q : "-"; }
        if (o->things && !t->ours) FIND(&k, "parts", .55, NULL, "it holds %zu things that stand apart from each other (%s%s): each=True writes each as a file of its own, about its own pivot", o->things, o->of_things, o->things > 4 ? ", .." : "");
    }
    // Sockets are told where they lie as the file is now, and go along; which way they look is told of what comes out.
    ReadyAsk mine = *ask;
    const size_t of_file = t->spots.n;
    for (size_t i = 0; i < ask->sockets.n; i++) PUSH(m, t->spots, ask->sockets.p[i]);
    if ((why = stood_up(&k)) || (why = sized(&k)) || (!t->moves && (why = rooted(&k)))) return why;
    if (!(k.large > 1e-5 && k.large < 1e6)) return jot_fmt(m, "it is %.3g m large, which is no size for anything: height=, size= or scale= says another", k.large);
    mine.sockets = (ReadySpots){0};
    for (size_t i = of_file; i < t->spots.n; i++) { ReadySpot s = t->spots.p[i]; for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) s.at.m[r][c] = ask->sockets.p[i - of_file].at.m[r][c]; s.named = true; PUSH(m, mine.sockets, s); }
    t->spots.n = of_file;
    k.ask = &mine;
    ReadyPics pics;
    ReadyWorn worn;
    ReadySpots sockets = {0};
    const size_t was_mats = many(jot_get(t->doc, "materials"));
    if (!t->moves && !t->ours) (void)thinned(&k);
    ReadyFinds none = {0};
    if ((why = ready_tidy(m, t, &mine, o->name, &pics, &worn, t->ours ? &none : &o->finds))) return why;
    if (!t->moves && !t->ours && mine.one && worn.mats > 1 && (mine.one > 0 || worn.mats > ready_BUDGETS[mine.kind].mats)) {
        Mem own_;
        mem_open(&own_);
        const size_t could = may_join(&k, &own_), had = worn.mats;
        mem_close(&own_);
        size_t now = could > 1 ? had - could + 1 : had;
        const char *does = now < had ? jot_fmt(m, "%zu, %s", now, now == 1 ? "its pictures on one sheet" : "what one sees through or what is laid over and over by itself") : NULL;
        if (does && faces_of(&t->body) > MOST_ONE && mine.one < 1) does = NULL;
        if (does && t->far.n) does = NULL;
        if (does && mine.write) {
            // The least sheet on which its pictures stay as fine as they are, and none that takes much more of the graphics card than they do now.
            const ReadyModel was = *t;
            const ReadyWorn wore = worn;
            const ReadyPics had_pics = pics;
            const uint32_t most_ = ready_BUDGETS[mine.kind].side ? ready_BUDGETS[mine.kind].side : 4096;
            bool good = false;
            for (uint32_t side = 256; side <= most_ && !good; side *= 2) {
                if ((double)side * side < wore.px * .9 && side < most_) continue;
                if (side > 256 && (double)side * side > wore.px * 20.) break;     // more pixels do not help
                *t = was;
                if (!joined(&k, &had_pics, had, side)) break;
                if ((why = ready_tidy(m, t, &mine, o->name, &pics, &worn, &none))) return why;
                good = worn.texel >= wore.texel * .8 || (side == most_ && (mine.kind || worn.texel >= wore.texel * .5));
                if (worn.mb > wore.mb * 2.5 + 3. && mine.one < 1) { good = false; break; }
            }
            if (good) does = jot_fmt(m, "%zu, %s", worn.mats, worn.mats == 1 ? "its pictures on one sheet" : "what one sees through or what is laid over and over by itself"); else { *t = was; worn = wore; pics = had_pics; does = NULL; }
        }
        if (does || mine.one > 0 || mine.kind) FIND(&k, "materials", .4, does, "%zu materials: each is a draw of its own%s", had, does ? "" : t->far.n ? "; they cannot be one while its sparser versions wear them too" : now < had && !mine.write ? " (one=True puts them on one sheet)" : now < had ? "; on one sheet they would lose too much or take too much" : ", and they cannot be one");
    }
    if (!t->moves) {
        bumped(&k);
        lit(&k);
        (void)placed_in(&k, &sockets);
        o->body = t->body;
    }
    // ---- what it is, in a line each
    const V3 s = k.size;
    PUSH(m, o->facts, jot_fmt(m, "%s wide, %s deep, %s high%s", metres(m, (double)s.c[0]), metres(m, (double)s.c[1]), metres(m, (double)s.c[2]), t->moves ? ", at rest" : ""));
    PUSH(m, o->facts, jot_fmt(m, "%zu triangles, %zu material%s%s, %zu picture%s%s%s", faces_of(&t->body), worn.mats, worn.mats == 1 ? "" : "s", was_mats > worn.mats ? jot_fmt(m, " (of %zu)", was_mats) : "", worn.pics, worn.pics == 1 ? "" : "s", worn.pics ? jot_fmt(m, " to %zu, %.1f MB on the graphics card", worn.wide, worn.mb) : "", worn.texel > 0. ? jot_fmt(m, ", %.0f pixels a metre", worn.texel) : ""));
    if (t->meshes > 1 && !t->moves) PUSH(m, o->facts, jot_fmt(m, "%zu meshes, as one", t->meshes));
    if (o->hulls.n) PUSH(m, o->facts, jot_fmt(m, "%zu piece%s of collision, %s", o->hulls.n, o->hulls.n == 1 ? "" : "s", off_by(m, o->lies.out)));
    if (o->light_set >= 0) PUSH(m, o->facts, jot_fmt(m, "baked light: UVs at index %d, a picture of %u", o->light_set, (unsigned)o->light_side));
    if (t->far.n) PUSH(m, o->facts, jot_fmt(m, "%zu sparser version%s", t->far.n, t->far.n == 1 ? "" : "s"));
    if (sockets.n) { const char *l = sockets.p[0].name; for (size_t i = 1; i < sockets.n && i < 12; i++) l = jot_fmt(m, "%s, %s", l, sockets.p[i].name); PUSH(m, o->facts, jot_fmt(m, "sockets: %s", l)); }
    if (!t->moves && !t->ours && t->cameras + t->lights) PUSH(m, o->facts, jot_fmt(m, "%zu light%s and %zu camera%s left out: a mesh has none", t->lights, t->lights == 1 ? "" : "s", t->cameras, t->cameras == 1 ? "" : "s"));
    if (t->moves) PUSH(m, o->facts, jot_fmt(m, "%zu bones, %zu clips, %zu shapes: only its names and pictures are looked at", t->bones, t->clips, t->shapes));
    // The worst first, and as they came where they are alike.
    for (size_t i = 0; i < o->finds.n; i++) o->finds.p[i].worth -= 1e-6 * (double)i;
    if (o->finds.n) qsort(o->finds.p, o->finds.n, sizeof *o->finds.p, by_worth);
    if (t->ours || !ask->write) return NULL;
    return ready_written(m, t, o->name, &o->hulls, &sockets, &pics, out);
}
