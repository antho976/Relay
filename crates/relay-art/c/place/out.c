// A place written for an engine. src/place/out.rs.
#include "place/out.h"
#include "place/lie.h"
#include "base/sort.h"
#include "other/blake3/blake3.h"
#include <stdio.h>

/// How wide the picture of a sky is: 12 points a degree, all round.
enum { SKY_WIDE = 4096 };
static const char VERSION[] = "relay-art 305";             // ENGINE_VERSION
#define FOUR_PI (4. * PI_)

static double near6(double x) { double y = round(x * 1e6) / 1e6; return y == 0. ? 0. : y; }
static D3 one_long(D3 v) { double s = -0.; for (int k = 0; k < 3; k++) s += v.c[k] * v.c[k]; double l = most(sqrt(s), 1e-12); return d3(v.c[0] / l, v.c[1] / l, v.c[2] / l); }
/// A turn and a place as Unreal has them: centimetres, and a quaternion x y z w. `m` has a size in it, given back last.
static double stands(const Xf *m, double at[3], double quat[4]) {
    const double size = most(stead_scale(m), 1e-12);
    // What lies along a slope may be bent to it and be no plain turn: its ways are set square again. A quaternion that is not one long is no
    // small fault there, it takes the whole editor down.
    D3 x = one_long(d3(m->m[0][0], m->m[1][0], m->m[2][0])), z = one_long(dcross(x, d3(m->m[0][1], m->m[1][1], m->m[2][1]))), turn[3] = {x, dcross(z, x), z};
#define R(i, k) turn[k].c[i]
    // From the largest of its four, so that nothing is divided by next to nothing.
    const double four[4] = {1. + R(0, 0) - R(1, 1) - R(2, 2), 1. - R(0, 0) + R(1, 1) - R(2, 2), 1. - R(0, 0) - R(1, 1) + R(2, 2), 1. + R(0, 0) + R(1, 1) + R(2, 2)};
    int top = 0;
    for (int k = 1; k < 4; k++) if (four[k] > four[top]) top = k;
    double q[4];
    switch (top) {
    case 0: q[0] = four[0]; q[1] = R(0, 1) + R(1, 0); q[2] = R(0, 2) + R(2, 0); q[3] = R(2, 1) - R(1, 2); break;
    case 1: q[0] = R(0, 1) + R(1, 0); q[1] = four[1]; q[2] = R(1, 2) + R(2, 1); q[3] = R(0, 2) - R(2, 0); break;
    case 2: q[0] = R(0, 2) + R(2, 0); q[1] = R(1, 2) + R(2, 1); q[2] = four[2]; q[3] = R(1, 0) - R(0, 1); break;
    default: q[0] = R(2, 1) - R(1, 2); q[1] = R(0, 2) - R(2, 0); q[2] = R(1, 0) - R(0, 1); q[3] = four[3];
    }
#undef R
    const double k = 0.5 / sqrt(most(four[top], 1e-12));
    // In a mirror that turns Y round, a turn about Y stays and the other two go the other way.
    at[0] = near6(m->m[0][3] * 100.); at[1] = near6(-m->m[1][3] * 100.); at[2] = near6(m->m[2][3] * 100.);
    quat[0] = near6(-q[0] * k); quat[1] = near6(q[1] * k); quat[2] = near6(-q[2] * k); quat[3] = near6(q[3] * k);
    return near6(size);
}
static void reals(JsonOut *o, const char *key, const double *x, size_t n) {
    json_key(o, key);
    json_open(o, '[');
    for (size_t i = 0; i < n; i++) json_real(o, x[i]);
    json_close(o, ']');
}
void stead_there(JsonOut *to, D3 at, D3 rot) {
    Xf xf = xf_at(at, rot); double where[3], quat[4];
    stands(&xf, where, quat);
    json_open(to, '{');
    reals(to, "location", where, 3);
    reals(to, "quat", quat, 4);
    json_close(to, '}');
}
Bytes stead_copies(Mem *m, const Twins *twins) {
    Bytes o = {0};
    for (size_t i = 0; i < twins->n; i++) {
        const Twin *t = &twins->p[i]; Xf xf = xf_of(&t->xf); double x[10];
        x[7] = stands(&xf, x, x + 3);
        x[8] = (double)t->tint.c[1] / 255.;
        x[9] = within((double)t->tint.c[0] / (double)(t->tint.c[1] ? t->tint.c[1] : 1), 0., 2.);
        for (int k = 0; k < 10; k++) { float f = (float)x[k]; uint32_t b; uint8_t four[4]; memcpy(&b, &f, 4); for (int j = 0; j < 4; j++) four[j] = (uint8_t)(b >> 8 * j); bytes_put(m, &o, four, 4); }
    }
    return o;
}

// ---- lamps
/// A lit triangle: of what, its middle, its way as long as it is large, and that length.
typedef struct { uint32_t of; int64_t cell[3]; D3 mid, way; double area; } Glowing;
LIST(Glowing, Glowings);
/// Those of one stuff in one box of the map: from the `from`th on, so many; `gone` once a lamp has them.
typedef struct { size_t from, n; bool gone; } Boxed;
LIST(Boxed, Boxeds);
LIST(size_t, Places_);
static int by_cell(const Glowing *a, uint32_t of, const int64_t c[3]) {
    if (a->of != of) return a->of < of ? -1 : 1;
    for (int k = 0; k < 3; k++) if (a->cell[k] != c[k]) return a->cell[k] < c[k] ? -1 : 1;
    return 0;
}
static bool lights_up(V3 l) { return l.c[0] > 0.f || l.c[1] > 0.f || l.c[2] > 0.f; }
static double free_of(const Bvh *shut, D3 at) {
    const V3 o = v3((float)at.c[0], (float)at.c[1], (float)at.c[2]); int hit = 0; Hit h;
    for (int i = 0; i < 32; i++) {
        float z = ((float)i + 0.5f) / 16.f - 1.f, a = (float)i * 2.399963f, r = sqrtf(1.f - z * z);
        hit += bvh_ray(shut, o, v3(r * cosf(a), r * sinf(a), z), 12.f, &h) && h.t > 0.12f;
    }
    return 1. - (double)hit / 32.;
}
static double span_of(const Glowings *l, D3 mid, D3 d) { double o = 0.; for (size_t i = 0; i < l->n; i++) o = most(o, fabs(ddot(dsub(l->p[i].mid, mid), d))); return o * 2.; }
/// The lamps that these are together.
static void lamp_of(Mem *m, const Glowings *own, V3 light, const Bvh *shut, PlaceLamps *out) {
    const D3 glow = wide(light); double area = -0., front = 0., back_ = 0.; size_t top = 0;
    D3 lo = d3(DBL_MAX, DBL_MAX, DBL_MAX), hi = dmul(lo, -1.), mid;
    for (size_t i = 0; i < own->n; i++) {
        area += own->p[i].area;
        for (int k = 0; k < 3; k++) { lo.c[k] = least(lo.c[k], own->p[i].mid.c[k]); hi.c[k] = most(hi.c[k], own->p[i].mid.c[k]); }
        if (!before64(own->p[i].area, own->p[top].area)) top = i;
    }
    for (int k = 0; k < 3; k++) mid.c[k] = (lo.c[k] + hi.c[k]) / 2.;
    // It is flat where nearly all of it looks one way or the other; that way is the one most of it looks.
    const Glowing *big = &own->p[top]; const D3 way = d3(big->way.c[0] / big->area, big->way.c[1] / big->area, big->way.c[2] / big->area);
    for (size_t i = 0; i < own->n; i++) { double k = ddot(own->p[i].way, way); if (k > 0.9 * own->p[i].area) front += k; else if (k < -0.9 * own->p[i].area) back_ -= k; }
    if (front + back_ > 0.6 * area && area > 0.004) {
        const double l = hypot(way.c[0], way.c[1]); const D3 side = fabs(way.c[2]) > 0.8 ? d3(1., 0., 0.) : d3(-way.c[1] / l, way.c[0] / l, 0.), up = dcross(way, side);
        for (int s_ = 0; s_ < 2; s_++) {
            const double s = s_ ? -1. : 1., a = s_ ? back_ : front; double far = 0.; D3 at;
            for (size_t i = 0; i < own->n; i++) far = most(far, s * ddot(dsub(own->p[i].mid, mid), way));
            far += 0.04;
            for (int k = 0; k < 3; k++) at.c[k] = mid.c[k] + way.c[k] * s * far;
            // Half of the ways out are behind a sign's own face.
            const double open = least(free_of(shut, at) * 2., 1.);
            if (a < 0.1 * area || open < 0.1) continue;
            PUSH(m, *out, (PlaceLamp){at, true, dmul(way, s), {{most(span_of(own, mid, side), 0.05), most(span_of(own, mid, up), 0.05)}}, dmul(glow, a), open});
        }
        return;
    }
    // Tubes on both faces of a board: each face has a light of its own before it, for one between them would be in the board.
    const D3 ext = dsub(hi, lo); int k = 0; double widest = 0.;
    for (int i = 0; i < 3; i++) { if (before64(ext.c[i], ext.c[k])) k = i; widest = most(widest, ext.c[i]); }
    bool apart = ext.c[k] > 0.03 && ext.c[k] < 0.6 * widest; Hit h;
    for (size_t i = 0; i < own->n && apart; i++) apart = fabs(own->p[i].mid.c[k] - mid.c[k]) > 0.2 * ext.c[k];
    V3 from = v3((float)mid.c[0], (float)mid.c[1], (float)mid.c[2]), to = v3(0.f, 0.f, 0.f);
    from.c[k] = (float)hi.c[k] + 0.01f; to.c[k] = -1.f;
    if (apart && bvh_ray(shut, from, to, (float)ext.c[k], &h) && (double)h.t < ext.c[k]) {
        for (int s_ = 0; s_ < 2; s_++) {
            const double s = s_ ? 1. : -1.; double a = -0.; D3 at = mid;
            for (size_t i = 0; i < own->n; i++) if ((own->p[i].mid.c[k] - mid.c[k]) * s > 0.) a += own->p[i].area;
            at.c[k] = (s < 0. ? lo.c[k] : hi.c[k]) + s * 0.12;
            const double open = least(free_of(shut, at) * 2., 1.), r = sqrt(a / FOUR_PI);
            if (open < 0.1) continue;
            PUSH(m, *out, (PlaceLamp){at, false, {{0}}, {{r, r}}, d3(glow.c[0] * a / 4., glow.c[1] * a / 4., glow.c[2] * a / 4.), open});
        }
        return;
    }
    // Under it and not within: a bulb would keep its own light in.
    const double r = sqrt(area / FOUR_PI); const D3 at = d3(mid.c[0], mid.c[1], lo.c[2] - 0.03); const double open = free_of(shut, at);
    if (open >= 0.1) PUSH(m, *out, (PlaceLamp){at, false, {{0}}, {{r, r}}, d3(glow.c[0] * area / 4., glow.c[1] * area / 4., glow.c[2] * area / 4.), open});
}
PlaceLamps stead_lamps(Mem *m, const Mesh *of, const PlaceGlows *glows, unsigned threads) {
    PlaceLamps out = {0}; bool any = false;
    for (size_t i = 0; i < glows->n; i++) any |= lights_up(glows->p[i].light);
    if (!any) return out;
    const Layer *mat = mesh_layer(of, "mat"); const Ids *slot = mat && mat->data.kind == OF_U32 ? &mat->data.u32 : NULL;
    Glowings raw = {0}, faces = {0}; Ids solid = {0};
    for (size_t f = 0; f < faces_of(of); f++) {
        const uint32_t is = slot ? AT(*slot, f) : 0; const size_t a = AT(of->from, f), n = AT(of->from, f + 1) - a;
        if (is >= glows->n || !glows->p[is].glass) for (size_t k = 0; k < n; k++) PUSH(m, solid, AT(of->corners, a + k));
        if (is >= glows->n || !lights_up(glows->p[is].light)) continue;
        for (size_t k = 1; k + 1 < n; k++) {
            D3 v0 = wide(AT(of->at, AT(of->corners, a))), v1 = wide(AT(of->at, AT(of->corners, a + k))), v2 = wide(AT(of->at, AT(of->corners, a + k + 1)));
            Glowing l = {.of = is, .way = dmul(dcross(dsub(v1, v0), dsub(v2, v0)), 0.5)};
            l.area = sqrt(ddot(l.way, l.way));
            if (!(l.area > 1e-9)) continue;
            for (int i = 0; i < 3; i++) { l.mid.c[i] = (v0.c[i] + v1.c[i] + v2.c[i]) / 3.; l.cell[i] = whole(floor(l.mid.c[i] / 0.35)); }
            PUSH(m, raw, l);
        }
    }
    // One in a room lights the room, and little of it comes out.
    solid.n -= solid.n % 3;
    const Bvh shut = bvh_new(m, mesh_tri3s(m, of->at, solid), threads);
    // What is of one stuff and near each other is one lamp: the letters of a sign, the panes of a window.
    Keyeds order = {0}, spare = {0};
    for (size_t i = 0; i < raw.n; i++) PUSH(m, order, (Keyed){0, (uint32_t)i});
    for (int k = 3; k >= 0; k--) {
        for (size_t i = 0; i < order.n; i++) { const Glowing *l = &raw.p[order.p[i].v]; order.p[i].key = k ? (uint64_t)l->cell[k - 1] ^ 1ull << 63 : l->of; }
        sort_keyed(m, &order, &spare, threads);
    }
    Boxeds boxes = {0};
    for (size_t i = 0; i < order.n; i++) {
        Glowing l = raw.p[order.p[i].v];
        if (!i || by_cell(&faces.p[i - 1], l.of, l.cell)) PUSH(m, boxes, (Boxed){i, 0, false});
        PUSH(m, faces, l);
        boxes.p[boxes.n - 1].n++;
    }
    for (size_t first = 0; first < boxes.n; first++) {
        if (boxes.p[first].gone) continue;
        Places_ open = {0}; Glowings own = {0};
        PUSH(m, open, first);
        boxes.p[first].gone = true;
        for (size_t i = 0; i < boxes.p[first].n; i++) PUSH(m, own, faces.p[boxes.p[first].from + i]);
        while (open.n) {
            const Glowing at = faces.p[boxes.p[open.p[--open.n]].from];
            for (int n = 0; n < 27; n++) {
                const int64_t next[3] = {at.cell[0] + n % 3 - 1, at.cell[1] + n / 3 % 3 - 1, at.cell[2] + n / 9 - 1};
                size_t a = 0, b = boxes.n;
                while (a < b) { size_t k = a + (b - a) / 2; if (by_cell(&faces.p[boxes.p[k].from], at.of, next) < 0) a = k + 1; else b = k; }
                if (a == boxes.n || boxes.p[a].gone || by_cell(&faces.p[boxes.p[a].from], at.of, next)) continue;
                boxes.p[a].gone = true;
                for (size_t i = 0; i < boxes.p[a].n; i++) PUSH(m, own, faces.p[boxes.p[a].from + i]);
                PUSH(m, open, a);
            }
        }
        lamp_of(m, &own, glows->p[own.p[0].of].light, &shut, &out);
    }
    return out;
}

// ---- its lights
/// How many of its lamps a place is lit by, and how many of those throw shadows: a game draws each of them again for that.
enum { LIT = 32, SHADED = 6 };
typedef struct { double much, at[3], candela, color[3], size[2], reach, way[3]; bool faces; } Light_;
LIST(Light_, Lights_);
static double by(double x, double k) { double y = round(x * k) / k; return y == 0. ? 0. : y; }
/// The lamps of all that stands in it, as lights for the engine. What is lost in the light of the sky is none.
static void lights(Mem *m, const PlaceLaid *level, const PlaceShines *of, double sky, JsonOut *o) {
    Lights_ all = {0}; const D3 eye = level->seen ? level->eye : d3(0., 0., 0.);
    for (size_t i = 0; i < level->placed.n; i++) {
        const PlacePlaced *p = &level->placed.p[i]; const PlaceLamps *lamps = NULL; const Xf xf = xf_at(p->at, p->rot);
        for (size_t k = 0; k < of->n && !lamps; k++) if (recipe_alike(of->p[k].asset, p->mesh)) lamps = &of->p[k].lamps;
        for (size_t k = 0; lamps && k < lamps->n; k++) {
            const PlaceLamp *l = &lamps->p[k]; Light_ v = {.faces = l->faces}; double at[3], way[3], far = -0., top = 0.;
            for (int r = 0; r < 3; r++) {
                at[r] = xf.m[r][0] * l->at.c[0] + xf.m[r][1] * l->at.c[1] + xf.m[r][2] * l->at.c[2] + xf.m[r][3] * 1.;
                way[r] = xf.m[r][0] * l->way.c[0] + xf.m[r][1] * l->way.c[1] + xf.m[r][2] * l->way.c[2] + xf.m[r][3] * 0.;
                far += (at[r] - eye.c[r]) * (at[r] - eye.c[r]);
                top = most(top, l->cd.c[r]);
            }
            // As far as it is brighter than what the sky lights.
            const double reach = sqrt(top / most(sky * 0.6, 0.0008));
            if (reach < 0.8) continue;
            for (int r = 0; r < 3; r++) { const double s = r == 1 ? -1. : 1.; v.at[r] = by((r == 1 ? -at[r] : at[r]) * 100., 10.); v.way[r] = by(way[r] * s * 1., 1e4); v.color[r] = by(l->cd.c[r] / top, 1e3); }
            for (int r = 0; r < 2; r++) v.size[r] = by(l->size.c[r] * 100., 10.);
            v.candela = by(top, 1e4); v.reach = by(least(reach, 18.) * 100., 1.);
            v.much = top * l->free * l->free / (sqrt(far) + 4.);
            size_t n = all.n;
            PUSH(m, all, v);
            for (; n && before64(all.p[n - 1].much, v.much); n--) all.p[n] = all.p[n - 1];
            all.p[n] = v;
            if (all.n > LIT) all.n = LIT;                   // what is less than so many others is none, whatever comes
        }
    }
    if (!all.n) return;
    json_key(o, "lights");
    json_open(o, '[');
    for (size_t i = 0; i < all.n; i++) {
        const Light_ *v = &all.p[i];
        json_open(o, '{');
        reals(o, "location", v->at, 3);
        json_key(o, "candela"); json_real(o, v->candela);
        reals(o, "color", v->color, 3);
        reals(o, "size", v->size, 2);
        json_key(o, "reach"); json_real(o, v->reach);
        if (v->faces) reals(o, "way", v->way, 3);
        if (i < SHADED) { json_key(o, "shadow"); json_word(o, "true"); }
        json_close(o, '}');
    }
    json_close(o, ']');
}

// ---- all of it
static Text say2(Mem *m, const char *a, Text name, const char *b, Text more, const char *c) {
    Bytes o = {0};
    bytes_put(m, &o, a, strlen(a)); bytes_put(m, &o, name.p, name.n); bytes_put(m, &o, b, strlen(b)); bytes_put(m, &o, more.p, more.n); bytes_put(m, &o, c, strlen(c));
    return (Text){(const char *)o.p, o.n};
}
/// What tells one sky's picture from another's. What a mist is does not change it.
static void sky_key(Mem *m, const SkyAsk *a, char out[17]) {
    JsonOut o = json_out(m, false);
    json_open(&o, '{');
    json_key(&o, "kind"); json_say(&o, a->kind);
    json_key(&o, "sun"); json_open(&o, '['); json_real32(&o, a->sun[0]); json_real32(&o, a->sun[1]); json_close(&o, ']');
    json_key(&o, "clouds"); json_real32(&o, a->clouds);
    json_key(&o, "size"); json_real32(&o, a->size);
    json_key(&o, "high"); if (a->high.is) json_real32(&o, a->high.x); else json_word(&o, "null");
    json_key(&o, "seed"); json_whole(&o, a->seed);
    const struct { const char *key; float x; } MORE[] = {{"wind", a->wind}, {"warm", a->warm}, {"power", a->power}, {"stars", a->stars}, {"hazy", a->hazy}};
    for (size_t i = 0; i < COUNT(MORE); i++) { json_key(&o, MORE[i].key); json_real32(&o, MORE[i].x); }
    json_key(&o, "air"); json_word(&o, "null");
    if (a->ranges != 0.f) { json_key(&o, "ranges"); json_real32(&o, a->ranges); }
    if (a->hold) { json_key(&o, "hold"); json_word(&o, "true"); }
    json_key(&o, "ahead"); json_real32(&o, a->ahead);
    json_close(&o, '}');
    char head[64]; int n = snprintf(head, sizeof head, "%s %d ", VERSION, SKY_WIDE); uint8_t sum[BLAKE3_OUT_LEN];
    blake3_hasher h;
    blake3_hasher_init(&h);
    blake3_hasher_update(&h, head, (size_t)n);
    blake3_hasher_update(&h, o.to.p, o.to.n);
    blake3_hasher_finalize(&h, sum, sizeof sum);
    for (int i = 0; i < 16; i++) out[i] = "0123456789abcdef"[i % 2 ? sum[i / 2] & 15 : sum[i / 2] >> 4];
    out[16] = 0;
}
void stead_written(Mem *m, Text name, const RPlace *p, const PlaceLaid *level, const SkyAsk *sky, const SkyGrain *grain, float low, const PlaceShines *shine, const Json *had, unsigned threads, PlaceFiles *files, JsonOut *said) {
    *files = (PlaceFiles){0};
    json_open(said, '{');
    json_key(said, "scene"); json_say_n(said, name.p, name.n);
    json_key(said, "land"); json_say_n(said, p->land.p, p->land.n);
    if (level->seen) {
        double at[3], look[3];
        for (int k = 0; k < 3; k++) { const double s = k == 1 ? -1. : 1.; at[k] = round(level->eye.c[k] * s * 100. * 100.) / 100. + 0.; look[k] = round(level->look.c[k] * s * 100. * 100.) / 100. + 0.; }
        json_key(said, "eye");
        json_open(said, '{');
        reals(said, "location", at, 3);
        reals(said, "look", look, 3);
        json_key(said, "fov"); json_real(said, round(degrees(atan(18. / level->lens)) * 2. * 1e3) / 1e3);
        json_close(said, '}');
    }
    bool any = false;
    for (size_t i = 0; i < level->strewn.n; i++) {
        const PlaceStrewn *s = &level->strewn.p[i];
        if (!s->twins.n) continue;
        if (!any) { json_key(said, "copies"); json_open(said, '['); any = true; }
        Text file = say2(m, "", name, "_", s->mesh, ".copies");
        json_open(said, '{');
        json_key(said, "asset"); json_say_n(said, s->mesh.p, s->mesh.n);
        json_key(said, "file"); json_say_n(said, file.p, file.n);
        json_key(said, "n"); json_whole(said, s->twins.n);
        json_close(said, '}');
        PUSH(m, *files, (PlaceFile){file, stead_copies(m, &s->twins)});
    }
    if (any) json_close(said, ']');
    if (level->spray.n) {
        json_key(said, "mist");
        json_open(said, '[');
        for (size_t i = 0; i < level->spray.n; i++) {
            const PlaceSpray *s = &level->spray.p[i]; const double at[3] = {round((double)s->at.c[0] * 100.), round((double)-s->at.c[1] * 100.), round((double)s->at.c[2] * 100.)};
            json_open(said, '{');
            reals(said, "location", at, 3);
            json_key(said, "radius"); json_real32(said, roundf(s->r * 100.f));
            json_key(said, "much"); json_real(said, round((double)s->much * 1e3) / 1e3);
            json_close(said, '}');
        }
        json_close(said, ']');
    }
    if (sky) {
        SkyAsk ask = *sky; SkyGrain own; Weather w; char key[17]; JsonWrong wrong;
        if (level->sun.is) { ask.sun[0] = level->sun.v[0]; ask.sun[1] = level->sun.v[1]; }
        if (!grain) { sky_grain(m, threads, &own); grain = &own; }
        sky_key(m, &ask, key);
        sky_weather(m, &ask, grain, threads, &w);
        const float all[2] = {1.f, 1.f}; JsonOut o = json_out(m, false); Json told;
        aloft_told(&w, low, level->open.is ? level->open.v : all, &o);
        if (!json_read(m, o.to.p, o.to.n, &told, &wrong)) give_up("a sky that was told is none");
        Text file = say2(m, "T_", name, "_Sky", (Text){0}, ".exr"); const Json *before = had ? json_get(had, "sky") : NULL;
        const Json *was = before ? json_get(before, "file") : NULL;
        if (!was || !json_is(json_get(before, "key"), key) || was->kind != JSON_TEXT || was->n != file.n || memcmp(was->text, file.p, file.n)) { PlaceFile f = {file, {0}}; aloft_picture(m, &w, SKY_WIDE, threads, &f.data); PUSH(m, *files, f); }
        // What lies in the open has the whole sky over it.
        static const double EYE[3] = {0.2126, 0.7152, 0.0722}; double over = -0.;
        for (uint64_t k = 0; k < 3; k++) {
            double shade, lux;
            if (!json_f64(json_at(json_get(&told, "shade"), k), &shade)) shade = 0.;
            if (!json_f64(json_at(json_get(json_get(&told, "sun"), "lux"), k), &lux)) lux = 0.;
            over += (shade + lux * 0.3) * EYE[k];
        }
        lights(m, level, shine, over, said);
        json_key(said, "sky");
        json_open(said, '{');
        for (size_t i = 0; i < told.n; i++) { json_key_n(said, told.pairs[i].key, told.pairs[i].len); json_put(said, &told.pairs[i].is); }
        json_key(said, "file"); json_say_n(said, file.p, file.n);
        json_key(said, "key"); json_say(said, key);
        json_close(said, '}');
    }
    json_close(said, '}');
}
