// Hulls, shields, plates, hooks, wings: kit.h.
#include "insect/kit.h"

Quat insect_turned(float x, float y, float z) { return quat_euler((D3){{(double)x, (double)y, (double)z}}); }

// ---- bones and where a part goes
const char *insect_sided(const Bug *b, const char *name) {
    if (!strchr(name, '*')) return name;
    char *o = (char *)rig_words(b->m, "%s", name);
    for (char *c = o; *c; c++) if (*c == '*') *c = b->flip ? 'r' : 'l';
    return o;
}
static const InsectBone *named(const Bug *b, const char *n) { for (size_t i = 0; i < b->out->bones.n; i++) if (!strcmp(b->out->bones.p[i].name, n)) return &b->out->bones.p[i]; return NULL; }
void insect_bone(Bug *b, const char *name, const char *parent, V3 at) {
    const char *n = insect_sided(b, name);
    if (named(b, n)) return;
    PUSH(b->m, b->out->bones, ((InsectBone){n, parent ? insect_sided(b, parent) : NULL, insect_put(b, at)}));
}
void insect_end(Bug *b, const char *bone, V3 at) { Mem *m = b->m; insect_bone(b, rig_words(m, "%.*s_end_*", (int)strlen(bone) - 2, bone), bone, at); }
V3 insect_bone_at(const Bug *b, const char *name) { const InsectBone *o = named(b, insect_sided(b, name)); if (!o) give_up("an insect: no such bone"); V3 p = b->flip ? v3(-X(o->at), Y(o->at), Z(o->at)) : o->at; return mul(sub(p, b->shift), 1.f / b->size); }

typedef struct { V3 at; float along, across; } Dot;
LIST(Dot, Dots);
LIST(uint32_t, Row);
/// A closed skin put with the rest of its stuff on its bone, its outside out whichever way it was drawn.
static void drawn(Bug *b, Dots d, Tris t) {
    Mem *m = b->m; const char *on = insect_sided(b, b->on); InsectPart *p = NULL; double room = 0.;
    for (size_t i = b->out->parts.n; i-- && !p;) if (b->out->parts.p[i].stuff == b->stuff && !strcmp(b->out->parts.p[i].bone, on)) p = &b->out->parts.p[i];
    if (!p) { PUSH(m, b->out->parts, ((InsectPart){.bone = on, .stuff = b->stuff})); p = &LAST(b->out->parts); }
    V3 o = d.n ? d.p[0].at : v3(0.f, 0.f, 0.f);
    for (size_t i = 0; i < t.n; i++) { const uint32_t *v = t.p[i].v; room += (double)dot(sub(AT(d, v[0]).at, o), cross(sub(AT(d, v[1]).at, o), sub(AT(d, v[2]).at, o))); }
    bool turned = (room < 0.) != b->flip; uint32_t first = (uint32_t)p->pts.n;
    for (size_t i = 0; i < d.n; i++) { PUSH(m, p->pts, insect_put(b, d.p[i].at)); PUSH(m, p->along, d.p[i].along); PUSH(m, p->across, d.p[i].across); PUSH(m, p->ring, b->ring); }
    for (size_t i = 0; i < t.n; i++) { const uint32_t *v = t.p[i].v; PUSH(m, p->tris, turned ? ((Tri){{v[0] + first, v[2] + first, v[1] + first}}) : ((Tri){{v[0] + first, v[1] + first, v[2] + first}})); }
}
static void face(Mem *m, const Dots *d, Tris *t, uint32_t x, uint32_t y, uint32_t z) {
    if (x == y || y == z || x == z) return;
    V3 p = AT(*d, x).at; if (len(cross(sub(AT(*d, y).at, p), sub(AT(*d, z).at, p))) > 1e-10f) PUSH(m, *t, ((Tri){{x, y, z}}));
}
static void quad(Mem *m, const Dots *d, Tris *t, uint32_t p, uint32_t q, uint32_t r, uint32_t s) {
    // Cut along the shorter way.
    if (len(sub(AT(*d, p).at, AT(*d, r).at)) <= len(sub(AT(*d, q).at, AT(*d, s).at)) * 1.001f) { face(m, d, t, p, q, r); face(m, d, t, p, r, s); }
    else { face(m, d, t, p, q, s); face(m, d, t, q, r, s); }
}

// ---- through rings
static float curved(float a, float b, float c, float d, float t) { return b + 0.5f * t * (c - a + t * (2.f * a - 5.f * b + 4.f * c - d + t * (3.f * (b - c) + d - a))); }
Ring insect_ring(const Rings *r, float u) {
    size_t n = r->n; float x = withinf(u, 0.f, 1.f) * (float)(n - 1); size_t i = least_of(spot(x), n - 2); float t = x - (float)i;
    const Ring *p = &AT(*r, i), *q = &AT(*r, i + 1), *o = i ? p - 1 : p, *s = i + 2 < n ? q + 1 : q; Ring g;
    for (int k = 0; k < 3; k++) g.at.c[k] = curved(o->at.c[k], p->at.c[k], q->at.c[k], s->at.c[k], t);
    // An end that shrinks to nothing does so as a ball does: by the squares.
#define SIZE_(f) ({ float a_ = o->f, b_ = p->f, c_ = q->f, d_ = s->f; bool end_ = b_ <= 0.f || c_ <= 0.f; float v_ = end_ ? sqrtf(mostf(b_ * b_ + (c_ * c_ - b_ * b_) * t, 0.f)) : mostf(curved(a_, b_, c_, d_, t), leastf(b_, c_) * 0.9f); v_; })
    g.w = SIZE_(w); g.up = SIZE_(up); g.down = SIZE_(down);
#undef SIZE_
    return g;
}
static float powered(float x, float e) { return copysignf(powf(fabsf(x), e), x); }
typedef struct { V3 at, x, z; Ring r; } Cut;
static Cut cut_at(const Rings *r, V3 up, float u) {
    Ring g = insect_ring(r, u); float e = 0.01f; V3 way = unit(sub(insect_ring(r, u + e).at, insect_ring(r, u - e).at)), x = unit(cross(way, up));
    return (Cut){g.at, x, cross(x, way), g};
}
static V3 skin_at(const Cut *c, const Form *f, float u, float a) {
    float e = 2.f / (f->square > 0.f ? f->square : 2.f), s = sinf(a), k = cosf(a), by = f->bump ? 1.f + f->bump(f->of, u, a) : 1.f;
    // Sharp corners are never quite sharp.
    float px = c->r.w * powered(s, e), pz = (k > 0.f ? c->r.up : c->r.down) * powered(k, e);
    return add(c->at, add(mul(c->x, px * by), mul(c->z, pz * by)));
}
static size_t rounds(const Bug *b, size_t n, size_t lo) { return most_of(spot(roundf((float)n * b->fine)), lo); }
static size_t sides_of(const Bug *b, const Form *f) { return most_of(rounds(b, f->sides ? f->sides : 16, 5), 3); }
/// Where the rings lie: closer together at a round end.
static float set(float t, bool low, bool high) {
    float s = t;
    if (low && high) s = t - sinf(t * FTAU) / FTAU * 0.75f; else if (low) s = t * (0.25f + 0.75f * t); else if (high) s = 1.f - (1.f - t) * (0.25f + 0.75f * (1.f - t));
    return s;
}
static uint32_t dot_at(Mem *m, Dots *d, V3 at, float along, float across) { PUSH(m, *d, ((Dot){at, along, across})); return (uint32_t)d->n - 1; }

void insect_hull(Bug *b, Rings r, V3 up, Form f) {
    Mem *m = b->m; size_t n = rounds(b, f.rings ? f.rings : 10, 3), sides = sides_of(b, &f); float u0 = f.from, u1 = f.to > f.from ? f.to : 1.f; Dots d = {0}; Tris t = {0}; Row was = {0};
    bool low = u0 <= 0.f && AT(r, 0).w <= 0.f, high = u1 >= 1.f && LAST(r).w <= 0.f;
    for (size_t j = 0; j <= n; j++) {
        float s = set((float)j / (float)n, low, high), u = u0 + (u1 - u0) * s; Cut c = cut_at(&r, up, u); Row now = {0};
        if ((j == 0 && low) || (j == n && high)) { uint32_t one = dot_at(m, &d, c.at, s, 0.5f); for (size_t i = 0; i < sides; i++) PUSH(m, now, one); }
        else for (size_t i = 0; i < sides; i++) { float a = ((float)i / (float)sides - 0.5f) * FTAU; uint32_t one = dot_at(m, &d, skin_at(&c, &f, u, a), s, fabsf(a) / FPI); PUSH(m, now, one); }
        if (j) for (size_t i = 0; i < sides; i++) { size_t q = (i + 1) % sides; quad(m, &d, &t, was.p[i], was.p[q], now.p[q], now.p[i]); }
        // A flat end is shut by a fan.
        if ((j == 0 && !low) || (j == n && !high)) { uint32_t mid = dot_at(m, &d, c.at, s, 0.5f); for (size_t i = 0; i < sides; i++) { size_t q = (i + 1) % sides; if (j) face(m, &d, &t, mid, now.p[i], now.p[q]); else face(m, &d, &t, mid, now.p[q], now.p[i]); } }
        was = now;
    }
    drawn(b, d, t);
}
void insect_ball(Bug *b, V3 at, V3 r, V3 way, size_t rings, size_t sides) {
    Mem *m = b->m; V3 w = unit(way), up = fabsf(Z(w)) > 0.9f ? v3(0.f, -1.f, 0.f) : v3(0.f, 0.f, 1.f);
    insect_hull(b, RINGS({sub(at, mul(w, Y(r))), 0.f, 0.f, 0.f}, {at, X(r), Z(r), Z(r)}, {add(at, mul(w, Y(r))), 0.f, 0.f, 0.f}), up, (Form){.rings = rings, .sides = sides});
}

/// Two layers of a sheet with its rims joined: `at` says a place of it by how far along and across it is, and which way out.
typedef struct { V3 at, out; } Sheet;
typedef Sheet SheetAt(const void *of, float u, float v);
static void sheet(Bug *b, SheetAt *at, const void *of, size_t n, size_t k, float thick, V2 across, bool round) {
    Mem *m = b->m; Dots d = {0}; Tris t = {0}; size_t wide = k + 1, all = (n + 1) * wide;
    for (int side = 0; side < 2; side++) for (size_t j = 0; j <= n; j++) for (size_t i = 0; i < wide; i++) {
        float u = (float)j / (float)n, v = (float)i / (float)k;
        if (round) u = u * 0.4f + 0.6f * (0.5f - 0.5f * cosf(u * FPI));
        Sheet s = at(of, u, v);
        // The rim is as thin as an edge, the rest as thick as it is said to be.
        bool rim = j == 0 || j == n || i == 0 || i == k; float half = rim ? 0.18f : 0.5f;
        dot_at(m, &d, mad(s.at, s.out, (side ? -half : half) * thick), u, X(across) + (Y(across) - X(across)) * v);
    }
    for (uint32_t j = 0; j < n; j++) for (uint32_t i = 0; i < k; i++) {
        uint32_t w = (uint32_t)wide, p = j * w + i, low = (uint32_t)all; quad(m, &d, &t, p, p + 1, p + w + 1, p + w); quad(m, &d, &t, low + p, low + p + w, low + p + w + 1, low + p + 1);
    }
    for (uint32_t i = 0; i < k; i++) { uint32_t p = i, q = i + 1, low = (uint32_t)all, e = (uint32_t)(n * wide); quad(m, &d, &t, p, low + p, low + q, q); quad(m, &d, &t, e + q, low + e + q, low + e + p, e + p); }
    for (uint32_t j = 0; j < n; j++) { uint32_t w = (uint32_t)wide, p = j * w, q = p + w, low = (uint32_t)all, e = (uint32_t)k; quad(m, &d, &t, q, low + q, low + p, p); quad(m, &d, &t, p + e, low + p + e, low + q + e, q + e); }
    drawn(b, d, t);
}
typedef struct { const Rings *r; V3 up; const Form *f; V2 a; } Over;
static Sheet over(const void *of, float u, float v) {
    const Over *o = of; float a = rad(X(o->a) + (Y(o->a) - X(o->a)) * v), from = o->f->from, to = o->f->to > from ? o->f->to : 1.f, x = from + (to - from) * u; Cut c = cut_at(o->r, o->up, x);
    V3 p = skin_at(&c, o->f, x, a), e = v3(0.f, 0.f, 0.f); float h = 0.02f;
    // Out of the shape itself, by its neighbours, so that a shield stays as thick where it turns.
    Cut c0 = cut_at(o->r, o->up, x - h), c1 = cut_at(o->r, o->up, x + h);
    V3 along = sub(skin_at(&c1, o->f, x + h, a), skin_at(&c0, o->f, x - h, a)), round = sub(skin_at(&c, o->f, x, a + 0.05f), skin_at(&c, o->f, x, a - 0.05f));
    e = unit(cross(round, along)); if (dot(e, sub(p, c.at)) < 0.f) e = neg(e);
    if (len(e) < 0.5f) e = c.z;
    return (Sheet){p, e};
}
void insect_shield(Bug *b, Rings r, V3 up, Form f, V2 a, float thick) {
    Over o = {&r, up, &f, a};
    sheet(b, over, &o, rounds(b, f.rings ? f.rings : 12, 4), rounds(b, f.sides ? f.sides : 10, 3), thick, v2(fabsf(X(a)) / 180.f, fabsf(Y(a)) / 180.f), true);
}

// ---- plates that slide under one another
typedef struct { const Form *own; float from, to, tuck, lip; } Lap;
static float lapped(const void *of, float u, float a) {
    const Lap *l = of; float by = l->own->bump ? l->own->bump(l->own->of, u, a) : 0.f, x = (u - l->from) / (l->to - l->from);
    // In under the one before it, up to its full size, and flared a little at its end.
    float in = l->from <= 0.f ? 0.f : withinf((0.12f - x) / (0.12f + l->tuck), 0.f, 1.f);
    return by + l->lip * (0.35f * x + 0.65f * wob(x, 1.f, 0.10f)) - in * (0.09f + l->lip);
}
void insect_plates(Bug *b, Rings r, V3 up, Form f, const char *name, const char *parent, Floats cuts, float lip) {
    Mem *m = b->m; size_t n = cuts.n - 1; const char *on = parent; float was = b->ring;
    for (size_t i = 0; i < n; i++) {
        const char *own = rig_words(m, name, i + 1); float u0 = cuts.p[i], u1 = AT(cuts, i + 1), tuck = 0.22f; bool last = i + 1 == n;
        insect_bone(b, own, on, insect_ring(&r, u0).at); on = own;
        Lap l = {&f, u0, u1, tuck, last ? 0.f : lip}; Form g = f; g.bump = lapped; g.of = &l; g.from = i ? u0 - (u1 - u0) * tuck : u0; g.to = u1; g.rings = most_of(f.rings / n, 5);
        b->on = own; b->ring = n > 1 ? (float)i / (float)(n - 1) : 0.f; { const InsectStuff s = b->stuff; if (!i && b->downy) b->stuff = INSECT_FUZZ; insect_hull(b, r, up, g); b->stuff = s; }
    }
    b->ring = was;
}

// ---- hooks, thorns, beads, limbs
static Rings along(Mem *m, V3s line, float r, float tip, float wide) {
    Rings o = {0};
    for (size_t i = 0; i < line.n; i++) {
        float t = (float)i / (float)(line.n - 1), x = i + 1 == line.n && tip <= 0.f ? 0.f : r + (tip - r) * powf(t, 1.35f);
        PUSH(m, o, ((Ring){line.p[i], x * wide, x, x}));
    }
    return o;
}
void insect_hook(Bug *b, V3s line, V3 up, float r, float tip, float wide, size_t sides) {
    Mem *m = b->m; insect_hull(b, along(m, line, r, tip, wide), up, (Form){.rings = most_of(line.n * 2, 4), .sides = sides});
}
void insect_spike(Bug *b, V3 at, V3 way, float long_, float r, V3 toward) {
    Mem *m = b->m; V3 w = unit(way), up = fabsf(dot(w, v3(0.f, 0.f, 1.f))) > 0.9f ? v3(0.f, 1.f, 0.f) : v3(0.f, 0.f, 1.f); float was = b->fine; b->fine = 1.f;
    insect_hull(b, RINGS({mad(at, w, -r), r, r, r}, {add(at, add(mul(w, long_ * 0.5f), mul(toward, long_ * 0.08f))), r * 0.6f, r * 0.6f, r * 0.6f}, {add(at, add(mul(w, long_), mul(toward, long_ * 0.35f))), 0.f, 0.f, 0.f}), up, (Form){.rings = was < 1.f ? 2 : 3, .sides = was < 1.2f ? 3 : 4});
    b->fine = was;
}
static V3s evenly(Mem *m, V3s line, size_t n) {
    V3s l = loft_curve(m, line, 6), o = {0}; float all = 0.f, gone = 0.f; size_t k = 1;
    for (size_t i = 1; i < l.n; i++) all += len(sub(l.p[i], l.p[i - 1]));
    PUSH(m, o, l.p[0]);
    for (size_t i = 1; i < n; i++) {
        float want = all * (float)i / (float)n;
        while (k + 1 < l.n && gone + len(sub(l.p[k], l.p[k - 1])) < want) { gone += len(sub(l.p[k], l.p[k - 1])); k++; }
        float d = len(sub(l.p[k], l.p[k - 1])); PUSH(m, o, lerp(l.p[k - 1], l.p[k], d > 0.f ? withinf((want - gone) / d, 0.f, 1.f) : 0.f));
    }
    PUSH(m, o, LAST(l));
    return o;
}
void insect_beads(Bug *b, V3s line, V3 up, float r, float tip, size_t n, size_t sides) {
    Mem *m = b->m; V3s at = evenly(m, line, n); float was = b->fine, ring = b->ring; Rings o = {0};
    if (b->fine < 0.5f) { insect_hook(b, at, up, r, tip, 1.f, sides); return; }
    // One skin that swells and narrows, so that it costs four rings a bead.
    for (size_t i = 0; i < n; i++) {
        V3 p = at.p[i], q = at.p[i + 1]; float s = (float)i / (float)n, g = r + (tip - r) * s;
        if (!i) PUSH(m, o, ((Ring){mad(p, unit(sub(q, p)), -g * 0.3f), 0.f, 0.f, 0.f}));
        PUSH(m, o, ((Ring){lerp(p, q, 0.10f), g * 0.62f, g * 0.62f, g * 0.62f})); PUSH(m, o, ((Ring){lerp(p, q, 0.45f), g * 0.90f, g * 0.90f, g * 0.90f})); PUSH(m, o, ((Ring){lerp(p, q, 0.85f), g * 1.08f, g * 1.08f, g * 1.08f}));
    }
    PUSH(m, o, ((Ring){LAST(at), 0.f, 0.f, 0.f}));
    b->fine = 1.f; insect_hull(b, o, up, (Form){.rings = o.n - 1, .sides = most_of(spot(roundf((float)sides * leastf(was, 1.4f))), 4)}); b->fine = was; b->ring = ring;
}
void insect_limb(Bug *b, V3 p, V3 q, V3 up, const Girth *g, size_t n, size_t sides, float bow) {
    Mem *m = b->m; Rings o = {0}; float far = len(sub(q, p));
    PUSH(m, o, ((Ring){mad(p, unit(sub(q, p)), -g[0].h * 0.7f), 0.f, 0.f, 0.f}));
    for (size_t i = 0; i < n; i++) PUSH(m, o, ((Ring){mad(lerp(p, q, g[i].t), up, bow * far * 4.f * g[i].t * (1.f - g[i].t)), g[i].w, g[i].h, g[i].h}));
    PUSH(m, o, ((Ring){mad(q, unit(sub(q, p)), g[n - 1].h * 0.7f), 0.f, 0.f, 0.f}));
    insect_hull(b, o, up, (Form){.rings = most_of(n * 2 + 1, 6), .sides = sides});
}

// ---- wings
typedef struct { const Chord *c; size_t n; float hump, veins; V3 at; Quat rest; } Blade;
static Chord chord_at(const Blade *w, float u) {
    float x = withinf(u, 0.f, 1.f) * (float)(w->n - 1); size_t i = least_of(spot(x), w->n - 2); float t = x - (float)i;
    const Chord *p = w->c + i, *q = p + 1, *o = i ? p - 1 : p, *s = i + 2 < w->n ? q + 1 : q;
    return (Chord){curved(o->x, p->x, q->x, s->x, t), curved(o->lead, p->lead, q->lead, s->lead, t), curved(o->trail, p->trail, q->trail, s->trail, t)};
}
static V3 blade_at(const Blade *w, float u, float v) {
    Chord c = chord_at(w, u); float wide = c.trail - c.lead;
    // Arched from front to back, and folded a little along its veins as a fan is.
    float z = wide * w->hump * (4.f * v * (1.f - v)) * (0.4f + 0.6f * u) + wide * 0.012f * cosf(v * w->veins * FTAU * 0.5f);
    return add(w->at, quat_turn(w->rest, v3(c.x, c.lead + wide * v, z)));
}
static Sheet blade(const void *of, float u, float v) {
    const Blade *w = of; float h = 0.02f; V3 a = sub(blade_at(w, u + h, v), blade_at(w, u - h, v)), c = sub(blade_at(w, u, v + h), blade_at(w, u, v - h)), up = quat_turn(w->rest, v3(0.f, 0.f, 1.f)), out = unit(cross(a, c));
    if (dot(out, up) < 0.f) out = neg(out);
    return (Sheet){blade_at(w, u, v), len(out) > 0.5f ? out : up};
}
void insect_winged(Bug *b, const char *bone, V3 at, V3 span, Quat open, float beat, float late, bool casing) {
    // The mirror of a turn: about the mirrored axis, the other way round.
    if (b->flip) { open.c[1] = -open.c[1]; open.c[2] = -open.c[2]; }
    PUSH(b->m, b->out->wings, ((InsectWing){insect_sided(b, bone), b->flip, casing, insect_put(b, at), b->flip ? v3(-X(span), Y(span), Z(span)) : span, open, beat, late}));
}
void insect_wing(Bug *b, const Chord *c, size_t n, WingLay how, size_t along_, size_t across) {
    Blade w = {c, n, how.hump, how.veins, how.at, how.rest};
    insect_bone(b, how.bone, how.parent, how.at); insect_end(b, how.bone, add(how.at, quat_turn(how.rest, v3(c[n - 1].x * 0.92f, (c[n - 1].lead + c[n - 1].trail) / 2.f, 0.f)))); b->on = how.bone;
    // Never so thin that its two sides are one to whoever looks at them in metres.
    sheet(b, blade, &w, rounds(b, along_, 5), rounds(b, across, 2), mostf(how.thick, 5e-5f / s_of(b->r->long_)), v2(0.f, 1.f), false);
    // From how it lies to how it is held: what undoes the one, then the other.
    insect_winged(b, how.bone, how.at, quat_turn(how.open, v3(1.f, 0.f, 0.f)), quat_norm(quat_mul(how.open, quat_inv(how.rest))), how.beat, how.late, how.casing);
}
