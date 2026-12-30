// Of the paint: one blotch over all, the same line along every edge, a picture that takes no notice of the form it is on, colours too dark, or all one.
#include "eye/in.h"

enum { W = GLANCE_SIDE };
// ---- blotch: how much the light of two places differs by how far apart they are. Of one soft size it rises within one step of size and then no more
enum { STEPS = 26 };                                             // halves of a doubling, from 1/2048 of its size on
typedef struct { double two[STEPS], n[STEPS], px, light, light2, lean[3][3]; uint32_t tri; } Rises;
LIST(Rises, Risess);
static int step_of(const Glance *e, float d) { const float x = (log2f(d / e->size) + 11.f) * 2.f; return x < 0.f ? -1 : x >= (float)STEPS ? -1 : (int)x; }
/// The distance at which a share of all its difference is there, between two steps.
static float reached(const double d[STEPS], double all, double share_, const Glance *e) {
    for (int k = 0; k < STEPS; k++) if (d[k] >= share_ * all) {
        const double was = k ? d[k - 1] : 0., by = d[k] > was ? (share_ * all - was) / (d[k] - was) : 0.;
        return e->size * exp2f(((float)k - 0.5f + (float)within(by, 0., 1.)) / 2.f - 11.f);
    }
    return e->size;
}
static uint32_t mixed(uint32_t x) { x = (x ^ (x >> 15)) * 0x2c1b3c6du; x = (x ^ (x >> 12)) * 0x297a2d39u; return x ^ (x >> 15); }
static double times(double a[3][3], V3 d) { double o = 0.; for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) o += a[i][j] * (double)d.c[i] * (double)d.c[j]; return o; }
/// The longest way of what lies so: found by asking it again and again.
static V3 longest(double a[3][3], double *is) {
    V3 d = v3(.57f, .61f, .55f);
    for (int k = 0; k < 40; k++) { V3 n; for (int i = 0; i < 3; i++) n.c[i] = (float)(a[i][0] * (double)d.c[0] + a[i][1] * (double)d.c[1] + a[i][2] * (double)d.c[2]); n = unit(n); if (!(len(n) > 0.5f)) break; d = n; }
    *is = times(a, d);
    return d;
}
/// How the light of a pixel changes along its face: the way in the plane that both its neighbours, to the right and under it, agree with. None where they lie aslant.
static V3 slope_of(const GlanceView *v, size_t i) {
    const size_t r = i + 1, d = i + W;
    const V3 x = sub(v->at.p[r], v->at.p[i]), y = sub(v->at.p[d], v->at.p[i]);
    const float dx = v->lab.p[r].c[0] - v->lab.p[i].c[0], dy = v->lab.p[d].c[0] - v->lab.p[i].c[0], xx = dot(x, x), yy = dot(y, y), xy = dot(x, y), det = xx * yy - xy * xy;
    if (!(det > 1e-4f * xx * yy)) return v3(0.f, 0.f, 0.f);
    return add(mul(x, (dx * yy - dy * xy) / det), mul(y, (dy * xx - dx * xy) / det));
}
static void blotch(Glance *e) {
    static const int FAR[] = {1, 2, 3, 4, 6, 8, 11, 16, 23, 32, 45, 64, 90};
    Mem *m = e->m;
    Risess by = {0};
    const size_t mats = or1(e->dyes);
    SIZED(m, by, mats);
    FILL(by, ((Rises){.tri = SEE_NONE}));
    for (size_t w = 0; w < GLANCE_VIEWS; w++) {
        const GlanceView *v = &e->view[w];
        for (size_t i = 0; i < v->at.n; i++) {
            if (!v->stuff.p[i]) continue;
            const uint32_t t = v->seen.tri.p[i], r = mixed((uint32_t)(i + w * v->at.n));
            const size_t slot = AT(e->pieces, AT(e->piece, t)).dye, x = i % W, y = i / W;
            if (slot >= mats) continue;
            Rises *o = &by.p[slot];
            const float l = v->lab.p[i].c[0];
            o->px += 1.;
            o->light += (double)l;
            o->light2 += (double)(l * l);
            if (o->tri == SEE_NONE) o->tri = t;
            for (size_t k = 0; k < sizeof FAR / sizeof *FAR; k++) {
                if (((r >> k) & 3) != 0) continue;
                const int f = FAR[k], way = (int)((r >> (k + 13)) & 3);
                const int64_t x2 = (int64_t)x + (way == 1 ? 0 : f), y2 = (int64_t)y + (way == 0 ? 0 : way == 3 ? -f : f);
                if (x2 < 0 || y2 < 0 || x2 >= W || y2 >= W) continue;
                const size_t j = (size_t)(y2 * W + x2);
                if (!v->stuff.p[j] || AT(e->piece, v->seen.tri.p[j]) != AT(e->piece, t) || dot(v->flat.p[i], v->flat.p[j]) < 0.8f) continue;
                const int s = step_of(e, glance_far(v->at.p[i], v->at.p[j]));
                if (s < 0) continue;
                const double d = (double)(l - v->lab.p[j].c[0]);
                o->two[s] += d * d;
                o->n[s] += 1.;
            }
            // Which way its light changes, all in all.
            const size_t right = i + 1, under = i + W;
            if (x + 1 < W && y + 1 < W && v->stuff.p[right] && v->stuff.p[under] && AT(e->piece, v->seen.tri.p[right]) == AT(e->piece, t) && AT(e->piece, v->seen.tri.p[under]) == AT(e->piece, t)) {
                const V3 s = slope_of(v, i);
                for (int a = 0; a < 3; a++) for (int b = 0; b < 3; b++) o->lean[a][b] += (double)(s.c[a] * s.c[b]);
            }
            // Nearer than a pixel: within the triangle.
            if (r % 23) continue;
            const V3 n = v->flat.p[i], side = unit(cross(n, fabsf(n.c[2]) < 0.9f ? v3(0.f, 0.f, 1.f) : v3(1.f, 0.f, 0.f))), up = cross(n, side);
            const Tri3 q = review_tri(e->s, t);
            V3 lab, a, b;
            if (!glance_read(e, t, v->at.p[i], &lab, &a, &b)) continue;
            const float first = lab.c[0];
            for (int k = 0; k < 7; k++) {
                const float d = e->size * exp2f((float)k * 0.75f - 10.9f), turn = (float)(mixed(r + (uint32_t)k) & 1023) / 1023.f * 6.2831853f;
                const V3 p = add(v->at.p[i], add(mul(side, d * cosf(turn)), mul(up, d * sinf(turn))));
                if (glance_far(nearest_on(p, &q), p) > d * 0.05f || !glance_read(e, t, p, &lab, &a, &b)) continue;
                const int s = step_of(e, d);
                if (s < 0) continue;
                o->two[s] += (double)((lab.c[0] - first) * (lab.c[0] - first));
                o->n[s] += 1.;
            }
        }
    }
    // Of each stuff: from which size to which its light changes, and how much.
    typedef struct { float lo, hi, sd, px; bool is; } Spread;
    LIST(Spread, Spreads);
    Spreads all = {0};
    double seen = 0.;
    for (size_t i = 0; i < mats; i++) {
        const Rises *o = &by.p[i];
        Spread s = {0};
        double d[STEPS], most_ = 0., last = 0.;
        seen += o->px;
        for (int k = 0; k < STEPS; k++) {
            d[k] = o->n[k] >= 24. ? o->two[k] / o->n[k] : last;
            last = d[k];
        }
        // Where it first rises no more: what lies beyond is how one side differs from the other.
        double beyond = 0.;
        for (int k = 4; k < STEPS - 7 && !(most_ > 0.); k++) {
            double next = 0.;
            for (int j = k + 1; j < k + 5; j++) next = most(next, d[j]);
            if (d[k] > 2e-5 && d[k] >= 0.87 * next) most_ = d[k];
        }
        for (int k = 0; k < STEPS; k++) if (o->n[k] >= 400.) beyond = most(beyond, d[k]);
        const double mean = o->px > 0. ? o->light / o->px : 0.;
        s.px = (float)o->px;
        s.sd = (float)sqrt(most(o->px > 0. ? o->light2 / o->px - mean * mean : 0., 0.));
        if (o->px > 200. && most_ > 0.) {
            const float seen_ = (float)sqrt(most_ / 2.);
            // What runs one way is grain, a fold or a stripe.
            double lean[3][3], one, two;
            memcpy(lean, o->lean, sizeof lean);
            const V3 way = longest(lean, &one);
            for (int a = 0; a < 3; a++) for (int b = 0; b < 3; b++) lean[a][b] -= one * (double)way.c[a] * (double)way.c[b];
            longest(lean, &two);
            const bool streaks = two < 0.3 * one;
            s.lo = reached(d, most_, .1, e);
            s.hi = reached(d, most_, .85, e);
            s.sd = seen_;
            s.is = !streaks && seen_ > 0.018f && beyond < 1.8 * most_ && s.hi / s.lo < 5.6f && s.hi > e->size * 0.008f && s.hi < e->size * 0.2f;
        }
        if (DBG) { fprintf(DBG, "stuff %zu px %.0f lo %.4f hi %.4f ratio %.2f sd %.3f beyond %.2f\n", i, o->px, (double)(s.lo / e->size), (double)(s.hi / e->size), (double)(s.hi / s.lo), (double)s.sd, beyond / most_); for (int k = 0; k < STEPS; k++) fprintf(DBG, "%.4f:%.5f(%.0f) ", (double)exp2f((float)k / 2.f - 11.f), d[k], o->n[k]); fprintf(DBG, "\n"); }
        PUSH(m, all, s);
    }
    float is = 0.f, size = 0.f, sd = 0.f;
    size_t many = 0, best = 0;
    for (size_t i = 0; i < all.n; i++) {
        if (!all.p[i].is) continue;
        float px = 0.f, sum = 0.f;
        size_t n = 0;
        for (size_t k = 0; k < all.n; k++) if (all.p[k].is && all.p[k].hi < all.p[i].hi * 1.6f && all.p[k].hi > all.p[i].hi / 1.6f) { px += all.p[k].px; sum += all.p[k].sd * all.p[k].px; n++; }
        px /= (float)most(seen, 1.);
        if (px > is) { is = px; many = n; best = i; size = all.p[i].hi; sd = sum / mostf(px * (float)seen, 1.f); }
    }
    glance_number(e, GLANCE_BLOTCH, is, 0.4f, "of what is seen has blotches of one size and nothing finer");
    if (!many) return;
    // Where the most of it is seen at once.
    size_t v_ = 0, at = 0;
    float most_ = 0.f;
    for (size_t w = 0; w < GLANCE_VIEWS; w++) {
        const GlanceView *v = &e->view[w];
        Flags off = {0};
        Floats far = {0};
        Ids to = {0};
        for (size_t i = 0; i < v->at.n; i++) PUSH(m, off, !(v->stuff.p[i] && AT(e->pieces, AT(e->piece, v->seen.tri.p[i])).dye == best));
        subject_far(m, off.p, W, W, e->threads, &far, &to);
        for (size_t i = 0; i < far.n; i++) if (far.p[i] > most_) { most_ = far.p[i]; v_ = w; at = i; }
    }
    if (!(most_ > 0.f)) return;
    const GlanceView *v = &e->view[v_];
    glance_found(e, GLANCE_BLOTCH, is / 0.4f, is, glance_part(e, AT(v->seen.tri, at)), TELL("soft blotches of one size, some %s, over %.0f %% of it%s: light and dark by %.0f %%, with nothing finer or larger in it", glance_long(m, size), (double)(is * 100.f), many > 1 ? TELL(", on %zu stuffs alike", many) : "", (double)(sd * 200.f)),
        AT(v->at, at), mostf(size * 3.f, e->size * 0.12f), v_);
}

// ---- wear: the same line along every edge
typedef struct { float by, long_; uint32_t tri, dye; V3 at; } Worn;
LIST(Worn, Worns);
/// The light at a place some way in from an edge on the side of triangle `t`, on what goes on there in the same plane.
static bool light_in(const Glance *e, uint32_t t, V3 at, V3 in, V3 n, float d, float *out) {
    Near near;
    V3 lab, a, b;
    const V3 p = add(at, mul(in, d));
    if (!bvh_nearest(&e->tree, p, e->size * 1e-3f, &near)) return false;
    if (AT(e->piece, near.tri) != AT(e->piece, t) || dot(unit(glance_out(e->s, near.tri)), n) < 0.94f || (e->slot && AT(*e->slot, near.tri) != AT(*e->slot, t)) || !glance_read(e, near.tri, near.at, &lab, &a, &b)) return false;
    *out = lab.c[0];
    return true;
}
static void wear(Glance *e) {
    Mem *m = e->m;
    Worns all = {0};
    const float narrow = e->size * 0.022f;
    for (size_t i = 0; i < e->edges.ends.n; i++) {
        uint32_t f[2];
        if (!edge_twins(&e->edges, i, f) || !(AT(e->px, f[0]) || AT(e->px, f[1]))) continue;
        const V3 p = AT(e->whole.at, e->edges.ends.p[i].v[0]), q = AT(e->whole.at, e->edges.ends.p[i].v[1]), n0 = glance_out(e->s, f[0]), n1 = glance_out(e->s, f[1]);
        const float long_ = glance_far(p, q), turn = glance_turn(n0, n1);
        if (long_ < e->size * 0.015f || turn < 14.f || turn > 140.f) continue;
        const V3 mid = mul(add(p, q), .5f), along = mul(sub(q, p), 1.f / long_);
        if (!(dot(sub(glance_middle(e->s, f[1]), mid), n0) < 0.f)) continue;
        const float high[2] = {len(n0) / long_, len(n1) / long_};
        if (high[0] < narrow && high[1] < narrow) continue;
        const size_t steps = 1 + (size_t)withinf(long_ / (e->size * 0.03f), 0.f, 11.f);
        for (size_t s = 0; s < steps; s++) {
            const V3 at = add(p, mul(sub(q, p), ((float)s + 0.5f) / (float)steps));
            // Read on the edge, over the narrow strip of a bevel to its far side, and further in on the wide faces.
            float on[8], in = 0.f, x;
            int ons = 0, ins = 0;
            for (int k = 0; k < 2; k++) {
                const uint32_t t = f[k];
                const V3 n = unit(k ? n1 : n0);
                V3 way = unit(cross(n, along));
                if (dot(way, sub(glance_middle(e->s, t), mid)) < 0.f) way = mul(way, -1.f);
                if (high[k] < narrow) {
                    for (int d = 0; d < 3; d++) if (light_in(e, t, at, way, n, high[k] * (0.2f + 0.35f * (float)d), &x)) on[ons++] = x;
                    continue;
                }
                if (light_in(e, t, at, way, n, e->size * 0.0012f, &x)) on[ons++] = x;
                float sum = 0.f;
                int m_ = 0;
                for (int d = 0; d < 3; d++) if (light_in(e, t, at, way, n, e->size * (0.028f + 0.007f * (float)d), &x)) { sum += x; m_++; }
                if (m_) { in += sum / (float)m_; ins++; }
            }
            if (!ons || !ins) continue;
            in /= (float)ins;
            float by = 0.f;
            for (int k = 0; k < ons; k++) if (fabsf(on[k] - in) > fabsf(by)) by = on[k] - in;
            PUSH(m, all, ((Worn){by, long_ / (float)steps, AT(e->px, f[0]) ? f[0] : f[1], AT(e->pieces, AT(e->piece, f[0])).dye, at}));
        }
    }
    // Stuff by stuff: a line that iron has along every edge is one, whatever the wood beside it has.
    double whole_ = 0.;
    float worst = 0.f, share_ = 0.f, mean = 0.f, sd = 0.f, of = 0.f;
    size_t best = SIZE_MAX;
    for (size_t i = 0; i < all.n; i++) whole_ += (double)all.p[i].long_;
    for (uint32_t dye = 0; dye < e->dyes; dye++) {
        double sum = 0., two = 0., long_ = 0., lined = 0.;
        size_t mid = SIZE_MAX;
        for (size_t i = 0; i < all.n; i++) { if (all.p[i].dye != dye) continue; const double w = (double)all.p[i].long_, x = (double)all.p[i].by; sum += w * x; two += w * x * x; long_ += w; }
        if (!(long_ > 0.)) continue;
        const float by = (float)(sum / long_), off = (float)sqrt(most(two / long_ - (double)(by * by), 0.));
        for (size_t i = 0; i < all.n; i++) {
            const Worn *w = &all.p[i];
            if (w->dye != dye) continue;
            if ((by < 0.f ? -w->by : w->by) > 0.025f) lined += (double)w->long_;
            // For the picture: one as the most of them are, on a face that is seen large.
            #define OFF(w_) (fabsf((w_)->by - by) - leastf((float)AT(e->px, (w_)->tri), 60.f) * 1e-3f)
            if (mid == SIZE_MAX || OFF(w) < OFF(&all.p[mid])) mid = i;
            #undef OFF
        }
        // Alike: nearly all of them have it, and one as much as the other. A dark line is more often a seam or a shade, and has to be a strong one.
        const float alike = fabsf(by) > 1e-6f ? 1.f - withinf(off / fabsf(by), 0.f, 1.f) : 0.f;
        const float is = (float)(lined / long_) * withinf(alike / 0.45f, 0.f, 1.f) * (by > 0.f ? withinf(by / 0.045f, 0.f, 1.f) : withinf(by * by / 0.04f, 0.f, 1.f)) * withinf((float)long_ / e->size / 3.f, 0.f, 1.f) * withinf((float)(long_ / whole_) / 0.3f, 0.f, 1.f);
        if (DBG) fprintf(DBG, "wear dye %u long %.2f of %.2f mean %.3f sd %.3f lined %.2f is %.2f\n", dye, long_, whole_, (double)by, (double)off, lined / long_, (double)is);
        if (is > worst) { worst = is; best = mid; share_ = (float)(lined / long_); mean = by; sd = off; of = (float)long_; }
    }
    glance_number(e, GLANCE_WEAR, worst, 0.45f, "of the length of its edges has the same line along it");
    if (best == SIZE_MAX) return;
    glance_found(e, GLANCE_WEAR, worst / 0.45f, 0.35f, glance_part(e, all.p[best].tri), TELL("the same %s line along every edge: %.0f %% of %s of edges, %.0f %% %s than the face beside it, give or take %.0f", mean > 0.f ? "light" : "dark", (double)(share_ * 100.f), glance_long(m, of), (double)(fabsf(mean) * 100.f), mean > 0.f ? "lighter" : "darker", (double)(sd * 100.f)),
        all.p[best].at, e->size * 0.09f, glance_side(e, all.p[best].tri));
}

// ---- form: grain that runs across a long piece, and a picture drawn out over a side it was not laid on
typedef struct { double c[3][3], n, relief; V3 lab; float light, light2; uint32_t many, tri; } Grain;
LIST(Grain, Grains);
/// Wood, by its name or where it has none by its colour: what is wrapped or bound runs across by right, and stands out in relief.
static bool wooden(const Glance *e, uint32_t tri, V3 lab, float relief) {
    static const char *const WORDS[] = {"wood", "oak", "pine", "plank", "walnut", "timber", "mahogany", "birch", "beech", "teak", "board", "bamboo", "ebony", "cherry"};
    const Material *a = glance_stuff(e, tri);
    const uint32_t p = AT(e->b->part, tri);
    for (size_t i = 0; i < sizeof WORDS / sizeof *WORDS; i++) if ((a && a->name && strcasestr(a->name, WORDS[i])) || (p < e->b->parts.n && (strcasestr(e->b->parts.p[p].mat, WORDS[i]) || strcasestr(e->b->parts.p[p].name, WORDS[i])))) return true;
    const float hue = atan2f(lab.c[2], lab.c[1]) * 57.29578f, dye = hypotf(lab.c[1], lab.c[2]);
    if (DBG) fprintf(DBG, "hue %.0f dye %.3f relief %.1f\n", (double)hue, (double)dye, (double)relief);
    return hue > 35.f && hue < 88.f && dye > 0.025f && dye < 0.14f && relief < 4.f;
}
typedef struct { V3 at; uint32_t piece, tri; } Ground;
LIST(Ground, Grounds);
/// At how many places of a piece the light changes more along `axis` than by the same step across it: a half where it has no way of its own.
static float along(const Glance *e, const Grounds *of, uint32_t piece, V3 axis, float wide) {
    double by[2] = {0., 0.};
    for (size_t i = 0; i < of->n; i++) {
        const Ground *g = &of->p[i];
        V3 lab, a, b;
        if (g->piece != piece || !glance_read(e, g->tri, g->at, &lab, &a, &b)) continue;
        const V3 n = unit(glance_out(e->s, g->tri)), way = sub(axis, mul(n, dot(axis, n)));
        if (len(way) < 0.7f) continue;
        for (int d = 0; d < 3; d++) {
            const float step = wide / (float)(12 << d);
            float to[2];
            if (!light_in(e, g->tri, g->at, unit(way), n, step, &to[0]) || !light_in(e, g->tri, g->at, unit(cross(n, way)), n, step, &to[1])) continue;
            // One place, one voice: the shade beside a strap is strong and says nothing of the grain.
            const float a_ = fabsf(to[0] - lab.c[0]), c_ = fabsf(to[1] - lab.c[0]);
            if (a_ + c_ > 0.004f) by[a_ < c_] += 1.;
        }
    }
    return by[0] + by[1] > 0. ? (float)(by[0] / (by[0] + by[1])) : 0.5f;
}
static void across(Glance *e) {
    Mem *m = e->m;
    Grains by = {0};
    SIZED(m, by, e->pieces.n);
    FILL(by, ((Grain){.tri = SEE_NONE}));
    for (size_t w = 0; w < GLANCE_VIEWS; w++) {
        const GlanceView *v = &e->view[w];
        for (size_t i = 0; i < v->at.n; i++) {
            if (!v->stuff.p[i] || i % W + 1 >= W || i / W + 1 >= W) continue;
            const uint32_t t = v->seen.tri.p[i], p = AT(e->piece, t);
            const size_t r = i + 1, d = i + W;
            Grain *g = &by.p[p];
            const V3 c = sub(v->at.p[i], AT(e->pieces, p).mid);
            for (int a = 0; a < 3; a++) for (int b = 0; b < 3; b++) g->c[a][b] += (double)c.c[a] * (double)c.c[b];
            g->n += 1.;
            if (!v->stuff.p[r] || !v->stuff.p[d] || AT(e->piece, v->seen.tri.p[r]) != p || AT(e->piece, v->seen.tri.p[d]) != p || dot(v->flat.p[i], v->flat.p[r]) < 0.99f || dot(v->flat.p[i], v->flat.p[d]) < 0.99f) continue;
            g->light += v->lab.p[i].c[0];
            g->light2 += v->lab.p[i].c[0] * v->lab.p[i].c[0];
            g->lab = add(g->lab, v->lab.p[i]);
            g->relief += (double)v->relief.p[i];
            g->many++;
            if (g->tri == SEE_NONE) g->tri = t;
        }
    }
    // A few hundred places of each piece, to read its light from its picture itself and not from pixels that may be coarser.
    Grounds of = {0};
    Ids left = {0};
    SIZED(m, left, e->pieces.n);
    for (size_t p = 0; p < e->pieces.n; p++) left.p[p] = (uint32_t)p * 7;
    for (size_t w = 0; w < GLANCE_VIEWS; w++) for (size_t i = 0; i < e->view[w].at.n; i++) {
        if (!e->view[w].stuff.p[i]) continue;
        const uint32_t p = AT(e->piece, e->view[w].seen.tri.p[i]), each = 1 + AT(e->pieces, p).px / 300;
        if (by.p[p].many >= 60 && (float)AT(e->pieces, p).px >= 0.004f * (float)e->all && ++left.p[p] % each == 0) PUSH(m, of, ((Ground){e->view[w].at.p[i], p, e->view[w].seen.tri.p[i]}));
    }
    uint32_t wrong = 0, best = 0, right = 0;
    size_t many = 0;
    float most_ = 0.f, part = 0.f;
    V3 way = {{0.f, 0.f, 0.f}};
    for (size_t p = 0; p < by.n; p++) {
        Grain *g = &by.p[p];
        if (g->many < 60 || (float)e->pieces.p[p].px / (float)or1(e->all) < 0.004f || !wooden(e, g->tri, mul(g->lab, 1.f / (float)g->many), (float)(g->relief / (double)g->many))) continue;
        for (int a = 0; a < 3; a++) for (int b = 0; b < 3; b++) g->c[a][b] /= g->n;
        double one, two;
        const V3 axis = longest(g->c, &one);
        for (int a = 0; a < 3; a++) for (int b = 0; b < 3; b++) g->c[a][b] -= one * (double)axis.c[a] * (double)axis.c[b];
        longest(g->c, &two);
        const double mean = (double)g->light / (double)g->many;
        const float sd = (float)sqrt(most((double)g->light2 / (double)g->many - mean * mean, 0.)), goes = along(e, &of, (uint32_t)p, axis, 3.5f * (float)sqrt(two));
        if (DBG) fprintf(DBG, "piece %zu px %u long %.2f sd %.3f goes %.2f many %u\n", p, e->pieces.p[p].px, one / two, (double)sd, (double)goes, g->many);
        if (!(one > 7. * two) || sd < 0.012f) continue;
        const uint32_t px = e->pieces.p[p].px;
        if (goes > 0.65f) { wrong += px; many++; if ((float)px > most_) { most_ = (float)px; best = (uint32_t)p; part = goes; way = axis; } }
        else if (goes < 0.4f) right += px;
    }
    (void)way;
    const float is = (float)wrong / (float)or1(e->all) * ((float)wrong / (float)or1(wrong + right) > 0.3f ? 1.f : 0.f);
    glance_number(e, GLANCE_FORM, is, 0.05f, "of what is seen is a long wooden piece whose grain runs across it");
    if (!many) return;
    const GlancePiece *q = &e->pieces.p[best];
    glance_found(e, GLANCE_FORM, is / 0.05f * 1.f, is * 2.f, glance_part(e, by.p[best].tri), TELL("its grain runs across its length, not along it (%.0f %% of the change in light is lengthwise)%s", (double)(part * 100.f), many > 1 ? TELL("; so on %zu more pieces", many - 1) : ""), q->mid, len(sub(q->hi, q->lo)) * 0.3f, glance_side(e, by.p[best].tri));
}
static void smeared(Glance *e) {
    Mem *m = e->m;
    if (!e->uv) return;
    // Of each pixel: how much longer its picture is drawn one way than the other, where the picture has something to show.
    size_t n = 0, best = 0, v_ = 0;
    float most_ = 0.f, sum = 0.f, shows = 0.f;
    Flags off = {0};
    Floats far = {0};
    Ids to = {0};
    for (size_t w = 0; w < GLANCE_VIEWS; w++) {
        const GlanceView *v = &e->view[w];
        off.n = 0;
        size_t here = 0;
        for (size_t i = 0; i < v->at.n; i++) {
            bool bad = false;
            if (v->stuff.p[i]) {
                const size_t t = v->seen.tri.p[i];
                const Material *a = glance_stuff(e, t);
                if (a && a->color_map.of && a->color_map.of->wide > 4) {
                    const Tri3 q = review_tri(e->s, t);
                    const V3 e1 = sub(q.p[1], q.p[0]), e2 = sub(q.p[2], q.p[0]);
                    const float hx = (float)a->color_map.of->wide, hy = (float)a->color_map.of->high;
                    const V2 u0 = AT(*e->uv, t * 3), u1 = AT(*e->uv, t * 3 + 1), u2 = AT(*e->uv, t * 3 + 2);
                    const float d1[2] = {(u1.c[0] - u0.c[0]) * hx, (u1.c[1] - u0.c[1]) * hy}, d2[2] = {(u2.c[0] - u0.c[0]) * hx, (u2.c[1] - u0.c[1]) * hy}, det = d1[0] * d2[1] - d1[1] * d2[0];
                    if (len(cross(e1, e2)) > 1e-16f) {
                        // Across the surface by the picture's own two ways; one that has no width is drawn out without end.
                        const V3 x = sub(mul(e1, d2[1]), mul(e2, d1[1])), y = sub(mul(e2, d1[0]), mul(e1, d2[0]));
                        const double E = (double)dot(x, x), M = (double)dot(x, y), G = (double)dot(y, y), h = sqrt((E - G) * (E - G) + 4. * M * M), ratio = sqrt((E + G + h) / most(E + G - h, 1e-30));
                        bad = ratio > 3.2 || !(fabsf(det) > 1e-9f);
                        if (bad) { sum += (float)least(ratio, 50.); if (i % W + 1 < W && v->stuff.p[i + 1]) shows += fabsf(v->lab.p[i + 1].c[0] - v->lab.p[i].c[0]); }
                    }
                }
            }
            here += bad;
            PUSH(m, off, !bad);
        }
        n += here;
        if (!here) continue;
        subject_far(m, off.p, W, W, e->threads, &far, &to);
        for (size_t i = 0; i < far.n; i++) if (far.p[i] > most_) { most_ = far.p[i]; best = i; v_ = w; }
    }
    // Of one colour nothing is seen to be drawn out.
    const float is = shows > 0.02f * (float)n ? (float)n / (float)or1(e->all) : 0.f;
    if (e->told[GLANCE_FORM].is < 0.05f && is / 0.08f > e->told[GLANCE_FORM].is / 0.05f) glance_number(e, GLANCE_FORM, is, 0.08f, "of what is seen has its picture drawn out more than 3 to 1");
    if (!n || !(most_ > 2.f)) return;
    const GlanceView *v = &e->view[v_];
    glance_found(e, GLANCE_FORM, is / 0.08f, is, glance_part(e, AT(v->seen.tri, best)), TELL("its picture is drawn out about %.0f to 1 over %.0f %% of what is seen: streaks that take no notice of the form", (double)(sum / (float)n), (double)(is * 100.f)), AT(v->at, best), mostf(most_ * see_pixel(&v->cam, W, AT(v->seen.z, best)) * 1.5f, e->size * 0.08f), v_);
}

// ---- dark, even
static void colours(Glance *e) {
    Mem *m = e->m;
    enum { TALLY = 64 };
    double all = 0., dark = 0., tally[TALLY] = {0.}, mean[3] = {0., 0., 0.}, near = 0., bare = 0.;
    size_t mats = 0, pieces = 0, at[2] = {0, 0}, v_ = 0;
    Flags has = {0};
    SIZED(m, has, (e->b->looks.n ? e->b->looks.n : 1));
    FILL(has, 0);
    for (size_t w = 0; w < GLANCE_VIEWS; w++) for (size_t i = 0; i < e->view[w].at.n; i++) {
        const GlanceView *v = &e->view[w];
        if (!v->stuff.p[i]) continue;
        const float l = v->lab.p[i].c[0];
        all += 1.;
        // As much light as coal gives back: two hundredths.
        dark += l < 0.2715f;
        tally[place(within((double)l * (double)TALLY, 0., (double)TALLY - 1.))] += 1.;
        for (int k = 0; k < 3; k++) mean[k] += (double)v->lab.p[i].c[k];
        const Material *a = glance_stuff(e, v->seen.tri.p[i]);
        bare += a && a->metal > 0.5f && !a->orm_map.of;
        const size_t s = e->slot ? AT(*e->slot, v->seen.tri.p[i]) : 0;
        if (s < has.n) has.p[s] = 1;
    }
    if (!(all > 0.)) return;
    for (int k = 0; k < 3; k++) mean[k] /= all;
    for (size_t i = 0; i < has.n; i++) mats += has.p[i];
    for (size_t i = 0; i < e->pieces.n; i++) pieces += (float)e->pieces.p[i].px > 0.02f * (float)e->all;
    const V3 mid = v3((float)mean[0], (float)mean[1], (float)mean[2]);
    for (size_t w = 0; w < GLANCE_VIEWS; w++) for (size_t i = 0; i < e->view[w].at.n; i++) if (e->view[w].stuff.p[i]) near += glance_far(e->view[w].lab.p[i], mid) < 0.035f;
    double run = 0., half = 0.;
    for (int k = 0; k < TALLY; k++) { run += tally[k]; if (run * 2. >= all) { half = ((double)k + .5) / (double)TALLY; break; } }
    const float is = (float)(dark / all), one = (float)(near / all);
    // The middle of what is seen from its front left, for the picture.
    const GlanceView *v = &e->view[1];
    size_t n = 0;
    float far = FLT_MAX;
    for (size_t i = 0; i < v->at.n; i++) if (v->stuff.p[i]) { at[0] += i % W; at[1] += i / W; n++; }
    size_t mid_ = SIZE_MAX;
    for (size_t i = 0; n && i < v->at.n; i++) if (v->stuff.p[i]) { const float d = hypotf((float)(i % W) - (float)at[0] / (float)n, (float)(i / W) - (float)at[1] / (float)n); if (d < far) { far = d; mid_ = i; } }
    (void)v_;
    glance_number(e, GLANCE_DARK, is, 0.6f, "of what is seen is darker than coal");
    // One body of one stuff may well be of one colour, a pot or a statue, and so may many of one kind (pebbles, twigs, reeds) and what is all of one bare metal.
    const bool should = mats >= 2 || (bare * 2. < all && glance_kinds(e) >= 2);
    glance_number(e, GLANCE_EVEN, should ? one : 0.f, 0.95f, "of what is seen is within a shade of one colour");
    if (mid_ == SIZE_MAX) return;
    const uint32_t tri = v->seen.tri.p[mid_];
    glance_found(e, GLANCE_DARK, is / 0.6f, is, glance_part(e, tri), TELL("%.0f %% of what is seen is darker than coal (gives back under 2 %% of the light); the middle of it gives back %.1f %%", (double)(is * 100.f), half * half * half * 100.), AT(v->at, mid_), e->size * 0.3f, 1);
    if (should) glance_found(e, GLANCE_EVEN, one / 0.95f, 0.4f, glance_part(e, tri), TELL("all of one colour: %.0f %% of what is seen is within a shade of it, over %zu bodies%s", (double)(one * 100.f), pieces, mats > 1 ? TELL(" and %zu stuffs", mats) : ""), AT(v->at, mid_), e->size * 0.3f, 1);
}

void glance_paint(Glance *e) { blotch(e); wear(e); across(e); smeared(e); colours(e); }
