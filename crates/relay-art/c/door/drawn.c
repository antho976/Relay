// A maker's mesh drawn out or in until its outline is the one of the thing in photographs whose cameras `match` keeps: all of it goes, as one bends rubber, so
// that what is finer than the bend stays as it was made and an eye goes with its head. What a photograph does not show is left to those that do.
#include "door/door.h"
#include "photo/photo.h"
#include "view/folder.h"
#include "review/cut.h"
#include "review/see.h"
#include "base/safe.h"
#include <float.h>

enum { SIDE = 900, TURNS = 8, MOST = 96 };
typedef struct { const char *name; SeeCam cam; size_t w, h; Flags mask; Floats in, out; float was, now; double kept, all; bool idle; } View_;
LIST(View_, Views_);
/// A place of the outline and how far it is to go, metres.
typedef struct { V3 at, by; } Pull;
LIST(Pull, Pulls);

/// Where the outline of the mesh lies in one photograph against that of the thing: its places are put to `out`; the mean of how far off, metres.
static float off_of(Mem *m, View_ *v, const Mesh *s, float far, unsigned threads, Pulls *out) {
    Mem own;
    mem_open(&own);
    const size_t w = v->w, h = v->h;
    const SeeSeen g = see_seen(&own, s, &v->cam, (size_t[2]){w, h}, NULL, threads);
    double sum = 0.;
    v->kept = v->all = 0.;
    for (size_t y = 3; y + 3 < h; y++) for (size_t x = 3; x + 3 < w; x++) {
        const size_t i = y * w + x;
        if (AT(g.tri, i) == SEE_NONE || (AT(g.tri, i - 1) != SEE_NONE && AT(g.tri, i + 1) != SEE_NONE && AT(g.tri, i - w) != SEE_NONE && AT(g.tri, i + w) != SEE_NONE)) continue;
        float n[2] = {0.f, 0.f};
        for (int b = -3; b <= 3; b++) for (int a = -3; a <= 3; a++) if (AT(g.tri, (size_t)((int64_t)y + b) * w + (size_t)((int64_t)x + a)) == SEE_NONE) { n[0] += (float)a; n[1] += (float)b; }
        const float l = sqrtf(n[0] * n[0] + n[1] * n[1]);
        if (!(l > 0.f)) continue;                            // a hair or a pinhole: no side is out
        const float z = AT(g.z, i), a_pixel = see_pixel(&v->cam, w, z), much = AT(v->mask, i) ? AT(v->out, i) - 1.f : -AT(v->in, i), go = much * a_pixel;
        v->all += 1.;
        if (!(fabsf(go) <= far)) continue;
        v->kept += 1.;
        sum += (double)fabsf(go);
        V3 o, d;
        see_ray(&v->cam, ((float)x + .5f) / (float)w, ((float)y + .5f) / (float)h, &o, &d);
        const Eye *e = &v->cam.eye;
        const V3 at = add(o, mul(d, e->flat ? z : z / mostf(-dot(d, e->back), 1e-6f)));
        if (out) PUSH(m, *out, ((Pull){at, add(mul(e->right, go * n[0] / l), mul(e->up, -go * n[1] / l))}));
    }
    mem_close(&own);
    return v->kept > 0. ? (float)(sum / v->kept) : 0.f;
}

// ---- the bend: nets of points, each half as wide as the one before, that carry what is left (Lee's multilevel B-splines)
typedef struct { V3 lo; float wide; size_t n[3]; V3s at; } Bend;
static void shares(float t, float o[4]) {
    const float u = 1.f - t;
    o[0] = u * u * u / 6.f; o[1] = (3.f * t * t * t - 6.f * t * t + 4.f) / 6.f; o[2] = (-3.f * t * t * t + 3.f * t * t + 3.f * t + 1.f) / 6.f; o[3] = t * t * t / 6.f;
}
static void spot_of(const Bend *g, V3 p, size_t c[3], float s[3][4]) {
    for (int k = 0; k < 3; k++) {
        const float x = withinf((p.c[k] - g->lo.c[k]) / g->wide, 0.f, (float)(g->n[k] - 4) + .9999f), f = floorf(x);
        c[k] = place((double)f);
        shares(x - f, s[k]);
    }
}
static V3 bent(const Bend *g, V3 p) {
    size_t c[3];
    float s[3][4];
    V3 o = {{0.f}};
    spot_of(g, p, c, s);
    for (size_t z = 0; z < 4; z++) for (size_t y = 0; y < 4; y++) for (size_t x = 0; x < 4; x++) o = add(o, mul(AT(g->at, ((c[2] + z) * g->n[1] + c[1] + y) * g->n[0] + c[0] + x), s[0][x] * s[1][y] * s[2][z]));
    return o;
}
static Bend bend_of(Mem *m, const Pulls *l, V3 lo, V3 hi, float wide) {
    Bend g = {.lo = lo, .wide = wide};
    for (int k = 0; k < 3; k++) g.n[k] = place((double)((hi.c[k] - lo.c[k]) / wide)) + 4;
    const size_t all = g.n[0] * g.n[1] * g.n[2];
    Floats held = {0};
    SIZED(m, g.at, all);
    SIZED(m, held, all);
    FILL(g.at, ((V3){{0.f}}));
    FILL(held, 0.f);
    for (size_t i = 0; i < l->n; i++) {
        size_t c[3];
        float s[3][4], sum = 0.f;
        spot_of(&g, l->p[i].at, c, s);
        for (int q = 0; q < 64; q++) { const float w = s[0][q % 4] * s[1][q / 4 % 4] * s[2][q / 16]; sum += w * w; }
        for (size_t z = 0; z < 4; z++) for (size_t y = 0; y < 4; y++) for (size_t x = 0; x < 4; x++) {
            const float w = s[0][x] * s[1][y] * s[2][z];
            const size_t at = ((c[2] + z) * g.n[1] + c[1] + y) * g.n[0] + c[0] + x;
            AT(g.at, at) = add(AT(g.at, at), mul(l->p[i].by, w * w * w / sum));
            AT(held, at) += w * w;
        }
    }
    for (size_t i = 0; i < all; i++) if (AT(held, i) > 0.f) AT(g.at, i) = mul(AT(g.at, i), 1.f / (AT(held, i) + 1e-3f));
    return g;
}
typedef struct { const Bend *g; size_t n; V3s *at; } Bending;
static void bend_some(void *of, size_t from, size_t to) {
    const Bending *w = of;
    for (size_t i = from; i < to; i++) { const V3 p = AT(*w->at, i); V3 by = {{0.f}}; for (size_t k = 0; k < w->n; k++) by = add(by, bent(&w->g[k], p)); AT(*w->at, i) = add(p, by); }
}

static const char *view_in(Door *d, const char *name, View_ *v) {
    Mem *m = d->m;
    PhotoKept k;
    const char *why;
    Bytes file;
    PlateOf plate;
    CutOf cut;
    const Json none = {0};
    if (!photo_named(m, d->root, strncmp(name, "photo:", 6) ? name : name + 6, &k, &why)) return why;
    if (!folder_read(m, d->root, k.photo, &file, &why)) return why;
    if (!snap_read(m, file.p, file.n, SIDE, d->threads, &plate, &why)) return jot_fmt(m, "%s: %s", k.photo, why);
    if (!subject_of(m, &plate, &none, NULL, 0, d->threads, &cut, &why)) return jot_fmt(m, "%s: no outline, %s", k.photo, why);
    if (cut.sure < .5f) door_note(d, "wrong", jot_fmt(m, "%s: the thing is not clearly told from what is behind it, so its outline may be wrong", name));
    *v = (View_){.name = name, .cam = {k.eye, {0.f, 0.f}}, .w = cut.w, .h = cut.h, .mask = cut.mask};
    Flags off = {0};
    Ids at = {0};
    SIZED(m, off, cut.mask.n);
    for (size_t i = 0; i < off.n; i++) off.p[i] = !cut.mask.p[i];
    subject_far(m, cut.mask.p, cut.w, cut.h, d->threads, &v->in, &at);
    subject_far(m, off.p, cut.w, cut.h, d->threads, &v->out, &at);
    return NULL;
}
const char *door_drawn(Door *d) {
    Mem *m = d->m;
    const DoorNames names = door_names(d, "photos");
    Mesh s = d->in.p[0].mesh;
    Views_ all = {0};
    Box3 box;
    const char *why;
    if (!names.n) return "drawn_to takes the names of photographs whose cameras match keeps: m.drawn_to(\"1\", \"2\")";
    if (!d->root) return "drawn_to needs a folder with photographs";
    if (!s.corners.n || !mesh_box(&s, &box)) return "m0 has no triangles";
    const float side = len(sub(box.hi, box.lo)), far = (float)within(door_real(d, "far", (double)side * .06), 0., (double)side), fine = mostf((float)door_real(d, "fine", (double)side / 10.), side / (float)MOST);
    for (size_t i = 0; i < names.n; i++) { View_ v; if ((why = view_in(d, names.p[i], &v))) return why; PUSH(m, all, v); }
    V3s at = {0};
    SIZED(m, at, s.at.n);
    copy(at.p, s.at.p, at.n * sizeof *at.p);
    s.at = at;
    const V3 round = v3(side * .15f, side * .15f, side * .15f);
    for (size_t turn = 0; turn <= TURNS; turn++) {
        Mem own;
        mem_open(&own);
        Pulls pulls = {0};
        for (size_t i = 0; i < all.n; i++) {
            View_ *v = &all.p[i];
            const size_t before = pulls.n;
            if (v->idle) continue;
            v->now = off_of(&own, v, &s, far, d->threads, &pulls);
            if (!turn) { v->was = v->now; v->idle = v->kept < .5 * v->all; }
            // Where most of it lies elsewhere the rest fits by chance: another thing was cut out, or its camera is wrong.
            if (v->idle) pulls.n = before;
        }
        if (turn == TURNS || !pulls.n) { mem_close(&own); break; }
        LIST(Bend, Bends);
        Bends nets = {0};
        for (float wide = side / 3.f; ; wide = mostf(wide * .5f, fine)) {
            const Bend g = bend_of(&own, &pulls, sub(box.lo, round), add(box.hi, round), wide);
            for (size_t i = 0; i < pulls.n; i++) pulls.p[i].by = sub(pulls.p[i].by, bent(&g, pulls.p[i].at));
            PUSH(&own, nets, g);
            if (wide <= fine * 1.001f) break;
        }
        share(at.n, 4096, d->threads, bend_some, &(Bending){nets.p, nets.n, &at});
        mem_close(&own);
    }
    Tree *off = jot_object(m);
    for (size_t i = 0; i < all.n; i++) {
        const View_ *v = &all.p[i];
        if (!(v->all > 0.)) { door_note(d, "wrong", jot_fmt(m, "%s: the mesh is not in the picture by its camera", v->name)); continue; }
        if (v->idle) { door_note(d, "wrong", jot_fmt(m, "%s: %.0f%% of its outline lies farther than %.3g mm from the photograph's, so this one was left out: its camera, or what was taken for the thing in it, is wrong", v->name, 100. - 100. * v->kept / v->all, (double)far * 1e3)); continue; }
        jot_set(m, off, v->name, jot_say(m, "%.2g mm, now %.2g", (double)v->was * 1e3, (double)v->now * 1e3));
        if (v->kept < .8 * v->all) door_note(d, "wrong", jot_fmt(m, "%s: %.0f%% of its outline lies farther than %.3g mm from the photograph's and was left: far= takes it in, if the two are to have the same parts there", v->name, 100. - 100. * v->kept / v->all, (double)far * 1e3));
    }
    jot_set(m, d->say, "off", off);
    door_give(d, "v", at.p, at.n, 1, 3, 'f', 4);
    return NULL;
}
