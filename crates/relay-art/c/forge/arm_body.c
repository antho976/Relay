// src/forge/arms/body.rs in C: what a weapon's parts are drawn with.
#include "forge/arm.h"
#include "orn/orn.h"

ArmBody *arm_body(Mem *m) { size_t cap = 0; ArmBody *o = mem_grow(m, NULL, &cap, 1, sizeof *o); *o = (ArmBody){.m = m}; return o; }
ArmBody *arm_keen(ArmBody *o) { if (!o->keen) o->keen = arm_body(o->m); return o->keen; }

static uint32_t points(ArmBody *o, V3s p) { Mem *m = o->m; size_t first = o->pts.n; APPEND(o->pts, p); while (o->used.n < o->pts.n) PUSH(m, o->used, o->held); return (uint32_t)first; }
static void tri(ArmBody *o, const uint32_t t[3], const V3 say[3], ArmKind kind) {
    V3 p[3]; for (int i = 0; i < 3; i++) p[i] = AT(o->pts, t[i]);
    if (len(cross(sub(p[1], p[0]), sub(p[2], p[0]))) < 1e-11f) return;
    PUSH(o->m, o->tris, (Tri){{t[0], t[1], t[2]}});
    for (int i = 0; i < 3; i++) PUSH(o->m, o->say, say[i]);
    PUSH(o->m, o->soft, kind);
    PUSH(o->m, o->wear, o->rub);
}
static float number(ArmBody *o, bool fits) { if (fits) { o->panel += 1.f; return -o->panel; } o->strip += 1.f; return o->strip; }

V3s arm_middles(Mem *m, Rows rows, bool shut) {
    size_t n = rows.n ? rows.p[0].n : 0, cols = shut ? n : n - 1;
    if (n < 2 || rows.n < 2) return (V3s){0};
    return LINE((rows.n - 1) * cols, q, ({ V3s a = rows.p[q / cols], b = rows.p[q / cols + 1]; size_t i = q % cols, k = (i + 1) % n; mul(add(add(AT(a, i), AT(a, k)), add(AT(b, i), AT(b, k))), 0.25f); }));
}
/// How far round a row each point is, from half way.
static Floats round_of(Mem *m, V3s r, size_t cols) {
    Floats x = {0}; PUSH(m, x, 0.f);
    for (size_t i = 0; i < cols; i++) PUSH(m, x, x.p[i] + len(sub(AT(r, (i + 1) % r.n), r.p[i])));
    float half = x.p[cols] / 2.f;
    for (size_t i = 0; i < x.n; i++) x.p[i] = x.p[i] - half;
    return x;
}
/// The skin itself, once it is known which way it goes.
static void skin(ArmBody *o, Rows rows, size_t cols, bool turn, ArmKind kind, ArmLay lay) {
    static const uint8_t CUT[2][2][3] = {{{0, 1, 2}, {1, 3, 2}}, {{0, 1, 3}, {0, 3, 2}}};
    Mem *m = o->m; size_t n = AT(rows, 0).n, first = o->pts.n;
    for (size_t j = 0; j < rows.n; j++) points(o, rows.p[j]);
    float num = number(o, lay.is == LAY_PANEL), along = 0.f, start = 0.f; Floats was = round_of(m, rows.p[0], cols);
    for (size_t j = 1; j < rows.n; j++) {
        Floats now = round_of(m, rows.p[j], cols); float sum = -0.f;
        for (size_t i = 0; i < n; i++) sum += len(sub(AT(rows.p[j], i), AT(rows.p[j - 1], i)));
        float next = along + sum / (float)n;
        for (size_t i = 0; i < cols; i++) {
            size_t k = (i + 1) % n, id[4] = {first + (j - 1) * n + i, first + (j - 1) * n + k, first + j * n + i, first + j * n + k};
            V3 p[4], q[4] = {v3(was.p[i], along - start, num), v3(was.p[i + 1], along - start, num), v3(now.p[i], next - start, num), v3(now.p[i + 1], next - start, num)};
            for (int c = 0; c < 4; c++) { p[c] = AT(o->pts, id[c]); if (lay.is != LAY_STRIP) q[c] = v3(dot(p[c], lay.a), dot(p[c], lay.b), num); }
            int cut = len(sub(p[0], p[3])) <= len(sub(p[1], p[2])) * 1.002f;
            for (int h = 0; h < 2; h++) { const uint8_t *t = CUT[cut][h]; int a = t[0], b = t[turn ? 2 : 1], c = t[turn ? 1 : 2]; tri(o, (uint32_t[]){(uint32_t)id[a], (uint32_t)id[b], (uint32_t)id[c]}, (V3[]){q[a], q[b], q[c]}, kind); }
        }
        was = now;
        along = next;
        if (lay.is == LAY_STRIP && along - start > 0.5f && j + 1 < rows.n) { num = number(o, false); start = along; }
    }
}
void arm_patch(ArmBody *o, Rows rows, bool shut, ArmKind kind, ArmLay lay, V3s out) {
    size_t n = rows.n ? rows.p[0].n : 0, cols = shut ? n : n - 1;
    if (n < 2 || rows.n < 2) return;
    // Which way its faces look when they are taken as they come.
    float agree = 0.f;
    for (size_t j = 1; j < rows.n; j++) for (size_t i = 0; i < cols; i++) { size_t k = (i + 1) % n; V3s a = rows.p[j - 1], b = rows.p[j]; agree += dot(cross(sub(AT(b, k), AT(a, i)), sub(AT(b, i), AT(a, k))), unit(AT(out, (j - 1) * cols + i))); }
    skin(o, rows, cols, agree < 0.f, kind, lay);
}
/// Shut rows as they come, or turned over.
static void sheet(ArmBody *o, Rows rows, bool as_is, ArmKind kind) { skin(o, rows, AT(rows, 0).n, !as_is, kind, STRIPED); }

void arm_cap(ArmBody *o, V3s ring, V3 out, ArmKind kind) {
    Mem *m = o->m; size_t n = ring.n;
    if (n < 3) return;
    V3 mid = NO_AXIS;
    for (size_t i = 0; i < n; i++) mid = add(mid, ring.p[i]);
    mid = mul(mid, 1.f / (float)n);
    V3 x = unit(cross(out, fabsf(Z(out)) < 0.9f ? AXIS_Z : AXIS_Y)), y = cross(out, x); float num = number(o, false), s = 0.f;
    uint32_t first = points(o, ring);
    points(o, V3S(mid));
    for (size_t i = 0; i < n; i++) s += dot(cross(sub(ring.p[i], mid), sub(ring.p[(i + 1) % n], mid)), out);
    #define ON(p) v3(dot(sub(p, mid), x), dot(sub(p, mid), y), num)
    for (size_t i = 0; i < n; i++) { size_t k = (i + 1) % n, a = s < 0.f ? k : i, b = s < 0.f ? i : k; tri(o, (uint32_t[]){first + (uint32_t)n, first + (uint32_t)a, first + (uint32_t)b}, (V3[]){ON(mid), ON(ring.p[a]), ON(ring.p[b])}, kind); }
    #undef ON
}

V2s arm_ridged(Mem *m, V2s p, float w) {
    V2s out = {0};
    for (size_t i = 0; i < p.n; i++) {
        V2 a = p.p[(i + p.n - 1) % p.n], b = p.p[i], c = p.p[(i + 1) % p.n];
        #define BACK(to) mix2(b, to, leastf(w / mostf(hypotf(X(to) - X(b), Y(to) - Y(b)), 1e-9f), 0.3f))
        PUSH(m, out, BACK(a)); PUSH(m, out, BACK(c));
        #undef BACK
    }
    return out;
}

/// Twice what is between an outline that runs up and its axis: below 0 when it runs down.
static float under(V2s p) { float a = -0.f; for (size_t i = 1; i < p.n; i++) a += (X(p.p[i - 1]) + X(p.p[i])) * (Y(p.p[i]) - Y(p.p[i - 1])); return a; }

/// An outline that is drawn as a curve, with places between those said where a straight line between two lies more than a tenth of a millimetre
/// off it: held at arm's length a knob of seven places is a stack of cones. Where it turns by more than 50 degrees it has a corner, and goes
/// straight to that. As it was for what is drawn coarse, `n` round.
static V2s curved(Mem *m, V2s p, size_t n, ArmKind kind) {
    if (n < 20 || kind < 0.f || p.n < 4) return p;
    for (int round = 0; round < 2; round++) {
        V2s out = {0}; Floats turns = FLOATS(p.n, i, ({
            // How far it turns at each place, radians, none at its ends.
            float g = 0.f;
            if (i && i + 1 < p.n) { V2 u = v2(X(p.p[i]) - X(p.p[i - 1]), Y(p.p[i]) - Y(p.p[i - 1])), w = v2(X(p.p[i + 1]) - X(p.p[i]), Y(p.p[i + 1]) - Y(p.p[i])); g = atan2f(X(u) * Y(w) - Y(u) * X(w), X(u) * X(w) + Y(u) * Y(w)); }
            g; }));
        for (size_t i = 0; i + 1 < p.n; i++) {
            V2 a = p.p[i], b = p.p[i + 1]; float t0 = turns.p[i], t1 = turns.p[i + 1], l = hypotf(X(b) - X(a), Y(b) - Y(a));
            PUSH(m, out, a);
            // Both ends turn on the same way: an arc, as high in its middle as an eighth of what it turns by times its length.
            if (t0 * t1 <= 0.f || fabsf(t0) > 0.87f || fabsf(t1) > 0.87f) continue;
            float high = l * (t0 + t1) / 16.f;
            if (fabsf(high) < 0.0001f) continue;
            float r = mostf((X(a) + X(b)) / 2.f + (Y(b) - Y(a)) / l * high, 0.f);
            PUSH(m, out, v2(r, (Y(a) + Y(b)) / 2.f - (X(b) - X(a)) / l * high));
        }
        PUSH(m, out, LAST(p));
        if (out.n == p.n) break;
        p = out;
    }
    return p;
}

void arm_turned(ArmBody *o, V3 at, V3 up, V3 side, V2s prof, size_t n, float flat, ArmKind kind) {
    Mem *m = o->m;
    prof = curved(m, prof, n, kind);
    up = unit(up); side = unit(sub(side, mul(up, dot(side, up))));
    V3 fore = mul(cross(up, side), flat);
    Rows rows = ROWS(prof.n, j, ({ float r = X(prof.p[j]), z = Y(prof.p[j]); LINE(n, i, ({ float a = (float)i / (float)n * FTAU, s = sinf(a), c = cosf(a); add(at, add(mul(up, z), add(mul(side, c * r), mul(fore, s * r)))); })); }));
    // One that runs up has its outside to the right.
    float turn = under(prof) < 0.f ? -1.f : 1.f;
    sheet(o, rows, turn > 0.f, kind);
    if (X(prof.p[0]) > 1e-6f) arm_cap(o, rows.p[0], mul(up, -turn), kind);
    if (X(LAST(prof)) > 1e-6f) arm_cap(o, LAST(rows), mul(up, turn), kind);
}

Floats arm_far(Mem *m, V3s line) {
    Floats f = {0}; float a = 0.f; PUSH(m, f, 0.f);
    for (size_t i = 1; i < line.n; i++) { a += len(sub(line.p[i], line.p[i - 1])); PUSH(m, f, a); }
    float whole = mostf(a, 1e-9f);
    for (size_t i = 0; i < f.n; i++) f.p[i] = f.p[i] / whole;
    return f;
}
static V3 way_at(V3s l, size_t i) { return unit(sub(AT(l, least_of(i + 1, l.n - 1)), l.p[i ? i - 1 : 0])); }
void arm_sweep(ArmBody *o, V3s line, V3 side, Faces2 sections, V2s s, ArmKind kind, bool ends) {
    Mem *m = o->m; size_t n = line.n; V3 a = side;
    if (n < 2) return;
    Rows rows = ROWS(n, i, ({ V3 w = way_at(line, i); a = unit(sub(a, mul(w, dot(a, w)))); V3 b = cross(w, a), x = a, at = line.p[i]; MOVED(q, AT(sections, i), add(at, add(mul(x, X(q)), mul(b, Y(q))))); }));
    // Outward when its outline goes round to the left.
    float area = -0.f;
    for (size_t i = 0; i < s.n; i++) { V2 p = s.p[i], q = s.p[(i + 1) % s.n]; area += X(p) * Y(q) - Y(p) * X(q); }
    sheet(o, rows, area > 0.f, kind);
    if (ends) { arm_cap(o, rows.p[0], mul(way_at(line, 0), -1.f), kind); arm_cap(o, LAST(rows), way_at(line, n - 1), kind); }
}
static V2s circle(Mem *m, float r, size_t n) { return LINE2(n, i, ({ float a = (float)i / (float)n * FTAU, s = sinf(a), c = cosf(a); v2(c * r, s * r); })); }
void arm_bar(ArmBody *o, V3s line, Floats r, float half, size_t n) {
    Mem *m = o->m; V3 w = unit(sub(AT(line, 1), line.p[0]));
    arm_sweep(o, line, unit(cross(w, fabsf(Z(w)) < 0.9f ? AXIS_Z : AXIS_X)), EACH_OF(Faces2, k, r, circle(m, k, n)), circle(m, half, n), SOFT(0), true);
}

static V3 upright(V3 out) { return fabsf(Z(out)) < 0.9f ? AXIS_Z : AXIS_X; }
void arm_dome(ArmBody *o, V3 at, V3 out, float r, float high, size_t n) {
    arm_turned(o, add(at, mul(unit(out), -high * 0.3f)), out, upright(out), THE(V2s, v2(r, 0.f), v2(r, high * 0.42f), v2(r * 0.80f, high * 0.92f), v2(r * 0.42f, high * 1.2f), v2(0.f, high * 1.3f)), n, 1.f, SOFT(0));
}
void arm_gem(ArmBody *o, V3 at, V3 out, V2 r, float high, bool cut) {
    Mem *m = o->m; V3 side = upright(out); float flat = Y(r) / X(r);
    if (!cut) {
        V2s p = V2S(v2(0.f, -high * 0.3f), v2(X(r), -high * 0.3f));
        for (int i = 0; i <= 6; i++) { float a = FPI / 2.f * (float)i / 6.f, x = X(r) * cosf(a); PUSH(m, p, v2(x < 1e-6f ? 0.f : x, high * sinf(a))); }
        arm_turned(o, at, out, side, p, 24, flat, SOFT(0));
        return;
    }
    // Kites and stars between a girdle and a table: each row stands half a step round from the last.
    V3 up = unit(out), a = unit(sub(side, mul(up, dot(side, up)))), b = mul(cross(up, a), flat);
    high = high * 1.25f;
    #define ROW(q, z, half) LINE(10, i, ({ float t = ((float)i + (half)) / 10.f * FTAU, s = sinf(t), c = cosf(t); add(at, add(mul(up, z), add(mul(a, c * (q)), mul(b, s * (q))))); }))
    Rows rows = KEPT(Rows, ROW(X(r), -high * 0.3f, 0.f), ROW(X(r), high * 0.10f, 0.f), ROW(X(r) * 0.86f, high * 0.52f, 0.5f), ROW(X(r) * 0.60f, high * 0.92f, 0.f));
    #undef ROW
    sheet(o, rows, true, ALL_HARD);
    arm_cap(o, rows.p[3], up, ALL_HARD);
    // Shut behind: light goes through a stone, not through a shell.
    arm_cap(o, rows.p[0], mul(up, -1.f), ALL_HARD);
}

ArmBody *arm_again(Mem *m, const ArmBody *o) { ArmBody *n = arm_body(m); *n = *o; n->m = m; n->pts = AGAIN(o->pts); if (o->keen) n->keen = arm_again(m, o->keen); return n; }
void arm_put(ArmBody *o, const ArmBody *more, bool over) {
    Mem *m = o->m; uint32_t first = (uint32_t)o->pts.n; float s = o->strip, p = o->panel;
    APPEND(o->pts, more->pts); APPEND(o->used, more->used);
    for (size_t k = 0; k < more->tris.n; k++) {
        const uint32_t *t = more->tris.p[k].v; V3 say[3];
        for (int c = 0; c < 3; c++) { V3 q = AT(more->say, k * 3 + (size_t)c); say[c] = v3(X(q), Y(q), Z(q) > 0.f ? Z(q) + s : Z(q) - p); }
        int b = over ? 2 : 1, c = 3 - b;
        PUSH(m, o->tris, (Tri){{t[0] + first, t[b] + first, t[c] + first}});
        PUSH(m, o->say, say[0]); PUSH(m, o->say, say[b]); PUSH(m, o->say, say[c]);
    }
    APPEND(o->soft, more->soft); APPEND(o->wear, more->wear);
    o->strip += more->strip; o->panel += more->panel;
    if (more->keen) arm_put(arm_keen(o), more->keen, over);
}
static Floats told(Mem *m, const Mesh *a, const char *name, size_t n) { const Layer *l = mesh_layer(a, name); return l ? l->data.f32 : FLOATS(n, i, 0.f); }
void arm_take(ArmBody *o, const Loft *s) {
    if (loft_none(s)) return;
    Mem *m = o->m; Mesh a = loft_mesh(s, 1); size_t n = a.at.n, faces = faces_of(&a); const Layer *say = mesh_layer(&a, ORN_STRIP);
    ArmBody b = {.m = m, .pts = a.at, .used = told(m, &a, LOFT_USED, n), .soft = told(m, &a, "soft", faces), .wear = told(m, &a, "wear", faces), .say = say->data.v3};
    b.tris = MANY_OF(Tris, faces, f, ({ const uint32_t *v = &AT(a.corners, AT(a.from, f) + 2) - 2; (Tri){{v[0], v[1], v[2]}}; }));
    for (size_t i = 0; i < b.say.n; i++) { b.strip = mostf(b.strip, Z(b.say.p[i])); b.panel = mostf(b.panel, -Z(b.say.p[i])); }
    arm_put(o, &b, false);
}

static void layer(Mem *m, Mesh *a, const char *name, uint32_t by, Floats f) { mesh_set(m, a, name, by, &(Data){.kind = OF_F32, .f32 = f}); }
Mesh arm_skin(const ArmBody *o, unsigned threads) {
    Mem *m = o->m; Mesh a = mesh_of_tris(m, o->pts, o->tris); bool any = false, bent = false;
    for (size_t i = 0; i < o->used.n; i++) any |= o->used.p[i] > 0.f;
    for (size_t i = 0; i < o->soft.n; i++) bent |= o->soft.p[i] != 0.f;
    if (any) layer(m, &a, LOFT_USED, BY_POINT, o->used);
    mesh_set(m, &a, "uv", BY_CORNER, &(Data){.kind = OF_V2, .v2 = EACH_OF(V2s, s, o->say, v2(X(s), Y(s)))});
    mesh_set(m, &a, ORN_STRIP, BY_CORNER, &(Data){.kind = OF_V3, .v3 = o->say});
    layer(m, &a, "wear", BY_FACE, o->wear);
    if (o->tris.n && bent) layer(m, &a, "soft", BY_FACE, o->soft);
    return mesh_weld(m, &a, 2e-7f, threads);
}

Floats arm_steps(Mem *m, float a, float b, size_t n) { n = most_of(n, 1); return FLOATS(n + 1, i, a + (b - a) * (float)i / (float)n); }

// ---- a line in a plane
ArmWay arm_way(Mem *m, V2s p) {
    V3s l = EACH_OF(V3s, q, p, v3(X(q), Y(q), 0.f)); Floats far = {0}; float a = 0.f;
    if (l.n > 2) l = loft_curve(m, l, 10);
    PUSH(m, far, 0.f);
    for (size_t i = 1; i < l.n; i++) { a += len(sub(l.p[i], l.p[i - 1])); PUSH(m, far, a); }
    return (ArmWay){EACH_OF(V2s, q, l, v2(X(q), Y(q))), far};
}
ArmWay arm_way_line(Mem *m, V2s p) {
    Floats far = {0}; float a = 0.f; PUSH(m, far, 0.f);
    for (size_t i = 1; i < p.n; i++) { a += hypotf(X(p.p[i]) - X(p.p[i - 1]), Y(p.p[i]) - Y(p.p[i - 1])); PUSH(m, far, a); }
    return (ArmWay){AGAIN(p), far};
}
ArmWay arm_way_by(Mem *m, ArmStops p) {
    V3s l = loft_curve(m, EACH_OF(V3s, q, p, v3(X(q.p), Y(q.p), 0.f)), 10);
    return (ArmWay){EACH_OF(V2s, q, l, v2(X(q), Y(q))), FLOATS(l.n, i, ({ size_t k = least_of(i / 10, p.n - 2); mix(AT(p, k).t, AT(p, k + 1).t, (float)(i - k * 10) / 10.f); }))};
}
V2 arm_on(const ArmWay *w, float t) {
    size_t n = w->at.n; const float *f = w->far.p; float x = AT(w->far, n - 1) * withinf(t, 0.f, 1.f); size_t k = few(PARTED(w->far.n, i, f[i] <= x), 1, n - 1);
    return mix2(AT(w->at, k - 1), AT(w->at, k), withinf((x - f[k - 1]) / mostf(f[k] - f[k - 1], 1e-9f), 0.f, 1.f));
}

// ---- a plate
typedef struct { uint8_t k; float t; } Stop;                                // which stretch of the way, and how far along that
typedef struct { V2 p; float t; } Spot;                                     // a place, and half the thickness there
LIST(Stop, StopList);
LIST(StopList, Bands);
LIST(Spot, Spots);
LIST(Spots, Grid);
static float stretch(const ArmPlate *w, float x, bool up) { float s = -0.f; V2 was = {0}; for (int i = 0; i <= 16; i++) { float t = (float)i / 16.f; V2 p = up ? w->at(w->of, x, t) : w->at(w->of, t, x); if (i) s += hypotf(X(p) - X(was), Y(p) - Y(was)); was = p; } return s; }
static float share_of_side(const ArmSide *s, float l) { return s->is ? leastf(s->wide / mostf(l, 1e-6f), 0.46f) : 0.f; }
static float along(Stop s, float a, float b) { return s.k == 0 ? a * s.t : s.k == 1 ? a + (1.f - a - b) * s.t : 1.f - b + b * s.t; }
static Bands bands(Mem *m, Floats body, bool a, bool b) {
    Bands l = {0};
    if (a) PUSH(m, l, KEPT(StopList, {0, 0.f}, {0, 1.f}));
    PUSH(m, l, EACH_OF(StopList, x, body, (Stop){1, x}));
    if (b) PUSH(m, l, KEPT(StopList, {2, 0.f}, {2, 1.f}));
    return l;
}
static Spot spot_at(const ArmPlate *w, Stop s, Stop q) {
    const ArmSide *side = w->sides;
    float l = stretch(w, along(q, 0.f, 0.f), false), u = along(s, share_of_side(&side[0], l), share_of_side(&side[1], l)), h = stretch(w, u, true), v = along(q, share_of_side(&side[2], h), share_of_side(&side[3], h));
    float full = w->half(w->of, u, v), t = full;
    for (int k = 0; k < 4; k++) {
        if (!side[k].is) continue;
        float far = k < 2 ? l : h, d = k == 0 ? u * l : k == 1 ? (1.f - u) * l : k == 2 ? v * h : (1.f - v) * h, wd = mostf(leastf(side[k].wide, far * 0.46f), 1e-7f), left = side[k].left < 0.f ? mostf(full - side[k].wide, full * 0.4f) : leastf(side[k].left, full);
        t = leastf(t, mix(left, full, withinf(d / wd, 0.f, 1.f)));
    }
    return (Spot){w->at(w->of, u, v), t};
}
static bool ground(const ArmSide *s) { return s->is && s->left >= 0.f && s->left < 0.0003f && s->wide > 0.003f; }
static StopList flattened(Mem *m, Bands l) { StopList a = {0}; EACH(StopList, b, l) for (size_t i = 0; i < b.n; i++) if (!a.n || LAST(a).k != b.p[i].k || LAST(a).t != b.p[i].t) PUSH(m, a, b.p[i]); return a; }
static size_t nearest(StopList s, float x) { size_t is = 0; for (size_t i = 1; i < s.n; i++) if (rank(fabsf(s.p[i].t - x)) < rank(fabsf(s.p[is].t - x))) is = i; return is; }
static size_t nearest_to(V3s l, V3 p) { size_t is = 0; float best = 0.f; for (size_t i = 0; i < l.n; i++) { float d = len(sub(l.p[i], p)); if (!i || rank(d) < rank(best)) { best = d; is = i; } } return is; }

typedef struct { size_t a, b; bool fits; } Stretch;
#define TO(...) to.f(to.of, v3(__VA_ARGS__))
#define ONTO(s) ({ Spot c_ = (s); TO(X(c_.p), side * c_.t, Y(c_.p)); })
/// One of its two faces, from one of its stops to another.
static void face(const ArmPlate *w, ArmBody *o, ArmTo to, StopList su, StopList sv, Grid grid, Stretch cut, float side, ArmKind kind) {
    Mem *m = o->m; V3 none = TO(0.f, 0.f, 0.f), look = sub(TO(0.f, side, 0.f), none), x = sub(TO(-side, 0.f, 0.f), none), up = sub(TO(0.f, 0.f, 1.f), none); size_t n = cut.b - cut.a + 1;
    if (!cut.fits || !(w->leaf > 0.f)) { PATCH(o, ROWS(n, i, EACH_OF(V3s, c, AT(grid, cut.a + i), ONTO(c))), false, kind, cut.fits ? PANELLED(x, up) : FLATLY(x, up), p, look); return; }
    // A pointed one is bounded by a line of its own across the face, with bare steel beyond it. The ends of its band are its points, and its
    // rows there the neighbours' own.
    float e0 = AT(su, cut.a).t, e1 = AT(su, cut.b).t, a = X(w->room), b = Y(w->room);
    Floats split = FLOATS(n, i, ({ float t = su.p[cut.a + i].t, k = withinf((t - a) / (b - a), 0.f, 1.f); t <= e0 + 1e-6f || t >= e1 - 1e-6f ? 0.f : mostf(w->leaf * withinf(ease(k / 0.30f) * powf(1.f - ease((k - 0.45f) / 0.55f), 0.8f), 0.f, 1.f), 0.02f); }));
    PATCH(o, ROWS(n, i, ({ Stop s = su.p[cut.a + i]; float g = split.p[i]; LINE(5, j, ONTO(spot_at(w, s, (Stop){1, g * (float)j / 4.f}))); })), false, kind, PANELLED(x, up), p, look);
    PATCH(o, ROWS(n, i, ({ Stop s = su.p[cut.a + i]; float g = split.p[i]; EACH_OF(V3s, q, sv, ONTO(spot_at(w, s, (Stop){1, g + (1.f - g) * q.t}))); })), false, kind, FLATLY(x, up), p, look);
}

void arm_plate(const ArmPlate *w, ArmBody *o, ArmTo to) {
    Mem *m = o->m; const ArmSide *side = w->sides;
    Bands us = bands(m, w->us, side[0].is, side[1].is), vs = bands(m, w->vs, side[2].is, side[3].is);
    EACH(StopList, su, us) EACH(StopList, sv, vs) {
        int ku = su.p[0].k, kv = sv.p[0].k; bool body = ku == 1 && kv == 1, keen = (ku == 0 && ground(&side[0])) || (ku == 2 && ground(&side[1])) || (kv == 0 && ground(&side[2])) || (kv == 2 && ground(&side[3]));
        Grid grid = MANY_OF(Grid, su.n, i, EACH_OF(Spots, q, sv, spot_at(w, su.p[i], q)));
        ArmKind kind = SOFT(w->kin * 10 + (body ? 1 : ku != 1 ? 2 + ku : 5 + kv));
        // An ornament's room is a panel of its own on the same smooth face.
        Stretch cuts[3] = {{0, su.n - 1, false}}; size_t many = 1;
        if (body && w->has_room) {
            size_t a = nearest(su, X(w->room)), b = nearest(su, Y(w->room));
            if (b > a) { many = 0; FOR(Stretch, c, {0, a, false}, {a, b, true}, {b, su.n - 1, false}) if (c.b > c.a) cuts[many++] = c; }
        }
        SIDES(s) for (size_t c = 0; c < many; c++) face(w, keen ? arm_keen(o) : o, to, su, sv, grid, cuts[c], s, kind);
    }
    // What is left of its thickness, all round.
    StopList u = flattened(m, us), v = flattened(m, vs);
    for (int k = 0; k < 4; k++) {
        if (!side[k].is) continue;
        StopList l = k < 2 ? v : u; Stop end = k == 0 ? AT(u, 0) : k == 1 ? LAST(u) : k == 2 ? AT(v, 0) : LAST(v), in = k == 0 ? AT(u, 1) : k == 1 ? AT(u, u.n - 2) : k == 2 ? AT(v, 1) : AT(v, v.n - 2);
        Spots at = EACH_OF(Spots, q, l, k < 2 ? spot_at(w, end, q) : spot_at(w, q, end)), inner = EACH_OF(Spots, q, l, k < 2 ? spot_at(w, in, q) : spot_at(w, q, in));
        Rows rows = EACH_OF(Rows, q, at, V3S(TO(X(q.p), -q.t, Y(q.p)), TO(X(q.p), q.t, Y(q.p))));
        ArmBody *b = ground(&side[k]) ? arm_keen(o) : o; float was = b->rub; V2 c = {0};
        if (side[k].left >= 0.f) b->rub = 0.6f;
        // Away from the row next to it.
        for (size_t i = 0; i < at.n; i++) c = v2(X(c) + X(at.p[i].p) - X(inner.p[i].p), Y(c) + Y(at.p[i].p) - Y(inner.p[i].p));
        V3 none = TO(0.f, 0.f, 0.f);
        V3s on = EACH_OF(V3s, q, at, TO(X(q.p), 0.f, Y(q.p))), ways = LINE(at.n, i, ({ V2 d = v2(X(at.p[i].p) - X(inner.p[i].p), Y(at.p[i].p) - Y(inner.p[i].p)); if (hypotf(X(d), Y(d)) < 1e-9f) d = c; sub(TO(X(d), 0.f, Y(d)), none); }));
        PATCH(b, rows, false, SOFT(9), STRIPED, p, AT(ways, nearest_to(on, p)));
        b->rub = was;
    }
}
#undef ONTO
#undef TO

V2 arm_between(const ArmWay *held, const ArmWay *edge, const ArmWay *low, const ArmWay *top, float u, float v) {
    V2 h = arm_on(held, v), e = arm_on(edge, v), l = arm_on(low, u), t = arm_on(top, u), c[4] = {arm_on(held, 0.f), arm_on(held, 1.f), arm_on(edge, 0.f), arm_on(edge, 1.f)}, o;
    for (int k = 0; k < 2; k++) o.c[k] = (1.f - u) * h.c[k] + u * e.c[k] + (1.f - v) * l.c[k] + v * t.c[k] - ((1.f - u) * (1.f - v) * c[0].c[k] + (1.f - u) * v * c[1].c[k] + u * (1.f - v) * c[2].c[k] + u * v * c[3].c[k]);
    return o;
}

// ---- a pole
V3 stem_at(const Stem *w, float z, float a, float lift) {
    V2 at = arm_mid(w, z), r = arm_half(w, z); float s = sinf(a), c = cosf(a);
    return v3(X(at) + (X(r) + lift) * signum(c) * powf(fabsf(c), w->round), Y(at) + (Y(r) + lift) * signum(s) * powf(fabsf(s), w->round), z);
}
static float turn_of(size_t i, size_t n) { return ((float)i + 0.5f) / (float)n * FTAU; }
V3s stem_ring(Mem *m, const Stem *s, float z, float lift, size_t n) { return LINE(n, i, stem_at(s, z, turn_of(i, n), lift)); }
void stem_drawn(const Stem *s, ArmBody *o, Floats zs, size_t n, Floats lift) {
    Mem *m = o->m; Rows rows = ROWS(zs.n, j, LINE(n, i, stem_at(s, zs.p[j], turn_of(i, n), AT(lift, j * n + i)))); bool up = LAST(zs) > zs.p[0];
    sheet(o, rows, up, SOFT(0));
    arm_cap(o, rows.p[0], v3(0.f, 0.f, up ? -1.f : 1.f), SOFT(1));
    arm_cap(o, LAST(rows), v3(0.f, 0.f, up ? 1.f : -1.f), SOFT(1));
}
void stem_collar(const Stem *s, ArmBody *o, float z, V2s prof, size_t n, ArmKind kind) {
    Mem *m = o->m; V2 mid = arm_mid(s, z);
    prof = curved(m, prof, n, kind);
    Rows rows = ROWS(prof.n, j, ({ float dz = Y(prof.p[j]), l = X(prof.p[j]); V2 at = arm_mid(s, z + dz); LINE(n, i, ({ V3 p = stem_at(s, z, turn_of(i, n), l); v3(X(p) + (X(at) - X(mid)), Y(p) + (Y(at) - Y(mid)), z + dz); })); }));
    sheet(o, rows, under(prof) > 0.f, kind);
}
void stem_lining(const Stem *s, ArmBody *o, float a, float b, float thick, size_t n) {
    Mem *m = o->m; size_t many = spot(ceilf((b - a) / 0.005f)) + 2;
    Rows rows = ROWS(many + 1, j, ({ float z = withinf(a + (b - a) * ((float)j - 1.f) / (float)(many - 2), a, b), l = j == 0 || j == many ? -0.0004f : thick; LINE(n, i, stem_at(s, z, turn_of(i, n), l)); }));
    sheet(o, rows, true, SOFT(3));
}
void stem_sleeve(const Stem *s, ArmBody *o, float a, float b, float thick, size_t n) {
    float l = b - a, e = leastf(thick * 0.6f, l * 0.12f), r = leastf(thick * 0.55f, l * 0.1f);
    stem_collar(s, o, a, THE(V2s, v2(-0.0004f, 0.f), v2(thick * 0.6f, 0.f), v2(thick + r, e * 0.6f), v2(thick + r, e * 1.6f), v2(thick, e * 2.6f), v2(thick, l - e * 2.6f), v2(thick + r, l - e * 1.6f), v2(thick + r, l - e * 0.6f), v2(thick * 0.6f, l), v2(-0.0004f, l)), n, BY_ANGLE);
}
void stem_bead(const Stem *s, ArmBody *o, float z, float r, size_t n) { Mem *m = o->m; stem_collar(s, o, z, LINE2(7, i, ({ float a = -FPI / 2.f + FPI * (float)i / 6.f; v2(cosf(a) * r * 1.1f - 0.0003f, sinf(a) * r); })), n, SOFT(0)); }
void stem_pearls(const Stem *s, ArmBody *o, float z, float r, size_t many) {
    for (size_t i = 0; i < many; i++) {
        float a = (float)i / (float)many * FTAU; V3 p = stem_at(s, z, a, 0.f), out = sub(stem_at(s, z, a, 0.01f), p);
        // Too small for any row that would not be seen.
        arm_turned(o, add(p, mul(unit(out), -r * 0.2f)), out, AXIS_Z, THE(V2s, v2(r, 0.f), v2(r * 0.90f, r * 0.74f), v2(r * 0.48f, r * 1.14f), v2(0.f, r * 1.26f)), 8, 1.f, SOFT(0));
    }
}
void stem_wound(const Stem *s, ArmBody *o, V2 span, float pitch, size_t per, V2s section, float start, float way) {
    // From a turn before its start to its end, cut off level at both, and pressed flat there.
    Mem *m = o->m; float a = X(span), b = Y(span), turns = (b - a) / pitch + 1.f; size_t n = spot(ceilf(turns * (float)per));
    Rows rows = ROWS(n + 1, i, ({ float t = (float)i / (float)per - 1.f, ang = start + t * FTAU * way; EACH_OF(V3s, q, section, ({ float z = withinf(a + (t + X(q)) * pitch, a, b), k = withinf(leastf(z - a, b - z) / (pitch * 0.25f), 0.f, 1.f); stem_at(s, z, ang, mix(0.0002f + 0.00002f * euclid(t + 1.f, 7.f), Y(q), k)); })); }));
    PATCH(o, rows, false, SOFT(0), STRIPED, p, ({ V2 c = arm_mid(s, Z(p)); v3(X(p) - X(c), Y(p) - Y(c), 0.f); }));
}
void stem_grip(const Stem *s, ArmBody *o, V2 span, Text how, float detail) {
    size_t per = most_of(spot(roundf(20.f * detail)), 8), thin = most_of(spot(roundf(14.f * detail)), 7);
    // A long hold is wound with thicker stuff, as it would be: no more than so many turns.
    #define PITCH(usual, most) mostf(usual, fabsf(Y(span) - X(span)) / (most))
    if (IS(how, "cord")) { float r = PITCH(0.0030f, 56.f) / 2.f; stem_wound(s, o, span, r * 2.f, thin, THE(V2s, v2(0.f, -0.0002f), v2(0.24f, r * 1.05f), v2(0.76f, r * 1.05f), v2(1.f, -0.0002f)), 0.f, 1.f); }
    else if (IS(how, "wire")) { float r = PITCH(0.0021f, 64.f) / 2.6f; stem_wound(s, o, span, r * 2.6f, thin, THE(V2s, v2(0.0f, -0.0002f), v2(0.20f, r * 1.1f), v2(0.46f, r * 1.2f), v2(0.64f, r * 0.4f), v2(0.84f, r * 0.9f), v2(1.f, -0.0002f)), 0.f, 1.f); }
    else { float t = 0.0017f; stem_wound(s, o, span, 0.0195f, per, THE(V2s, v2(0.f, t * 0.2f), v2(0.03f, t * 1.05f), v2(0.10f, t * 1.35f), v2(0.5f, t * 1.12f), v2(0.95f, t * 0.95f), v2(1.06f, t * 0.4f)), 0.7f, 1.f); }
    #undef PITCH
}

V2s arm_oval(Mem *m, float rx, float ry, float round, size_t n) { return LINE2(n, i, ({ float a = turn_of(i, n), s = sinf(a), c = cosf(a); v2(rx * signum(c) * powf(fabsf(c), round), ry * signum(s) * powf(fabsf(s), round)); })); }
V2s arm_boxed(Mem *m, float x, float y, float c) { return V2S(v2(x, -y + c), v2(x, y - c), v2(x - c, y), v2(-x + c, y), v2(-x, y - c), v2(-x, -y + c), v2(-x + c, -y), v2(x - c, -y)); }
V3s arm_line(Mem *m, V3 a, V3 b, size_t n) { return LINE(n + 1, i, lerp(a, b, (float)i / (float)n)); }
