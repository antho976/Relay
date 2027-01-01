// Eyes that look like paint: an iris on one bare ball, with nothing clear over it that mirrors; a cornea no light
// goes through; and a head whose skin goes on through the ball, before the iris. An eye is known by its name, or by what it is: a small ball, one of a pair as high as each other, with a dark spot in the middle of what it shows.
#include "eye/in.h"
#include <strings.h>

enum { ORB_LEAST = 24, ORB_MOST = 30000, SPOTS = 5 };
typedef struct {
    Ids tris;
    int named;                   // 1: by an eye's name; -1: by one that is none; 0: by neither
    uint32_t first;
    V3 mid, way; float r, rough, coat;       // `way`: where its dark spot looks
} Orb;
LIST(Orb, Orbs);

static bool says(const char *name, const char *const *words, size_t n) { for (size_t i = 0; name && i < n; i++) if (strcasestr(name, words[i])) return true; return false; }
static int called(const char *name) {
    static const char *const NOT[] = {"button", "bead", "berry", "rivet", "wheel", "tyre", "tire", "nail", "screw", "bolt", "stud", "pearl", "knob", "fruit", "grape", "marble", "eyelet", "eyebrow", "eyelash", "eyelid", "goggle", "spectacle", "eyeglass", "eyepatch", "eyehole"}, *const EYE[] = {"eye", "iris", "sclera"};
    return says(name, NOT, sizeof NOT / sizeof *NOT) ? -1 : says(name, EYE, sizeof EYE / sizeof *EYE) ? 1 : 0;
}
static V3 corner(const Glance *e, size_t t, size_t k) { return AT(e->s->at, AT(e->s->corners, t * 3 + k)); }
/// The ball its points lie nearest to, and whether nearly all of them do and it is at least half of one.
static bool ball_of(const Glance *e, Orb *o) {
    double a[4][5] = {{0.}};
    V3 mid = v3(0.f, 0.f, 0.f), lo = v3(FLT_MAX, FLT_MAX, FLT_MAX), hi = mul(lo, -1.f);
    for (size_t i = 0; i < o->tris.n; i++) for (size_t k = 0; k < 3; k++) { const V3 p = corner(e, o->tris.p[i], k); mid = add(mid, mul(p, 1.f / (float)(o->tris.n * 3))); lo = lower(lo, p); hi = upper(hi, p); }
    const float size = len(sub(hi, lo));
    if (!(size > 1e-6f)) return false;
    for (size_t i = 0; i < o->tris.n; i++) for (size_t k = 0; k < 3; k++) {
        const V3 p = mul(sub(corner(e, o->tris.p[i], k), mid), 1.f / size);
        const double row[5] = {(double)p.c[0], (double)p.c[1], (double)p.c[2], 1., (double)dot(p, p)};
        for (int x = 0; x < 4; x++) for (int y = 0; y < 5; y++) a[x][y] += row[x] * row[y];
    }
    for (int x = 0; x < 4; x++) {
        int best = x;
        for (int y = x + 1; y < 4; y++) if (fabs(a[y][x]) > fabs(a[best][x])) best = y;
        if (!(fabs(a[best][x]) > 1e-9)) return false;
        for (int y = 0; y < 5; y++) { const double v = a[x][y]; a[x][y] = a[best][y]; a[best][y] = v; }
        for (int z = 0; z < 4; z++) if (z != x) { const double by = a[z][x] / a[x][x]; for (int y = x; y < 5; y++) a[z][y] -= by * a[x][y]; }
    }
    V3 c;
    for (int x = 0; x < 3; x++) c.c[x] = (float)(a[x][4] / a[x][x] / 2.);
    const double rr = a[3][4] / a[3][3] + (double)dot(c, c);
    if (!(rr > 0.)) return false;
    o->mid = add(mid, mul(c, size));
    o->r = (float)sqrt(rr) * size;
    size_t on = 0;
    int wide_ = 0;
    for (size_t i = 0; i < o->tris.n; i++) for (size_t k = 0; k < 3; k++) on += fabsf(glance_far(corner(e, o->tris.p[i], k), o->mid) - o->r) < .12f * o->r;
    for (int k = 0; k < 3; k++) wide_ += hi.c[k] - lo.c[k] > 1.5f * o->r;
    return on * 10 > o->tris.n * 3 * 8 && wide_ >= 2;
}
/// Whether there is a pupil on it: one dark spot, small, on what is a good deal lighter.
static bool spot_on(const Glance *e, Orb *o) {
    V3 way = v3(0.f, 0.f, 0.f);
    float darkest = FLT_MAX, dark = 0.f, all = 0.f, light = 0.f;
    uint32_t in = 0;
    float best = FLT_MAX;
    for (int pass = 0; pass < 2; pass++) for (size_t i = 0; i < o->tris.n; i++) {
        const uint32_t t = o->tris.p[i];
        const Tri3 q = review_tri(e->s, t);
        const float area = len(glance_out(e->s, t)) / (float)(SPOTS * (SPOTS + 1) / 2);
        for (int u = 0; u < SPOTS; u++) for (int v = 0; v + u < SPOTS; v++) {
            const float f = ((float)u + .33f) / (float)SPOTS, g = ((float)v + .33f) / (float)SPOTS;
            const V3 p = add(add(mul(q.p[0], 1.f - f - g), mul(q.p[1], f)), mul(q.p[2], g));
            V3 lab, smooth, its;
            if (!glance_read(e, t, p, &lab, &smooth, &its)) return false;
            const float is = lab.c[0];
            if (!pass) { darkest = leastf(darkest, is); continue; }
            all += area; light += is * area;
            if (is > darkest + .08f) continue;
            way = add(way, mul(unit(sub(p, o->mid)), area)); dark += area;
            if (is < best) { best = is; in = t; }
        }
    }
    if (!(dark > 0.f) || !(all > 0.f)) return false;
    // .34 in OKLab is .04 of the light: a pupil. A slit, with the dark rim of its iris, points .8 one way. The half of a ball it is on is light enough to show it.
    if (!(darkest < .34f && dark < .2f * all && len(way) > .75f * dark && light / all > darkest + .2f)) return false;
    o->way = unit(way);
    const Material *a = glance_stuff(e, in);
    o->rough = a ? a->rough : .5f; o->coat = a ? a->coat : 0.f;
    if (a && a->orm_map.of && e->uv) {
        const V3 c = glance_middle(e->s, in);
        const Tri3 q = review_tri(e->s, in);
        const V3 w = see_weights(c, q.p[0], q.p[1], q.p[2]);
        V2 uv = {{0.f, 0.f}};
        for (int j = 0; j < 2; j++) for (size_t k = 0; k < 3; k++) uv.c[j] += AT(*e->uv, (size_t)in * 3 + k).c[j] * w.c[k];
        Read r;
        material_read(a, &e->line, uv, v3(1.f, 1.f, 1.f), 1.f, 0.f, 0.f, &r);
        o->rough = sqrtf(r.surface.alpha);
    }
    return true;
}
static bool lets(const Glance *e, uint32_t t) { return !glance_judged(glance_stuff(e, t)); }
/// The first thing on the way that is not `o`.
static bool meets(const Glance *e, const Orb *o, V3 p, V3 d, float far, Hit *h) {
    float past = 0.f;
    for (int i = 0; i < 24 && bvh_next(&e->tree, p, d, past, far, h); i++) {
        past = h->t + o->r * 1e-4f;
        if (AT(e->piece, h->tri) != AT(e->piece, o->first)) return true;
    }
    return false;
}
static void tell(Glance *e, const Orb *o, float is, const char *text) {
    PUSH(e->m, e->out, ((Fault){.check = glance_words[GLANCE_EYES], .worth = is, .part = glance_part(e, o->first), .text = text, .fix = "", .at = {true, add(o->mid, mul(o->way, o->r))}, .near = o->r * 1.6f, .sided = true,
        .way = {atan2f(o->way.c[0], -o->way.c[1]) * 57.29578f, asinf(withinf(o->way.c[2], -1.f, 1.f)) * 57.29578f}}));
}
static bool eyed(const Glance *e, uint32_t t) { const Material *a = glance_stuff(e, t); const char *of = a && a->name ? a->name : "", *part = glance_part(e, t); return called(of) >= 0 && called(part) >= 0 && called(of) + called(part) > 0; }
/// A clear piece that is as wide as it is high: a line of tears along a lid is made of the same and is none.
static bool is_front(const Glance *e, uint32_t i) {
    const GlancePiece *p = &e->pieces.p[i];
    const Material *a = glance_stuff(e, p->first);
    if (p->tris < ORB_LEAST || p->tris > ORB_MOST || !lets(e, p->first) || !(strcasestr(glance_part(e, p->first), "cornea") || (a && a->name && strcasestr(a->name, "cornea")))) return false;
    const float size = len(sub(p->hi, p->lo));
    float all = 0.f;
    for (uint32_t t = 0; t < e->piece.n; t++) if (AT(e->piece, t) == i) all += .5f * len(glance_out(e->s, t));
    return all > .2f * size * size;
}
/// Looks in through each clear front of an eye: what is met there first is the eye, and not the skin of a head that goes on through the ball. A painted
/// ball hides that skin; an iris that lies deeper has it before it. The largest share of a front that is so.
static float blocked(Glance *e) {
    float worst = 0.f;
    for (size_t i = 0; i < e->pieces.n; i++) {
        const GlancePiece *p = &e->pieces.p[i];
        const Material *a = glance_stuff(e, p->first);
        if (!is_front(e, (uint32_t)i)) continue;
        const float size = len(sub(p->hi, p->lo));
        float all = 0.f, shut = 0.f;
        V3 at = v3(0.f, 0.f, 0.f), way = at;
        uint32_t by = 0;
        for (uint32_t t = 0; t < e->piece.n; t++) {
            if (AT(e->piece, t) != i) continue;
            const V3 out = glance_out(e->s, t), mid = glance_middle(e->s, t), in = mul(unit(out), -1.f);
            const float area = len(out);
            if (!(area > 0.f)) continue;
            float past = size * 1e-5f;
            uint32_t first = UINT32_MAX;
            Hit h;
            // What lies under a lid is not seen, whatever goes through it there.
            bool under = false;
            for (int k = 0; k < 12 && !under && bvh_next(&e->tree, mid, mul(in, -1.f), past, size, &h); k++) { past = h.t + size * 1e-5f; under = !lets(e, h.tri); }
            if (under) continue;
            past = 0.f;
            for (int k = 0; k < 12 && bvh_next(&e->tree, mid, in, past, size, &h); k++) {
                past = h.t + size * 1e-5f;
                if (lets(e, h.tri)) continue;
                if (eyed(e, h.tri)) { all += area; if (first != UINT32_MAX) { shut += area; by = first; at = add(at, mul(mid, area)); way = add(way, mul(in, -area)); } break; }
                // Met from behind, it is the wall of a socket, and this bit of the front lies in the flesh, where nobody sees it.
                if (first == UINT32_MAX && dot(glance_out(e->s, h.tri), in) > 0.f) break;
                if (first == UINT32_MAX) first = h.tri;
            }
        }
        if (!(shut > .03f * all)) continue;
        Orb o = {.first = by, .mid = mul(at, 1.f / shut), .way = unit(way), .r = .4f * size};
        o.mid = sub(o.mid, mul(o.way, o.r));
        tell(e, &o, 1.7f, TELL("%s goes through the eye between %s and its iris, before %.0f%% of what is seen there: cut it away inside the ball", *glance_part(e, by) ? glance_part(e, by) : "a face", a && a->name ? a->name : "its cornea", (double)(shut / all * 100.f)));
        worst = 1.7f;
    }
    return worst;
}
void glance_eyes(Glance *e) {
    const float shut = blocked(e);
    Orbs all = {0};
    Ids which = {0};
    glance_number(e, GLANCE_EYES, shut, 1.f, shut > 0.f ? "of an eye with something before its iris" : "there is no eye on it");
    SIZED(e->m, which, e->pieces.n);
    FILL(which, UINT32_MAX);
    for (size_t i = 0; i < e->pieces.n; i++) {
        const GlancePiece *p = &e->pieces.p[i];
        const V3 d = sub(p->hi, p->lo);
        const float least_ = leastf(d.c[0], leastf(d.c[1], d.c[2])), most_ = mostf(d.c[0], mostf(d.c[1], d.c[2]));
        if (p->tris < ORB_LEAST || p->tris > ORB_MOST || !(least_ > .3f * most_)) continue;
        const char *mat = p->mat < e->b->mats.n ? e->b->mats.p[p->mat] : "";
        const int a = called(mat), b = called(glance_part(e, p->first)), named = a < 0 || b < 0 ? -1 : a > 0 || b > 0;
        // An eye by itself fills all of its file; one without a name is a small thing on a larger.
        if (named < 0 || (!named && most_ > .12f * e->size)) continue;
        which.p[i] = (uint32_t)all.n;
        PUSH(e->m, all, ((Orb){.named = named, .first = p->first}));
    }
    if (!all.n) return;
    for (uint32_t t = 0; t < e->piece.n; t++) { const uint32_t o = which.p[e->piece.p[t]]; if (o != UINT32_MAX) PUSH(e->m, all.p[o].tris, t); }
    size_t n = 0;
    LIST(float, Sizes);
    Sizes balls = {0};
    for (size_t i = 0; i < all.n; i++) { if (!ball_of(e, &all.p[i])) continue; PUSH(e->m, balls, all.p[i].r); if (spot_on(e, &all.p[i])) all.p[n++] = all.p[i]; }
    all.n = n;
    float worst = shut;
    const char *what = shut > 0.f ? "of an eye with something before its iris" : "no eye on it is only paint";
    for (size_t i = 0; i < all.n; i++) {
        const Orb *o = &all.p[i];
        // Without a name it is one of two: as large, as high, and looking the same way or to its own side of it.
        bool pair = false;
        for (size_t k = 0; k < all.n && !o->named; k++) {
            const Orb *q = &all.p[k];
            const V3 to = unit(sub(q->mid, o->mid));
            pair |= k != i && fabsf(q->r - o->r) < .06f * o->r && glance_far(q->mid, o->mid) < 14.f * o->r && fabsf(q->mid.c[2] - o->mid.c[2]) < .3f * o->r && dot(sub(o->way, mul(to, 2.f * dot(o->way, to))), q->way) > .9f;
        }
        // Beads, bubbles and rivets come in many, eyes in twos.
        int alike = 0;
        for (size_t k = 0; k < balls.n; k++) alike += fabsf(balls.p[k] - o->r) < .06f * o->r;
        if (!o->named && (!pair || alike > 2)) continue;
        const Material *a = glance_stuff(e, o->first);
        const char *name = *glance_part(e, o->first) ? glance_part(e, o->first) : a && a->name ? a->name : "an eye";
        // Five rays round the spot: one alone goes through the pole of a ball, where its faces meet.
        Hit h = {0};
        int met = 0;
        const V3 x = unit(cross(o->way, fabsf(o->way.c[2]) < .8f ? v3(0.f, 0.f, 1.f) : v3(1.f, 0.f, 0.f))), y = cross(o->way, x);
        for (int k = 0; k < 5; k++) { Hit one; const V3 n = unit(add(o->way, add(mul(x, .13f * cosf((float)k * 1.2566f + .3f)), mul(y, .13f * sinf((float)k * 1.2566f + .3f))))); if (meets(e, o, add(o->mid, mul(n, o->r * .8f)), n, o->r * .9f, &one)) { met++; h = one; } }
        const bool over = met > 2;
        const Material *skin = over ? glance_stuff(e, h.tri) : NULL;
        if (over && !lets(e, h.tri)) {
            // A lid that is shut, or a patch, hides it and means to; what is called a cornea does not.
            if (!skin || !skin->name || !strcasestr(skin->name, "cornea")) continue;
            tell(e, o, 1.6f, TELL("no light goes through %s, which lies over it: its iris is hidden. Its material wants KHR_materials_transmission 1 and ior 1.34", skin->name));
            if (worst < 1.6f) { worst = 1.6f; what = "of an eye that is hidden by its cornea"; }
        } else if (!over && o->rough > .2f && o->coat < .3f) {
            if (worst < 1.5f) { worst = 1.5f; what = "of an eye that is one painted ball"; }
            tell(e, o, 1.5f, TELL("%s is one painted ball: no clear layer over it, roughness %.2g. A real one mirrors what is round it in a clear cornea that stands out by a tenth of its radius, over an iris that lies deeper. a.eye(at=(%.4g, %.4g, %.4g), r=%.3g, look=(%.2f, %.2f, %.2f)) makes one",
                name, (double)o->rough, (double)o->mid.c[0], (double)o->mid.c[1], (double)o->mid.c[2], (double)o->r, (double)o->way.c[0], (double)o->way.c[1], (double)o->way.c[2]));
        }
    }
    glance_number(e, GLANCE_EYES, worst, 1.f, what);
}
