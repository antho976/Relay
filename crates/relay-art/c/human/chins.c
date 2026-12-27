// A heavy head: chins that hang, rolls at the nape, jowls and a brow over the eyes, made of the head's own net. Its rows run from the jaw's
// edge under the chin and down the neck. They are laid along another line, one that goes round lobes hanging one over the other, so that
// each crease is a row of the net and nothing is cut or sewn. Said in the head's centimetres, round an upright line through the neck: a
// turn is 0 in front, pi at the nape. The C of src/rig/human/chins.rs.
#include "human/bust.h"
#include <stdio.h>

#define AXIS 1.2f                                                   // the line it all goes round, how far behind the middle between the ears
#define PI_ 3.14159265358979323846264338327950288f
#define STEP (PI_ / 60.f)
enum { ROUND = 73, DOWN = 161, FINE = 640, LOBES = 4 };             // so many ways round, and places on a line down
typedef struct { float out[ROUND][2]; } Around;                       // out from the line, and up, for each way round
typedef struct { V2 at, r; } Lobe;                                  // cut across: its middle, how far it goes out from there, and how far down
static inline V2 v2(float x, float y) { return (V2){{x, y}}; }
static inline float square(float x) { return x * x; }
static V2 on_lobe(const Lobe *l, float a) { return v2(l->at.c[0] + l->r.c[0] * cosf(a), l->at.c[1] + l->r.c[1] * sinf(a)); }
static bool in_lobe(const Lobe *l, V2 p) { return square((p.c[0] - l->at.c[0]) / l->r.c[0]) + square((p.c[1] - l->at.c[1]) / l->r.c[1]) < 1.f; }

static void row(const char *const *names, size_t many, Words all, V3s on, V2s down) {
    size_t v[8], n = 0;
    float far[8], sum = 0.f;
    for (size_t i = 0; i < many; i++) for (size_t k = 0; k < all.n; k++) if (!strcmp(AT(all, k), names[i])) { v[n++] = k; break; }
    if (n < 2) return;
    for (size_t i = 1; i < n; i++) far[i] = sum += len(sub(AT(on, v[i - 1]), AT(on, v[i])));
    AT(down, v[0]) = v2(0.f, 0.f);
    for (size_t i = 1; i < n; i++) AT(down, v[i]) = v2(0.f, far[i] / sum);
}
V2s chin_rows(Mem *m, Words names, V3s on) {
    V2s down = {0};
    SIZED(m, down, names.n);
    for (size_t i = 0; i < names.n; i++) { const char *n = AT(names, i); AT(down, i) = v2(0.f, !strncmp(n, "Ja", 2) || !strncmp(n, "S14", 3) || n[0] == 'A' ? -0.25f : -0.6f); }
    char text[6][8];
    const char *of[6];
    for (int i = 0; i < 6; i++) of[i] = text[i];
    for (int k = 0; k < 10; k++) { for (int i = 0; i < 6; i++) snprintf(text[i], sizeof text[i], "J%c%d", "bcdefg"[i], k); row(of, 6, names, on, down); }
    for (int k = 0; k < 8; k++) { for (int i = 0; i < 4; i++) snprintf(text[i], sizeof text[i], "S%d%c", 15 + i, "ma234567"[k]); row(of, 4, names, on, down); }
    return down;
}

static float round_it(V3 p, float *out) { float x = fabsf(p.c[0]), y = AXIS - p.c[1]; *out = hypotf(x, y); return atan2f(x, y); }
/// Where the skin is so far down, for each way round.
static Around level(V3s at, Floats down, Tris tris, float to) {
    float sum[ROUND][3] = {{0}};
    for (size_t i = 0; i < tris.n; i++) for (int k = 0; k < 3; k++) {
        uint32_t a = AT(tris, i).v[k], b = AT(tris, i).v[(k + 1) % 3];
        float p = AT(down, a) - to, q = AT(down, b) - to, out;
        if ((p < 0.f) == (q < 0.f)) continue;
        V3 m = lerp(AT(at, a), AT(at, b), p / (p - q));
        float turn = round_it(m, &out), t = turn / PI_ * (float)(ROUND - 1), first = floorf(t);
        for (int one = 0; one < 2; one++) {
            float j = one ? first + 1.f : first, w = 1.f - fabsf(t - j);
            size_t s = place((double)j);
            if (s < ROUND) { sum[s][0] += out * w; sum[s][1] += m.c[2] * w; sum[s][2] += w; }
        }
    }
    Around r = {0};
#define OWN(i, k) (sum[i][k] / sum[i][2])
#define THERE(i) (sum[i][2] > 1e-3f)
    for (int i = 0; i < ROUND; i++) {
        int a = i - 1, b = i;
        while (a >= 0 && !THERE(a)) a--;
        while (b < ROUND && !THERE(b)) b++;
        for (int k = 0; k < 2; k++) {
            if (b == i) r.out[i][k] = OWN(i, k);
            else if (a >= 0 && b < ROUND) { float t = (float)(i - a) / (float)(b - a), p = OWN(a, k), q = OWN(b, k); r.out[i][k] = p + (q - p) * t; }
            else if (a >= 0) r.out[i][k] = OWN(a, k);
            else if (b < ROUND) r.out[i][k] = OWN(b, k);
        }
    }
#undef OWN
#undef THERE
    return r;
}
static Around evened(Around l, int times) {
    for (int t = 0; t < times; t++) {
        Around o;
        for (int i = 0; i < ROUND; i++) for (int k = 0; k < 2; k++) o.out[i][k] = 0.25f * l.out[i ? i - 1 : 0][k] + 0.5f * l.out[i][k] + 0.25f * l.out[i + 1 < ROUND ? i + 1 : i][k];
        l = o;
    }
    return l;
}

typedef struct { V2 at; bool crease; } Stop;
LIST(Stop, Stops);
/// The first place in a rising list of n that is not under x.
static size_t reached(const float *v, size_t n, float x) { size_t a = 0; while (n) { size_t h = n / 2; if (v[a + h] < x) { a += h + 1; n -= h + 1; } else n = h; } return a; }
/// A line from `a` round the outside of lobes one under the other and back in to `b`, its places closest in the creases.
/// soft: 0 it goes straight in to the first, with a crease, 1 it runs over onto it. lies: 0 the last hangs free, 1 it lies on a neck.
static void over(Mem *m, V2 a, const Lobe *lobes, size_t n, V2 b, float soft, float lies, V2 *out) {
    Stops line = {0};
    PUSH(m, line, (Stop){a, false});
    for (size_t i = 0; i < n; i++) {
        const Lobe *l = &lobes[i];
        float from;
        if (i) {
            // Where it comes out from under the one above it.
            from = 0.40f * PI_;
            for (int k = 51; k >= 0; k--) { float t = 0.85f * PI_ - (float)k * STEP; if (in_lobe(&lobes[i - 1], on_lobe(l, t))) { from = t; break; } }
        } else {
            float x = (a.c[0] - l->at.c[0]) / l->r.c[0], y = (a.c[1] - l->at.c[1]) / l->r.c[1], far = hypotf(x, y);
            from = withinf(atan2f(y, x) - soft * acosf(1.f / mostf(far, 1.f)), -0.1f * PI_, 0.75f * PI_);
        }
        // Round under one that hangs and up its inside; one that lies on a neck is left where the way to the end is clear of it.
        float far = -0.80f * PI_;
        for (int k = 0; k < 1000; k++) {
            float t = from - (float)k * STEP;
            if (!(t > -0.80f * PI_)) break;
            if ((b.c[0] - l->at.c[0]) / l->r.c[0] * cosf(t) + (b.c[1] - l->at.c[1]) / l->r.c[1] * sinf(t) >= 1.f) { far = t; break; }
        }
        float end = -0.80f * PI_ + (far + 0.80f * PI_) * lies, t = from;
        for (int k = 0; k < 1000; k++) {
            PUSH(m, line, (Stop){on_lobe(l, t), t == from && (i > 0 || soft < 0.6f)});
            t -= STEP;
            if (i + 1 < n ? in_lobe(&lobes[i + 1], on_lobe(l, t)) || t < -0.45f * PI_ : t < end) break;
        }
    }
    PUSH(m, line, (Stop){b, true});
    // Told out evenly, but for twice as many places by a crease.
    Floats at = {0}, creases = {0};
    PUSH(m, at, 0.f);
    for (size_t i = 1; i < line.n; i++) { V2 p = AT(line, i - 1).at, q = AT(line, i).at; float far = AT(at, i - 1) + hypotf(p.c[0] - q.c[0], p.c[1] - q.c[1]); PUSH(m, at, far); }
    for (size_t i = 0; i < line.n; i++) if (AT(line, i).crease) PUSH(m, creases, AT(at, i));
    float all = mostf(AT(at, at.n - 1), 1e-6f), weigh[FINE + 1] = {0};
    for (int i = 0; i < FINE; i++) {
        float s = ((float)i + 0.5f) / (float)FINE * all, near = 0.f;
        for (size_t c = 0; c < creases.n; c++) near = mostf(near, expf(-square((s - AT(creases, c)) / 0.45f)));
        weigh[i + 1] = weigh[i] + (1.f + 1.6f * near);
    }
    for (int i = 0; i < DOWN; i++) {
        float w = (float)i / (float)(DOWN - 1) * weigh[FINE];
        size_t k = reached(weigh, FINE + 1, w);
        k = k < 1 ? 1 : k > FINE ? FINE : k;
        float s = ((float)k - 1.f + (w - weigh[k - 1]) / (weigh[k] - weigh[k - 1])) / (float)FINE * all;
        size_t j = reached(at.p, at.n, s);
        j = j < 1 ? 1 : j > at.n - 1 ? at.n - 1 : j;
        float t = withinf((s - AT(at, j - 1)) / mostf(AT(at, j) - AT(at, j - 1), 1e-9f), 0.f, 1.f);
        V2 p = AT(line, j - 1).at, q = AT(line, j).at;
        out[i] = v2(p.c[0] + (q.c[0] - p.c[0]) * t, p.c[1] + (q.c[1] - p.c[1]) * t);
    }
}

typedef struct {
    const FleshField *body;
    V3 from;
    float cm;
    bool brief;
    size_t n;
    const V2 *under;
    const Around *last;
    const float *back;
    Lobe (*lobes)[LOBES];
    V2 (*lines)[DOWN];
} Laid;
static float degrees(int i) { return (float)i / (float)(ROUND - 1) * 180.f; }
static float radians(float d) { return d * (PI_ / 180.f); }
static V3 out_at(float turn, V2 p) { return v3(p.c[0] * sinf(turn), AXIS - p.c[0] * cosf(turn), p.c[1]); }
static float off(const Laid *l, V3 p) { return flesh_at(l->body, add(l->from, mul(p, l->cm))) / l->cm; }
static void lay_lines(void *of, size_t a, size_t to) {
    const Laid *l = of;
    for (size_t i = a; i < to; i++) {
        Mem own;
        mem_open(&own);
        float turn = radians(degrees((int)i));
        V2 last = v2(l->last->out[i][0], l->last->out[i][1]);
        Lobe lobes[LOBES];
        memcpy(lobes, l->lobes[i], sizeof lobes);
        // It starts over the first of them, never in it.
        // With a throat it goes down for that; without one it grows smaller, or it would be under the seam.
        for (int k = 0; k < 40 && in_lobe(&lobes[0], l->under[i]); k++) {
            Lobe *o = &lobes[0];
            if (l->brief) { V2 r = v2(o->r.c[0] * 0.95f, o->r.c[1] * 0.95f); o->at = v2(o->at.c[0] + o->r.c[0] - r.c[0], o->at.c[1] - o->r.c[1] + r.c[1]); o->r = r; }
            else o->at.c[1] -= 0.1f;
        }
        over(&own, l->under[i], lobes, l->n, last, 0.35f + 0.65f * easef((degrees((int)i) - 18.f) / 40.f), l->back[i], l->lines[i]);
        mem_close(&own);
        // Clear of the body it hangs before.
        for (int j = 0; j < DOWN; j++) {
            V2 *p = &l->lines[i][j];
            float need = 0.10f * withinf((hypotf(p->c[0] - last.c[0], p->c[1] - last.c[1]) - 0.3f) / 0.8f, 0.f, 1.f);
            for (int k = 0; k < 12; k++) { float d = off(l, out_at(turn, *p)); if (need <= 0.f || d >= need) break; p->c[0] += mostf(need - d, 0.05f); }
        }
    }
}
static size_t folds(const ChinFat *f) { return f->has ? f->folds < 1 ? 1 : f->folds > LOBES ? LOBES : f->folds : 0; }

V3s chin_fatten(Mem *mem, const BustBase *b, V3s given, const FleshField *body, V3 from, float cm, const ChinHeavy *heavy, unsigned threads) {
    Mem own;
    mem_open(&own);
    V3s at = {0}, lean = {0};
    SIZED(mem, at, given.n);
    SIZED(&own, lean, given.n);
    for (size_t i = 0; i < at.n; i++) AT(lean, i) = AT(at, i) = mul(sub(AT(given, i), from), 1.f / cm);
#define MUCH(f) (heavy->f.has ? heavy->f.much : 0.f)
#define SAG(f) (heavy->f.has ? heavy->f.sag : 0.f)
    // ---- what sags of the face: the jaw's edge beside the chin, the cheek before the ear, the brow over the lids
    float jowl = MUCH(jowls), low = SAG(jowls), brow = MUCH(brow), hung = SAG(brow), thick = MUCH(neck);
    for (size_t i = 0; i < at.n && i < b->still.n && i < b->over.n; i++) {
        V3 q = AT(b->still, i), o = AT(b->over, i);
        float lid = o.c[1] >= 5.f ? o.c[1] - 10.f : o.c[1], free = easef((lid - 1.0f) / 1.4f) * easef((o.c[0] - 1.1f) / 1.7f) * (1.f - o.c[2]);
        if (free <= 0.f) continue;
        V3 side = v3(fabsf(q.c[0]), q.c[1], q.c[2]);
        V3 by = bust_pull(side, v3(4.9f, -5.4f, -8.3f), v3(3.2f, 4.4f, 3.5f), v3(0.60f * jowl, -0.30f * jowl, -(0.30f + 0.80f * low) * jowl));
        by = add(by, bust_pull(side, v3(5.6f, -3.0f, -6.4f), v3(2.6f, 4.0f, 3.8f), v3(1.10f * jowl, -0.1f * jowl, -0.4f * low * jowl)));
        by = add(by, bust_pull(side, v3(5.0f, -6.0f, -4.6f), v3(3.0f, 3.8f, 3.4f), v3(0.45f * jowl, -0.35f * jowl, -0.2f * low * jowl)));
        // Under the ear and the skull it swells out to meet the neck.
        by = add(by, bust_pull(side, v3(5.4f, 2.6f, -7.0f), v3(2.8f, 4.2f, 4.2f), v3(1.35f * thick, 0.25f * thick, 0.f)));
        by = add(by, bust_pull(side, v3(2.4f, 6.6f, -6.8f), v3(4.6f, 3.4f, 4.4f), v3(0.45f * thick, 1.25f * thick, 0.f)));
        by = add(by, bust_pull(side, v3(2.7f, -9.0f, 2.5f), v3(4.4f, 3.0f, 1.5f), v3(0.f, -0.36f * brow, -(0.30f + 0.45f * hung) * brow)));
        by = add(by, bust_pull(side, v3(0.f, -9.4f, 2.4f), v3(1.7f, 2.4f, 1.5f), v3(0.f, -0.30f * brow, -0.25f * brow)));
        AT(at, i) = add(AT(at, i), v3(q.c[0] == 0.f ? 0.f : by.c[0] * free, by.c[1] * free, by.c[2] * free));
    }
    // ---- the lobes, and the lines round them. They run all round: what hangs under the chin goes on up behind the jaw and into the rolls
    // at the nape.
    float chin = MUCH(chins), loose = SAG(chins), nape = MUCH(neck), slack = SAG(neck);
#undef MUCH
#undef SAG
    if (chin <= 0.f && nape <= 0.f) goto done;
    Floats two = cage_smooth(&own, &b->nets, b->down.p->c, 2), down = {0};
    SIZED(&own, down, two.n / 2);
    for (size_t i = 0; i < down.n; i++) AT(down, i) = AT(two, i * 2 + 1);
    CageTris cut = cage_tris(&own, &b->nets, at, (CageLevel){.all = BUST_LEVELS});
    Tris tris = {0};
    for (size_t i = 0; i < cut.n; i++) { Tri t = AT(cut, i).t; if (AT(down, t.v[0]) > -0.3f && AT(down, t.v[1]) > -0.3f && AT(down, t.v[2]) > -0.3f) PUSH(&own, tris, t); }
    Around last = level(at, down, tris, 0.985f);
    // What hangs goes by the jaw at large, not by each lump of it.
    Around edge = evened(level(at, down, tris, 0.f), 24), rows[4], under_;
    static const float ROWS[4] = {0.02f, 0.07f, 0.12f, 0.17f};
    for (int i = 0; i < 4; i++) rows[i] = level(at, down, tris, ROWS[i]);
    size_t n = heavy->brief ? 1 : folds(&heavy->chins) > folds(&heavy->neck) ? folds(&heavy->chins) : folds(&heavy->neck);
    float back[ROUND], share_[ROUND], first[ROUND];
    V2 under[ROUND];
    for (int i = 0; i < ROUND; i++) {
        float deg = degrees(i), b_ = easef((deg - 62.f) / 50.f);
        // Under a jaw that hangs before its shoulders there is no throat for a lobe to hang down: they lie between jaw and seam all round.
        back[i] = heavy->brief ? 1.f : easef((deg - 40.f) / 62.f);
        // A roll at the nape needs a nape: one whose skull lies on its shoulders has no room for any, and what hangs there folds back over the seam.
        float room = easef((edge.out[i][1] - last.out[i][1] - 1.8f) / 2.2f);
        share_[i] = (chin > 0.f ? (1.f - b_) * (heavy->brief ? room : 1.f) : 0.f) + (nape > 0.f && !heavy->brief ? b_ * room : 0.f);
        // A scanned head has the full cheeks and throat of heavy people already: half as much is laid on it.
        if (b->has_chains) share_[i] = 0.5f * share_[i];
        first[i] = 0.17f - 0.15f * easef((deg - 18.f) / 40.f);
        float x = (first[i] - 0.02f) / 0.05f;
        size_t a = place((double)x);
        a = a < 2 ? a : 2;
        for (int k = 0; k < 2; k++) under_.out[i][k] = rows[a].out[i][k] + (rows[a + 1].out[i][k] - rows[a].out[i][k]) * (x - (float)a);
    }
    under_ = evened(under_, 6);
    for (int i = 0; i < ROUND; i++) under[i] = v2(under_.out[i][0], under_.out[i][1]);
    Laid laid = {.body = body, .from = from, .cm = cm, .brief = heavy->brief, .n = n, .under = under, .last = &last, .back = back};
    float step = (2.1f + (1.0f + 1.1f * loose) * chin) * 0.9f;
    Lobe lobes[ROUND][LOBES] = {0};
    for (int i = 0; i < ROUND; i++) for (size_t j = 0; j < n; j++) {
        const float *a = edge.out[i], *z_ = last.out[i];
        float m = (float)(j + 1), deg = degrees(i), r = 1.25f + 0.50f * chin + 0.35f * (float)j;
        float tip = a[1] - 0.7f - step * m, out = a[0] - 1.6f + 1.5f * easef((deg - 12.f) / 40.f) + (m - 1.f) * (0.5f + 0.9f * chin), z = tip + r * 1.2f, on = 0.f;
        // On the chest where it reaches that far down, with all of its thickness: how far out the body goes there, no farther than is asked.
        if (z - 0.5f * r < z_[1]) {
            float x = 0.f, most_ = out + 3.5f, up = z - 0.5f * r;
            while (x < most_ && off(&laid, out_at(radians(deg), v2(x, up))) < 0.f) x += 0.25f;
            on = x + 1.1f * r;
        }
        Lobe front = {v2(mostf(out, on) - r, z), v2(r, r * 1.2f)};
        float t = m / (float)n, high = mostf(a[1] - z_[1], 1.f), g = nape > 0.f ? nape : 0.4f * chin;
        // Down a neck that widens most by the shoulders: the first is no farther out than it is down.
        V2 rs = v2(0.9f * high / (float)n, 0.60f * high / (float)n);
        float outer = a[0] + (z_[0] - a[0]) * powf(t - 0.5f / (float)n, 1.5f) + 0.15f + 0.45f * g;
        // It ends over the seam: from under it the rows would have to come up again, and show their backs.
        Lobe side = {v2(outer - rs.c[0], mostf(a[1] - high * (t - 0.5f / (float)n) - 0.35f * slack * g, z_[1] + rs.c[1] + 0.35f)), rs};
        for (int k = 0; k < 2; k++) {
            lobes[i][j].at.c[k] = front.at.c[k] + (side.at.c[k] - front.at.c[k]) * back[i];
            lobes[i][j].r.c[k] = front.r.c[k] + (side.r.c[k] - front.r.c[k]) * back[i];
        }
    }
    for (int time = 0; time < 8; time++) {
        Lobe was[ROUND][LOBES];
        memcpy(was, lobes, sizeof was);
        for (int i = 0; i < ROUND; i++) for (size_t j = 0; j < n; j++) {
            const Lobe *a = &was[i ? i - 1 : 0][j], *c = &was[i + 1 < ROUND ? i + 1 : i][j], *m = &was[i][j];
            for (int k = 0; k < 2; k++) {
                lobes[i][j].at.c[k] = 0.25f * a->at.c[k] + 0.5f * m->at.c[k] + 0.25f * c->at.c[k];
                lobes[i][j].r.c[k] = 0.25f * a->r.c[k] + 0.5f * m->r.c[k] + 0.25f * c->r.c[k];
            }
        }
    }
    V2s all = {0}, was = {0};
    SIZED(&own, all, ROUND * DOWN);
    SIZED(&own, was, ROUND * DOWN);
    laid.lobes = lobes;
    laid.lines = (V2 (*)[DOWN])(void *)all.p;
    share(ROUND, 1, threads, lay_lines, &laid);
    for (int time = 0; time < 6; time++) {
        memcpy(was.p, all.p, all.n * sizeof *all.p);
        for (size_t i = 0; i < ROUND; i++) for (size_t j = 1; j < DOWN - 1; j++) {
            V2 a = AT(was, (i ? i - 1 : 0) * DOWN + j), m = AT(was, i * DOWN + j), c = AT(was, (i + 1 < ROUND ? i + 1 : i) * DOWN + j);
            for (int k = 0; k < 2; k++) AT(all, i * DOWN + j).c[k] = 0.25f * a.c[k] + 0.5f * m.c[k] + 0.25f * c.c[k];
        }
    }
    // Each point keeps its way round from before the jowls hung over it, and goes over to its line within the first tenth.
    for (size_t p_ = 0; p_ < at.n && p_ < down.n; p_++) {
        if (AT(down, p_) <= 0.f) continue;
        float far, turn = round_it(AT(lean, p_), &far), i = turn / PI_ * (float)(ROUND - 1);
        size_t a = place((double)i);
        a = a < ROUND - 2 ? a : ROUND - 2;
        float s = i - (float)a, start = first[a] * (1.f - s) + first[a + 1] * s, v = (AT(down, p_) - start) / (0.985f - start);
        if (v <= 0.f || v >= 1.f) continue;
        float j = v * (float)(DOWN - 1);
        size_t c = place((double)j);
        c = c < DOWN - 2 ? c : DOWN - 2;
        float t = j - (float)c;
        V2 on;
        for (int k = 0; k < 2; k++) {
            on.c[k] = (AT(all, a * DOWN + c).c[k] * (1.f - t) + AT(all, a * DOWN + c + 1).c[k] * t) * (1.f - s)
                + (AT(all, (a + 1) * DOWN + c).c[k] * (1.f - t) + AT(all, (a + 1) * DOWN + c + 1).c[k] * t) * s;
        }
        V3 *p = &AT(at, p_), q = lerp(*p, out_at(turn, on), (share_[a] * (1.f - s) + share_[a + 1] * s) * easef(v / 0.1f));
        *p = v3(p->c[0] == 0.f ? 0.f : mostf(q.c[0], 1e-4f), q.c[1], q.c[2]);
    }
done:
    for (size_t i = 0; i < at.n; i++) AT(at, i) = add(from, mul(AT(at, i), cm));
    mem_close(&own);
    return at;
}
