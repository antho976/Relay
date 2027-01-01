// Of bodies beside each other: one that goes into another with nothing where they meet, and one that is there twice.
#include "eye/in.h"
#include "eye/through.h"

// ---- enters
typedef struct { uint64_t pair; uint32_t v, i, j; } Touch;
LIST(Touch, Touches);
static int by_touch(const void *x, const void *y) {
    const Touch *a = x, *b = y;
    return a->pair != b->pair ? (a->pair > b->pair) - (a->pair < b->pair) : a->v != b->v ? (a->v > b->v) - (a->v < b->v) : a->i != b->i ? (a->i > b->i) - (a->i < b->i) : (a->j > b->j) - (a->j < b->j);
}
/// Whether the faces along a line look many ways, as those of a round thing do, and not two or three, as those of a board.
static bool goes_round(Mem *m, const V3s *l) {
    V3s of = {0};
    Ids n = {0};
    uint32_t most_ = 0, next = 0;
    for (size_t i = 0; i < l->n; i++) {
        size_t k = 0;
        while (k < of.n && glance_turn(of.p[k], l->p[i]) > 13.f) k++;
        if (k == of.n) { PUSH(m, of, l->p[i]); PUSH(m, n, 0); }
        n.p[k]++;
    }
    for (size_t k = 0; k < n.n; k++) if (n.p[k] > most_) { next = most_; most_ = n.p[k]; } else if (n.p[k] > next) next = n.p[k];
    return of.n >= 4 && (float)(most_ + next) < 0.72f * (float)l->n;
}
/// How deep one body goes into another, either way. What only lies on another, or is laid round it, goes in by little.
static float deep_in(Glance *e, const Ids *a, const Ids *b) {
    Mem own;
    float o = 0.f;
    mem_open(&own);
    const MeasureSide x = measure_side(&own, e->s, *a, 300, e->threads), y = measure_side(&own, e->s, *b, 300, e->threads);
    MeasureGap g;
    if (measure_gap(&own, &x, &y, e->threads, &g)) o = mostf(o, -g.least);
    if (measure_gap(&own, &y, &x, e->threads, &g)) o = mostf(o, -g.least);
    mem_close(&own);
    return o;
}
/// The light of a piece some pixels away from where it meets another, or below 0 where it does not go on so far.
static float light_off(const GlanceView *v, const Glance *e, size_t i, size_t j, int far, float *near) {
    enum { W = GLANCE_SIDE };
    const int64_t dx = (int64_t)(i % W) - (int64_t)(j % W), dy = (int64_t)(i / W) - (int64_t)(j / W), x = (int64_t)(i % W) + dx * far, y = (int64_t)(i / W) + dy * far;
    *near = v->lab.p[i].c[0];
    if (x < 0 || y < 0 || x >= W || y >= W) return -1.f;
    const size_t k = (size_t)(y * W + x);
    if (!AT(v->stuff, k) || AT(e->piece, v->seen.tri.p[k]) != AT(e->piece, v->seen.tri.p[i])) return -1.f;
    return v->lab.p[k].c[0];
}
static void enters(Glance *e) {
    enum { W = GLANCE_SIDE };
    Mem *m = e->m;
    Touches all = {0};
    if (e->pieces.n < 2) { glance_number(e, GLANCE_ENTERS, 0.f, 0.22f, "of its length are bare lines where one body enters another"); return; }
    // A nail, a rivet, a bead on something is no body that enters it.
    Flags large = {0};
    for (size_t p = 0; p < e->pieces.n; p++) { const GlancePiece *x = &e->pieces.p[p]; const V3 d = sub(x->hi, x->lo); PUSH(m, large, mostf(d.c[0], mostf(d.c[1], d.c[2])) > e->size * 0.08f && (float)x->px > 0.004f * (float)e->all); }
    for (size_t w = 0; w < GLANCE_VIEWS; w++) {
        const GlanceView *v = &e->view[w];
        for (size_t i = 0; i < v->at.n; i++) for (int down = 0; down < 2; down++) {
            if (down ? i / W + 1 >= W : i % W + 1 >= W) continue;
            const size_t j = down ? i + W : i + 1;
            if (!v->stuff.p[i] || !v->stuff.p[j]) continue;
            const uint32_t s = v->seen.tri.p[i], t = v->seen.tri.p[j], p = AT(e->piece, s), q = AT(e->piece, t);
            if (p == q || !AT(large, p) || !AT(large, q)) continue;
            // Tongues of a flame go into each other by right.
            const Material *x = glance_stuff(e, s);
            if (x && x->emit.c[0] + x->emit.c[1] + x->emit.c[2] > 0.05f) continue;
            // Of one stuff, or nobody takes them for one thing.
            if (e->slot && AT(*e->slot, s) != AT(*e->slot, t)) continue;
            const float wide_ = see_pixel(&v->cam, W, v->seen.z.p[i]);
            if (glance_far(v->at.p[i], v->at.p[j]) > wide_ * 2.6f || dot(v->flat.p[i], v->flat.p[j]) > 0.8f) continue;
            // They lie in from each other, not out: each is in front of the other's face.
            if (dot(sub(v->at.p[j], v->at.p[i]), sub(v->flat.p[j], v->flat.p[i])) > 0.f) continue;
            PUSH(m, all, ((Touch){(uint64_t)(p < q ? p : q) << 32 | (p < q ? q : p), (uint32_t)w, (uint32_t)(p < q ? i : j), (uint32_t)(p < q ? j : i)}));
        }
    }
    if (all.n) qsort(all.p, all.n, sizeof *all.p, by_touch);
    float sum = 0.f, best = 0.f;
    size_t many = 0, asked = 0;
    struct { Ids *p; size_t n, cap; } tris = {0};
    SIZED(m, tris, e->pieces.n);
    FILL(tris, (Ids){0});
    if (all.n) for (size_t t = 0; t < e->piece.n; t++) if (AT(large, e->piece.p[t])) PUSH(m, tris.p[e->piece.p[t]], (uint32_t)t);
    Touch where = {0};
    float across = 0.f;
    for (size_t from = 0; from < all.n;) {
        size_t to = from;
        while (to < all.n && all.p[to].pair == all.p[from].pair) to++;
        // Of the side it is seen best from: how long the line is, how far round it goes, whether it is darker there, or another colour.
        float most_ = 0.f;
        Touch at = all.p[from];
        for (size_t k = from; k < to;) {
            const GlanceView *v = &e->view[all.p[k].v];
            size_t end = k, other = 0, known[2] = {0, 0};
            float off[2] = {0.f, 0.f};
            V3s ways[2] = {{0}, {0}};
            float line = 0.f;
            while (end < to && all.p[end].v == all.p[k].v) {
                const Touch *t = &all.p[end];
                float n0, n1;
                const float a = light_off(v, e, t->i, t->j, 7, &n0), b = light_off(v, e, t->j, t->i, 7, &n1);
                line += see_pixel(&v->cam, W, AT(v->seen.z, t->i)) * 0.8f;
                PUSH(m, ways[0], AT(v->flat, t->i));
                PUSH(m, ways[1], AT(v->flat, t->j));
                if (a >= 0.f) { known[0]++; off[0] += a - n0; }
                if (b >= 0.f) { known[1]++; off[1] += b - n1; }
                other += glance_far(AT(v->lab, t->i), AT(v->lab, t->j)) > 0.07f;
                end++;
            }
            const float n = (float)(end - k);
            const bool round_ = goes_round(m, &ways[0]) || goes_round(m, &ways[1]);
            // Darker by the line than away from it, on either side: dirt or shade that somebody thought of.
            const bool dark = (known[0] && off[0] > 0.018f * (float)known[0]) || (known[1] && off[1] > 0.018f * (float)known[1]);
            // A flat side against a flat one is a joint of boards.
            if (round_ && known[0] + known[1] && !dark && (float)other < 0.4f * n && line > most_) { most_ = line; at = all.p[k + (end - k) / 2]; }
            k = end;
        }
        if (most_ > e->size * 0.03f && asked++ < 200 && deep_in(e, &AT(tris, (size_t)(at.pair >> 32)), &AT(tris, (size_t)(at.pair & UINT32_MAX))) > 0.065f * most_) {
            many++;
            sum += most_;
            if (most_ > best) { best = most_; where = at; across = most_; }
        }
        from = to;
    }
    const float is = sum / e->size;
    glance_number(e, GLANCE_ENTERS, is, 0.22f, "of its length are bare lines where one body enters another");
    if (!many) return;
    const GlanceView *v = &e->view[where.v];
    const char *a = glance_part(e, AT(v->seen.tri, where.i)), *b = glance_part(e, AT(v->seen.tri, where.j));
    glance_found(e, GLANCE_ENTERS, is / 0.22f, withinf(is * 0.3f, 0.f, 1.f), a, TELL("a round body only enters %s: a bare line of %s where they meet, no rim, fillet, seam or shade there%s", !strcmp(a, b) ? "the next" : b, glance_long(m, across), many > 1 ? TELL("; %zu more such places", many - 1) : ""), AT(v->at, where.i), across * 0.5f, where.v);
}

// ---- twins
/// What a shape is, however it is turned and wherever it stands: how large, and how it is spread about its middle (`ways`: its three axes, the longest first; `lean`: how lopsided along each).
typedef struct { bool is; float area, spread[3], lean[3]; V3 ways[3]; } Shape;
LIST(Shape, Shapes);
static void axes(double a[3][3], double w[3], V3 v[3]) {
    double q[3][3] = {{1., 0., 0.}, {0., 1., 0.}, {0., 0., 1.}};
    for (int round_ = 0; round_ < 24; round_++) for (int i = 0; i < 2; i++) for (int j = i + 1; j < 3; j++) {
        if (fabs(a[i][j]) < 1e-18) continue;
        const double t = .5 * atan2(2. * a[i][j], a[j][j] - a[i][i]), c = cos(t), s = sin(t);
        for (int k = 0; k < 3; k++) { const double x = a[k][i], y = a[k][j]; a[k][i] = c * x - s * y; a[k][j] = s * x + c * y; }
        for (int k = 0; k < 3; k++) { const double x = a[i][k], y = a[j][k]; a[i][k] = c * x - s * y; a[j][k] = s * x + c * y; }
        for (int k = 0; k < 3; k++) { const double x = q[k][i], y = q[k][j]; q[k][i] = c * x - s * y; q[k][j] = s * x + c * y; }
    }
    int o[3] = {0, 1, 2};
    for (int i = 0; i < 2; i++) for (int j = i + 1; j < 3; j++) if (a[o[j]][o[j]] > a[o[i]][o[i]]) { const int t = o[i]; o[i] = o[j]; o[j] = t; }
    for (int k = 0; k < 3; k++) { w[k] = a[o[k]][o[k]]; v[k] = v3((float)q[0][o[k]], (float)q[1][o[k]], (float)q[2][o[k]]); }
}
static Shapes shapes_of(Glance *e) {
    Mem *m = e->m;
    Shapes out = {0};
    typedef struct { double a[3][3]; } Six;
    LIST(Six, Sixes);
    Sixes sum = {0};
    SIZED(m, out, e->pieces.n);
    FILL(out, ((Shape){0}));
    SIZED(m, sum, e->pieces.n);
    FILL(sum, ((Six){0}));
    const size_t n = faces_of(e->s);
    for (size_t t = 0; t < n; t++) {
        const uint32_t p = e->piece.p[t];
        const Tri3 x = review_tri(e->s, t);
        const double area = (double)len(glance_out(e->s, t)) / 2.;
        // Of the whole triangle and not of its middle: a box cut into two triangles a side is a box.
        V3 all = {{0.f, 0.f, 0.f}};
        for (int k = 0; k < 4; k++) {
            const V3 d = k < 3 ? sub(x.p[k], AT(e->pieces, p).mid) : all;
            all = add(all, d);
            for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) sum.p[p].a[i][j] += area / 12. * (double)d.c[i] * (double)d.c[j];
        }
    }
    for (size_t p = 0; p < out.n; p++) {
        const GlancePiece *q = &e->pieces.p[p];
        double w[3];
        if (!(q->area > 1e-14) || q->tris < 12) continue;
        for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) sum.p[p].a[i][j] /= q->area;
        axes(sum.p[p].a, w, out.p[p].ways);
        out.p[p].is = true;
        out.p[p].area = (float)q->area;
        for (int k = 0; k < 3; k++) out.p[p].spread[k] = (float)sqrt(most(w[k], 0.));
    }
    for (size_t t = 0; t < n; t++) {
        Shape *o = &out.p[e->piece.p[t]];
        if (!o->is) continue;
        const V3 d = sub(glance_middle(e->s, t), AT(e->pieces, e->piece.p[t]).mid);
        const float area = len(glance_out(e->s, t)) / 2.f / o->area;
        for (int k = 0; k < 3; k++) { const float x = dot(d, o->ways[k]) / mostf(o->spread[k], 1e-9f); o->lean[k] += area * x * x * x; }
    }
    // The way it leans to is ahead, so that two of one shape have the same axes.
    for (size_t p = 0; p < out.n; p++) for (int k = 0; k < 3; k++) if (out.p[p].lean[k] < 0.f) { out.p[p].lean[k] *= -1.f; out.p[p].ways[k] = mul(out.p[p].ways[k], -1.f); }
    return out;
}
/// How many kinds of bodies it has, by their build: a board, a rod and a ball are three, and ten rods of any length are one.
size_t glance_kinds(Glance *e) {
    Mem *m = e->m;
    const Shapes s = shapes_of(e);
    V3s of = {0};
    for (size_t p = 0; p < s.n; p++) {
        const Shape *a = &s.p[p];
        if (!a->is || (float)e->pieces.p[p].px < 0.02f * (float)e->all) continue;
        // Long against wide, wide against thick; what is over eight to one is long or thin and no more is asked.
        const V3 is = v3(log2f(withinf(a->spread[0] / mostf(a->spread[1], 1e-9f), 1.f, 8.f)), log2f(withinf(a->spread[1] / mostf(a->spread[2], 1e-9f), 1.f, 8.f)), 0.f);
        size_t k = 0;
        while (k < of.n && glance_far(of.p[k], is) > 1.f) k++;
        if (k == of.n) PUSH(m, of, is);
    }
    return of.n;
}
static bool near_(float a, float b, float by) { return fabsf(a - b) <= by * mostf(fabsf(a), fabsf(b)) + 1e-7f; }
static int by_area(const void *x, const void *y) { const Keyed *a = x, *b = y; return a->key != b->key ? (a->key > b->key) - (a->key < b->key) : (a->v > b->v) - (a->v < b->v); }
static float alike(const Floats *a, const Floats *b) {
    double x = 0., y = 0., xx = 0., yy = 0., xy = 0.;
    const double n = (double)a->n;
    if (a->n != b->n || a->n < 6) return 0.f;
    for (size_t i = 0; i < a->n; i++) { const double p = (double)a->p[i], q = (double)b->p[i]; x += p; y += q; xx += p * p; yy += q * q; xy += p * q; }
    const double va = xx / n - x / n * x / n, vb = yy / n - y / n * y / n;
    return va > 1e-9 && vb > 1e-9 ? (float)((xy / n - x / n * y / n) / sqrt(va * vb)) : 0.f;
}
/// How a piece is painted: its light at places that lie alike on every copy, by triangle and by where in it. `sd`: how much it changes.
/// `made`: how much of that is the same on its own mirror image, as lines along its edges are and no grain, stain or blotch is.
static Floats painted(Glance *e, const Ids *of, const Shape *s, V3 mid, float *sd, float *made) {
    enum { MOST = 700 };
    Floats o = {0}, turned = {0};
    V3s at = {0};
    double a = 0., b = 0., area = 0., run = 0.;
    for (size_t i = 0; i < of->n; i++) area += (double)len(glance_out(e->s, of->p[i]));
    const double step = area / (double)MOST;
    double next = step / 2.;
    for (size_t i = 0; i < of->n; i++) {
        const Tri3 q = review_tri(e->s, of->p[i]);
        run += (double)len(glance_out(e->s, of->p[i]));
        for (; next < run && o.n < MOST + 8; next += step) {
            float u = (float)o.n * 0.7548777f, w = (float)o.n * 0.5698403f;
            V3 lab, x, y;
            u -= floorf(u);
            w -= floorf(w);
            if (u + w > 1.f) { u = 1.f - u; w = 1.f - w; }
            const V3 p = add(q.p[0], add(mul(sub(q.p[1], q.p[0]), u), mul(sub(q.p[2], q.p[0]), w)));
            glance_read(e, of->p[i], p, &lab, &x, &y);
            PUSH(e->m, o, lab.c[0]);
            PUSH(e->m, at, p);
            a += (double)lab.c[0];
            b += (double)(lab.c[0] * lab.c[0]);
        }
    }
    a /= (double)or1(o.n);
    *sd = (float)sqrt(most(b / (double)or1(o.n) - a * a, 0.));
    *made = 0.f;
    if (!s) return o;
    for (int k = 0; k < 3; k++) {
        turned.n = 0;
        for (size_t i = 0; i < at.n; i++) {
            const V3 d = sub(at.p[i], mid), p = sub(at.p[i], mul(s->ways[k], 2.f * dot(d, s->ways[k])));
            Near near;
            V3 lab = {{(float)a, 0.f, 0.f}}, x, y;
            if (bvh_nearest(&e->tree, p, e->size * 0.01f, &near) && AT(e->piece, near.tri) == AT(e->piece, of->p[0])) glance_read(e, near.tri, near.at, &lab, &x, &y);
            PUSH(e->m, turned, lab.c[0]);
        }
        *made = mostf(*made, alike(&o, &turned));
    }
    return o;
}
/// Grown or broken, not made: on none of its three axes is it its own mirror image. How far off that it is, as a share of its length.
static float odd_by(const Glance *e, const Ids *of, const Shape *s, V3 mid, float own) {
    float least_ = FLT_MAX;
    const size_t step = of->n > 240 ? of->n / 240 : 1;
    // Held against itself alone: a brick lies against its like.
    const Bvh tree = bvh_new(e->m, measure_tris(e->m, e->s, of), 1);
    for (int k = 0; k < 3; k++) {
        double sum = 0., n = 0.;
        for (size_t i = 0; i < of->n; i += step) {
            const V3 p = glance_middle(e->s, of->p[i]);
            const double w = (double)len(glance_out(e->s, of->p[i]));
            Near near;
            const bool is = bvh_nearest(&tree, sub(p, mul(s->ways[k], 2.f * dot(sub(p, mid), s->ways[k]))), own * 0.1f, &near);
            sum += w * (double)(is ? near.d : own * 0.05f);
            n += w;
        }
        if (n > 0.) least_ = leastf(least_, (float)(sum / n) / own);
    }
    return least_ < FLT_MAX ? least_ : 0.f;
}
static void twins(Glance *e) {
    Mem *m = e->m;
    const Shapes s = shapes_of(e);
    Keyeds by = {0};
    struct { Ids *p; size_t n, cap; } tris = {0};
    Flags wants = {0};
    SIZED(m, tris, s.n);
    FILL(tris, (Ids){0});
    SIZED(m, wants, s.n);
    FILL(wants, 0);
    // What is too small to be told apart is left out: two bolts, a hundred leaves.
    for (size_t p = 0; p < s.n; p++) if (s.p[p].is && (float)e->pieces.p[p].px / (float)or1(e->all) > 0.004f) { wants.p[p] = 1; PUSH(m, by, ((Keyed){(uint64_t)(uint32_t)rank(s.p[p].area), (uint32_t)p})); }
    if (by.n > 1) qsort(by.p, by.n, sizeof *by.p, by_area);
    for (size_t t = 0; t < e->piece.n; t++) if (AT(wants, e->piece.p[t])) PUSH(m, tris.p[e->piece.p[t]], (uint32_t)t);
    Flags told = {0};
    SIZED(m, told, s.n);
    FILL(told, 0);
    float worst = 0.f, much = 0.f;
    size_t a_ = 0, b_ = 0, many = 0;
    bool form = false;
    for (size_t i = 0; i < by.n; i++) {
        const uint32_t p = by.p[i].v;
        const Shape *a = &s.p[p];
        const GlancePiece *q = &e->pieces.p[p];
        if (told.p[p]) continue;
        Ids same = {0};
        float sd = 0.f, made = 0.f;
        Floats mine = {0};
        const float own = len(sub(q->hi, q->lo));
        float odd = -1.f;
        bool by_form = false;
        for (size_t j = i + 1; j < by.n && near_(a->area, s.p[by.p[j].v].area, 0.01f); j++) {
            const uint32_t o = by.p[j].v;
            const Shape *b = &s.p[o];
            bool is = near_((float)e->pieces.p[o].tris, (float)q->tris, 0.04f) && !told.p[o];
            for (int k = 0; k < 3 && is; k++) is = near_(a->spread[k], b->spread[k], 6e-3f) && fabsf(a->lean[k] - b->lean[k]) < 0.02f;
            if (!is) continue;
            // Left and right of one thing are alike by right.
            const V3 x = q->mid, y = e->pieces.p[o].mid;
            if (fabsf(x.c[1] - y.c[1]) + fabsf(x.c[2] - y.c[2]) < e->size * 0.004f && fabsf(x.c[0] + y.c[0]) < e->size * 0.01f) continue;
            const float apart = glance_far(x, y);
            if (apart > own * 4.f) continue;
            bool so = false;
            if (odd < 0.f) odd = odd_by(e, &tris.p[p], a, q->mid, own);
            if (odd > 0.008f) { float off = 0.f; for (int k = 0; k < 3; k++) { const float t = glance_turn(a->ways[k], b->ways[k]); off = mostf(off, leastf(t, 180.f - t)); } so = off < 30.f; }
            if (!so) {
                if (!mine.n) mine = painted(e, &tris.p[p], a, q->mid, &sd, &made);
                if (sd < 0.025f || made > 0.6f) continue;
                float sd2, no;
                const Floats other = painted(e, &tris.p[o], NULL, q->mid, &sd2, &no);
                so = alike(&mine, &other) > 0.98f;
            } else by_form = true;
            if (so) PUSH(m, same, o);
        }
        if (!same.n) continue;
        float px = (float)q->px;
        for (size_t k = 0; k < same.n; k++) { told.p[same.p[k]] = 1; px += (float)e->pieces.p[same.p[k]].px; }
        const float share_ = px / (float)or1(e->all), is = share_ * leastf(1.f + (float)same.n * 0.25f, 2.f);
        if (is > worst) { worst = is; a_ = p; b_ = same.p[0]; many = same.n + 1; form = by_form; much = share_; for (size_t k = 1; k < same.n; k++) if (glance_far(q->mid, e->pieces.p[same.p[k]].mid) < glance_far(q->mid, e->pieces.p[b_].mid)) b_ = same.p[k]; }
    }
    glance_number(e, GLANCE_TWINS, worst, 0.1f, "of what is seen is one odd shape or picture again and again");
    if (!many) return;
    const GlancePiece *x = &e->pieces.p[a_], *y = &e->pieces.p[b_];
    glance_found(e, GLANCE_TWINS, worst / 0.1f, much, glance_part(e, x->first), form ? TELL("the same odd shape %zu times, turned alike, %s from each other: %.0f %% of what is seen", many, glance_long(m, glance_far(x->mid, y->mid)), (double)(much * 100.f))
        : TELL("the same picture, mark for mark, on %zu bodies %s from each other: %.0f %% of what is seen", many, glance_long(m, glance_far(x->mid, y->mid)), (double)(much * 100.f)), mul(add(x->mid, y->mid), .5f), glance_far(x->mid, y->mid) * 0.5f + len(sub(x->hi, x->lo)) * 0.4f, SIZE_MAX);
}
// ---- goes through
/// What to call a piece: its part, and where that is of many pieces, which: how large, and where it is.
static const char *called(const Glance *e, uint32_t p) {
    const GlancePiece *x = &AT(e->pieces, p);
    const uint32_t part = AT(e->b->part, x->first);
    const char *name = glance_part(e, x->first);
    size_t n = 0;
    for (size_t i = 0; i < e->pieces.n && n < 2; i++) n += AT(e->b->part, e->pieces.p[i].first) == part;
    if (n < 2 && *name) return name;
    const V3 d = sub(x->hi, x->lo), at = mul(add(x->lo, x->hi), .5f);
    return TELL("%s%sthe piece of %.0f x %.0f x %.0f mm at (%.2f, %.2f, %.2f)", name, *name ? ": " : "", (double)(d.c[0] * 1000.f), (double)(d.c[1] * 1000.f), (double)(d.c[2] * 1000.f), (double)at.c[0] + 0., (double)at.c[1] + 0., (double)at.c[2] + 0.);
}
static bool passes(Glance *e) {
    Mem *m = e->m;
    ThroughOf of = {.s = &e->whole, .edges = &e->edges, .piece = &e->piece, .tree = &e->tree, .pieces = e->pieces.n, .size = e->size};
    SIZED(m, of.skip, e->pieces.n);
    for (size_t i = 0; i < e->pieces.n; i++) of.skip.p[i] = !glance_judged(glance_stuff(e, e->pieces.p[i].first));
    const Throughs l = through_find(m, &of, e->threads);
    if (!l.n) return false;
    glance_number(e, GLANCE_ENTERS, l.p[0].worth / THROUGH_TOLD, 1.f, ask_say(e->keep, "for the worst of %zu that go through another", l.n));
    for (size_t i = 0; i < l.n && i < GLANCE_THROUGH; i++) {
        const Through *t = &l.p[i];
        const char *a = called(e, t->a), *b = called(e, t->b), *deep = glance_long(m, t->deep), *out = glance_long(m, t->out), *twin = t->twin ? ". The same on the other side" : "";
        glance_found(e, GLANCE_ENTERS, t->worth / THROUGH_TOLD, .5f, a, t->patch
            ? TELL("(orange) comes out through the face of %s (blue): %s of it stands %s out there, and it is %s inside. Draw it in, or make room for it%s", b, glance_long(m, t->wide), out, deep, twin)
            : t->sheet ? TELL("(orange) goes through %s (blue), and its end stands %s out of it there: lay the cloth over that end, or end it under the cloth%s", b, out, twin)
            : TELL("(orange) goes in at one side of %s (blue) and out at another, %s inside it. Lead it round, or end it there%s", b, deep, twin), t->at, t->wide * .5f, GLANCE_VIEWS);
        if (e->out.n) { Fault *f = &e->out.p[e->out.n - 1]; f->sided = true; f->way[0] = atan2f(t->from.c[0], -t->from.c[1]) * 57.29578f; f->way[1] = asinf(withinf(t->from.c[2], -1.f, 1.f)) * 57.29578f; }
        if (e->shown) { SPOT(e->shown->photo, i) = through_shown(e->keep, &of, t, e->shown->side, e->threads); e->shown->n = i + 1; }
    }
    if (e->shown) e->shown->more = l.n - (l.n < GLANCE_THROUGH ? l.n : GLANCE_THROUGH);
    return true;
}
void glance_bodies(Glance *e) {
    // A bare line is something only in a thing of few bodies: a kitted figure is laid together of hundreds, and has them all over.
    if (!passes(e)) { if (e->pieces.n <= 40) enters(e); else glance_number(e, GLANCE_ENTERS, 0.f, 1.f, "for the worst that goes through another"); }
    twins(e);
}
