#include "mech/kit.h"

// ---- outlines
V2s chassis_inset(Mem *m, V2s o, float d) {
    size_t n = o.n;
    return LINE2(n, i, ({
        V2 a = o.p[(i + n - 1) % n], b = o.p[i], c = o.p[(i + 1) % n], u = v2(X(b) - X(a), Y(b) - Y(a)), v = v2(X(c) - X(b), Y(c) - Y(b));
        float lu = mostf(hypotf(X(u), Y(u)), 1e-9f), lv = mostf(hypotf(X(v), Y(v)), 1e-9f);
        u = v2(X(u) / lu, Y(u) / lu); v = v2(X(v) / lv, Y(v) / lv);
        // The two sides' ways in, and as far along their middle as keeps both `d` off.
        V2 mid = v2(-Y(u) + -Y(v), X(u) + X(v)); float by = d * 2.f / mostf(X(mid) * X(mid) + Y(mid) * Y(mid), 0.35f);
        v2(X(b) + X(mid) * by, Y(b) + Y(mid) * by); }));
}
V2s chassis_corners(Mem *m, float w, float h, F4 c) {
    float x = w / 2.f, y = h / 2.f; V2s o = {0};
    const V2 at[4] = {v2(x, -y), v2(x, y), v2(-x, y), v2(-x, -y)}; static const float WAY[4][4] = {{-1.f, 0.f, 0.f, 1.f}, {0.f, -1.f, -1.f, 0.f}, {1.f, 0.f, 0.f, -1.f}, {0.f, 1.f, 1.f, 0.f}};
    for (int i = 0; i < 4; i++) {
        const float *q = WAY[i], by = c.c[i];
        if (by < 1e-5f) PUSH(m, o, at[i]);
        else { PUSH(m, o, v2(X(at[i]) + q[0] * by, Y(at[i]) + q[1] * by)); PUSH(m, o, v2(X(at[i]) + q[2] * by, Y(at[i]) + q[3] * by)); }
    }
    return o;
}
V2s chassis_cut(Mem *m, float w, float h, float c) { return chassis_corners(m, w, h, (F4){{c, c, c, c}}); }
V2s chassis_sect(Mem *m, float w, float f, float b, float c, size_t n) {
    c = leastf(leastf(c, w * 0.95f), (f + b) * 0.48f); V2s o = {0};
    const V2 at[4] = {v2(w - c, f - c), v2(-(w - c), f - c), v2(-(w - c), -(b - c)), v2(w - c, -(b - c))};
    for (size_t k = 0; k < 4; k++) for (size_t i = 0; i <= n; i++) { float a = ((float)k + (float)i / (float)n) * FTAU / 4.f; PUSH(m, o, v2(X(at[k]) + cosf(a) * c, Y(at[k]) + sinf(a) * c)); }
    return o;
}
V2s chassis_ring(Mem *m, float r, size_t n) { return LINE2(n, i, ({ float a = (float)i / (float)n * FTAU; v2(cosf(a) * r, sinf(a) * r); })); }
static V2 centre(V2s o) { float n = (float)o.n; V2 s = {{0.f, 0.f}}; for (size_t i = 0; i < o.n; i++) s = v2(X(s) + X(o.p[i]) / n, Y(s) + Y(o.p[i]) / n); return s; }
/// Where a line out from `c` at so many degrees leaves an outline.
static V2 leaves(V2s o, V2 c, float degrees) {
    float s = sinf(rad(degrees)), k = cosf(rad(degrees)); V2 best = v2(X(c) + k * 1e-3f, Y(c) + s * 1e-3f);
    for (size_t i = 0; i < o.n; i++) {
        V2 p = o.p[i], q = o.p[(i + 1) % o.n], u = v2(X(p) - X(c), Y(p) - Y(c)), v = v2(X(q) - X(c), Y(q) - Y(c));
        float x = Y(u) * k - X(u) * s, y = Y(v) * k - X(v) * s;
        if ((x <= 0.f && y > 0.f) || (x > 0.f && y <= 0.f)) {
            float f = x / (x - y); V2 w = v2(X(u) + (X(v) - X(u)) * f, Y(u) + (Y(v) - Y(u)) * f);
            if (X(w) * k + Y(w) * s > 0.f) best = v2(X(c) + X(w), Y(c) + Y(w));
        }
    }
    return best;
}
V2s chassis_put_in(Mem *m, V2s l, size_t at, V2 p) { PUSH(m, l, p); for (size_t i = l.n - 1; i > at; i--) l.p[i] = l.p[i - 1]; l.p[at] = p; return l; }
V2s chassis_apart(V2s l) { size_t n = 0; for (size_t i = 0; i < l.n; i++) if (!n || X(l.p[i]) != X(l.p[n - 1]) || Y(l.p[i]) != Y(l.p[n - 1])) l.p[n++] = l.p[i]; l.n = n; return l; }
Fr fr_turn(Fr f, int axis, float degrees) {
    float s = sinf(rad(degrees)), c = cosf(rad(degrees)); V3 *all[3] = {&f.x, &f.y, &f.z}, *a = all[(axis + 1) % 3], *b = all[(axis + 2) % 3];
    V3 x = add(mul(*a, c), mul(*b, s)), y = sub(mul(*b, c), mul(*a, s)); *a = x; *b = y;
    return f;
}
Fr chassis_quad(Mem *m, const V3 p[4], V3 up, float gap, V2s *outline) {
    V3 c = {{0.f, 0.f, 0.f}}; for (int i = 0; i < 4; i++) c = add(c, p[i]);
    c = mul(c, 0.25f);
    Fr f = fr_face(c, cross(sub(p[2], p[0]), sub(p[3], p[1])), up);
    *outline = chassis_inset(m, LINE2(4, i, ({ V3 d = sub(p[i], c); v2(dot(d, f.x), dot(d, f.y)); })), gap);
    return f;
}

// ---- lines
static V3s bowed(Mem *m, V3 a, V3 da, V3 b, V3 db, float h, size_t n) {
    V3 p = add(a, mul(da, h)), q = add(b, mul(db, h));
    return LINE(n + 1, i, ({ float t = (float)i / (float)n, s = 1.f - t; add(add(mul(a, s * s * s), mul(p, 3.f * s * s * t)), add(mul(q, 3.f * s * t * t), mul(b, t * t * t))); }));
}
V3s chassis_bow(Mem *m, V3 a, V3 da, V3 b, V3 db, float long_, size_t n) {
    float lo = long_ * 0.05f, hi = long_ * 1.3f;
    for (int r = 0; r < 18; r++) {
        float h = (lo + hi) / 2.f, far = -0.f; V3s l = bowed(m, a, da, b, db, h, 16);
        for (size_t i = 1; i < l.n; i++) far += len(sub(l.p[i], l.p[i - 1]));
        if (far < long_) lo = h; else hi = h;
    }
    return loft_even(m, bowed(m, a, da, b, db, (lo + hi) / 2.f, 32), n);
}

// ---- sections
V2s chassis_across(Mem *m, Secs sec, float z) {
    size_t i = few(PARTED(sec.n, q, sec.p[q].z <= z), 1, sec.n - 1); const Sec *a = &AT(sec, i - 1), *b = &AT(sec, i);
    float t = (z - a->z) / (b->z - a->z);
    return LINE2(least_of(a->o.n, b->o.n), q, ({ V2 p = a->o.p[q], r = b->o.p[q]; v2(X(p) + (X(r) - X(p)) * t, Y(p) + (Y(r) - Y(p)) * t); }));
}
void chassis_sorted(Secs s) { for (size_t i = 1; i < s.n; i++) { Sec x = s.p[i]; size_t j = i; for (; j && rank(s.p[j - 1].z) > rank(x.z); j--) s.p[j] = s.p[j - 1]; s.p[j] = x; } }
Secs chassis_rounder(Kit *k, Secs sec) {
    Mem *m = k->m; size_t by = k->fine >= 0.8f ? 3 : k->fine >= 0.6f ? 2 : 0, n = sec.n; Secs all = {0};
    if (!by) return AGAIN(sec);
    // How each point goes with z at a section: by those on either side of it.
#define SLOPE(j, q, x) ({ size_t j_ = (j); const Sec *under_ = &AT(sec, j_ ? j_ - 1 : 0), *over_ = &AT(sec, least_of(j_ + 1, n - 1)); (AT(over_->o, q).c[x] - AT(under_->o, q).c[x]) / (over_->z - under_->z); })
    for (size_t i = 0; i + 1 < n; i++) for (size_t s = 0; s < by; s++) {
        const Sec *a = &sec.p[i], *b = &sec.p[i + 1];
        float t = (float)s / (float)by, h = t * t * (3.f - 2.f * t), d = b->z - a->z; Sec o = {a->z + d * t, {0}};
        for (size_t q = 0; q < a->o.n; q++) { V2 p; for (int x = 0; x < 2; x++) p.c[x] = a->o.p[q].c[x] * (1.f - h) + AT(b->o, q).c[x] * h + d * (SLOPE(i, q, x) * t * (1.f - t) * (1.f - t) - SLOPE(i + 1, q, x) * t * t * (1.f - t)); PUSH(m, o.o, p); }
        PUSH(m, all, o);
    }
#undef SLOPE
    PUSH(m, all, sec.p[n - 1]);
    return all;
}

// ---- bones and where one is
Kit chassis_new(Mem *m, const ForgeNeeds *needs, float fine, float scale) { return (Kit){.m = m, .needs = needs, .on = {"root", 0}, .stuff = MECH_FRAME, .fine = fine, .scale = scale, .tall = 1.f, .rod = 0.685f}; }
static V3 mirrored(const Kit *k, V3 p) { return k->flip ? v3(-X(p), Y(p), Z(p)) : p; }
/// A name of the left or the right: `*` is the side.
static const char *sided(const Kit *k, const char *name) {
    if (!strchr(name, '*')) return name;
    char *o = (char *)rig_words(k->m, "%s", name);
    for (char *c = o; *c; c++) if (*c == '*') *c = k->flip ? 'r' : 'l';
    return o;
}
static void put(Kit *k, const char *name, const char *parent, V3 at, bool own) { PUSH(k->m, k->bones, ((MechBone){sided(k, name), *parent ? sided(k, parent) : NULL, mirrored(k, at), own, {{0.f, 0.f, 0.f}}})); }
void chassis_bone(Kit *k, const char *name, const char *parent, V3 at) { put(k, name, parent, at, false); }
static MechBone *bone_named(const Kit *k, const char *n) { for (size_t i = 0; i < k->bones.n; i++) if (!strcmp(k->bones.p[i].name, n)) return &k->bones.p[i]; return NULL; }
V3 chassis_of(const Kit *k, const char *name) { const MechBone *b = bone_named(k, sided(k, name)); if (!b) give_up("a robot: no such bone"); return mirrored(k, b->at); }
void chassis_on(Kit *k, const char *bone) { k->on = (KitOn){sided(k, bone), 0}; }
/// What shines hangs on a bone of its own beside what it is on, one for each way it goes: a clip that puts the machine out draws it in.
static KitOn lit(Kit *k) {
    static const char *const MORE[] = {"", "b_", "c_", "d_", "e_", "f_", "g_", "h_"};
    if (!k->on.bone) return k->on;
    V3 sink = mirrored(k, k->sink);
    for (size_t i = 0; i < COUNT(MORE); i++) {
        const char *name = rig_words(k->m, "light_%s%s", MORE[i], k->on.bone); const MechBone *b = bone_named(k, name);
        if (b && len(sub(b->sink, sink)) > 1e-5f) continue;
        if (!b) { const MechBone *host = bone_named(k, k->on.bone); if (!host) give_up("a robot: a light on no bone"); V3 at = host->at; PUSH(k->m, k->bones, ((MechBone){name, k->on.bone, at, true, sink})); }
        return (KitOn){name, 0};
    }
    give_up("a robot: too many lights on one bone");
}
void chassis_sooty(Kit *k, V3 at, float r) { PUSH(k->m, k->soot, ((MechSoot){mul(mirrored(k, at), k->scale), r * k->scale})); }
size_t chassis_seg(const Kit *k, float r) {
    // Its flats stand off the round by less than one sees: more sides the larger a part of the whole it is.
    float round = FPI / acosf(1.f - leastf(k->tall * 0.00042f / mostf(r, 1e-6f), 0.5f));
    // What is large in it stays round when the small work is thinned.
    float n = mostf(round, 9.f) * (k->fine >= 0.6f && r > k->tall * 0.028f ? mostf(k->fine, 0.95f) : k->fine);
    return few(spot(roundf(n / 2.f)) * 2, k->fine < 0.4f ? 6 : 8, 72);
}
size_t chassis_faces(const Kit *k) { size_t n = 0; for (size_t i = 0; i < k->parts.n; i++) n += k->parts.p[i].skin.tris.n; return n; }
bool chassis_hosed(const char *name, uint32_t *n, uint32_t *i) {
    if (strncmp(name, "hose_", 5)) return false;
    uint32_t *to[2] = {n, i}; const char *c = name + 5;
    for (int part = 0; part < 2; part++) {
        uint64_t x = 0; const char *from = c;
        if (*c == '+') from = ++c;
        for (; *c >= '0' && *c <= '9'; c++) { x = x * 10 + (uint64_t)(*c - '0'); if (x > UINT32_MAX) return false; }
        if (c == from || *c != (part ? 0 : '_')) return false;
        *to[part] = (uint32_t)x; c += !part;
    }
    return true;
}

// ---- faces
static bool same_on(KitOn a, KitOn b) { return a.bone && b.bone ? !strcmp(a.bone, b.bone) : !a.bone && !b.bone && a.free == b.free; }
static KitSkin *skin_of(const Kit *k, KitOn on, Stuff s) { for (size_t i = k->parts.n; i--;) if (k->parts.p[i].stuff == s && same_on(k->parts.p[i].on, on)) return &k->parts.p[i].skin; return NULL; }
static void drawn(Kit *k, V3s pts, Tris tris) {
    Mem *m = k->m; KitOn on = k->stuff == MECH_GLOW ? lit(k) : k->on; KitSkin *s = skin_of(k, on, k->stuff);
    if (!s) { PUSH(m, k->parts, ((KitPart){.on = on, .stuff = k->stuff})); s = &LAST(k->parts).skin; }
    uint32_t first = (uint32_t)s->pts.n;
    for (size_t i = 0; i < pts.n; i++) { PUSH(m, s->pts, mirrored(k, mul(pts.p[i], k->scale))); PUSH(m, s->used, k->rub); }
    for (size_t i = 0; i < tris.n; i++) { const uint32_t *t = tris.p[i].v; PUSH(m, s->tris, k->flip ? ((Tri){{t[0] + first, t[2] + first, t[1] + first}}) : ((Tri){{t[0] + first, t[1] + first, t[2] + first}})); }
}
static V3 square_to(V3 way) { return fabsf(Z(unit(way))) < 0.9f ? v3(0.f, 0.f, 1.f) : v3(0.f, 1.f, 0.f); }
/// A skin from ring to ring; each turns to the left seen from where they go. Its ends are shut if `low` and `high` say so.
void chassis_rings(Kit *k, Rows rings, bool low, bool high) {
    Mem *m = k->m; size_t n = AT(rings, 0).n; V3s pts = {0}; Tris t = {0};
    for (size_t i = 0; i < rings.n; i++) APPEND(pts, rings.p[i]);
#define FAR_(x, y) len(sub(pts.p[x], pts.p[y]))
    for (size_t j = 1; j < rings.n; j++) for (size_t i = 0; i < n; i++) {
        size_t q = (i + 1) % n; uint32_t a = (uint32_t)((j - 1) * n + i), b = (uint32_t)((j - 1) * n + q), c = (uint32_t)(j * n + i), d = (uint32_t)(j * n + q);
        bool way = FAR_(a, d) <= FAR_(b, c) * 1.001f; const Tri two[2] = {way ? (Tri){{a, b, d}} : (Tri){{a, b, c}}, way ? (Tri){{a, d, c}} : (Tri){{b, d, c}}};
        for (int f = 0; f < 2; f++) { const uint32_t *v = two[f].v; if (len(cross(sub(pts.p[v[1]], pts.p[v[0]]), sub(pts.p[v[2]], pts.p[v[0]]))) > 1e-12f) PUSH(m, t, two[f]); }
    }
#undef FAR_
    for (int end = 0; end < 2; end++) {
        if (!(end ? high : low)) continue;
        uint32_t first = end ? (uint32_t)((rings.n - 1) * n) : 0; const V3 *r = SPAN(pts, first, n); V3 up = {{0.f, 0.f, 0.f}}; D2s flat = {0};
        for (size_t i = 0; i < n; i++) up = add(up, cross(r[i], r[(i + 1) % n]));
        if (len(up) < 1e-12f) continue;
        Fr fr = fr_face(r[0], up, square_to(up));
        for (size_t i = 0; i < n; i++) { V3 d = sub(r[i], r[0]); PUSH(m, flat, ((D2){{(double)dot(d, fr.x), (double)dot(d, fr.y)}})); }
        Tris in = mesh_polygon(m, flat, (Ids){0});
        for (size_t i = 0; i < in.n; i++) {
            const uint32_t *v = in.p[i].v; const double *a = AT(flat, v[0]).c, *b = AT(flat, v[1]).c, *c = AT(flat, v[2]).c;
            bool left = (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]) > 0.;
            PUSH(m, t, left == (end == 1) ? ((Tri){{v[0] + first, v[1] + first, v[2] + first}}) : ((Tri){{v[0] + first, v[2] + first, v[1] + first}}));
        }
    }
    drawn(k, pts, t);
}
#define FLAT_AT(fr, o, h) EACH_OF(V3s, p_, o, fr_p(fr, v3(X(p_), Y(p_), h)))
/// An outline raised along z by steps of (how far in, how high), shut at both ends.
void chassis_steps(Kit *k, Fr fr, V2s outline, V2s steps) { Mem *m = k->m; chassis_rings(k, ROWS(steps.n, i, FLAT_AT(fr, chassis_inset(m, outline, X(steps.p[i])), Y(steps.p[i]))), true, true); }
/// A plate `t` thick with its upper edge ground off by `b`.
void chassis_plate(Kit *k, Fr fr, V2s outline, float t, float b) {
    float u = b * 0.35f;
    chassis_steps(k, fr, outline, k->fine < 0.4f ? THE(V2s, {{0.f, 0.f}}, {{0.f, t - b}}, {{b, t}}) : THE(V2s, {{u, 0.f}}, {{0.f, u}}, {{0.f, t - b}}, {{b * 0.3f, t - b * 0.3f}}, {{b, t}}));
}
/// A plate with a line cut into it `rim` in from its edge, and what is inside that a little lower or higher.
void chassis_panel(Kit *k, Fr fr, V2s outline, float t, float b, float rim, float lift) {
    float u = b * 0.35f, g = leastf(b * 0.9f, rim * 0.4f), d = leastf(g * 1.1f, t * 0.6f);
    if (k->fine < 0.45f) { chassis_plate(k, fr, outline, t, b); return; }
    chassis_steps(k, fr, outline, THE(V2s, {{u, 0.f}}, {{0.f, u}}, {{0.f, t - b}}, {{b * 0.3f, t - b * 0.3f}}, {{b, t}}, {{rim, t}}, {{rim + g * 0.2f, t - d}}, {{rim + g * 0.8f, t - d}}, {{rim + g, t + lift - g * 0.2f}}, {{rim + g * 1.25f, t + lift}}));
}
/// A block about its middle, its edges ground off.
void chassis_block(Kit *k, Fr fr, V3 size, float b) {
    b = leastf(b, leastf(leastf(leastf(3.40282347e+38f, X(size)), Y(size)), Z(size)) * 0.45f);
    chassis_steps(k, fr_go(fr, v3(0.f, 0.f, -Z(size) / 2.f)), chassis_cut(k->m, X(size), Y(size), b), THE(V2s, {{b, 0.f}}, {{0.f, b}}, {{0.f, Z(size) - b}}, {{b, Z(size)}}));
}
/// Turned about z: (how far out, how high), from the low end up.
void chassis_turned(Kit *k, Fr fr, V2s prof) { float r = 0.f; for (size_t i = 0; i < prof.n; i++) r = mostf(r, X(prof.p[i])); chassis_turned_by(k, fr, prof, chassis_seg(k, r)); }
static void halved(Mem *m, const V2 *l, size_t a, size_t b, size_t first, float off, Whichs *out) {
    V2 d = v2(X(l[b]) - X(l[a]), Y(l[b]) - Y(l[a])), e = l[a]; float k = mostf(hypotf(X(d), Y(d)), 1e-9f), far = 0.f; size_t at = 0;
    for (size_t i = a + 1; i < b; i++) { float x = fabsf((X(l[i]) - X(e)) * Y(d) - (Y(l[i]) - Y(e)) * X(d)) / k; if (!at || rank(x) >= rank(far)) { at = i; far = x; } }
    if (!at || !(far > off)) return;
    halved(m, l, a, at, first, off, out); PUSH(m, *out, at + first); halved(m, l, at, b, first, off, out);
}
/// Which points of a line, or of an outline, a coarse robot keeps: those that are off it by more than a share of its size.
static Whichs fewer(const Kit *k, V2s line, bool round) {
    Mem *m = k->m; size_t n = line.n; Whichs out = {0}; float size = 0.f;
    if (k->fine >= 0.6f || n < 4) return MANY_OF(Whichs, n, i, i);
    for (int q = 0; q < 2; q++) { float a = 3.40282347e+38f, b = -3.40282347e+38f; for (size_t i = 0; i < n; i++) { a = leastf(a, line.p[i].c[q]); b = mostf(b, line.p[i].c[q]); } size = mostf(size, b - a); }
    float off = size * (k->fine >= 0.5f ? 0.02f : k->fine >= 0.4f ? 0.035f : k->fine >= 0.3f ? 0.06f : 0.09f);
    PUSH(m, out, 0);
    if (!round) { halved(m, line.p, 0, n - 1, 0, off, &out); PUSH(m, out, n - 1); return out; }
    // An outline goes from its first point to the one farthest from that, and back.
    size_t j = 1; float best = 0.f;
    for (size_t i = 1; i < n; i++) { float d = hypotf(X(line.p[i]) - X(line.p[0]), Y(line.p[i]) - Y(line.p[0])); if (i == 1 || rank(d) >= rank(best)) { j = i; best = d; } }
    halved(m, line.p, 0, j, 0, off, &out); PUSH(m, out, j);
    V2s more = {0}; for (size_t i = j; i < n; i++) PUSH(m, more, line.p[i]);
    PUSH(m, more, line.p[0]); halved(m, more.p, 0, n - j, j, off, &out);
    return out;
}
void chassis_turned_by(Kit *k, Fr fr, V2s all, size_t n) {
    Mem *m = k->m; V2s prof = EACH_OF(V2s, i, fewer(k, all, false), AT(all, i));
    chassis_rings(k, ROWS(prof.n, i, FLAT_AT(fr, chassis_ring(m, mostf(X(prof.p[i]), 0.f), n), Y(prof.p[i]))), X(AT(prof, 0)) > 1e-6f, X(LAST(prof)) > 1e-6f);
}
/// A drum from z = 0 to `h`.
void chassis_drum(Kit *k, Fr fr, float r, float h, float b) { chassis_turned(k, fr, THE(V2s, {{r - b, 0.f}}, {{r, b}}, {{r, h - b}}, {{r - b, h}})); }
/// A pipe: open through its middle.
void chassis_pipe(Kit *k, Fr fr, float out, float inn, float h, float b) {
    Mem *m = k->m; size_t n = chassis_seg(k, out);
    V2s p = chassis_apart(V2S({{inn + b, 0.f}}, {{out - b, 0.f}}, {{out, b}}, {{out, h - b}}, {{out - b, h}}, {{inn + b, h}}, {{inn, h - b}}, {{inn, b}}, {{inn + b, 0.f}}));
    chassis_rings(k, ROWS(p.n, i, FLAT_AT(fr, chassis_ring(m, X(p.p[i]), n), Y(p.p[i]))), false, false);
}
/// The joint of a hinge about z: a hub with a sunk face, bolts round it and a cap, both ends seen.
void chassis_hub(Kit *k, Fr fr, float r, float h) {
    Mem *m = k->m; Stuff was = k->stuff; float b = r * 0.09f, f = -h / 2.f; V2s p = {0};
#define FACE_(z, s) V2S({{r * 0.70f, (z) - (s) * b * 1.2f}}, {{r * 0.76f, (z) - (s) * b * 0.2f}}, {{r * 0.80f, z}}, {{r - b, z}}, {{r, (z) - (s) * b}})
    V2s low = FACE_(f, -1.f), high = FACE_(f + h, 1.f);
#undef FACE_
    APPEND(p, low); PUSH(m, p, v2(r, f + h * 0.36f));
    if (chassis_small(k)) { PUSH(m, p, v2(r * 0.93f, f + h * 0.40f)); PUSH(m, p, v2(r * 0.93f, f + h * 0.60f)); }
    PUSH(m, p, v2(r, f + h * 0.64f)); ROUND_AGAIN(high); APPEND(p, high);
    chassis_turned(k, fr, p);
    Fr back = fr_go(fr, v3(0.f, 0.f, -h / 2.f)); back.z = mul(fr.z, -1.f); back.x = mul(fr.x, -1.f);
    FOR(Fr, e, fr_go(fr, v3(0.f, 0.f, h / 2.f)), back) {
        chassis_stuff(k, MECH_STEEL); chassis_turned(k, e, THE(V2s, {{r * 0.36f, -b * 1.3f}}, {{r * 0.36f, b * 0.2f}}, {{r * 0.30f, b * 0.6f}}, {{r * 0.16f, b * 0.6f}}, {{r * 0.12f, b * 0.1f}}));
        if (chassis_small(k) && r > k->tall * 0.026f) for (int i = 0; i < 6; i++) { float a = (float)i / 6.f * FTAU + 0.3f; chassis_bolt(k, fr_go(e, v3(cosf(a) * r * 0.54f, sinf(a) * r * 0.54f, -b * 1.2f)), r * 0.085f); }
    }
    chassis_stuff(k, was);
}
typedef struct { bool is, square; float d; } Under;
LIST(Under, Unders);
/// How far along `way` from each of these places the skin of this bone is, the nearest to the place within `reach`: what is set on a face
/// lies on it, also on a round one. With each, whether it is square to `way`.
static Unders under(const Kit *k, V3s places, V3 way, float reach) {
    Mem *m = k->m; float far = reach * k->scale, big = 3.40282347e+38f; V3 lo = v3(big, big, big), hi = v3(-big, -big, -big); Tri3s near = {0}; static const Stuff OF[] = {MECH_ARMOR, MECH_TRIM, MECH_FRAME, MECH_STEEL};
    V3s at = MOVED(p, places, mirrored(k, mul(p, k->scale))); way = mirrored(k, way);
    for (size_t i = 0; i < at.n; i++) { V3 p = at.p[i]; for (int c = 0; c < 3; c++) { lo.c[c] = leastf(lo.c[c], p.c[c] - far); hi.c[c] = mostf(hi.c[c], p.c[c] + far); } }
    for (size_t o = 0; o < COUNT(OF); o++) {
        const KitSkin *s = skin_of(k, k->on, OF[o]);
        if (s) for (size_t i = 0; i < s->tris.n; i++) {
            const uint32_t *v = s->tris.p[i].v; V3 a = AT(s->pts, v[0]), b = AT(s->pts, v[1]), c = AT(s->pts, v[2]); bool in = true;
            for (int q = 0; q < 3 && in; q++) in = (a.c[q] >= lo.c[q] || b.c[q] >= lo.c[q] || c.c[q] >= lo.c[q]) && (a.c[q] <= hi.c[q] || b.c[q] <= hi.c[q] || c.c[q] <= hi.c[q]);
            if (in && dot(cross(sub(b, a), sub(c, a)), way) > 0.f) PUSH(m, near, ((Tri3){{a, b, c}}));
        }
    }
    return EACH_OF(Unders, p, at, ({
        Under best = {0};
        for (size_t i = 0; i < near.n; i++) {
            const V3 *t = near.p[i].p; V3 e = sub(t[1], t[0]), g = sub(t[2], t[0]), q = cross(way, g); float det = dot(e, q);
            if (fabsf(det) < 1e-14f) continue;
            V3 s = sub(p, t[0]), w = cross(s, e); float u = dot(s, q) / det, v = dot(way, w) / det, d = dot(g, w) / det;
            if (!(u >= -1e-4f && v >= -1e-4f && u + v <= 1.0001f && fabsf(d) <= far)) continue;
            float is = d / k->scale;
            if (!best.is || rank(fabsf(is)) < rank(fabsf(best.d))) best = (Under){true, dot(unit(cross(e, g)), way) > 0.9995f, is};
        }
        best; }));
}
/// A hexagon's head on its washer, set down on what is there.
void chassis_bolt(Kit *k, Fr fr, float r) {
    if (!chassis_small(k)) return;
    Under d = under(k, THE(V3s, fr.o), fr.z, r * 4.f).p[0]; Stuff was = k->stuff;
    if (d.is) fr = fr_go(fr, v3(0.f, 0.f, d.d - r * 0.12f));
    chassis_stuff(k, MECH_STEEL); chassis_turned_by(k, fr, THE(V2s, {{r * 1.12f, 0.f}}, {{r * 1.05f, r * 0.66f}}, {{r * 0.84f, r * 0.88f}}), 6);
    chassis_stuff(k, was);
}
void chassis_bolts(Kit *k, Fr fr, V2s at, float r) { for (size_t i = 0; i < at.n; i++) chassis_bolt(k, fr_go(fr, v3(X(at.p[i]), Y(at.p[i]), 0.f)), r); }
/// A shell round a limb, section by section. Both ends ground off by `b`.
void chassis_shell(Kit *k, Fr fr, Secs sec, float b) {
    Mem *m = k->m; size_t most = 0, n = sec.n; float widest = 0.f; bool alike = true; Rows r = {0};
    // Coarse, it keeps those corners that its largest section needs.
    for (size_t i = 0; i < n; i++) { float w = 0.f; V2s o = sec.p[i].o; for (size_t q = 0; q < o.n; q++) w = mostf(w, hypotf(X(o.p[q]), Y(o.p[q]))); if (!i || rank(w) >= rank(widest)) { most = i; widest = w; } }
    size_t all = AT(sec, most).o.n; Whichs keep = fewer(k, sec.p[most].o, true);
    for (size_t i = 0; i < n; i++) alike = alike && sec.p[i].o.n == all;
    if (keep.n < all && alike) sec = EACH_OF(Secs, s, sec, ((Sec){s.z, EACH_OF(V2s, i, keep, AT(s.o, i))}));
    PUSH(m, r, FLAT_AT(fr, chassis_inset(m, sec.p[0].o, b), sec.p[0].z)); PUSH(m, r, FLAT_AT(fr, sec.p[0].o, sec.p[0].z + b));
    for (size_t i = 1; i + 1 < n; i++) PUSH(m, r, FLAT_AT(fr, sec.p[i].o, sec.p[i].z));
    PUSH(m, r, FLAT_AT(fr, sec.p[n - 1].o, sec.p[n - 1].z - b)); PUSH(m, r, FLAT_AT(fr, chassis_inset(m, sec.p[n - 1].o, b), sec.p[n - 1].z));
    chassis_rings(k, r, true, true);
}
/// A shell that is open at its far end: `wall` thick there, and `deep` to its floor.
void chassis_tub(Kit *k, Fr fr, Secs sec, float b, float wall, float deep) {
    Mem *m = k->m; size_t n = sec.n; float end = LAST(sec).z; Rows r = {0};
    PUSH(m, r, FLAT_AT(fr, chassis_inset(m, sec.p[0].o, b), sec.p[0].z)); PUSH(m, r, FLAT_AT(fr, sec.p[0].o, sec.p[0].z + b));
    for (size_t i = 1; i + 1 < n; i++) PUSH(m, r, FLAT_AT(fr, sec.p[i].o, sec.p[i].z));
    FOR(V2, s, {{end - b * 0.6f, 0.f}}, {{end, b * 0.6f}}, {{end, wall - b * 0.4f}}, {{end - b * 0.4f, wall}}, {{end - deep, wall}}) PUSH(m, r, FLAT_AT(fr, chassis_inset(m, sec.p[n - 1].o, Y(s)), X(s)));
    chassis_rings(k, r, true, true);
}
/// The same shell with a line cut round it at each of `at`, `w` wide.
void chassis_lined(Kit *k, Fr fr, Secs sec, float b, Floats at, float w) {
    if (k->fine < 0.45f) { chassis_shell(k, fr, sec, b); return; }
    Mem *m = k->m; Secs all = AGAIN(sec);
    for (size_t i = 0; i < at.n; i++) {
        float z = at.p[i]; size_t n = 0;
        for (size_t s = 0; s < all.n; s++) if (fabsf(all.p[s].z - z) > w * 0.7f) all.p[n++] = all.p[s];
        all.n = n;
        FOR(V2, d, {{-0.5f, 0.f}}, {{-0.28f, 0.8f}}, {{0.28f, 0.8f}}, {{0.5f, 0.f}}) PUSH(m, all, ((Sec){z + w * X(d), chassis_inset(m, chassis_across(m, sec, z + w * X(d)), w * Y(d))}));
    }
    chassis_sorted(all);
    chassis_shell(k, fr, all, b);
}
/// Studs on the plate last laid round something: how far up it and how far round it each is, 0 to 1.
void chassis_studs(Kit *k, V2s at, float r) {
    if (!k->clad) return;
    Mem *m = k->m; Fr fr = k->last.fr; Secs sec = k->last.sec; V2 zs = k->last.z, as = k->last.a; float t = k->last.t; V2 c = centre(chassis_across(m, sec, (X(zs) + Y(zs)) / 2.f));
#define ON_(z_, d_) ({ float on_ = (z_); V2 p_ = leaves(chassis_inset(m, chassis_across(m, sec, on_), -t), c, d_); fr_p(fr, v3(X(p_), Y(p_), on_)); })
    for (size_t i = 0; i < at.n; i++) {
        float z = X(zs) + (Y(zs) - X(zs)) * X(at.p[i]), d = X(as) + (Y(as) - X(as)) * Y(at.p[i]), e = (Y(zs) - X(zs)) * 0.05f;
        V3 up = sub(ON_(z + e, d), ON_(z - e, d)), over = sub(ON_(z, d + 2.f), ON_(z, d - 2.f));
        chassis_bolt(k, fr_go(fr_face(ON_(z, d), cross(over, up), up), v3(0.f, 0.f, -r * 0.12f)), r);
    }
#undef ON_
}
typedef struct { Mem *m; Fr fr; Secs sec; V2 c; Floats turns; float t, b; } Laid;
static V3s ringed(const Laid *l, float z, float less) {
    Mem *m = l->m; V2s o = chassis_across(m, l->sec, z), over = chassis_inset(m, o, -l->t), under_ = chassis_inset(m, o, l->t * 0.6f), ground = chassis_inset(m, o, -l->t + l->b), all = {0}; size_t n = l->turns.n;
    PUSH(m, all, leaves(ground, l->c, l->turns.p[0]));
    for (size_t i = 0; i < n; i++) {
        V2 p = leaves(over, l->c, l->turns.p[i]);
        // Its two ends are ground off.
        if (i && i + 1 < n) { PUSH(m, all, p); continue; }
        V2 q = leaves(over, l->c, AT(l->turns, i ? n - 2 : 1)), v = v2(X(q) - X(p), Y(q) - Y(p)); float k = l->b / mostf(hypotf(X(v), Y(v)), l->b * 2.f);
        PUSH(m, all, v2(X(p) + X(v) * k, Y(p) + Y(v) * k));
    }
    PUSH(m, all, leaves(ground, l->c, l->turns.p[n - 1]));
    for (size_t i = n; i--;) PUSH(m, all, leaves(under_, l->c, l->turns.p[i]));
    return FLAT_AT(l->fr, less > 0.f ? chassis_inset(m, all, less) : all, z);
}
/// A plate laid round part of a shell: from `z` 0 to 1 along it, over the angles `a` 0 to 1 (degrees: 90 is its front, 0 its x), `t` thick.
/// Gives the frame of the plate's middle, up its length, to put things on.
Fr chassis_clad(Kit *k, Fr fr, Secs sec, V2 z, V2 a, float t, float b) {
    Mem *m = k->m; V2s half = chassis_across(m, sec, (X(z) + Y(z)) / 2.f); Laid l = {.m = m, .fr = fr, .sec = sec, .c = centre(half), .t = t, .b = b}; Rows r = {0}; Floats v = {0};
    for (size_t i = 0; i < half.n; i++) { float d = deg(atan2f(Y(half.p[i]) - Y(l.c), X(half.p[i]) - X(l.c))); while (d < X(a)) d += 360.f; if (d > X(a) + 4.f && d < Y(a) - 4.f) PUSH(m, v, d); }
    for (size_t i = 1; i < v.n; i++) { float x = v.p[i]; size_t j = i; for (; j && rank(v.p[j - 1]) > rank(x); j--) v.p[j] = v.p[j - 1]; v.p[j] = x; }
    PUSH(m, l.turns, X(a)); APPEND(l.turns, v); PUSH(m, l.turns, Y(a));
    PUSH(m, r, ringed(&l, X(z), b)); PUSH(m, r, ringed(&l, X(z) + b, 0.f));
    for (size_t i = 0; i < sec.n; i++) if (sec.p[i].z > X(z) + b * 2.f && sec.p[i].z < Y(z) - b * 2.f) PUSH(m, r, ringed(&l, sec.p[i].z, 0.f));
    PUSH(m, r, ringed(&l, Y(z) - b, 0.f)); PUSH(m, r, ringed(&l, Y(z), b));
    chassis_rings(k, r, true, true);
    k->clad = true; k->last.fr = fr; k->last.sec = sec; k->last.z = z; k->last.a = a; k->last.t = t;
    float mid = (X(z) + Y(z)) / 2.f, way = (X(a) + Y(a)) / 2.f, e = (Y(z) - X(z)) * 0.2f;
#define ON_(z_, d_) ({ float on_ = (z_); V2 p_ = leaves(chassis_inset(m, chassis_across(m, sec, on_), -t), l.c, d_); fr_p(fr, v3(X(p_), Y(p_), on_)); })
    V3 up = sub(ON_(mid + e, way), ON_(mid - e, way)), over = sub(ON_(mid, way + 6.f), ON_(mid, way - 6.f));
    return fr_face(ON_(mid, way), cross(over, up), up);
#undef ON_
}

// ---- lines
/// Round bars along a line, as thick as `r` at each of its places; its ends rounded.
static void barred(Kit *k, V3s line, float r, float less, size_t ribs, size_t n) {
    Mem *m = k->m; size_t many = line.n; Floats far = {0}; float gone = 0.f; Rows rings = {0};
    PUSH(m, far, 0.f);
    for (size_t i = 1; i < many; i++) { gone += len(sub(line.p[i], line.p[i - 1])); PUSH(m, far, gone); }
    float whole_ = mostf(LAST(far), 1e-9f); V3 first = unit(sub(AT(line, 1), line.p[0])), side = unit(cross(first, fabsf(Z(first)) < 0.9f ? v3(0.f, 0.f, 1.f) : v3(1.f, 0.f, 0.f)));
#define ROUND_(c_, r_) ({ V3 mid_ = (c_); EACH_OF(V3s, p_, chassis_ring(m, r_, n), add(mid_, add(mul(side, X(p_)), mul(fore, Y(p_))))); })
    for (size_t i = 0; i < many; i++) {
        V3 w = unit(sub(line.p[least_of(i + 1, many - 1)], line.p[i ? i - 1 : 0]));
        side = unit(sub(side, mul(w, dot(side, w))));
        V3 fore = cross(w, side); float t = far.p[i] / whole_, q = ribs ? spot(roundf(t * (float)ribs)) % 2 ? r * 0.82f : r : r - less * t;
        if (!i) PUSH(m, rings, ROUND_(sub(line.p[0], mul(w, q * 0.4f)), q * 0.6f));
        PUSH(m, rings, ROUND_(line.p[i], q));
        if (i + 1 == many) PUSH(m, rings, ROUND_(add(line.p[i], mul(w, q * 0.4f)), q * 0.6f));
    }
#undef ROUND_
    chassis_rings(k, rings, true, true);
}
void chassis_tube(Kit *k, V3s line, float r, float less, size_t n) { barred(k, line, r, less, 0, n); }
/// A ribbed hose from a place on one bone to a place on another, a nut on each: it leaves them the way it is given, has `slack` more length
/// than there is between them, and has bones of its own that every clip lays between its ends.
void chassis_hose(Kit *k, const char *from, V3 a, V3 da, const char *to, V3 b, V3 db, float slack, float r) {
    Mem *m = k->m; KitOn on = k->on; Stuff stuff = k->stuff; V3 ua = unit(da), ub = unit(db); float long_ = len(sub(b, a)) * (1.f + slack); uint32_t h = ++k->hoses;
    V3s links = chassis_bow(m, a, ua, b, ub, long_, KIT_LINKS);
    // The last hangs on what the hose goes to.
    for (size_t i = 0; i < links.n; i++) put(k, rig_words(m, "hose_%u_%zu", h, i + 1), i == 0 ? sided(k, from) : i + 1 == KIT_LINKS ? sided(k, to) : rig_words(m, "hose_%u_%zu", h, i), links.p[i], false);
    size_t n = few(spot(roundf(9.f * k->fine)), 5, 12), ribs = k->fine >= 0.8f ? few(spot(long_ / (r * 1.5f)), 4, 60) : 0;
    k->on = (KitOn){NULL, h}; k->stuff = MECH_RUBBER;
    if (!ribs) barred(k, chassis_bow(m, a, ua, b, ub, long_, few(spot(long_ / (r * 3.f)), 6, 24)), r, 0.f, 0, n);
    else barred(k, chassis_bow(m, a, ua, b, ub, long_, ribs * 2 + 1), r, 0.f, ribs * 2, n);
    chassis_on(k, from); chassis_nut(k, a, ua, r); chassis_on(k, to); chassis_nut(k, b, ub, r);
    k->on = on; k->stuff = stuff;
}
/// What a hose or a cable is screwed into: it stands at `p` and the hose leaves it along `d`.
void chassis_nut(Kit *k, V3 p, V3 d, float r) {
    Stuff was = k->stuff; Fr fr = fr_face(p, d, square_to(d));
    chassis_stuff(k, MECH_STEEL); chassis_turned_by(k, fr, THE(V2s, {{r * 1.25f, -r * 2.4f}}, {{r * 1.45f, -r * 2.2f}}, {{r * 1.45f, r * 0.5f}}, {{r * 1.25f, r * 0.7f}}), k->fine >= 0.6f ? 6 : 5);
    chassis_stuff(k, MECH_FRAME); chassis_turned(k, fr, THE(V2s, {{r * 1.22f, r * 0.5f}}, {{r * 1.22f, r * 1.9f}}, {{r * 1.05f, r * 2.1f}}));
    chassis_stuff(k, was);
}
/// Cables that lie on one bone.
void chassis_cable(Kit *k, V3s through, float r) {
    Stuff was = k->stuff; V3s line = loft_curve(k->m, through, k->fine >= 0.8f ? 6 : 3); size_t n = line.n;
    chassis_stuff(k, MECH_RUBBER); chassis_tube(k, line, r, 0.f, few(spot(roundf(7.f * k->fine)), 5, 10));
    // A socket at either end.
    if (chassis_small(k)) for (int e = 0; e < 2; e++) {
        V3 p = AT(line, e ? n - 1 : 0), way = sub(AT(line, e ? n - 2 : 1), p);
        chassis_stuff(k, MECH_FRAME); chassis_turned_by(k, fr_face(p, way, square_to(way)), THE(V2s, {{r * 1.5f, -r * 1.6f}}, {{r * 1.7f, -r * 1.4f}}, {{r * 1.7f, r * 1.2f}}, {{r * 1.3f, r * 1.8f}}), 8);
    }
    chassis_stuff(k, was);
}
/// The eye at a ram's end, on its pin.
static void eye(Kit *k, Fr fr, float r) {
    Fr side = {fr.o, fr.y, fr.z, fr.x};
    chassis_drum(k, fr_go(side, v3(0.f, 0.f, -r * 0.62f)), r * 1.05f, r * 1.24f, r * 0.16f);
    if (chassis_small(k)) { Stuff was = k->stuff; chassis_stuff(k, MECH_STEEL); chassis_drum(k, fr_go(side, v3(0.f, 0.f, -r * 0.95f)), r * 0.5f, r * 1.9f, r * 0.1f); chassis_stuff(k, was); }
}
/// A ram between two bones: a cylinder on the one, its rod on the other, each on a bone of its own that every clip turns to the other (hold.c).
void chassis_ram(Kit *k, const char *name, const char *from, V3 a, const char *to, V3 b, float r) {
    KitOn on = k->on; Stuff stuff = k->stuff; float l = len(sub(b, a)), c = l * 0.60f, rod = l * k->rod; V3 up = square_to(sub(b, a)); const char *star = strstr(name, "_*"), *ends[2];
    for (int e = 0; e < 2; e++) ends[e] = star ? rig_words(k->m, "%.*s_%c_*%s", (int)(star - name), name, 'a' + e, star + 2) : rig_words(k->m, "%s_%c", name, 'a' + e);
    put(k, ends[0], from, a, true); put(k, ends[1], to, b, true);
    Fr fa = fr_face(a, sub(b, a), up), fb = fr_face(b, sub(a, b), up);
    chassis_on(k, ends[0]);
    chassis_stuff(k, MECH_FRAME); eye(k, fa, r);
    chassis_turned(k, fa, THE(V2s, {{r * 0.7f, r * 0.9f}}, {{r * 0.95f, r * 1.15f}}, {{r * 0.95f, r * 1.7f}}, {{r * 1.0f, r * 1.8f}}));
    chassis_stuff(k, MECH_TRIM); chassis_turned(k, fa, THE(V2s, {{r * 0.86f, r * 1.6f}}, {{r, r * 1.8f}}, {{r, c - r * 0.9f}}, {{r * 0.86f, c - r * 0.75f}}));
    chassis_stuff(k, MECH_STEEL); chassis_turned(k, fa, THE(V2s, {{r * 0.9f, c - r * 0.95f}}, {{r * 1.16f, c - r * 0.8f}}, {{r * 1.16f, c - r * 0.15f}}, {{r * 0.98f, c}}, {{r * 0.62f, c}}));
    chassis_on(k, ends[1]);
    chassis_stuff(k, MECH_STEEL); eye(k, fb, r * 0.86f);
    k->rub = 0.8f;
    chassis_stuff(k, MECH_STEEL); chassis_turned(k, fb, THE(V2s, {{r * 0.56f, r * 0.6f}}, {{r * 0.56f, rod}}, {{r * 0.5f, rod + l * 0.005f}}));
    k->rub = 0.f; k->on = on; k->stuff = stuff;
}

// ---- what is set into it
/// A field of louvres in a frame that stands on a face: `n` of them over `h`.
void chassis_louvres(Kit *k, Fr fr, float w, float h, size_t n, float deep) {
    Stuff was = k->stuff; float e = mostf(leastf(w, h) * 0.09f, deep * 0.35f);
    chassis_stuff(k, MECH_DARK); chassis_block(k, fr_go(fr, v3(0.f, 0.f, deep * 0.12f)), v3(w - e, h - e, deep * 0.24f), deep * 0.02f);
    chassis_stuff(k, was);
    FOR(F4, s, {{0.f, h / 2.f - e / 2.f, w, e}}, {{0.f, -h / 2.f + e / 2.f, w, e}}, {{w / 2.f - e / 2.f, 0.f, e, h - e * 1.9f}}, {{-w / 2.f + e / 2.f, 0.f, e, h - e * 1.9f}}) chassis_block(k, fr_go(fr, v3(s.c[0], s.c[1], deep * 0.5f)), v3(s.c[2], s.c[3], deep), e * 0.22f);
    chassis_stuff(k, MECH_FRAME);
    if (k->fine < 0.6f) n = (n + 1) / 2;
    float step = (h - 2.f * e) / (float)n;
    for (size_t i = 0; i < n; i++) { float y = -h / 2.f + e + step * ((float)i + 0.5f); chassis_block(k, fr_turn(fr_go(fr, v3(0.f, y, deep * 0.5f)), 0, -38.f), v3(w - 1.6f * e, step * 0.78f, step * 0.16f), step * 0.04f); }
    chassis_stuff(k, was);
}
/// An eye: a barrel in steps, a ring that glows and a domed glass; it looks along z.
void chassis_lens(Kit *k, Fr fr, float r, float deep) {
    Mem *m = k->m; Stuff was = k->stuff;
    // An eye is looked at: rounder than its size alone would have it.
    size_t n = most_of(chassis_seg(k, r), k->fine >= 0.9f && r > k->tall * 0.02f ? 40 : k->fine >= 0.6f ? 24 : 8);
    chassis_stuff(k, MECH_FRAME); chassis_turned_by(k, fr, THE(V2s, {{r * 1.04f, -deep}}, {{r * 1.12f, -deep * 0.9f}}, {{r * 1.12f, -deep * 0.3f}}, {{r * 1.24f, -deep * 0.2f}}, {{r * 1.24f, r * 0.10f}}, {{r * 1.16f, r * 0.18f}}, {{r * 1.02f, r * 0.18f}}, {{r * 0.94f, r * 0.02f}}, {{r * 0.90f, -r * 0.10f}}), n);
    chassis_glow(k, mul(fr.z, -mostf(deep * 0.5f, r * 0.35f))); chassis_turned_by(k, fr, THE(V2s, {{r * 0.93f, -r * 0.16f}}, {{r * 0.93f, -r * 0.05f}}, {{r * 0.80f, -r * 0.03f}}, {{r * 0.80f, -r * 0.16f}}), n);
    V2s dome = V2S({{r * 0.80f, -r * 0.14f}}); for (int i = 0; i <= 5; i++) { float a = (float)i / 5.f * FTAU / 4.f; PUSH(m, dome, v2(r * 0.80f * cosf(a), -r * 0.05f + r * 0.24f * sinf(a))); }
    chassis_stuff(k, MECH_LENS); chassis_turned_by(k, fr, dome, n);
    chassis_stuff(k, was);
}

// ---- what is painted on it, as a skin of its own just over a flat face
static void laid(Kit *k, Stuff s, Fr fr, V2s outline, Faces2 holes) {
    Mem *m = k->m; Stuff was = k->stuff; V2s pts = AGAIN(outline); Ids starts = {0}; Tris t = {0}; Floats all = {0}; float usual = 0.f, h = leastf(k->tall * 0.0008f, 0.0009f) * powf(k->scale, -0.4f);
    for (size_t i = 0; i < holes.n; i++) { PUSH(m, starts, (uint32_t)pts.n); APPEND(pts, holes.p[i]); }
    Tris in = mesh_polygon(m, EACH_OF(D2s, p, pts, ((D2){{(double)X(p), (double)Y(p)}})), starts);
    for (size_t i = 0; i < in.n; i++) {
        const uint32_t *v = in.p[i].v; V2 a = AT(pts, v[0]), b = AT(pts, v[1]), c = AT(pts, v[2]); float x = (X(b) - X(a)) * (Y(c) - Y(a)) - (Y(b) - Y(a)) * (X(c) - X(a));
        if (!(fabsf(x) < 1e-9f)) PUSH(m, t, x > 0.f ? in.p[i] : ((Tri){{v[0], v[2], v[1]}}));
    }
    V3s at = FLAT_AT(fr, pts, 0.f); Unders lies = under(k, at, fr.z, k->tall * 0.006f);
    // Where there is nothing under a corner of it, as far as the rest of it.
    for (size_t i = 0; i < lies.n; i++) if (lies.p[i].is) PUSH(m, all, lies.p[i].d);
    for (size_t i = 1; i < all.n; i++) { float x = all.p[i]; size_t j = i; for (; j && rank(all.p[j - 1]) > rank(x); j--) all.p[j] = all.p[j - 1]; all.p[j] = x; }
    if (all.n) usual = all.p[all.n / 2];
    // On a flat plate it goes straight over the lines cut into it.
    bool flat = false; float high = 0.f, near = k->tall * 0.002f; size_t square = 0;
    for (size_t i = 0; i < lies.n; i++) if (lies.p[i].is && lies.p[i].square) { float d = lies.p[i].d; square++; if (fabsf(d - usual) < near) { high = flat ? mostf(high, d) : d; flat = true; } }
    if (square * 10 < all.n * 7) flat = false;
    for (size_t i = 0; i < at.n; i++) at.p[i] = add(at.p[i], mul(fr.z, (flat ? high : lies.p[i].is && fabsf(lies.p[i].d - usual) < near ? lies.p[i].d : usual) + h));
    chassis_stuff(k, s); drawn(k, at, t); chassis_stuff(k, was);
}
/// Letters about the middle of a face, `high` metres; a machine's right side is written, not mirrored.
void chassis_letters(Kit *k, Fr fr, const char *what, float high) {
    Mem *m = k->m; ForgeLetters l = {0}; double mid[2]; float s = k->flip ? -1.f : 1.f;
    if (k->needs->written(k->needs->of, m, what, (double)high, "sans", 1., 0.5, 0.11, &l)) return;
    for (int c = 0; c < 2; c++) { double a = 1.7976931348623157e308, b = -a; for (size_t i = 0; i < l.n; i++) for (size_t p = 0; p < l.p[i].outer.n; p++) { a = least(a, l.p[i].outer.p[p].c[c]); b = most(b, l.p[i].outer.p[p].c[c]); } mid[c] = (a + b) / 2.; }
#define TO_(line) EACH_OF(V2s, p_, line, v2((float)(X(p_) - mid[0]) * s, (float)(Y(p_) - mid[1])))
    for (size_t i = 0; i < l.n; i++) laid(k, MECH_MARK, fr, TO_(l.p[i].outer), EACH_OF(Faces2, hole, l.p[i].holes, TO_(hole)));
#undef TO_
}
/// Slanted bars, a warning, over `w` by `h`.
void chassis_stripes(Kit *k, Fr fr, float w, float h, size_t n) {
    float step = w / (float)n;
    for (size_t i = 0; i < n; i++) { float x = -w / 2.f + step * (float)i, q = leastf(h, step * 1.2f); laid(k, MECH_MARK, fr, THE(V2s, {{x, -h / 2.f}}, {{x + step * 0.5f, -h / 2.f}}, {{x + step * 0.5f + q * 0.5f, h / 2.f}}, {{x + q * 0.5f, h / 2.f}}), (Faces2){0}); }
}
/// Small print on a face, from its left end: what a maker writes beside a hatch. Only where the small work is.
void chassis_print(Kit *k, Fr fr, const char *what, float high) { if (k->fine >= 0.8f) chassis_letters(k, fr, what, high); }
/// A dark line drawn on a flat face, where one sheet meets the next.
void chassis_seam(Kit *k, Fr fr, V2s l, float w) {
    if (chassis_small(k)) for (size_t i = 1; i < l.n; i++) {
        V2 a = l.p[i - 1], b = l.p[i], d = v2(X(b) - X(a), Y(b) - Y(a)); float q = w / 2.f / mostf(hypotf(X(d), Y(d)), 1e-9f); V2 n = v2(-Y(d) * q, X(d) * q), e = v2(X(d) * q, Y(d) * q);
        laid(k, MECH_DARK, fr, THE(V2s, {{X(a) - X(e) - X(n), Y(a) - Y(e) - Y(n)}}, {{X(b) + X(e) - X(n), Y(b) + Y(e) - Y(n)}}, {{X(b) + X(e) + X(n), Y(b) + Y(e) + Y(n)}}, {{X(a) - X(e) + X(n), Y(a) - Y(e) + Y(n)}}), (Faces2){0});
    }
}
/// A row of slots: a dark bed with bars across it, let into a face.
void chassis_slots(Kit *k, Fr fr, float w, float h, size_t n) {
    Mem *m = k->m; float step = w / (float)n;
    if (chassis_small(k)) for (size_t i = 0; i < n; i++) laid(k, MECH_DARK, fr, EACH_OF(V2s, p, chassis_cut(m, step * 0.55f, h, step * 0.2f), v2(X(p) - w / 2.f + step * ((float)i + 0.5f), Y(p))), (Faces2){0});
}
/// A small door in a face: its lid, two latches and a hinge.
void chassis_hatch(Kit *k, Fr fr, float w, float h) {
    Stuff was = k->stuff; float e = leastf(w, h);
    chassis_plate(k, fr, chassis_cut(k->m, w, h, e * 0.16f), e * 0.055f, e * 0.022f);
    if (chassis_small(k)) {
        chassis_seam(k, fr, THE(V2s, {{-w * 0.54f, -h * 0.54f}}, {{w * 0.54f, -h * 0.54f}}, {{w * 0.54f, h * 0.54f}}, {{-w * 0.54f, h * 0.54f}}, {{-w * 0.54f, -h * 0.54f}}), e * 0.03f);
        chassis_stuff(k, MECH_STEEL);
        FOR(float, y, -h * 0.24f, h * 0.24f) chassis_block(k, fr_go(fr, v3(w * 0.40f, y, e * 0.07f)), v3(e * 0.09f, e * 0.17f, e * 0.05f), e * 0.012f);
        chassis_turned_by(k, fr_face(fr_p(fr, v3(-w * 0.5f, -h * 0.32f, e * 0.02f)), fr.y, fr.z), THE(V2s, {{e * 0.035f, 0.f}}, {{e * 0.035f, h * 0.64f}}), 6);
    }
    chassis_stuff(k, was);
}
/// A bar to hold on by, standing off a face.
void chassis_grab(Kit *k, Fr fr, float w, float off, float r) {
    Stuff was = k->stuff; V3s at = THE(V3s, fr_p(fr, v3(-w / 2.f, 0.f, 0.f)), fr_p(fr, v3(-w / 2.f, 0.f, off * 0.8f)), fr_p(fr, v3(-w / 2.f + off * 0.3f, 0.f, off)), fr_p(fr, v3(w / 2.f - off * 0.3f, 0.f, off)), fr_p(fr, v3(w / 2.f, 0.f, off * 0.8f)), fr_p(fr, v3(w / 2.f, 0.f, 0.f)));
    chassis_stuff(k, MECH_STEEL); chassis_tube(k, loft_curve(k->m, at, k->fine >= 0.8f ? 3 : 1), r, 0.f, k->fine >= 0.8f ? 8 : 5);
    chassis_stuff(k, was);
}
