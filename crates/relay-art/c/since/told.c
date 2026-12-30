// What changed of a thing, in lines: the parts that moved, turned, grew or have another form, each once; those of one stuff by their colour; what is new and
// gone; and of a clip the bone that goes elsewhere. The line that says most of what one sees comes first.
#include "since/in.h"
#include "review/bones.h"
#include "review/cut.h"

/// Lengths as one says them of a thing so large.
typedef struct { const char *unit; float by; int digits; } Unit;
static Unit unit_of(float side) { return side < 3.f ? (Unit){"mm", 1e3f, side < 0.6f} : side < 60.f ? (Unit){"cm", 1e2f, 0} : (Unit){"m", 1.f, 1}; }
static const char *length(Mem *m, Unit u, float x) { const double by = u.digits ? 10. : 1.; return SAY("%.*f", u.digits, round((double)(x * u.by) * by) / by + 0.); }
static double near_(float x, double by) { return round((double)x * by) / by + 0.; }
static const char *place_said(Mem *m, V3 p, float side) { const int d = side < 0.6f ? 4 : side < 30.f ? 3 : 2; const double by = pow(10., d); return SAY("[%.*f, %.*f, %.*f]", d, near_(p.c[0], by), d, near_(p.c[1], by), d, near_(p.c[2], by)); }
/// Which part of the whole that is, as one stands before it: its left is +X.
static const char *side_said(Mem *m, V3 p, const Box3 *b) {
    static const char *const WAYS[3][2] = {{"right", "left"}, {"front", "back"}, {"bottom", "top"}};
    const char *o = "";
    for (int j = 0; j < 3; j++) {
        const int k = (j + 2) % 3;                         // height first
        const float s = b->hi.c[k] - b->lo.c[k], x = s > 1e-9f ? (p.c[k] - b->lo.c[k]) / s : 0.5f;
        if (x < 0.3f || x > 0.7f) o = SAY("%s%s%s", o, *o ? " " : "", WAYS[k][x > 0.7f]);
    }
    return *o ? o : "middle";
}
const char *since_place(Mem *m, const Mesh *s, V3 at) {
    Box3 b = {{{0.f}}, {{0.f}}};
    mesh_box(s, &b);
    const V3 d = sub(b.hi, b.lo);
    return SAY("%s (%s)", place_said(m, at, mostf(mostf(d.c[0], d.c[1]), d.c[2])), side_said(m, at, &b));
}
static const char *way_said(Mem *m, V3 d, Unit u) {
    const float l = len(d);
    for (int k = 0; k < 3; k++) if (fabsf(d.c[k]) > 0.985f * l) return SAY("%s %s along %c%c", length(m, u, l), u.unit, d.c[k] < 0.f ? '-' : '+', "xyz"[k]);
    return SAY("%s %s, by [%s, %s, %s]", length(m, u, l), u.unit, length(m, u, d.c[0]), length(m, u, d.c[1]), length(m, u, d.c[2]));
}
static const char *also(Mem *m, const char *a, const char *b) { return *a ? SAY("%s; %s", a, b) : b; }
static const char *sizes(Mem *m, const Box3 *a, const Box3 *b, float least_, Unit u) {
    static const char *const WAYS[] = {"wide", "deep", "high"};
    const char *o = "";
    for (int k = 0; k < 3; k++) {
        const float x = a->hi.c[k] - a->lo.c[k], y = b->hi.c[k] - b->lo.c[k];
        const char *s = length(m, u, x), *t = length(m, u, y);
        if (fabsf(y - x) > least_ && strcmp(s, t)) o = SAY("%s%s%s to %s %s %s", o, *o ? ", " : "", s, t, u.unit, WAYS[k]);
    }
    return o;
}
static const char *names(Mem *m, const BodyNames *l) {
    const char *o = "";
    const size_t some = l->n > 4 ? 3 : l->n;
    for (size_t i = 0; i < some; i++) o = SAY("%s%s%s", o, i ? ", " : "", l->p[i]);
    return l->n > some ? SAY("%s and %zu more", o, l->n - some) : o;
}
const char *since_line(Mem *m, const SinceLine *l) { return l->of.n ? SAY("%s: %s", names(m, &l->of), l->says) : l->says; }
/// Two parts of which the same is to be said are one line.
static void put(Mem *m, SinceLines *l, float by, const char *of, const char *says) {
    for (size_t i = 0; i < l->n; i++) if (of && l->p[i].of.n && !strcmp(l->p[i].says, says)) { SinceLine *x = &l->p[i]; PUSH(m, x->of, of); x->by = sqrtf(x->by * x->by + by * by); return; }
    SinceLine x = {.by = by, .says = says};
    if (of) PUSH(m, x.of, of);
    PUSH(m, *l, x);
}

// ---- form
static float longest(const Box3 *b) { return mostf(mostf(b->hi.c[0] - b->lo.c[0], b->hi.c[1] - b->lo.c[1]), b->hi.c[2] - b->lo.c[2]); }
static const char *form_said(Mem *m, const SinceForm *f, const SincePart *a, const SincePart *b, const Box3 *all, float side, float least_, Unit u, bool one) {
    const char *o = "";
    if (f->moved) {
        const SinceMove *w = &f->move;
        const V3 d = sub(w->to, w->from);
        if (len(d) > least_) o = SAY("moved %s", way_said(m, d, u));
        if (w->degrees > 0.4f && w->degrees / 57.3f * 0.5f * longest(&b->box) > least_) {
            const char *about = NULL;
            for (int k = 0; k < 3; k++) if (fabsf(w->axis.c[k]) > 0.985f) about = SAY("%.*f degrees about %c", w->degrees < 9.95f, (double)(w->axis.c[k] < 0.f ? -w->degrees : w->degrees), "xyz"[k]);
            o = also(m, o, SAY("turned %s", about ? about : SAY("%.*f degrees about [%.2f, %.2f, %.2f]", w->degrees < 9.95f, (double)w->degrees, near_(w->axis.c[0], 100.), near_(w->axis.c[1], 100.), near_(w->axis.c[2], 100.))));
        }
        if (fabsf(w->size - 1.f) > 0.004f) o = also(m, o, SAY("%.2f times as large", (double)w->size));
    }
    if (f->sized || (!f->moved && f->most > 0.f)) {
        // Alike in all three ways it is a size, and what is one part has its measures in the line above.
        float k[3];
        for (int c = 0; c < 3; c++) k[c] = (b->box.hi.c[c] - b->box.lo.c[c]) / mostf(a->box.hi.c[c] - a->box.lo.c[c], 1e-9f);
        const char *s = f->sized && fabsf(k[0] / k[2] - 1.f) < 0.01f && fabsf(k[1] / k[2] - 1.f) < 0.01f ? SAY("%.2f times as large", (double)k[2]) : one ? "" : sizes(m, &a->box, &b->box, least_, u);
        if (*s) o = also(m, o, s);
        const V3 d = mul(sub(add(b->box.lo, b->box.hi), add(a->box.lo, a->box.hi)), 0.5f);
        if (f->sized && len(d) > 2.f * least_) o = also(m, o, SAY("its middle %s", way_said(m, d, u)));
    }
    // Beside a move or a stretch ten times as large it is only what a bevel does then.
    float gone = f->moved ? mostf(len(sub(f->move.to, f->move.from)), f->move.degrees / 57.3f * 0.5f * longest(&b->box)) : 0.f;
    for (int k = 0; k < 3 && f->sized; k++) gone = mostf(gone, fabsf((b->box.hi.c[k] - b->box.lo.c[k]) - (a->box.hi.c[k] - a->box.lo.c[k])));
    if (f->most > 0.f && f->most > 0.1f * gone) {
        const char *besides = *o && (f->moved || f->sized) ? "besides " : "", *where = SAY("%s (%s)", place_said(m, f->at, side), side_said(m, f->at, all));
        const char *what = f->torn < 0 ? SAY("%sa piece gone or an opening, up to %s %s from what is left, at %s", besides, length(m, u, f->most), u.unit, where)
            : f->torn > 0 ? SAY("%snew form up to %s %s from the old, at %s", besides, length(m, u, f->most), u.unit, where)
            : SAY("%sits surface up to %s %s further %s at %s", besides, length(m, u, f->most), u.unit, f->out > 0.f ? "out" : "in", where);
        o = also(m, o, SAY("%s%s", what, f->share < 0.005f ? "" : SAY(", %.0f%% of it elsewhere", (double)roundf(f->share * 100.f))));
    }
    return o;
}

// ---- colour
static const char *hex(Mem *m, V3 lab) {
    // Oklab back to light, and that as a screen has it.
    const float l_ = lab.c[0] + 0.3963377774f * lab.c[1] + 0.2158037573f * lab.c[2], m_ = lab.c[0] - 0.1055613458f * lab.c[1] - 0.0638541728f * lab.c[2], s_ = lab.c[0] - 0.0894841775f * lab.c[1] - 1.2914855480f * lab.c[2];
    const float l = l_ * l_ * l_, k = m_ * m_ * m_, s = s_ * s_ * s_;
    const float c[3] = {4.0767416621f * l - 3.3077115913f * k + 0.2309699292f * s, -1.2684380046f * l + 2.6097574011f * k - 0.3413193965f * s, -0.0041960863f * l - 0.7034186147f * k + 1.7076147010f * s};
    int b[3];
    for (int i = 0; i < 3; i++) b[i] = (int)(material_to_srgb(withinf(c[i], 0.f, 1.f)) * 255.f + 0.5f);
    return SAY("#%02x%02x%02x", (unsigned)b[0] & 255u, (unsigned)b[1] & 255u, (unsigned)b[2] & 255u);
}
/// How one colour lies beside another, in the words for what is most.
static const char *beside(Mem *m, V3 a, V3 b) {
    const V3 d = sub(b, a);
    const float x = hypotf(a.c[1], a.c[2]), y = hypotf(b.c[1], b.c[2]), most_ = mostf(mostf(fabsf(d.c[0]) * 0.7f, fabsf(d.c[1])), fabsf(d.c[2]));
    const char *o = "";
    if (fabsf(d.c[0]) * 0.7f > 0.5f * most_) o = d.c[0] < 0.f ? "darker" : "lighter";
    if (fabsf(y - x) > 0.015f && fabsf(y - x) > 0.8f * hypotf(d.c[1], d.c[2])) return SAY("%s%s%s", o, *o ? ", " : "", y > x ? "stronger" : "greyer");
    if (fabsf(d.c[1]) > 0.5f * most_ && fabsf(d.c[1]) > 0.008f) o = SAY("%s%s%s", o, *o ? ", " : "", d.c[1] > 0.f ? "redder" : "greener");
    if (fabsf(d.c[2]) > 0.5f * most_ && fabsf(d.c[2]) > 0.008f) o = SAY("%s%s%s", o, *o ? ", " : "", d.c[2] > 0.f ? "yellower" : "bluer");
    return *o ? o : "another colour";
}
/// The parts of one stuff that changed alike.
typedef struct { const char *was, *now; BodyNames of; SinceLook is; float area; size_t all; } Stuff;
LIST(Stuff, Stuffs);
static void mix(SinceLook *a, const SinceLook *b, float t) {
    if (b->apart * b->share > a->apart * a->share) { a->at = b->at; a->was = b->was; a->now = b->now; }
    for (int k = 0; k < 2; k++) { a->lab[k] = lerp(a->lab[k], b->lab[k], t); a->even[k] += (b->even[k] - a->even[k]) * t; a->rough[k] += (b->rough[k] - a->rough[k]) * t; a->metal[k] += (b->metal[k] - a->metal[k]) * t; a->lean[k] += (b->lean[k] - a->lean[k]) * t; }
    a->apart += (b->apart - a->apart) * t;
    a->share += (b->share - a->share) * t;
}
static const char *look_said(Mem *m, const SinceLook *l, const Box3 *all, float side, float *by) {
    const V3 d = sub(l->lab[1], l->lab[0]);
    const float mean = len(d);
    const char *o = "";
    *by = 0.f;
    const bool local = l->share > 0.f && l->share < 0.35f && l->apart > 0.0025f && len(sub(l->now, l->was)) > 0.06f;
    if (local) {
        o = SAY("another colour on %s%% of it, %s to %s: %s, at %s (%s)", l->share < 0.01f ? "under 1" : SAY("%.0f", (double)roundf(l->share * 100.f)), hex(m, l->was), hex(m, l->now), beside(m, l->was, l->now), place_said(m, l->at, side), side_said(m, l->at, all));
        *by = leastf(len(sub(l->now, l->was)) / 0.15f, 1.f) * sqrtf(l->share);
    } else if (mean > 0.012f) {
        o = SAY("%s, %s to %s on the whole", beside(m, l->lab[0], l->lab[1]), hex(m, l->lab[0]), hex(m, l->lab[1]));
        *by = leastf(mean / 0.15f, 1.f);
    } else if (l->share > 0.05f) {
        const float was = l->even[0], now = l->even[1];
        o = now < was * 0.8f ? SAY("its colour more even, a spread of %.3f to %.3f", (double)was, (double)now) : now > was * 1.25f ? SAY("its colour more varied, a spread of %.3f to %.3f", (double)was, (double)now)
            : SAY("the same colours lie otherwise on %.0f%% of it", (double)roundf(l->share * 100.f));
        *by = 0.5f * leastf(l->apart / 0.15f, 1.f);
    }
    if (fabsf(l->rough[1] - l->rough[0]) > 0.03f) { o = also(m, o, SAY("roughness %.2f to %.2f", (double)l->rough[0], (double)l->rough[1])); *by = mostf(*by, 0.6f * leastf(fabsf(l->rough[1] - l->rough[0]) / 0.4f, 1.f)); }
    if (fabsf(l->metal[1] - l->metal[0]) > 0.05f) { o = also(m, o, SAY("metal %.2f to %.2f", (double)l->metal[0], (double)l->metal[1])); *by = mostf(*by, 0.6f * leastf(fabsf(l->metal[1] - l->metal[0]), 1.f)); }
    if (fabsf(l->lean[1] - l->lean[0]) > mostf(0.2f * mostf(l->lean[0], l->lean[1]), 0.6f)) {
        o = also(m, o, SAY("its relief %s, leaning %.1f to %.1f degrees on average", l->lean[1] > l->lean[0] ? "deeper" : "shallower", (double)l->lean[0], (double)l->lean[1]));
        *by = mostf(*by, 0.5f * leastf(fabsf(l->lean[1] - l->lean[0]) / 12.f, 1.f));
    }
    return o;
}

// ---- how it moves
static const V3 *joint(const BodyOf *b, const V3s *at, const char *name) { for (size_t i = 0; i < at->n && i < review_joints(b); i++) if (!strcmp(review_joint(b, i), name)) return &at->p[i]; return NULL; }
static bool stands(Mem *m, const BodyOf *b, const char *clip, float time, V3s *out) {
    Star *s = star_open(m, NULL);
    ReviewStand st;
    const char *why;
    if (!review_stand(m, s, b, (ReviewWhen){clip, time}, 1, &st, &why)) return false;
    *out = st.bones;
    return true;
}
static void clips(Mem *m, const BodyOf *a, const BodyOf *b, float side, Unit u, SinceTold *o, float *top) {
    BodyNames gone = {0}, new_ = {0};
    for (int way = 0; way < 2; way++) {
        const BodyOf *x = way ? b : a, *y = way ? a : b;
        for (size_t i = 0; i < review_clips(x); i++) { bool is = false; for (size_t k = 0; k < review_clips(y); k++) is |= !strcmp(review_clip(x, i), review_clip(y, k)); if (!is) { if (way) PUSH(m, new_, review_clip(x, i)); else PUSH(m, gone, review_clip(x, i)); } }
    }
    if (gone.n) put(m, &o->lines, 0.4f, NULL, SAY("clips gone: %s", names(m, &gone)));
    if (new_.n) put(m, &o->lines, 0.4f, NULL, SAY("new clips: %s", names(m, &new_)));
    *top = 0.f;
    for (size_t i = 0; i < review_clips(a); i++) for (size_t k = 0; k < review_clips(b); k++) {
        enum { MOMENTS = 9 };
        const char *name = review_clip(a, i);
        if (strcmp(name, review_clip(b, k))) continue;
        float la, lb;
        Mem own;
        mem_open(&own);
        const bool same = !strcmp(review_prints(&own, a, i, &la), review_prints(&own, b, k, &lb));
        mem_close(&own);
        const bool longer = fabsf(la - lb) > 0.004f;
        if (same && !longer) break;
        float far = 0.f, when = 0.f;
        const char *who = NULL;
        mem_open(&own);
        V3s ra = {0}, rb = {0};
        const bool rest = stands(&own, a, NULL, 0.f, &ra) && stands(&own, b, NULL, 0.f, &rb);
        for (int t = 0; t < MOMENTS && rest; t++) {
            const float at = (float)t / (float)(MOMENTS - 1);
            V3s pa = {0}, pb = {0};
            if (!stands(&own, a, name, at * la, &pa) || !stands(&own, b, name, at * lb, &pb)) break;
            for (size_t j = 0; j < pb.n && j < review_joints(b); j++) {
                const char *n = review_joint(b, j);
                const V3 *q = joint(a, &pa, n), *r = joint(a, &ra, n);
                if (!q || !r || j >= rb.n) continue;
                // One that is taller now stands elsewhere without moving otherwise.
                const float d = len(sub(sub(pb.p[j], rb.p[j]), sub(*q, *r)));
                // A bone comes before those that hang on it: the hand is told, not a finger's tip that goes a little farther.
                if (d > 1.25f * far) { when = at * lb; who = n; }
                far = mostf(far, d);
            }
        }
        mem_close(&own);
        const char *says = longer ? SAY("%.2f to %.2f s long", (double)la, (double)lb) : "";
        if (who && far > 0.001f * side) says = also(m, says, SAY("%s up to %s %s elsewhere, at %.2f s", who, length(m, u, far), u.unit, (double)when));
        if (!*says) says = "moves otherwise, by less than a thousandth of its size";
        const float by = mostf(leastf(4.f * far / side, 1.f), longer ? 0.3f : 0.02f);
        put(m, &o->lines, by, SAY("clip %s", name), says);
        if (by > *top) { *top = by; o->when = (ReviewWhen){name, when}; }
        break;
    }
}
/// Two parts of one stuff that went the same way are told together, though paint lies on each a little otherwise.
static bool together(const SinceLook *a, const SinceLook *b) { return len(sub(sub(a->lab[1], a->lab[0]), sub(b->lab[1], b->lab[0]))) < 0.12f; }
SinceTold since_told(Mem *m, const BodyOf *a, const BodyOf *b, unsigned threads) {
    SinceTold o = {.head = ""};
    Box3 ba = {{{0.f}}, {{0.f}}}, bb = {{{0.f}}, {{0.f}}};
    Mem own;
    mesh_box(a->mesh, &ba);
    mesh_box(b->mesh, &bb);
    const float side = mostf(mostf(longest(&ba), longest(&bb)), 1e-6f), least_ = 7e-4f * side;
    const Unit u = unit_of(side);
    mem_open(&own);
    const SinceParts pa = since_parts(&own, a, threads), pb = since_parts(&own, b, threads);
    const SincePairs with = since_paired(&own, &pa, &pb);
    const bool one = pa.n == 1 && pb.n == 1;
    float whole_ = 1e-30f;
    double all[2] = {0., 0.};
    for (size_t i = 0; i < pa.n; i++) all[0] += (double)pa.p[i].area;
    for (size_t i = 0; i < pb.n; i++) all[1] += (double)pb.p[i].area;
    whole_ = mostf(whole_, (float)most(all[0], all[1]));
    Flags had[2] = {{0}, {0}};
    SIZED(&own, had[0], pa.n);
    SIZED(&own, had[1], pb.n);
    FILL(had[0], 0);
    FILL(had[1], 0);
    Stuffs stuffs = {0};
    struct { const char *name; size_t was, now; } more[3] = {{0}};
    size_t counts = 0, still = 0;
    for (size_t i = 0; i < with.n; i++) {
        const SincePart *p = &pa.p[with.p[i].a], *q = &pb.p[with.p[i].b];
        const char *name = q->is->name, *says = "";
        const float big = sqrtf(mostf(p->area, q->area) / whole_);
        const size_t spots = place(within(40000. * (double)(big * big), 300., 6000.));
        had[0].p[with.p[i].a] = had[1].p[with.p[i].b] = 1;
        const SinceForm f = since_form(p, q, least_, spots, threads);
        float by = 0.f;
        if (!f.same) {
            says = form_said(m, &f, p, q, &bb, side, least_, u, one);
            const V3 d = sub(f.move.to, f.move.from);
            by = big * leastf(f.moved ? 8.f * len(d) / side + f.move.degrees / 60.f + 4.f * fabsf(f.move.size - 1.f) : f.sized ? 8.f * len(sub(sub(q->box.hi, q->box.lo), sub(p->box.hi, p->box.lo))) / side : 0.f, 1.f);
            by = mostf(by, big * leastf(12.f * f.most / side, 1.f) * mostf(sqrtf(f.share), 0.2f));
        }
        const float bend = p->bend > 0.01f ? q->bend / p->bend : 1.f;
        if (bend < 0.88f || bend > 1.14f) {
            says = also(m, says, bend < 1.f ? SAY("lost %.0f%% of its fine form", (double)roundf((1.f - bend) * 100.f)) : SAY("%.0f%% more fine form", (double)roundf((bend - 1.f) * 100.f)));
            by = mostf(by, big * 0.6f * leastf(fabsf(log2f(mostf(bend, 1e-3f))), 1.f));
        }
        if (p->tris.n != q->tris.n) {
            counts++;
            const size_t d = p->tris.n > q->tris.n ? p->tris.n - q->tris.n : q->tris.n - p->tris.n;
            for (int k = 0; k < 3; k++) {
                const size_t e = more[k].was > more[k].now ? more[k].was - more[k].now : more[k].now - more[k].was;
                if (more[k].name && d <= e) continue;
                for (int j = 2; j > k; j--) more[j] = more[j - 1];
                more[k].name = name; more[k].was = p->tris.n; more[k].now = q->tris.n;
                break;
            }
        }
        if (*says) put(m, &o.lines, by, one ? NULL : name, says); else still++;
        const SinceLook l = since_skin(a, p, b, q, &f, spots, side, threads);
        float loud;
        if (!strcmp(p->is->mat, q->is->mat) && (!l.is || !*look_said(m, &l, &bb, side, &loud))) continue;
        size_t k = 0;
        while (k < stuffs.n && (strcmp(stuffs.p[k].was, p->is->mat) || strcmp(stuffs.p[k].now, q->is->mat) || !together(&stuffs.p[k].is, &l))) k++;
        if (k == stuffs.n) PUSH(m, stuffs, ((Stuff){.was = p->is->mat, .now = q->is->mat, .is = l, .area = q->area}));
        else { Stuff *s = &stuffs.p[k]; mix(&s->is, &l, q->area / mostf(s->area + q->area, 1e-30f)); s->area += q->area; }
        PUSH(m, stuffs.p[k].of, name);
    }
    // All of it went the same way: that is one line, whatever it is put together of.
    if (o.lines.n == 1 && o.lines.p[0].of.n > 1 && !still && with.n == pa.n && with.n == pb.n) { o.lines.p[0].of = (BodyNames){0}; o.lines.p[0].says = SAY("all of it %s", o.lines.p[0].says); }
    for (size_t i = 0; i < stuffs.n; i++) {
        const Stuff *s = &stuffs.p[i];
        float loud;
        const char *says = look_said(m, &s->is, &bb, side, &loud);
        if (strcmp(s->was, s->now)) { says = also(m, SAY("%s now, not %s", s->now, s->was), says); loud = mostf(loud, 0.2f); }
        if (!*says) continue;
        size_t of_it = 0;
        for (size_t k = 0; k < with.n; k++) of_it += !strcmp(pa.p[with.p[k].a].is->mat, s->was) && !strcmp(pb.p[with.p[k].b].is->mat, s->now);
        const char *who = one ? NULL : strcmp(s->was, s->now) ? names(m, &s->of) : *s->now && s->of.n == of_it ? s->now : SAY("%s%s", *s->now ? SAY("%s of ", s->now) : "", names(m, &s->of));
        put(m, &o.lines, loud * sqrtf(leastf(s->area / whole_, 1.f)), who, says);
    }
    for (int way = 0; way < 2; way++) {
        const SinceParts *l = way ? &pb : &pa;
        BodyNames of = {0};
        float area = 0.f;
        const SincePart *only = NULL;
        size_t tris = 0;
        for (size_t i = 0; i < l->n; i++) if (!had[way].p[i]) { PUSH(m, of, l->p[i].is->name); area += l->p[i].area; tris += l->p[i].tris.n; only = &l->p[i]; }
        if (!of.n) continue;
        const char *what = SAY("%s: %s", way ? "new" : "gone", names(m, &of));
        if (of.n == 1) { const V3 s = sub(only->box.hi, only->box.lo); what = SAY("%s (%s%s%s x %s x %s %s) at %s", what, only->is->mat, *only->is->mat ? ", " : "", length(m, u, s.c[0]), length(m, u, s.c[1]), length(m, u, s.c[2]), u.unit, place_said(m, only->mid, side)); }
        else what = SAY("%s, %zu triangles", what, tris);
        put(m, &o.lines, mostf(sqrtf(area / whole_), 0.05f), NULL, what);
    }
    if (counts && !one && pa.n > 1) {
        const char *l = "";
        for (size_t k = 0; k < 3 && k < counts; k++) l = SAY("%s%s%s %zu to %zu", l, k ? ", " : "", more[k].name, more[k].was, more[k].now);
        put(m, &o.lines, 0.04f, NULL, SAY("triangles: %s%s", l, counts > 3 ? SAY(", and %zu more parts", counts - 3) : ""));
    }
    float moves = 0.f, rest = 0.f;
    for (size_t i = 0; i < o.lines.n; i++) rest = mostf(rest, o.lines.p[i].by);
    clips(m, a, b, side, u, &o, &moves);
    // The picture is of it at rest while anything can be seen there.
    if (rest > 0.02f) o.when = (ReviewWhen){0};
    const size_t ta = a->mesh->corners.n / 3, tb = b->mesh->corners.n / 3;
    if (ta != tb) o.head = SAY("%zu to %zu triangles", ta, tb);
    const char *s = sizes(m, &ba, &bb, 5.f * least_, u);
    if (*s) o.head = also(m, o.head, s);
    for (size_t i = 1; i < o.lines.n; i++) { const SinceLine x = o.lines.p[i]; size_t j = i; for (; j && rank(x.by) > rank(o.lines.p[j - 1].by); j--) o.lines.p[j] = o.lines.p[j - 1]; o.lines.p[j] = x; }
    o.any = o.lines.n || *o.head;
    mem_close(&own);
    return o;
}

static const char *collision(Mem *m, const RAssetRecipe *a) {
    static const char *const IS[] = {[COLLIDE_HULL] = "one hull", [COLLIDE_BOXES] = "boxes", [COLLIDE_MESH] = "its triangles", [COLLIDE_BOX] = "one box", [COLLIDE_BALL] = "a ball", [COLLIDE_CAPSULE] = "a capsule", [COLLIDE_NO] = "none"};
    const RCollide *c = &a->done->collide;
    if (c->is == COLLIDE_CONVEX) return SAY("%d convex pieces", c->convex);
    return c->is == COLLIDE_BOXES ? SAY("%zu boxes", a->hulls.n) : SPOT(IS, (size_t)c->is);
}
static const char *lods(Mem *m, const RAssetRecipe *a) { const char *o = ""; for (size_t i = 0; i < a->done->lods.n; i++) o = SAY("%s%s%.4g", o, i ? " " : "", a->done->lods.p[i]); return *o ? o : "none"; }
void since_asked(Mem *m, const RAssetRecipe *a, const RAssetRecipe *b, const Mesh *now, SinceTold *to) {
    if (!a || !b || !a->done || !b->done) return;
    const float side = review_size(now);
    const Unit u = unit_of(side);
    for (size_t i = 0; i < b->sockets.n; i++) {
        const RSocket *y = &b->sockets.p[i], *x = NULL;
        for (size_t k = 0; k < a->sockets.n && !x; k++) if (a->sockets.p[k].name.n == y->name.n && !memcmp(a->sockets.p[k].name.p, y->name.p, y->name.n)) x = &a->sockets.p[k];
        const V3 q = v3((float)y->at.c[0], (float)y->at.c[1], (float)y->at.c[2]);
        const char *who = SAY("socket %.*s", (int)y->name.n, y->name.p), *says = "";
        if (!x) { put(m, &to->lines, 0.03f, NULL, SAY("new: %s at %s", who, place_said(m, q, side))); continue; }
        const V3 d = sub(q, v3((float)x->at.c[0], (float)x->at.c[1], (float)x->at.c[2]));
        if (len(d) > 1e-6f) says = SAY("moved %s", way_said(m, d, u));
        if (x->rot.c[0] != y->rot.c[0] || x->rot.c[1] != y->rot.c[1] || x->rot.c[2] != y->rot.c[2]) says = also(m, says, SAY("rot (%g, %g, %g) to (%g, %g, %g)", x->rot.c[0], x->rot.c[1], x->rot.c[2], y->rot.c[0], y->rot.c[1], y->rot.c[2]));
        if (*says) put(m, &to->lines, 0.03f, who, says);
    }
    for (size_t i = 0; i < a->sockets.n; i++) {
        const RSocket *x = &a->sockets.p[i];
        bool is = false;
        for (size_t k = 0; k < b->sockets.n; k++) is |= b->sockets.p[k].name.n == x->name.n && !memcmp(b->sockets.p[k].name.p, x->name.p, x->name.n);
        if (!is) put(m, &to->lines, 0.03f, NULL, SAY("gone: socket %.*s", (int)x->name.n, x->name.p));
    }
    const char *had = collision(m, a), *has = collision(m, b), *was = lods(m, a), *is = lods(m, b);
    if (strcmp(had, has)) put(m, &to->lines, 0.02f, "collision", SAY("%s, was %s", has, had));
    if (strcmp(was, is)) put(m, &to->lines, 0.02f, "lods", SAY("%s, was %s", is, was));
    to->any |= to->lines.n != 0;
}
