// src/rig/film.rs in C (reel.h).
#include <float.h>
#include <stdio.h>
#include <strings.h>
#include "act/act.h"
#include "reel/reel.h"
#include "rig/motion.h"
#include "view/solid.h"

float material_to_linear(float c), material_to_srgb(float c);   // render/material.h, whose names rig.h has too
#define ZEROES(m, l, n_) do { SIZED(m, l, n_); if ((l).n) memset((l).p, 0, (l).n * sizeof *(l).p); } while (0)
static const uint8_t GROUND[4] = {46, 48, 52, 255};
enum { MOMENTS = 32, NONE = UINT32_MAX };                    // the most pictures one of a lens open for a while is made of

uint32_t star_in_letter(const char **p, const char *end);
bool is_space(uint32_t c);                                   // star/text.c
/// A number with nothing round it.
static bool number(Text t, float *out) {
    const char *p = t.p, *end = t.p + t.n;
    for (bool first = true; p < end; first = false) { if (is_space(star_in_letter(&p, end)) && (first || p == end)) return false; }
    return t.n && rig_number(t.p, t.n, out);
}
static Text trimmed(Text t) {
    const char *from = NULL, *to = t.p;
    for (const char *p = t.p, *end = t.p + t.n; p < end;) { const char *at = p; if (is_space(star_in_letter(&p, end))) continue; if (!from) from = at; to = p; }
    return (Text){from ? from : t.p, from ? (size_t)(to - from) : 0};
}
bool reel_sight(const char *t, ReelSight *out) {
    static const struct { const char *name; ReelSight is; } ALL[6] = {
        {"front", {REEL_FRONT, 0.f, 0.f}}, {"side", {REEL_SIDE, 0.f, 0.f}}, {"top", {REEL_TOP, 0.f, 0.f}}, {"solid", {REEL_SOLID, 35.f, 15.f}}, {"three-quarter", {REEL_SOLID, 35.f, 15.f}}, {"back", {REEL_SOLID, 180.f, 10.f}},
    };
    for (int i = 0; i < 6; i++) if (!strcmp(ALL[i].name, t)) { *out = ALL[i].is; return true; }
    *out = (ReelSight){REEL_SOLID, 0.f, 15.f};
    const char *cut = strchr(t, '/');
    size_t n = cut ? (size_t)(cut - t) : strlen(t);
    if (!cut) return number((Text){t, n}, &out->turn);
    if (!number(trimmed((Text){t, n}), &out->turn) || !number(trimmed((Text){cut + 1, strlen(cut + 1)}), &out->tilt)) return false;
    out->tilt = withinf(out->tilt, -89.f, 89.f);
    return true;
}

static V3 up_(V3 p) { return v3(p.c[0], p.c[2], -p.c[1]); }
static uint8_t byte_(float x) { return x > 0.f ? x >= 255.f ? 255 : (uint8_t)x : 0; }
static uint32_t whole_(float x) { return x > 0.f ? x >= 4294967296.f ? UINT32_MAX : (uint32_t)x : 0; }
static int64_t cell_(float x) { return x != x ? 0 : x >= 9e18f ? INT64_MAX : x <= -9e18f ? INT64_MIN : (int64_t)x; }
/// A colour for a number, the same each time; as strong and as bright as each other.
static V3 palette(uint64_t seed) {
    float h = (float)((seed * 0x9E3779B97F4A7C15u) >> 40) / 16777216.f, s = .45f, v = .85f, i = floorf(h * 6.f), f = h * 6.f - i;
    float p = v * (1.f - s), q = v * (1.f - s * f), t = v * (1.f - s * (1.f - f));
    const V3 is[6] = {v3(v, t, p), v3(q, v, p), v3(p, v, t), v3(p, q, v), v3(t, p, v), v3(v, p, q)};
    return is[(int)i % 6];
}
static uint64_t seed_of(const char *t) { uint64_t h = 0xcbf29ce484222325u; for (; *t; t++) h = (h ^ (uint8_t)*t) * 0x100000001b3u; return h; }
static Rgba shade(V3 c) { return (Rgba){{byte_(c.c[0] * 255.f), byte_(c.c[1] * 255.f), byte_(c.c[2] * 255.f), 255}}; }

static Rgbas mats_of(Mem *m, const Figure *f) {
    Rgbas o = {0};
    for (size_t i = 0; i < (f->mats.n ? f->mats.n : 1); i++) {
        V3 c = palette(seed_of(i < f->mats.n ? f->mats.p[i] : ""));
        const Json *p = i < f->look.materials.n ? json_get(&f->look.materials.p[i], "pbrMetallicRoughness") : NULL, *base = p ? json_get(p, "baseColorFactor") : NULL;
        if (base && base->kind == JSON_LIST && json_get(p, "baseColorTexture")->kind != JSON_OBJECT) for (int k = 0; k < 3; k++) { double x; c.c[k] = json_f64(json_at(base, (uint64_t)k), &x) ? (float)x : 0.8f; }
        // Linear to what a screen shows, and never too dark to see a shape in.
        Rgba q = {{0, 0, 0, 255}};
        for (int k = 0; k < 3; k++) q.c[k] = byte_(powf(withinf(c.c[k], 0.f, 1.f), 1.f / 2.2f) * 215.f + 40.f);
        PUSH(m, o, q);
    }
    return o;
}

typedef struct { uint32_t point, corner; } Of;
LIST(Of, Ofs);
/// The figure's triangles ready to draw: what each drawn corner is of the mesh.
typedef struct { Ofs of; Rgbas color; Tris tris; } Drawn;
static Drawn drawn_new(Mem *m, const Figure *f, ReelPaint paint) {
    const Mesh *a = &f->mesh;
    const Layer *n = mesh_layer(a, "normal");
    const Ids *slot = member_layer(a, "mat");
    if (n && n->data.kind != OF_V3) n = NULL;
    Rgbas mats = mats_of(m, f), points = {0};
    if (paint == REEL_WEIGHTS) for (size_t v = 0; v < f->skin.n; v++) {
        V3 c = v3(0.f, 0.f, 0.f);
        const Hang *h = &f->skin.p[v];
        // (All of them: one of no weight adds nothing.)
        for (int k = 0; k < HANGS; k++) c = add(c, mul(palette((uint64_t)h->c[k].bone * 7 + 3), h->c[k].by));
        PUSH(m, points, shade(c));
    }
    Drawn o = {0};
    Ids head = {0}, next = {0}, slots = {0};
    SIZED(m, head, a->at.n);
    FILL(head, NONE);
    for (size_t t = 0; t < a->corners.n / 3; t++) {
        uint32_t s = slot ? AT(*slot, t) : 0;
        Tri tri;
        for (size_t k = 0; k < 3; k++) {
            uint32_t c = (uint32_t)(t * 3 + k), v = a->corners.p[c], i = AT(head, v);
            for (; i != NONE; i = next.p[i]) if (slots.p[i] == s && (!n || !memcmp(&AT(n->data.v3, c), &AT(n->data.v3, o.of.p[i].corner), sizeof(V3)))) break;
            if (i == NONE) {
                i = (uint32_t)o.of.n;
                PUSH(m, o.of, (Of){v, c});
                PUSH(m, next, head.p[v]);
                PUSH(m, slots, s);
                head.p[v] = i;
                PUSH(m, o.color, paint == REEL_WEIGHTS ? AT(points, v) : paint == REEL_BONES ? (Rgba){{92, 97, 106, 255}} : mats.p[s < mats.n ? s : mats.n - 1]);
            }
            tri.v[k] = i;
        }
        PUSH(m, o.tris, tri);
    }
    return o;
}

/// Points, the ways they face, the bones, and how far the body has gone.
typedef struct { V3s at, faces; Pose g; V3 off; } Moment;
LIST(Moment, Moments);

/// The body once for each moment, the last as it is and the others fainter the older they are; what stands round it once.
static void over(Mem *m, Drawn *d, size_t n, uint32_t own) {
    Rgbas color = {0};
    Tris tris = {0};
    for (size_t i = 0; i < n; i++) {
        // Older ones sink into the ground of the picture, and go blue.
        float k = i + 1 == n ? 1.f : 0.30f + 0.38f * (float)i / (float)(n - 1);
        static const float FAR_[3] = {70.f, 92.f, 132.f};
        for (size_t v = 0; v < own; v++) { Rgba c = AT(d->color, v); for (int j = 0; j < 3; j++) c.c[j] = byte_((float)c.c[j] * k + FAR_[j] * (1.f - k)); c.c[3] = 255; PUSH(m, color, c); }
        uint32_t base = (uint32_t)i * own;
        for (size_t t = 0; t < d->tris.n; t++) { Tri q = d->tris.p[t]; if (q.v[0] >= own || q.v[1] >= own || q.v[2] >= own) continue; for (int j = 0; j < 3; j++) q.v[j] += base; PUSH(m, tris, q); }
    }
    uint32_t shift = (uint32_t)(n - 1) * own;
    for (size_t v = own; v < d->color.n; v++) PUSH(m, color, d->color.p[v]);
    for (size_t t = 0; t < d->tris.n; t++) { Tri q = d->tris.p[t]; if (q.v[0] < own && q.v[1] < own && q.v[2] < own) continue; for (int j = 0; j < 3; j++) q.v[j] += shift; PUSH(m, tris, q); }
    d->color = color;
    d->tris = tris;
}
/// Every moment's corners after each other, and what stands round the body after them all; the rest is the last's.
static Moment laid(Mem *m, const Moments *shots, size_t own) {
    Moment o = shots->p[shots->n - 1];
    V3s at = {0}, faces = {0};
    for (size_t i = 0; i < shots->n; i++) for (size_t v = 0; v < own; v++) { PUSH(m, at, AT(shots->p[i].at, v)); PUSH(m, faces, AT(shots->p[i].faces, v)); }
    for (size_t v = own; v < o.at.n; v++) { PUSH(m, at, o.at.p[v]); PUSH(m, faces, o.faces.p[v]); }
    o.at = at;
    o.faces = faces;
    return o;
}

/// The middle of what a bone and those on it carry, from that bone, and how far round that is, a little to spare.
static V3 room(Mem *m, const Figure *f, size_t j, float *far) {
    Pose rest = rig_stands(m, f);
    Flags held = {0};
    ZEROES(m, held, f->joints.n);
    bool holds = false, any = false;
    // Of a hand that holds something, the hand: a sword would have it far off.
    for (size_t h = 0; h < f->holds.n; h++) {
        const Hold *o = f->holds.p[h];
        if (!o->has_on) continue;
        holds |= o->hand->joint == j;
        if (o->joint != j && rig_under(f, o->joint, j)) for (size_t k = 0; k < held.n; k++) if (rig_under(f, k, o->joint)) held.p[k] = 1;
    }
    V3 lo = AT(rest, j).t, hi = lo;
    for (size_t v = 0; v < f->skin.n && v < f->mesh.at.n; v++) {
        size_t b = f->skin.p[v].c[0].bone;
        if (!rig_under(f, b, j) || AT(held, b)) continue;
        V3 p = f->mesh.at.p[v];
        if (!any) lo = hi = p;
        any = true;
        lo = lower(lo, p);
        hi = upper(hi, p);
    }
    float r = 0.f;
    for (int k = 0; k < 3; k++) r = mostf(r, hi.c[k] - lo.c[k]);
    r *= holds ? 0.75f : 0.56f;
    // One that carries the whole body, or nothing, is looked at from as near as a hand is.
    float size = motion_scale(f, rest);
    Trs here = TRS_HERE, back = trs_from(&here, &rest.p[j]);
    *far = any ? mostf(r, 0.02f * size) : 0.14f * size;
    return trs_point(&back, lerp(lo, hi, 0.5f));
}

/// A corner's place, its way out and its colour; `thing`: what of the scene it is of, or NO_BONE.
typedef struct { V3 at, way; Rgba color; size_t thing; } Corner;
LIST(Corner, Corners);
typedef struct { uint32_t key[6], is; } Had;
LIST(Had, Hads);
/// What stands round the body in a clip, flat and grey: its corners, one for all that look one way there, and its triangles.
static void around(Mem *m, const Stage *stage, Corners *corners, Tris *tris) {
    for (size_t k = 0; k < stage->things.n; k++) {
        const StageThing *t = stage->things.p[k];
        uint8_t c = (uint8_t)(118 + k % 4 * 16);
        Rgba color = !strcmp(t->name, "the water") ? (Rgba){{70, 130, 190, 255}} : (Rgba){{c, (uint8_t)(c + 4), (uint8_t)(c + 10), 255}};
        Hads seen = {0};
        size_t room_ = 16;
        while (room_ < t->mesh.corners.n * 2) room_ *= 2;
        ZEROES(m, seen, room_);
        for (size_t f = 0; f + 2 < t->mesh.corners.n; f += 3) {
            const uint32_t *v = &AT(t->mesh.corners, f);
            const V3 p[3] = {AT(t->mesh.at, v[0]), AT(t->mesh.at, v[1]), AT(t->mesh.at, v[2])};
            Tri tri;
            V3 n = unit(cross(sub(p[1], p[0]), sub(p[2], p[0])));
            for (int j = 0; j < 3; j++) {
                uint32_t key[6];
                uint64_t h = 0;
                memcpy(key, &p[j], 12);
                for (int i = 0; i < 3; i++) key[3 + i] = (uint32_t)(int32_t)roundf(n.c[i] * 50.f);
                for (int i = 0; i < 6; i++) h = (h ^ key[i]) * 0x9E3779B97F4A7C15u;
                size_t at = (size_t)(h >> 20) & (room_ - 1);
                while (seen.p[at].is && memcmp(seen.p[at].key, key, sizeof key)) at = (at + 1) & (room_ - 1);
                if (!seen.p[at].is) {
                    memcpy(seen.p[at].key, key, sizeof key);
                    PUSH(m, *corners, (Corner){p[j], n, color, k});
                    seen.p[at].is = (uint32_t)corners->n;
                }
                tri.v[j] = seen.p[at].is - 1;
            }
            PUSH(m, *tris, tri);
        }
    }
}

static Rgba pale(Rgba c, float k) { for (int i = 0; i < 3; i++) c.c[i] = byte_((float)c.c[i] * k + 58.f * (1.f - k)); c.c[3] = 255; return c; }
static void quad(Mem *m, Corners *corners, Tris *tris, V3 a, V3 b, V3 c, V3 d, Rgba color) {
    V3 w = unit(cross(sub(b, a), sub(d, a))), all[4] = {a, b, c, d};
    for (int side = 0; side < 2; side++) {
        uint32_t k = (uint32_t)corners->n;
        for (int i = 0; i < 4; i++) PUSH(m, *corners, (Corner){all[i], mul(w, side ? -1.f : 1.f), color, NO_BONE});
        PUSH(m, *tris, side ? (Tri){{k + 2, k + 1, k}} : (Tri){{k, k + 1, k + 2}});
        PUSH(m, *tris, side ? (Tri){{k + 3, k + 2, k}} : (Tri){{k, k + 2, k + 3}});
    }
}
/// The way of a hand and of what it holds through a clip: a band between the two, or a thread, solid enough to see from anywhere.
static void band(Mem *m, V3s a, const V3s *b, float wide, Rgba color, Corners *corners, Tris *tris) {
    float n = (float)(a.n > 2 ? a.n - 1 : 1);
    for (size_t i = 1; i < a.n; i++) {
        V3 p = a.p[i - 1], q = a.p[i];
        Rgba c = pale(color, 0.45f + 0.55f * (float)i / n);
        if (b) quad(m, corners, tris, p, q, AT(*b, i), AT(*b, i - 1), pale(color, 0.25f + 0.35f * (float)i / n));
        for (int s = 0; s < (b ? 2 : 1); s++) {
            if (s) { p = b->p[i - 1]; q = b->p[i]; }
            V3 along = unit(sub(q, p));
            // Where it stands still a piece of nothing, so that each frame has as many.
            V3 x = unit(cross(along, fabsf(along.c[2]) < 0.9f ? v3(0.f, 0.f, 1.f) : v3(1.f, 0.f, 0.f))), y = cross(along, x);
            for (int k = 0; k < 2; k++) { V3 w = mul(k ? y : x, wide); quad(m, corners, tris, sub(p, w), sub(q, w), add(q, w), add(p, w), c); }
        }
    }
}

// ---- on the picture
static void line(ViewSheet *s, const uint32_t clip[4], V2 a, V2 b, const uint8_t c[3], float wide) {
    float n = withinf(ceilf(mostf(fabsf(b.c[0] - a.c[0]), fabsf(b.c[1] - a.c[1])) * 2.f), 1.f, 8000.f), r = mostf(wide / 2.f, 0.5f);
    for (uint32_t i = 0, e = whole_(n); i <= e; i++) {
        float t = (float)i / n, x = a.c[0] + (b.c[0] - a.c[0]) * t, y = a.c[1] + (b.c[1] - a.c[1]) * t;
        int64_t left = cell_(roundf(x - r)), right = cell_(roundf(x + r - 1.f)), top = cell_(roundf(y - r)), foot = cell_(roundf(y + r - 1.f));
        if (left < clip[0]) left = clip[0];
        if (top < clip[1]) top = clip[1];
        if (right >= (int64_t)clip[0] + clip[2]) right = (int64_t)clip[0] + clip[2] - 1;
        if (foot >= (int64_t)clip[1] + clip[3]) foot = (int64_t)clip[1] + clip[3] - 1;
        for (int64_t py = top; py <= foot; py++) for (int64_t px = left; px <= right; px++) copy(SPAN(s->rgba, ((size_t)py * s->wide + (size_t)px) * 4, 3), c, 3);
    }
}
/// `0.40` in the corner of a picture, in letters 3 by 5.
static void stamped(ViewSheet *s, uint32_t x, uint32_t y, const char *text) {
    static const uint16_t D[10] = {075557, 026227, 071747, 071717, 055711, 074717, 074757, 071111, 075757, 075717};
    for (const char *p = text; *p; p++, x += 8) {
        uint16_t bits = *p == '.' ? 02 : *p == 's' ? 03217 : *p >= '0' && *p <= '9' ? D[*p - '0'] : D[0];
        for (uint32_t row = 0; row < 10; row++) for (uint32_t col = 0; col < 6; col++) {
            if (!(bits >> ((4 - row / 2) * 3 + (2 - col / 2)) & 1)) continue;
            uint32_t px = x + col, py = y + row;
            if (px < s->wide && py < s->high) copy(SPAN(s->rgba, ((size_t)py * s->wide + px) * 4, 3), ((const uint8_t[3]){235, 236, 240}), 3);
        }
    }
}
static void stamp(ViewSheet *s, uint32_t x, uint32_t y, float time) {
    char text[64];
    if (time != time) snprintf(text, sizeof text, "NaNs"); else snprintf(text, sizeof text, "%.2fs", (double)time);
    stamped(s, x, y, text);
}
static void lay(Bytes *to, uint32_t wide, const uint8_t *from, uint32_t w, uint32_t h, uint32_t x, uint32_t y) {
    for (uint32_t row = 0; row < h; row++) {
        if (!w) return;
        uint8_t *d = SPAN(*to, ((size_t)(y + row) * wide + x) * 4, (size_t)w * 4);
        for (uint32_t col = 0; col < w; col++, d += 4, from += 4) {
            uint32_t a = from[3];
            if (!a) continue;
            for (int k = 0; k < 3; k++) d[k] = (uint8_t)((from[k] * a + d[k] * (255 - a)) / 255);
            d[3] = 255;
        }
    }
}
static Bytes ground(Mem *m, uint32_t wide, uint32_t high) { Bytes o = {0}; SIZED(m, o, (size_t)wide * high * 4); for (size_t i = 0; i < o.n; i++) o.p[i] = GROUND[i % 4]; return o; }

/// A mesh pictured as if it filled the room from `lo` to `hi`: all pictures of a strip are at one scale and in one place.
static SolidMesh solid_of(Mem *m, V3s at, V3s faces, Rgbas color, Tris tris, V3 lo, V3 hi) {
    SolidMesh s = {.at = at, .color = color, .tris = tris, .low = lo, .high = hi};
    SIZED(m, s.facing, faces.n);
    for (size_t i = 0; i < faces.n; i++) s.facing.p[i] = view_pack(faces.p[i]);
    ZEROES(m, s.piece, tris.n);
    PUSH(m, s.open, 1);
    V3 size = sub(hi, lo);
    s.middle = mul(add(lo, hi), 0.5f);
    s.reach = mostf(sqrtf(dot(size, size)) / 2.f, 1e-6f);
    s.round = mostf(hypotf(size.c[0], size.c[2]) / 2.f, s.reach * 1e-3f);
    return s;
}
static SolidSight sight_of(ReelSight v) { static const SolidSight IS[4] = {SOLID_FRONT, SOLID_SIDE, SOLID_TOP, SOLID_DEPTH}; return IS[v.is]; }
/// Where in a flat view alone the thing is, and its sizes: relay-solid's `panes` for one.
typedef struct { float at[4], across, up; } Pane;
static Pane pane_of(const SolidMesh *s, ReelIs is, float wide, float high) {
    float size[3], gap = leastf(wide, high) * 0.1f;
    for (int k = 0; k < 3; k++) size[k] = mostf(s->high.c[k] - s->low.c[k], s->reach * 1e-3f);
    float across = is == REEL_SIDE ? size[2] : size[0], up = is == REEL_TOP ? size[2] : size[1];
    float scale = mostf(leastf((wide - gap * 2.f) / across, (high - gap * 2.f) / up), 0.f);
    float x = (wide - across * scale - gap * 2.f) / 2.f, y = (high - up * scale - gap * 2.f) / 2.f, w = across * scale + gap * 2.f, h = up * scale + gap * 2.f;
    return (Pane){{x + (w - across * scale) / 2.f, y + (h - up * scale) / 2.f, across * scale, up * scale}, across, up};
}

// ---- the strip
typedef struct {
    Mem *m;
    const Figure *f;
    const Clip *c;
    const ReelAsk *ask;
    unsigned threads;
    Pose rest;
    Ofs of;
    Corners round;
    V3 start, middle;
    size_t body;
    uint32_t cell;
} Strip;
static V3 away(const Strip *s, Pose g) {
    if (s->ask->spot) return *s->ask->spot;
    if (s->ask->close) return trs_point(&AT(g, s->ask->near), s->middle);
    V3 p = AT(g, s->body).t;
    return s->ask->follow ? v3(p.c[0] - s->start.c[0], p.c[1] - s->start.c[1], 0.f) : v3(0.f, 0.f, 0.f);
}
static Moment moment(Mem *m, const Strip *s, float t, float off) {
    Mem own;
    mem_open(&own);
    const Clip *c = s->c;
    Pose p = {0};
    if (!c) p = s->rest;                                     // to be read: a clip's pose is written, and in a list of its own
    else { if (off == 0.f) clip_at(&own, c, t, &p); else t = clip_near(&own, c, t, off, &p); }
    Floats amounts = {0};
    if (c && c->morphs.n) { size_t i = place((double)roundf(t * c->fps)); amounts = c->morphs.p[i < c->morphs.n ? i : c->morphs.n - 1]; }
    Mesh mesh = rig_posed_mesh(&own, s->f, p, amounts, s->threads);
    Moment o = {.g = rig_where(m, s->f, p)};
    o.off = away(s, o.g);
    const Layer *n = mesh_layer(&mesh, "normal");
    if (n && n->data.kind != OF_V3) n = NULL;
    // What a hand carries is where it has it then.
    GrabMoveds gone = {0};
    if (c) gone = grab_moved(&own, c, t);
    SIZED(m, o.at, s->of.n + s->round.n);
    SIZED(m, o.faces, o.at.n);
    for (size_t i = 0; i < s->of.n; i++) {
        o.at.p[i] = up_(sub(AT(mesh.at, s->of.p[i].point), o.off));
        o.faces.p[i] = up_(n ? AT(n->data.v3, s->of.p[i].corner) : v3(0.f, 0.f, 1.f));
    }
    for (size_t i = 0; i < s->round.n; i++) {
        Corner r = s->round.p[i];
        for (size_t k = 0; r.thing != NO_BONE && k < gone.n; k++) if (gone.p[k].of == r.thing) { r.at = trs_point(&gone.p[k].at, r.at); r.way = quat_turn(gone.p[k].at.r, r.way); break; }
        o.at.p[s->of.n + i] = up_(sub(r.at, o.off));
        o.faces.p[s->of.n + i] = up_(r.way);
    }
    mem_close(&own);
    return o;
}
typedef struct { uint32_t wide, high; } Size;
LIST(Size, Sizes);
static Size shape(ReelIs is, V3 lo, V3 hi, uint32_t cell) {
    float d[3], w, h;
    for (int k = 0; k < 3; k++) d[k] = mostf(hi.c[k] - lo.c[k], 0.01f);
    switch (is) {
        case REEL_FRONT: w = d[0]; h = d[1]; break;
        case REEL_SIDE: w = d[2]; h = d[1]; break;
        case REEL_TOP: w = d[0]; h = d[2]; break;
        default: w = hypotf(d[0], d[2]); h = d[1] * 1.15f;
    }
    float big = mostf(w, h);
    return (Size){whole_(mostf(w / big, 0.42f) * (float)cell), whole_(mostf(h / big, 0.42f) * (float)cell)};
}
/// Each view as the mean of `n` pictures, one after another in time: in light, not in a screen's numbers, where half white over black is
/// brighter than half its number.
LIST(Bytes, Pics);
static Pics over_time(Mem *m, const Strip *s, size_t n, Sizes sizes, uint32_t wide, float t, Rgbas color, Tris tris, V3 lo, V3 hi) {
    float light[256];
    for (int c = 0; c < 256; c++) light[c] = material_to_linear((float)c / 255.f);
    FloatsList sums = {0};
    Pics o = {0};
    ZEROES(m, sums, sizes.n);
    ZEROES(m, o, sizes.n);
    for (size_t v = 0; v < sizes.n; v++) { SIZED(m, sums.p[v], (size_t)wide * sizes.p[v].high * 4); for (size_t i = 0; i < sums.p[v].n; i++) sums.p[v].p[i] = 0.f; }
    for (size_t k = 0; k < n; k++) {
        Mem own;
        mem_open(&own);
        Moment at = moment(&own, s, t, s->ask->open * (((float)k + 0.5f) / (float)n - 0.5f));
        SolidMesh mesh = solid_of(&own, at.at, at.faces, color, tris, lo, hi);
        SolidShadows dark = {0};
        bool has = false;
        for (size_t v = 0; v < sizes.n; v++) {
            ReelSight is = s->ask->views.p[v];
            float across, up;
            Bytes pic = ground(&own, wide, sizes.p[v].high);
            if (is.is == REEL_SOLID && !has) { view_shadows(&own, &mesh, s->threads, &dark); has = true; }
            Bytes px = view_draw(&own, &mesh, &dark, sight_of(is), is.turn, is.tilt, wide, sizes.p[v].high, s->threads, &across, &up);
            lay(&pic, wide, px.p, wide, sizes.p[v].high, 0, 0);
            Floats *sum = &sums.p[v];
            for (size_t i = 0; i < sum->n; i++) sum->p[i] += light[pic.p[i]];
        }
        mem_close(&own);
    }
    for (size_t v = 0; v < sizes.n; v++) { SIZED(m, o.p[v], sums.p[v].n); for (size_t i = 0; i < o.p[v].n; i++) o.p[v].p[i] = i % 4 == 3 ? 255 : byte_(material_to_srgb(sums.p[v].p[i] / (float)n) * 255.f + 0.5f); }
    return o;
}
typedef struct { const Pane *pane; ReelIs is; V3 lo, hi; uint32_t x, y; } Put;
static V2 put(const Put *p, V3 q) {
    float u = p->is == REEL_SIDE ? p->hi.c[2] - q.c[2] : q.c[0] - p->lo.c[0], w = p->is == REEL_TOP ? q.c[2] - p->lo.c[2] : p->hi.c[1] - q.c[1];
    return (V2){{(float)p->x + p->pane->at[0] + u / mostf(p->pane->across, 1e-9f) * p->pane->at[2], (float)p->y + p->pane->at[1] + w / mostf(p->pane->up, 1e-9f) * p->pane->at[3]}};
}
static bool carries(const char *name) { for (; *name; name++) if (!strncasecmp(name, "pelvis", 6) || !strncasecmp(name, "hips", 4)) return true; return false; }
/// Where a trail is: a joint's place, or that of its part's far end.
static V3 trail_at(const ReelAsk *a, size_t k, Pose g) { return k < a->tips.n && a->tips.p[k].end ? trs_point(&AT(g, a->tips.p[k].bone), a->tips.p[k].at) : AT(g, a->trails.p[k]).t; }

ViewSheet reel_strip(Mem *out_m, const Figure *f, const Clip *c, const ReelAsk *ask, unsigned threads) {
    Mem own, *m = &own;
    mem_open(m);
    Clip shown;
    if (c && !c->frames.n) c = NULL;
    // A clip that stays on its spot goes up its own stairs here, and water and slopes are drawn.
    if (c && roamed_shown(m, f, c, &shown)) c = &shown;
    Strip s = {.m = m, .f = f, .c = c, .ask = ask, .threads = threads, .rest = hold_standing(m, f)};
    Drawn drawn = drawn_new(m, f, ask->paint);
    s.of = drawn.of;
    Tris round = {0};
    Ats swept = {0};
    if (c && c->stage) around(m, c->stage, &s.round, &round);
    // Trails as things in the picture, where a line laid on it would not say how far away they are.
    bool solid = false;
    for (size_t i = 0; i < ask->views.n; i++) solid |= ask->views.p[i].is == REEL_SOLID;
    for (size_t i = 0; i < ask->tips.n; i++) solid |= ask->tips.p[i].is;
    Poses all = {0};
    if (c && ask->trails.n) for (size_t i = 0; i < c->frames.n; i++) PUSH(m, all, rig_where(m, f, c->frames.p[i]));
    if (c && !ask->close && !ask->follow && solid) for (size_t k = 0; k < ask->trails.n; k++) {
        const ReelTip *tip = k < ask->tips.n && ask->tips.p[k].is ? &ask->tips.p[k] : NULL;
        V3s a = {0}, b = {0};
        for (size_t i = 0; i < all.n; i++) { PUSH(m, a, trail_at(ask, k, all.p[i])); if (tip) PUSH(m, b, trs_point(&AT(all.p[i], tip->bone), tip->at)); }
        Corners corners = {0};
        Tris tris = {0};
        band(m, a, tip ? &b : NULL, 0.004f * motion_scale(f, rig_stands(m, f)), shade(palette((uint64_t)k * 5 + 11)), &corners, &tris);
        uint32_t first = (uint32_t)s.round.n;
        for (size_t i = 0; i < corners.n; i++) PUSH(m, s.round, corners.p[i]);
        // Which frame each piece of it is of: a strip shows only what was swept just before.
        size_t each = tris.n / (a.n > 2 ? a.n - 1 : 1);
        for (size_t i = 0; i < tris.n; i++) { PUSH(m, swept, i / (each ? each : 1) + 1); Tri t = tris.p[i]; for (int j = 0; j < 3; j++) t.v[j] += first; PUSH(m, round, t); }
    }
    uint32_t body = (uint32_t)drawn.of.n;
    for (size_t i = 0; i < s.round.n; i++) PUSH(m, drawn.color, s.round.p[i].color);
    for (size_t i = 0; i < round.n; i++) { Tri t = round.p[i]; for (int j = 0; j < 3; j++) t.v[j] += body; PUSH(m, drawn.tris, t); }
    // Where the body is, from the bone that carries it.
    while (s.body < f->joints.n && !carries(f->joints.p[s.body].name)) s.body++;
    if (s.body == f->joints.n) s.body = 0;
    Pose first = {0};
    if (c) clip_at(m, c, 0.f, &first); else first = s.rest;
    if (ask->follow) { Pose g = rig_where(m, f, first); s.start = AT(g, s.body).t; }
    float r = 0.f;
    if (ask->close && !ask->spot) { s.middle = room(m, f, ask->near, &r); if (ask->reach > 0.f) r = ask->reach; }
    if (ask->spot) r = ask->reach;
    Moments shots = {0};
    for (size_t i = 0; i < ask->times.n; i++) PUSH(m, shots, moment(m, &s, ask->times.p[i], 0.f));
    if (ask->onion && shots.n > 1) { over(m, &drawn, shots.n, body); shots.p[0] = laid(m, &shots, body); shots.n = 1; }
    size_t count = shots.n;
    V3Lists trails = {0};
    for (size_t k = 0; k < ask->trails.n; k++) {
        V3s way = {0};
        for (size_t i = 0; i < all.n; i++) PUSH(m, way, up_(sub(trail_at(ask, k, all.p[i]), away(&s, all.p[i]))));
        PUSH(m, trails, way);
    }
    // One room for them all, the floor in it.
    V3 lo = v3(FLT_MAX, FLT_MAX, FLT_MAX), hi = v3(-FLT_MAX, -FLT_MAX, -FLT_MAX);
    #define GROW(q) do { V3 q_ = q; lo = lower(lo, q_); hi = upper(hi, q_); } while (0)
    for (size_t i = 0; i < shots.n; i++) {
        const Moment *a = &shots.p[i];
        for (size_t v = 0; v < a->at.n; v++) GROW(a->at.p[v]);
        if (!a->at.n || ask->paint == REEL_BONES) for (size_t j = 0; j < a->g.n; j++) GROW(up_(sub(a->g.p[j].t, a->off)));
    }
    for (size_t k = 0; k < trails.n; k++) for (size_t i = 0; i < trails.p[k].n; i++) GROW(trails.p[k].p[i]);
    if (ask->close) { lo = v3(-r, -r, -r); hi = v3(r, r, r); }
    float tall = mostf(hi.c[1] - lo.c[1], 0.01f);
    if (!ask->close && lo.c[1] > 0.f && lo.c[1] < tall) lo.c[1] = 0.f;
    if (lo.c[0] > hi.c[0]) { lo = v3(-1.f, -1.f, -1.f); hi = v3(1.f, 1.f, 1.f); }
    // A picture is as wide as what it shows, so a tall body wastes no pixels.
    Sizes sizes = {0};
    uint32_t wide = 0, tallest = 0, stack = 0;
    for (size_t v = 0; v < ask->views.n; v++) {
        Size a = shape(ask->views.p[v].is, lo, hi, ask->cell);
        PUSH(m, sizes, a);
        if (a.wide > wide) wide = a.wide;
        if (a.high + 2 > tallest) tallest = a.high + 2;
        stack += a.high + 2;
    }
    if (!sizes.n) { wide = 64; tallest = 64; }
    // A long strip breaks into rows: nothing past what a model is shown at full size.
    size_t across = 1536 / (wide + 2) ? 1536 / (wide + 2) : 1, most_ = count ? count : 1;
    if (across > most_) across = most_;
    size_t rows = (count + across - 1) / across ? (count + across - 1) / across : 1;
    // One moment alone has its views side by side.
    bool beside = count == 1;
    uint32_t deep = beside ? tallest : stack;
    if (beside) across = ask->views.n;
    ViewSheet o = {.wide = (uint32_t)across * (wide + 2), .high = (uint32_t)rows * deep};
    o.rgba = ground(out_m, o.wide, o.high);
    for (size_t i = 0; i < shots.n; i++) {
        Mem of;
        mem_open(&of);
        Moment a = shots.p[i];
        float now = beside && ask->onion ? ask->times.p[ask->times.n - 1] : ask->times.p[i];
        uint32_t cx = (uint32_t)(i % (across ? across : 1)) * (wide + 2), ry = (uint32_t)(i / (across ? across : 1)) * deep;
        PUSH(out_m, o.panes, (ViewPane){.view = "", .area = {cx, ry, wide, deep}});
        bool empty = !a.at.n;
        size_t bands = drawn.tris.n - swept.n;
        Tris tris = {0};
        for (size_t t = 0; t < drawn.tris.n; t++) {
            Tri q = drawn.tris.p[t];
            bool is = true;
            if (ask->close) {
                // Close up, what is further off would only stand in the way.
                for (int k = 0; k < 3 && is; k++) { bool in = false, up = false; for (int j = 0; j < 3; j++) { float x = AT(a.at, q.v[j]).c[k]; in |= x < r; up |= x > -r; } is = in && up; }
            } else if (c && !ask->onion && t >= bands) { float w = (float)swept.p[t - bands] / c->fps; is = w <= ask->times.p[i] + 0.5f / c->fps && w > ask->times.p[i] - 0.4f; }
            if (is) PUSH(&of, tris, q);
        }
        // With the lens open for a while: as many pictures as anything goes pixels meanwhile, their light evened out.
        Pics blurred = {0};
        if (ask->open > 0.f && !ask->onion && !empty && c) {
            Moment ends[2] = {moment(&of, &s, ask->times.p[i], ask->open * -0.5f), moment(&of, &s, ask->times.p[i], ask->open * 0.5f)};
            float big = 0.01f, far = 0.f;
            for (int k = 0; k < 3; k++) big = mostf(big, hi.c[k] - lo.c[k]);
            float pixel = big / (float)ask->cell;
            for (size_t v = 0; v < a.at.n; v++) far = mostf(far, len(sub(AT(ends[0].at, v), a.at.p[v])) + len(sub(a.at.p[v], AT(ends[1].at, v))));
            size_t n = place((double)leastf(ceilf(far / pixel / 1.2f), (float)MOMENTS));
            if (n > 1) blurred = over_time(&of, &s, n, sizes, wide, ask->times.p[i], drawn.color, tris, lo, hi);
        }
        SolidMesh mesh = {0};
        SolidShadows dark = {0};
        bool has = false;
        if (empty) { mesh.low = lo; mesh.high = hi; mesh.reach = mostf(len(sub(hi, lo)) / 2.f, 1e-6f); } else mesh = solid_of(&of, a.at, a.faces, drawn.color, tris, lo, hi);
        uint32_t y = ry;
        for (size_t v = 0; v < ask->views.n; v++) {
            ReelSight is = ask->views.p[v];
            uint32_t h = sizes.p[v].high, area[4] = {cx, y, wide, h};
            if (blurred.n) lay(&o.rgba, o.wide, blurred.p[v].p, wide, h, cx, y);
            else if (!empty) {
                float x_, y_;
                if (is.is == REEL_SOLID && !has) { view_shadows(&of, &mesh, threads, &dark); has = true; }
                Bytes px = view_draw(&of, &mesh, &dark, sight_of(is), is.turn, is.tilt, wide, h, threads, &x_, &y_);
                lay(&o.rgba, o.wide, px.p, wide, h, cx, y);
            }
            if (is.is != REEL_SOLID) {
                Pane pane = pane_of(&mesh, is.is, (float)wide, (float)h);
                Put on = {&pane, is.is, lo, hi, cx, y};
                if (is.is != REEL_TOP && !ask->close) { float z = put(&on, v3(lo.c[0], 0.f, lo.c[2])).c[1]; line(&o, area, (V2){{(float)cx, z}}, (V2){{(float)(cx + wide), z}}, (const uint8_t[3]){120, 126, 136}, 1.f); }
                for (size_t k = 0; k < trails.n; k++) {
                    Rgba q = shade(palette((uint64_t)k * 5 + 11));
                    for (size_t j = 1; j < trails.p[k].n; j++) line(&o, area, put(&on, trails.p[k].p[j - 1]), put(&on, trails.p[k].p[j]), q.c, 1.f);
                    // A dot a frame: where they stand close it is slow.
                    for (size_t j = 0; j < trails.p[k].n; j++) { const V2 dot = put(&on, trails.p[k].p[j]); line(&o, area, dot, dot, q.c, 3.f); }
                    V2 at = put(&on, up_(sub(trail_at(ask, k, a.g), a.off)));
                    line(&o, area, at, at, (const uint8_t[3]){255, 255, 255}, 5.f);
                }
                if (ask->paint == REEL_BONES || empty) for (size_t j = 0; j < f->joints.n; j++) {
                    bool wanted = !ask->only;
                    for (size_t k = 0; !wanted && k < ask->only->n; k++) wanted = ask->only->p[k] == j;
                    if (!wanted) continue;
                    size_t p = f->joints.p[j].parent;
                    const char *name = f->joints.p[j].name;
                    V2 q = put(&on, up_(sub(AT(a.g, p == NO_BONE ? j : p).t, a.off))), e = put(&on, up_(sub(AT(a.g, j).t, a.off)));
                    // Left warm, right cold, the middle light.
                    static const uint8_t OF[3][3] = {{240, 150, 80}, {90, 170, 245}, {225, 228, 232}};
                    const uint8_t *paint = OF[!rig_twin(&of, name) ? 2 : rig_is_left(name) ? 0 : 1];
                    line(&o, area, q, e, paint, 2.f);
                    line(&o, area, e, e, paint, 4.f);
                }
            }
            if (beside) cx += wide + 2; else y += h + 2;
        }
        if (c && !ask->spot) stamp(&o, beside ? 4 : cx + 4, ry + 4, now);
        mem_close(&of);
    }
    mem_close(m);
    return o;
}

ViewSheet reel_bent(Mem *m, const Figure *f, const Clip *c, const ReelShot *shots, size_t n, uint32_t cell, unsigned threads) {
    const size_t many = 1536 / (2 * (size_t)cell + 10) ? 1536 / (2 * (size_t)cell + 10) : 1, across = n && n < many ? n : n ? many : 1; const uint32_t pair = 2 * cell + 10;
    ViewSheet o = {.wide = (uint32_t)across * pair, .high = (uint32_t)((n + across - 1) / across) * (cell + 8)};
    o.rgba = ground(m, o.wide, o.high);
    for (size_t i = 0; i < n; i++) for (int bent = 0; bent < 2; bent++) {
        Mem own; const ReelShot *s = &shots[i]; const V3 at = bent ? s->now : s->rest; const float level = hypotf(s->from.c[0], s->from.c[1]);
        mem_open(&own);
        // From where the skin looks at whoever sees it; the place itself is in the middle.
        ReelSight way = {REEL_SOLID, level > 1e-3f ? to_degrees(atan2f(s->from.c[0], -s->from.c[1])) : 0.f, withinf(to_degrees(atan2f(s->from.c[2], level)), -50.f, 60.f)}; float t = bent ? (float)s->frame / c->fps : 0.f;
        const ReelAsk ask = {.paint = REEL_MATERIALS, .views = {&way, 1, 1}, .cell = cell, .times = {&t, 1, 1}, .close = true, .spot = &at, .reach = s->reach};
        const ViewSheet one = reel_strip(&own, f, c, &ask, threads); const uint32_t x = (uint32_t)(i % across) * pair + (bent ? cell + 2 : 0), y = (uint32_t)(i / across) * (cell + 8), w = one.wide < cell ? one.wide : cell, h = one.high < cell ? one.high : cell, area[4] = {x, y, cell, cell};
        for (uint32_t r = 0; r < h; r++) copy(SPAN(o.rgba, ((size_t)(y + r) * o.wide + x) * 4, (size_t)w * 4), SPAN(one.rgba, (size_t)r * one.wide * 4, (size_t)w * 4), (size_t)w * 4);
        const float mx = (float)x + 0.5f * (float)w, my = (float)y + 0.5f * (float)h, ring = 0.13f * (float)cell; V2 last = {{mx + ring, my}};
        for (int k = 1; k <= 24; k++) { const float a = 6.2831853f * (float)k / 24.f; const V2 q = {{mx + ring * cosf(a), my + ring * sinf(a)}}; line(&o, area, last, q, (const uint8_t[3]){255, 70, 60}, 1.5f); last = q; }
        if (!bent) { char number[24]; snprintf(number, sizeof number, "%zu", i + 1); stamped(&o, x + 4, y + 4, number); PUSH(m, o.panes, (ViewPane){.view = "", .area = {x, y, pair, cell}}); }
        mem_close(&own);
    }
    return o;
}
