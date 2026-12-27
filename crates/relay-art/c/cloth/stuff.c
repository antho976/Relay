// What goes on a garment and is of a stuff of its own: buttons and their holes, a zip, a belt and its buckle. The second half of
// src/cloth/trim.rs in C.
#include "cloth/make.h"

static const float MOSTF = 3.40282347e38f;

/// A shape made at the origin put where `x`, `y` and `z` point.
Why trim_put(Mem *m, const Mesh *shape, V3 at, V3 x, V3 y, V3 z, Mesh *out) {
    *out = mesh_copy(m, shape);
    for (size_t i = 0; i < out->at.n; i++) { V3 p = AT(out->at, i); AT(out->at, i) = add(at, add(add(mul(x, p.c[0]), mul(y, p.c[1])), mul(z, p.c[2]))); }
    return NULL;
}
/// A solid of its own as one more thing sewn on, of the garment's material. It is cloth to the paint, with no edge and no seam: as anything
/// else it would get the grime of a corner all round it, and look like an eyelet.
Mesh trim_plainly(const TrimSheet *s, const Mesh *mesh) {
    Mem *m = s->m;
    // As src/cloth/trim.rs has it: every three corners in a row are a triangle, though a button's faces have four and more. It scrambles
    // the buttons a shirt has of its own, and is kept until the Rust is put right.
    const Mesh flat = *mesh;
    Tris tris = {0};
    V2s uv = {0};
    float off = s->off + 2.f;
    for (size_t c = 0; c < flat.corners.n / 3 * 3; c++) { V3 p = AT(flat.at, AT(flat.corners, c)); PUSH(m, uv, ((V2){{off + p.c[0], p.c[2]}})); }
    for (size_t t = 0; t + 2 < flat.corners.n; t += 3) PUSH(m, tris, ((Tri){{AT(flat.corners, t), AT(flat.corners, t + 1), AT(flat.corners, t + 2)}}));
    Mesh o = mesh_of_tris(m, flat.at, tris);
    cloth_uv(m, &o, uv);
    cloth_all_faces(m, &o, "wear", 0.f);
    cloth_all_faces(m, &o, "inner", 0.f);
    cloth_all_faces(m, &o, "soft", 1.f);
    cloth_all_faces(m, &o, SEWN, WHOLE);
    cloth_on_it(m, &o, 1);
    return o;
}

// ------------------------------------------------------------------ buttons

typedef struct { Spot at; float high; } High;
LIST(High, Highs);
/// Places down an edge of an open front, the wearer's right or the other, `inn` from it, where its buttons and their holes are.
static Why down(const TrimSheet *s, const RGarmentTrim *t, size_t n, float inn, bool left, Spots *out) {
    static const char NONE[] = "this garment has no front edge for buttons";
    TrimLines all = trim_edges(s);
    if (!all.n || (left && all.n < 2)) return NONE;
    V3s l = AT(all, left ? all.n - 1 : 0);
    float lo = MOSTF, hi = -MOSTF;
    for (size_t i = 0; i < l.n; i++) { lo = leastf(lo, AT(l, i).c[2]); hi = mostf(hi, AT(l, i).c[2]); }
    // A coat is buttoned to a little under the hips, and from where its lapels end.
    float from = t && t->lapels > 0. ? lapel_ends(lo, hi) - 0.012f : hi - 0.025f;
    lo = mostf(lo, hi - 0.62f);
    float step = (from - lo - 0.025f) / (float)(n ? n : 1);
    for (size_t i = 0; i < n; i++) {
        float z = from - step * (float)i;
        V3 p = AT(l, 0);
        for (size_t k = 1; k < l.n; k++) if (rank(fabsf(AT(l, k).c[2] - z)) < rank(fabsf(p.c[2] - z))) p = AT(l, k);
        Spot q;
        if (!trim_nearest(s, v3(p.c[0] + (left ? inn : -inn), p.c[1] - 0.004f, z), &q)) return "no cloth for a button";
        PUSH(s->m, *out, q);
    }
    return NULL;
}
/// Buttonholes in the edge across from a row of buttons: each a slit across the edge, sewn round with thread that stands up. No points when
/// there is no such edge.
Why trim_holes(Mem *m, const RGarmentTrim *t, const TrimOn *l, size_t n, float r, Mesh *out) {
    enum { ROUND = 20, TUBE = 6 };
    *out = (Mesh){0};
    if (!l->wear->open.is) return NULL;
    TrimSheet s = trim_sheet(m, l, TRIM_EDGE);
    float long_ = r * 1.15f, wide_ = 0.0009f, thread = 0.0011f;
    Spots at = {0};
    if (down(&s, t, n, long_ + 0.010f, true, &at)) return NULL;
    V3s p = {0};
    Tris tris = {0};
    for (size_t q = 0; q < at.n; q++) {
        float half;
        V3 z = trim_out(&s, &AT(at, q), &half), y = unit(sub(v3(0.f, 0.f, 1.f), mul(z, z.c[2]))), x = cross(y, z);
        uint32_t from = (uint32_t)p.n;
        for (uint32_t i = 0; i < ROUND; i++) {
            float a = TAUF * ((float)i + 0.5f) / (float)ROUND, end = cosf(a) > 0.f ? long_ : -long_;
            for (uint32_t k = 0; k < TUBE; k++) {
                float b = TAUF * (float)k / (float)TUBE, w = wide_ + thread + thread * cosf(b);
                V3 o = add(mul(x, end + w * cosf(a)), mul(y, w * sinf(a)));
                PUSH(m, p, add(add(AT(at, q).at, o), mul(z, half + 0.0002f + thread * 0.8f * sinf(b))));
                #define ID(i, k) (from + (i) % ROUND * TUBE + (k) % TUBE)
                PUSH(m, tris, ((Tri){{ID(i, k), ID(i + 1, k), ID(i + 1, k + 1)}}));
                PUSH(m, tris, ((Tri){{ID(i, k), ID(i + 1, k + 1), ID(i, k + 1)}}));
                #undef ID
            }
        }
    }
    Mesh o = mesh_of_tris(m, p, tris);
    *out = trim_plainly(&s, &o);
    return NULL;
}
static D2s circle(Mem *m, double x, double y, double r, int n) {
    D2s o = {0};
    for (int i = 0; i < n; i++) { double a = (i + 0.5) / n * TAU; PUSH(m, o, d2(x + r * cos(a), y + r * sin(a))); }
    return o;
}
/// Buttons `r` in radius, each said by its place and the way out there.
static Why sewn_at(Mem *m, TrimStuds at, float r_, unsigned threads, Mesh *out) {
    double r = (double)r_;
    bool large = r > 0.006;
    // A dish with a rounded rim, and in its floor the four holes it is sewn on by. A small one has a floor high above the cloth: with a deep
    // one only its rim is seen, as an eyelet.
    const D2 dish[6] = {{{0., 0.}}, {{r, 0.}}, {{r, r * 0.30}}, {{r * 0.88, r * 0.42}}, {{r * 0.63, r * 0.27}}, {{0., r * 0.27}}}, small[5] = {{{0., 0.}}, {{r * 1.08, 0.}}, {{r * 0.90, r * 0.30}}, {{r * 0.55, r * 0.42}}, {{0., r * 0.46}}};
    D2s prof = {0}, hole[4];
    Ids rim = {0};
    for (int i = 0; i < (large ? 6 : 5); i++) PUSH(m, prof, large ? dish[i] : small[i]);
    if (large) PUSH(m, rim, 2);
    static const double SIDE[4][2] = {{1., 1.}, {-1., 1.}, {-1., -1.}, {1., -1.}};
    for (int i = 0; i < 4; i++) hole[i] = circle(m, SIDE[i][0] * r * 0.21, SIDE[i][1] * r * 0.21, r * 0.13, 5);
    Mesh disc = {0}, floor = {0};
    if (!at.n) return "no buttons";
    PLACED(cloth_lathe(m, prof, 12, rim, threads, &disc));
    if (large) PLACED(cloth_plate(m, circle(m, 0., 0., r * 0.63, 12), hole, 4, r * 0.22, threads, &floor));
    for (size_t i = 0; i < at.n; i++) {
        V3 o = AT(at, i).at, z = AT(at, i).out, x = unit(cross(v3(0.f, 0.f, 1.f), z)), y = cross(z, x);
        // Of a small one the under side is as dark as it is hidden, and in a picture with a few pixels for all of it that is a black ring. Of a
        // large one neither its under side nor the middle of the dish, where the floor with its holes is: there are thirty on a uniform. The
        // holes of a small one are finer than a thread of the cloth.
        for (int part = 0; part < 1 + large; part++) {
            Mesh one;
            Flags keep = {0};
            PLACED(trim_put(m, part ? &floor : &disc, part ? add(o, mul(z, (float)r * 0.05f)) : o, x, y, z, &one));
            for (size_t f = 0; f < faces_of(&one); f++) {
                V3 c = v3(0.f, 0.f, 0.f);
                size_t from = AT(one.from, f), to = AT(one.from, f + 1);
                for (size_t k = from; k < to; k++) c = add(c, sub(AT(one.at, AT(one.corners, k)), o));
                c = mul(c, 1.f / (float)(to - from));
                float mid = len(sub(c, mul(z, dot(c, z)))), way = dot(unit(face_way(&one, f)), z);
                PUSH(m, keep, way > -0.5f && (part ? mid < (float)r * 0.55f : !(large && way > 0.98f && mid < (float)r * 0.6f)));
            }
            one = mesh_keep(m, &one, keep);
            one = mesh_compact(m, &one);
            cloth_joined(m, out, &one);
        }
    }
    return NULL;
}
/// At places of the cloth, each so high above it.
static Why sewn_on(const TrimSheet *s, Highs at, float r, Mesh *out) {
    TrimStuds o = {0};
    for (size_t i = 0; i < at.n; i++) { High p = AT(at, i); float half; V3 z = trim_out(s, &p.at, &half); PUSH(s->m, o, ((TrimStud){add(p.at.at, mul(z, half + p.high - 0.0004f)), z})); }
    return sewn_at(s->m, o, r, s->l->threads, out);
}
Why trim_buttons(const TrimSheet *s, const RGarmentTrim *t, size_t n, float r, Mesh *out) {
    float w = t ? (float)t->placket : 0.f, high = w > 0.f ? mostf(s->l->t, 0.0016f) * 1.1f : 0.f;
    Spots at = {0};
    *out = (Mesh){0};
    // On the wearer's right edge, as far in as the middle of its band.
    if (s->l->wear->open.is) PLACED(down(s, t, n, mostf(w / 2.f, r * 1.8f), false, &at));
    else {
        TrimFront f;
        PLACED(trim_front(s, &f));
        float step = (f.ends[1] - f.ends[0] - 0.06f) / (float)(n ? n : 1);
        for (size_t i = 0; i < n; i++) { Spot p; if (trim_flat(s, f.piece, (V2){{f.u0, f.ends[1] - 0.022f - step * (float)i}}, &p)) PUSH(s->m, at, p); }
    }
    if (!at.n) return "there is no cloth down the front for buttons";
    Highs all = {0};
    for (size_t i = 0; i < at.n; i++) PUSH(s->m, all, ((High){AT(at, i), high}));
    return sewn_on(s, all, r, out);
}
/// All the buttons a coat has when it has any: down its front, in two rows on one that is worn open and has many, down each cuff and one on
/// each pocket's flap. Of any other garment the row down its front.
static Why rows(const TrimSheet *s, const RGarmentTrim *t, size_t n, float r, Mesh *out) {
    Mem *m = s->m;
    PLACED(trim_buttons(s, t, n, r, out));
    if (!t || !(t->lapels > 0.)) return NULL;
    float high = mostf(s->l->t, 0.0016f) * 1.1f;
    Highs at = {0}, small = {0};
    if (t->faced || (n >= 6 && s->l->wear->open.is && s->l->wear->open.v > 0.08)) {
        Spots of = {0};
        PLACED(down(s, t, n, r * 1.8f + 0.028f, true, &of));
        for (size_t i = 0; i < of.n; i++) PUSH(m, at, ((High){AT(of, i), 0.f}));
    }
    TrimBones body = {0};
    PLACED(trim_bones(m, s->l, &body));
    if (t->cuffs > 0.04) {
        TrimLines cuffs = trim_lines(s, "cuff");
        for (size_t i = 0; i < cuffs.n; i++) {
            V3s line = AT(cuffs, i);
            V3 mid = v3(0.f, 0.f, 0.f), hip, elbow, hand;
            for (size_t k = 0; k < line.n; k++) mid = add(mid, AT(line, k));
            mid = mul(mid, 1.f / (float)(line.n ? line.n : 1));
            PLACED(trim_bone(&body, "pelvis", &hip));
            bool left = mid.c[0] > hip.c[0];
            PLACED(trim_bone(&body, left ? "lowerarm_l" : "lowerarm_r", &elbow));
            PLACED(trim_bone(&body, left ? "hand_l" : "hand_r", &hand));
            // Down the outer side of it, behind, where the seam is.
            V3 up = unit(sub(elbow, hand)), side = unit(add(cross(up, v3(0.f, left ? 1.f : -1.f, 0.f)), v3(0.f, 0.9f, 0.f)));
            if (!line.n) continue;
            V3 p = AT(line, 0);
            for (size_t k = 1; k < line.n; k++) if (rank(dot(sub(AT(line, k), mid), side)) >= rank(dot(sub(p, mid), side))) p = AT(line, k);
            size_t many = place((double)withinf(floorf(((float)t->cuffs - 0.02f) / (r * 2.4f)), 2.f, 3.f));
            for (size_t k = 0; k < many; k++) { Spot q; if (trim_nearest(s, add(p, mul(up, (float)t->cuffs * ((float)k + 0.6f) / (float)many)), &q)) PUSH(m, small, ((High){q, high})); }
        }
    }
    if (t->flaps) {
        float size;
        PLACED(trim_size(&body, &size));
        for (size_t i = 0; i < t->pockets.n; i++) for (int side = 0; side < 2; side++) {
            Text name = AT(t->pockets, i);
            if (recipe_is(name, "front")) continue;
            // Where the middle of the pocket is.
            TrimPouch a;
            V3 l, r_;
            PLACED(trim_pouch(s, &body, name, true, t->yoke, &a));
            PLACED(trim_bone(&body, "thigh_l", &l));
            PLACED(trim_bone(&body, "thigh_r", &r_));
            float middle = (l.c[0] + r_.c[0]) / 2.f;
            V3 d = unit(a.way), p = sub(a.p, d);
            Spot q, on;
            if (!trim_hit(s, side ? v3(2.f * middle - p.c[0], p.c[1], p.c[2]) : p, side ? v3(-d.c[0], d.c[1], d.c[2]) : d, &q)) continue;
            V2 up = trim_upright(s, &q);
            float low = a.h / 2.f + (0.012f - 0.055f + 0.018f) * size;
            if (trim_flat(s, AT(s->piece, q.tri), (V2){{q.uv.c[0] + up.c[0] * low, q.uv.c[1] + up.c[1] * low}}, &on)) PUSH(m, small, ((High){on, high * 2.6f + 0.004f * size}));
        }
    }
    if (at.n) PLACED(sewn_on(s, at, r, out));
    // Lapels of another colour are buttoned back.
    if (t->faced) { TrimStuds studs = {0}; PLACED(trim_studs(s, (float)t->lapels, high, &studs)); PLACED(sewn_at(m, studs, r * 0.85f, s->l->threads, out)); }
    if (small.n) PLACED(sewn_on(s, small, mostf(r * 0.78f, 0.0062f), out));
    return NULL;
}

// ------------------------------------------------------------------ a zip

typedef struct { V3 at, out, down; } Tooth;
LIST(Tooth, Teeth);
LIST(Teeth, TeethRows);
static void along(const TrimSheet *s, Spots at, TeethRows *rows_) {
    Teeth o = {0};
    for (size_t i = 0; i < at.n; i++) {
        float half;
        V3 n = trim_out(s, &AT(at, i), &half), d = sub(AT(at, i + 1 < at.n ? i + 1 : at.n - 1).at, AT(at, i ? i - 1 : 0).at);
        PUSH(s->m, o, ((Tooth){add(AT(at, i).at, mul(n, half)), n, unit(d)}));
    }
    if (o.n > 3) PUSH(s->m, *rows_, o);
}
/// Teeth along a line of places, each way across them, and its pull at the top.
static Why zip(const TrimSheet *s, float w, Mesh *out) {
    static const float STEP = 0.0034f;
    Mem *m = s->m;
    TeethRows all = {0};
    bool open = s->l->wear->open.is;
    if (open) {
        TrimLines lines = trim_edges(s);
        for (size_t e = 0; e < lines.n; e++) {
            V3s line = AT(lines, e);
            Floats far = {0};
            float run = 0.f;
            for (size_t i = 0; i < line.n; i++) { if (i) run += len(sub(AT(line, i), AT(line, i - 1))); PUSH(m, far, run); }
            size_t n = place((double)(run / STEP)), k = 0;
            // Just in from the edge, on the cloth.
            Spots at = {0};
            for (size_t i = 0; i < n; i++) {
                float d = (float)i * STEP;
                while (k < far.n && AT(far, k) < d) k++;
                size_t j = k < 1 ? 1 : k > far.n - 1 ? far.n - 1 : k;
                Spot q;
                if (trim_nearest(s, lerp(AT(line, j - 1), AT(line, j), withinf((d - AT(far, j - 1)) / mostf(AT(far, j) - AT(far, j - 1), 1e-9f), 0.f, 1.f)), &q)) PUSH(m, at, q);
            }
            along(s, at, &all);
        }
    } else {
        TrimFront f;
        PLACED(trim_front(s, &f));
        size_t n = place((double)((f.ends[1] - f.ends[0] - 0.02f) / STEP));
        Spots at = {0};
        for (size_t i = 0; i < n; i++) { Spot q; if (trim_flat(s, f.piece, (V2){{f.u0, f.ends[1] - 0.01f - STEP * (float)i}}, &q)) PUSH(m, at, q); }
        along(s, at, &all);
    }
    if (!all.n) return "a zip goes down a front, and this garment has no front edge or neckline to find one by";
    Mesh tooth, one;
    PLACED(cloth_box(m, d3((double)(w * 0.7f), (double)STEP * 0.62, 0.0022), 0.0004, 1, s->l->threads, &tooth));
    for (size_t r = 0; r < all.n; r++) {
        Teeth row = AT(all, r);
        for (size_t i = 0; i < row.n; i++) {
            Tooth t = AT(row, i);
            // Two rows that would close into each other: teeth by turns a little each way across.
            V3 x = unit(cross(t.down, t.out));
            float side = (open ? r == 0 : i % 2 == 0) ? 1.f : -1.f;
            PLACED(trim_put(m, &tooth, add(add(t.at, mul(t.out, 0.0011f)), mul(x, side * w * 0.22f)), x, mul(t.down, -1.f), t.out, &one));
            cloth_joined(m, out, &one);
        }
        // The pull at the top of one, or of the only one.
        if (r) continue;
        Tooth t = AT(row, 0);
        V3 x = unit(cross(t.down, t.out));
        Mesh pull;
        PLACED(cloth_box(m, d3((double)w * 1.5, 0.016, 0.0045), 0.0012, 2, s->l->threads, &pull));
        PLACED(trim_put(m, &pull, add(add(t.at, mul(t.out, 0.003f)), mul(t.down, 0.01f)), x, mul(t.down, -1.f), t.out, &one));
        cloth_joined(m, out, &one);
        PLACED(cloth_box(m, d3((double)w * 0.9, 0.02, 0.0016), 0.0006, 1, s->l->threads, &pull));
        PLACED(trim_put(m, &pull, add(add(t.at, mul(t.out, 0.0062f)), mul(t.down, 0.028f)), x, mul(t.down, -1.f), t.out, &one));
        cloth_joined(m, out, &one);
    }
    return NULL;
}

// ------------------------------------------------------------------ a belt

typedef struct { int32_t c[3]; } Cell;
LIST(Cell, Cells);
static int by_cell(const void *a, const void *b) { const Cell *x = a, *y = b; for (int k = 0; k < 3; k++) if (x->c[k] != y->c[k]) return x->c[k] < y->c[k] ? -1 : 1; return 0; }
static Cell cell_of(V3 p) {
    Cell o;
    for (int k = 0; k < 3; k++) { int64_t w = whole((double)floorf(p.c[k] / 0.03f)); o.c[k] = w > INT32_MAX ? INT32_MAX : w < INT32_MIN ? INT32_MIN : (int32_t)w; }
    return o;
}
/// The way round a garment at the waist, `off` out from it, at three heights: tight, as leather is.
Why trim_waist(const TrimSheet *s, const TrimBones *b, float w, float off, Rounds *out) {
    enum { M = 60 };
    Mem *m = s->m;
    float size, z, tilt;
    V3 l_, r_, hips, spine;
    PLACED(trim_size(b, &size));
    TrimLines waist = trim_lines(s, "waist");
    PLACED(trim_bone(b, "thigh_l", &l_));
    PLACED(trim_bone(b, "thigh_r", &r_));
    hips = mul(add(l_, r_), 0.5f);
    if (!waist.n) {
        if (trim_bone(b, "spine_01", &spine)) spine = v3(hips.c[0], hips.c[1], hips.c[2] + 0.1f * size);
        z = spine.c[2] + 0.03f * size;
        tilt = 0.f;
    } else {
        float sum = -0.f;
        size_t n = 0;
        for (size_t i = 0; i < waist.n; i++) for (size_t k = 0; k < AT(waist, i).n; k++) { sum += AT(AT(waist, i), k).c[2]; n++; }
        z = sum / (float)n - w * 0.5f - 0.004f;
        tilt = 0.06f;
    }
    // A sleeve beside the waist is not in it.
    Flags arm = {0};
    Cells near = {0};
    const ClothPattern *p = s->l->pattern;
    const Mesh *sheet = s->l->sheet;
    ZEROED(m, arm, sheet->at.n);
    for (size_t i = 0; i < p->arms.n; i++) PUSH(m, near, cell_of(thin3(AT(p->at, AT(p->arms, i)))));
    if (near.n) {
        qsort(near.p, near.n, sizeof *near.p, by_cell);
        for (size_t v = 0; v < arm.n; v++) { Cell c = cell_of(AT(sheet->at, v)); AT(arm, v) = bsearch(&c, near.p, near.n, sizeof c, by_cell) != NULL; }
    }
    D2 ring[3][M];
    for (int k = 0; k < 3; k++) {
        float h = ((float)k - 1.f) * w / 2.f;
        D2s pts = {0};
        for (size_t t = 0; t < s->tris.n; t++) {
            Tri v = AT(s->tris, t);
            if (AT(arm, v.v[0]) || AT(arm, v.v[1]) || AT(arm, v.v[2])) continue;
            for (int i = 0; i < 3; i++) {
                V3 a = AT(sheet->at, v.v[i]), e = AT(sheet->at, v.v[(i + 1) % 3]);
                float x = a.c[2] - z - tilt * (a.c[1] - hips.c[1]) - h, y = e.c[2] - z - tilt * (e.c[1] - hips.c[1]) - h, half;
                if ((x > 0.f) == (y > 0.f)) continue;
                V3 c = lerp(a, e, x / (x - y));
                Spot at = trim_place(s, t, c);
                V3 n = trim_out(s, &at, &half);
                c = add(c, mul(n, half));
                PUSH(m, pts, d2((double)c.c[0], (double)c.c[1]));
            }
        }
        if (pts.n < 8) return "there is nothing of the garment at the waist for a belt to go round";
        D2s l = cloth_hull(m, pts), turned_ = {0};
        // Evenly round it, from the middle of its front: from its foremost point a flat belly sends one of the three rounds off sideways.
        double x = (double)hips.c[0], y = 0.;
        size_t from = NOT_ONE;
        for (size_t i = 0; i < l.n; i++) {
            D2 a = AT(l, i), c = AT(l, (i + 1) % l.n);
            if ((a.c[0] > x) == (c.c[0] > x)) continue;
            double d = a.c[1] + (c.c[1] - a.c[1]) * (x - a.c[0]) / (c.c[0] - a.c[0]);
            if (from == NOT_ONE || order64(d, y) < 0) { from = i; y = d; }
        }
        if (from != NOT_ONE) { for (size_t i = 0; i < l.n; i++) PUSH(m, turned_, AT(l, (from + 1 + i) % l.n)); PUSH(m, turned_, d2(x, y)); l = turned_; }
        size_t n = l.n, i = n - 1, steps = 0;
        double long_ = -0., d = 0.;
        for (size_t j = 0; j < n; j++) long_ += hypot2(AT(l, (j + 1) % n), AT(l, j));
        for (int q = 0; q < M; q++) {
            double to = long_ * (double)q / (double)M;
            for (;;) {
                D2 a = AT(l, i), c = AT(l, (i + 1) % n);
                double e = hypot2(c, a);
                if (d + e >= to) { double by = (to - d) / most(e, 1e-12); ring[k][q] = d2(a.c[0] + (c.c[0] - a.c[0]) * by, a.c[1] + (c.c[1] - a.c[1]) * by); break; }
                if (++steps > (n + 2) * M) return "there is nothing of the garment at the waist for a belt to go round";
                d += e;
                i = (i + 1) % n;
            }
        }
        D2 was[M];
        for (int turn = 0; turn < 3; turn++) {
            memcpy(was, ring[k], sizeof was);
            for (int q = 0; q < M; q++) for (int c = 0; c < 2; c++) ring[k][q].c[c] = (was[(q + M - 1) % M].c[c] + 2. * was[q].c[c] + was[(q + 1) % M].c[c]) / 4.;
        }
        // Rounding took it in at the corners: out again until all of the garment is within.
        for (int turn = 0; turn < 2; turn++) {
            memcpy(was, ring[k], sizeof was);
            for (int q = 0; q < M; q++) {
                D2 a = was[(q + M - 1) % M], c = was[(q + 1) % M], e = d2(c.c[0] - a.c[0], c.c[1] - a.c[1]), *at = &ring[k][q];
                double by = most(hypot(e.c[0], e.c[1]), 1e-12), o[2] = {e.c[1] / by, -e.c[0] / by}, past = 0.;
                for (size_t j = 0; j < n; j++) past = most(past, (AT(l, j).c[0] - at->c[0]) * o[0] + (AT(l, j).c[1] - at->c[1]) * o[1]);
                *at = d2(at->c[0] + o[0] * past, at->c[1] + o[1] * past);
            }
        }
    }
    for (int i = 0; i < M; i++) {
        D2 a = ring[1][(i + M - 1) % M], c = ring[1][(i + 1) % M], d = d2(c.c[0] - a.c[0], c.c[1] - a.c[1]);
        double l = most(hypot(d.c[0], d.c[1]), 1e-12);
        float o[2] = {(float)(d.c[1] / l), (float)(-d.c[0] / l)};
        Across3 at;
        for (int k = 0; k < 3; k++) {
            float y = (float)ring[k][i].c[1] + o[1] * off;
            at.at[k] = v3((float)ring[k][i].c[0] + o[0] * off, y, z + ((float)k - 1.f) * w / 2.f + tilt * (y - hips.c[1]));
        }
        PUSH(m, *out, at);
    }
    return NULL;
}
static Why belt(const TrimSheet *s, const TrimBones *b, float w, float t, float over, Mesh *out) {
    Mem *m = s->m;
    Rounds inner = {0}, outer = {0};
    PLACED(trim_waist(s, b, w, over + 0.0005f, &inner));
    PLACED(trim_waist(s, b, w - t * 0.5f, over + 0.0012f + t, &outer));
    // Round its section: up the outside, down the inside.
    size_t n = inner.n;
    V3s at = {0};
    for (size_t i = 0; i < n; i++) { const V3 *a = AT(inner, i).at, *o = AT(outer, i).at; const V3 six[6] = {o[0], o[1], o[2], a[2], a[1], a[0]}; for (int k = 0; k < 6; k++) PUSH(m, at, six[k]); }
    Tris tris = {0};
    V2s uv = {0};
    float run = 0.f;
    const float high[7] = {0.f, w / 2.f, w, w + t, w * 1.5f + t, w * 2.f + t, w * 2.f + 2.f * t};
    static const int CUT[2][3] = {{0, 1, 2}, {0, 2, 3}};
    for (size_t i = 0; i < n; i++) {
        #define ID(i, j) (((i) % n) * 6 + (j) % 6)
        float step = len(sub(AT(at, ID(i + 1, 1)), AT(at, ID(i, 1))));
        for (size_t j = 0; j < 6; j++) {
            const size_t q[4] = {ID(i, j), ID(i + 1, j), ID(i + 1, j + 1), ID(i, j + 1)};
            const V2 u[4] = {{{run, high[j]}}, {{run + step, high[j]}}, {{run + step, high[j + 1]}}, {{run, high[j + 1]}}};
            for (int c = 0; c < 2; c++) {
                Tri v;
                for (int e = 0; e < 3; e++) { v.v[e] = (uint32_t)q[CUT[c][e]]; PUSH(m, uv, u[CUT[c][e]]); }
                PUSH(m, tris, v);
            }
        }
        #undef ID
        run += step;
    }
    *out = mesh_of_tris(m, at, tris);
    cloth_uv(m, out, uv);
    return NULL;
}
static Why buckle(const TrimSheet *s, const TrimBones *body, float w, float over, Mesh *out) {
    Mem *m = s->m;
    Rounds ring = {0};
    PLACED(trim_waist(s, body, w, over + 0.0055f, &ring));
    size_t n = ring.n;
    V3 o = AT(ring, 0).at[1], x = unit(sub(AT(ring, 2).at[1], AT(ring, n - 2).at[1])), z = unit(sub(AT(ring, 0).at[2], AT(ring, 0).at[0])), way = mul(unit(cross(z, x)), -1.f);
    double a = (double)w * 0.62, b = (double)w * 0.5 + 0.005, r = 0.0026, c = r * 2.;
    const D3 round[8] = {{{-a + c, -b, 0.}}, {{a - c, -b, 0.}}, {{a, -b + c, 0.}}, {{a, b - c, 0.}}, {{a - c, b, 0.}}, {{-a + c, b, 0.}}, {{-a, b - c, 0.}}, {{-a, -b + c, 0.}}}, along_[3] = {{{-a, 0., 0.001}}, {{0., 0., 0.0025}}, {{a + 0.002, 0., 0.0022}}};
    D3s pts = {0}, pin = {0};
    for (int i = 0; i < 8; i++) PUSH(m, pts, round[i]);
    for (int i = 0; i < 3; i++) PUSH(m, pin, along_[i]);
    // x along the belt, y up it, out of it the third: seen from the front.
    Mesh frame, prong, one;
    PLACED(cloth_tube(m, pts, r, 8, true, s->l->threads, &frame));
    PLACED(cloth_tube(m, pin, 0.0016, 6, false, s->l->threads, &prong));
    if (!(way.c[1] < 0.f)) way = mul(way, -1.f);
    x = cross(z, way);
    PLACED(trim_put(m, &frame, o, x, z, way, out));
    PLACED(trim_put(m, &prong, o, x, z, way, &one));
    mesh_add(m, out, &one);
    return NULL;
}

/// Buttons, a belt or a buckle for a garment as it lies.
Why trim_extra(Mem *m, const RExtra *e, const RGarmentTrim *t, const TrimOn *l, Mesh *out) {
    TrimSheet s = trim_sheet(m, l, TRIM_EDGE);
    TrimBones body = {0};
    *out = (Mesh){0};
    // Over a band at the waist, and a placket.
    bool waist = false;
    for (size_t i = 0; i < l->pattern->lines.n; i++) waist |= named(AT(l->pattern->lines, i).name, "waist");
    float over = t && (t->placket > 0. || (t->band > 0. && waist)) ? mostf(l->t, 0.0016f) * 1.1f : 0.f;
    switch (e->is) {
        case EXTRA_BUTTONS: return rows(&s, t, e->buttons.n, (float)e->buttons.r, out);
        case EXTRA_ZIP: return zip(&s, (float)e->zip.w, out);
        case EXTRA_BELT: PLACED(trim_bones(m, l, &body)); return belt(&s, &body, (float)e->belt.w, (float)e->belt.t, over, out);
        case EXTRA_BUCKLE: PLACED(trim_bones(m, l, &body)); return buckle(&s, &body, (float)e->buckle.w, over, out);
        case EXTRA_DRESS: return trim_dress(&s, e->dress.what, (float)e->dress.w, t, out);
        case EXTRA_ROW: case EXTRA_RIBBON: case EXTRA_STRAP: break;
    }
    return "this goes on by the cloth's own flat pattern";
}
