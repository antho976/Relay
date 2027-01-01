// Where a picture is taken from: by a word, a place in metres, the name of a part or a material, a point clicked in the last sheet, or places seen on a photograph.
#include "onlook/in.h"
#include "photo/solve.h"
#include <strings.h>

#define COUNT(a) (sizeof(a) / sizeof *(a))
static const float WHOLE[4] = {0.f, 0.f, 1.f, 1.f};
static float square(const OnlookModel *a) { return len(sub(a->hi, a->lo)) / 2.f; }
SeeCam onlook_cam(const OnlookEye *e) {
    View v = eye_view();
    v.from = (MaybeV3){true, e->from};
    v.to = (MaybeV3){true, e->to};
    v.roll = e->roll;
    v.lens = e->lens;
    const SeeCam all = {eye_fit(&v, e->size, NULL, 0, e->to, 1.f), {0.f, 0.f}};
    return memcmp(e->part, WHOLE, sizeof WHOLE) ? see_crop(&all, e->part) : all;
}
/// The same camera as eye_fit found, by the two places a kept one is known by.
static OnlookEye eye_of(const Eye *e, V3 about, float lens, const uint32_t size[2]) {
    const float far = mostf(dot(sub(e->at, about), e->back), 1e-4f);
    OnlookEye o = {.from = e->at, .to = sub(e->at, mul(e->back, far)), .lens = lens, .size = {size[0], size[1]}};
    copy(o.part, WHOLE, sizeof o.part);
    return o;
}

// ---- from which side
static const struct { const char *word; float turn, tilt; } SIDES[] = {{"front", 0.f, 6.f}, {"3/4", 38.f, 16.f}, {"left", 90.f, 6.f}, {"back", 180.f, 6.f}, {"right", -90.f, 6.f}, {"top", 0.f, 80.f}, {"above", 0.f, 80.f}, {"below", 20.f, -55.f},
    {"3/4 left", 38.f, 16.f}, {"3/4 right", -38.f, 16.f}, {"3/4 back", 142.f, 16.f}, {"3/4 back left", 142.f, 16.f}, {"3/4 back right", -142.f, 16.f}, {"bottom", 20.f, -55.f}};
bool onlook_way(Onlook *o, const Json *j, float way[2], const char **name) {
    Mem *m = o->m;
    double x, y;
    if (j->kind == JSON_TEXT) {
        for (size_t i = 0; i < COUNT(SIDES); i++) if (json_is(j, SIDES[i].word)) { way[0] = SIDES[i].turn; way[1] = SIDES[i].tilt; *name = SIDES[i].word; return true; }
        // `from=-30,10` as a command line has it.
        const char *t = SAY("%.*s", (int)j->n, j->text);
        char *end, *more;
        x = strtod(t, &end);
        if (end != t && *end == ',') { y = strtod(end + 1, &more); if (more != end + 1 && !*more && fabs(x) <= 360. && fabs(y) <= 90.) { way[0] = (float)x; way[1] = (float)y; *name = SAY("%g, %g", x, y); return true; } }
    } else if (j->kind == JSON_LIST && j->n == 2 && json_f64(json_at(j, 0), &x) && json_f64(json_at(j, 1), &y) && fabs(x) <= 360. && fabs(y) <= 90.) {
        way[0] = (float)x;
        way[1] = (float)y;
        *name = SAY("%g, %g", x, y);
        return true;
    }
    o->why = "from is front, 3/4, left, back, right, top, below, \"3/4 back\", or [turn, tilt] in degrees (0 front, 90 its left), or a list of those";
    return false;
}
OnlookStand onlook_whole(Onlook *o, const OnlookModel *a, const float way[2], const char *name, uint32_t side) {
    enum { LENS = 70 };
    Mem *m = o->m;
    const Mesh *s = a->body.mesh;
    View v = eye_view();
    const uint32_t square_[2] = {side, side};
    v.turn = way[0];
    v.tilt = way[1];
    v.lens = LENS;
    v.fill = .94f;
    // As high as wide first, then only as large as what it shows.
    V3s all = s->at;
    if (a->hairs) { const V3s ends = hairs_ends(m, a->hairs); all = (V3s){0}; for (size_t i = 0; i < s->at.n; i++) PUSH(m, all, s->at.p[i]); for (size_t i = 0; i < ends.n; i++) PUSH(m, all, ends.p[i]); }
    Eye e = eye_fit(&v, square_, all.p, all.n, mul(add(a->lo, a->hi), .5f), square(a));
    float lo[2] = {1.f, 1.f}, hi[2] = {0.f, 0.f};
    const size_t more = all.n - s->at.n;
    for (size_t i = 0; i < s->corners.n + more; i++) { float q[2]; eye_saw(&e, i < more ? AT(all, s->at.n + i) : AT(s->at, s->corners.p[i - more]), q); for (int k = 0; k < 2; k++) { lo[k] = leastf(lo[k], q[k]); hi[k] = mostf(hi[k], q[k]); } }
    OnlookEye is = eye_of(&e, mul(add(a->lo, a->hi), .5f), LENS, square_);
    for (int k = 0; k < 2; k++) {
        // Within the picture by moving and not by cutting off: so what fills it from one side is as high as from another, and the two can be laid side by side.
        const float half = withinf((hi[k] - lo[k]) / 2.f + .03f, .15f, .5f), mid = withinf((lo[k] + hi[k]) / 2.f, half, 1.f - half);
        is.part[k] = withinf(mid - half, 0.f, 1.f);
        is.part[k + 2] = withinf(mid + half, 0.f, 1.f);
    }
    return (OnlookStand){.name = name, .key = SAY("from %s", name), .eye = is, .at = mul(add(a->lo, a->hi), .5f)};
}

// ---- close to what
static bool numbers(const Json *j, float v[6], size_t *n) {
    if (j->kind != JSON_LIST || j->n < 2 || j->n > 6 || j->n == 5) return false;
    for (size_t i = 0; i < j->n; i++) { double x; if (!json_f64(json_at(j, i), &x) || !(fabs(x) < 1e6)) return false; v[i] = (float)x; }
    *n = j->n;
    return true;
}
/// `near=-.13,.2,.05` as a command line has it: a text, for no JSON begins with a point.
static bool loose(const char *t, float v[6], size_t *n) {
    size_t k = 0;
    for (const char *p = t; k < 6; p++) {
        char *end;
        const double x = strtod(p, &end);
        if (end == p || !(fabs(x) < 1e6)) return false;
        v[k++] = (float)x;
        p = end;
        while (*p == ' ') p++;
        if (!*p) { *n = k; return k >= 2 && k != 5; }
        if (*p != ',') return false;
    }
    return false;
}
bool onlook_nears(Onlook *o, const Json *j, OnlookNears *out) {
    enum { MOST = 8 };
    Mem *m = o->m;
    OnlookNear one = {0};
    if (j->kind == JSON_NULL) return true;
    const bool many = j->kind == JSON_LIST && !numbers(j, one.v, &one.n);
    for (size_t i = 0; i < (many ? j->n : 1) && i <= MOST; i++) {
        const Json *q = many ? json_at(j, i) : j;
        one = (OnlookNear){0};
        if (q->kind == JSON_TEXT && q->n && q->n < 200) { one.name = SAY("%.*s", (int)q->n, q->text); if (loose(one.name, one.v, &one.n)) one.name = NULL; else one.n = 0; }
        else if (!numbers(q, one.v, &one.n)) { o->why = "near is the name of a part or a material, a pixel of the last sheet [px, py], a place in metres [x, y, z], with how wide [x, y, z, metres], with from where [x, y, z, turn, tilt, metres], or a list of those"; return false; }
        PUSH(m, *out, one);
    }
    if (out->n > MOST) { o->why = "near takes eight places at most"; return false; }
    if (many && !out->n) { o->why = "near is empty"; return false; }
    return true;
}
const char *onlook_part(const OnlookModel *a, uint32_t t) { const uint32_t p = AT(a->body.part, t); return p < a->body.parts.n ? a->body.parts.p[p].name : ""; }
static const char *mat_of(const OnlookModel *a, uint32_t t) {
    const Layer *l = mesh_layer(a->body.mesh, "mat");
    const uint32_t i = l && l->data.kind == OF_U32 ? AT(l->data.u32, t) : 0;
    return i < a->body.mats.n ? a->body.mats.p[i] : "";
}
/// Its triangles by a name: said as it is, else in whatever letters, else as a piece of it.
static bool found(Onlook *o, const OnlookModel *a, const char *name, Ids *out, const char **as) {
    Mem *m = o->m;
    const size_t n = a->body.mesh->corners.n / 3;
    for (int turn = 0; turn < 3; turn++) for (int of = 0; of < 2; of++) {
        const BodyNames *mats = &a->body.mats;
        const size_t many = of ? mats->n : a->body.parts.n;
        Flags yes = {0};
        bool any = false;
        for (size_t i = 0; i < many; i++) {
            const char *is = of ? mats->p[i] : a->body.parts.p[i].name;
            const bool fits = turn == 0 ? !strcmp(is, name) : turn == 1 ? !strcasecmp(is, name) : strcasestr(is, name) != NULL;
            PUSH(m, yes, fits);
            if (fits && !any) *as = is;
            any |= fits;
        }
        if (!any) continue;
        const Layer *l = mesh_layer(a->body.mesh, "mat");
        for (size_t t = 0; t < n; t++) { const uint32_t i = of ? (l && l->data.kind == OF_U32 ? AT(l->data.u32, t) : 0) : AT(a->body.part, t); if (i < many && yes.p[i]) PUSH(m, *out, (uint32_t)t); }
        if (out->n) return true;
    }
    const char *l = "";
    size_t said = 0, all = 0;
    for (int of = 0; of < 2; of++) for (size_t i = 0; i < (of ? a->body.mats.n : a->body.parts.n); i++) {
        const char *is = of ? a->body.mats.p[i] : a->body.parts.p[i].name;
        if (!*is || (of && a->body.parts.n && i < a->body.parts.n && !strcmp(a->body.parts.p[i].name, is))) continue;
        if (!of && !a->body.parts.p[i].tris.n) continue;
        all++;
        if (said < 24) { l = SAY("%s%s%s", l, said ? ", " : "", is); said++; }
    }
    o->why = SAY("no part or material %s; there are %s%s; or say a place in metres [x, y, z]", name, l, all > said ? SAY(" and %zu more", all - said) : "");
    return false;
}
static V3 toward(float turn, float tilt) { return sight_toward(turn, tilt); }
static OnlookEye close_by(V3 at, float turn, float tilt, float across, uint32_t side) {
    enum { LENS = 85 };
    const float far = across * (float)LENS / 36.f;
    OnlookEye e = {.from = add(at, mul(toward(turn, tilt), far)), .to = at, .lens = LENS, .size = {side, side}};
    copy(e.part, WHOLE, sizeof e.part);
    return e;
}
static void angles(V3 n, float *turn, float *tilt) { *turn = 57.29578f * atan2f(n.c[0], -n.c[1]); *tilt = withinf(57.29578f * asinf(withinf(n.c[2], -1.f, 1.f)), -80.f, 80.f); }
/// How much of a disc at `at`, as wide as a third of the picture, is seen from there.
static size_t open_(const OnlookModel *a, V3 at, V3 face, V3 eye, float across) {
    static const float SPOTS[9][2] = {{0.f, 0.f}, {1.f, 0.f}, {-1.f, 0.f}, {0.f, 1.f}, {0.f, -1.f}, {.6f, .6f}, {-.6f, .6f}, {.6f, -.6f}, {-.6f, -.6f}};
    const V3 u = unit(cross(face, fabsf(face.c[2]) < .9f ? v3(0.f, 0.f, 1.f) : v3(1.f, 0.f, 0.f))), v = cross(face, u);
    size_t n = 0;
    for (size_t i = 0; i < 9; i++) {
        const V3 p = add(add(at, mul(face, across * .02f)), add(mul(u, SPOTS[i][0] * across * .16f), mul(v, SPOTS[i][1] * across * .16f)));
        Hit h;
        n += !bvh_between(&a->tree, p, eye, &h);
    }
    return n;
}
/// The side from which most of it is seen, straight on before aslant.
static void best_side(const OnlookModel *a, V3 at, V3 face, float across, float *turn, float *tilt) {
    static const float TRY[11][2] = {{18.f, 10.f}, {-18.f, 10.f}, {30.f, 0.f}, {-30.f, 0.f}, {0.f, 25.f}, {0.f, -25.f}, {40.f, 25.f}, {-40.f, 25.f}, {60.f, 0.f}, {-60.f, 0.f}, {40.f, -30.f}};
    float t, u;
    size_t most_ = 0;
    angles(face, &t, &u);
    *turn = t;
    *tilt = u;
    for (size_t i = 0; i < 11 && most_ < 9; i++) {
        const float x = t + TRY[i][0], y = withinf(u + TRY[i][1], -80.f, 80.f);
        const size_t n = open_(a, at, face, add(at, mul(toward(x, y), across * 85.f / 36.f)), across);
        if (n > most_) { most_ = n; *turn = x; *tilt = y; }
    }
}
/// The side it is best seen from, of all there are round it, and how much of it from there: 0 to 9.
static size_t any_side(const OnlookModel *a, V3 at, V3 face, float across, float *turn, float *tilt) {
    enum { TURNS = 16 };
    static const float TILTS[5] = {10.f, 35.f, -20.f, 65.f, -50.f};
    size_t most_ = 0;
    for (size_t k = 0; k < 5; k++) for (size_t i = 0; i < TURNS; i++) {
        const float x = (float)i * (360.f / (float)TURNS) - 180.f;
        const V3 to = toward(x, TILTS[k]);
        if (dot(to, face) < .2f) continue;
        const size_t n = open_(a, at, face, add(at, mul(to, across * 85.f / 36.f)), across);
        if (n > most_) { most_ = n; *turn = x; *tilt = TILTS[k]; }
    }
    return most_;
}
/// Whether a place is not seen from where the camera would stand, or that is itself inside: it looks at the backs of faces.
static bool shut_in(const OnlookModel *a, V3 at, V3 face, V3 eye, float across) {
    size_t backs = 0, all = 0;
    if (!open_(a, at, face, eye, across)) return true;
    for (int i = 0; i < 9; i++) {
        const V3 to = sub(add(at, mul(v3((float)(i % 3 - 1), (float)(i / 3 - 1), (float)((i * 2) % 3 - 1)), across * .2f)), eye);
        Hit h;
        if (!bvh_ray(&a->tree, eye, unit(to), FLT_MAX, &h)) continue;
        const Tri3 q = review_tri(a->body.mesh, h.tri);
        all++;
        backs += dot(cross(sub(q.p[1], q.p[0]), sub(q.p[2], q.p[0])), to) > 0.f;
    }
    return backs * 2 > all;
}
bool onlook_near(Onlook *o, const OnlookModel *a, const OnlookNear *n, float across, const float *way, const OnlookEye *eye, uint32_t side, OnlookStand *out) {
    Mem *m = o->m;
    const Mesh *s = a->body.mesh;
    V3 at, face;
    const char *name = "", *key;
    float wide_ = across > 0.f ? across : 0.f;
    if (n->n) {
        const V3 said = v3(n->v[0], n->v[1], n->v[2]);
        Near is;
        if (!bvh_nearest(&a->tree, said, FLT_MAX, &is)) { o->why = "nothing is near that"; return false; }
        const Tri3 q = review_tri(s, is.tri);
        const float off = len(sub(is.at, said));
        face = unit(cross(sub(q.p[1], q.p[0]), sub(q.p[2], q.p[0])));
        at = said;
        if (n->n == 4) wide_ = n->v[3];
        if (n->n == 6) wide_ = n->v[5];
        if (!(wide_ > 0.f)) wide_ = .18f * a->big;
        if (off > mostf(wide_, .1f * a->big)) { o->why = SAY("nothing of it is at %s (metres, z up, front to -y): the nearest is %s, %.3g m from there. It reaches from %s to %s", onlook_place(m, a, said), onlook_place(m, a, is.at), (double)off, onlook_place(m, a, a->lo), onlook_place(m, a, a->hi)); return false; }
        // The way the surface looks round there, not only the one triangle.
        V3 sum = mul(face, 1e-9f);
        for (size_t t = 0; t < s->corners.n / 3; t++) { const Tri3 p = review_tri(s, t); if (len(sub(p.p[0], is.at)) < wide_ / 4.f) { const V3 c = cross(sub(p.p[1], p.p[0]), sub(p.p[2], p.p[0])); if (dot(c, face) > 0.f) sum = add(sum, c); } }
        face = unit(sum);
        const char *part = onlook_part(a, is.tri);
        name = *part ? part : mat_of(a, is.tri);
        key = SAY("%s z up %g", onlook_place(m, a, said), (double)wide_);          // cameras kept before 313 were asked for in the file's own numbers
    } else {
        Ids l = {0};
        if (!found(o, a, n->name, &l, &name)) return false;
        V3 lo = v3(FLT_MAX, FLT_MAX, FLT_MAX), hi = mul(lo, -1.f), sum = {{0.f, 0.f, 0.f}}, spread = {{0.f, 0.f, 0.f}};
        float all = 0.f;
        for (size_t i = 0; i < l.n; i++) {
            const Tri3 q = review_tri(s, l.p[i]);
            const V3 c = cross(sub(q.p[1], q.p[0]), sub(q.p[2], q.p[0]));
            for (int k = 0; k < 3; k++) { lo = lower(lo, q.p[k]); hi = upper(hi, q.p[k]); }
            sum = add(sum, c);
            spread = add(spread, v3(fabsf(c.c[0]), fabsf(c.c[1]), fabsf(c.c[2])));
            all += len(c);
        }
        const V3 d = sub(hi, lo);
        at = mul(add(lo, hi), .5f);
        // One that is closed looks no way of its own: from the broader of its two sides, in front, a little from above.
        face = len(sum) > .25f * all ? unit(sum) : spread.c[0] > 1.8f * spread.c[1] ? toward(at.c[0] < (a->lo.c[0] + a->hi.c[0]) / 2.f ? -75.f : 75.f, 10.f) : toward(12.f, 10.f);
        if (!(wide_ > 0.f)) {
            float turn, tilt;
            angles(face, &turn, &tilt);
            const V3 u = v3(cosf(to_radians(turn)), sinf(to_radians(turn)), 0.f), v = cross(face, u);
            const float x = fabsf(u.c[0]) * d.c[0] + fabsf(u.c[1]) * d.c[1], y = fabsf(v.c[0]) * d.c[0] + fabsf(v.c[1]) * d.c[1] + fabsf(v.c[2]) * d.c[2];
            wide_ = mostf(mostf(x, y) * 1.12f, .02f * a->big);
        }
        key = SAY("%s %g", n->name, across > 0.f ? (double)across : 0.);
    }
    float turn, tilt;
    if (n->n == 6) { turn = n->v[3]; tilt = withinf(n->v[4], -89.f, 89.f); }
    else if (way) { turn = way[0]; tilt = way[1]; }
    else if (eye) { const V3 b = unit(sub(eye->from, at)); angles(b, &turn, &tilt); }
    else {
        // Behind a pole that is seen from no side near by it may be from one farther round.
        best_side(a, at, face, wide_, &turn, &tilt);
        float x, y;
        if (open_(a, at, face, add(at, mul(toward(turn, tilt), wide_ * 85.f / 36.f)), wide_) < 3 && any_side(a, at, face, wide_, &x, &y) > 5) { turn = x; tilt = y; }
    }
    const V3 asked = at;
    const char *blocked = NULL;
    if (n->n && !eye && shut_in(a, at, face, add(at, mul(toward(turn, tilt), wide_ * 85.f / 36.f)), wide_)) {
        if (n->n != 6 && !way) { const V3 out_ = sub(at, mul(add(a->lo, a->hi), .5f)); if (len(out_) > 1e-4f * a->big) angles(unit(out_), &turn, &tilt); }
        const V3 to = toward(turn, tilt);
        const float far = len(sub(a->hi, a->lo)) * 2.f;
        Hit h;
        if (bvh_ray(&a->tree, add(at, mul(to, far)), mul(to, -1.f), FLT_MAX, &h) && h.t < far - wide_ * .02f) {
            at = add(at, mul(to, far - h.t));
            name = SAY("%s, hidden: what lies over it,", name);
        }
    }
    // What stands before it is what the picture shows: a pole, the other leg, a wall it lies within.
    if (!eye && open_(a, asked, face, add(asked, mul(toward(turn, tilt), wide_ * 85.f / 36.f)), wide_) < 3) {
        const V3 to = toward(turn, tilt), from = add(asked, mul(face, wide_ * .02f));
        Hit h;
        float x, y;
        if (bvh_ray(&a->tree, from, to, FLT_MAX, &h) && h.t > .25f * wide_) {
            const char *part = onlook_part(a, h.tri), *of = *part ? part : mat_of(a, h.tri);
            const bool there = len(sub(at, asked)) > 0.f || h.t < wide_ * 85.f / 36.f;
            blocked = there ? SAY("%s is not seen from there: %s is before it, %.2g m off%s", onlook_place(m, a, asked), *of ? of : "something", (double)h.t, any_side(a, asked, face, wide_, &x, &y) > 5 ? SAY("; near=[%.4g, %.4g, %.4g, %g, %g, %.2g] looks from a side it is seen from", (double)asked.c[0], (double)asked.c[1], (double)asked.c[2], (double)x, (double)y, (double)wide_) : ", and from every other side too something is") : NULL;
        }
    }
    if (n->n == 6 || way) key = SAY("%s from %g, %g", key, (double)turn, (double)tilt);
    *out = (OnlookStand){.name = SAY("%s", name), .key = SAY("near %s", key), .eye = close_by(at, turn, tilt, wide_, side), .near = true, .across = wide_, .at = at, .blocked = blocked};
    return true;
}
bool onlook_hit(const OnlookModel *a, const OnlookEye *e, float x, float y, V3 *at, uint32_t *tri) {
    const SeeCam c = onlook_cam(e);
    V3 o, d;
    Hit h;
    see_ray(&c, x, y, &o, &d);
    if (!bvh_ray(&a->tree, o, d, FLT_MAX, &h)) return false;
    *at = add(o, mul(d, h.t));
    *tri = h.tri;
    return true;
}

// ---- a photograph's
bool onlook_photo(Onlook *o, const OnlookPins *pins, const size_t size[2], OnlookEye *out, const char **said) {
    Mem *m = o->m;
    SolvePoints l = {0};
    SolveSeens seen = {0};
    SolveShots shots = {0};
    V3 mid = {{0.f, 0.f, 0.f}};
    V3s at = {0};
    for (size_t i = 0; i < pins->n; i++) {
        const OnlookPin *q = &pins->p[i];
        if (q->x < 0. || q->y < 0. || q->x > (double)size[0] || q->y > (double)size[1]) { o->why = SAY("point %zu is not on the photo, which is %zu x %zu pixels", i + 1, size[0], size[1]); return false; }
        PUSH(m, at, q->at);
        mid = add(mid, mul(q->at, 1.f / (float)pins->n));
        PUSH(m, seen, ((SolveSeen){.point = i, .at = {q->x, q->y}}));
    }
    for (size_t i = 0; i < at.n; i++) PUSH(m, l, ((SolvePoint){.pair = -1, .ring = -1, .has = {true, true, true}, .known = {(double)at.p[i].c[0], (double)at.p[i].c[1], (double)at.p[i].c[2]}}));
    PUSH(m, shots, ((SolveShot){.wide = (double)size[0], .high = (double)size[1], .sharp = most((double)size[1] / 400., 1.)}));
    Solved is;
    if (!solve_shots(m, &(SolveAsk){.points = &l, .shots = &shots, .seen = seen.p, .n = seen.n}, &is, &o->why)) return false;
    const SolveCam *c = &is.cams.p[0];
    View v = eye_view();
    V3 w[3];
    v.turn = (float)c->turn;
    v.tilt = (float)c->tilt;
    v.roll = (float)c->roll;
    eye_ways(&v, mid, w);
    const float high = (float)size[1], most_ = (float)(size[0] > size[1] ? size[0] : size[1]);
    const V3 from = add(add(mul(w[2], (float)c->away), mul(w[0], (float)c->at[0])), mul(w[1], (float)c->at[1]));
    *out = (OnlookEye){.from = from, .to = sub(from, mul(w[2], mostf(dot(sub(from, mid), w[2]), 1e-3f))), .roll = (float)c->roll, .lens = (float)c->f * 36.f * high / most_, .size = {(uint32_t)size[0], (uint32_t)size[1]}};
    copy(out->part, WHOLE, sizeof out->part);
    // How far off each point is by the camera that is kept, the odd ones too: where one is, it was misread, or the model is not as the photograph there.
    const SeeCam as = onlook_cam(out);
    double worst = 0., sum = 0.;
    size_t which = 0;
    for (size_t i = 0; i < at.n; i++) {
        const V2 q = see_at(&as, at.p[i]);
        const double x = (double)q.c[0] * (double)size[0] - pins->p[i].x, y = (double)q.c[1] * (double)size[1] - pins->p[i].y, off = sqrt(x * x + y * y);
        sum += off / (double)at.n;
        if (off > worst) { worst = off; which = i; }
    }
    *said = SAY("photo's camera: turn %.0f, tilt %.0f, %.0f mm; the points are %.1f px off", c->turn, c->tilt, (double)out->lens, sum);
    if (worst > most(2. * sum, (double)size[1] / 60.)) *said = SAY("%s, point %zu by %.0f: misread, or the model is wrong there", *said, which + 1, worst);
    return true;
}
