// What is known of a body before it moves: how large it is, what of it is one piece, how heavy each is, what it stands on. By its shape; by names only
// where they say more.
#include <float.h>
#include "played/played.h"
#include "mesh/winding.h"
#include "rig/motion.h"

static char small(char c) { return c >= 'A' && c <= 'Z' ? (char)(c + 32) : c; }
bool played_says(const char *name, const char *const *words, size_t n) {
    for (size_t k = 0; k < n; k++) for (const char *p = name; *p; p++) {
        size_t i = 0;
        while (words[k][i] && small(p[i]) == words[k][i]) i++;
        if (!words[k][i]) return true;
    }
    return false;
}

typedef struct { V3 lo, hi; bool is; } Span;
static void widen(Span *s, V3 p) { s->lo = s->is ? lower(s->lo, p) : p; s->hi = s->is ? upper(s->hi, p) : p; s->is = true; }
static void join(Span *s, const Span *o) { if (o->is) { widen(s, o->lo); widen(s, o->hi); } }
LIST(Span, Spans);

/// Every so many of a list, at most `most_`.
static Ids few_of(Mem *m, Ids all, size_t most_) {
    Ids o = {0};
    const size_t step = all.n / most_ + 1;
    for (size_t i = 0; i < all.n; i += step) PUSH(m, o, all.p[i]);
    return o;
}
/// How many metres one length of the file is. A model as tall as a house or no taller than a thumb was most likely made in other lengths, and whoever puts it into
/// a game makes it larger or smaller there: what is told in centimetres goes by a body of a likely size.
static float unit_of(float high) { return high > 25.f && high < 2500.f ? 0.01f : 1.f; }

static bool foot_word(const char *s) { return SAYS(s, "foot", "ankle", "paw", "hoof") && !SAYS(s, "ik", "twist", "socket", "target", "pole", "ctrl", "attach"); }
static bool loose_word(const char *s) { return SAYS(s, "tail", "skirt", "cloth", "cape", "cloak", "hair", "rope", "chain", "strap", "weapon", "sword", "staff", "flag", "root", "robe", "dress"); }

/// What it stands on. Those that say so; else the ends of long limbs that are low, two at least, each across from another.
static void feet_of(Mem *m, PlayedBody *b, const Spans *under, const PlayedPoints *held) {
    const Joints *js = &b->f->joints;
    const size_t n = js->n;
    Flags is = {0};
    SIZED(m, is, n);
    size_t many = 0;
    for (size_t j = 0; j < n; j++) {
        bool ok = AT(*under, j).is && foot_word(AT(*js, j).name);
        for (size_t up = AT(*js, j).parent; ok && up != NO_BONE; up = AT(*js, up).parent) ok = !AT(is, up);
        is.p[j] = ok;
        many += ok;
    }
    // And those whose names do not say so, a dog's hands among them: the ends of long limbs that are low.
    const size_t named = many;
    if (n > 1) for (size_t j = 1; j < n; j++) {
        const Span *s = &AT(*under, j);
        const size_t up = AT(*js, j).parent;
        if (!s->is || up == NO_BONE || AT(*js, up).parent == NO_BONE || !AT(*under, up).is || loose_word(AT(*js, j).name)) continue;
        bool had = false;
        for (size_t k = 0; k < n && !had; k++) had = is.p[k] && (rig_under(b->f, k, j) || rig_under(b->f, j, k));
        // It comes down to the floor, stays low itself, and what it hangs on does not.
        const float low = b->low + 0.03f * b->high, knee = b->low + 0.24f * b->high;
        if (had || !(s->lo.c[2] < low && s->hi.c[2] < knee && AT(*under, up).hi.c[2] >= knee)) continue;
        // A limb: what it hangs on is longer than wide, so that is not the whole body.
        const V3 d = sub(AT(*under, up).hi, AT(*under, up).lo);
        if (!(d.c[2] > 0.8f * mostf(d.c[0], d.c[1]))) continue;
        is.p[j] = true;
        many++;
    }
    if (many < 2 || (!named && many > 8)) return;
    for (size_t j = 0; j < n; j++) {
        if (!is.p[j]) continue;
        Ids all = {0};
        for (size_t k = j; k < n; k++) if (rig_under(b->f, k, j)) for (size_t i = 0; i < AT(*held, k).n; i++) PUSH(m, all, held->p[k].p[i]);
        PUSH(m, b->feet, j);
        PUSH(m, b->soles, few_of(m, all, 160));
    }
}

void played_skin(Mem *m, const PlayedBody *b, V3s at, Tri3s *tris, V3s *just_off) {
    const Ids *c = &b->f->mesh.corners;
    V3s way = {0};
    SIZED(m, way, at.n);
    FILL(way, v3(0.f, 0.f, 0.f));
    tris->n = 0;
    for (size_t t = 0; t + 2 < c->n; t += 3) {
        const uint32_t *v = &c->p[t];
        const Tri3 x = {{AT(at, v[0]), AT(at, v[1]), AT(at, v[2])}};
        const V3 n = cross(sub(x.p[1], x.p[0]), sub(x.p[2], x.p[0]));
        for (int k = 0; k < 3; k++) way.p[v[k]] = add(way.p[v[k]], n);
        PUSH(m, *tris, x);
    }
    just_off->n = 0;
    for (size_t q = 0; q < b->some.n; q++) { const uint32_t v = b->some.p[q]; PUSH(m, *just_off, add(AT(at, v), mul(unit(AT(way, v)), 0.002f * b->high))); }
}
typedef struct { const Winding *w; const V3s *at; Flags *in; } Sunk;
static void sunk_of(void *of, size_t from, size_t to) { const Sunk *s = of; for (size_t q = from; q < to; q++) AT(*s->in, q) = fabsf(winding_at(s->w, AT(*s->at, q))) > 0.5f; }

PlayedBody played_body(Mem *m, const Figure *f, unsigned threads) {
    PlayedBody b = {.f = f, .threads = threads, .rest = rig_stands(m, f), .plain = moved_plains(m, f)};
    const size_t n = f->joints.n, points = f->mesh.at.n < f->skin.n ? f->mesh.at.n : f->skin.n;
    Spans own = {0}, under = {0};
    PlayedPoints held = {0};
    SIZED(m, own, n); FILL(own, (Span){0});
    SIZED(m, held, n); FILL(held, (Ids){0});
    Span all = {0};
    for (size_t v = 0; v < points; v++) {
        const uint16_t j = f->skin.p[v].c[0].bone;
        PUSH(m, b.own, j);
        const V3 p = f->mesh.at.p[v];
        if (j >= n || !(len(p) < 1e12f)) continue;
        widen(&own.p[j], p);
        widen(&all, p);
        PUSH(m, held.p[j], (uint32_t)v);
        PUSH(m, b.some, (uint32_t)v);
    }
    // Bones alone, as a file of clips has them.
    if (!all.is) for (size_t j = 0; j < n; j++) widen(&all, AT(b.rest, j).t);
    const V3 d = sub(all.hi, all.lo);
    b.low = all.lo.c[2];
    b.high = mostf(d.c[2], 0.35f * mostf(d.c[0], d.c[1]));
    if (!(b.high > 1e-6f)) b.high = 1.f;
    b.unit = unit_of(b.high);
    b.some = few_of(m, b.some, 2400);

    SIZED(m, under, n);
    for (size_t j = 0; j < n; j++) under.p[j] = own.p[j];
    for (size_t j = n; j-- > 1;) if (AT(f->joints, j).parent != NO_BONE) join(&AT(under, f->joints.p[j].parent), &under.p[j]);
    // A piece is what is large enough to be seen as one: a finger goes with the hand, a jaw with the head.
    for (size_t j = 0; j < n; j++) {
        const size_t up = f->joints.p[j].parent;
        const bool large = under.p[j].is && len(sub(under.p[j].hi, under.p[j].lo)) > 0.075f * b.high;
        // What only helps the skin over a joint is the bone's it helps.
        const bool helps = SAYS(f->joints.p[j].name, "twist", "correct", "roll", "helper", "jiggle");
        PUSH(m, b.main, up == NO_BONE || (large && !helps) ? j : AT(b.main, up));
    }
    // How heavy: what a bone's own faces enclose, seen from the middle of them.
    SIZED(m, b.weight, n); FILL(b.weight, 0.);
    SIZED(m, b.middle, n); FILL(b.middle, v3(0.f, 0.f, 0.f));
    for (size_t j = 0; j < n; j++) {
        V3 sum = v3(0.f, 0.f, 0.f);
        for (size_t i = 0; i < held.p[j].n; i++) sum = add(sum, f->mesh.at.p[held.p[j].p[i]]);
        if (held.p[j].n) b.middle.p[j] = mul(sum, 1.f / (float)held.p[j].n);
    }
    for (size_t t = 0; t + 2 < f->mesh.corners.n; t += 3) {
        const uint32_t *v = &f->mesh.corners.p[t];
        const size_t j = AT(b.own, v[0]);
        if (j >= n) continue;
        const V3 o = b.middle.p[j], x = sub(AT(f->mesh.at, v[0]), o), y = sub(AT(f->mesh.at, v[1]), o), z = sub(AT(f->mesh.at, v[2]), o);
        const double by = (double)dot(x, cross(y, z)) / 6.;
        if (isfinite(by)) b.weight.p[j] += by;
    }
    // A rod is as thick as four times what it holds by its skin.
    SIZED(m, b.thick, n); FILL(b.thick, 0.f);
    {
        Reals bulk = {0}, skin = {0};
        SIZED(m, bulk, n); FILL(bulk, 0.);
        SIZED(m, skin, n); FILL(skin, 0.);
        for (size_t j = 0; j < n; j++) AT(bulk, AT(b.main, j)) += fabs(b.weight.p[j]);
        for (size_t t = 0; t + 2 < f->mesh.corners.n; t += 3) {
            const uint32_t *v = &f->mesh.corners.p[t];
            const size_t j = AT(b.own, v[0]);
            const double a = (double)len(cross(sub(AT(f->mesh.at, v[1]), AT(f->mesh.at, v[0])), sub(AT(f->mesh.at, v[2]), AT(f->mesh.at, v[0])))) * 0.5;
            if (j < n && isfinite(a)) AT(skin, b.main.p[j]) += a;
        }
        for (size_t j = 0; j < n; j++) if (skin.p[j] > 0.) b.thick.p[j] = (float)(4. * bulk.p[j] / skin.p[j]);
    }
    double whole_ = 0.;
    for (size_t j = 0; j < n; j++) { b.weight.p[j] = fabs(b.weight.p[j]); whole_ += b.weight.p[j]; }
    for (size_t j = 0; j < n; j++) {
        b.weight.p[j] = whole_ > 0. ? b.weight.p[j] / whole_ : 0.;
        const Xf x = trs_xf(&AT(b.rest, j)), back = trs_invert(&x);
        b.middle.p[j] = xf_point(&back, b.middle.p[j]);
    }
    SIZED(m, b.sunk, b.some.n);
    FILL(b.sunk, 0);
    if (f->clips.n && f->mesh.corners.n) {
        Mem step;
        mem_open(&step);
        Tri3s tris = {0};
        V3s off = {0};
        played_skin(&step, &b, f->mesh.at, &tris, &off);
        const Winding w = winding_new(&step, tris, threads);
        Sunk s = {&w, &off, &b.sunk};
        share(b.some.n, 64, threads, sunk_of, &s);
        mem_close(&step);
    }
    // What one bone alone moves, and that hangs on a hand, on the root or on nothing, is a thing, not a part of a body.
    static const char *const BODY[14] = {"pelvis", "spine", "neck", "head", "clavicle", "upperarm", "lowerarm", "hand", "thigh", "calf", "foot", "ball", "tail", "jaw"};
    SIZED(m, b.thing, n);
    for (size_t j = 0; j < n; j++) {
        const size_t up = f->joints.p[j].parent;
        b.thing.p[j] = held.p[j].n > 0 && (up == NO_BONE || AT(f->joints, up).parent == NO_BONE || !strncmp(AT(b.plain, up), "hand", 4) || AT(b.thing, up));
        for (int k = 0; k < 14; k++) if (!strncmp(b.plain.p[j], BODY[k], strlen(BODY[k])) && strlen(b.plain.p[j]) < strlen(BODY[k]) + 4) b.thing.p[j] = 0;
        for (size_t i = 0; b.thing.p[j] && i < held.p[j].n; i++) b.thing.p[j] = AT(f->skin, held.p[j].p[i]).c[0].by > 0.98f;
    }
    if (points) feet_of(m, &b, &under, &held);
    static const char *const WANTS[6] = {"calf_l", "calf_r", "thigh_l", "thigh_r", "upperarm_l", "upperarm_r"};
    b.person = b.feet.n == 2;
    for (int i = 0; i < 6; i++) b.person = b.person && moved_find(b.plain, WANTS[i]) != NO_BONE;
    return b;
}
