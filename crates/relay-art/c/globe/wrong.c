// Eyes that are only paint, and corneas that hide or double what is under them (globe/wrong.h).
#include "globe/wrong.h"
#include "ask/look.h"
#include <float.h>
#include <strings.h>

enum { FACES_MOST = 40000, SPOTS = 6 };
typedef struct {
    Ids tris;
    V3 mid; float r;
    bool ball, clear;            // round all over; or a skin one looks through, or that goes by the name of one
    uint32_t mat;
    // Of what is painted on it: how light the far side of it is, and the dark spot, which way that lies and how rough it is there.
    bool spot; V3 way; float rough;
} Orb;
LIST(Orb, Orbs);

static bool says(const char *name, const char *const *words, size_t n) { for (size_t i = 0; name && i < n; i++) if (strcasestr(name, words[i])) return true; return false; }
/// 1: it goes by an eye's name; 2: by that of its clear skin; 0: neither, or something about an eye that is not one.
static int called(const char *name) {
    static const char *const NOT[] = {"brow", "lash", "lid", "patch", "glass", "wear", "let", "hole", "wet", "water", "shadow", "socket", "liner", "bolt", "caruncle"}, *const SKIN[] = {"cornea", "eyeclear", "eye_clear", "eyeshell", "eye_shell"}, *const EYE[] = {"eye", "iris", "sclera"};
    return says(name, SKIN, sizeof SKIN / sizeof *SKIN) ? 2 : says(name, NOT, sizeof NOT / sizeof *NOT) ? 0 : says(name, EYE, sizeof EYE / sizeof *EYE) ? 1 : 0;
}
static uint32_t top(Ids *up, uint32_t x) { while (AT(*up, x) != x) { AT(*up, x) = AT(*up, AT(*up, x)); x = AT(*up, x); } return x; }
static const V3 *corner(const Mesh *s, size_t t, int k) { return &AT(s->at, AT(s->corners, AT(s->from, t) + (uint32_t)k)); }

/// The ball that lies nearest its points: four unknowns, solved as they stand.
static bool ball_of(const Mesh *s, Orb *o) {
    double a[4][5] = {{0.}};
    V3 mid = v3(0.f, 0.f, 0.f);
    const float n = (float)(o->tris.n * 3);
    for (size_t i = 0; i < o->tris.n; i++) for (int k = 0; k < 3; k++) mid = add(mid, mul(*corner(s, o->tris.p[i], k), 1.f / n));
    float size = 0.f;
    for (size_t i = 0; i < o->tris.n; i++) for (int k = 0; k < 3; k++) size = mostf(size, len(sub(*corner(s, o->tris.p[i], k), mid)));
    if (!(size > 1e-6f)) return false;
    for (size_t i = 0; i < o->tris.n; i++) for (int k = 0; k < 3; k++) {
        const V3 p = mul(sub(*corner(s, o->tris.p[i], k), mid), 1.f / size);
        const double row[5] = {(double)p.c[0], (double)p.c[1], (double)p.c[2], 1., (double)dot(p, p)};
        for (int x = 0; x < 4; x++) for (int y = 0; y < 5; y++) a[x][y] += row[x] * row[y];
    }
    for (int x = 0; x < 4; x++) {
        int best = x;
        for (int y = x + 1; y < 4; y++) if (fabs(a[y][x]) > fabs(a[best][x])) best = y;
        if (!(fabs(a[best][x]) > 1e-9)) return false;
        for (int y = 0; y < 5; y++) { const double v = a[x][y]; a[x][y] = a[best][y]; a[best][y] = v; }
        for (int z = 0; z < 4; z++) if (z != x) { const double by = a[z][x] / a[x][x]; for (int y = x; y < 5; y++) a[z][y] -= by * a[x][y]; }
    }
    V3 c;
    for (int x = 0; x < 3; x++) c.c[x] = (float)(a[x][4] / a[x][x] / 2.);
    const double rr = a[3][4] / a[3][3] + (double)dot(c, c);
    if (!(rr > 0.)) return false;
    o->mid = add(mid, mul(c, size));
    o->r = (float)sqrt(rr) * size;
    // At least half of one, and nearly all of it on it.
    size_t on = 0;
    V3 lo = v3(FLT_MAX, FLT_MAX, FLT_MAX), hi = mul(lo, -1.f);
    for (size_t i = 0; i < o->tris.n; i++) for (int k = 0; k < 3; k++) { const V3 p = *corner(s, o->tris.p[i], k); on += fabsf(len(sub(p, o->mid)) - o->r) < .03f * o->r; lo = lower(lo, p); hi = upper(hi, p); }
    int wide = 0;
    for (int k = 0; k < 3; k++) wide += hi.c[k] - lo.c[k] > 1.5f * o->r;
    o->ball = on * 20 > o->tris.n * 3 * 19 && wide >= 2;
    return true;
}
/// What is painted on it: a dark spot on what is lighter is a pupil.
static void read_on(const BodyOf *b, const V2s *uv, const Linear *line, Orb *o) {
    const Material *x = &AT(b->looks, o->mat);
    if (!uv || !x->color_map.of) return;
    V3 way = v3(0.f, 0.f, 0.f);
    float darkest = FLT_MAX, dark = 0.f, all = 0.f, light = 0.f, rough = 0.f;
    // Twice over: how dark the darkest is, then where all that is so lies.
    for (int pass = 0; pass < 2; pass++) for (size_t i = 0; i < o->tris.n; i++) {
        const uint32_t t = o->tris.p[i];
        const V3 *p[3] = {corner(b->mesh, t, 0), corner(b->mesh, t, 1), corner(b->mesh, t, 2)};
        const float area = len(cross(sub(*p[1], *p[0]), sub(*p[2], *p[0]))) / (float)(SPOTS * (SPOTS + 1) / 2);
        for (int u = 0; u < SPOTS; u++) for (int v = 0; v + u < SPOTS; v++) {
            const float f = ((float)u + .33f) / (float)SPOTS, g = ((float)v + .33f) / (float)SPOTS, h = 1.f - f - g;
            V2 at;
            for (int k = 0; k < 2; k++) at.c[k] = AT(*uv, t * 3).c[k] * h + AT(*uv, t * 3 + 1).c[k] * f + AT(*uv, t * 3 + 2).c[k] * g;
            Read r;
            material_read(x, line, at, v3(1.f, 1.f, 1.f), 1.f, 0.f, 0.f, &r);
            const V3 c = r.surface.color;
            const float is = .2126f * c.c[0] + .7152f * c.c[1] + .0722f * c.c[2];
            if (!pass) { darkest = leastf(darkest, is); continue; }
            all += area; light += is * area;
            if (is > darkest * 1.6f + .004f) continue;
            const V3 q = add(add(mul(*p[0], h), mul(*p[1], f)), mul(*p[2], g));
            way = add(way, mul(unit(sub(q, o->mid)), area)); dark += area; rough += sqrtf(r.surface.alpha) * area;
        }
    }
    if (!(dark > 0.f) || !(all > 0.f)) return;
    // In one place, small, and dark beside the rest.
    o->spot = darkest < .03f && dark < .2f * all && len(way) > .9f * dark && light / all > 4.f * (darkest + .01f);
    o->way = unit(way);
    o->rough = rough / dark;
}
static const char *length(Mem *m, float x) { return ask_say(m, x < .1f ? "%.3g mm" : "%.3g cm", (double)(x < .1f ? x * 1000.f : x * 100.f)); }

Faults globe_wrong(Mem *m, const BodyOf *b, unsigned threads) {
    (void)threads;
    Faults out = {0};
    const Mesh *s = b->mesh;
    const Layer *slots = mesh_layer(s, "mat"), *uvs = mesh_layer(s, "uv");
    const Ids *slot = slots && slots->data.kind == OF_U32 ? &slots->data.u32 : NULL;
    const V2s *uv = uvs && uvs->by == BY_CORNER && uvs->data.kind == OF_V2 ? &uvs->data.v2 : NULL;
    const size_t faces = s->corners.n / 3;
    Mem own;
    mem_open(&own);
    // The faces that go by an eye's name, by what they are of or by what part they are.
    Ids some = {0};
    Flags is = {0};
    for (size_t i = 0; i < b->mats.n; i++) PUSH(&own, is, (uint8_t)called(b->mats.p[i]));
    for (size_t t = 0; t < faces && some.n <= FACES_MOST; t++) {
        const uint32_t k = slot ? AT(*slot, t) : 0;
        const char *part = t < b->part.n && b->part.p[t] < b->parts.n ? b->parts.p[b->part.p[t]].name : NULL;
        if (k < b->looks.n && ((k < is.n && is.p[k]) || called(part))) PUSH(&own, some, (uint32_t)t);
    }
    if (!some.n || some.n > FACES_MOST) { mem_close(&own); return out; }
    // What hangs together by its places, whatever its points are.
    Mesh few = {0};
    for (size_t i = 0; i < some.n; i++) for (int k = 0; k < 3; k++) { PUSH(&own, few.at, *corner(s, some.p[i], k)); PUSH(&own, few.corners, (uint32_t)(i * 3 + (size_t)k)); }
    for (size_t i = 0; i <= some.n; i++) PUSH(&own, few.from, (uint32_t)(i * 3));
    const Mesh whole = mesh_weld(&own, &few, 1e-7f, threads);
    if (whole.corners.n != few.corners.n) { mem_close(&own); return out; }
    Ids up = {0}, of = {0};
    for (size_t i = 0; i < whole.at.n; i++) PUSH(&own, up, (uint32_t)i);
    for (size_t i = 0; i < some.n; i++) for (int k = 1; k < 3; k++) { const uint32_t x = top(&up, whole.corners.p[i * 3]), y = top(&up, whole.corners.p[i * 3 + (size_t)k]); up.p[x > y ? x : y] = x > y ? y : x; }
    SIZED(&own, of, whole.at.n);
    FILL(of, UINT32_MAX);
    Orbs orbs = {0};
    for (size_t i = 0; i < some.n; i++) {
        const uint32_t x = top(&up, whole.corners.p[i * 3]);
        if (of.p[x] == UINT32_MAX) { of.p[x] = (uint32_t)orbs.n; PUSH(&own, orbs, ((Orb){.mat = slot ? AT(*slot, some.p[i]) : 0})); }
        PUSH(&own, orbs.p[of.p[x]].tris, some.p[i]);
    }
    Linear line;
    material_linear(&line);
    for (size_t i = 0; i < orbs.n; i++) {
        Orb *o = &orbs.p[i];
        const Material *x = &AT(b->looks, o->mat);
        if (o->tris.n < 12 || !ball_of(s, o)) { o->r = 0.f; continue; }
        o->clear = x->glass > .3f || x->lens || (x->holes == HOLES_BLEND && x->alpha < .9f) || called(b->mats.p[o->mat]) == 2;
        read_on(b, uv, &line, o);
    }
    for (size_t i = 0; i < orbs.n; i++) {
        const Orb *o = &orbs.p[i];
        if (!(o->r > 0.f) || o->clear || !o->ball || !o->spot) continue;
        const Orb *over = NULL;
        bool more = false;
        for (size_t k = 0; k < orbs.n; k++) {
            const Orb *q = &orbs.p[k];
            if (k == i || !(q->r > 0.f) || len(sub(q->mid, o->mid)) > o->r * 1.1f || q->r > 2.f * o->r) continue;
            if (q->clear) over = q; else more = true;          // an iris of its own, before or in it
        }
        if (more) continue;
        const Material *skin = over ? &AT(b->looks, over->mat) : NULL;
        const bool shut = skin && !(skin->glass > .05f) && !skin->lens && skin->holes == HOLES_NONE;
        const V3 at = add(o->mid, mul(o->way, o->r));
        const char *what = b->mats.p[o->mat], *text, *fix;
        if (shut) {
            text = ask_say(m, "%s: no light goes through %s before it, and hides its iris", what, b->mats.p[over->mat]);
            fix = "its material: KHR_materials_transmission 1, ior 1.34, or an alpha of its own";
        } else if (over && over->spot) {
            text = ask_say(m, "%s: %s before it has an iris painted on it too, and one sees two", what, b->mats.p[over->mat]);
            fix = "no colour picture on the clear one";
        } else if (!over && o->rough > .2f && AT(b->looks, o->mat).coat < .3f) {
            text = ask_say(m, "%s: its iris is paint on a dull ball %s across: flat from the side, and nothing is mirrored in it", what, length(m, o->r * 2.f));
            fix = ask_say(m, "a.eye(at=(%.4g, %.4g, %.4g), r=%.3g, look=(%.2f, %.2f, %.2f)) makes one with a cornea; at the least a roughness of .05 there", (double)o->mid.c[0], (double)o->mid.c[1], (double)o->mid.c[2], (double)o->r, (double)o->way.c[0], (double)o->way.c[1], (double)o->way.c[2]);
        } else continue;
        // The other of the pair has the same wrong with it.
        bool told = false;
        for (size_t k = 0; k < out.n; k++) told |= !strcmp(out.p[k].part, what) && out.p[k].text[strlen(what) + 2] == text[strlen(what) + 2];
        if (told) continue;
        PUSH(m, out, ((Fault){.check = "eye", .worth = 1.5f, .part = what, .text = text, .fix = fix, .at = {true, at}, .near = o->r * 1.8f, .sided = true,
            .way = {atan2f(o->way.c[0], -o->way.c[1]) * 57.29578f, asinf(withinf(o->way.c[2], -1.f, 1.f)) * 57.29578f}}));
    }
    mem_close(&own);
    return out;
}
