// Hats, crowns and circlets, made to the head that wears them: a ring is measured round the brow and the rest is drawn from that, an outline
// turned about it, a brim, a band, a cord along each edge, strings of beads hung round it.
#include "forge/in.h"
#include "forge/helm.h"

const char *const HAT_PARTS[4] = {"hat", "trim", "beads", "gem"};
const char *const HAT_KINDS[12] = {"toque", "fez", "top", "brimmed", "witch", "beret", "beanie", "cap", "boater", "crown", "circlet", "kerchief"};
typedef struct {
    const char *name;
    float line[9][2]; size_t n;                                             // its outline from the brow up: how broad against the ring, and how high against how tall it is
    float tall, brim, curl[2];                                              // how much the brim turns up at its sides and down in front, shares of its breadth
    float band, sits, tilt;                                                 // how far above the eyes it sits, a share of half a head; how far back it leans, degrees
    float cords[2]; size_t n_cords;                                         // cords round it, at shares of its height
    float drift[2], creases;                                                // its middle moves so far to the side and back as it goes up, shares of how tall it is
    bool peak;                                                              // the brim is only in front
} HatForm;
static const HatForm FORMS[] = {
    {.name = "toque", .line = {{1.f, 0.f}, {1.f, 0.12f}, {1.012f, 0.45f}, {1.04f, 0.86f}, {1.05f, 0.95f}, {1.03f, 0.995f}, {0.95f, 1.015f}, {0.6f, 1.03f}, {0.f, 1.035f}}, .n = 9, .cords = {0.2f, 0.955f}, .n_cords = 2, .tall = 0.19f, .band = 0.034f, .sits = 0.36f, .tilt = 6.f},
    {.name = "fez", .line = {{1.f, 0.f}, {0.955f, 0.4f}, {0.88f, 0.93f}, {0.855f, 0.99f}, {0.8f, 1.005f}, {0.4f, 1.01f}, {0.f, 1.01f}}, .n = 7, .cords = {0.02f}, .n_cords = 1, .tall = 0.135f, .tilt = 10.f, .sits = 0.4f},
    {.name = "top", .line = {{1.f, 0.f}, {0.985f, 0.2f}, {0.965f, 0.55f}, {1.01f, 0.94f}, {1.005f, 0.985f}, {0.96f, 1.f}, {0.5f, 1.004f}, {0.f, 1.f}}, .n = 8, .curl = {0.42f, 0.12f}, .tall = 0.17f, .brim = 0.05f, .band = 0.032f, .sits = 0.3f, .tilt = 9.f},
    {.name = "brimmed", .line = {{1.f, 0.f}, {0.975f, 0.36f}, {0.92f, 0.72f}, {0.84f, 0.93f}, {0.7f, 1.f}, {0.48f, 0.985f}, {0.24f, 0.92f}, {0.f, 0.9f}}, .n = 8, .curl = {0.3f, 0.2f}, .tall = 0.125f, .brim = 0.078f, .band = 0.028f, .creases = 0.3f, .sits = 0.3f, .tilt = 9.f},
    {.name = "witch", .line = {{1.f, 0.f}, {0.93f, 0.07f}, {0.74f, 0.27f}, {0.5f, 0.52f}, {0.27f, 0.76f}, {0.1f, 0.94f}, {0.035f, 0.99f}, {0.f, 1.f}}, .n = 8, .curl = {0.12f, 0.16f}, .drift = {0.06f, 0.2f}, .tall = 0.36f, .brim = 0.13f, .band = 0.034f, .creases = 1.f, .sits = 0.3f, .tilt = 9.f},
    {.name = "beret", .line = {{1.f, 0.f}, {1.02f, 0.1f}, {1.24f, 0.34f}, {1.3f, 0.58f}, {1.16f, 0.84f}, {0.74f, 1.02f}, {0.3f, 1.06f}, {0.f, 1.06f}}, .n = 8, .drift = {0.34f, 0.12f}, .tall = 0.085f, .band = 0.018f, .sits = 0.36f, .creases = 0.5f, .tilt = 9.f},
    {.name = "beanie", .line = {{1.f, 0.f}, {1.015f, 0.3f}, {0.96f, 0.58f}, {0.78f, 0.83f}, {0.46f, 0.97f}, {0.f, 1.01f}}, .n = 6, .tall = 0.09f, .band = 0.05f, .sits = 0.2f, .creases = 0.35f, .tilt = 14.f},
    {.name = "kerchief", .line = {{1.f, 0.f}, {1.03f, 0.3f}, {1.00f, 0.60f}, {0.84f, 0.85f}, {0.50f, 0.975f}, {0.f, 1.f}}, .n = 6, .tall = 0.094f, .sits = 0.26f, .creases = 0.5f, .tilt = 13.f},
    {.name = "cap", .line = {{1.f, 0.f}, {1.01f, 0.34f}, {0.95f, 0.62f}, {0.76f, 0.86f}, {0.42f, 0.985f}, {0.f, 1.01f}}, .n = 6, .curl = {0.f, 0.34f}, .tall = 0.09f, .brim = 0.07f, .peak = true, .sits = 0.3f, .tilt = 9.f},
    {.name = "boater", .line = {{1.f, 0.f}, {0.995f, 0.5f}, {0.99f, 0.95f}, {0.97f, 1.f}, {0.5f, 1.01f}, {0.f, 1.01f}}, .n = 6, .tall = 0.095f, .brim = 0.065f, .band = 0.04f, .sits = 0.3f, .tilt = 9.f},
    {.name = "circlet", .sits = 0.4f, .tilt = 5.f, .tall = 0.1f},
    {.name = "crown", .sits = 0.4f, .tall = 0.1f, .tilt = 9.f},
};
static const HatForm *form_of(Text kind) { for (size_t i = 0; i < COUNT(FORMS); i++) if (recipe_is(kind, FORMS[i].name)) return &FORMS[i]; return &FORMS[COUNT(FORMS) - 1]; }

bool hat_trimmed(const RHat *h) { const HatForm *f = form_of(h->kind); return (h->band.is ? h->band.v : (double)f->band) > 0. || f->n_cords || (h->brim.is ? h->brim.v : (double)f->brim) > 0.; }
bool hat_open(Text kind) { return IS(kind, "crown") || IS(kind, "circlet"); }
bool hat_takes(Text kind, const char *word) {
    if (!strcmp(word, "points")) return IS(kind, "crown");
    if (!strcmp(word, "brim")) return form_of(kind)->brim > 0.f;
    if (!strcmp(word, "swags") || !strcmp(word, "band")) return !hat_open(kind);
    if (!strcmp(word, "tall")) return !IS(kind, "circlet");
    return true;
}

/// `ring`: how far the head goes in front, behind and to a side where it sits.
enum { CLOSE = 90 };
typedef struct { Skull skull; float ring[3], k, base, slope, lean; bool has_close; float close[CLOSE]; } On;
/// A place round the head, radians from the front to its left, so broad against the ring, so far out and so high over the brow.
static V3 at_ring(const On *o, float a, float broad, float out, float up) {
    float s = sinf(a), c = cosf(a), pad = 0.0045f * o->k, deep = (c > 0.f ? o->ring[0] : o->ring[1]) + pad, fx = s * (o->ring[2] + pad), fy = -c * deep, l = mostf(hypotf(fx, fy), 1e-6f);
    float x = fx * broad + fx / l * out, y = fy * broad + fy / l * out; V3 h = o->skull.at;
    // Down behind and up in front, and to a side.
    return v3(X(h) + x, Y(h) + y, Z(h) + o->base + up - y * o->slope - x * o->lean);
}
/// How much nearer or farther than its ring the head is all round, at the brow: what lies on the skin goes by that.
static void closed(On *o, V3s pts) {
    float far[CLOSE] = {0.f}, was[CLOSE];
    EACH(V3, p, pts) {
        V3 d = sub(p, o->skull.at); float up = Z(d) - o->base + Y(d) * o->slope;
        if (!(up >= -0.012f * o->k && up < 0.014f * o->k)) continue;
        int32_t i = intf(euclid(atan2f(X(d), -Y(d)) / FTAU, 1.f) * (float)CLOSE); float r = hypotf(X(d), Y(d));
        for (int32_t j = -2; j <= 2; j++) { float *c = &far[((i + j) % CLOSE + CLOSE) % CLOSE]; *c = mostf(*c, r); }
    }
    for (int i = 0; i < CLOSE; i++) if (far[i] <= 0.f) return;
    for (int again = 0; again < 3; again++) { copy(was, far, sizeof far); for (int i = 0; i < CLOSE; i++) far[i] = (was[(i + CLOSE - 1) % CLOSE] + 2.f * was[i] + was[(i + 1) % CLOSE]) / 4.f; }
    for (int i = 0; i < CLOSE; i++) { V3 q = sub(at_ring(o, (float)i / (float)CLOSE * FTAU, 1.f, 0.f, 0.f), o->skull.at); o->close[i] = far[i] + 0.0012f * o->k - hypotf(X(q), Y(q)); }
    o->has_close = true;
}
static float near_ring(const On *o, float a) {
    if (!o->has_close) return 0.f;
    float x = euclid(a / FTAU, 1.f) * (float)CLOSE; size_t i = spot(x) % CLOSE;
    return o->close[i] + (o->close[(i + 1) % CLOSE] - o->close[i]) * (x - (float)i);
}
static float round_ring(const On *o) { return FPI * (o->ring[2] + (o->ring[0] + o->ring[1]) / 2.f); }

/// A small ball, for a bead.
static void bead(Loft *to, V3 at, V3 up, float r, size_t n) {
    Mem *m = to->m; V2s prof = LINE2(n / 2 + 1, i, ({ float a = (float)i / (float)(n / 2) * FPI; v2(sinf(a) * r, -cosf(a) * r); }));
    loft_turned(to, at, up, fabsf(X(up)) < 0.8f ? AXIS_X : AXIS_Y, prof, n, 1.f, SMOOTH);
}
/// A cord round a closed line.
static void cord(Loft *to, V3s line, float r) { Mem *m = to->m; loft_hoop(to, line, AXIS_Z, LINE2(8, i, ({ float a = (float)i / 8.f * FTAU; v2(cosf(a) * r, sinf(a) * r); })), SMOOTH); }

/// Its front and its two sides: right, up and out there, and where.
typedef struct { V3 x, up, out, at; } Stand;
static Stand way_to(V3 p, V3 above, V3 out) { V3 up = unit(sub(above, p)), x = unit(cross(up, out)); return (Stand){x, up, cross(x, up), p}; }
static Stand way_side(const On *o, V3 p) { return way_to(p, add(p, AXIS_Z), v3(signum(X(p) - X(o->skull.at)), 0.f, 0.f)); }

/// What a place on a hat is worked out from.
typedef struct { const On *on; const HatForm *form; V3s line; float k, tall, brim; } Body;
/// One place of its outside: `p` its breadth and height, `out` metres off it.
static V3 body_at(const Body *b, float a, V3 p, float out) {
    const On *on = b->on; const HatForm *f = b->form; const Skull *s = &on->skull; float k = b->k, tall = b->tall, z = Y(p) * tall, x = mostf(Y(p), 0.f);
    // Soft stuff creases a little where it leans and sags.
    float c = f->creases * k * 0.006f * (sinf(x * 9.f + sinf(a * 2.f) * 0.7f) * mostf(1.f - sq(2.f * x - 1.f), 0.f) + 0.35f * sinf(a * 3.f + x * 5.f) * x);
    V3 q = at_ring(on, a, X(p), out + (X(p) > 0.06f ? c : 0.f), z);
    X(q) += f->drift[0] * tall * x * x;
    Y(q) += f->drift[1] * tall * x * x;
    // Never into the head.
    V3 d = sub(q, s->at); float deep = Y(d) < 0.f ? s->fore : s->back;
    float e = powf(fabsf(X(d) / (s->side + 0.004f * k)), 2.3f) + powf(fabsf(Y(d) / (deep + 0.004f * k)), 2.3f) + powf(mostf(Z(d), 0.f) / (s->up + 0.005f * k), 2.3f);
    return e < 1.f && Z(d) > 0.f ? add(s->at, mul(d, powf(mostf(e, 1e-3f), -1.f / 2.3f))) : q;
}
static float brim_far(const Body *b, float a) { if (!b->form->peak) return 1.f; float x = leastf(fabsf(atan2f(sinf(a), cosf(a))) / 1.12f, 1.f); return sqrtf(mostf(1.f - powi(x, 4), 0.f)); }
/// Out along the brim: 0 at the head, 1 its edge.
static V3 brim_at(const Body *b, float a, float x, float up) {
    const HatForm *f = b->form; float s2 = sq(sinf(a)), c = cosf(a), w = b->brim * brim_far(b, a);
    float curl = f->curl[0] * s2 * powf(x, 1.6f) - f->curl[1] * c * powf(x, 1.4f) * (c > 0.f ? 1.f : 0.55f) * (f->peak ? mostf(cosf(a), 0.f) : 1.f);
    return at_ring(b->on, a, 1.f, w * x, curl * b->brim + up);
}
/// The place of its outline so high up.
static V3 line_up(const Body *b, float z) {
    V3s line = b->line; float tall = b->tall; size_t i = few(PARTED(line.n, q, Y(line.p[q]) * tall < z), 1, line.n - 1); V3 a = AT(line, i - 1), c = AT(line, i);
    float t = withinf((z / tall - Y(a)) / mostf(Y(c) - Y(a), 1e-6f), 0.f, 1.f);
    return add(a, mul(sub(c, a), t));
}
/// Twelve points round a flat bit of cloth.
static V3s flat_bit(Mem *m, V3 c, float wide, float thick, float lean) { return LINE(12, i, ({ float a = (float)i / 12.f * FTAU, s = sinf(a), x = cosf(a); add(c, v3(x * wide, s * thick + x * wide * lean, x * wide * lean * 0.4f)); })); }

static float metal(const RHat *h, const On *on, size_t n, Loft out[4]);
/// Its skins: itself, its band and cords, beads, stones; and its ways.
static void parts(const RHat *h, Skull s, V3s pts, Loft out[4], Stand ways[3]) {
    Mem *m = out[0].m; const HatForm *form = form_of(h->kind);
    float k = (s.fore + s.back) / 0.195f, tilt = tanf(rad(h->tilt.is ? (float)h->tilt.v : form->tilt)), base = s.up * form->sits, ring[3] = {0.f, 0.f, 0.f};
    // Round the head where it sits, not round its ears.
    EACH(V3, q, pts) { V3 p = sub(q, s.at); if (Z(p) > base - Y(p) * tilt - 0.01f * k) { ring[0] = mostf(ring[0], -Y(p)); ring[1] = mostf(ring[1], Y(p)); ring[2] = mostf(ring[2], fabsf(X(p))); } }
    if (leastf(ring[0], ring[1]) < 0.03f * k) { ring[0] = s.fore; ring[1] = s.back; ring[2] = s.side; }
    ring[2] = leastf(ring[2], (ring[0] + ring[1]) * 0.42f);
    s.side = leastf(s.side, ring[2] * 1.06f);
    On on = {.skull = s, .ring = {ring[0], ring[1], ring[2]}, .k = k, .base = base, .slope = tilt, .lean = tanf(rad((float)h->lean))};
    size_t n = most_of(spot(64.f * (float)h->fine) / 4 * 4, 24);
    if (hat_open(h->kind)) {
        if (IS(h->kind, "circlet")) closed(&on, pts);
        float up = metal(h, &on, n, out);
        #define PLACE(a, z) ({ float a_ = (a); at_ring(&on, a_, 1.f, 0.0024f * k + near_ring(&on, a_), z); })
        ways[0] = way_to(PLACE(0.f, up), PLACE(0.f, up + 0.01f), v3(0.f, -1.f, 0.f));
        ways[1] = way_side(&on, PLACE(FPI / 2.f, up));
        ways[2] = way_side(&on, PLACE(-FPI / 2.f, up));
        #undef PLACE
        return;
    }
    #define ANGLE(i) ((float)(i) / (float)n * FTAU)
    // High enough for the head in it.
    float top = s.up - on.base + 0.007f * k, peak = 0.f;
    for (size_t i = 0; i < form->n; i++) peak = mostf(peak, form->line[i][1]);
    peak = mostf(peak, 1.f);
    float tall = mostf(h->tall.is ? (float)h->tall.v : form->tall * k, top / leastf(form->line[form->n - 1][1], peak));
    V3s line = loft_even(m, loft_curve(m, LINE(form->n, i, v3(form->line[i][0], form->line[i][1], 0.f)), 8), most_of(spot(26.f * (float)h->fine), 12));
    float brim = h->brim.is ? (float)h->brim.v : form->brim * k, thick = 0.0028f * k;
    const Body body = {&on, form, line, k, tall, brim}, *b = &body;
    // A ring of places, each where the expression says at its angle `a`.
    #define RING(a, ...) LINE(n, r_, ({ float a = ANGLE(r_); __VA_ARGS__; }))
    Rows rings = {0};
    // Up inside, down its sweatband, out under the brim, round its edge, back over it and up.
    static const float IN[3][2] = {{0.955f, 0.034f}, {0.965f, 0.016f}, {0.968f, 0.001f}};
    for (int i = 0; i < 3; i++) PUSH(m, rings, RING(a, at_ring(&on, a, IN[i][0], 0.f, IN[i][1] * k)));
    if (brim > 0.f) {
        for (int i = 0; i <= 7; i++) { float x = (float)i / 7.f; PUSH(m, rings, RING(a, brim_at(b, a, x, -thick * 0.5f * brim_far(b, a)))); }
        PUSH(m, rings, RING(a, brim_at(b, a, 1.f + thick * 0.45f / brim, 0.f)));
        for (int i = 7; i >= 0; i--) { float x = (float)i / 7.f; PUSH(m, rings, RING(a, brim_at(b, a, x, thick * 0.5f * brim_far(b, a)))); }
    } else PUSH(m, rings, RING(a, at_ring(&on, a, 0.985f, 0.f, -0.0012f * k)));
    float foot = brim > 0.f ? thick : 0.f;
    for (size_t i = 0; i < line.n; i++) if (Y(line.p[i]) * tall >= foot) PUSH(m, rings, RING(a, body_at(b, a, line.p[i], 0.f)));
    loft_rings(&out[0], rings, true, true, PLAIN);
    if (IS(h->kind, "kerchief")) {
        // Tied behind: a knot, and two ends that hang down the nape.
        V3 at = add(body_at(b, FPI, AT(line, 1), 0.f), v3(0.f, 0.006f * k, 0.f));
        loft_rings(&out[0], ROWS(7, i, ({ float v = (float)i / 3.f - 1.f, r = sqrtf(1.f - v * v * 0.86f); flat_bit(m, add(at, v3(0.f, 0.004f * k, 0.012f * k * v)), 0.015f * k * r, 0.010f * k * r, 0.f); })), true, true, PLAIN);
        for (int e = 0; e < 2; e++) {
            float side = e ? -1.f : 1.f, long_ = e ? 0.110f : 0.135f;
            loft_rings(&out[0], ROWS(11, i, ({
                float v = (float)i / 10.f, wide = k * (0.007f + 0.019f * leastf(v * 1.7f, 1.f) - 0.0245f * (mostf(v - 0.6f, 0.f) / 0.4f));
                flat_bit(m, add(at, v3(side * k * (0.006f + 0.030f * v), k * (0.006f + 0.014f * leastf(v * 3.f, 1.f) + 0.005f * sinf(v * 7.f + side)), -long_ * k * v)), wide, 0.0016f * k, side * 0.35f * sinf(v * 5.f));
            })), true, true, PLAIN);
        }
    }
    // ---- its band, and a cord along its edges
    float band = leastf(h->band.is ? (float)h->band.v : form->band * k, tall * 0.8f), t = 0.0016f * k;
    if (band > 0.f) {
        float from = foot + (brim > 0.f ? 0.0005f : -0.0004f); Rows r = {0};
        #define ROUND(z_, out_) ({ float z = (z_), o_ = (out_); PUSH(m, r, RING(a, body_at(b, a, line_up(b, z), o_))); })
        ROUND(from, 0.0002f);
        ROUND(from + 0.0004f, t);
        for (int i = 1; i < 5; i++) ROUND(from + band * (float)i / 5.f, t * 1.25f);
        ROUND(from + band - 0.0006f, t);
        ROUND(from + band, 0.0002f);
        #undef ROUND
        loft_rings(&out[1], r, true, true, PLAIN);
    }
    for (size_t i = 0; i < form->n_cords; i++) { float c = form->cords[i]; cord(&out[1], RING(a, body_at(b, a, line_up(b, c * mostf(tall, 1e-3f)), 0.0004f * k)), 0.0021f * k); }
    if (brim > 0.f && !form->peak) cord(&out[1], RING(a, brim_at(b, a, 1.f, 0.f)), thick * 0.72f);
    if (form->peak) {
        // Its button, and the seams of its six pieces.
        bead(&out[1], add(body_at(b, 0.f, LAST(line), 0.f), v3(0.f, 0.f, 0.001f)), AXIS_Z, 0.006f * k, 10);
        for (int i = 0; i < 6; i++) { float a = (float)i / 6.f * FTAU + 0.f; V3s l = MOVED(p, line, body_at(b, a, p, 0.0003f * k)); BAR(&out[1], l, 6, x, 0.0009f * k); }
    }
    float front = brim == 0.f && tall > band * 2.5f ? foot + band + (tall - band) * 0.3f : foot + band * 0.5f, low = foot + mostf(band, 0.01f * k) * 0.5f;
    #define PLACE(a, z) body_at(b, a, line_up(b, z), t * 1.3f)
    ways[0] = way_to(PLACE(0.f, front), PLACE(0.f, front + 0.012f * k), v3(0.f, -1.f, 0.f));
    ways[1] = way_side(&on, PLACE(FPI / 2.f, low));
    ways[2] = way_side(&on, PLACE(-FPI / 2.f, low));
    #undef PLACE
    // ---- beads hung round it
    if (h->swags > 0) {
        float r = 0.0032f * k, from = mostf(leastf(band + foot + 0.036f * k, tall * 0.8f), 0.03f * k), many = (float)h->swags, one = round_ring(&on) / many, sag = mostf(leastf(one * 0.3f, from - foot - r), r * 2.f);
        for (uint32_t i = 0; i < h->swags; i++) {
            V3s l = LINE(25, j, ({ float x = (float)j / 24.f, a = ((float)i + x) / many * FTAU + FPI / many; body_at(b, a, line_up(b, from - sag * 4.f * x * (1.f - x)), r * 0.8f + 0.0008f * k); }));
            float long_ = -0.f;
            for (size_t j = 1; j < l.n; j++) long_ += len(sub(l.p[j], l.p[j - 1]));
            size_t count = spot(long_ / (r * 2.05f)); V3s at = loft_even(m, l, count + 1);
            for (size_t j = 1; j < at.n; j++) { float big = j == count ? 1.7f : 1.f; V3 p = at.p[j], d = sub(p, s.at); bead(&out[2], p, unit(v3(X(d), Y(d), 0.f)), r * big, big > 1.f ? 12 : 8); }
        }
    }
    #undef RING
    #undef ANGLE
}

/// How high a line of a circlet is, of two that cross and part again, lowest over the brow.
static float wave(float k, float a, float sign) {
    float x = fabsf(atan2f(sinf(a), cosf(a))) / FPI, v = 0.02f * k * sq(mostf(1.f - x * 3.4f, 0.f)), part = 0.0095f * k * mostf(1.f - sq(x * 1.35f), 0.08f);
    return -v * (sign < 0.f ? 1.f : 0.15f) + sign * part * powf(fabsf(cosf(a * 5.f)), 0.8f) + 0.006f * k;
}
/// What is drawn flat, x round to the left and y up and z out, brought onto the head.
static void bent(Loft *to, const Loft *of, const On *on, float a) { float r = round_ring(on) / FTAU; ADD(to, of, p, ({ float b_ = a + X(p) / r; at_ring(on, b_, 1.f, Z(p) + near_ring(on, b_), Y(p)); })); }
static void blade(Loft out[4], const On *on, float a, RHornBlade b) { Loft s = loft_new(out[0].m); thorn_onto(&b, &s); bent(&out[0], &s, on, a); }
static void stone(Loft out[4], const On *on, float a, float up, float size, const char *kind) {
    Loft metal_ = loft_new(out[0].m), gem = loft_new(out[0].m);
    thorn_gem(recipe_words(kind), size, v3(0.f, up, 0.0008f * on->k), &metal_, &gem, 0.8f);
    bent(&out[0], &metal_, on, a);
    bent(&out[3], &gem, on, a);
}
/// A crown or a circlet: a band round the brow with blades that stand on it, or lines that part and meet, and stones. How high its front
/// is to have something on it.
static float metal(const RHat *h, const On *on, size_t n, Loft out[4]) {
    Mem *m = out[0].m; float k = on->k;
    #define RING(a, o_, u_) LINE(n * 2, r_, ({ float a = (float)r_ / (float)(n * 2) * FTAU; at_ring(on, a, 1.f, o_, u_); }))
    if (IS(h->kind, "crown")) {
        uint32_t points = h->points > 0 ? h->points : 8;
        float tall = h->tall.is ? (float)h->tall.v : 0.085f * k, band = withinf(tall * 0.3f, 0.012f * k, 0.05f * k), t = 0.0022f * k, rim = 0.0034f * k;
        // The band, a rolled edge above and below it.
        const float at[12][2] = {{0.f, -0.0012f * k}, {-rim * 0.5f, t}, {-rim * 0.2f, t + rim * 0.6f}, {rim * 0.6f, t + rim * 0.6f}, {rim, t}, {band - rim, t}, {band - rim * 0.6f, t + rim * 0.6f}, {band + rim * 0.2f, t + rim * 0.6f}, {band + rim * 0.5f, t},
            {band, -0.0012f * k}, {band * 0.5f, -0.0014f * k}, {0.f, -0.0012f * k}};
        loft_rings(&out[0], ROWS(12, i, RING(a, at[i][1], at[i][0])), true, true, PLAIN);
        float across = round_ring(on) / (float)points;
        for (uint32_t i = 0; i < points; i++) {
            float a = (float)i / (float)points * FTAU; bool main = i % 2 == 0; float long_ = (tall - band) * (main ? 1.f : 0.66f); D3 stands = {{0., (double)(band - rim), (double)(t * 0.3f)}};
            RHornBlade b = thorn_new(recipe_words(main ? "leaf" : "spike"), (double)long_);
            b.wide = (double)leastf(across * (main ? 0.62f : 0.4f), long_ * 0.6f); b.high = 0.006 * (double)k; b.lift = (D2){{2., 9.}}; b.bend = 0.; b.at = stands; b.fine = h->fine;
            blade(out, on, a, b);
            if (main) for (int e = 0; e < 2; e++) {
                double side = e ? 1. : -1.; RHornBlade c = thorn_new(recipe_words("sickle"), (double)across * 0.42);
                c.turn = 58. * side; c.bend = -50. * side; c.wide = (double)across * 0.16; c.high = 0.0045 * (double)k; c.lift = (D2){{2., 6.}}; c.at = d3(0., stands.c[1], stands.c[2] * 0.6); c.fine = h->fine * 0.8;
                blade(out, on, a, c);
            }
            if (h->gems) stone(out, on, a, band * 0.5f, band * (main ? 0.27f : 0.17f), main ? "oval" : "round");
        }
        return band * 0.5f;
    }
    // A circlet: two fine lines, and stars where they meet.
    for (int e = 0; e < 2; e++) { float sign = e ? 1.f : -1.f; cord(&out[0], RING(a, 0.0014f * k + 0.0006f * k * sign + near_ring(on, a), wave(k, a, sign)), 0.0014f * k); }
    #undef RING
    for (int i = 0; i < 5; i++) {
        // Where they meet: one place in ten round, those in front.
        static const double SIZES[5] = {0.011, 0.016, 0.026, 0.016, 0.011};
        float a = ((float)i - 2.f) * FPI / 5.f, off = a + FPI / 10.f * signum(a), up = i == 2 ? wave(k, 0.f, -1.f) : wave(k, off, 0.f); double size = SIZES[i] * (double)k;
        a = i == 2 ? 0.f : off;
        for (int j = 0; j < 4; j++) {
            RHornBlade b = thorn_new(recipe_words("spike"), size * (j % 2 == 0 ? 1.2 : 0.7));
            b.turn = 90. * (double)j; b.wide = size * 0.36; b.high = 0.0032 * (double)k; b.lift = (D2){{3., 3.}}; b.at = d3(0., (double)up, 0.0014 * (double)k); b.fine = 0.6;
            blade(out, on, a, b);
        }
        if (h->gems && i == 2) stone(out, on, a, up, 0.0042f * k, "round");
    }
    return wave(k, 0.f, -1.f);
}

Why hat_make(Mem *m, const RHat *h, const Skull *s, V3s pts, const Mesh *with, unsigned threads, Mesh *out) {
    Loft all[4]; Stand ways[3];
    for (int i = 0; i < 4; i++) all[i] = loft_new(m);
    parts(h, *s, pts, all, ways);
    if (h->with.is) {
        uint8_t side = h->with.v.b;
        if (side > 2) give_up("a hat has a front and two sides");
        *out = mesh_copy(m, with);
        float back = 0.f, flip = side == 2 ? -1.f : 1.f; Stand f = ways[side];
        if (side) EACH(V3, p, out->at) back = mostf(back, Y(p));
        // A kit for a side is made with its face to -y, hanging; one for the front with its face to z.
        for (size_t i = 0; i < out->at.n; i++) {
            V3 p = out->at.p[i], q = v3(X(p) * flip, Y(p), Z(p));
            if (side) q = v3(X(q), Z(q), back - Y(q));
            out->at.p[i] = add(f.at, add(mul(f.x, X(q)), add(mul(f.up, Y(q)), mul(f.out, Z(q)))));
        }
        if (flip < 0.f) mesh_flip(m, out);
        return NULL;
    }
    if (h->part >= 4) return "no such part";
    if (loft_none(&all[h->part])) return solid_why(m, "a %.*s like this has no %s", (int)h->kind.n, h->kind.p, HAT_PARTS[h->part]);
    *out = loft_mesh(&all[h->part], threads);
    return NULL;
}
