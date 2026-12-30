#include <float.h>
#include <stdlib.h>
#include "motion/move.h"

static int by_size(const void *a, const void *b) { int32_t x = rank(*(const float *)a), y = rank(*(const float *)b); return (x > y) - (x < y); }
static void in_order(Floats v) { if (v.n) qsort(v.p, v.n, sizeof *v.p, by_size); }
static double nearly(float x, float by) { return limb_near((double)x, (double)by); }
static float dot4(Quat a, Quat b) { float s = -0.f; for (int k = 0; k < 4; k++) s += a.c[k] * b.c[k]; return s; }
static float part_of(size_t k, size_t a, size_t b) { return (float)(k - a) / (float)(b - a); }

// ---- poses that are not there
/// One bone through the clip, and what of it is asked: its turns, or its places.
typedef struct { const Trs *p; bool places; } Track;
static float spun(const Trs *p, size_t a, size_t b) { return quat_degrees(quat_mul(quat_inv(p[a].r), p[b].r)); }
static float apart(Track t, size_t a, size_t b) { return t.places ? len(sub(t.p[a].t, t.p[b].t)) : spun(t.p, a, b); }
static float off(Track t, size_t k, size_t a, size_t b) {
    float x = part_of(k, a, b);
    return t.places ? len(sub(t.p[k].t, lerp(t.p[a].t, t.p[b].t, x))) : quat_degrees(quat_mul(quat_inv(quat_slerp(t.p[a].r, t.p[b].r, x)), t.p[k].r));
}
typedef struct { size_t a, b; float far; } Leap;
LIST(Leap, Leaps);
/// The two ends of each short leap away and back: frames between them are off the way from one to the other, by more than `least`, and got
/// there and back in a frame, while all is calm around.
static Leaps leaps_in(Mem *m, size_t n, size_t frames, float least, Track t) {
    Floats step = {0};
    Leaps out = {0};
    for (size_t i = 1; i < n; i++) PUSH(m, step, apart(t, i - 1, i));
    for (size_t a = 0; a + 2 < n;) {
        bool found = false;
        if (step.p[a] > least * 0.4f) {
            // The shortest that explains it.
            size_t end = a + frames + 2 < n ? a + frames + 2 : n;
            for (size_t b = a + 2; b < end; b++) {
                float far = 0.f, calm = 0.f;
                for (size_t k = a + 1; k < b; k++) far = mostf(far, off(t, k, a, b));
                for (size_t k = a > 3 ? a - 3 : 0; k < a; k++) calm = mostf(calm, step.p[k]);
                for (size_t k = b; k < b + 3 && k < n - 1; k++) calm = mostf(calm, step.p[k]);
                if (far > least && step.p[a] > far * 0.45f && step.p[b - 1] > far * 0.45f && calm < far * 0.35f && apart(t, a, b) < far * 0.5f) {
                    PUSH(m, out, (Leap){a, b, far});
                    a = b;
                    found = true;
                    break;
                }
            }
        }
        if (!found) a++;
    }
    return out;
}
typedef struct { Trs *p; size_t leaps, flips; float worst; bool is; float shakes, far; } Mended;
LIST(Mended, Mendeds);
typedef struct { const Figure *f; Clip *c; size_t n, frames; float scale, much; Mendeds out; size_t most; float least; Floats heard; Quats turns; } Cleaning;
static float missed(Quat x, Quat y) { return quat_degrees(quat_mul(quat_inv(x), y)); }
static void popped(void *of, size_t from, size_t to) {
    Cleaning *w = of;
    size_t n = w->n;
    for (size_t j = from; j < to; j++) {
        Mem own, *m = &own;
        mem_open(m);
        Mended *o = &AT(w->out, j);
        Trs *p = o->p;
        // Over and back: one turn put in at a frame, and taken out again at a later one.
        Ats jumps = {0};
        for (size_t i = 1; i < n; i++) {
            float around = 0.f;
            for (size_t k = i > 4 ? i - 4 : 0; k < i + 4 && k < n; k++) if (k > 0 && k != i) around = mostf(around, spun(p, k - 1, k));
            if (spun(p, i - 1, i) > 45.f + around * 3.f) PUSH(m, jumps, i);
        }
        for (size_t at = 0; at + 1 < jumps.n;) {
            size_t a = jumps.p[at], b = jumps.p[at + 1];
            // Put in on the bone's own side or its parent's, whichever fits: it was one and the same turn.
            Quat x = quat_mul(quat_inv(p[a - 1].r), p[a].r), y = quat_mul(quat_inv(p[b].r), p[b - 1].r), ux = quat_mul(p[a].r, quat_inv(p[a - 1].r)), uy = quat_mul(p[b - 1].r, quat_inv(p[b].r));
            bool side = missed(x, y) <= missed(ux, uy);
            if (!side) { x = ux; y = uy; }
            if (missed(x, y) < 30.f && b - a > 1) {
                for (size_t k = a; k < b; k++) { Quat q = quat_inv(quat_slerp(x, y, (float)(k - a) / (float)(b - a - 1))); p[k].r = quat_norm(side ? quat_mul(p[k].r, q) : quat_mul(q, p[k].r)); }
                o->flips++;
                at += 2;
            } else at++;
        }
        Leaps found = leaps_in(m, n, w->frames, 8.f, (Track){p, false});
        for (size_t i = 0; i < found.n; i++) {
            Leap s = found.p[i];
            Quat x = p[s.a].r, y = p[s.b].r;
            for (size_t k = s.a + 1; k < s.b; k++) p[k].r = quat_slerp(x, y, part_of(k, s.a, s.b));
            o->worst = mostf(o->worst, s.far);
        }
        Leaps moves = leaps_in(m, n, w->frames, 0.03f * w->scale, (Track){p, true});
        for (size_t i = 0; i < moves.n; i++) { Leap s = moves.p[i]; V3 x = p[s.a].t, y = p[s.b].t; for (size_t k = s.a + 1; k < s.b; k++) p[k].t = lerp(x, y, part_of(k, s.a, s.b)); }
        o->leaps = found.n + moves.n;
        mem_close(m);
    }
}
/// Every bone's way through the clip, a list of its own each.
static void tracks(Mem *m, Cleaning *w) {
    size_t cap = 0, all = w->f->joints.n;
    Trs *t = mem_grow(m, NULL, &cap, all * w->n, sizeof *t);
    for (size_t j = 0; j < all; j++) {
        PUSH(m, w->out, (Mended){.p = t + j * w->n});
        for (size_t i = 0; i < w->n; i++) t[j * w->n + i] = AT(w->c->frames.p[i], j);
    }
}
static void put_back(const Cleaning *w, size_t j) { for (size_t i = 0; i < w->n; i++) w->c->frames.p[i].p[j] = w->out.p[j].p[i]; }
/// Leaps mended with the way between their ends, and bones that turn over for a while turned back.
static Json pops(Mem *mem, Mem *m, const Figure *f, Clip *c, unsigned threads) {
    Cleaning w = {.f = f, .c = c, .n = c->frames.n, .frames = place((double)roundf(c->fps * 0.1f)), .scale = motion_scale(f, rig_stands(m, f))};
    if (!w.frames) w.frames = 1;
    tracks(m, &w);
    share(w.out.n, 1, threads, popped, &w);
    size_t leaps = 0, flips = 0, most_ = 0;
    float worst = 0.f;
    for (size_t j = 0; j < w.out.n; j++) {
        const Mended *o = &w.out.p[j];
        if (!(o->leaps + o->flips)) continue;
        put_back(&w, j);
        leaps += o->leaps;
        flips += o->flips;
        worst = mostf(worst, o->worst);
        if (o->leaps + o->flips > most_) most_ = o->leaps + o->flips;
    }
    JsonPairs v = {0};
    member_tell(mem, &v, "mended", member_whole(mem, leaps));
    member_tell(mem, &v, "turned_back", member_whole(mem, flips));
    if (most_) {
        // Those with the most to mend first.
        Jsons names = {0};
        for (size_t many = most_; many > 0 && names.n < 6; many--) for (size_t j = 0; j < w.out.n && names.n < 6; j++) if (w.out.p[j].leaps + w.out.p[j].flips == many) PUSH(mem, names, limb_said(f->joints.p[j].name));
        member_tell(mem, &v, "bones", (Json){.kind = JSON_LIST, .n = names.n, .list = names.p});
        member_tell(mem, &v, "worst_degrees", member_real(mem, nearly(worst, 10.f)));
    }
    return limb_object(v);
}

// ---- shaking
static float differ(Floats *d, Floats *a, int times, float whole_) {
    for (int k = 0; k < times; k++) { for (size_t i = 0; i + 1 < d->n; i++) d->p[i] = d->p[i + 1] - d->p[i]; d->n--; }
    a->n = d->n;
    for (size_t i = 0; i < d->n; i++) a->p[i] = fabsf(d->p[i]);
    in_order(*a);
    // Noise is there all through and spread as chance spreads it; what a body does comes and goes. So by the middle, or by the quieter ones
    // if those say less, and not at all if they say much less.
    float tenth = AT(*a, a->n / 10) / 0.1257f, quarter = AT(*a, a->n / 4) / 0.3186f, half = AT(*a, a->n / 2) / 0.6745f;
    float some = quarter / mostf(half, 1e-12f), few = tenth / mostf(half, 1e-12f);
    return leastf(half, quarter) * clamp01f((some - 0.4f) / 0.25f) * clamp01f((few - 0.25f) / 0.3f) / sqrtf(whole_);
}
/// How much numbers read one after another shake: what is left of them after everything a body can do in so short a time.
static float noise(Floats v) {
    if (v.n < 13) return 0.f;
    Mem own;
    mem_open(&own);
    // Differences of differences: a swing of three a second leaves a thousandth of itself in the sixth, noise thirty times itself.
    Floats d = {0}, a = {0};
    SIZED(&own, d, v.n);
    SIZED(&own, a, v.n);
    copy(d.p, v.p, v.n * sizeof *v.p);
    float six = differ(&d, &a, 6, 924.f), eight = differ(&d, &a, 2, 12870.f);
    mem_close(&own);
    // Noise says the same in both; quick limbs say less the further one looks.
    return six > 0.f ? six * clamp01f((eight / six - 0.45f) / 0.3f) : 0.f;
}
typedef struct { const Poses *g; float *out; } Shaking;
static void shaking(void *of, size_t from, size_t to) {
    Shaking *s = of;
    for (size_t j = from; j < to; j++) {
        Mem own;
        mem_open(&own);
        float all = -0.f;
        for (int k = 0; k < 3; k++) { Floats v = {0}; for (size_t i = 0; i < s->g->n; i++) PUSH(&own, v, AT(s->g->p[i], j).t.c[k]); float x = noise(v); all += x * x; }
        s->out[j] = sqrtf(all);
        mem_close(&own);
    }
}
/// How far, in metres, the bone that shakes most shakes, over the whole clip.
static float shake(const Figure *f, const Clip *c, unsigned threads) {
    Mem own, *m = &own;
    mem_open(m);
    Poses g = {0};
    Floats each = {0};
    for (size_t i = 0; i < c->frames.n; i++) PUSH(m, g, rig_where(m, f, c->frames.p[i]));
    SIZED(m, each, f->joints.n);
    Shaking s = {&g, each.p};
    share(each.n, 1, threads, shaking, &s);
    float o = 0.f;
    for (size_t j = 0; j < each.n; j++) o = mostf(o, each.p[j]);
    mem_close(m);
    return o;
}
/// `n` rows of `wide` numbers each.
typedef struct { const float *v; int64_t n; int wide; bool looped; } Rows;
static void row_at(const Rows *r, int64_t i, float *out) {
    if (i < 0 || i >= r->n) {
        if (!r->looped) {
            // On past an end as it came there.
            int64_t k = i < 0 ? 0 : r->n - 1, q = 2 * k - i;
            q = q < 0 ? 0 : q > r->n - 1 ? r->n - 1 : q;
            for (int x = 0; x < r->wide; x++) out[x] = 2.f * r->v[k * r->wide + x] - r->v[q * r->wide + x];
            return;
        }
        i = remi(i, r->n - 1);
    }
    for (int x = 0; x < r->wide; x++) out[x] = r->v[i * r->wide + x];
}
static float weighed(int64_t k, float h, float all) { return 3.f * (3.f * h * h + 3.f * h - 1.f - 5.f * (float)(k * k)) / all; }
/// A curve of the second order laid through `2 h + 1` frames, read at the middle one.
static float fitted(const Rows *r, int64_t i, int64_t h, float *out) {
    float hf = (float)h, all = (2.f * hf - 1.f) * (2.f * hf + 1.f) * (2.f * hf + 3.f), a[4];
    for (int x = 0; x < r->wide; x++) out[x] = 0.f;
    for (int64_t k = -h; k <= h; k++) { float w = weighed(k, hf, all); row_at(r, i + k, a); for (int x = 0; x < r->wide; x++) out[x] = out[x] + a[x] * w; }
    return sqrtf(weighed(0, hf, all));
}
/// The numbers smoothed, each frame over as wide a stretch as says the same as a narrower one within its noise `s`: wide where a body is still
/// or goes evenly, not at all through a blow.
static void smooth(Mem *m, const Rows *r, const float *s, float much, size_t most_, float *out) {
    size_t n = (size_t)r->n, wide_ = (size_t)r->wide;
    LIST(int64_t, Wides);
    Wides wide = {0};
    for (size_t i = 0; i < n; i++) {
        float lo[4], hi[4], got[4];
        for (int x = 0; x < 4; x++) { lo[x] = -FLT_MAX; hi[x] = FLT_MAX; }
        int64_t best = 1;
        for (int64_t h = 1; h <= (int64_t)most_; h++) {
            float spread = fitted(r, (int64_t)i, h, got);
            bool out_ = false;
            for (int x = 0; x < r->wide; x++) { float by = 2.f * much * spread * s[x]; lo[x] = mostf(lo[x], got[x] - by); hi[x] = leastf(hi[x], got[x] + by); }
            for (int x = 0; x < r->wide; x++) out_ |= lo[x] > hi[x];
            if (out_) break;
            best = h;
        }
        PUSH(m, wide, best);
    }
    // From one frame to the next by one at most, or the change itself would show.
    for (size_t i = 1; i < n; i++) if (wide.p[i] > wide.p[i - 1] + 1) wide.p[i] = wide.p[i - 1] + 1;
    for (size_t i = n - 1; i >= 1; i--) if (wide.p[i - 1] > wide.p[i] + 1) wide.p[i - 1] = wide.p[i] + 1;
    for (size_t i = 0; i < n; i++) if (wide.p[i] < 2) copy(out + i * wide_, r->v + i * wide_, wide_ * sizeof *out); else fitted(r, (int64_t)i, wide.p[i], out + i * wide_);
    if (r->looped) copy(out + (n - 1) * wide_, out, wide_ * sizeof *out);
}
static float four(const float *s) { float o = -0.f; for (int k = 0; k < 4; k++) o += s[k] * s[k]; return sqrtf(o); }
static void heard(void *of, size_t from, size_t to) {
    Cleaning *w = of;
    for (size_t j = from; j < to; j++) {
        Mem own;
        mem_open(&own);
        // Each bone's turns, none of them written the other way about, and how much they shake.
        Quat *q = &AT(w->turns, j * w->n);
        for (size_t i = 0; i < w->n; i++) { q[i] = w->out.p[j].p[i].r; if (i && dot4(q[i], q[i - 1]) < 0.f) for (int k = 0; k < 4; k++) q[i].c[k] = -q[i].c[k]; }
        for (size_t k = 0; k < 4; k++) { Floats v = {0}; for (size_t i = 0; i < w->n; i++) PUSH(&own, v, q[i].c[k]); AT(w->heard, j * 4 + k) = noise(v); }
        mem_close(&own);
    }
}
static void steadied(void *of, size_t from, size_t to) {
    Cleaning *w = of;
    size_t n = w->n;
    for (size_t j = from; j < to; j++) {
        Mem own, *m = &own;
        mem_open(m);
        Mended *o = &w->out.p[j];
        const Quat *turns = &AT(w->turns, j * n);
        bool still = true;
        for (size_t i = 0; i < n && still; i++) still = same_quat(turns[i], turns[0]);
        float s[4], to_[3];
        for (size_t k = 0; k < 4; k++) s[k] = still ? 0.f : mostf(w->heard.p[j * 4 + k], w->least);
        o->shakes = 2.f * to_degrees(four(s));
        Floats v = {0};
        SIZED(m, v, n * 3);
        for (size_t k = 0; k < 3; k++) { Floats one = {0}; for (size_t i = 0; i < n; i++) PUSH(m, one, v.p[i * 3 + k] = o->p[i].t.c[k]); to_[k] = noise(one); }
        bool turned_ = o->shakes > 0.015f, moved = len(v3(to_[0], to_[1], to_[2])) > 5e-5f * w->scale;
        o->is = turned_ || moved;
        Floats got = {0};
        SIZED(m, got, n * 4);
        if (turned_) {
            Rows r = {&turns[0].c[0], (int64_t)n, 4, w->c->looped && dot4(turns[0], turns[n - 1]) > 0.f};
            smooth(m, &r, s, w->much, w->most, got.p);
            for (size_t i = 0; i < n; i++) {
                Quat q;
                copy(q.c, got.p + i * 4, sizeof q.c);
                q = quat_norm(q);
                o->far = mostf(o->far, quat_degrees(quat_mul(quat_inv(o->p[i].r), q)));
                o->p[i].r = q;
            }
        }
        if (moved) {
            Rows r = {v.p, (int64_t)n, 3, w->c->looped};
            smooth(m, &r, to_, w->much, w->most, got.p);
            for (size_t i = 0; i < n; i++) copy(o->p[i].t.c, got.p + i * 3, sizeof o->p[i].t.c);
        }
        mem_close(m);
    }
}
static JsonPairs jitter(Mem *mem, Mem *m, const Figure *f, Clip *c, float much, unsigned threads) {
    Cleaning w = {.f = f, .c = c, .n = c->frames.n, .much = much, .scale = motion_scale(f, rig_stands(m, f)), .most = place((double)roundf(c->fps * 0.3f))};
    if (w.most > w.n / 2) w.most = w.n / 2;
    tracks(m, &w);
    SIZED(m, w.turns, f->joints.n * w.n);
    SIZED(m, w.heard, f->joints.n * 4);
    share(f->joints.n, 1, threads, heard, &w);
    // Where most of a body shakes, none of it is still: one that says so was heard wrong.
    Floats all = {0};
    for (size_t j = 0; j < f->joints.n; j++) PUSH(m, all, four(&w.heard.p[j * 4]));
    in_order(all);
    w.least = AT(all, all.n / 2) * 0.35f;
    share(f->joints.n, 1, threads, steadied, &w);
    size_t bones = 0;
    float worst = 0.f, far = 0.f;
    const char *of = "";
    for (size_t j = 0; j < w.out.n; j++) {
        const Mended *o = &w.out.p[j];
        if (!o->is) continue;
        put_back(&w, j);
        bones++;
        far = mostf(far, o->far);
        if (o->shakes > worst) { worst = o->shakes; of = f->joints.p[j].name; }
    }
    JsonPairs v = {0}, most_ = {0};
    member_tell(mem, &v, "bones", member_whole(mem, bones));
    if (bones) {
        member_tell(mem, &most_, "bone", limb_said(of));
        member_tell(mem, &most_, "degrees", member_real(mem, nearly(worst, 100.f)));
        member_tell(mem, &v, "most", limb_object(most_));
        member_tell(mem, &v, "changed_degrees", member_real(mem, nearly(far, 10.f)));
    }
    return v;
}

// ---- the floor, and wandering
/// The bone that carries all others and moves: the hips, or the first bone.
static size_t body_of(Mem *m, const Figure *f) { size_t j = member_find(moved_plains(m, f), "pelvis"); return j == NO_BONE ? 0 : j; }
static Json pair_of(Mem *mem, float a, float b) {
    Jsons l = {0};
    PUSH(mem, l, member_real(mem, nearly(a, 100.f)));
    PUSH(mem, l, member_real(mem, nearly(b, 100.f)));
    return (Json){.kind = JSON_LIST, .n = 2, .list = l.p};
}
/// A steady wander from the clip's start to its end taken out: where it is, how high, which way it faces.
static bool drift(Mem *mem, Mem *m, const Figure *f, Clip *c, Json *out, const char **why) {
    size_t b = body_of(m, f), n = c->frames.n;
    Trs first = member_at(f, c->frames.p[0], b), last = member_at(f, c->frames.p[n - 1], b);
    V3 d = sub(last.t, first.t);
    Quat turned_ = quat_yaw(quat_mul(last.r, quat_inv(first.r)));
    float by = 2.f * atan2f(turned_.c[2], turned_.c[3]);
    by = fmodf(by + PIf, TAUf);
    by = (by < 0.f ? by + TAUf : by) - PIf;
    float scale = motion_scale(f, rig_stands(m, f)), far = hypotf(d.c[0], d.c[1]);
    if (far > 0.6f * scale || to_degrees(fabsf(by)) > 40.f) {
        *why = rig_words(mem, "clean() `drift` is for a clip that means to stay: this one goes %.2f m and turns %.0f degrees; loop= cuts a cycle out of a walk, in_place() keeps it over one spot", (double)far, (double)to_degrees(by));
        return false;
    }
    for (size_t i = 0; i < n; i++) {
        float x = (float)i / (float)(n - 1);
        Trs t = member_at(f, c->frames.p[i], b);
        // Turned about where it stands, then put back.
        t = (Trs){.t = sub(t.t, mul(d, x)), .r = quat_norm(quat_mul(quat_axis(ZWAY, -by * x), t.r)), .s = t.s};
        member_global(f, c->frames.p[i], b, &t);
    }
    JsonPairs v = {0};
    member_tell(mem, &v, "cm", member_real(mem, nearly(far * 100.f, 10.f)));
    member_tell(mem, &v, "height_cm", member_real(mem, nearly(d.c[2] * 100.f, 10.f)));
    member_tell(mem, &v, "degrees", member_real(mem, nearly(to_degrees(by), 10.f)));
    *out = limb_object(v);
    return true;
}

// ---- a loop
typedef struct { size_t n, bones, a, b, skip; const V3 *at, *goes; const size_t *from; float *cost; } Cutting;
static float unlike(const V3 *x, const V3 *y, size_t n) { float s = -0.f; for (size_t k = 0; k < n; k++) { V3 d = sub(x[k], y[k]); s += d.c[0] * d.c[0] + d.c[1] * d.c[1] + d.c[2] * d.c[2]; } return s; }
static float cost(const Cutting *k, size_t i, size_t j) { size_t n = k->bones; return sqrtf((unlike(k->at + i * n, k->at + j * n, n) + unlike(k->goes + i * n, k->goes + j * n, n)) / (float)n); }
static void costs(void *of, size_t from, size_t to) {
    Cutting *k = of;
    for (size_t r = from; r < to; r++) { size_t i = r * k->skip, at = k->from[r]; for (size_t j = i + k->a; j <= i + k->b && j < k->n; j += k->skip) k->cost[at++] = cost(k, i, j); }
}
/// The stretch whose end is most like its start, as it is and as it moves, cut out and closed. Where the body goes over the ground meanwhile,
/// that is taken out: it stays over one spot.
static bool cut(Mem *mem, Mem *m, const Figure *f, Clip *c, D2 long_, unsigned threads, Json *out, const char **why) {
    size_t n = c->frames.n;
    double fps = (double)c->fps;
    Cutting k = {.n = n, .a = place(most(round(long_.c[0] * fps), 4.)), .b = place(round(long_.c[1] * fps)), .skip = n / 900 ? n / 900 : 1};
    if (k.b > n - 1) k.b = n - 1;
    if (k.a > k.b) { *why = rig_words(mem, "clean() `loop` of %.2f s at least does not fit a clip of %.2f s", long_.c[0], (double)clip_length(c)); return false; }
    size_t at = body_of(m, f);
    // Where each bone is from where the hips stand, fingers left out: they are many and say little.
    Words plain = moved_plains(m, f);
    static const char *const FINE[8] = {"thumb", "index", "middle", "ring", "pinky", "metacarpal", "ik_", "twist"};
    Ats bones = {0};
    for (size_t j = 0; j < f->joints.n; j++) { bool fine = false; for (int q = 0; q < 8; q++) fine |= strstr(plain.p[j], FINE[q]) != NULL; if (!fine) PUSH(m, bones, j); }
    k.bones = bones.n;
    V3s places = {0}, goes = {0};
    for (size_t i = 0; i < n; i++) { Pose g = rig_where(m, f, c->frames.p[i]); V3 h = AT(g, at).t; h.c[2] = 0.f; for (size_t q = 0; q < bones.n; q++) PUSH(m, places, sub(g.p[bones.p[q]].t, h)); }
    // How each will have moved in a tenth of a second, as far as the clip says.
    size_t ahead = place(round(fps * 0.05));
    if (!ahead) ahead = 1;
    for (size_t i = 0; i < n; i++) {
        size_t x = i > ahead ? i - ahead : 0, y = i + ahead < n - 1 ? i + ahead : n - 1;
        for (size_t q = 0; q < bones.n; q++) PUSH(m, goes, mul(sub(places.p[y * bones.n + q], places.p[x * bones.n + q]), 2.f * (float)ahead / (float)(y - x)));
    }
    k.at = places.p;
    k.goes = goes.p;
    // Long takes are looked through coarsely first.
    Ats from = {0};
    size_t many = 0, rows = k.a < n ? (n - k.a + k.skip - 1) / k.skip : 0;
    for (size_t r = 0; r < rows; r++) { size_t i = r * k.skip, end = i + k.b < n - 1 ? i + k.b : n - 1; PUSH(m, from, many); many += (end - (i + k.a)) / k.skip + 1; }
    Floats all = {0};
    SIZED(m, all, many);
    k.from = from.p;
    k.cost = all.p;
    share(rows, 4, threads, costs, &k);
    float best = FLT_MAX, scale = motion_scale(f, rig_stands(m, f)), of = 0.f;
    for (size_t q = 0; q < many; q++) best = leastf(best, all.p[q]);
    // Of those that meet as well, the longest: it repeats itself least.
    bool found = false;
    size_t i = 0, j = 0;
    for (size_t r = 0; r < rows; r++) for (size_t q = from.p[r], s = 0; q < (r + 1 < rows ? from.p[r + 1] : many); q++, s++) {
        size_t x = r * k.skip, y = x + k.a + s * k.skip;
        float w = all.p[q];
        if (!(w <= best * 1.25f + 0.002f * scale)) continue;
        if (!found || y - x > j - i || (y - x == j - i && (rank(w) < rank(of) || (rank(w) == rank(of) && x <= i)))) { found = true; i = x; j = y; of = w; }
    }
    if (!found) { *why = "clean() found no loop"; return false; }
    if (k.skip > 1) {
        size_t i0 = i > k.skip ? i - k.skip : 0, i1 = i + k.skip < n - 1 ? i + k.skip : n - 1, j0 = j > k.skip ? j - k.skip : 0, j1 = j + k.skip < n - 1 ? j + k.skip : n - 1;
        found = false;
        for (size_t x = i0; x <= i1; x++) for (size_t y = j0; y <= j1; y++) {
            if (y < x || y - x < k.a || y - x > k.b) continue;
            float w = cost(&k, x, y);
            if (!found || rank(w) < rank(of)) { found = true; of = w; i = x; j = y; }
        }
    }
    float gone = cost(&k, i, j);
    Poses frames = {0};
    for (size_t q = i; q <= j; q++) PUSH(mem, frames, c->frames.p[q]);
    c->frames = frames;
    if (c->morphs.n) { FloatsList morphs = {0}; for (size_t q = i; q <= j; q++) PUSH(mem, morphs, AT(c->morphs, q)); c->morphs = morphs; }
    c->looped = true;
    V3 went = sub(member_at(f, frames.p[j - i], at).t, member_at(f, frames.p[0], at).t);
    float far = hypotf(went.c[0], went.c[1]);
    if (far > 0.1f * scale && !meet_in_place(mem, f, c, why)) return false;
    meet_ends(mem, c, least((double)clip_length(c) * 0.25, 0.25));
    JsonPairs v = {0};
    member_tell(mem, &v, "from", member_real(mem, nearly((float)i / c->fps, 1000.f)));
    member_tell(mem, &v, "to", member_real(mem, nearly((float)j / c->fps, 1000.f)));
    member_tell(mem, &v, "missed_cm", member_real(mem, nearly(gone * 100.f, 100.f)));
    if (far > 0.1f * scale) member_tell(mem, &v, "went_m", member_real(mem, nearly(far, 1000.f)));
    if (gone > 0.06f * scale) ADDED(mem, c->notes, rig_words(mem, CLEAN_POOR_LOOP " in this take still misses by %.0f cm at its end, and was blended over: give clean() a wider loop=(least, most), or a longer take", (double)(gone * 100.f)));
    *out = limb_object(v);
    return true;
}

// ---- feet
/// The lowest of a foot each frame, how high over the floor and how fast it goes over the ground.
typedef struct { Floats low; V2s goes; } Walked;
LIST(Walked, Walkeds);
static Walked walked(Mem *m, const Figure *f, const Clip *c, size_t foot, V3 way) {
    Mem own;
    mem_open(&own);
    FootSkin sole = motion_skin(&own, f, foot, rig_stands(&own, f), 300);
    Walked o = {0};
    V3s was = {0};
    for (size_t i = 0; i < c->frames.n; i++) {
        V3s at = motion_skin_at(&own, &sole, f, c->frames.p[i]);
        float low = FLT_MAX;
        for (size_t k = 0; k < at.n; k++) low = leastf(low, at.p[k].c[2]);
        PUSH(m, o.low, low);
        if (i) {
            size_t k = 0;
            for (size_t q = 1; q < at.n; q++) if (rank(was.p[q].c[2] + at.p[q].c[2]) < rank(was.p[k].c[2] + at.p[k].c[2])) k = q;
            V3 p = AT(was, k), q = AT(at, k);
            PUSH(m, o.goes, (V2){{(q.c[0] - p.c[0]) * c->fps - way.c[0] + way.c[2] * p.c[1], (q.c[1] - p.c[1]) * c->fps - way.c[1] - way.c[2] * p.c[0]}});
        }
        was = at;
    }
    mem_close(&own);
    return o;
}
typedef struct { const Walked *w; float sway, scale; } Low;
static bool low_at(const Low *l, size_t i, float by) { return mostf(l->w->low.p[i], l->w->low.p[i + 1]) < by * l->scale + l->sway; }
static float fast_at(const Low *l, size_t i, size_t wide) {
    size_t a = i > wide ? i - wide : 0, b = i + wide + 1 < l->w->goes.n ? i + wide + 1 : l->w->goes.n;
    float x = 0.f, y = 0.f;
    for (size_t k = a; k < b; k++) { x += l->w->goes.p[k].c[0]; y += l->w->goes.p[k].c[1]; }
    return hypotf(x, y) / (float)(b - a);
}
/// When a foot stands, in frames: low, and slow over the ground, for a tenth of a second at least. What still shakes is looked at over a few
/// frames, and given as much more room as it shakes.
static FromTos stood(Mem *m, const Walked *w, V2 unsure, float fps, float scale) {
    size_t n = w->goes.n, wide = place((double)ceilf(unsure.c[1] / (0.03f * scale))), widest = place((double)(fps * 0.1f));
    if (wide > widest) wide = widest;
    Low l = {w, unsure.c[0], scale};
    float most_ = 0.15f * scale + unsure.c[1], edge = 0.25f * scale + unsure.c[1] * 3.f;
    FromTos runs = {0}, out = {0};
    for (size_t i = 0; i < n;) {
        if (!(low_at(&l, i, 0.03f) && fast_at(&l, i, wide) < most_)) { i++; continue; }
        size_t a = i, b = i;
        while (b + 1 < n && low_at(&l, b + 1, 0.03f) && fast_at(&l, b + 1, wide) < most_) b++;
        // Its first and last frames one by one: looked at with those beside them they seem to move.
        while (a > 0 && low_at(&l, a - 1, 0.02f) && fast_at(&l, a - 1, 0) < edge) a--;
        while (b + 1 < n && low_at(&l, b + 1, 0.02f) && fast_at(&l, b + 1, 0) < edge) b++;
        i = b + 1;
        // Coming down and going up it is slow too: it stands once it is about as low as it mostly is.
        Floats all = {0};
        for (size_t k = a; k <= b + 1; k++) PUSH(m, all, w->low.p[k]);
        in_order(all);
        float least_ = all.p[all.n / 2] + 0.006f * scale + unsure.c[0];
        b++;
        while (a < b && w->low.p[a] > least_) a++;
        while (b > a && w->low.p[b] > least_) b--;
        // A stand broken for a frame or two is one, if the foot stayed low.
        FromTo *r = runs.n ? &runs.p[runs.n - 1] : NULL;
        bool on = r && a <= r->to + 2 + wide;
        for (size_t k = on ? r->to : 0; on && k < a; k++) on = low_at(&l, k, 0.02f);
        if (on) r->to = b > r->to ? b : r->to; else PUSH(m, runs, (FromTo){a, b});
    }
    for (size_t k = 0; k < runs.n; k++) if ((float)(runs.p[k].to - runs.p[k].from) >= fps * 0.1f) PUSH(m, out, runs.p[k]);
    return out;
}
/// How far a foot goes over the ground while it stands, at most, and how far it is off the floor.
static V2 slid(Mem *m, const Walked *w, float fps, FromTos runs) {
    V2 o = {{0.f, 0.f}};
    for (size_t r = 0; r < runs.n; r++) {
        V2s at = {0};
        PUSH(m, at, (V2){{0.f, 0.f}});
        for (size_t k = runs.p[r].from; k < runs.p[r].to; k++) { V2 p = at.p[at.n - 1], v = AT(w->goes, k); PUSH(m, at, (V2){{p.c[0] + v.c[0] / fps, p.c[1] + v.c[1] / fps}}); }
        for (size_t i = 0; i < at.n; i++) for (size_t q = 0; q < i; q++) o.c[0] = mostf(o.c[0], hypotf(at.p[i].c[0] - at.p[q].c[0], at.p[i].c[1] - at.p[q].c[1]));
        for (size_t k = runs.p[r].from; k <= runs.p[r].to; k++) o.c[1] = mostf(o.c[1], fabsf(AT(w->low, k)));
    }
    return o;
}
/// The feet that can be put somewhere.
static Ats steps_of(Mem *m, const Figure *f) { Ats all = motion_feet(m, f), o = {0}; size_t limb[3]; for (size_t i = 0; i < all.n; i++) if (member_of(f, all.p[i], limb)) PUSH(m, o, all.p[i]); return o; }
/// How far to trust each foot: how much its height and its speed shake, and still do once smoothed.
static V2s unsure_of(Mem *m, const Figure *f, const Clip *c, bool smoothed) {
    // Smoothing takes what is quick and leaves about a third.
    float left = smoothed ? 0.35f : 1.f;
    Ats all = steps_of(m, f);
    V2s o = {0};
    for (size_t i = 0; i < all.n; i++) {
        Walked w = walked(m, f, c, all.p[i], v3(0.f, 0.f, 0.f));
        float of[2];
        for (int k = 0; k < 2; k++) { Floats v = {0}; for (size_t q = 0; q < w.goes.n; q++) PUSH(m, v, w.goes.p[q].c[k]); of[k] = noise(v); }
        PUSH(m, o, (V2){{noise(w.low) * 2.f * left, hypotf(of[0], of[1]) * left}});
    }
    return o;
}
static Walkeds walked_all(Mem *m, const Figure *f, const Clip *c, Ats all, V3 way) { Walkeds o = {0}; for (size_t i = 0; i < all.n; i++) PUSH(m, o, walked(m, f, c, all.p[i], way)); return o; }
static Json feet(Mem *mem, Mem *m, const Figure *f, Clip *c, V2s unsure) {
    float scale = motion_scale(f, rig_stands(m, f)), fps = c->fps, floor_ = 0.f;
    Ats all = steps_of(m, f);
    if (!all.n) return limb_said("none found");
    // The floor is where what stands is: the middle of how high the lowest foot is while it hardly moves.
    V3 way;
    ground_stands(m, f, c, true, &way);
    Walkeds level = walked_all(m, f, c, all, way);
    Floats heights = {0};
    for (size_t i = 0; i + 1 < c->frames.n; i++) {
        size_t k = 0;
        for (size_t q = 1; q < level.n; q++) if (rank(level.p[q].low.p[i]) < rank(level.p[k].low.p[i])) k = q;
        V2 v = AT(level.p[k].goes, i);
        if (hypotf(v.c[0], v.c[1]) < 0.25f * scale) PUSH(m, heights, level.p[k].low.p[i]);
    }
    in_order(heights);
    if (heights.n * 5 > c->frames.n) floor_ = heights.p[heights.n / 2];
    if (fabsf(floor_) > 0.002f * scale) {
        size_t b = body_of(m, f);
        for (size_t i = 0; i < c->frames.n; i++) { Trs t = member_at(f, c->frames.p[i], b); t.t = sub(t.t, v3(0.f, 0.f, floor_)); member_global(f, c->frames.p[i], b, &t); }
    }
    ground_stands(m, f, c, true, &way);
    Walkeds was = walked_all(m, f, c, all, way);
    size_t left = 0;
    LIST(FromTos, Runs);
    Runs runs = {0};
    Stands stands = {0};
    for (size_t k = 0; k < was.n && k < unsure.n; k++) {
        FromTos r = stood(m, &was.p[k], unsure.p[k], fps, scale), keep = {0};
        // One that goes this far meant to.
        for (size_t q = 0; q < r.n; q++) if (slid(m, &was.p[k], fps, (FromTos){&r.p[q], 1, 1}).c[0] < 0.15f * scale) PUSH(m, keep, r.p[q]);
        left += r.n - keep.n;
        PUSH(m, runs, keep);
        if (keep.n) PUSH(m, stands, (Stand){.foot = all.p[k], .runs = keep});
    }
    if (stands.n) sole_hold(m, f, c, stands, way);
    Walkeds now = walked_all(m, f, c, all, way);
    Jsons rows = {0};
    for (size_t k = 0; k < runs.n; k++) {
        V2 x = slid(m, &was.p[k], fps, runs.p[k]), y = slid(m, &now.p[k], fps, runs.p[k]);
        JsonPairs row = {0};
        member_tell(mem, &row, "bone", limb_said(f->joints.p[all.p[k]].name));
        member_tell(mem, &row, "stands", member_whole(mem, runs.p[k].n));
        member_tell(mem, &row, "slid_cm", pair_of(mem, x.c[0] * 100.f, y.c[0] * 100.f));
        member_tell(mem, &row, "off_floor_cm", pair_of(mem, x.c[1] * 100.f, y.c[1] * 100.f));
        PUSH(mem, rows, limb_object(row));
    }
    JsonPairs v = {0};
    member_tell(mem, &v, "floor_moved_cm", member_real(mem, nearly(-floor_ * 100.f, 100.f)));
    member_tell(mem, &v, "each", (Json){.kind = JSON_LIST, .n = rows.n, .list = rows.p});
    if (left) member_tell(mem, &v, "slides_left", member_whole(mem, left));
    return limb_object(v);
}

// ---- fewer keys
typedef struct { const Figure *f; const Clip *c; Pose rest; Floats reach; float scale, most, share; Trs *to; size_t *count; const V3s *was; Mem *m; float *off; } Thinning;
static float line_off(Track t, size_t k, size_t a, size_t b) {
    if (!t.places) return to_radians(off(t, k, a, b));
    return len(sub(lerp(t.p[a].t, t.p[b].t, part_of(k, a, b)), t.p[k].t));
}
/// Which of a channel's frames must be keys for the rest to lie within `most` of the line between them.
static Flags kept(Mem *m, size_t n, float most_, Track t) {
    Flags keys = {0};
    SIZED(m, keys, n);
    FILL(keys, 0);
    keys.p[0] = keys.p[n - 1] = 1;
    FromTos todo = {0};
    PUSH(m, todo, (FromTo){0, n - 1});
    while (todo.n) {
        FromTo r = todo.p[--todo.n];
        size_t at = NO_BONE;
        float d = 0.f;
        for (size_t k = r.from + 1; k < r.to; k++) { float x = line_off(t, k, r.from, r.to); if (at == NO_BONE || rank(x) >= rank(d)) { at = k; d = x; } }
        if (at == NO_BONE || !(d > most_)) continue;
        keys.p[at] = 1;
        PUSH(m, todo, (FromTo){r.from, at});
        PUSH(m, todo, (FromTo){at, r.to});
    }
    return keys;
}
static void thinned(void *of, size_t from, size_t to) {
    Thinning *w = of;
    size_t n = w->c->frames.n;
    for (size_t j = from; j < to; j++) {
        Mem own, *m = &own;
        mem_open(m);
        Trs *q = w->to + j * n;
        LIST(Trs, Way);
        Way p = {0};
        for (size_t i = 0; i < n; i++) PUSH(m, p, w->c->frames.p[i].p[j]);
        copy(q, p.p, n * sizeof *q);
        size_t count = 0;
        for (int places = 0; places < 2; places++) {
            Flags keys = kept(m, n, places ? w->most * w->share : w->most * w->share / w->reach.p[j], (Track){p.p, places == 1});
            bool still = true;
            for (size_t i = 0; i < n && still; i++) if (places) still = len(sub(p.p[i].t, p.p[0].t)) < 1e-6f; else for (int k = 0; k < 4; k++) still &= fabsf(p.p[i].r.c[k] - p.p[0].r.c[k]) < 1e-6f;
            for (size_t a = 0, b; a + 1 < n; a = b) {
                for (b = a + 1; !keys.p[b]; b++) {}
                for (size_t k = a + 1; k < b; k++) if (places) q[k].t = lerp(p.p[a].t, p.p[b].t, part_of(k, a, b)); else q[k].r = quat_slerp(p.p[a].r, p.p[b].r, part_of(k, a, b));
            }
            if (!still) for (size_t i = 0; i < n; i++) count += keys.p[i];
        }
        w->count[j] = count;
        mem_close(m);
    }
}
/// A place on each bone's end too, so that its own turning counts.
static V3s ends_of(Mem *m, const Figure *f, Pose p, float scale) {
    Pose g = rig_where(m, f, p);
    V3s o = {0};
    for (size_t j = 0; j < g.n; j++) PUSH(m, o, g.p[j].t);
    for (size_t j = 0; j < g.n; j++) PUSH(m, o, trs_point(&g.p[j], v3(0.1f * scale, 0.f, 0.f)));
    for (size_t j = 0; j < g.n; j++) PUSH(m, o, trs_point(&g.p[j], v3(0.f, 0.1f * scale, 0.f)));
    return o;
}
static void off_by(void *of, size_t from, size_t to) {
    Thinning *w = of;
    size_t n = w->c->frames.n;
    for (size_t i = from; i < to; i++) {
        Mem own, *m = &own;
        mem_open(m);
        Pose p = {0};
        for (size_t j = 0; j < w->rest.n; j++) PUSH(m, p, w->to[j * n + i]);
        V3s a = ends_of(m, w->f, p, w->scale);
        float o = 0.f;
        for (size_t k = 0; k < a.n; k++) o = mostf(o, len(sub(a.p[k], AT(w->was[i], k))));
        w->off[i] = o;
        mem_close(m);
    }
}
/// Keys left out, bone by bone, as many as keep every bone and what hangs on it within `most` metres of where it was: a hip must be nearer
/// than a finger, for all it carries.
static Json thin(Mem *mem, Mem *m, const Figure *f, Clip *c, float most_, unsigned threads) {
    size_t n = c->frames.n, all = f->joints.n;
    Thinning w = {.f = f, .c = c, .rest = rig_stands(m, f), .most = most_, .m = m};
    w.scale = motion_scale(w.f, w.rest);
    // How far what it carries reaches from each bone; an end bone, a hand's length.
    for (size_t j = 0; j < all; j++) { float r = 0.1f * w.scale; for (size_t k = j + 1; k < all; k++) if (rig_under(f, k, j)) r = mostf(r, len(sub(w.rest.p[k].t, w.rest.p[j].t))); PUSH(m, w.reach, r); }
    V3Lists was = {0};
    for (size_t i = 0; i < n; i++) PUSH(m, was, ends_of(m, f, c->frames.p[i], w.scale));
    w.was = was.p;
    Pose now = {0}, best = {0};
    Ats count = {0};
    Floats offs = {0};
    SIZED(m, now, all * n);
    SIZED(m, best, all * n);
    SIZED(m, count, all);
    SIZED(m, offs, n);
    w.to = now.p;
    w.count = count.p;
    w.off = offs.p;
    // Faults of a chain add up, seldom all of them: as much to each as the whole can bear, found by trying.
    float lo = 0.f, hi = 1.5f, off_ = 0.f;
    size_t keys = 0, before = 0;
    for (int pass = 0; pass < 9; pass++) {
        float mid = (lo + hi) / 2.f, far = 0.f;
        size_t many = 0;
        w.share = pass == 0 ? 0.f : pass == 8 ? -1.f : mid;
        share(all, 1, threads, thinned, &w);
        for (size_t j = 0; j < all; j++) many += count.p[j];
        if (pass == 8) { before = many; break; }
        share(n, 8, threads, off_by, &w);
        for (size_t i = 0; i < n; i++) far = mostf(far, offs.p[i]);
        if (pass > 0 && !(far <= most_)) { hi = mid; continue; }
        if (pass > 0) lo = mid;
        off_ = far;
        keys = many;
        copy(best.p, now.p, all * n * sizeof *now.p);
    }
    for (size_t i = 0; i < n; i++) for (size_t j = 0; j < all; j++) c->frames.p[i].p[j] = best.p[j * n + i];
    c->thin = true;
    JsonPairs v = {0};
    Jsons two = {0};
    PUSH(mem, two, member_whole(mem, before));
    PUSH(mem, two, member_whole(mem, keys));
    member_tell(mem, &v, "keys", (Json){.kind = JSON_LIST, .n = 2, .list = two.p});
    member_tell(mem, &v, "off_mm", member_real(mem, nearly(off_ * 1e3f, 100.f)));
    return limb_object(v);
}

static bool cleaned(Mem *mem, Mem *m, const Figure *f, Clip *c, const RClean *how, unsigned threads, JsonPairs *did, const char **why) {
    float shook = shake(f, c, threads);
    V2s unsure = {0};
    Json got;
    if (how->feet) unsure = unsure_of(m, f, c, how->jitter > 0.);
    if (how->pops) member_tell(mem, did, "pops", pops(mem, m, f, c, threads));
    if (how->jitter > 0.) {
        JsonPairs v = jitter(mem, m, f, c, (float)how->jitter, threads);
        member_tell(mem, &v, "shake_mm", pair_of(mem, shook * 1e3f, shake(f, c, threads) * 1e3f));
        member_tell(mem, did, "jitter", limb_object(v));
    }
    if (how->drift) { if (!drift(mem, m, f, c, &got, why)) return false; member_tell(mem, did, "drift", got); }
    if (how->cycle.is) { if (!cut(mem, m, f, c, how->cycle.v, threads, &got, why)) return false; member_tell(mem, did, "loop", got); }
    if (how->feet) member_tell(mem, did, "feet", feet(mem, m, f, c, unsure));
    if (how->thin.is) member_tell(mem, did, "thin", thin(mem, m, f, c, (float)how->thin.v, threads));
    return true;
}
bool clean_apply(Mem *mem, const Figure *f, Clip *c, const RClean *how, unsigned threads, const char **why) {
    if (c->frames.n < 5) { *why = "clean() needs a clip of some length: five frames at least"; return false; }
    Mem own;
    mem_open(&own);
    JsonPairs did = {0};
    bool ok = cleaned(mem, &own, f, c, how, threads, &did, why);
    if (ok) member_did(mem, c, "clean", limb_object(did));
    mem_close(&own);
    return ok;
}
