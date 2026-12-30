// `trace`: lines drawn on a picture, laid on a body. The camera the picture was seen from is found from where a few joints are in it, a ray goes
// through each place of a line, and what it meets is said as a place of the body (`spine_04:.4@22`), as `f.line`, `f.cord`, `f.panel` and
// `at=` take it. The C of src/review/trace.rs.
#include "shown/rig.h"
#include "judge/judge.h"
#include "shown/near.h"
#include "service/figure.h"
#include "view/folder.h"
#include "ask/ask.h"
#include "review/cut.h"
#include "view/view.h"

Tree *service_fail(Mem *m, const char *how, ...) __attribute__((format(printf, 2, 3)));      // service/service.h
const char *service_inside(Mem *m, const char *root, Text rel, Tree **wrong);
const char *service_read(Mem *m, const char *path, bool text, Bytes *out), *service_near(Mem *m, const char *path, const char *rel, const char *why);
const char *service_write(Mem *m, const char *path, const void *p, size_t n);
RBoneRecipes fig_bones(Mem *m, const Figure *f, Pose g);                                    // fig/say.h
bool is_alpha(uint32_t c);                                                                  // star/text.c
bool is_numeric(uint32_t c);

#define WRONG(k, ...) ((k)->wrong = service_fail((k)->m, __VA_ARGS__), NULL)
/// How near, in metres, a place said from another bone than its own has to come out.
#define SAME .0015f
/// Metres between two places of a line at most, and how far a jump is another limb.
#define PACE .035f
#define JUMP .07f

/// A place of a line on the picture, and whether it is a corner; `own`: it is one that was said.
typedef struct { V2 at; bool corner, own; } Dot;
LIST(Dot, Dots);
typedef struct { const char *name; Dots at; } Drawn;
LIST(Drawn, Drawns);
/// A joint, or a place off it, and where it is in the picture: across in shares of its height, and down.
typedef struct { const char *name; V3 at; double seen[2]; } Peg;
LIST(Peg, Pegs);
/// Where the camera is, which way it looks (degrees round and up) and the natural log of its lens.
typedef struct { double c[6]; } Seer;
typedef struct { bool is; double v; } Maybe;

static void ways(const Seer *a, D3 out[3]) {
    const double t = dto_radians(a->c[3]), p = dto_radians(a->c[4]), st = sin(t), ct = cos(t), sp = sin(p), cp = cos(p);
    out[0] = d3(ct, st, 0.);
    out[1] = d3(-st * sp, ct * sp, cp);
    out[2] = d3(st * cp, -ct * cp, sp);
}
/// Where a point is seen: as a pin's `seen`. `wide_`: the picture's width over its height.
static void seen_at(const Seer *a, double wide_, V3 p, double out[2]) {
    D3 w[3], q;
    ways(a, w);
    for (int k = 0; k < 3; k++) q.c[k] = (double)p.c[k] - a->c[k];
    const double half = 18. / exp(a->c[5]) / most(wide_, 1.), z = most(-ddot(q, w[2]), 1e-3);
    out[0] = wide_ / 2. + ddot(q, w[0]) / z / half / 2.;
    out[1] = .5 - ddot(q, w[1]) / z / half / 2.;
}
/// What is wrong with a camera: each pin's way off, and a lens far from what people use.
static void amiss(const Seer *a, double wide_, const Pegs *pins, Maybe lens, Reals *o) {
    size_t n = 0;
    for (size_t i = 0; i < pins->n; i++) { double s[2]; seen_at(a, wide_, pins->p[i].at, s); for (int k = 0; k < 2; k++) AT(*o, n++) = s[k] - pins->p[i].seen[k]; }
    AT(*o, n++) = lens.is ? (a->c[5] - log(lens.v)) * 10. : (a->c[5] - log(85.)) * .012;
    // Few pictures are drawn from far under or over.
    AT(*o, n) = a->c[4] / 90. * .02;
}
static double sum(const Reals *v) { double s = 0.; for (size_t i = 0; i < v->n; i++) s += v->p[i] * v->p[i]; return s; }
/// Six unknowns out of six lines.
static bool solved(double m[6][7], double out[6]) {
    for (size_t i = 0; i < 6; i++) {
        size_t p = i;
        for (size_t j = i; j < 6; j++) if (rank64(fabs(m[j][i])) >= rank64(fabs(m[p][i]))) p = j;
        for (size_t c = 0; c < 7; c++) { const double x = m[i][c]; m[i][c] = m[p][c]; m[p][c] = x; }
        if (fabs(m[i][i]) < 1e-18) return false;
        for (size_t j = 0; j < 6; j++) {
            if (j == i) continue;
            const double k = m[j][i] / m[i][i];
            for (size_t c = i; c < 7; c++) m[j][c] -= m[i][c] * k;
        }
    }
    for (size_t i = 0; i < 6; i++) out[i] = m[i][6] / m[i][i];
    return true;
}
/// The camera that sees the pins where they are said to be, by Levenberg and Marquardt from all round the front.
static Seer aimed(Mem *m, const Pegs *pins, double wide_, Maybe lens, Maybe turn) {
    V3 all = v3(0.f, 0.f, 0.f);
    double z[2] = {DBL_MAX, -DBL_MAX}, y[2] = {DBL_MAX, -DBL_MAX}, centre[2] = {0., 0.}, least_ = 0.;
    for (size_t i = 0; i < pins->n; i++) {
        const Peg *p = &pins->p[i];
        all = add(all, p->at);
        z[0] = least(z[0], (double)p->at.c[2]); z[1] = most(z[1], (double)p->at.c[2]);
        y[0] = least(y[0], p->seen[1]); y[1] = most(y[1], p->seen[1]);
        for (int k = 0; k < 2; k++) centre[k] += p->seen[k];
    }
    const V3 mid = mul(all, 1.f / (float)pins->n);
    for (int k = 0; k < 2; k++) centre[k] /= (double)pins->n;
    const double tall = within((z[1] - z[0]) / most(y[1] - y[0], 1e-3), .02, 500.);
    Seer first = {{0}};
    Reals r = {0}, e_ = {0}, slope[6] = {{0}};
    SIZED(m, r, pins->n * 2 + 2);
    SIZED(m, e_, r.n);
    for (int k = 0; k < 6; k++) SIZED(m, slope[k], r.n);
    for (int t = -4; t <= 4; t++) {
        if (turn.is && t > -4) break;
        const double f = log(lens.is ? lens.v : 85.), half = 18. / exp(f) / most(wide_, 1.), far = tall / (2. * half);
        Seer a = {{0., 0., 0., turn.is ? turn.v : (double)t * 20., 0., f}};
        D3 w[3];
        ways(&a, w);
        // Put so that the middle of the pins is seen where it is.
        const double dx = (centre[0] - wide_ / 2.) * 2. * half * far, dy = (.5 - centre[1]) * 2. * half * far;
        for (int k = 0; k < 3; k++) a.c[k] = (double)mid.c[k] + w[2].c[k] * far - w[0].c[k] * dx - w[1].c[k] * dy;
        amiss(&a, wide_, pins, lens, &r);
        double damp = 1e-3, best = sum(&r);
        for (int turns = 0; turns < 120; turns++) {
            const double step[6] = {far * 1e-4, far * 1e-4, far * 1e-4, 1e-2, 1e-2, 1e-4};
            double g[6][7], d[6];
            amiss(&a, wide_, pins, lens, &r);
            for (int k = 0; k < 6; k++) {
                Seer b = a;
                b.c[k] += step[k];
                amiss(&b, wide_, pins, lens, &slope[k]);
                for (size_t i = 0; i < r.n; i++) slope[k].p[i] = (slope[k].p[i] - r.p[i]) / step[k];
            }
            for (int i = 0; i < 6; i++) {
                for (int j = 0; j < 6; j++) { double s = 0.; for (size_t x = 0; x < r.n; x++) s += slope[i].p[x] * slope[j].p[x]; g[i][j] = s; }
                double s = 0.;
                for (size_t x = 0; x < r.n; x++) s += slope[i].p[x] * r.p[x];
                g[i][6] = -s;
                g[i][i] = g[i][i] * (1. + damp) + 1e-12;
            }
            if (!solved(g, d)) { damp *= 10.; continue; }
            Seer b;
            for (int k = 0; k < 6; k++) b.c[k] = a.c[k] + d[k];
            double e = DBL_MAX;
            if (b.c[5] >= log(8.) && b.c[5] < log(2000.) && fabs(b.c[4]) < 89.) { amiss(&b, wide_, pins, lens, &e_); e = sum(&e_); }
            if (e < best) {
                const bool done = best - e < 1e-12;
                a = b;
                best = e;
                damp = most(damp / 4., 1e-9);
                if (done) break;
            } else {
                damp *= 6.;
                if (damp > 1e9) break;
            }
        }
        if (t == -4 || rank64(best) < rank64(least_)) { first = a; least_ = best; }
    }
    return first;
}

/// The faces that are looked at, standing in the pose, and each one's number in the figure.
typedef struct { Tri3s now, was; Bvh tree, rest; Ids face; } Struck;
static bool listed(const Words *on, const char *n) { for (size_t i = 0; i < on->n; i++) if (!strcmp(on->p[i], n)) return true; return false; }
static bool faces(Mem *m, const Figure *f, Pose pose, const Words *on, unsigned threads, Struck *out, const char **why) {
    static const char *const LAYER[] = {"part", "mat", "named"};
    const Words *names[] = {&f->parts, &f->mats, &f->named};
    *out = (Struck){0};
    for (size_t t = 0; t < faces_of(&f->mesh); t++) {
        bool is = !on->n;
        for (int k = 0; k < 3 && !is; k++) {
            const Layer *l = mesh_layer(&f->mesh, LAYER[k]);
            is = l && l->data.kind == OF_U32 && l->data.u32.p[t] < names[k]->n && listed(on, names[k]->p[l->data.u32.p[t]]);
        }
        if (is) PUSH(m, out->face, (uint32_t)t);
    }
    if (!out->face.n) {
        const char *all = "", *asked = "";
        for (int k = 0; k < 3; k += 2) for (size_t i = 0; i < names[k]->n; i++) if (*names[k]->p[i]) all = jot_fmt(m, "%s%s%s", all, *all ? ", " : "", names[k]->p[i]);
        for (size_t i = 0; i < on->n; i++) asked = jot_fmt(m, "%s%s%s", asked, i ? " or " : "", on->p[i]);
        *why = jot_fmt(m, "nothing of %s is named %s; there are %s", f->name, asked, all);
        return false;
    }
    const V3s at = rig_posed(m, f, pose, (Floats){0}, threads);
    for (size_t i = 0; i < out->face.n; i++) {
        const uint32_t *v = SPAN(f->mesh.corners, AT(f->mesh.from, out->face.p[i]), 3);
        PUSH(m, out->now, ((Tri3){{AT(at, v[0]), AT(at, v[1]), AT(at, v[2])}}));
        PUSH(m, out->was, ((Tri3){{AT(f->mesh.at, v[0]), AT(f->mesh.at, v[1]), AT(f->mesh.at, v[2])}}));
    }
    out->tree = bvh_new(m, out->now, threads);
    out->rest = bvh_new(m, out->was, threads);
    return true;
}
/// The ray through a place of the picture: from the middle of the lens as far as its middle is found by halves.
static void through(const Eye *e, float x, float y, V3 *o, V3 *d) {
    float s[2];
    eye_slope(e, x, y, s);
    const V3 across = add(mul(e->right, s[0]), mul(e->up, s[1]));
    if (e->flat) { *o = add(e->at, across); *d = mul(e->back, -1.f); return; }
    const V3 to = sub(across, e->back);
    if (e->lens <= 0.f) { *o = e->at; *d = unit(to); return; }
    const V2 on = sample_disc((V2){{.5f, .5f}});
    *o = add(e->at, add(mul(e->right, on.c[0] * e->lens), mul(e->up, on.c[1] * e->lens)));
    *d = unit(sub(add(e->at, mul(to, e->focus)), *o));
}
/// What a ray met: where that is on the body as it was made, where it is now, which bone has most of it, and the way out there as made.
typedef struct { V3 rest, now; size_t bone; V3 out; } Met_;
static bool met(const Figure *f, const Struck *s, V3 o, V3 d, Met_ *out) {
    Hit h;
    if (!bvh_ray(&s->tree, o, d, 1e4f, &h)) return false;
    const V3 p = add(o, mul(d, h.t)), *t = AT(s->now, h.tri).p, *r = AT(s->was, h.tri).p, n = cross(sub(t[1], t[0]), sub(t[2], t[0]));
    const float l = mostf(dot(n, n), 1e-30f), v = dot(cross(sub(p, t[0]), sub(t[2], t[0])), n) / l, w = dot(cross(sub(t[1], t[0]), sub(p, t[0])), n) / l;
    const uint32_t near = *SPAN(f->mesh.corners, AT(f->mesh.from, AT(s->face, h.tri)) + (v > .5f ? 1 : w > .5f ? 2 : 0), 1);
    Share held = {0};
    for (int k = 0; k < HANGS; k++) if (AT(f->skin, near).c[k].by > held.by) held = AT(f->skin, near).c[k];
    // Not a bone that only shares a turn, nor one that lies across the body it is on.
    size_t j = held.bone;
    for (const Joint *b = &AT(f->joints, j); b->parent != NO_BONE && (strstr(b->name, "twist") || starts_with(b->name, "clavicle") || strstr(b->name, "ulna") || starts_with(b->name, "breast")); b = &AT(f->joints, j)) j = b->parent;
    *out = (Met_){add(mul(r[0], 1.f - v - w), add(mul(r[1], v), mul(r[2], w))), p, j, unit(cross(sub(r[1], r[0]), sub(r[2], r[0])))};
    return true;
}
/// A line through its places on the picture, smooth from corner to corner.
static Dots eased(Mem *m, const Dots *p, float step) {
    Dots out = {0};
    PUSH(m, out, ((Dot){p->p[0].at, p->p[0].corner, true}));
    for (size_t i = 0; i + 1 < p->n; i++) {
        const V2 b = p->p[i].at, c = p->p[i + 1].at;
        // Past a corner, and past an end, a line goes on as it was.
        const V2 a = i == 0 || p->p[i].corner ? (V2){{2.f * b.c[0] - c.c[0], 2.f * b.c[1] - c.c[1]}} : p->p[i - 1].at;
        const V2 d = i + 2 == p->n || p->p[i + 1].corner ? (V2){{2.f * c.c[0] - b.c[0], 2.f * c.c[1] - b.c[1]}} : p->p[i + 2].at;
        const size_t n = place((double)mostf(ceilf(hypotf(c.c[0] - b.c[0], c.c[1] - b.c[1]) / step), 1.f));
        for (size_t k = 1; k <= n; k++) {
            const float t = (float)k / (float)n;
            V2 q;
            for (int x = 0; x < 2; x++) q.c[x] = .5f * (2.f * b.c[x] + (c.c[x] - a.c[x]) * t + (2.f * a.c[x] - 5.f * b.c[x] + 4.f * c.c[x] - d.c[x]) * t * t + (3.f * b.c[x] - a.c[x] - 3.f * c.c[x] + d.c[x]) * t * t * t);
            PUSH(m, out, ((Dot){q, k == n && p->p[i + 1].corner, k == n}));
        }
    }
    return out;
}
static bool dot_of(const Tree *p, Dot *out) {
    double x[2];
    uint64_t one;
    if (p->kind != JSON_LIST || (p->n != 2 && p->n != 3)) return false;
    for (size_t k = 0; k < 2; k++) if (!jot_f64(jot_at(p, k), &x[k]) || !(fabs(x[k]) < 1e5)) return false;
    const Tree *c = jot_at(p, 2);
    *out = (Dot){.at = {{(float)x[0], (float)x[1]}}, .corner = jot_is(c, "!") || jot_yes(c) || (c->kind == JSON_NUMBER && jot_u64(c, &one) && one == 1)};
    return true;
}
#define PLACES "line %.*s is places on the picture, [[x, y], [x, y, \"!\"], ...]: \"!\" where it has a corner"
static bool line_of(FigureCall *k, const Tree *v, Text name, Drawn *out) {
    out->name = jot_word_of(k->own, name);
    out->at = (Dots){0};
    bool good = v->kind == JSON_LIST && v->n;
    for (size_t i = 0; good && i < v->n; i++) { Dot d; good = dot_of(v->p[i].is, &d); if (good) PUSH(k->own, out->at, d); }
    return good || WRONG(k, PLACES, TREE_T(name));
}

typedef struct { uint8_t *px; size_t w, h; } Paper;
static void draw(const Paper *on, size_t left, V2 a, V2 b, const uint8_t c[3]) {
    const size_t n = place((double)mostf(ceilf(hypotf(b.c[0] - a.c[0], b.c[1] - a.c[1])), 1.f)) * 2;
    static const float BESIDE[3][2] = {{0.f, 0.f}, {1.f, 0.f}, {0.f, 1.f}};
    for (size_t k = 0; k <= n; k++) {
        const float t = (float)k / (float)n, x0 = roundf(a.c[0] + (b.c[0] - a.c[0]) * t), y0 = roundf(a.c[1] + (b.c[1] - a.c[1]) * t);
        for (int i = 0; i < 3; i++) {
            const float x = x0 + BESIDE[i][0], y = y0 + BESIDE[i][1];
            if (x >= 0.f && y >= 0.f && x < (float)on->w && y < (float)on->h) memcpy(on->px + ((size_t)y * on->w * 2 + left + (size_t)x) * 4, c, 3);
        }
    }
}
/// What of the body is seen at each pixel: how much it faces the eye, below zero where there is none.
typedef struct { const Eye *eye; const Struck *s; size_t w, h; Floats *to; } Looking;
static void look_some(void *of, size_t from, size_t to) {
    const Looking *l = of;
    for (size_t i = from; i < to; i++) {
        V3 o, d;
        Hit h;
        through(l->eye, ((float)(i % l->w) + .5f) / (float)l->w, ((float)(i / l->w) + .5f) / (float)l->h, &o, &d);
        l->to->p[i] = -1.f;
        if (!bvh_ray(&l->s->tree, o, d, 1e4f, &h)) continue;
        const V3 *t = AT(l->s->now, h.tri).p;
        l->to->p[i] = fabsf(dot(unit(cross(sub(t[1], t[0]), sub(t[2], t[0]))), d));
    }
}
static size_t joint_of(Mem *m, const Figure *f, const char *n) { return rig_joint(f, jot_word_of(m, (Text){n, strcspn(n, "+:@")})); }
/// A place from another bone: what it is said as, how far off it comes out, and how straight its way out is.
typedef struct { bool is; const char *text; float off, way; } Told;
typedef struct { Mem *m; const RBoneRecipes *bones; CallRead *read; const PlaceAsk *ask; const Struck *s; const Figure *f; } Teller;
static Told told(const Teller *t, size_t j, V3 rest, V3 out) {
    Told o = {.off = FLT_MAX};
    OnSkin q;
    const char *why;
    o.is = call_line_says(t->read, t->bones, t->f->joints.p[j].name, (D3){{(double)rest.c[0], (double)rest.c[1], (double)rest.c[2]}}, &o.text);
    if (o.is && mount_point(t->m, t->ask, &t->s->rest, o.text, NULL, &q, &why)) { o.off = len(sub(q.at, rest)); o.way = dot(q.out, out); }
    return o;
}
/// Not far past its end, which on a body of another build would be elsewhere.
static bool near_end(const char *t) {
    const char *at = t + strcspn(t, ":@");
    double x;
    if (!*at) return false;
    at++;
    if (!call_real_in((Text){at, strcspn(at, ":@")}, &x)) return false;
    return (float)x >= -.15f && (float)x <= 1.15f;
}
static Tree *rounded(Mem *m, MaybeV3 p) {
    if (!p.is) return jot_null(m);
    Tree *l = jot_list(m);
    for (int k = 0; k < 3; k++) jot_push(m, l, jot_real(m, round((double)p.at.c[k] * 1e3) / 1e3));
    return l;
}
static const char *plain(Mem *m, const char *s) {
    Bytes o = {0};
    const Text t = jot_t(s);
    for (size_t at = 0, n; at < t.n; at += n) {
        const uint32_t c = jot_letter(t, at, &n);
        if (is_alpha(c) || is_numeric(c) || c == '_' || c == '-') bytes_put(m, &o, t.p + at, n); else PUSH(m, o, (uint8_t)'_');
    }
    return jot_word_of(m, (Text){(const char *)o.p, o.n});
}
static const char *asked_word(const FigureCall *k, const char *key) { Text t; return jot_word(jot_get(k->req, key), &t) ? jot_word_of(k->own, t) : NULL; }
static Maybe asked_real(const FigureCall *k, const char *key) { Maybe o = {0}; o.is = jot_f64(jot_get(k->req, key), &o.v); return o; }
/// Shares of the picture, or its pixels.
static V2 put(V2 p, bool part, const float size[2]) { return part ? p : (V2){{p.c[0] / size[0], p.c[1] / size[1]}}; }

Tree *service_traced(FigureCall *k, const FigWant *want, FigNotes *unmade, const Figure **made) {
    Mem *m = k->m, *own = k->own;
    static const Tree NONE = {.kind = JSON_OBJECT};
    const char *rel = asked_word(k, "path"), *clip = asked_word(k, "clip"), *ref = asked_word(k, "reference"), *why;
    static const char *const ASKED[] = {"joints", "lines"};
    if (!rel) return WRONG(k, "trace needs path: a recipe with a figure");
    size_t cap = 0;
    Figure *f = mem_grow(own, NULL, &cap, 1, sizeof *f);
    FigMaps maps;
    if (!service_figure(k, rel, asked_word(k, "figure"), want, f, &maps, unmade)) return NULL;
    *made = f;
    Star *star = star_open(own, NULL);
    const Maybe time = asked_real(k, "time");
    Pose pose;
    if (clip) { const Clip *c; if (!judge_need(own, f, clip, &c, &why)) return WRONG(k, "%s", why); clip_at(own, c, time.is ? (float)time.v : 0.f, &pose); } else pose = rig_rest(own, f);
    PlateOf picture = {0};
    if (ref) {
        Bytes b;
        const char *p = service_inside(own, k->root, jot_t(ref), &k->wrong);
        if (!p) return NULL;
        if ((why = service_read(own, p, false, &b)) || !snap_read(own, b.p, b.n, 1000, k->threads, &picture, &why)) return WRONG(k, "%s: %s", ref, service_near(own, p, ref, why));
    }
    float size[2];
    const Tree *s = jot_get(k->req, "size"), *lens = jot_get(k->req, "lens");
    double x[2];
    if (ref) { size[0] = roundf((float)picture.w * picture.by); size[1] = roundf((float)picture.h * picture.by); }
    else if (s->kind == JSON_LIST && s->n == 2 && jot_f64(jot_at(s, 0), &x[0]) && jot_f64(jot_at(s, 1), &x[1]) && x[0] >= 16. && x[0] <= 65536. && x[1] >= 16. && x[1] <= 65536.) { size[0] = (float)x[0]; size[1] = (float)x[1]; }
    else return WRONG(k, "trace needs reference, the picture, or size=[w, h] of the one the places are on, in pixels");
    if (!jot_none(lens) && (!jot_f64(lens, &x[0]) || !(x[0] >= 8. && x[0] <= 2000.))) return WRONG(k, "lens is in millimetres, 8 to 2000; left out, it is found from the joints");
    const float wide_ = size[0] / size[1];
    const Tree *asked[2];
    for (int i = 0; i < 2; i++) {
        asked[i] = jot_get(k->req, ASKED[i]);
        if (jot_none(asked[i])) asked[i] = &NONE;
        if (asked[i]->kind != JSON_OBJECT) return WRONG(k, "%s is {name: ..}", ASKED[i]);
    }
    Drawns lines = {0}, pins_ = {0};
    for (size_t i = 0; i < asked[1]->n; i++) { Drawn l; if (!line_of(k, asked[1]->p[i].is, asked[1]->p[i].key, &l)) return NULL; PUSH(own, lines, l); }
    for (size_t i = 0; i < asked[0]->n; i++) {
        Dot d;
        const Text name = asked[0]->p[i].key;
        if (!dot_of(asked[0]->p[i].is, &d)) return WRONG(k, PLACES, TREE_T(name));
        Drawn l = {.name = jot_word_of(own, name)};
        PUSH(own, l.at, d);
        PUSH(own, pins_, l);
    }
    // Shares of the picture, or its pixels: the same for all that is said at once. One a little off the picture does not make pixels of them.
    bool part = lines.n || pins_.n;
    for (int t = 0; t < 2; t++) for (size_t i = 0; i < (t ? pins_ : lines).n; i++) {
        const Dots *l = &(t ? pins_ : lines).p[i].at;
        for (size_t j = 0; j < l->n; j++) for (int c = 0; c < 2; c++) part &= l->p[j].at.c[c] >= -1.f && l->p[j].at.c[c] <= 2.f;
    }

    // ---- the camera
    const Pose now = rig_where(own, f, pose), rest = rig_stands(own, f);
    const RBoneRecipes bones = fig_bones(own, f, rest);
    CallRead read = {own, call_near(star), NULL};
    LIST(V2, Offs);
    Offs off = {0};
    View view = eye_view();
    const Tree *camera = jot_get(k->req, "camera");
    if (!jot_none(camera)) {
        const Text t = jot_text(own, camera, false);
        Json j;
        JsonWrong w;
        EyeAsk e;
        if (!json_read(own, t.p, t.n, &j, &w)) give_up("what was just written is no JSON");
        if (!ask_view(star, &j, jot_t("camera"), &e)) return WRONG(k, "%.*s", TREE_T(star_wrong(star)->why));
        view = e.view;
    } else {
        Pegs pins = {0};
        for (size_t i = 0; i < pins_.n; i++) {
            const char *n = pins_.p[i].name;
            const size_t j = joint_of(own, f, n);
            RReal6 l;
            if (j == NO_BONE) return WRONG(k, "no bone named %s in %s", n, f->name);
            if (!call_line_look(&read, &bones, jot_t(n), &l)) return WRONG(k, "%s", read.why);
            const V2 p = put(pins_.p[i].at.p[0].at, part, size);
            const Trs here = trs_at(v3((float)l.c[0], (float)l.c[1], (float)l.c[2])), was = trs_from(&here, &AT(rest, j));
            PUSH(own, pins, ((Peg){n, trs_point(&AT(now, j), was.t), {(double)(p.c[0] * wide_), (double)p.c[1]}}));
        }
        if (pins.n < 4) return WRONG(k, "say where the camera is, or four joints or more in the picture: joints={\"head\": [x, y], \"upperarm_l\": .., \"hand_r\": .., \"thigh_l\": ..}; \"head+0,0,.2\" is a place off one");
        double lo[2] = {DBL_MAX, DBL_MAX}, hi[2] = {-DBL_MAX, -DBL_MAX};
        for (size_t i = 0; i < pins.n; i++) for (int c = 0; c < 2; c++) { lo[c] = least(lo[c], pins.p[i].seen[c]); hi[c] = most(hi[c], pins.p[i].seen[c]); }
        if (most(hi[0] - lo[0], hi[1] - lo[1]) < .03) return WRONG(k, "the joints are all in one spot of the picture: their places are its pixels, or shares of it from 0 to 1, all in the same of the two");
        const Seer a = aimed(own, &pins, (double)wide_, asked_real(k, "lens"), asked_real(k, "turn"));
        for (size_t i = 0; i < pins.n; i++) { double q[2]; seen_at(&a, (double)wide_, pins.p[i].at, q); PUSH(own, off, ((V2){{(float)round((q[0] - pins.p[i].seen[0]) * (double)size[1]), (float)round((q[1] - pins.p[i].seen[1]) * (double)size[1])}})); }
        D3 w[3];
        ways(&a, w);
        double far = 0.;
        for (int c = 0; c < 3; c++) far += ((double)AT(now, 0).t.c[c] - a.c[c]) * w[2].c[c];
        far = -far;
        view.from.is = view.to.is = true;
        for (int c = 0; c < 3; c++) { view.from.at.c[c] = (float)(round(a.c[c] * 1e3) / 1e3); view.to.at.c[c] = (float)(round((a.c[c] - w[2].c[c] * far) * 1e3) / 1e3); }
        view.lens = (float)round(exp(a.c[5]) * 10.) / 10.f;
    }
    const uint32_t whole[2] = {(uint32_t)size[0], (uint32_t)size[1]};
    const Eye eye = eye_fit(&view, whole, NULL, 0, view.to.is ? view.to.at : v3(0.f, 0.f, 0.f), 1.f);

    // ---- the lines
    Words on = {0};
    const Tree *lies = jot_get(k->req, "on");
    Text t;
    if (jot_word(lies, &t)) PUSH(own, on, jot_word_of(own, t));
    if (lies->kind == JSON_LIST) for (size_t i = 0; i < lies->n; i++) if (jot_word(lies->p[i].is, &t)) PUSH(own, on, jot_word_of(own, t));
    Struck there;
    if (!faces(own, f, pose, &on, k->threads, &there, &why)) return WRONG(k, "%s", why);
    // The same in metres from a joint as the body is made, for a solid of its own.
    const char *from = asked_word(k, "from");
    V3 base = v3(0.f, 0.f, 0.f);
    if (from) {
        const size_t j = rig_joint(f, from);
        if (j == NO_BONE) {
            Words names = {0};
            for (size_t i = 0; i < f->joints.n; i++) PUSH(own, names, f->joints.p[i].name);
            const char *near = star_nearest(star, jot_t(from), names.p, names.n);
            return WRONG(k, "`from` is a bone the solid is put at: there is no %s%s", jot_quoted(own, jot_t(from)), near ? jot_fmt(own, "; did you mean %s?", near) : "");
        }
        base = AT(rest, j).t;
    }
    const PlaceAsk ask = call_line_ask(&read, &bones);
    const Teller teller = {own, &bones, &read, &ask, &there, f};
    Tree *out = jot_object(m), *solid = jot_object(m), *notes = jot_list(m);
    Drawns drawn = {0};
    for (size_t i = 0; i < lines.n; i++) {
        const char *name = lines.p[i].name;
        for (size_t j = 0; j < lines.p[i].at.n; j++) lines.p[i].at.p[j].at = put(lines.p[i].at.p[j].at, part, size);
        const Dots all = eased(own, &lines.p[i].at, .006f);
        Tree *places = jot_list(m), *points = jot_list(m);
        size_t lost = 0, leaps = 0, kept = NO_BONE;
        float far = 0.f, gone = 0.f;
        bool had = false, before = false;
        V3 last = {{0}}, was = {{0}};
        for (size_t j = 0; j < all.n; j++) {
            const Dot *p = &all.p[j];
            V3 o, d;
            Met_ h;
            through(&eye, p->at.c[0], p->at.c[1], &o, &d);
            if (!met(f, &there, o, d, &h)) { lost += p->own; before = false; continue; }
            if (before) { const float by = len(sub(h.now, was)); gone += by; leaps += by > JUMP; }
            before = true;
            was = h.now;
            if (!p->own && gone < PACE) continue;
            // Two said close together are both kept, and none between them that is hardly farther.
            if (!p->own && had && len(sub(last, h.rest)) < PACE * .6f) continue;
            gone = 0.f;
            had = true;
            last = h.rest;
            // Said from the bone the place before it was said from, while that finds it: a line that keeps changing bones is drawn by guess
            // between them. Nor at a slant, which finds the skin and what is worn over it in two places.
            const Told its = told(&teller, h.bone, h.rest, h.out);
            Told same = {0};
            if (kept != NO_BONE && kept != h.bone) same = told(&teller, kept, h.rest, h.out);
            if (same.is) same.is = same.off < SAME && near_end(same.text) && same.way > leastf(its.is ? its.way : 0.f, .92f) - .02f;
            if (!same.is) { kept = h.bone; same = its; }
            if (!same.is) { lost++; continue; }
            if (same.off < FLT_MAX) far = mostf(far, same.off);
            jot_push(m, places, jot_say(m, "%s%s", same.text, p->corner ? "!" : ""));
            if (from) {
                const V3 q = sub(h.rest, base);
                Tree *one = jot_list(m);
                for (int c = 0; c < 3; c++) jot_push(m, one, jot_real(m, (double)(roundf(q.c[c] * 1e4f) / 1e4f)));
                if (p->corner) jot_push(m, one, jot_words(m, jot_t("!")));
                jot_push(m, points, one);
            }
        }
        if (lost) jot_push(m, notes, jot_say(m, "%s: %zu of its places are beside the body", name, lost));
        if (leaps) jot_push(m, notes, jot_say(m, "%s goes from one part of the body to another behind it %zu times: draw it in pieces", name, leaps));
        if (far > .012f) jot_push(m, notes, jot_say(m, "%s: something of the body is before it where it is laid, up to %.0f mm: on=[..] says what it lies on", name, (double)(far * 1e3f)));
        PUSH(own, drawn, ((Drawn){name, all}));
        jot_set(m, out, name, places);
        if (from) jot_set(m, solid, name, points);
    }

    // ---- a picture to see it by: the reference with the body's edge and the lines, and the body with them
    size_t w = picture.w, h = picture.h;
    if (!ref) { const float by = 1000.f / mostf(size[0], size[1]); w = place((double)(size[0] * by)); h = place((double)(size[1] * by)); if (!w) w = 1; if (!h) h = 1; }
    Floats seen = {0};
    SIZED(own, seen, w * h);
    share(w * h, 1024, k->threads, look_some, &(Looking){&eye, &there, w, h, &seen});
    Bytes px = {0};
    SIZED(m, px, w * 2 * h * 4);
    FILL(px, 255);
    for (size_t i = 0; i < w * h; i++) {
        const size_t x_ = i % w, y = i / w, at = (y * w * 2 + x_) * 4;
        const bool is = seen.p[i] >= 0.f, edge = is != (AT(seen, x_ + 1 < w ? i + 1 : i) >= 0.f) || is != (AT(seen, y + 1 < h ? i + w : i) >= 0.f);
        const uint8_t EDGE[3] = {40, 230, 255}, GREY[3] = {60, 62, 66}, CLAY[3] = {46, 48, 52}, lit = is ? (uint8_t)withinf(40.f + 190.f * seen.p[i], 0.f, 255.f) : 0, clay[3] = {lit, lit, lit};
        memcpy(&px.p[at], edge ? EDGE : ref ? AT(picture.px, i).c : GREY, 3);
        memcpy(&px.p[at + w * 4], is ? clay : CLAY, 3);
    }
    const Paper paper = {px.p, w, h};
    static const uint8_t INK[5][3] = {{255, 60, 160}, {255, 200, 40}, {90, 255, 90}, {255, 120, 40}, {170, 120, 255}}, RED[3] = {255, 0, 0};
#define ON(q) ((V2){{(q).c[0] * (float)w, (q).c[1] * (float)h}})
    for (size_t i = 0; i < drawn.n; i++) for (size_t j = 0; j + 1 < drawn.p[i].at.n; j++) for (int side = 0; side < 2; side++) draw(&paper, side ? w : 0, ON(drawn.p[i].at.p[j].at), ON(drawn.p[i].at.p[j + 1].at), INK[i % 5]);
    for (size_t i = 0; i < pins_.n; i++) {
        const V2 p = put(pins_.p[i].at.p[0].at, part, size), a = ON(p);
        V2 to = p;
        if (i < off.n && joint_of(own, f, pins_.p[i].name) != NO_BONE) to = (V2){{p.c[0] + off.p[i].c[0] / size[0], p.c[1] + off.p[i].c[1] / size[1]}};
        draw(&paper, 0, a, ON(to), RED);
        draw(&paper, 0, (V2){{a.c[0] - 4.f, a.c[1]}}, (V2){{a.c[0] + 4.f, a.c[1]}}, RED);
        draw(&paper, 0, (V2){{a.c[0], a.c[1] - 4.f}}, (V2){{a.c[0], a.c[1] + 4.f}}, RED);
    }
#undef ON
    const ViewSheet sheet = {.wide = (uint32_t)w * 2, .high = (uint32_t)h, .rgba = px};
    const char *file = jot_fmt(m, ".relay-art/views/%s.trace%s.png", plain(m, f->name), figure_mark(k, NULL)), *to = service_inside(m, k->root, jot_t(file), &k->wrong);
    if (!to) return NULL;
    const Bytes png = view_png(own, &sheet, k->threads);
    if ((why = service_write(m, to, png.p, png.n))) return WRONG(k, "%s: %s", file, why);
    folder_few(m, k->root, ".relay-art/views", jot_fmt(m, "%s.trace", plain(m, f->name)));
    Tree *v = jot_object(m), *cam = jot_object(m), *sized = jot_list(m);
    jot_set(m, cam, "from", rounded(m, view.from));
    jot_set(m, cam, "to", rounded(m, view.to));
    jot_set(m, cam, "lens", jot_real32(m, view.lens));
    for (int c = 0; c < 2; c++) jot_push(m, sized, jot_whole(m, whole[c]));
    jot_set(m, v, "figure", jot_words(m, jot_t(f->name)));
    jot_set(m, v, "camera", cam);
    jot_set(m, v, "size", sized);
    jot_set(m, v, "lines", out);
    jot_set(m, v, "path", jot_words(m, jot_t(file)));
    jot_set(m, v, "tokens", jot_whole(m, view_tokens(sheet.wide, sheet.high)));
    if (from) jot_set(m, v, "points", solid);
    if (off.n) {
        Tree *l = jot_object(m);
        for (size_t i = 0; i < off.n; i++) { Tree *one = jot_list(m); for (int c = 0; c < 2; c++) jot_push(m, one, jot_real(m, (double)off.p[i].c[c])); jot_set(m, l, pins_.p[i].name, one); }
        jot_set(m, v, "off_px", l);
    }
    if (notes->n) jot_set(m, v, "notes", notes);
    return v;
}
