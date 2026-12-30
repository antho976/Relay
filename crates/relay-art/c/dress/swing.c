// Things worn that swing as a body moves, before they do: a sheet of few points for one of many, what it lies on, and how a rope runs.
// src/rig/swing.rs in C; swept.c has the rest of it.
#include "dress/in.h"
#include "dress/swing.h"
#include "human/grow.h"

/// Points of the cloth are about this far apart while it swings; how far above the thighs' own joints a raised thigh bulges.
static const float STEP = 0.03f, ABOVE = 0.08f;
/// So far for its length, and twice as far as the others, a lock of hair is told of; and so far it is an error.
static const float WILD[2] = {0.7f, 1.f};
/// How far under the hips a garment that swings hangs by the waist as much as it ever does, and how much that is.
static const float WAIST = 0.15f, BY_WAIST = 0.6f;
/// How far a wall is looked for from a point of cloth (c/cloth/sway.c).
static const float REACH = 0.14f;
/// What is sewn on is no larger than so many square metres, and is so near all over to what it is on.
static const float PATCH = 0.04f, SEWN = 0.007f;

float swing_big(Mem *m, const Figure *f) { float k = motion_scale(f, rig_stands(m, f)); return k > 1.35f ? k : 1.f; }

// ---- a sheet's points about `step` apart, evenly: each stands for those nearest it, and three that meet are a triangle
typedef struct { Ids kept; Tris tris; GoesByList with; } Even;
typedef struct { Ids from; GoesBys to; } Ways;                              // what each point is beside, and how far that is, in the order it was met
static Ways ways_of(Mem *m, V3s at, Tris tris) {
    Ways o = {0};
    Ids room = {0};
    ZEROES(m, o.from, at.n + 1);
    for (size_t t = 0; t < tris.n; t++) for (int k = 0; k < 3; k++) AT(o.from, tris.p[t].v[k] + 1u) += 2;
    for (size_t i = 0; i < at.n; i++) o.from.p[i + 1] += o.from.p[i];
    SIZED(m, o.to, tris.n * 6);
    SIZED(m, room, at.n);
    copy(room.p, o.from.p, at.n * sizeof *room.p);
    for (size_t t = 0; t < tris.n; t++) for (int k = 0; k < 3; k++) {
        uint32_t a = tris.p[t].v[k], b = tris.p[t].v[(k + 1) % 3];
        float d = len(sub(AT(at, a), AT(at, b)));
        AT(o.to, room.p[a]++) = (GoesBy){b, d};
        AT(o.to, room.p[b]++) = (GoesBy){a, d};
    }
    return o;
}
static Even even(Mem *m, V3s at, Tris tris, float step) {
    Mem own;
    mem_open(&own);
    Even o = {0};
    Ways near = ways_of(&own, at, tris);
    Flags rim = {0};
    ZEROES(&own, rim, at.n);
    Book sides = book_of(&own, tris.n * 2);
    for (size_t t = 0; t < tris.n; t++) for (int k = 0; k < 3; k++) { uint32_t *n = book_at(&sides, side_key(tris.p[t].v[k], tris.p[t].v[(k + 1) % 3])); *n = *n == NO_POINT ? 1 : *n + 1; }
    for (size_t t = 0; t < tris.n; t++) for (int k = 0; k < 3; k++) {
        uint32_t a = tris.p[t].v[k], b = tris.p[t].v[(k + 1) % 3];
        if (book_has(&sides, side_key(a, b)) == 1) rim.p[a] = rim.p[b] = 1;
    }
    Floats far = {0};
    Ids of = {0}, todo = {0}, met = {0};
    SIZED(&own, far, at.n);
    SIZED(&own, of, at.n);
    FILL(far, FLT_MAX);
    FILL(of, NO_POINT);
    // Its edge first, so that it keeps its outline.
    for (int edge = 1; edge >= 0; edge--) for (size_t v = 0; v < at.n; v++) {
        if (rim.p[v] != edge || near.from.p[v] == near.from.p[v + 1] || far.p[v] < step * (edge ? 1.f : 0.9f)) continue;
        uint32_t k = (uint32_t)o.kept.n;
        PUSH(m, o.kept, (uint32_t)v);
        far.p[v] = 0.f;
        of.p[v] = k;
        todo.n = 0;
        PUSH(&own, todo, (uint32_t)v);
        for (size_t i = 0; i < todo.n; i++) {
            uint32_t u = todo.p[i];
            for (uint32_t j = near.from.p[u]; j < near.from.p[u + 1]; j++) {
                uint32_t n = near.to.p[j].v;
                float d = far.p[u] + near.to.p[j].by;
                if (d < far.p[n]) { far.p[n] = d; of.p[n] = k; PUSH(&own, todo, n); }
            }
        }
    }
    ZEROES(m, o.with, at.n);
    const float reach = step * 1.7f;
    FILL(far, FLT_MAX);
    for (size_t k = 0; k < o.kept.n; k++) {
        uint32_t v = o.kept.p[k];
        todo.n = met.n = 0;
        PUSH(&own, todo, v);
        PUSH(&own, met, v);
        far.p[v] = 0.f;
        for (size_t i = 0; i < todo.n; i++) {
            uint32_t u = todo.p[i];
            for (uint32_t j = near.from.p[u]; j < near.from.p[u + 1]; j++) {
                uint32_t n = near.to.p[j].v;
                float d = far.p[u] + near.to.p[j].by;
                if (d < far.p[n] && d < reach) {
                    if (far.p[n] == FLT_MAX) PUSH(&own, met, n);
                    far.p[n] = d;
                    PUSH(&own, todo, n);
                }
            }
        }
        for (size_t i = 0; i < met.n; i++) { float x = 1.f - far.p[met.p[i]] / reach; PUSH(m, o.with.p[met.p[i]], (GoesBy){(uint32_t)k, x * x}); far.p[met.p[i]] = FLT_MAX; }
    }
    for (size_t v = 0; v < at.n; v++) {
        GoesBys *w = &o.with.p[v];
        float s = -0.f;
        for (size_t i = 0; i < w->n; i++) s += w->p[i].by;
        s = mostf(s, 1e-9f);
        for (size_t i = 0; i < w->n; i++) w->p[i].by /= s;
    }
    Threes seen = threes_of(&own, o.kept.n * 2);
    for (size_t t = 0; t < tris.n; t++) {
        uint32_t f[3], s[3];
        for (int k = 0; k < 3; k++) f[k] = s[k] = of.p[tris.p[t].v[k]];
        if (f[0] == f[1] || f[1] == f[2] || f[2] == f[0]) continue;
        qsort(s, 3, sizeof *s, by_id_);
        bool is_new;
        threes_at(&seen, s[0], s[1], s[2], &is_new);
        if (is_new) PUSH(m, o.tris, (Tri){{f[0], f[1], f[2]}});
    }
    mem_close(&own);
    return o;
}

// ---- what a body is to something that swings on it
/// Those of its parts put on it (by the `loose` layer) that are no wall to this cloth left out. False: it is `under` as it is.
static bool nearer(Mem *m, Mem *own, const Figure *under, Ids of, V3s cloth, Floats free_, Tris over, unsigned threads, Figure *out) {
    Tris tris = dress_tris(own, &under->mesh);
    uint32_t top = 0;
    for (size_t i = 0; i < of.n; i++) top = high_of(top, of.p[i]);
    Flags near = {0};
    ZEROES(own, near, (size_t)top + 1);
    near.p[0] = 1;
    for (size_t t = 0; t < tris.n && t < of.n; t++) {
        uint8_t *is = &AT(near, of.p[t]);
        for (int c = 0; c < 3 && !*is; c++) {
            V3 p = AT(under->mesh.at, tris.p[t].v[c]);
            for (size_t i = 0; i < cloth.n && !*is; i++) *is = len(sub(p, cloth.p[i])) < AT(free_, i) * 0.5f + REACH;
        }
    }
    if (over.n) {
        Flags bare = {0};
        SIZED(own, bare, of.n);
        for (size_t t = 0; t < of.n; t++) bare.p[t] = of.p[t] == 0;
        Figure body = dress_part(own, under, bare);
        Bvh tree = tree_of(own, cloth, swing_outward(own, cloth, over, &body.mesh, threads), threads);
        Ids in = {0}, outs = {0};
        ZEROES(own, in, near.n);
        ZEROES(own, outs, near.n);
        for (size_t t = 0; t < of.n; t++) {
            uint32_t k = of.p[t];
            if (!k || !near.p[k]) continue;
            Tri3 c = tri_at(under->mesh.at, AT(tris, t));
            V3 p = mul(add(add(add(v3(0.f, 0.f, 0.f), c.p[0]), c.p[1]), c.p[2]), 1.f / 3.f);
            Near n;
            if (!bvh_nearest(&tree, p, 0.6f, &n)) continue;
            if (dot(sub(p, n.at), side_out(&tree.tris.p[n.tri])) > 0.f) outs.p[k]++; else in.p[k]++;
        }
        for (size_t k = 0; k < near.n; k++) near.p[k] &= outs.p[k] <= in.p[k];
    }
    bool all = true;
    for (size_t k = 0; k < near.n; k++) all &= near.p[k];
    if (all) return false;
    Flags keep = {0};
    SIZED(own, keep, of.n);
    for (size_t t = 0; t < of.n; t++) keep.p[t] = near.p[of.p[t]];
    *out = dress_part(m, under, keep);
    return true;
}
static uint32_t root_of(Ids of, uint32_t v) { while (of.p[v] != v) { of.p[v] = of.p[of.p[v]]; v = of.p[v]; } return v; }
/// What is sewn flat onto something larger, a pocket or its flap, left out. The cloth lies on what it is sewn to; of the two a hand's breadth
/// apart from the seam it would be in between, driven out through the one and back by the other, a point here and not the next one there.
/// False: there is none of it.
static bool unpatched(Mem *own, const Figure *under, unsigned threads, Figure *out) {
    const Tris tris = dress_tris(own, &under->mesh);
    const V3s at = under->mesh.at;
    // Points on the edge of a picture are there twice: one place, one point.
    Ids of = {0}, first = {0};
    SIZED(own, of, at.n);
    Threes places = threes_of(own, at.n);
    for (size_t v = 0; v < at.n; v++) {
        uint32_t w[3];
        bool is_new;
        memcpy(w, &at.p[v], sizeof w);
        const uint32_t s = threes_at(&places, w[0], w[1], w[2], &is_new);
        if (is_new) PUSH(own, first, (uint32_t)v);
        of.p[v] = AT(first, s);
    }
    for (size_t t = 0; t < tris.n; t++) for (int k = 0; k < 2; k++) {
        const uint32_t a = root_of(of, tris.p[t].v[k]), b = root_of(of, tris.p[t].v[k + 1]);
        of.p[high_of(a, b)] = a < b ? a : b;
    }
    Floats wide_ = {0};
    Flags flat = {0}, keep = {0};
    ZEROES(own, wide_, at.n);
    SIZED(own, flat, at.n);
    SIZED(own, keep, tris.n);
    for (size_t t = 0; t < tris.n; t++) { const Tri3 c = tri_at(at, tris.p[t]); wide_.p[root_of(of, tris.p[t].v[0])] += len(side_out(&c)) * 0.5f; }
    Tris large = {0};
    for (size_t v = 0; v < at.n; v++) flat.p[v] = wide_.p[v] < PATCH;
    for (size_t t = 0; t < tris.n; t++) if (!flat.p[root_of(of, tris.p[t].v[0])]) PUSH(own, large, tris.p[t]);
    if (!large.n || large.n == tris.n) return false;
    const Bvh tree = tree_of(own, at, large, threads);
    for (size_t t = 0; t < tris.n; t++) {
        uint8_t *is = &flat.p[root_of(of, tris.p[t].v[0])];
        for (int k = 0; k < 3 && *is; k++) { Near n; *is = bvh_nearest(&tree, at.p[tris.p[t].v[k]], SEWN, &n); }
    }
    bool any = false;
    for (size_t t = 0; t < tris.n; t++) any |= !(keep.p[t] = !flat.p[root_of(of, tris.p[t].v[0])]);
    if (any) *out = dress_part(own, under, keep);
    return any;
}
Figure swing_wall(Mem *m, const Figure *under, const Figure *f, SwingArms arms, V3s cloth, Floats free_, Tris over, unsigned threads) {
    Mem own;
    mem_open(&own);
    Figure less, out = {0};
    const Layer *loose = mesh_layer(&under->mesh, "loose");
    if (loose && loose->data.kind == OF_U32 && nearer(&own, &own, under, loose->data.u32, cloth, free_, over, threads, &less)) under = &less;
    Figure plain_;
    if (unpatched(&own, under, threads, &plain_)) under = &plain_;
    Words names = moved_plains(&own, f);
    Flags arm = cloth_arm_bones(&own, f, names);
    if (arms != ARM_NONE) for (size_t j = 0; j < arm.n; j++) arm.p[j] &= arms == ARM_UPPER && !begins(names.p[j], "upperarm");
    Tris tris = dress_tris(&own, &under->mesh), seen_ = dress_seen(&own, under, threads);
    Threes seen = threes_among(&own, seen_);
    Flags keep = {0};
    SIZED(&own, keep, tris.n);
    for (size_t t = 0; t < tris.n; t++) keep.p[t] = threes_have(&seen, tris.p[t]);
    // Plates are thin and lie over each other: cloth between an inner side and an outer one is pushed by both, and a cape climbs up her
    // neck. So one skin round all of it, which goes as they go.
    Ids plate = dress_layer(&under->mesh, "plate");
    bool plated = false;
    for (size_t i = 0; i < plate.n; i++) plated |= plate.p[i] > 0;
    if (plated) {
        Figure shown = dress_part(&own, under, keep);
        Mesh cut = mesh_triangulate(&own, &shown.mesh), round;
        if (!cloth_wrapped(&own, &cut, 0., NULL, NULL, threads, &round)) {
            Ats everyone = {0};
            SIZED(&own, everyone, f->joints.n);
            for (size_t j = 0; j < everyone.n; j++) everyone.p[j] = j;
            SharesList w = grow_copied(&own, round.at, &shown, everyone, (Flags){0}, threads);
            Figure one = {.mesh = round, .joints = under->joints};
            SIZED(&own, one.skin, w.n);
            for (size_t i = 0; i < w.n; i++) one.skin.p[i] = rig_hang_on(w.p[i], 4);
            out = swing_wall(m, &one, f, arms, cloth, free_, over, threads);
            mem_close(&own);
            return out;
        }
    }
    for (size_t t = 0; t < tris.n; t++) {
        if (!keep.p[t]) continue;
        float s = -0.f;
        for (int c = 0; c < 3; c++) {
            const Hang *h = &AT(under->skin, tris.p[t].v[c]);
            float x = -0.f;
            for (int k = 0; k < HANGS; k++) if (AT(arm, h->c[k].bone)) x += h->c[k].by;
            s += x;
        }
        keep.p[t] = s < 1.5f;
    }
    Figure part = dress_part(&own, under, keep);
    Figure plain = {.mesh = mesh_of_tris(&own, part.mesh.at, dress_tris(&own, &part.mesh)), .skin = part.skin};
    if (faces_of(&plain.mesh) > 9000) {
        Why why;
        Figure fewer;
        if (dress_fewer(&own, &plain, (Clips){0}, 9000, threads, &fewer, &why)) plain = fewer;
    }
    out.mesh = mesh_copy(m, &plain.mesh);
    out.skin = SAME_OF(m, plain.skin);
    mem_close(&own);
    return out;
}

/// A mesh whose sides below `under` are no longer than `most_`: what lies flat at rest is made of few large triangles, and those would show as it folds.
Mesh swing_finer(Mem *m, const Mesh *mesh, float most_, float under, unsigned threads) {
    Mesh is = mesh_triangulate(m, mesh);
    LIST(Edge, Between);
    for (int turn = 0; turn < 6; turn++) {
        EdgeMap e = edges_of(m, &is, threads);
        Ids new_ = {0}, of = {0}, first = {0};
        V3s at = COPY_OF(m, is.at);
        SIZED(m, new_, e.ends.n);
        Edges cut = {0};
        for (size_t i = 0; i < e.ends.n; i++) {
            Edge v = e.ends.p[i];
            V3 a = AT(is.at, v.v[0]), b = AT(is.at, v.v[1]);
            new_.p[i] = NO_POINT;
            if (len(sub(a, b)) > most_ && leastf(a.c[2], b.c[2]) < under) { new_.p[i] = (uint32_t)at.n; PUSH(m, at, lerp(a, b, 0.5f)); PUSH(m, cut, v); }
        }
        if (!cut.n) break;
        Tris tris = {0};
        Between from = {0};                                                 // each new corner by the two old ones it is between, the same twice when it is one of them
        for (size_t f = 0; f < faces_of(&is); f++) {
            uint32_t o = (uint32_t)f * 3;
            struct { uint32_t v; Edge of; } round[6];                       // the corners round the triangle with those put in between them
            int n = 0, mid = -1;
            for (uint32_t k = 0; k < 3; k++) {
                round[n].v = AT(is.corners, o + k); round[n].of = (Edge){{o + k, o + k}}; n++;
                uint32_t x = AT(new_, AT(e.corner_edge, o + k));
                if (x != NO_POINT) { if (mid < 0) mid = n; round[n].v = x; round[n].of = (Edge){{o + k, o + (k + 1) % 3}}; n++; }
            }
            int sets[4][3], many = 0;
#define SET(a, b, c) do { sets[many][0] = (a); sets[many][1] = (b); sets[many][2] = (c); many++; } while (0)
            if (n == 3) SET(0, 1, 2);
            else if (n == 6) { SET(0, 1, 5); SET(1, 2, 3); SET(3, 4, 5); SET(1, 3, 5); }
            else if (n == 4) { SET(mid, (mid + 1) % 4, (mid + 2) % 4); SET(mid, (mid + 2) % 4, (mid + 3) % 4); }      // one side cut: from there to the corner across
            else {                                                          // two: the corner between them, and the rest across its shorter way
                int c = 0;
                for (int i = 0; i < 5; i++) {
                    Edge x = round[(i + 1) % 5].of, y = round[(i + 4) % 5].of;
                    if (round[i].of.v[0] == round[i].of.v[1] && x.v[0] != x.v[1] && y.v[0] != y.v[1]) { c = i; break; }
                }
                V3 p[5];
                for (int k = 0; k < 5; k++) p[k] = AT(at, round[(c + k) % 5].v);
#define I(k) ((c + (k)) % 5)
                SET(I(0), I(1), I(4));
                if (len(sub(p[1], p[3])) < len(sub(p[4], p[2]))) { SET(I(1), I(2), I(3)); SET(I(1), I(3), I(4)); } else { SET(I(1), I(2), I(4)); SET(I(2), I(3), I(4)); }
#undef I
            }
#undef SET
            for (int s = 0; s < many; s++) {
                Tri t;
                for (int k = 0; k < 3; k++) { t.v[k] = round[sets[s][k]].v; PUSH(m, from, round[sets[s][k]].of); PUSH(m, first, round[sets[s][k]].of.v[0]); }
                PUSH(m, tris, t);
                PUSH(m, of, (uint32_t)f);
            }
        }
        Mesh o = mesh_of_tris(m, at, tris);
        for (size_t i = 0; i < is.layers.n; i++) {
            const Layer *l = &is.layers.p[i];
            Data d;
            if (l->by == BY_FACE) d = data_pick(m, &l->data, of);
            else if (l->by == BY_CORNER && l->data.kind == OF_V2) {
                d = (Data){.kind = OF_V2};
                d.v2 = (V2s){0};
                SIZED(m, d.v2, from.n);
                for (size_t k = 0; k < from.n; k++) { V2 a = AT(l->data.v2, from.p[k].v[0]), b = AT(l->data.v2, from.p[k].v[1]); d.v2.p[k] = (V2){{(a.c[0] + b.c[0]) / 2.f, (a.c[1] + b.c[1]) / 2.f}}; }
            } else if (l->by == BY_CORNER) d = data_pick(m, &l->data, first);
            else if (l->by == BY_POINT && l->data.kind == OF_F32) {
                d = (Data){.kind = OF_F32};
                d.f32 = COPY_OF(m, l->data.f32);
                for (size_t k = 0; k < cut.n; k++) PUSH(m, d.f32, leastf(AT(l->data.f32, cut.p[k].v[0]), AT(l->data.f32, cut.p[k].v[1])));
            } else continue;
            mesh_set(m, &o, l->name, l->by, &d);
        }
        is = o;
    }
    return is;
}

/// How high a garment starts to hang free: at the hips.
float swing_hips(Mem *m, const DressSewn *sewn, const Figure *f, V3 *middle) {
    Pose g = rig_stands(m, f);
    Words names = moved_plains(m, f);
    size_t l = moved_find(names, "thigh_l"), r = moved_find(names, "thigh_r");
    if (l != NO_BONE && r != NO_BONE) {
        V3 a = AT(g, l).t, b = AT(g, r).t;
        *middle = mul(add(a, b), 0.5f);
        return (a.c[2] + b.c[2]) / 2.f + ABOVE * swing_big(m, f);
    }
    float low = FLT_MAX, high = -FLT_MAX;
    V3 sum = v3(0.f, 0.f, 0.f);
    size_t n = 0;
    for (size_t i = 0; i < sewn->at.n; i++) {
        if (AT(sewn->arm, i)) continue;
        V3 p = sewn->at.p[i];
        low = leastf(low, p.c[2]);
        high = mostf(high, p.c[2]);
        sum = add(sum, p);
        n++;
    }
    *middle = mul(sum, 1.f / (float)(n ? n : 1));
    return high - (high - low) * 0.3f;
}
/// Where round it each point of a garment is, followed along the cloth from its back: of one open at the front the two edges are then its two
/// ends, however they hang over each other. And whether it is open.
static bool opened(Mem *own, V2s place, Tris tris, Floats free_) {
    IdsList near = dress_round(own, tris, place.n);
    size_t first = NO_BONE;
    for (size_t i = 0; i < place.n; i++) if (free_.p[i] > 0.f && (first == NO_BONE || rank(fabsf(place.p[i].c[0] - 0.5f)) < rank(fabsf(place.p[first].c[0] - 0.5f)))) first = i;
    if (first == NO_BONE) return false;
    Flags met = {0};
    Ids todo = {0};
    ZEROES(own, met, place.n);
    met.p[first] = 1;
    PUSH(own, todo, (uint32_t)first);
    for (size_t t = 0; t < todo.n; t++) {
        uint32_t i = todo.p[t];
        for (size_t k = 0; k < near.p[i].n; k++) {
            uint32_t n = near.p[i].p[k];
            if (!(AT(free_, n) > 0.f) || AT(met, n)) continue;
            met.p[n] = 1;
            place.p[n].c[0] += roundf(place.p[i].c[0] - place.p[n].c[0]);
            PUSH(own, todo, n);
        }
    }
    bool shut = false;
    for (size_t t = 0; t < tris.n && !shut; t++) for (int k = 0; k < 3; k++) {
        uint32_t a = tris.p[t].v[k], b = tris.p[t].v[(k + 1) % 3];
        shut |= AT(free_, a) > 0.f && AT(free_, b) > 0.f && fabsf(AT(place, a).c[0] - AT(place, b).c[0]) > 0.5f;
    }
    if (shut) for (size_t i = 0; i < place.n; i++) place.p[i].c[0] = remf(place.p[i].c[0], 1.f);
    return !shut;
}

/// Cloth sewn in folds as the sheet they stand on; the sheet's points are few enough as they are.
static DressSewn few(Mem *m, const DressSewn *s) {
    const ClothRide *r = s->ride;
    DressSewn o = {.at = r->at, .tris = r->tris, .held = r->held, .stuff = s->stuff, .fabric = s->fabric, .t = s->t};
    SIZED(m, o.arm, r->at.n);
    FILL(o.arm, r->arm);
    return o;
}
static Even folds(Mem *m, const ClothRide *r, unsigned threads) {
    Even o = {.tris = COPY_OF(m, r->tris)};
    SIZED(m, o.kept, r->at.n);
    for (size_t i = 0; i < o.kept.n; i++) o.kept.p[i] = (uint32_t)i;
    RideWith w = cloth_ride_with(m, r, threads);
    ZEROES(m, o.with, w.n);
    for (size_t i = 0; i < w.n; i++) for (size_t k = 0; k < w.p[i].n; k++) PUSH(m, o.with.p[i], (GoesBy){w.p[i].c[k].v, w.p[i].c[k].by});
    return o;
}
/// Whether it goes as a garment does, round the body and free from the hips down; what was sewn on a line anywhere else hangs from that.
bool swing_falls(Mem *m, const DressSewn *s, const Figure *f) {
    const ClothRide *r = s->ride;
    if (!r) return true;
    DressSewn few_ = few(m, s);
    float top = -FLT_MAX, low = FLT_MAX, mid = -0.f;
    for (size_t i = 0; i < r->held.n; i++) { V3 p = AT(r->at, r->held.p[i]); top = mostf(top, p.c[2]); mid += p.c[0]; }
    for (size_t i = 0; i < r->at.n; i++) low = leastf(low, r->at.p[i].c[2]);
    V3 middle;
    float from = swing_hips(m, &few_, f, &middle);
    mid /= (float)(r->held.n ? r->held.n : 1);
    return r->round && !r->arm && fabsf(mid - middle.c[0]) < 0.03f && top > from - 0.02f && from - low > (ABOVE + 0.08f) * swing_big(m, f);
}
static inline void also(Mem *m, Shares *to, Share x) { share_more(m, to, x.bone, x.by); }
static bool in_band(const DressSewn *s, uint32_t v, float from, float wide_, float k) { float z = AT(s->at, v).c[2]; return !AT(s->arm, v) && z >= from && z < from + wide_ * k; }

/// A garment, by the sheet it fell as and its points' weights. What is under the hips swings.
Why swing_garment(Mem *m, const char *name, RSwing swing, const RFabric *fabric, const DressSewn *sewn, const SharesList *w, const Figure *under, const Figure *still, const Figure *f, unsigned threads, struct Sway *out) {
    Mem own;
    mem_open(&own);
    const DressSewn *all = sewn;
    DressSewn few_;
    if (sewn->ride) { few_ = few(&own, sewn); sewn = &few_; }
    Why bad = NULL;
    V3 middle;
    const float from = swing_hips(&own, sewn, f, &middle), k = swing_big(&own, f);
    if (!strcmp(name, "trousers") || !strcmp(name, "shorts")) { bad = cloth_why(m, "%s go with the legs in them: nothing of them hangs free to swing", name); goto done; }
    float low = FLT_MAX;
    for (size_t i = 0; i < sewn->at.n; i++) if (!AT(sewn->arm, i)) low = leastf(low, sewn->at.p[i].c[2]);
    const float deep = from - low;
    if (deep < (ABOVE + 0.08f) * k) { bad = cloth_why(m, "the %s ends at the hips: nothing of it hangs free to swing", name); goto done; }
    Even e = all->ride ? folds(m, all->ride, threads) : even(m, sewn->at, sewn->tris, STEP * k);
    *out = (struct Sway){.name = name, .swing = swing};
    SwingSheet *s = &out->s;
    *s = (SwingSheet){.fabric = *fabric, .whole = mesh_of_tris(m, all->at, all->tris), .thick = sewn->t, .with = e.with, .round = true, .folded = all->ride != NULL};
    const size_t n = e.kept.n;
    V3s pts = {0};
    SIZED(&own, pts, n);
    SIZED(m, s->free, n);
    SIZED(m, s->place, n);
    for (size_t i = 0; i < n; i++) {
        uint32_t v = e.kept.p[i];
        V3 p = pts.p[i] = AT(sewn->at, v);
        float d = mostf(from - p.c[2], 0.f);
        s->free.p[i] = AT(sewn->arm, v) || d <= 0.f ? 0.f : 1e-4f + mostf(d - ABOVE * k + 0.02f * k, 0.f) * 0.8f * (float)swing.amount;
        s->place.p[i] = (V2){{remf(atan2f(p.c[0] - middle.c[0], middle.c[1] - p.c[1]) / 6.28318530717958647692528676655900577f, 1.f), withinf((from - p.c[2]) / deep, 0.f, 1.f)}};
    }
    s->open = opened(&own, s->place, e.tris, s->free);
    float broad = 0.f, many = 0.f;
    for (size_t i = 0; i < n; i++) if (s->free.p[i] > 0.f) { broad += hypotf(pts.p[i].c[0] - middle.c[0], pts.p[i].c[1] - middle.c[1]); many += 1.f; }
    // Where it would hang stiffly: by the waist, more so further down. By its own weights alone, which follow the legs as trousers do, the back
    // of a skirt would be taken forward through the body by the leg that steps forward; the legs push it where they go. The waist is the band
    // just over the hips: the sleeves and the shoulders are held too, and a skirt that hung by those went with the hands.
    static const float BANDS[3] = {0.06f, 0.15f, FLT_MAX};
    float wide_ = FLT_MAX;
    for (int b = 0; b < 3; b++) {
        bool any = false;
        for (size_t i = 0; i < n && !any; i++) any = in_band(sewn, e.kept.p[i], from, BANDS[b], k);
        if (any) { wide_ = BANDS[b]; break; }
    }
    Shares waist = {0};
    for (size_t i = 0; i < n; i++) if (in_band(sewn, e.kept.p[i], from, wide_, k)) { const Shares *x = &AT(*w, e.kept.p[i]); for (size_t j = 0; j < x->n; j++) also(&own, &waist, x->p[j]); }
    const float sum = mostf(shares_sum(&waist), 1e-9f);
    s->sheet = (Figure){.mesh = mesh_of_tris(m, pts, e.tris)};
    SIZED(m, s->sheet.skin, n);
    for (size_t i = 0; i < n; i++) {
        uint32_t v = e.kept.p[i];
        Shares x = COPY_OF(&own, AT(*w, v));
        float by = withinf((from - AT(sewn->at, v).c[2]) / (WAIST * k), 0.f, 1.f) * BY_WAIST;
        if (by <= 0.f || !waist.n || AT(sewn->arm, v)) { s->sheet.skin.p[i] = rig_hang(x); continue; }
        for (size_t j = 0; j < x.n; j++) x.p[j].by = x.p[j].by * (1.f - by);
        for (size_t j = 0; j < waist.n; j++) also(&own, &x, (Share){waist.p[j].bone, waist.p[j].by / sum * by});
        s->sheet.skin.p[i] = rig_hang_on(x, 4);
    }
    s->size[0] = deep;
    s->size[1] = broad / mostf(many, 1.f) * 6.28318530717958647692528676655900577f;
    out->wall = swing_wall(m, faces_of(&still->mesh) ? still : under, f, ARM_NONE, pts, s->free, e.tris, threads);
done:
    mem_close(&own);
    return bad;
}

/// A cloth held at its pins by a bone, or by the body under them: a cape, a banner, an apron.
Why swing_hung(Mem *m, const char *name, RSwing swing, const RFabric *fabric, const DressSewn *p, const SharesList *w, const Figure *under, const Figure *f, unsigned threads, struct Sway *out) {
    Mem own;
    mem_open(&own);
    const DressSewn *all = p;
    DressSewn few_;
    if (p->ride) { few_ = few(&own, p); p = &few_; }
    Why bad = NULL;
    if (!p->held.n) { bad = "cloth swings from where it is pinned: give it pin=\"top\""; goto done; }
    Even e = all->ride ? folds(m, all->ride, threads) : even(m, p->at, p->tris, STEP * swing_big(&own, f));
    const size_t n = e.kept.n;
    if (!n) { bad = "it is held all over, so nothing of it hangs free to swing: pin one side of it only (pin=\"top\"), or leave out swing="; goto done; }
    // Where it is held stays held: the nearest that were kept.
    Ids held = {0};
    for (size_t h = 0; h < p->held.n; h++) {
        V3 at = AT(p->at, p->held.p[h]);
        size_t best = 0;
        float d = len(sub(AT(p->at, e.kept.p[0]), at));
        for (size_t i = 1; i < n; i++) { float x = len(sub(AT(p->at, e.kept.p[i]), at)); if (rank(x) < rank(d)) { d = x; best = i; } }
        PUSH(&own, held, (uint32_t)best);
    }
    id_set(&held);
    if (p->held.n == 1 && held.n == 1) AT(e.kept, held.p[0]) = p->held.p[0];
    V3s pts = {0};
    SIZED(&own, pts, n);
    for (size_t i = 0; i < n; i++) pts.p[i] = AT(p->at, e.kept.p[i]);
    // How far along the cloth each is from there.
    Floats far = {0};
    SIZED(&own, far, n);
    FILL(far, FLT_MAX);
    for (size_t i = 0; i < held.n; i++) AT(far, held.p[i]) = 0.f;
    for (int turn = 0; turn < 200; turn++) {
        bool any = false;
        for (size_t t = 0; t < e.tris.n; t++) for (int k = 0; k < 3; k++) {
            uint32_t a = e.tris.p[t].v[k], b = e.tris.p[t].v[(k + 1) % 3];
            float d = len(sub(AT(pts, a), AT(pts, b)));
            if (AT(far, a) + d < AT(far, b) - 1e-6f) { far.p[b] = far.p[a] + d; any = true; }
            if (far.p[b] + d < far.p[a] - 1e-6f) { far.p[a] = far.p[b] + d; any = true; }
        }
        if (!any) break;
    }
    float long_ = 0.01f;
    for (size_t i = 0; i < n; i++) if (far.p[i] < FLT_MAX) long_ = mostf(long_, far.p[i]);
    uint32_t ends[2] = {held.p[0], held.p[0]};
    int32_t best = INT32_MIN;
    for (size_t a = 0; a < held.n; a++) for (size_t b = 0; b < held.n; b++) { int32_t d = rank(len(sub(pts.p[held.p[a]], pts.p[held.p[b]]))); if (d >= best) { best = d; ends[0] = held.p[a]; ends[1] = held.p[b]; } }
    V3 o = pts.p[ends[0]], across = sub(pts.p[ends[1]], pts.p[ends[0]]), way = unit(across);
    float lo = FLT_MAX, hi = -FLT_MAX;
    for (size_t i = 0; i < n; i++) { float x = dot(sub(pts.p[i], o), way); lo = leastf(lo, x); hi = mostf(hi, x); }
    const bool point = len(across) < 0.02f;
    *out = (struct Sway){.name = name, .swing = swing};
    SwingSheet *s = &out->s;
    *s = (SwingSheet){.fabric = *fabric, .whole = mesh_of_tris(m, all->at, all->tris), .thick = p->t, .with = e.with, .open = true, .size = {long_, point ? 0.f : hi - lo}, .folded = all->ride != NULL};
    SIZED(m, s->place, n);
    SIZED(m, s->free, n);
    bool any = false;
    for (size_t i = 0; i < n; i++) {
        s->place.p[i] = (V2){{point ? 0.5f : (dot(sub(pts.p[i], o), way) - lo) / mostf(hi - lo, 1e-3f), leastf(far.p[i] / long_, 1.f)}};
        s->free.p[i] = far.p[i] == FLT_MAX ? 0.f : far.p[i] * 1.33f * (float)most(swing.amount, 0.5);
        any |= !(s->free.p[i] <= 0.f);
    }
    if (!any) { bad = "it is held all over, so nothing of it hangs free to swing: pin one side of it only (pin=\"top\"), or leave out swing="; goto done; }
    s->sheet = (Figure){.mesh = mesh_of_tris(m, pts, e.tris)};
    SIZED(m, s->sheet.skin, n);
    for (size_t i = 0; i < n; i++) s->sheet.skin.p[i] = rig_hang(COPY_OF(&own, AT(*w, e.kept.p[i])));
    // A cloak hangs where the hands are, and gives way to them (motion/clear.c); from what hangs at the hips the hands keep off.
    const Words names = moved_plains(&own, f);
    out->gives = held.n > 0;
    for (size_t i = 0; i < held.n; i++) {
        const char *by = AT(names, AT(s->sheet.skin, held.p[i]).c[0].bone);
        out->gives &= begins(by, "spine") || begins(by, "neck") || begins(by, "head") || begins(by, "clavicle");
    }
    out->wall = swing_wall(m, under, f, out->gives ? ARM_WHOLE : ARM_UPPER, pts, s->free, e.tris, threads);
done:
    mem_close(&own);
    return bad;
}

/// A line of bones through points given, how thick what goes by it is at each, over a wall made for all of its kind.
struct Sway swing_line_of(const char *name, RSwing swing, V3s nodes, Floats thick, uint16_t holder, Figure wall) { return (struct Sway){.name = name, .swing = swing, .rope = true, .nodes = nodes, .thick = thick, .holder = holder, .wall = wall}; }

/// Anything else that hangs from a bone: its middle, from where it is nearest to that bone or `from`.
Why swing_rope(Mem *m, const char *name, RSwing swing, const Mesh *mesh, uint16_t holder, V3 from, const Figure *under, const Figure *f, unsigned threads, struct Sway *out) {
    Mem own;
    mem_open(&own);
    Why bad = NULL;
    float least_ = FLT_MAX, most_ = 0.f;
    for (size_t i = 0; i < mesh->at.n; i++) { float d = len(sub(mesh->at.p[i], from)); least_ = leastf(least_, d); most_ = mostf(most_, d); }
    // How far along it each point is: over its own surface, and where it is in pieces from piece to piece.
    Mesh one = mesh_weld(&own, mesh, 1e-4f, threads);
    const size_t n = one.at.n;
    Floats far = {0};
    SIZED(&own, far, n);
    for (size_t i = 0; i < n; i++) { float d = len(sub(one.at.p[i], from)); far.p[i] = d < least_ + (most_ - least_) * 0.08f ? d - least_ : FLT_MAX; }
    GoesByList side = {0};
    ZEROES(&own, side, n);
    for (size_t t = 0; t < faces_of(&one); t++) {
        uint32_t a = one.from.p[t], many = one.from.p[t + 1] - a;
        for (uint32_t k = 0; k < many; k++) {
            uint32_t v = AT(one.corners, a + k), b = AT(one.corners, a + (k + 1) % many);
            float d = len(sub(AT(one.at, v), AT(one.at, b)));
            PUSH(&own, AT(side, v), (GoesBy){b, d});
            PUSH(&own, AT(side, b), (GoesBy){v, d});
        }
    }
    Ids todo = {0};
    for (size_t v = 0; v < n; v++) if (far.p[v] < FLT_MAX) PUSH(&own, todo, (uint32_t)v);
    const size_t step = n / 400 ? n / 400 : 1;
    for (;;) {
        for (size_t i = 0; i < todo.n; i++) {
            uint32_t v = todo.p[i];
            for (size_t k = 0; k < side.p[v].n; k++) { GoesBy x = side.p[v].p[k]; if (far.p[v] + x.by < far.p[x.v] - 1e-6f) { far.p[x.v] = far.p[v] + x.by; PUSH(&own, todo, x.v); } }
        }
        // The next piece goes on from the point of what is done that it is nearest to.
        size_t next = NO_BONE;
        float d = 0.f;
        for (size_t v = 0; v < n; v++) {
            if (far.p[v] != FLT_MAX) continue;
            float x = FLT_MAX;
            for (size_t o = 0; o < n; o += step) if (far.p[o] < FLT_MAX) x = leastf(x, far.p[o] + len(sub(one.at.p[v], one.at.p[o])));
            if (next == NO_BONE || rank(x) < rank(d)) { next = v; d = x; }
        }
        if (next == NO_BONE) break;
        far.p[next] = d < FLT_MAX ? d : 0.f;
        todo.n = 0;
        PUSH(&own, todo, (uint32_t)next);
    }
    float long_ = 0.f;
    for (size_t i = 0; i < n; i++) long_ = mostf(long_, far.p[i]);
    if (long_ < 0.03f) { bad = cloth_why(m, "%s is %.0f mm long: too short to swing", name, (double)(long_ * 1000.f)); goto done; }
    size_t bones = swing.bones ? swing.bones : place((double)roundf(long_ / 0.08f));
    if (!swing.bones) bones = bones < 1 ? 1 : bones > 6 ? 6 : bones;
    V3s sum = {0};
    Floats many = {0};
    ZEROES(&own, sum, bones + 1);
    ZEROES(&own, many, bones + 1);
    Ats on = {0};
    SIZED(&own, on, n);
    for (size_t i = 0; i < n; i++) {
        size_t k = on.p[i] = place((double)roundf(far.p[i] / long_ * (float)bones));
        if (k > bones) k = bones;
        sum.p[k] = add(sum.p[k], one.at.p[i]);
        many.p[k] += 1.f;
    }
    *out = (struct Sway){.name = name, .swing = swing, .rope = true, .holder = holder};
    for (size_t k = 0; k <= bones; k++) {
        if (!(many.p[k] > 0.f)) continue;
        V3 q = mul(sum.p[k], 1.f / many.p[k]);
        float all = -0.f;
        size_t is = 0;
        for (size_t i = 0; i < n; i++) if (on.p[i] == k) { all += len(sub(one.at.p[i], q)); is++; }
        PUSH(m, out->nodes, q);
        PUSH(m, out->thick, all / (float)(is ? is : 1));
    }
    if (out->nodes.n < 2) { bad = cloth_why(m, "%s has no length to swing along", name); goto done; }
    Floats reach = {0};
    float gone = 0.f;
    for (size_t i = 0; i < out->nodes.n; i++) { gone += len(sub(out->nodes.p[i], out->nodes.p[i ? i - 1 : 0])); PUSH(&own, reach, gone * 1.5f); }
    out->wall = swing_wall(m, under, f, ARM_UPPER, out->nodes, reach, (Tris){0}, threads);
done:
    mem_close(&own);
    return bad;
}

void swing_goes(Mem *m, struct Sway *s, const Trs *by, Flags with) {
#define ON(j) ((j) < with.n && with.p[j])
    if (s->rope) {
        if (!ON(s->holder)) return;
        V3s to = COPY_OF(m, s->nodes);
        for (size_t i = 0; i < to.n; i++) to.p[i] = trs_point(by, to.p[i]);
        s->nodes = to;
        return;
    }
    for (size_t i = 0; i < s->s.sheet.skin.n; i++) if (!ON(s->s.sheet.skin.p[i].c[0].bone)) return;
#undef ON
    for (int k = 0; k < 2; k++) {
        Mesh *mesh = k ? &s->s.whole : &s->s.sheet.mesh;
        V3s to = COPY_OF(m, mesh->at);
        for (size_t i = 0; i < to.n; i++) to.p[i] = trs_point(by, to.p[i]);
        mesh->at = to;
    }
}

// ---- what an engine that moves the chains itself needs to keep them out of: the trunk and the legs, each as thick as the skin on it is
static int by_rank(const void *a, const void *b) { int32_t x = rank(*(const float *)a), y = rank(*(const float *)b); return (x > y) - (x < y); }
static inline V3 to_mm(V3 p) { return v3(roundf(p.c[0] * 1e3f) / 1e3f, roundf(p.c[1] * 1e3f) / 1e3f, roundf(p.c[2] * 1e3f) / 1e3f); }
SwingLimbs swing_limbs(Mem *m, const Figure *f) {
    static const char *const KEPT[4] = {"pelvis", "spine", "thigh", "calf"}, *const NEXT[4] = {"spine", "neck", "calf", "foot"};
    Mem own;
    mem_open(&own);
    SwingLimbs out = {0};
    const Layer *l = mesh_layer(&f->mesh, "swing");
    const Ids swing = l && l->data.kind == OF_U32 ? l->data.u32 : (Ids){0};
    const bool has = l && l->data.kind == OF_U32;
    FrameAts on = {0};
    Flags met = {0};
    ZEROES(&own, on, f->joints.n);
    ZEROES(&own, met, f->skin.n);
    for (size_t t = 0; t < faces_of(&f->mesh); t++) {
        if (has && AT(swing, t)) continue;
        for (uint32_t c = f->mesh.from.p[t]; c < f->mesh.from.p[t + 1]; c++) { uint32_t v = AT(f->mesh.corners, c); if (AT(met, v)) continue; met.p[v] = 1; PUSH(&own, AT(on, f->skin.p[v].c[0].bone), AT(f->mesh.at, v)); }
    }
    Words names = moved_plains(&own, f);
    Pose g = rig_stands(&own, f);
    for (size_t j = 0; j < f->joints.n; j++) {
        bool is = false;
        for (int k = 0; k < 4; k++) is |= begins(names.p[j], KEPT[k]);
        if (!is || strstr(names.p[j], "twist") || on.p[j].n < 12) continue;
        // To the child that goes on the way it goes: the longest that is no other limb's start, or the first.
        size_t first = NO_BONE, next = NO_BONE, up = f->joints.p[j].parent;
        for (size_t c = 0; c < f->joints.n; c++) {
            if (f->joints.p[c].parent != j) continue;
            if (first == NO_BONE) first = c;
            for (int k = 0; k < 4 && next == NO_BONE; k++) if (begins(names.p[c], NEXT[k])) next = c;
        }
        V3 from = g.p[j].t, to = next != NO_BONE ? g.p[next].t : first != NO_BONE ? g.p[first].t : add(from, up == NO_BONE ? v3(0.f, 0.f, 0.f) : mul(sub(from, g.p[up].t), 0.7f)), d = sub(to, from);
        Floats far = {0};
        SIZED(&own, far, on.p[j].n);
        for (size_t i = 0; i < far.n; i++) { V3 p = on.p[j].p[i]; float x = withinf(dot(sub(p, from), d) / mostf(dot(d, d), 1e-9f), 0.f, 1.f); far.p[i] = len(sub(p, add(from, mul(d, x)))); }
        qsort(far.p, far.n, sizeof *far.p, by_rank);
        PUSH(m, out, (SwingLimb){f->joints.p[j].name, to_mm(from), to_mm(to), roundf(far.p[far.n * 3 / 5] * 1e3f) / 1e3f});
    }
    mem_close(&own);
    return out;
}

// ---- locks that go much further than the rest of the same hair
static int lock_order(const void *a, const void *b) { const SwingLock *x = a, *y = b; int c = strcmp(x->of, y->of); if (c) return c; int32_t p = rank(x->by), q = rank(y->by); return p != q ? (p > q) - (p < q) : (x->at > y->at) - (x->at < y->at); }
SwingLocks swing_locks(Mem *m, Swungs said, size_t clip) {
    SwingLocks o = {0};
    for (size_t i = 0; i < said.n; i++) { const struct Swung *s = &said.p[i]; if (s->lined && clip < s->in_clips.n) { float x = s->in_clips.p[clip]; PUSH(m, o, (SwingLock){s->of, x / mostf(s->line, 1e-3f), x, i}); } }
    if (o.n) qsort(o.p, o.n, sizeof *o.p, lock_order);
    return o;
}
size_t swing_same_lock(const SwingLocks *o, size_t from) { size_t to = from; while (to < o->n && !strcmp(o->p[to].of, o->p[from].of)) to++; return to; }
bool swing_apart(float one, float usual) { return one >= WILD[0] && one >= 2.f * usual; }
RigFindings swing_wild(Mem *m, const Figure *f, size_t clip) {
    RigFindings out = {0};
    SwingLocks all = swing_locks(m, f->swung, clip);
    for (size_t a = 0, b; a < all.n; a = b) {
        b = swing_same_lock(&all, a);
        if (b - a <= 2) continue;
        SwingLock top = all.p[b - 1], mid = all.p[a + (b - a - 1) / 2];
        if (!swing_apart(top.by, mid.by)) continue;
        RigFinding x = {.check = "swing", .error = top.by > WILD[1], .message = rig_words(m, "a lock of the %s swings %.0f mm out of place, the others about %.0f: it stands out of the hair by itself", top.of, (double)(top.far * 1e3f), (double)(mid.far * 1e3f)), .fix = "look at the clip; swing=.4 on the hair holds it closer, swing=False keeps it still"};
        PUSH(m, x.of, top.of);
        PUSH(m, out, x);
    }
    return out;
}
