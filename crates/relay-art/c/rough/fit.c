// A form brought to where a photograph has its named places: laid, turned and made as large, its bones bent within what a joint does and its sliders
// moved, all by least squares over the pixels with a mild wish to stay as it was; what is left goes to pulls (knead.c). Only bones and places are
// worked with, no skin is made. Where a photograph shows one side only, the other does the same.
#include <stdlib.h>
#include "rough/in.h"

#define DEG 0.017453292519943295
LIST(size_t, Sizes);
static double sq_(double x) { return x * x; }
enum { LAID = 7, SLID = 14, TRIES = 4 };                                       // turned, moved, size; the most sliders; ways it may look to begin with

// ---- what may move, and how gladly
/// Degrees: how far a joint goes as easily as not when it bends (round `across`), is twisted (round its own length) and goes aside; and how far it bends at the most from how
/// it stands, below 0 its end goes ahead and up.
typedef struct { const char *name; float bend, twist, aside, least_, most_; } Joint_;
static const Joint_ JOINTS[] = {
    {"pelvis", 14, 4, 3, -90, 90}, {"spine", 11, 3, 4, -30, 30}, {"neck", 20, 10, 18, -65, 65}, {"head", 25, 16, 25, -75, 75}, {"scapula", 6, 2, 3, -40, 40}, {"foreleg_upper", 20, 5, 6, -75, 75},
    {"foreleg_lower", 24, 4, 4, -125, 32}, {"forefoot", 20, 4, 5, -40, 130}, {"foretoe", 12, 3, 4, -70, 70}, {"thigh", 24, 7, 9, -125, 60}, {"calf", 25, 4, 3, -40, 140}, {"foot", 20, 4, 5, -100, 55}, {"ball", 10, 3, 3, -70, 70},
    {"jaw", 1, 1, 1, 0, 0}, {"tail", 22, 4, 20, -75, 75}, {"ear", 20, 15, 20, -120, 120}, {"wing", 25, 15, 25, -110, 110}, {"clavicle", 8, 4, 8, -25, 35}, {"upperarm", 45, 25, 45, -170, 170}, {"lowerarm", 45, 25, 4, -15, 145}, {"hand", 25, 10, 12, -85, 85},
};
static const Joint_ FINGER = {"", 20, 4, 6, -30, 100};
static const Joint_ *joint_of(const char *name) {
    for (size_t i = 0; i < sizeof JOINTS / sizeof *JOINTS; i++) { size_t n = strlen(JOINTS[i].name); if (!strncmp(name, JOINTS[i].name, n) && (!name[n] || name[n] == '_')) return &JOINTS[i]; }
    return &FINGER;
}
/// Sliders that a photograph tells; the others are of a form's flesh and stay.
static const char *const TELLS[] = {"legs", "neck", "head", "muzzle", "ears", "tail", "bulk", "broad", "horns", "wings", "arms", "shoulders", "hips", "hands", "feet", "beak", "fins"};

/// Bones by what hangs on what: `off` from the one before in that one's own frame, `turn` against it; places on them. All in heights as the form was asked.
typedef struct { V3s off; Quats turn; V3s at; Quats rest; } Rig;           // rest: against the one before, as it is told what a joint does from: `turn`
typedef struct { size_t n, places; Sizes up, on; Flags moves, seen; size_t arms[2][2], trunk[2]; V3s axes; const Joint_ **joint; Sizes twin, other; } Tree;       // axes: three a bone: across, along, aside; twin: of a bone, other: of a place, its mirror image
typedef struct { V3 at; Quat turn; } Stood;
LIST(Stood, Stoods);

typedef struct { size_t place, eye; double at[2]; bool out; } Seen;
LIST(Seen, Seens);
typedef struct {
    Mem *m;
    const RoughAsk *a;
    const RoughEyes *eyes;
    unsigned threads;
    RoughSpots spots;                       // of the form as it was asked
    RoughNames names;                       // of its bones
    Tree tree;
    Rig rig, by[SLID];                      // where the sliders are now, and what one of each changes
    float now[SLID], first[SLID], least_[SLID], most_[SLID], gives[SLID];
    const char *slides[SLID];
    size_t sliders;
    Seens seen;
    V3 mid;                                 // of the places, which it is laid round
    float tall;                             // how far its places reach
    Floats low, side;                       // of a place that is on the floor how high it stood, else NAN; and how far to the left of where its leg begins
    Sizes limb;                             // the bone that begins there, NO_BONE for none
    Flags foot;                             // of those the feet; the others are what it lies or sits on
    Quats flat;                             // how the bone of a place stood
    Ids bones;                              // that bend, each by three numbers
    double px;                              // how well a pixel is read
    bool deep;                              // more than one photograph, from different sides
} Fit;
/// What is sought. `bent`: of every bone, over and above its stance.
typedef struct { Quat turn; D3 at; double size; float slid[SLID]; Quats bent; double cost; } Way;

static Quat spun(V3 by) { float l = len(by); return l > 1e-9f ? quat_axis(mul(by, 1.f / l), l) : STILL; }
/// The other way round: which turn it is, as an axis so many radians long.
static V3 turning(Quat q) {
    float s = q.c[3] < 0.f ? -1.f : 1.f, l = sqrtf(q.c[0] * q.c[0] + q.c[1] * q.c[1] + q.c[2] * q.c[2]), by = l > 1e-7f ? 2.f * atan2f(l, s * q.c[3]) / l : 2.f;
    return v3(s * q.c[0] * by, s * q.c[1] * by, s * q.c[2] * by);
}
static Quat over(Quat q) { return (Quat){{q.c[0], -q.c[1], -q.c[2], q.c[3]}}; }

// ---- the bones
static size_t named(const RoughSpots *s, const char *name) { for (size_t i = 0; i < s->n; i++) if (!strcmp(AT(*s, i).name, name)) return i; return SIZE_MAX; }
/// Its mirror image's name, or its own.
static const char *mirror_name(Mem *m, const char *name) {
    const size_t n = strlen(name);
    if (n > 2 && !strcmp(name + n - 2, "_l")) return rig_words(m, "%.*s_r", (int)n - 2, name);
    if (n > 2 && !strcmp(name + n - 2, "_r")) return rig_words(m, "%.*s_l", (int)n - 2, name);
    return name;
}
static bool rig_of(Mem *m, const RoughAsk *a, Rig *o, RoughSpots *spots, RoughPose *pose, const char **why) {
    *spots = (RoughSpots){0}; *pose = (RoughPose){0}; *o = (Rig){0};
    if (!rough_posed(m, a, spots, pose, why)) return false;
    for (size_t i = 0; i < pose->at.n; i++) {
        size_t up = limber_up(pose, i);
        Quat back = up == NO_BONE ? STILL : quat_inv(AT(pose->turn, up));
        PUSH(m, o->off, up == NO_BONE ? AT(pose->at, i) : quat_turn(back, sub(AT(pose->at, i), AT(pose->at, up))));
        PUSH(m, o->turn, quat_norm(quat_mul(back, AT(pose->turn, i))));
    }
    for (size_t i = 0; i < spots->n; i++) {
        size_t b = AT(*spots, i).bone ? limber_bone(pose, AT(*spots, i).bone) : NO_BONE;
        PUSH(m, o->at, b == NO_BONE ? AT(*spots, i).at : quat_turn(quat_inv(AT(pose->turn, b)), sub(AT(*spots, i).at, AT(pose->at, b))));
    }
    return true;
}
static void tree_of(Fit *f, const RoughPose *p) {
    Mem *m = f->m;
    Tree *t = &f->tree;
    size_t cap = 0;
    t->n = p->bones.n, t->places = f->spots.n;
    t->joint = mem_grow(m, NULL, &cap, t->n + 1, sizeof *t->joint);
    for (size_t i = 0; i < t->n; i++) {
        const char *name = AT(p->bones, i).name;
        V3 along = v3(0.f, 0.f, 0.f), x = v3(1.f, 0.f, 0.f);
        PUSH(m, t->up, limber_up(p, i)); PUSH(m, t->moves, 0); PUSH(m, t->seen, 0);
        PUSH(m, t->twin, limber_bone(p, mirror_name(m, name)));
        t->joint[i] = joint_of(name);
        for (size_t k = i + 1; k < t->n && !(len(along) > 1e-6f); k++) if (limber_up(p, k) == i) along = sub(AT(p->bones, k).at, AT(p->bones, i).at);
        if (!(len(along) > 1e-6f)) { size_t up = AT(t->up, i); along = up == NO_BONE || !strcmp(name, "head") ? v3(0.f, -1.f, 0.f) : sub(AT(p->bones, i).at, AT(p->bones, up).at); }
        along = unit(along);
        // An arm hangs aside: its elbow bends round what lies across it and ahead.
        if (fabsf(along.c[0]) > 0.35f) { V3 c = cross(along, v3(0.f, -1.f, 0.f)); if (len(c) > 0.1f) x = unit(c); }
        x = unit(sub(x, mul(along, dot(x, along))));
        PUSH(m, t->axes, x); PUSH(m, t->axes, along); PUSH(m, t->axes, cross(x, along));
    }
    for (size_t i = 0; i < t->places; i++) {
        const RoughSpot *s = &AT(f->spots, i);
        PUSH(m, t->on, s->bone ? limber_bone(p, s->bone) : NO_BONE);
        PUSH(m, t->other, named(&f->spots, mirror_name(m, s->name)));
    }
}
/// The bones of what is seen may move, and those of its mirror image; not the first, which all hangs on, where another does as well.
static void moving(Fit *f) {
    Tree *t = &f->tree;
    for (size_t i = 0; i < f->seen.n; i++) for (int side = 0; side < 2; side++) {
        size_t p = AT(f->seen, i).place;
        if (side) p = AT(t->other, p);
        for (size_t b = p == SIZE_MAX ? NO_BONE : AT(t->on, p); b != NO_BONE; b = AT(t->up, b)) AT(t->moves, b) = strcmp(t->joint[b]->name, "jaw") != 0, AT(t->seen, b) = AT(t->seen, b) || !side;
    }
    for (size_t b = 0; b < t->n; b++) if (AT(t->moves, b) && AT(t->up, b) != NO_BONE) PUSH(f->m, f->bones, (uint32_t)b);
}

/// Every bone and place of a way, in the form's own space.
static void stand(const Fit *f, const Way *w, Mem *m, Stoods *bones, V3s *at) {
    const Tree *t = &f->tree;
    SIZED(m, *bones, t->n); SIZED(m, *at, t->places);
    for (size_t b = 0; b < t->n; b++) {
        V3 off = AT(f->rig.off, b), roll = v3(0.f, 0.f, 0.f);
        for (size_t s = 0; s < f->sliders; s++) { float by = w->slid[s] - f->now[s]; if (by != 0.f) off = add(off, mul(AT(f->by[s].off, b), by)), roll = add(roll, mul(AT(f->by[s].at, t->places + b), by)); }
        Quat q = quat_mul(AT(w->bent, b), quat_mul(spun(roll), AT(f->rig.turn, b)));
        size_t up = AT(t->up, b);
        AT(*bones, b) = up == NO_BONE ? (Stood){off, quat_norm(q)} : (Stood){add(AT(*bones, up).at, quat_turn(AT(*bones, up).turn, off)), quat_norm(quat_mul(AT(*bones, up).turn, q))};
    }
    for (size_t i = 0; i < t->places; i++) {
        V3 p = AT(f->rig.at, i);
        for (size_t s = 0; s < f->sliders; s++) { float by = w->slid[s] - f->now[s]; if (by != 0.f) p = add(p, mul(AT(f->by[s].at, i), by)); }
        size_t b = AT(t->on, i);
        AT(*at, i) = b == NO_BONE ? p : add(AT(*bones, b).at, quat_turn(AT(*bones, b).turn, p));
    }
}
static D3 laid(const Fit *f, const Way *w, V3 p) { return dadd(w->at, dmul(wide(quat_turn(w->turn, sub(p, f->mid))), w->size)); }
/// Where a place is on a photograph; `far`: how far before the lens. A place behind it is no smaller than next to it.
static double on(const RoughEye *e, D3 p, double out[2]) {
    const D3 d = dsub(p, e->from);
    const double far = most(-ddot(d, e->back), 1e-3 * e->away);
    out[0] = e->c[0] + e->f * ddot(d, e->right) / far;
    out[1] = e->c[1] - e->f * ddot(d, e->up) / far;
    return far;
}

// ---- the sliders
typedef struct { Fit *f; Rig out[SLID]; float by[SLID]; bool ok[SLID]; Mem own[SLID]; } Sliding;
static RoughAsk asked(Mem *m, const Fit *f, const float *slid) {
    RoughAsk a = *f->a;
    RoughSets sets = {0};
    for (size_t i = 0; i < a.sets.n; i++) PUSH(m, sets, AT(a.sets, i));
    for (size_t s = 0; s < f->sliders; s++) PUSH(m, sets, ((RoughSet){f->slides[s], slid[s]}));
    a.sets = sets;
    return a;
}
static void slide_some(void *of, size_t from, size_t to) {
    Sliding *w = of;
    for (size_t s = from; s < to; s++) {
        Mem *m = &w->own[s];
        float slid[SLID];
        RoughSpots spots;
        RoughPose pose;
        const char *why;
        memcpy(slid, w->f->now, sizeof slid);
        // Toward where there is more room.
        float room = w->f->most_[s] - w->f->least_[s], step = 0.08f * room;
        slid[s] += w->f->most_[s] - slid[s] > step ? step : -step;
        w->by[s] = slid[s] - w->f->now[s];
        const RoughAsk a = asked(m, w->f, slid);
        w->ok[s] = rig_of(m, &a, &w->out[s], &spots, &pose, &why) && spots.n == w->f->tree.places && pose.at.n == w->f->tree.n;
    }
}
/// The rig where the sliders are now, and how each changes it. False: it does not stand so.
static bool slid_to(Fit *f, const float *slid) {
    float was[SLID];
    RoughSpots spots;
    RoughPose pose;
    Rig r;
    const char *why;
    memcpy(was, f->now, sizeof was);
    const RoughAsk a = asked(f->m, f, slid);
    if (!rig_of(f->m, &a, &r, &spots, &pose, &why) || spots.n != f->tree.places || pose.at.n != f->tree.n) return false;
    memcpy(f->now, slid, sizeof f->now);
    f->rig = r;
    Sliding w = {.f = f};
    for (size_t s = 0; s < f->sliders; s++) mem_open(&w.own[s]);
    share(f->sliders, 1, f->threads, slide_some, &w);
    for (size_t s = 0; s < f->sliders; s++) {
        Rig d = {0};
        const float by = w.ok[s] ? 1.f / w.by[s] : 0.f;
        for (size_t i = 0; i < f->tree.n; i++) PUSH(f->m, d.off, w.ok[s] ? mul(sub(AT(w.out[s].off, i), AT(r.off, i)), by) : v3(0.f, 0.f, 0.f));
        for (size_t i = 0; i < f->tree.places; i++) PUSH(f->m, d.at, w.ok[s] ? mul(sub(AT(w.out[s].at, i), AT(r.at, i)), by) : v3(0.f, 0.f, 0.f));
        // Behind the places: how each bone's turn changes.
        for (size_t i = 0; i < f->tree.n; i++) PUSH(f->m, d.at, w.ok[s] ? mul(turning(quat_mul(AT(w.out[s].turn, i), quat_inv(AT(r.turn, i)))), by) : v3(0.f, 0.f, 0.f));
        f->by[s] = d;
        mem_close(&w.own[s]);
    }
    return true;
}

// ---- least squares
typedef struct { size_t n; Reals a, b, row; double cost; } Sums;
/// One thing that should be nought, `off` in errors of its usual size, and how it changes with every number (`row`, which is emptied).
static void term(Sums *s, double off, double much, size_t from, size_t to) {
    double *r = s->row.p;
    for (size_t i = from; i < to; i++) if (r[i] != 0.) {
        const double x = r[i] * much;
        AT(s->b, i) -= x * off;
        for (size_t k = from; k <= i; k++) s->a.p[i * s->n + k] += x * r[k];
    }
    for (size_t i = from; i < to; i++) r[i] = 0.;
}
static void one(Sums *s, size_t i, double off, double by) { AT(s->a, i * s->n + i) += by * by; AT(s->b, i) -= by * off; s->cost += off * off; }
typedef struct { double loose, firm; bool stiff; } How;                       // loose: from how many errors on a place is taken for misread; firm: how much gladlier than at last it stays as it was; stiff: only laid, nothing bends
static const How LAST = {.loose = 6., .firm = 1.};
static size_t lowest_foot(const Fit *f, const V3s *at);
static size_t many(const Fit *f, const How *h) { return h->stiff ? LAID : LAID + f->sliders + 3 * f->bones.n; }
/// Costs of a way; with `s` the sums for a step from there too.
static double weighed(const Fit *f, const Way *w, const How *h, Sums *s, Mem *m) {
    const Tree *t = &f->tree;
    Stoods bones = {0};
    V3s at = {0};
    Sums none = {0};
    const bool sums = s != NULL;
    if (!s) s = &none;
    s->cost = 0.;
    stand(f, w, m, &bones, &at);
    V3s slid[SLID] = {{0}};
    if (sums && !h->stiff) for (size_t k = 0; k < f->sliders; k++) { Stoods b = {0}; Way o = *w; o.slid[k] += 0.01f; stand(f, &o, m, &b, &slid[k]); }
    const size_t n = many(f, h);
    #define ROW(i) (*({ size_t r_ = (i); if (r_ >= s->row.n) give_up("a fit has fewer numbers than that"); &s->row.p[r_]; }))
    // The pixels.
    for (size_t i = 0; i < f->seen.n; i++) {
        const Seen *q = &AT(f->seen, i);
        const RoughEye *e = &AT(*f->eyes, q->eye);
        if (q->out) continue;
        V3 own = AT(at, q->place);
        const D3 p = laid(f, w, own), arm = dsub(p, w->at);
        double is[2];
        const double far = on(e, p, is), off[2] = {(is[0] - q->at[0]) / f->px, (is[1] - q->at[1]) / f->px}, r = (off[0] * off[0] + off[1] * off[1]) / (h->loose * h->loose), much = 1. / (1. + r);
        s->cost += h->loose * h->loose * log1p(r);
        if (!sums) continue;
        for (int k = 0; k < 2; k++) {
            // How the pixel moves with the place.
            const double z = k ? (e->c[1] - is[1]) : (is[0] - e->c[0]);
            const D3 g = dmul(dadd(dmul(k ? e->up : e->right, e->f), dmul(e->back, z)), (k ? -1. : 1.) / (far * f->px));
            const D3 round_ = dcross(arm, g);
            for (size_t c = 0; c < 3; c++) ROW(c) = round_.c[c], ROW(3 + c) = g.c[c];
            ROW(6) = ddot(arm, g);
            if (!h->stiff) {
                // The same way, as the form itself has it.
                const D3 in = dmul(wide(quat_turn(quat_inv(w->turn), v3((float)g.c[0], (float)g.c[1], (float)g.c[2]))), w->size);
                for (size_t c = 0; c < f->sliders; c++) ROW(LAID + c) = ddot(in, wide(sub(AT(slid[c], q->place), own))) * 100.;
                for (size_t c = 0; c < f->bones.n; c++) {
                    const size_t b = AT(f->bones, c), up = AT(t->up, b);
                    bool hangs = false;
                    for (size_t j = AT(t->on, q->place); j != NO_BONE && !hangs; j = AT(t->up, j)) hangs = j == b;
                    if (!hangs) continue;
                    const D3 turns = dcross(wide(sub(own, AT(bones, b).at)), in);
                    for (size_t x = 0; x < 3; x++) ROW(LAID + f->sliders + 3 * c + x) = ddot(turns, wide(quat_turn(AT(bones, up).turn, AT(t->axes, 3 * b + x))));
                }
            }
            term(s, off[k], much, 0, n);
        }
    }
    // How it lies: level, facing as was said, as far off as the thing is.
    const V3 lean = turning(w->turn);
    static const double TIPS[3] = {4., 3., 4.};
    for (size_t c = 0; c < 3; c++) { const double by = 1. / (TIPS[c] * DEG); if (sums) one(s, c, (double)lean.c[c] * by, by); else s->cost += sq_((double)lean.c[c] * by); }
    for (size_t i = 0; i < f->eyes->n; i++) {
        const RoughEye *e = &AT(*f->eyes, i);
        const double by = 1. / ((f->deep ? 2. : 0.06) * (double)f->tall * w->size), off = (-ddot(dsub(w->at, e->from), e->back) - e->away) * by;
        s->cost += off * off;
        if (sums) { for (size_t c = 0; c < 3; c++) ROW(3 + c) = -e->back.c[c] * by; term(s, off, 1., 0, LAID); }
    }
    if (h->stiff) return s->cost;
    // What stood on the floor does so still, on one floor, its soles flat, and as far to the side: no leg goes through the other one. A place far off it is lifted, and costs little more the farther it is.
    const size_t foot = lowest_foot(f, &at);
    const double let = h->loose > LAST.loose ? h->loose * .5 : 2.;
    for (size_t i = 0; i < t->places && foot != SIZE_MAX; i++) if (!isnan(AT(f->low, i))) for (int k = 0; k < (AT(f->foot, i) ? 4 : 1); k++) {
        if (k == 1 && AT(f->limb, i) == NO_BONE) continue;
        const size_t on_ = AT(t->on, i);
        const V3 tips = k > 1 && on_ != NO_BONE ? turning(quat_mul(AT(bones, on_).turn, quat_inv(AT(f->flat, i)))) : v3(0.f, 0.f, 0.f);
        const double by = k > 1 ? 1. / (9. * DEG) : 1. / ((k ? 0.01 : AT(f->foot, i) ? 0.008 : 0.02) * (double)f->tall);
        const double off = by * (double)(k > 1 ? tips.c[k - 2] : k ? AT(at, i).c[0] - AT(bones, AT(f->limb, i)).at.c[0] - AT(f->side, i) : AT(at, i).c[2] - AT(f->low, i) - (AT(at, foot).c[2] - AT(f->low, foot))), r = off * off / (let * let), much = 1. / (1. + r);
        s->cost += let * let * log1p(r);
        if (!sums) continue;
        for (size_t c = 0; c < f->bones.n; c++) {
            const size_t b = AT(f->bones, c), up = AT(t->up, b);
            for (int q = 0; q < (k > 1 ? 1 : 2); q++) {
                // The other end: the lowest foot, or the joint its leg begins with.
                const size_t place = q ? foot : i, end = q && k ? AT(f->limb, i) : NO_BONE;
                bool hangs = false;
                for (size_t j = end != NO_BONE ? AT(t->up, end) : AT(t->on, place); j != NO_BONE && !hangs; j = AT(t->up, j)) hangs = j == b;
                if (hangs) for (size_t x = 0; x < 3; x++) {
                    const V3 way = quat_turn(AT(bones, up).turn, AT(t->axes, 3 * b + x));
                    ROW(LAID + f->sliders + 3 * c + x) += (q ? -by : by) * (double)(k > 1 ? way.c[k - 2] : cross(way, sub(end != NO_BONE ? AT(bones, end).at : AT(at, place), AT(bones, b).at)).c[k ? 0 : 2]);
                }
            }
        }
        term(s, off, much, 0, n);
    }
    // No arm goes through the trunk: elbow, wrist and the middle between them stay off the line from hips to neck.
    for (int i = 0; i < 6; i++) {
        const size_t *arm = t->arms[i / 3], b0 = t->trunk[0], b1 = t->trunk[1];
        if (arm[0] == NO_BONE || arm[1] == NO_BONE || b0 == NO_BONE || b1 == NO_BONE) continue;
        const size_t last = arm[i % 3 == 0 ? 0 : 1];
        const V3 a = AT(bones, b0).at, up = sub(AT(bones, b1).at, a), q = i % 3 == 1 ? lerp(AT(bones, arm[0]).at, AT(bones, arm[1]).at, 0.5f) : AT(bones, last).at;
        const V3 from = sub(q, add(a, mul(up, withinf(dot(sub(q, a), up) / mostf(dot(up, up), 1e-12f), -0.15f, 1.f))));
        const double d = (double)len(from) / (double)f->tall, by = 1. / 0.012, off = (0.085 - d) * by;
        if (!(off > 0.) || !(d > 1e-6)) continue;
        s->cost += off * off;
        if (!sums) continue;
        const V3 way = unit(from);
        for (size_t c = 0; c < f->bones.n; c++) {
            const size_t b = AT(f->bones, c);
            bool hangs = false, trunk = false;
            for (size_t j = AT(t->up, last); j != NO_BONE && !hangs; j = AT(t->up, j)) hangs = j == b;
            for (size_t j = b1; j != NO_BONE && !trunk; j = AT(t->up, j)) trunk = j == b;
            if (hangs && !trunk) for (size_t x = 0; x < 3; x++) ROW(LAID + f->sliders + 3 * c + x) = -by / (double)f->tall * (double)dot(way, cross(quat_turn(AT(bones, AT(t->up, b)).turn, AT(t->axes, 3 * b + x)), sub(q, AT(bones, b).at)));
        }
        term(s, off, 1., 0, n);
    }
    // As it was, each slider and joint.
    for (size_t c = 0; c < f->sliders; c++) { const double by = 1. / (double)f->gives[c], off = (double)(w->slid[c] - f->first[c]) * by; if (sums) one(s, LAID + c, off, by); else s->cost += off * off; }
    for (size_t c = 0; c < f->bones.n; c++) {
        const size_t b = AT(f->bones, c), k = LAID + f->sliders + 3 * c;
        const Joint_ *j = t->joint[b];
        const V3 bent = turning(AT(w->bent, b)), all = turning(quat_mul(AT(w->bent, b), AT(f->rig.turn, b))), stance = turning(AT(f->rig.turn, b));
        const float easy[3] = {j->bend, j->twist, j->aside};
        for (size_t x = 0; x < 3; x++) { const double by = h->firm / ((double)easy[x] * DEG); const double off = (double)dot(bent, AT(t->axes, 3 * b + x)) * by; if (sums) one(s, k + x, off, by); else s->cost += off * off; }
        // Not past what the joint does, or what its stance does already.
        const double now = (double)dot(all, AT(t->axes, 3 * b)) / DEG, was = (double)dot(stance, AT(t->axes, 3 * b)) / DEG, lo = least((double)j->least_, was - 5.), hi = most((double)j->most_, was + 5.);
        if (now < lo || now > hi) { const double off = (now - (now < lo ? lo : hi)) / 3.; if (sums) one(s, k, off, 1. / (3. * DEG)); else s->cost += off * off; }
        for (size_t x = 1; x < 3; x++) {
            const double by = (double)dot(bent, AT(t->axes, 3 * b + x)) / DEG, end = 8. + 2. * (double)easy[x], off = (fabs(by) - end) / 3.;
            if (off > 0.) { if (sums) one(s, k + x, by < 0. ? -off : off, 1. / (3. * DEG)); else s->cost += off * off; }
        }
        // The other side does the same.
        const size_t twin = AT(t->twin, b);
        if (twin == b || twin == NO_BONE || twin < b || !AT(t->moves, twin)) continue;
        size_t c2 = c;
        while (c2 < f->bones.n && AT(f->bones, c2) != twin) c2++;
        if (c2 == f->bones.n) continue;
        const V3 same = turning(over(AT(w->bent, twin)));
        for (size_t x = 0; x < 3; x++) {
            const V3 a = AT(t->axes, 3 * b + x);
            const double by = 1. / ((AT(t->seen, b) && AT(t->seen, twin) ? 1.5 : 0.6) * (double)easy[x] * DEG), off = (double)dot(sub(bent, same), a) * by;       // where both are seen each may do its own
            s->cost += off * off;
            if (!sums) continue;
            ROW(k + x) = by;
            for (size_t y = 0; y < 3; y++) { const V3 o = AT(t->axes, 3 * twin + y); ROW(LAID + f->sliders + 3 * c2 + y) = -by * (double)dot(v3(o.c[0], -o.c[1], -o.c[2]), a); }
            term(s, off, 1., k, LAID + f->sliders + 3 * c2 + 3);
        }
    }
    #undef ROW
    return s->cost;
}
static Way way_copy(Mem *m, const Way *w) { Way o = *w; o.bent = (Quats){0}; for (size_t i = 0; i < w->bent.n; i++) PUSH(m, o.bent, AT(w->bent, i)); return o; }
/// Downhill from there, `times` at the most.
static void downhill(const Fit *f, Way *w, const How *h, int times) {
    Mem own;
    mem_open(&own);
    Sums s = {.n = many(f, h)};
    Reals a = {0}, b = {0};
    Way to = way_copy(&own, w);
    double damp = 1e-3;
    SIZED(&own, s.a, s.n * s.n); SIZED(&own, s.b, s.n); SIZED(&own, s.row, s.n); SIZED(&own, a, s.n * s.n); SIZED(&own, b, s.n);
    FILL(s.row, 0.);
    for (int i = 0; i < times; i++) {
        Mem step;
        mem_open(&step);
        FILL(s.a, 0.); FILL(s.b, 0.);
        w->cost = weighed(f, w, h, &s, &step);
        bool better = false;
        double gained = 0.;
        for (int t = 0; t < 8 && !better; t++) {
            for (size_t k = 0; k < s.n; k++) { for (size_t j = 0; j <= k; j++) a.p[k * s.n + j] = s.a.p[k * s.n + j]; a.p[k * s.n + k] += damp * s.a.p[k * s.n + k] + 1e-12; b.p[k] = s.b.p[k]; }
            if (!knead_solved(a.p, b.p, s.n, 1)) { damp = most(damp * 8., 1e-6); continue; }
            // No step turns anything by more than half a right angle.
            double far = 0.;
            for (size_t k = 0; k < s.n; k++) if (k < 3 || k >= LAID + f->sliders) far = most(far, fabs(AT(b, k)));
            const double by = far > .8 ? .8 / far : 1.;
            to.turn = quat_norm(quat_mul(spun(v3((float)(AT(b, 0) * by), (float)(AT(b, 1) * by), (float)(AT(b, 2) * by))), w->turn));
            to.at = dadd(w->at, dmul(d3(AT(b, 3), AT(b, 4), AT(b, 5)), by));
            to.size = w->size * exp(within(AT(b, 6) * by, -.7, .7));
            if (!h->stiff) {
                for (size_t k = 0; k < f->sliders; k++) to.slid[k] = withinf(w->slid[k] + (float)(AT(b, LAID + k) * by), f->least_[k], f->most_[k]);
                for (size_t c = 0; c < f->bones.n; c++) {
                    const size_t bone = AT(f->bones, c), k = LAID + f->sliders + 3 * c;
                    V3 d = v3(0.f, 0.f, 0.f);
                    for (size_t x = 0; x < 3; x++) d = add(d, mul(AT(f->tree.axes, 3 * bone + x), (float)(AT(b, k + x) * by)));
                    AT(to.bent, bone) = quat_norm(quat_mul(spun(d), AT(w->bent, bone)));
                }
            }
            to.cost = weighed(f, &to, h, NULL, &step);
            if (to.cost < w->cost) { better = true; gained = w->cost - to.cost; damp = most(damp * .2, 1e-9); } else damp = most(damp * 8., 1e-6);
        }
        if (better) {
            const Quats bent = w->bent;
            *w = to;
            w->bent = bent;
            for (size_t k = 0; k < bent.n; k++) AT(w->bent, k) = AT(to.bent, k);
        }
        mem_close(&step);
        if (!better || gained < 1e-5 * (1. + w->cost)) break;
    }
    mem_close(&own);
}

// ---- a fit begun
static bool named_so(const char *name, const char *const *all, size_t many_) {
    const size_t n = strlen(name) - (strlen(name) > 2 && name[strlen(name) - 2] == '_' ? 2 : 0);
    for (size_t i = 0; i < many_; i++) if (strlen(all[i]) == n && !strncmp(all[i], name, n)) return true;
    return false;
}
/// Which places are on the floor in this stance: its feet, and what else it lies or sits on.
static void rests(Fit *f, const RoughPose *p) {
    static const char *const FEET[] = {"paw", "hindpaw", "hoof", "hindhoof", "toe", "heel", "little_toe", "foot"}, *const LIES[] = {"elbow", "breast", "hock", "wrist"}, *const SITS[] = {"hock"};
    const bool lies = !strcmp(f->a->pose, "lie"), sits = !strcmp(f->a->pose, "sit");
    float low = 1e9f;
    for (size_t i = 0; i < f->spots.n; i++) if (named_so(AT(f->spots, i).name, FEET, 8)) low = leastf(low, AT(f->spots, i).at.c[2]);
    for (size_t i = 0; i < f->spots.n; i++) {
        const RoughSpot *s = &AT(f->spots, i);
        const float up = (s->at.c[2] - low) / f->tall;
        const bool foot = named_so(s->name, FEET, 8) && up < (lies ? 0.05f : 0.025f), other = !foot && ((lies && named_so(s->name, LIES, 4)) || (sits && named_so(s->name, SITS, 1))) && fabsf(up) < 0.07f;
        const size_t b = AT(f->tree.on, i);
        size_t limb = b;
        while (limb != NO_BONE && AT(f->tree.up, limb) != NO_BONE && AT(f->tree.twin, AT(f->tree.up, limb)) != AT(f->tree.up, limb)) limb = AT(f->tree.up, limb);
        PUSH(f->m, f->limb, limb);
        PUSH(f->m, f->low, foot || other ? s->at.c[2] : NAN); PUSH(f->m, f->side, s->at.c[0] - (limb == NO_BONE ? 0.f : AT(p->at, limb).c[0])); PUSH(f->m, f->foot, foot); PUSH(f->m, f->flat, b == NO_BONE ? STILL : AT(p->turn, b));
    }
}
/// How far the floor is from where it was: the lowest foot stands on it. SIZE_MAX: it has none.
static size_t lowest_foot(const Fit *f, const V3s *at) {
    size_t is = SIZE_MAX;
    for (size_t i = 0; i < f->tree.places; i++) if (AT(f->foot, i) && (is == SIZE_MAX || AT(*at, i).c[2] - AT(f->low, i) < AT(*at, is).c[2] - AT(f->low, is))) is = i;
    return is;
}
static bool begun(Fit *f, Mem *m, const RoughAsk *a, const RoughEyes *eyes, const RoughSeens *seen, unsigned threads, const char **why) {
    RoughPose pose;
    *f = (Fit){.m = m, .a = a, .eyes = eyes, .threads = threads};
    if (!rig_of(m, a, &f->rig, &f->spots, &pose, why)) return false;
    tree_of(f, &pose);
    static const char *const ARMS[2][2] = {{"lowerarm_l", "hand_l"}, {"lowerarm_r", "hand_r"}};
    for (int i = 0; i < 2; i++) for (int k = 0; k < 2; k++) f->tree.arms[i][k] = limber_bone(&pose, ARMS[i][k]);
    for (size_t i = 0; i < pose.bones.n; i++) PUSH(m, f->names, AT(pose.bones, i).name);
    f->tree.trunk[0] = limber_bone(&pose, "pelvis"), f->tree.trunk[1] = limber_bone(&pose, "neck_01");
    V3 lo = v3(1e9f, 1e9f, 1e9f), hi = v3(-1e9f, -1e9f, -1e9f), sum = v3(0.f, 0.f, 0.f);
    double box[4] = {1e30, 1e30, -1e30, -1e30}, wide_ = 0.;
    for (size_t i = 0; i < f->spots.n; i++) { V3 p = AT(f->spots, i).at; for (int k = 0; k < 3; k++) lo.c[k] = leastf(lo.c[k], p.c[k]), hi.c[k] = mostf(hi.c[k], p.c[k]); }
    f->tall = mostf(len(sub(hi, lo)), 1e-6f);
    rests(f, &pose);
    for (size_t i = 0; i < seen->n; i++) {
        const RoughSeen *s = &AT(*seen, i);
        PUSH(m, f->seen, ((Seen){.place = named(&f->spots, s->name), .eye = s->eye, .at = {s->at[0], s->at[1]}}));
        sum = add(sum, AT(f->spots, AT(f->seen, i).place).at);
    }
    f->mid = mul(sum, 1.f / (float)seen->n);
    // A pixel is read as well as the thing is large in the photograph: of the largest.
    for (size_t e = 0; e < eyes->n; e++) {
        box[0] = box[1] = 1e30, box[2] = box[3] = -1e30;
        for (size_t i = 0; i < seen->n; i++) if (AT(*seen, i).eye == e) for (int k = 0; k < 2; k++) box[k] = least(box[k], AT(*seen, i).at[k]), box[2 + k] = most(box[2 + k], AT(*seen, i).at[k]);
        if (box[2] > box[0]) wide_ = most(wide_, hypot(box[2] - box[0], box[3] - box[1]));
        for (size_t k = 0; k < e; k++) f->deep |= ddot(AT(*eyes, e).back, AT(*eyes, k).back) < .94;
    }
    f->px = most(.006 * wide_, 1e-6);
    moving(f);
    return true;
}
static bool sliding(Fit *f) {
    const RoughSliders all = rough_sliders(f->m, f->a->kind);
    for (size_t i = 0; i < sizeof TELLS / sizeof *TELLS && f->sliders < SLID; i++) {
        bool said = false;
        for (size_t k = 0; k < f->a->sets.n; k++) said |= !strcmp(AT(f->a->sets, k).name, TELLS[i]);
        for (size_t k = 0; k < all.n && !said; k++) if (!strcmp(AT(all, k).name, TELLS[i])) {
            const RoughSlider *s = &AT(all, k);
            const size_t n = f->sliders++;
            f->slides[n] = s->name, f->least_[n] = s->least, f->most_[n] = s->most, f->first[n] = f->now[n] = s->usual, f->gives[n] = (strcmp(s->name, "bulk") ? 0.22f : 0.12f) * (s->most - s->least);
        }
    }
    return slid_to(f, f->now);
}
/// As it stands, in the middle of the photographs, looking so many quarters to its left of where it should.
static Way first_way(Fit *f, int quarters) {
    Way w = {.turn = quat_axis(v3(0.f, 0.f, 1.f), (float)(quarters * 90. * DEG)), .size = 1.};
    memcpy(w.slid, f->now, sizeof w.slid);
    for (size_t b = 0; b < f->tree.n; b++) PUSH(f->m, w.bent, STILL);
    // Through the middle of the points of the first photograph, as large as they reach.
    const RoughEye *e = &AT(*f->eyes, AT(f->seen, 0).eye);
    double sum[2] = {0., 0.}, n = 0., wide_ = 0.;
    V3 mid = v3(0.f, 0.f, 0.f);
    for (size_t i = 0; i < f->seen.n; i++) if (AT(f->seen, i).eye == AT(f->seen, 0).eye) { n += 1.; mid = add(mid, AT(f->spots, AT(f->seen, i).place).at); for (int k = 0; k < 2; k++) sum[k] += AT(f->seen, i).at[k]; }
    mid = mul(mid, (float)(1. / n));
    float reach = 0.f;
    for (size_t i = 0; i < f->seen.n; i++) if (AT(f->seen, i).eye == AT(f->seen, 0).eye) { wide_ += hypot(AT(f->seen, i).at[0] - sum[0] / n, AT(f->seen, i).at[1] - sum[1] / n); reach += len(sub(AT(f->spots, AT(f->seen, i).place).at, mid)); }
    const D3 way = dsub(dadd(dmul(e->right, (sum[0] / n - e->c[0]) / e->f), dmul(e->up, (e->c[1] - sum[1] / n) / e->f)), e->back);
    w.at = dadd(e->from, dmul(way, e->away));
    w.size = most(wide_ * e->away / e->f, 1e-9) / most((double)reach, 1e-9);
    return w;
}
/// The way it lies, whichever it looks, then bent.
static Way begin(Fit *f) {
    Way best = {.cost = INFINITY};
    for (int q = 0; q < TRIES; q++) {
        Way w = first_way(f, q);
        downhill(f, &w, &(How){.loose = 60., .firm = 1., .stiff = true}, 14);
        if (w.cost < best.cost) best = w;
    }
    downhill(f, &best, &(How){.loose = 40., .firm = 3.}, 12);
    downhill(f, &best, &(How){.loose = 20., .firm = 1.}, 8);
    return best;
}
/// A head looks to one side or the other, and seen from the side both look much alike: each is tried.
typedef struct { const Fit *f; Way w[5]; Mem own[5]; } Looking;
static void look_some(void *of, size_t from, size_t to) {
    static const float YAW[5] = {0.f, 40.f, -40.f, 75.f, -75.f};
    Looking *l = of;
    for (size_t i = from; i < to; i++) {
        const Fit *f = l->f;
        Way *w = &l->w[i];
        size_t neck = 0;
        for (size_t c = 0; c < f->bones.n; c++) { const char *j = f->tree.joint[AT(f->bones, c)]->name; neck += !strcmp(j, "neck") || !strcmp(j, "head"); }
        for (size_t c = 0; c < f->bones.n && i; c++) {
            const size_t b = AT(f->bones, c);
            const char *j = f->tree.joint[b]->name;
            if (!strcmp(j, "neck") || !strcmp(j, "head")) AT(w->bent, b) = quat_axis(v3(0.f, 0.f, 1.f), to_radians(YAW[i] / (float)neck));
        }
        w->cost = INFINITY;
        downhill(f, w, &(How){.loose = 15., .firm = 2.}, 12);
        downhill(f, w, &(How){.loose = 15., .firm = 1.}, 20);
    }
}
static void looked(Fit *f, Way *w) {
    Looking l = {.f = f};
    size_t best = 0;
    for (size_t i = 0; i < 5; i++) { mem_open(&l.own[i]); l.w[i] = way_copy(&l.own[i], w); }
    share(5, 1, f->threads, look_some, &l);
    for (size_t i = 1; i < 5; i++) if (l.w[i].cost < l.w[best].cost * .98) best = i;
    *w = way_copy(f->m, &l.w[best]);
    for (size_t i = 0; i < 5; i++) mem_close(&l.own[i]);
}
static double off_of(const Fit *f, const Way *w, size_t i, double is[2]) {
    Mem own;
    Stoods bones = {0};
    V3s at = {0};
    mem_open(&own);
    stand(f, w, &own, &bones, &at);
    const Seen *q = &AT(f->seen, i);
    on(&AT(*f->eyes, q->eye), laid(f, w, AT(at, q->place)), is);
    mem_close(&own);
    return hypot(is[0] - q->at[0], is[1] - q->at[1]);
}

// ---- what was read wrong
typedef struct { const Fit *f; const Way *w; Reals gain, off; } Doubting;
static void doubt_some(void *of, size_t from, size_t to) {
    Doubting *d = of;
    for (size_t i = from; i < to; i++) {
        if (AT(d->f->seen, i).out) continue;
        Mem own;
        double is[2];
        mem_open(&own);
        // The rest by itself.
        Fit f = *d->f;
        f.m = &own;
        f.seen = (Seens){0};
        for (size_t k = 0; k < d->f->seen.n; k++) PUSH(&own, f.seen, AT(d->f->seen, k));
        AT(f.seen, i).out = true;
        Way w = way_copy(&own, d->w);
        downhill(&f, &w, &LAST, 8);
        AT(d->gain, i) = d->w->cost - w.cost;
        AT(d->off, i) = off_of(&f, &w, i, is);
        mem_close(&own);
    }
}
/// Leaves out, one after another, whose going lets the rest lie much easier, and which the rest has far from where it was read.
static void doubted(Fit *f, Way *w) {
    Doubting d = {.f = f, .w = w};
    const size_t most_ = f->seen.n / 5;
    if (f->seen.n < 7) return;
    for (size_t n = 0; n < most_; n++) {
        SIZED(f->m, d.gain, f->seen.n); SIZED(f->m, d.off, f->seen.n);
        FILL(d.gain, 0.); FILL(d.off, 0.);
        share(f->seen.n, 1, f->threads, doubt_some, &d);
        size_t top = 0, more = 0;
        for (size_t i = 0; i < d.gain.n; i++) if (AT(d.gain, i) > AT(d.gain, top)) top = i;
        // Many of the others as bad: then it is the form that is another, not the reading.
        for (size_t i = 0; i < d.gain.n; i++) more += i != top && AT(d.gain, i) > .4 * AT(d.gain, top);
        if (AT(d.gain, top) < 14. || AT(d.off, top) < 14. * f->px || more > 1 + f->seen.n / 8) return;
        AT(f->seen, top).out = true;
        downhill(f, w, &LAST, 20);
    }
}

// ---- what comes of it
/// Turns as a recipe says them, one bone after another, that bring the stance to where the fit has it.
static RoughTurns told(Mem *m, const Fit *f, const Way *w, const RoughAsk *a) {
    RoughTurns o = {0};
    RoughSpots spots;
    RoughPose p;
    Rig rig;
    const char *why;
    Mem own;
    mem_open(&own);
    Stoods bones = {0};
    V3s at = {0};
    if (!rig_of(&own, a, &rig, &spots, &p, &why)) { mem_close(&own); return o; }
    stand(f, w, &own, &bones, &at);
    // A part may lie turned as a whole: turns are said before that.
    const Quat q = a->part[0] && p.turn.n ? AT(p.turn, 0) : STILL;
    for (size_t i = 0; i < p.turn.n; i++) AT(p.turn, i) = quat_mul(quat_inv(q), AT(p.turn, i));
    for (size_t c = 0; c < f->bones.n; c++) {
        const size_t b = AT(f->bones, c);
        const Quat to = quat_norm(quat_mul(quat_mul(quat_inv(q), AT(bones, b).turn), quat_inv(AT(p.turn, b))));
        const float *e = to.c;
        const float side = withinf(2.f * (e[3] * e[1] - e[2] * e[0]), -1.f, 1.f);
        const float x = atan2f(2.f * (e[3] * e[0] + e[1] * e[2]), 1.f - 2.f * (e[0] * e[0] + e[1] * e[1])), z = atan2f(2.f * (e[3] * e[2] + e[0] * e[1]), 1.f - 2.f * (e[1] * e[1] + e[2] * e[2]));
        const V3 by = v3(roundf(to_degrees(x) * 10.f) / 10.f, roundf(to_degrees(asinf(side)) * 10.f) / 10.f, roundf(to_degrees(z) * 10.f) / 10.f);
        if (!(fabsf(by.c[0]) + fabsf(by.c[1]) + fabsf(by.c[2]) > 0.f)) continue;
        RoughTurns one_ = {0};
        PUSH(&own, one_, ((RoughTurn){AT(p.bones, b).name, by}));
        limber_turned(&p, &one_);
        PUSH(m, o, ((RoughTurn){rig_words(m, "%s", AT(p.bones, b).name), by}));
    }
    mem_close(&own);
    return o;
}
/// Where a place has to go so that it lies on its pixels: as little as brings it there; a foot that stands (`floor_`, NAN for others: how far the floor is above it) to that floor. False: no photograph that counts has it.
static bool goal(const Fit *f, const Way *w, size_t place, V3 at, float floor_, D3 *to) {
    double a[9] = {0.}, b[3] = {0.};
    const D3 p = laid(f, w, at);
    bool any = false;
    for (size_t i = 0; i < f->seen.n; i++) {
        const Seen *q = &AT(f->seen, i);
        const RoughEye *e = &AT(*f->eyes, q->eye);
        if (q->place != place || q->out) continue;
        const D3 way = dsub(dadd(dmul(e->right, (q->at[0] - e->c[0]) / e->f), dmul(e->up, (e->c[1] - q->at[1]) / e->f)), e->back), d = dmul(way, 1. / dlen(way)), o = dsub(e->from, p);
        const double along = ddot(o, d);
        for (int j = 0; j < 3; j++) { b[j] += o.c[j] - along * d.c[j]; for (int k = 0; k < 3; k++) a[j * 3 + k] += (j == k) - d.c[j] * d.c[k]; }
        any = true;
    }
    if (!isnan(floor_)) {
        const D3 up = wide(quat_turn(w->turn, v3(0.f, 0.f, 1.f)));
        for (int j = 0; j < 3; j++) { b[j] += 1e3 * up.c[j] * (double)floor_ * w->size; for (int k = 0; k < 3; k++) a[j * 3 + k] += 1e3 * up.c[j] * up.c[k]; }
        any = true;
    }
    for (int j = 0; j < 3; j++) a[j * 4] += isnan(floor_) ? 1e-3 : .2;
    if (!any || !knead_solved(a, b, 3, 1)) return false;
    *to = dadd(p, d3(b[0], b[1], b[2]));
    return true;
}
static double tenth(double x, double by) { return round(x * by) / by; }
static int worse(const void *a, const void *b) {
    const RoughOff *x = a, *y = b;
    if (x->odd != y->odd) return x->odd ? -1 : 1;
    if (x->px != y->px) return x->px > y->px ? -1 : 1;
    return x->seen < y->seen ? -1 : x->seen > y->seen;
}
static bool finished(Mem *m, const Fit *g, const Way *w, const RoughAsk *a, const RoughSeens *seen, RoughFit *out, const char **why) {
    // The form itself, its numbers as they are said; then only laid again.
    RoughAsk ask = *a;
    ask.sets = (RoughSets){0}; ask.turns = (RoughTurns){0};
    for (size_t i = 0; i < a->sets.n; i++) PUSH(m, ask.sets, AT(a->sets, i));
    for (size_t s = 0; s < g->sliders; s++) if (g->now[s] != g->first[s]) PUSH(m, ask.sets, ((RoughSet){g->slides[s], g->now[s]}));
    for (size_t i = 0; i < a->turns.n; i++) PUSH(m, ask.turns, AT(a->turns, i));
    const RoughTurns more = told(m, g, w, &ask);
    for (size_t i = 0; i < more.n; i++) PUSH(m, ask.turns, AT(more, i));
    Fit f;
    Way l = {0};
    for (int i = 0; i < 2; i++) {
        if (!begun(&f, m, &ask, g->eyes, seen, g->threads, why)) return false;
        for (size_t k = 0; k < f.seen.n; k++) AT(f.seen, k).out = AT(g->seen, k).out;
        for (size_t k = 0; k < f.low.n; k++) AT(f.low, k) = AT(g->low, k) * ask.height / g->a->height, AT(f.foot, k) = AT(g->foot, k);
        l = first_way(&f, 0);
        l.turn = w->turn;
        downhill(&f, &l, &(How){.loose = LAST.loose, .firm = 1., .stiff = true}, 30);
        if (i) break;
        ask.height = (float)strtod(rig_words(m, "%.4g", (double)ask.height * l.size), NULL);
        if (!(ask.height > 0.f && ask.height <= 100.f)) { *why = "the form would be of no size there could be: look at the points again, and at the match's size="; return false; }
    }
    Stoods bones = {0};
    V3s at = {0};
    stand(&f, &l, m, &bones, &at);
    // How it lies.
    const float *e = l.turn.c;
    out->turn = d3(dto_degrees(atan2(2. * (double)(e[3] * e[0] + e[1] * e[2]), 1. - 2. * (double)(e[0] * e[0] + e[1] * e[1]))), dto_degrees(asin(within(2. * (double)(e[3] * e[1] - e[2] * e[0]), -1., 1.))), dto_degrees(atan2(2. * (double)(e[3] * e[2] + e[0] * e[1]), 1. - 2. * (double)(e[1] * e[1] + e[2] * e[2]))));
    for (int k = 0; k < 3; k++) out->turn.c[k] = tenth(out->turn.c[k], 1e3);
    l.turn = quat_euler(out->turn);
    // What size is left over is in the pulls.
    const D3 zero = dsub(l.at, wide(quat_turn(l.turn, mul(f.mid, (float)l.size))));
    out->at = d3(tenth(zero.c[0], 1e6), tenth(zero.c[1], 1e6), tenth(zero.c[2], 1e6));
    l.size = 1.;
    l.at = dadd(out->at, wide(quat_turn(l.turn, f.mid)));
    ask.pulls = (RoughPulls){0};
    ask.reach = 0.07f * f.tall;
    const Quat back = quat_inv(l.turn);
    // Feet that stand; one far off the floor is lifted.
    Floats under = {0};
    const size_t foot = lowest_foot(&f, &at);
    for (size_t i = 0; i < f.tree.places; i++) {
        const float up = AT(f.foot, i) ? AT(at, i).c[2] - AT(f.low, i) - (AT(at, foot).c[2] - AT(f.low, foot)) : NAN;
        PUSH(m, under, up < 0.03f * f.tall ? -up : NAN);
        if (up >= 0.03f * f.tall) PUSH(m, out->lifted, AT(f.spots, i).name);
    }
    // The floor is in the middle of those, not at the lowest.
    float middle_ = 0.f, stand_ = 0.f;
    for (size_t i = 0; i < under.n; i++) if (!isnan(AT(under, i))) middle_ += AT(under, i), stand_ += 1.f;
    for (size_t i = 0; i < under.n; i++) AT(under, i) -= middle_ / mostf(stand_, 1.f);
    for (size_t i = 0; i < f.tree.places; i++) {
        D3 to;
        if (!goal(&f, &l, i, AT(at, i), AT(under, i), &to)) continue;
        const V3 by = quat_turn(back, v3((float)(to.c[0] - laid(&f, &l, AT(at, i)).c[0]), (float)(to.c[1] - laid(&f, &l, AT(at, i)).c[1]), (float)(to.c[2] - laid(&f, &l, AT(at, i)).c[2])));
        PUSH(m, ask.pulls, ((RoughPull){AT(at, i), add(AT(at, i), by)}));
        // Its mirror image the same, as its own bone has it, where nobody sees that.
        const size_t twin = AT(f.tree.other, i), b = AT(f.tree.on, i);
        D3 none;
        if (twin == i || twin == SIZE_MAX || goal(&f, &l, twin, AT(at, twin), AT(under, twin), &none)) continue;
        const size_t b2 = AT(f.tree.on, twin);
        const V3 in = b == NO_BONE ? by : quat_turn(quat_inv(AT(bones, b).turn), by), other = v3(-in.c[0], in.c[1], in.c[2]);
        PUSH(m, ask.pulls, ((RoughPull){AT(at, twin), add(AT(at, twin), b2 == NO_BONE ? other : quat_turn(AT(bones, b2).turn, other))}));
    }
    // How far off each was, and is.
    const KneadPull pull = knead_pull(m, &ask);
    double sum = 0., metres = 0., n = 0.;
    for (size_t i = 0; i < f.seen.n; i++) {
        const Seen *q = &AT(f.seen, i);
        const RoughEye *eye = &AT(*f.eyes, q->eye);
        double is[2], now[2];
        const double far = on(eye, laid(&f, &l, AT(at, q->place)), is);
        on(eye, laid(&f, &l, knead_drawn(&pull, AT(at, q->place))), now);
        const double px = hypot(is[0] - q->at[0], is[1] - q->at[1]);
        PUSH(m, out->offs, ((RoughOff){.seen = i, .px = px, .metres = px * far / eye->f, .left = hypot(now[0] - q->at[0], now[1] - q->at[1]), .by = {is[0], is[1]}, .odd = q->out}));
        if (!q->out) sum += px, metres += px * far / eye->f, n += 1.;
    }
    out->mean = sum / most(n, 1.), out->metres = metres / most(n, 1.);
    qsort(out->offs.p, out->offs.n, sizeof *out->offs.p, worse);
    // Joints that these points bend far, and the points next to each: up to three, the farthest first.
    for (int k = 0; k < 3; k++) {
        double top = 5.5;
        RoughStrain is = {0};
        for (size_t c = 0; c < g->bones.n; c++) {
            const size_t b = AT(g->bones, c);
            const Joint_ *j = g->tree.joint[b];
            const V3 bent = turning(AT(w->bent, b));
            const double much = sq_((double)dot(bent, AT(g->tree.axes, 3 * b)) / DEG / (double)j->bend) + sq_((double)dot(bent, AT(g->tree.axes, 3 * b + 1)) / DEG / (double)j->twist) + sq_((double)dot(bent, AT(g->tree.axes, 3 * b + 2)) / DEG / (double)j->aside);
            bool had = false;
            for (size_t i = 0; i < out->strained.n; i++) had |= !strcmp(AT(out->strained, i).bone, AT(g->names, b));
            if (much > top && !had) top = much, is = (RoughStrain){.bone = rig_words(m, "%s", AT(g->names, b)), .degrees = (double)len(bent) / DEG};
        }
        if (!is.bone) break;
        size_t near_[2] = {SIZE_MAX, SIZE_MAX};
        for (size_t i = 0; i < f.seen.n; i++) {
            size_t hops = 0, j = AT(f.tree.on, AT(f.seen, i).place);
            while (j != NO_BONE && strcmp(AT(g->names, j), is.bone) != 0) j = AT(f.tree.up, j), hops++;
            if (j == NO_BONE || AT(f.seen, i).out) continue;
            const char *name = AT(f.spots, AT(f.seen, i).place).name;
            if (is.by[0] && !strcmp(is.by[0], name)) continue;
            if (hops < near_[0]) near_[1] = near_[0], is.by[1] = is.by[0], near_[0] = hops, is.by[0] = name;
            else if (hops < near_[1]) near_[1] = hops, is.by[1] = name;
        }
        PUSH(m, out->strained, is);
    }
    // Named on the side that looks away.
    size_t sided = 0;
    for (size_t i = 0; i < f.seen.n; i++) {
        const Seen *q = &AT(f.seen, i);
        const size_t twin = AT(f.tree.other, q->place);
        bool both = twin == q->place || twin == SIZE_MAX;
        for (size_t k = 0; k < f.seen.n && !both; k++) both = AT(f.seen, k).eye == q->eye && AT(f.seen, k).place == twin;
        if (both) continue;
        const D3 d = dsub(laid(&f, &l, AT(at, q->place)), laid(&f, &l, AT(at, twin)));
        sided++;
        if (ddot(d, AT(*f.eyes, q->eye).back) < -.5 * dlen(d)) PUSH(m, out->far, AT(f.spots, q->place).name);
    }
    if (out->far.n * 2 <= sided) out->far = (RoughNames){0};
    out->ask = ask;
    return true;
}
/// Downhill with its sliders too, which are then as one says them; and where the form does not stand with these, half as far.
static void slid(Fit *f, Way *w) {
    downhill(f, w, &LAST, 15);
    for (int t = 0; t < 5; t++) {
        float to[SLID] = {0};
        for (size_t s = 0; s < f->sliders; s++) to[s] = withinf(roundf((f->now[s] + (w->slid[s] - f->now[s]) / (float)(1 << t)) * 100.f) / 100.f, f->least_[s], f->most_[s]);
        if (slid_to(f, to)) break;
    }
    memcpy(w->slid, f->now, sizeof w->slid);
}
enum { POSES = 6 };
typedef struct { const RoughAsk *ask; const RoughEyes *eyes; const RoughSeens *seen; unsigned threads; size_t n; bool bent; struct { Mem own; RoughAsk ask; Fit f; Way w; bool ok; } of[POSES]; } Posing;
static void pose_some(void *of, size_t from, size_t to) {
    Posing *p = of;
    for (size_t i = from; i < to; i++) {
        __auto_type o = &p->of[i];
        const char *why;
        if (!p->bent) { o->ok = begun(&o->f, &o->own, &o->ask, p->eyes, p->seen, p->threads, &why); if (o->ok) o->w = begin(&o->f); continue; }
        o->ok = o->ok && sliding(&o->f);
        if (!o->ok) continue;
        memcpy(o->w.slid, o->f.now, sizeof o->w.slid);
        looked(&o->f, &o->w);
        slid(&o->f, &o->w);
        downhill(&o->f, &o->w, &LAST, 15);
    }
}
bool rough_fit(Mem *m, const RoughAsk *a, bool poses, const RoughEyes *eyes, const RoughSeens *seen, unsigned threads, RoughFit *out, const char **why) {
    RoughAsk ask = *a;
    RoughSpots spots = {0};
    *out = (RoughFit){0};
    // Its size comes of the photographs; to begin with it is one a form of its kind is made for.
    ask.height = !strcmp(a->kind, "human") ? 1.7f : 1.f;
    ask.free = true;
    if (poses) ask.pose = "stand";
    if (!rough_spots(m, &ask, &spots, why)) return false;
    if (seen->n < ROUGH_FEWEST || !eyes->n) { *why = rig_words(m, "%zu of its places are named in the photographs: %d at the least, and 8 to 25 do", seen->n, ROUGH_FEWEST); return false; }
    for (size_t i = 0; i < seen->n; i++) {
        const RoughSeen *s = &AT(*seen, i);
        if (named(&spots, s->name) == SIZE_MAX || s->eye >= eyes->n || !(fabs(s->at[0]) < 1e6) || !(fabs(s->at[1]) < 1e6)) { *why = rig_words(m, "%s is no place of it", s->name); return false; }
        for (size_t k = 0; k < i; k++) if (AT(*seen, k).eye == s->eye && !strcmp(AT(*seen, k).name, s->name)) { *why = rig_words(m, "%s is named twice in one photograph", s->name); return false; }
    }
    Mem own;
    mem_open(&own);
    // The stance that has the least far to go: those that come near at first, each to its end.
    const RoughNames all = rough_poses(&own, a->kind);
    Posing p = {.ask = &ask, .eyes = eyes, .seen = seen, .threads = threads};
    const bool one_ = !poses || a->part[0];
    p.n = one_ ? 1 : (all.n < POSES ? all.n : POSES);
    for (size_t i = 0; i < p.n; i++) { mem_open(&p.of[i].own); p.of[i].ask = ask; if (!one_) p.of[i].ask.pose = AT(all, i); }
    share(p.n, 1, threads, pose_some, &p);
    double near_ = INFINITY;
    for (size_t i = 0; i < p.n; i++) if (p.of[i].ok) near_ = least(near_, p.of[i].w.cost);
    for (size_t i = 0; i < p.n; i++) p.of[i].ok = p.of[i].ok && !(p.of[i].w.cost > near_ * 1.6 + 20.);
    p.bent = true;
    share(p.n, 1, threads, pose_some, &p);
    size_t best = SIZE_MAX;
    for (size_t i = 0; i < p.n; i++) if (p.of[i].ok && (best == SIZE_MAX || p.of[i].w.cost < p.of[best].w.cost)) best = i;
    bool ok = best != SIZE_MAX;
    if (!ok) *why = "no way of standing brings it near these points: look at them again";
    if (ok) {
        Fit *f = &p.of[best].f;
        Way *w = &p.of[best].w;
        doubted(f, w);
        slid(f, w);
        // With the sliders where they are, the bones once more.
        memcpy(f->least_, f->now, sizeof f->least_); memcpy(f->most_, f->now, sizeof f->most_);
        downhill(f, w, &LAST, 25);
        const double end = w->cost;
        ok = finished(m, f, w, f->a, seen, out, why);
        for (size_t i = 0; i < p.n && ok; i++) if (i != best && p.of[i].ok && p.of[i].w.cost < end * 1.3 + 4.) PUSH(m, out->alike, AT(all, i));
    }
    for (size_t i = 0; i < p.n; i++) mem_close(&p.of[i].own);
    mem_close(&own);
    return ok;
}
