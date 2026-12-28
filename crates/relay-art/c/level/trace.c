// src/review/trace.rs in C, what of it needs no figure.
#include "ask/look.h"
#include "level/trace.h"

/// A number that orders doubles as the Rust's `total_cmp`.
static int64_t order(double x) { int64_t b; memcpy(&b, &x, 8); return b ^ (int64_t)((uint64_t)(b >> 63) >> 1); }

void level_aim_ways(const LevelAim *a, double o[3][3]) {
    const double t = a->c[3] * (M_PI / 180.), p = a->c[4] * (M_PI / 180.), st = sin(t), ct = cos(t), sp = sin(p), cp = cos(p);
    const double all[3][3] = {{ct, st, 0.}, {-st * sp, ct * sp, cp}, {st * cp, -ct * cp, sp}};
    memcpy(o, all, sizeof all);
}
static double along(const double q[3], const double v[3]) { return q[0] * v[0] + q[1] * v[1] + q[2] * v[2]; }
void level_aim_seen(const LevelAim *a, double across, V3 p, double out[2]) {
    double w[3][3], q[3];
    level_aim_ways(a, w);
    for (int k = 0; k < 3; k++) q[k] = (double)p.c[k] - a->c[k];
    const double half = 18. / exp(a->c[5]) / most(across, 1.), z = most(-along(q, w[2]), 1e-3);
    out[0] = across / 2. + along(q, w[0]) / z / half / 2.;
    out[1] = 0.5 - along(q, w[1]) / z / half / 2.;
}

/// What is wrong with a camera: each pin's way off, and a lens far from what people use; two numbers more than there are of the pins.
static void faults(const LevelAim *a, double across, const LevelPins *pins, const double *lens, double *o) {
    for (size_t i = 0; i < pins->n; i++) {
        double s[2];
        level_aim_seen(a, across, pins->p[i].at, s);
        for (int k = 0; k < 2; k++) o[i * 2 + (size_t)k] = s[k] - pins->p[i].seen[k];
    }
    o[pins->n * 2] = lens ? (a->c[5] - log(*lens)) * 10. : (a->c[5] - log(85.)) * 0.012;
    // Few pictures are drawn from far under or over.
    o[pins->n * 2 + 1] = a->c[4] / 90. * 0.02;
}
static double sum(const double *v, size_t n) { double s = -0.; for (size_t i = 0; i < n; i++) s += v[i] * v[i]; return s; }

/// Six unknowns out of six lines.
static bool solved(double m[6][7], double out[6]) {
    for (int i = 0; i < 6; i++) {
        int p = i;
        for (int k = i + 1; k < 6; k++) if (order(fabs(m[k][i])) >= order(fabs(m[p][i]))) p = k;
        double was[7];
        memcpy(was, m[i], sizeof was);
        memmove(m[i], m[p], sizeof was);
        memcpy(m[p], was, sizeof was);
        if (fabs(m[i][i]) < 1e-18) return false;
        for (int j = 0; j < 6; j++) {
            if (j == i) continue;
            const double k = m[j][i] / m[i][i];
            for (int c = i; c < 7; c++) m[j][c] -= m[i][c] * k;
        }
    }
    for (int i = 0; i < 6; i++) out[i] = m[i][6] / m[i][i];
    return true;
}
/// From one way round on, by Levenberg and Marquardt. now, other, slope: room for the wrongs of one camera, of another and of six.
static LevelAim from_turn(const LevelPins *pins, double across, const double *lens, double turn, V3 mid, double tall, const double centre[2], double *now, double *other, double *slope, double *off) {
    const size_t n = pins->n * 2 + 2;
    const double f = log(lens ? *lens : 85.), half = 18. / exp(f) / most(across, 1.), far = tall / (2. * half);
    LevelAim a = {{0., 0., 0., turn, 0., f}};
    double w[3][3];
    level_aim_ways(&a, w);
    // Put so that the middle of the pins is seen where it is.
    const double dx = (centre[0] - across / 2.) * 2. * half * far, dy = (0.5 - centre[1]) * 2. * half * far;
    for (int k = 0; k < 3; k++) a.c[k] = (double)mid.c[k] + w[2][k] * far - w[0][k] * dx - w[1][k] * dy;
    faults(&a, across, pins, lens, now);
    double damp = 1e-3, best = sum(now, n);
    const double step[6] = {far * 1e-4, far * 1e-4, far * 1e-4, 1e-2, 1e-2, 1e-4};
    for (int turns = 0; turns < 120; turns++) {
        faults(&a, across, pins, lens, now);
        for (int k = 0; k < 6; k++) {
            LevelAim b = a;
            b.c[k] += step[k];
            faults(&b, across, pins, lens, other);
            for (size_t i = 0; i < n; i++) slope[(size_t)k * n + i] = (other[i] - now[i]) / step[k];
        }
        double m[6][7], d[6];
        for (size_t i = 0; i < 6; i++) {
            for (size_t j = 0; j < 6; j++) { double s = -0.; for (size_t k = 0; k < n; k++) s += slope[i * n + k] * slope[j * n + k]; m[i][j] = s; }
            double s = -0.;
            for (size_t k = 0; k < n; k++) s += slope[i * n + k] * now[k];
            m[i][6] = -s;
            m[i][i] = m[i][i] * (1. + damp) + 1e-12;
        }
        if (!solved(m, d)) { damp *= 10.; continue; }
        LevelAim b;
        for (int k = 0; k < 6; k++) b.c[k] = a.c[k] + d[k];
        double e = 0x1.fffffffffffffp+1023;
        if (b.c[5] >= log(8.) && b.c[5] < log(2000.) && fabs(b.c[4]) < 89.) { faults(&b, across, pins, lens, other); e = sum(other, n); }
        if (e < best) {
            const bool done = best - e < 1e-12;
            a = b;
            best = e;
            damp = most(damp / 4., 1e-9);
            if (done) break;
        } else if ((damp *= 6.) > 1e9) break;
    }
    *off = best;
    return a;
}
LevelAim level_aimed(const LevelPins *pins, double across, const double *lens, const double *turn, double *off) {
    if (!pins->n) give_up("a camera from no pins");
    Mem own;
    mem_open(&own);
    size_t cap = 0;
    const size_t n = pins->n * 2 + 2;
    double *room = mem_grow(&own, NULL, &cap, n * 8, sizeof *room);
    V3 all = v3(0.f, 0.f, 0.f);
    double z[2] = {0x1.fffffffffffffp+1023, -0x1.fffffffffffffp+1023}, y[2] = {z[0], z[1]}, centre[2] = {-0., -0.};
    for (size_t i = 0; i < pins->n; i++) {
        const LevelPin *p = &pins->p[i];
        all = add(all, p->at);
        z[0] = least(z[0], (double)p->at.c[2]); z[1] = most(z[1], (double)p->at.c[2]);
        y[0] = least(y[0], p->seen[1]); y[1] = most(y[1], p->seen[1]);
        for (int k = 0; k < 2; k++) centre[k] += p->seen[k];
    }
    for (int k = 0; k < 2; k++) centre[k] /= (double)pins->n;
    const V3 mid = mul(all, 1.f / (float)pins->n);
    const double tall = within((z[1] - z[0]) / most(y[1] - y[0], 1e-3), 0.02, 500.);
    LevelAim best = {0};
    for (int k = -4; k <= 4; k++) {
        double e;
        const LevelAim a = from_turn(pins, across, lens, turn ? *turn : (double)k * 20., mid, tall, centre, room, room + n, room + n * 2, &e);
        if (k == -4 || order(e) < order(*off)) { best = a; *off = e; }
        if (turn) break;
    }
    mem_close(&own);
    return best;
}

static float to_mm(double x) { return (float)(round(x * 1e3) / 1e3); }
const char *level_found(Mem *m, const LevelPins *pins, const float size[2], const double *lens, const double *turn, V3 root, LevelFound *out) {
    const double across = (double)(size[0] / size[1]);
    if (pins->n < 4) return "say where the camera is, or four joints or more in the picture: joints={\"head\": [x, y], \"upperarm_l\": .., \"hand_r\": .., \"thigh_l\": ..}; \"head+0,0,.2\" is a place off one";
    double lo[2] = {0x1.fffffffffffffp+1023, 0x1.fffffffffffffp+1023}, hi[2] = {-lo[0], -lo[0]};
    for (size_t i = 0; i < pins->n; i++) for (int k = 0; k < 2; k++) { lo[k] = least(lo[k], pins->p[i].seen[k]); hi[k] = most(hi[k], pins->p[i].seen[k]); }
    if (most(hi[0] - lo[0], hi[1] - lo[1]) < 0.03) return "the joints are all in one spot of the picture: their places are its pixels, or shares of it from 0 to 1, all in the same of the two";
    double e;
    const LevelAim a = level_aimed(pins, across, lens, turn, &e);
    size_t cap = 0;
    out->off = mem_grow(m, NULL, &cap, pins->n, sizeof *out->off);
    for (size_t i = 0; i < pins->n; i++) {
        double s[2];
        level_aim_seen(&a, across, pins->p[i].at, s);
        for (int k = 0; k < 2; k++) out->off[i][k] = round((s[k] - pins->p[i].seen[k]) * (double)size[1]);
    }
    double w[3][3], far = -0.;
    level_aim_ways(&a, w);
    for (int k = 0; k < 3; k++) far += ((double)root.c[k] - a.c[k]) * w[2][k];
    far = -far;
    for (int k = 0; k < 3; k++) { out->from.c[k] = to_mm(a.c[k]); out->to.c[k] = to_mm(a.c[k] - w[2][k] * far); }
    out->lens = (float)round(exp(a.c[5]) * 10.) / 10.f;
    return NULL;
}

const char *level_line(Mem *m, const Json *said, const char *name, LevelSpots *out) {
    const char *bad = ask_say(m, "line %s is places on the picture, [[x, y], [x, y, \"!\"], ...]: \"!\" where it has a corner", name);
    *out = (LevelSpots){0};
    if (said->kind != JSON_LIST || !said->n) return bad;
    for (size_t i = 0; i < said->n; i++) {
        const Json *p = &said->list[i];
        if (p->kind != JSON_LIST || (p->n != 2 && p->n != 3)) return bad;
        LevelSpot s = {.own = true};
        for (int k = 0; k < 2; k++) {
            double x;
            if (!json_f64(&p->list[k], &x) || !(fabs(x) < 1e5)) return bad;
            s.at[k] = (float)x;
        }
        if (p->n == 3) {
            const Json *c = &p->list[2];
            uint64_t one;
            s.corner = json_is(c, "!") || c->kind == JSON_TRUE || (json_u64(c, &one) && one == 1);
        }
        PUSH(m, *out, s);
    }
    return NULL;
}
LevelSpots level_eased(Mem *m, const LevelSpots *line, float step) {
    LevelSpots out = {0};
    if (!line->n) return out;
    const LevelSpot *p = line->p;
    PUSH(m, out, (LevelSpot){{p[0].at[0], p[0].at[1]}, true, p[0].corner});
    for (size_t i = 0; i + 1 < line->n; i++) {
        const float *b = p[i].at, *c = p[i + 1].at;
        // Past a corner, and past an end, a line goes on as it was.
        const bool from = !i || p[i].corner, to = i + 2 == line->n || p[i + 1].corner;
        const float a[2] = {from ? 2.f * b[0] - c[0] : p[i - 1].at[0], from ? 2.f * b[1] - c[1] : p[i - 1].at[1]};
        const float d[2] = {to ? 2.f * c[0] - b[0] : p[i + 2].at[0], to ? 2.f * c[1] - b[1] : p[i + 2].at[1]};
        const size_t n = (size_t)place((double)mostf(ceilf(hypotf(c[0] - b[0], c[1] - b[1]) / step), 1.f));
        for (size_t k = 1; k <= n; k++) {
            const float t = (float)k / (float)n;
            LevelSpot q = {.own = k == n, .corner = k == n && p[i + 1].corner};
            for (int j = 0; j < 2; j++) q.at[j] = 0.5f * (2.f * b[j] + (c[j] - a[j]) * t + (2.f * a[j] - 5.f * b[j] + 4.f * c[j] - d[j]) * t * t + (3.f * b[j] - a[j] - 3.f * c[j] + d[j]) * t * t * t);
            PUSH(m, out, q);
        }
    }
    return out;
}
void level_draw(uint8_t *px, size_t w, size_t h, size_t left, size_t all, const float a[2], const float b[2], const uint8_t color[3]) {
    const size_t n = (size_t)place((double)mostf(ceilf(hypotf(b[0] - a[0], b[1] - a[1])), 1.f)) * 2;
    static const float MORE[3][2] = {{0.f, 0.f}, {1.f, 0.f}, {0.f, 1.f}};
    for (size_t k = 0; k <= n; k++) {
        const float t = (float)k / (float)n, x = roundf(a[0] + (b[0] - a[0]) * t), y = roundf(a[1] + (b[1] - a[1]) * t);
        for (int i = 0; i < 3; i++) {
            const float u = x + MORE[i][0], v = y + MORE[i][1];
            if (u >= 0.f && v >= 0.f && u < (float)w && v < (float)h) memcpy(px + ((size_t)v * all + left + (size_t)u) * 4, color, 3);
        }
    }
}
