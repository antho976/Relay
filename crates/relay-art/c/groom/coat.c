// A beast's hair as strands. Its own field says where it grows, how long it is, how far it stands off and which way it lies; its mane, its
// forelock and its tail's hair hang. Nothing here knows one kind of beast from another. The C of src/groom/coat.rs.
#include "groom/in.h"

int groom_coat_of(Mem *m, const RGroomRecipe *r, const GroomHide *hide, const Figure *f, GroomCoat *out, const char **why) {
    const bool long_ = recipe_is(r->kind, "mane");
    if (r->on.is || r->lines.n || !(long_ || recipe_is(r->kind, "fur"))) return 0;
    if (!hide) {
        if (!long_) return 0;
        *why = "a mane grows on a beast(); on anything else draw it: lines=[[..]]";
        return -1;
    }
    if (hide->ear_size <= 0.f) { *why = rig_words(m, "a %s has scales, no fur", hide->kind); return -1; }
    if (long_ && hide->mane <= 0.f && !hide->brush && !hide->beard) { *why = rig_words(m, "a %s has no mane, nor a tail of long hair: its fur is groom(\"fur\")", hide->kind); return -1; }
    float own = (long_ ? mostf(hide->mane, 0.2f) : mostf(0.01f, hide->coat) * 1.9f) * hide->size;
    GroomCoat c = {.hide = hide, .long_ = long_, .times = r->metres.c[0].is ? withinf((float)r->metres.c[0].v / own, 0.05f, 8.f) : 1.f};
    Pose g = rig_stands(m, f);
    for (size_t j = 0; j < f->joints.n; j++) if (!strncmp(AT(f->joints, j).name, "tail_", 5)) PUSH(m, c.tail, ((GroomBone){(uint16_t)j, AT(g, j).t}));
    *out = c;
    return 1;
}
RStyle groom_coat_style(const GroomCoat *c, RStyle s) {
    s.comb = (RComb){.is = COMB_DOWN};
    s.apart = 0.86f;
    s.wave = (V2){{0.f, 5.f}};
    s.cut = 99.f;
    s.fly = 0.05f;
    if (c->long_) {
        s.long_ = 24.f; s.points = 22; s.clump = (V2){{0.40f, 0.62f}}; s.from = 0.12f; s.loose = 0.55f; s.wave = (V2){{0.25f, 11.f}}; s.untidy = 0.8f; s.frizz = 0.10f;
        s.stray = 0.9f; s.layers = 0.45f; s.strands = s.strands ? s.strands : !c->hide->tufted ? 60000 : c->hide->brush ? 9000 : 4000; s.wide = mostf(s.wide, 56.f); s.locks = (RU32Two){{340, 8}};
        return s;
    }
    // As many on a bear as on a wolf, so thicker: they are to cover it.
    s.long_ = 2.6f; s.points = 9; s.clump = (V2){{0.16f, 0.50f}}; s.from = 0.26f; s.spike = 0.40f; s.loose = 0.24f; s.frizz = 0.05f; s.stray = 0.26f; s.layers = 0.50f;
    s.strands = s.strands ? s.strands : 360000;
    s.wide = s.wide * 1.55f * withinf(c->hide->size / 0.8f, 0.6f, 1.8f);
    s.locks = (RU32Two){{7000, 5}};
    return s;
}
/// How much grows at a place, 0 to 1: nothing on the nose, the lips, the rims of the eyes and the soles.
float groom_coat_much(const GroomCoat *c, V3 p) {
    const GroomHide *h = c->hide;
    if (c->long_) { HideLong l; return h->hangs(h->of, p, &l) ? l.much : 0.f; }
    float bare = h->bare(h->of, p);
    // Short hair stands closer, to cover what is under it; and a ruff is no thinner than a flank, or its skin is seen as a second outline.
    float long_ = h->long_(h->of, p) / h->size;
    return (1.f - bare) * groom_coat_close(c, p) * (1.f + 0.9f * h->tuft(h->of, mul(p, 1.f / h->size))) * powf(withinf(0.030f / mostf(long_, 0.006f), 0.85f, 1.6f), 0.7f) / 1.4f;
}
/// The same, wherever a corner of the skin's triangles is bare: those are wider than the rim of an eye, and hair is to go right up to it.
float groom_coat_about(const GroomCoat *c, V3 p) { return c->long_ ? groom_coat_much(c, p) : groom_coat_close(c, p) / 1.4f; }
/// Whether a root may stand there, for a number of its own from 0 to 1.
bool groom_coat_stands(const GroomCoat *c, V3 p, float own) { return c->long_ || own * groom_coat_about(c, p) < groom_coat_much(c, p) * 0.63f; }
float groom_coat_close(const GroomCoat *c, V3 p) { return c->long_ ? 1.f : c->hide->close(c->hide->of, mul(p, 1.f / c->hide->size)); }

/// The lock of a coat a hair is of: where its middle is, how wide it is, how far from that toward its edge the hair stands, and how the whole
/// of it is turned.
typedef struct { V3 at; float wide, edge; V3 turn; } CoatLock;
static CoatLock lock_of(V3 p, float wide_, uint32_t seed) {
    V3 q = mul(p, 1.f / wide_), best = q;
    int32_t base[3];
    for (int k = 0; k < 3; k++) base[k] = to_i32(floorf(q.c[k]));
    float a = FLT_MAX, b = FLT_MAX;
    uint32_t id = 0;
    for (int32_t i = 0; i < 27; i++) {
        int32_t c[3] = {plus(base[0], i % 3 - 1), plus(base[1], i / 3 % 3 - 1), plus(base[2], i / 9 - 1)};
        uint32_t own = (uint32_t)c[0] * 73856093u ^ (uint32_t)c[1] * 19349663u ^ (uint32_t)c[2] * 83492791u;
        V3 at;
        for (uint32_t k = 0; k < 3; k++) at.c[k] = (float)c[k] + luck_of(seed, own, k);
        float d = len(sub(at, q));
        if (d < a) { b = a; a = d; best = at; id = own; }
        else if (d < b) b = d;
    }
    CoatLock l = {.at = mul(best, wide_), .wide = wide_, .edge = withinf(2.f * a / mostf(a + b, 1e-4f), 0.f, 1.f)};
    for (uint32_t k = 0; k < 3; k++) l.turn.c[k] = 2.f * luck_of(seed, id, 7 + k) - 1.f;
    return l;
}
static V3 to_f(D3 v) { return v3((float)v.c[0], (float)v.c[1], (float)v.c[2]); }
/// A hair of the coat: out of the skin, over it and along it, its tip as high as the coat is thick.
static void laid(const GroomCoat *c, const GroomCombing *by, const GroomSeed *seed, uint32_t i, GroomPaper *on) {
    enum { N = 9 };
    const GroomHide *h = c->hide;
    const uint32_t luck = by->r->seed;
    const float size = h->size, cm = coat_cm(c);
    HideHair own = h->hair(h->of, seed->at, seed->up);
    // A coat hangs in locks: large ones where it is long, small on the flank, none on a face. All the hair of one goes its way, toward its
    // middle line and to one point, and it lies over or under the next one.
    float much = ease((own.thick / size - 0.012f) / 0.022f), over = 1.f;
    bool locked = much > 0.f;
    CoatLock lock = {0};
    V3 side = {{0.f, 0.f, 0.f}};
    if (locked) {
        lock = lock_of(seed->at, size * (own.thick > 0.026f * size ? 0.058f : 0.030f), luck);
        over = 1.f + much * (0.22f * lock.turn.c[0] - 0.28f * lock.edge * lock.edge);
        side = mul(lock.turn, 0.16f * much);
    }
    float long_ = own.long_ * c->times * (1.f + 0.18f * chance(luck, i, 7)), high = own.thick * sqrtf(c->times) * over * mostf(0.85f + (0.45f - 0.20f * much) * chance(luck, i, 8), 0.3f);
    // Neighbours part from each other as the coat does where it is long.
    V3 stray = mul(groom_drift(mul(seed->at, 1.f / (4.5f * cm)), luck + 3), 0.12f + 0.40f * ease(own.thick / (0.05f * size)));
    stray = add(mul(stray, 1.f - 0.4f * much), side);
    // A coat as long as a lion's about its neck is too heavy to lie: it stands out from the skin, then falls.
    float heavy = ease((own.thick / size - 0.074f) / 0.034f);
    long_ = long_ * (1.f + 0.45f * heavy);
    const float step = long_ / (float)N;
    V3 p = seed->at;
    PUSH(on->m, on->path, p);
    // What fills an ear leaves its edge and stands across the hollow, whose skin falls away under it.
    if (h->tuft(h->of, mul(seed->at, 1.f / size)) > 0.12f) {
        V3 face = h->ear_ahead;
        if (p.c[0] < 0.f) face.c[0] = -face.c[0];
        V3 to = unit(add(h->way(h->of, mul(p, 1.f / size), seed->up), mul(stray, 1.4f)));
        for (int k = 1; k <= N; k++) {
            float t = (float)k / (float)N;
            p = add(p, mul(unit(add(to, mul(face, 0.85f - 0.95f * t))), step));
            PUSH(on->m, on->path, p);
        }
        return;
    }
    const V3 asked = to_f(by->r->way);
    const bool said = asked.c[0] != 0.f || asked.c[1] != 0.f || asked.c[2] != 0.f;
    for (int k = 1; k <= N; k++) {
        GroomUnder u = groom_land_under(by->land, p, &on->room);
        V3 way = said ? asked : h->way(h->of, mul(p, 1.f / size), u.up);
        const float t = (float)k / (float)N;
        way = add(add(way, stray), v3(0.f, 0.f, -1.25f * heavy * t));
        // Drawn in from the lock's two sides, the more the nearer the tip.
        if (locked) {
            V3 along = unit(way), off = sub(lock.at, p);
            off = sub(off, mul(along, dot(off, along)));
            way = add(way, mul(off, much * 0.8f * sqrtf(t) / lock.wide));
        }
        way = unit(sub(way, mul(u.up, dot(way, u.up))));
        p = add(p, mul(way, step));
        u = groom_land_under(by->land, p, &on->room);
        float to = high * mix(powf(t, 0.75f), 1.30f * powf(t, 0.45f) * (1.f - 0.30f * t), heavy);
        p = add(p, mul(u.up, withinf(to - u.d, -step, step * 1.4f)));
        // What grows by the edge of a sole lies on the floor.
        p.c[2] = mostf(p.c[2], 0.08f * cm);
        PUSH(on->m, on->path, p);
    }
}
/// A hair of a mane or a tail: it leaves the skin and falls, over what is under it.
static void hung(const GroomCoat *c, const GroomCombing *by, const GroomSeed *seed, uint32_t i, GroomPaper *on) {
    enum { N = 44 };
    const GroomHide *h = c->hide;
    const uint32_t luck = by->r->seed;
    HideLong own;
    V3 p = seed->at;
    PUSH(on->m, on->path, p);
    if (!h->hangs(h->of, p, &own)) { PUSH(on->m, on->path, p); return; }
    const float long_ = own.long_ * c->times * (0.72f + 0.42f * luck_of(luck, i, 3)), step = long_ / (float)N;
    const V3 near = groom_drift(mul(seed->at, 1.f / (5.f * coat_cm(c))), luck + 4), wind = mul(to_f(by->r->wind), 0.09f);
    V3 d = unit(add(own.first, mul(near, 0.25f)));
    for (int k = 1; k <= N; k++) {
        float t = (float)k / (float)N;
        V3 to = unit(add(add(h->falls(h->of, p, &own), wind), mul(near, 0.16f)));
        // It bends as far as it is stiff: hardly at its root.
        d = unit(lerp(d, to, 1.f - expf(-step / (own.stiff * (0.8f + 0.5f * luck_of(luck, i, 5))))));
        p = add(p, mul(d, step));
        GroomUnder u = groom_land_under(by->land, p, &on->room);
        float gap = own.gap * (0.15f + 0.85f * luck_of(luck, i, 4)) * ease(t * 5.f);
        if (u.d < gap) {
            p = add(p, mul(u.up, gap - u.d));
            d = unit(sub(d, mul(u.up, leastf(dot(d, u.up), 0.f))));
        }
        PUSH(on->m, on->path, p);
    }
}
void groom_coat_guide(const GroomCoat *c, const GroomCombing *by, const GroomSeed *seed, uint32_t i, GroomPaper *on, GroomGuide *g) {
    on->path.n = 0;
    if (c->long_) hung(c, by, seed, i, on);
    else laid(c, by, seed, i, on);
    groom_even(on->m, &on->sum, on->path.p, on->path.n, g->at, g->n);
    groom_stand(by, g, &on->room);
}
/// What a point of its hair hangs on: long hair of a tail on that, each place on the bones beside it.
Hang groom_coat_hang(const GroomCoat *c, V3 p, V3 root, const Hang *own) {
    HideLong l;
    if (!c->long_ || c->tail.n < 2 || !c->hide->hangs(c->hide->of, root, &l) || !l.tail) return *own;
    float best = FLT_MAX, at = 0.f;
    size_t on = 0;
    for (size_t i = 0; i + 1 < c->tail.n; i++) {
        V3 a = AT(c->tail, i).at, d = sub(AT(c->tail, i + 1).at, a), e = sub(p, a);
        float t = withinf(dot(e, d) / mostf(dot(d, d), 1e-9f), 0.f, 1.f), far = len(sub(e, mul(d, t)));
        if (far < best) { best = far; on = i; at = t; }
    }
    // A bone holds what is on from it, and shares it with the one before round its own joint.
    float k = ease(0.5f - at);
    Share w[2] = {{AT(c->tail, on).bone, on ? 1.f - 0.5f * k : 1.f}, {on ? AT(c->tail, on - 1).bone : 0, 0.5f * k}};
    size_t n = on ? 2 : 1;
    return rig_hang_on((Shares){w, n, n}, 4);
}
