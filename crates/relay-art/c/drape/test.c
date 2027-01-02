// A maker's mesh as cloth, lines drawn taut and rays, asked for in words as a maker asks, with files made here.
//   Where it says <i>, the one of them that is asked for: all in one took up to twenty minutes under the checkers.
//   test falls        open, closed, sewn, corded, pinned, finer and thick: what comes back is what went in but for where it lies, the same on one thread and on seven
//   test held <i>     more cloth than there is room for, softly held where it lies: it folds, keeps its form, and has the same folds of few points as of many
//   test sleeve <i>   a sleeve over a bent arm, longer than that and wider: folded inside the bend, near its arm everywhere, and nothing is wrong
//   test gathers <i>  a tube, a ruffle and a skirt cut wider than what they are pinned to: they settle in folds and nothing is wrong; what cannot be is told by its cause
//   test layers <i>   a cloak with its hood laid back, three layers of cloth, a thin one and a thick one, and one laid through itself: no edge of what comes back goes through it, counted here
//   test poles <i>    an awning on poles it was laid through, tied at single points within them; one hung by its edge from a rope; a blanket over boughs: no edge goes through, the ties hold;
//                     and one cut too short between two ties: it says which two, how far apart and how long it was cut
//   test hauled       a sheet over a yard, a corner of it hauled to a place, ties closed round it, gravity aside, and laid through the yard: it comes out so and only what is wrong is told
//   test corners <i>  a flat sheet, its quads cut the one way (0) or the other (1), each corner and points of its rim hauled up: each comes to its place and nothing is told
//   test refused      each thing that cannot be done is told in the words that say what to do
//   test taut         a line round a ball is as long as it has to be, and rays meet the ball where it is
//   test spoilt <n>   n files and asks with some of their bytes others: each is answered or refused
// run: falls
// run: held 0
// run: held 1
// run: held 2
// run: held 3
// run: stuffs
// run: sleeve 0
// run: sleeve 1
// run: sleeve 2
// run: sleeve 3
// run: gathers 0
// run: gathers 1
// run: gathers 2
// run: gathers 3
// run: gathers 4
// run: gathers 5
// run: gathers 6
// run: pleats 0
// run: pleats 1
// run: pleats 2
// run: pleats 3
// run: pleats 4
// run: pleats 5
// run: pleats 6
// run: layers 0
// run: layers 1
// run: layers 2
// run: layers 3
// run: layers 4
// run: poles 0
// run: poles 1
// run: poles 2
// run: poles 3
// run: hauled 0
// run: hauled 1
// run: hauled 2
// run: hauled 3
// run: hauled 4
// run: hauled 5
// run: corners 0
// run: corners 1
// run: refused
// run: taut
// run: spoilt 75
// run: spoilt 150 75
// threads: falls
// threads: held 0
// threads: held 1
// threads: held 2
// threads: held 3
// threads: sleeve 1
// threads: gathers 0
// threads: gathers 1
// threads: gathers 2
// threads: gathers 3
// threads: gathers 4
// threads: gathers 5
// threads: gathers 6
// threads: pleats 0
// threads: pleats 1
// threads: pleats 2
// threads: pleats 3
// threads: pleats 4
// threads: pleats 5
// threads: pleats 6
// threads: layers 0
// threads: layers 1
// threads: layers 2
// threads: layers 3
// threads: layers 4
// threads: poles 0
// threads: poles 1
// threads: poles 2
// threads: poles 3
// threads: corners 2
// threads: hauled 0
// threads: hauled 1
// threads: hauled 2
// threads: hauled 3
// threads: hauled 4
// threads: hauled 5
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "drape/ask.h"
#include "drape/in.h"
#include "model/npz.h"

typedef struct { const char *name; Bytes b; } Kept;
LIST(Kept, Kepts);
typedef struct { Mem m; Kepts files; } Shelf1;
static const char *reads(void *of, Mem *m, const char *path, Bytes *out) {
    const Shelf1 *s = of;
    (void)m;
    for (size_t i = 0; i < s->files.n; i++) if (!strcmp(AT(s->files, i).name, path)) { *out = AT(s->files, i).b; return NULL; }
    return "there is no such file";
}
static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }

typedef struct { V3s at; Tris tris; V2s uvs; Floats press, slack, hold, crease, ties; V3s haul_to; Ids haul, pin, cords; Edges seams; V2s rest; bool corners; float pair[2]; } Rag;
static Rag sheet(Mem *m, uint32_t n, float wide_, float high) {
    Rag r = {0};
    for (uint32_t i = 0; i < n; i++) for (uint32_t j = 0; j < n; j++) {
        const float x = (float)i / (float)(n - 1), y = (float)j / (float)(n - 1);
        PUSH(m, r.at, v3((x - 0.5f) * wide_, (y - 0.5f) * wide_, high));
        PUSH(m, r.uvs, ((V2){{x, y}}));
        if (!i || !j) continue;
        const uint32_t v = i * n + j;
        PUSH(m, r.tris, (Tri){{v - n - 1, v - 1, v}});
        PUSH(m, r.tris, (Tri){{v - n - 1, v, v - n}});
    }
    return r;
}
/// A ball, its first and last columns in one place: the seam of its picture. From `from` down: open at the top.
static Rag ball(Mem *m, uint32_t n, float r, float high, uint32_t from) {
    Rag o = {0};
    for (uint32_t i = from; i <= n; i++) for (uint32_t j = 0; j <= 2 * n; j++) {
        const float a = (float)M_PI * (float)i / (float)n, b = (float)M_PI * (float)(j % (2 * n)) / (float)n, s = i % n ? sinf(a) : 0.f;
        PUSH(m, o.at, v3(r * s * cosf(b), r * s * sinf(b), high + r * cosf(a)));
        PUSH(m, o.uvs, ((V2){{(float)j / (float)(2 * n), (float)i / (float)n}}));
        if (i == from || !j) continue;
        const uint32_t w = 2 * n + 1, v = (i - from) * w + j;
        if (i > 1) PUSH(m, o.tris, (Tri){{v - w - 1, v - 1, v - w}});
        if (i < n) PUSH(m, o.tris, (Tri){{v - w, v - 1, v}});
    }
    return o;
}
static void keep(Shelf1 *s, const char *name, const Rag *r) {
    ImportArray a[16] = {
        {.name = "v", .p = (const uint8_t *)r->at.p, .rows = r->at.n, .deep = 1, .each = 3, .kind = 'f', .size = 4}, {.name = "f", .p = (const uint8_t *)r->tris.p, .rows = r->tris.n, .deep = 1, .each = 3, .kind = 'u', .size = 4},
        {.name = "uv", .p = (const uint8_t *)r->uvs.p, .rows = r->uvs.n, .deep = 1, .each = 2, .kind = 'f', .size = 4}};
    size_t n = 3;
    if (r->press.n) a[n++] = (ImportArray){.name = "press", .p = (const uint8_t *)r->press.p, .rows = r->press.n, .deep = 1, .each = 1, .kind = 'f', .size = 4};
    if (r->slack.n) a[n++] = (ImportArray){.name = "slack", .p = (const uint8_t *)r->slack.p, .rows = r->slack.n, .deep = 1, .each = 1, .kind = 'f', .size = 4};
    if (r->pair[0] != 0.f) a[n++] = (ImportArray){.name = "slack", .p = (const uint8_t *)r->pair, .rows = 2, .deep = 1, .each = 1, .kind = 'f', .size = 4};
    if (r->hold.n) a[n++] = (ImportArray){.name = "hold", .p = (const uint8_t *)r->hold.p, .rows = r->hold.n, .deep = 1, .each = 1, .kind = 'f', .size = 4};
    if (r->crease.n) a[n++] = (ImportArray){.name = "crease", .p = (const uint8_t *)r->crease.p, .rows = r->crease.n, .deep = 1, .each = 1, .kind = 'f', .size = 4};
    if (r->pin.n) a[n++] = (ImportArray){.name = "pin", .p = (const uint8_t *)r->pin.p, .rows = r->pin.n, .deep = 1, .each = 1, .kind = 'u', .size = 4};
    if (r->ties.n) a[n++] = (ImportArray){.name = "ties", .p = (const uint8_t *)r->ties.p, .rows = r->ties.n / 9, .deep = 1, .each = 9, .kind = 'f', .size = 4};
    if (r->haul.n) a[n++] = (ImportArray){.name = "haul", .p = (const uint8_t *)r->haul.p, .rows = r->haul.n, .deep = 1, .each = 1, .kind = 'u', .size = 4};
    if (r->haul_to.n) a[n++] = (ImportArray){.name = "haul_to", .p = (const uint8_t *)r->haul_to.p, .rows = r->haul_to.n, .deep = 1, .each = 3, .kind = 'f', .size = 4};
    if (r->cords.n) a[n++] = (ImportArray){.name = "cords", .p = (const uint8_t *)r->cords.p, .rows = r->cords.n, .deep = 1, .each = 1, .kind = 'i', .size = 4};
    if (r->seams.n) a[n++] = (ImportArray){.name = "seams", .p = (const uint8_t *)r->seams.p, .rows = r->seams.n, .deep = 1, .each = 2, .kind = 'u', .size = 4};
    if (r->rest.n) a[n++] = (ImportArray){.name = "rest", .p = (const uint8_t *)r->rest.p, .rows = r->corners ? r->tris.n : r->at.n, .deep = r->corners ? 3 : 1, .each = 2, .kind = 'f', .size = 4};
    PUSH(&s->m, s->files, ((Kept){name, import_npz_of(&s->m, a, n)}));
}
/// A sheet that stands, with a tenth more cloth than that, fast above and below and softly held between.
static Rag loose(Mem *m, uint32_t n, float hold) {
    Rag r = sheet(m, n, 0.4f, 0.f);
    for (size_t i = 0; i < r.at.n; i++) {
        const float y = AT(r.at, i).c[1];
        AT(r.at, i) = v3(AT(r.at, i).c[0], 0.f, y);
        PUSH(m, r.slack, 0.1f);
        PUSH(m, r.hold, fabsf(y) > 0.189f ? 1.f : hold);
    }
    return r;
}
/// Wrapped round a neck and past its own beginning, the end laid slantwise through it.
static Rag lapped(Mem *m, float hold, float deep) {
    enum { ROUND = 84, HIGH = 24 };
    Rag r = {0};
    for (uint32_t i = 0; i < ROUND; i++) for (uint32_t j = 0; j < HIGH; j++) {
        const float a = ((float)i / (float)(ROUND - 1) * 2.f - 1.f) * 190.f, y = (float)j / (float)(HIGH - 1), end = mostf((fabsf(a) - 165.f) / 25.f, 0.f);
        const float far = 0.07f + deep * (a < 0.f ? -end : end) * (y * 2.f - 1.f), b = a * (float)M_PI / 180.f;
        PUSH(m, r.at, v3(far * cosf(b), far * sinf(b), y * 0.1f));
        PUSH(m, r.uvs, ((V2){{(float)i / (float)(ROUND - 1), y}}));
        PUSH(m, r.slack, 0.2f);
        PUSH(m, r.hold, y > 0.95f ? 1.f : hold);
        if (!i || !j) continue;
        const uint32_t v = i * HIGH + j;
        PUSH(m, r.tris, (Tri){{v - HIGH - 1, v - 1, v}});
        PUSH(m, r.tris, (Tri){{v - HIGH - 1, v, v - HIGH}});
    }
    return r;
}
/// Cloth laid between two rings about the X axis, or hung from the first about the Z axis, its closing seam shut: cut `wide_` round and `high` long.
/// `once`: that seam is one row of points, and only the corners know its two places in the pattern; `both`: pinned by its two ends.
static Rag rings(Mem *m, float from, float to, float along, float wide_, float high, bool up, bool once, bool both, float press) {
    Rag r = {.corners = once};
    const uint32_t round_ = (uint32_t)(wide_ / 0.008f), far = (uint32_t)(high / 0.008f), w = far + 1;
    for (uint32_t i = 0; i <= round_ - once; i++) for (uint32_t j = 0; j <= far; j++) {
        const float a = 6.2831853f * (float)(i % round_) / (float)round_, t = (float)j / (float)far, o = from + (to - from) * t;
        PUSH(m, r.at, up ? v3(o * cosf(a), o * sinf(a), -along * t) : v3(along * t, o * cosf(a), o * sinf(a)));
        PUSH(m, r.uvs, ((V2){{(float)i / (float)round_, t}}));
        if (!once) PUSH(m, r.rest, ((V2){{wide_ * (float)i / (float)round_, high * t}}));
        if (press > 0.f) PUSH(m, r.press, press);
        if (!j || (both && j == far)) PUSH(m, r.pin, (uint32_t)r.at.n - 1);
    }
    for (uint32_t i = 0; i < round_; i++) for (uint32_t j = 0; j < far; j++) {
        const uint32_t of[4][2] = {{i, j}, {i + 1, j}, {i + 1, j + 1}, {i, j + 1}}, two[2][3] = {{0, 1, 2}, {0, 2, 3}};
        for (int k = 0; k < 2; k++) {
            Tri v;
            for (int c = 0; c < 3; c++) {
                const uint32_t *q = of[two[k][up ? 2 - c : c]];
                v.v[c] = (once ? q[0] % round_ : q[0]) * w + q[1];
                if (once) PUSH(m, r.rest, ((V2){{wide_ * (float)q[0] / (float)round_, high * (float)q[1] / (float)far}}));
            }
            PUSH(m, r.tris, v);
        }
    }
    return r;
}
static void filled(Shelf1 *s) {
    mem_open(&s->m);
    s->files = (Kepts){0};
    Mem *m = &s->m;
    const Rag b = ball(m, 12, 0.2f, 0.f, 0), cup = ball(m, 12, 0.2f, 0.f, 3), rag = sheet(m, 25, 0.8f, 0.25f);
    keep(s, "ball.npz", &b);
    keep(s, "cup.npz", &cup);
    keep(s, "rag.npz", &rag);
    Rag pair = rag;
    pair.pair[0] = 0.3f;
    keep(s, "pair.npz", &pair);
    const Rag tube = rings(m, 0.05f, 0.2f, 0.3f, 0.9f, 0.33f, true, true, false, 0.f);
    Rag open = {.at = COPY_OF(m, tube.at), .tris = tube.tris};
    for (size_t i = 0; i < open.at.n; i++) AT(open.at, i).c[2] += 0.15f;
    keep(s, "both.npz", &open);
    // One thin spike grown out of a ball: fine about it, so that it has points of its own.
    Rag thorn = ball(m, 90, 0.2f, 0.f, 0);
    for (size_t i = 0; i < thorn.at.n; i++) { V3 *p = &AT(thorn.at, i); const float x = p->c[0] - 0.016f, y = p->c[1] - 0.012f; if (p->c[2] > 0.f) *p = mul(*p, 1.f + 0.09f * expf(-(x * x + y * y) / 6e-5f)); }
    keep(s, "thorn.npz", &thorn);
    Rag in = b;
    in.tris = COPY_OF(m, b.tris);
    for (size_t t = 0; t < in.tris.n; t++) { const uint32_t x = AT(in.tris, t).v[1]; AT(in.tris, t).v[1] = AT(in.tris, t).v[2]; AT(in.tris, t).v[2] = x; }
    keep(s, "inside.npz", &in);
    Rag bag = ball(m, 14, 0.2f, 0.3f, 0);
    for (size_t i = 0; i < bag.at.n; i++) PUSH(m, bag.press, 40.f);
    keep(s, "bag.npz", &bag);
    // Two sheets sewn all round.
    const uint32_t n = 17;
    Rag two = sheet(m, n, 0.4f, 0.12f);
    const uint32_t half = (uint32_t)two.at.n;
    const size_t faces = two.tris.n;
    for (uint32_t i = 0; i < half; i++) { PUSH(m, two.at, v3(AT(two.at, i).c[0], AT(two.at, i).c[1], 0.1f)); PUSH(m, two.uvs, AT(two.uvs, i)); if (i < n || i >= half - n || i % n == 0 || i % n == n - 1) PUSH(m, two.seams, (Edge){{i, i + half}}); }
    for (size_t t = 0; t < faces; t++) { const Tri v = AT(two.tris, t); PUSH(m, two.tris, (Tri){{v.v[0] + half, v.v[2] + half, v.v[1] + half}}); }
    for (size_t i = 0; i < two.at.n; i++) PUSH(m, two.press, 30.f);
    keep(s, "sewn.npz", &two);
    // Hung by one side, a cord drawn round it.
    Rag hung = sheet(m, 21, 0.6f, 0.f);
    for (uint32_t i = 0; i < 21; i++) { PUSH(m, hung.pin, i * 21); PUSH(m, hung.cords, i * 21 + 10); }
    keep(s, "hung.npz", &hung);
    const float ring = 6.2831853f * 0.05f;
    const Rag puff = rings(m, 0.05f, 0.045f, 0.2f, 2.f * ring, 0.28f, false, false, true, 9.f), once = rings(m, 0.05f, 0.045f, 0.2f, 2.f * ring, 0.28f, false, true, true, 9.f), frill = rings(m, 0.05f, 0.1f, 0.001f, 2.5f * ring, 0.05f, true, false, false, 0.f),
        skirt = rings(m, 0.05f, 0.12f, 0.24f, 2.5f * ring, 0.25f, true, false, false, 0.f), far = rings(m, 0.05f, 0.05f, 0.6f, ring, 0.1f, false, false, true, 0.f);
    keep(s, "puff.npz", &puff);
    keep(s, "once.npz", &once);
    keep(s, "frill.npz", &frill);
    keep(s, "skirt.npz", &skirt);
    keep(s, "far.npz", &far);
    // The pattern given by point though it begins again at a seam that is one row of points.
    Rag leaps = once;
    leaps.corners = false;
    leaps.rest = (V2s){0};
    for (size_t i = 0; i < once.at.n; i++) PUSH(m, leaps.rest, ((V2){{AT(once.uvs, i).c[0] * 2.f * ring, AT(once.uvs, i).c[1] * 0.28f}}));
    keep(s, "leaps.npz", &leaps);
    Rag in_ = puff;
    in_.tris = COPY_OF(m, puff.tris);
    for (size_t t = 0; t < in_.tris.n; t++) { const uint32_t x = AT(in_.tris, t).v[1]; AT(in_.tris, t).v[1] = AT(in_.tris, t).v[2]; AT(in_.tris, t).v[2] = x; }
    keep(s, "looksin.npz", &in_);
    const Rag held = loose(m, 21, 0.05f);
    keep(s, "held.npz", &held);
    const Rag lap = lapped(m, 0.9f, 0.003f);
    Rag low = sheet(m, 20, 4.f, -0.3f);
    for (size_t v = 0; v < low.at.n; v++) AT(low.at, v).c[2] += 0.01f * sinf(AT(low.at, v).c[0] * 3.f) - 0.01f;
    keep(s, "low.npz", &low);
    keep(s, "lap.npz", &lap);
    // To one side of the ball, and beside it.
    for (int k = 0; k < 2; k++) {
        Rag off = rag;
        off.at = COPY_OF(m, rag.at);
        for (size_t i = 0; i < off.at.n; i++) AT(off.at, i).c[0] += k ? 0.65f : 0.5f;
        keep(s, k ? "past.npz" : "off.npz", &off);
    }
    Rag big = b;
    big.at = COPY_OF(m, b.at);
    for (size_t i = 0; i < big.at.n; i++) AT(big.at, i) = mul(AT(big.at, i), 100.f);
    keep(s, "cm.npz", &big);
    Rag three = rag;
    three.at = COPY_OF(m, rag.at); three.tris = COPY_OF(m, rag.tris); three.uvs = COPY_OF(m, rag.uvs);
    PUSH(m, three.at, v3(0.f, 0.f, 0.3f));
    PUSH(m, three.uvs, ((V2){{0.f, 0.f}}));
    PUSH(m, three.tris, (Tri){{312, 313, (uint32_t)three.at.n - 1}});
    keep(s, "three.npz", &three);
    const Kept *of = &AT(s->files, 2);                      // rag.npz
    Bytes glb = {0};
    if (import_npz(m, of->b.p, of->b.n, NULL, &glb)) give_up("a rag that is no .glb");
    PUSH(m, s->files, ((Kept){"rag.glb", glb}));
}
static Json read_ask(Mem *m, const char *text) { Json j; JsonWrong w; if (!json_read(m, text, strlen(text), &j, &w)) give_up("an ask that is no JSON"); return j; }

static int falls(Shelf1 *s) {
    static const struct { const char *ask; size_t points; const char *wrong; double low, high; } ALL[] = {
        {"{\"path\": \"rag.npz\", \"on\": \"ball.npz\", \"floor\": -0.2}", 625, NULL, -0.2, 0.21},
        {"{\"path\": \"rag.npz\", \"on\": [\"ball.npz\"], \"floor\": -0.2, \"rough\": true, \"fabric\": \"linen\"}", 625, NULL, -0.2, 0.21},
        {"{\"path\": \"rag.npz\", \"on\": [\"ball.npz\"], \"floor\": -0.2, \"finer\": 1, \"thick\": 0.004}", 4802, NULL, -0.2, 0.215},
        {"{\"path\": \"rag.npz\", \"on\": [\"inside.npz\"], \"floor\": -0.2}", 625, NULL, -0.2, 0.21},
        {"{\"path\": \"rag.npz\", \"on\": [\"cup.npz\"], \"floor\": -0.2}", 625, "cup.npz has a hole", -0.2, 0.25},
        {"{\"path\": \"bag.npz\", \"floor\": 0}", 435, NULL, 0., 0.45},
        {"{\"path\": \"sewn.npz\", \"floor\": 0, \"fabric\": \"canvas\"}", 578, NULL, 0., 0.3},
        {"{\"path\": \"hung.npz\", \"data\": \"hung.npz\"}", 441, NULL, -0.7, 0.05},
        {"{\"path\": \"cm.npz\", \"scale\": 0.01, \"floor\": -0.3}", 325, NULL, -30.1, 20.},
        {"{\"path\": \"rag.glb\", \"on\": [\"ball.npz\"], \"floor\": -0.2}", 625, NULL, -0.2, 0.21},
        {"{\"path\": \"off.npz\", \"on\": [\"ball.npz\"], \"floor\": -0.2, \"rough\": true}", 625, "slid off ball.npz", -0.21, 0.1},
        // Open above and below as a shirt is: cloth in its neck is told of no hole.
        {"{\"path\": \"rag.npz\", \"on\": [\"both.npz\"], \"floor\": -0.2}", 625, "!has a hole", -0.2, 0.25},
        // A thorn between its points.
        {"{\"path\": \"rag.npz\", \"on\": [\"thorn.npz\"], \"floor\": -0.2}", 625, "thorn.npz comes through it", -0.2, 0.25},
        {"{\"path\": \"lap.npz\"}", 2016, NULL, -0.1, 0.2},
        // Under 0 and open all round: its faces look up, and it is not taken for a form turned inside out.
        {"{\"path\": \"rag.npz\", \"on\": [\"low.npz\"]}", 625, NULL, -0.32, -0.28},
        {"{\"path\": \"past.npz\", \"on\": [\"ball.npz\"], \"rough\": true}", 625, "fell past all", -100., 0.1},
    };
    int bad = 0;
    for (size_t i = 0; i < sizeof ALL / sizeof *ALL; i++) {
        Mem own;
        mem_open(&own);
        const Json ask = read_ask(&own, ALL[i].ask);
        DrapeAnswer a[2] = {0};
        const char *why = NULL;
        for (int k = 0; k < 2 && !why; k++) why = drape_asked(&own, &ask, &(DrapeAsker){reads, NULL, s, k ? 7u : 1u}, &a[k]);
        if (why) { printf("%s: %s\n", ALL[i].ask, why); bad++; mem_close(&own); continue; }
        if (a[0].file.n != a[1].file.n || memcmp(a[0].file.p, a[1].file.p, a[0].file.n)) { printf("%s: another on seven threads\n", ALL[i].ask); bad++; }
        DrapeFile f, was;
        Bytes in = {0};
        Text path = {json_get(&ask, "path")->text, json_get(&ask, "path")->n};
        char name[32] = {0};
        memcpy(name, path.p, path.n);
        (void)reads(s, &own, name, &in);
        if ((why = drape_read(&own, a[0].file.p, a[0].file.n, false, 1., &f)) || (why = drape_read(&own, in.p, in.n, false, 1., &was))) { printf("%s: what came out %s\n", ALL[i].ask, why); bad++; mem_close(&own); continue; }
        if (f.at.n != ALL[i].points || a[0].points != ALL[i].points) { printf("%s: %zu points\n", ALL[i].ask, f.at.n); bad++; }
        if (f.at.n == was.at.n && (f.tris.n != was.tris.n || memcmp(f.tris.p, was.tris.p, f.tris.n * sizeof *f.tris.p))) { printf("%s: other triangles\n", ALL[i].ask); bad++; }
        double low = INFINITY, high = -INFINITY;
        for (size_t v = 0; v < f.at.n; v++) { low = least(low, AT(f.at, v).c[2]); high = most(high, AT(f.at, v).c[2]); }
        if (!(low > ALL[i].low - 0.002 && high < ALL[i].high)) { printf("%s: from %g to %g high\n", ALL[i].ask, low, high); bad++; }
        // Its other arrays are there as they were.
        if (f.npz && f.at.n == was.at.n) {
            ImportArrays x = {0}, y = {0};
            if (import_arrays(&own, in.p, in.n, NULL, 0, &x) || import_arrays(&own, a[0].file.p, a[0].file.n, NULL, 0, &y) || y.n != x.n + 1) { printf("%s: %zu arrays of %zu\n", ALL[i].ask, y.n, x.n); bad++; }
            for (size_t k = 0; k < x.n && k < y.n; k++) if (strcmp(AT(x, k).name, "v") && (strcmp(AT(x, k).name, AT(y, k).name) || AT(x, k).rows != AT(y, k).rows || memcmp(AT(x, k).p, AT(y, k).p, AT(x, k).rows * AT(x, k).each * AT(x, k).size))) { printf("%s: another %s\n", ALL[i].ask, AT(x, k).name); bad++; }
        }
        const bool never = ALL[i].wrong && ALL[i].wrong[0] == '!';
        bool told = !ALL[i].wrong;
        for (size_t k = 0; k < a[0].wrong.n; k++) told |= ALL[i].wrong && strstr(AT(a[0].wrong, k).what, ALL[i].wrong + never);
        told ^= never;
        if (!told || (!ALL[i].wrong && a[0].wrong.n)) { printf("%s: %s\n", ALL[i].ask, a[0].wrong.n ? AT(a[0].wrong, 0).what : "nothing told"); bad++; }
        mem_close(&own);
    }
    printf("falls: %zu, %d bad\n", sizeof ALL / sizeof *ALL, bad);
    return bad != 0;
}
/// How deep the folds of `only` of them are. They are held against each other by way of the second's, MIDDLE, which its own run holds to a tenth: so no other
/// is 0.7 times as deep as that one, or 1.4 times, and it need not be made again for each.
static int held(size_t only) {
    static const double MIDDLE = 0.0075;
    static const struct { uint32_t n; float hold; } ALL[] = {{41, 0.05f}, {81, 0.05f}, {61, 0.05f}, {41, 0.5f}};
    double deep = 0., bent = 0.;
    int bad = only > 3;
    for (size_t i = only; i < 4 && i == only; i++) {
        Mem own;
        mem_open(&own);
        Shelf1 with = {.files = {0}};
        mem_open(&with.m);
        const uint32_t n = ALL[i].n;
        const Rag r = loose(&own, n, ALL[i].hold);
        keep(&with, "x.npz", &r);
        const Json ask = read_ask(&own, "{\"path\": \"x.npz\"}");
        DrapeAnswer a[2] = {0};
        DrapeFile f;
        const char *why = NULL;
        for (int k = 0; k < 2 && !why; k++) why = drape_asked(&own, &ask, &(DrapeAsker){reads, NULL, &with, k ? 7u : 1u}, &a[k]);
        if (why || (why = drape_read(&own, a[0].file.p, a[0].file.n, false, 1., &f))) { printf("held %u: %s\n", n, why); bad++; goto next; }
        if (a[0].file.n != a[1].file.n || memcmp(a[0].file.p, a[1].file.p, a[0].file.n)) { printf("held %u: another on seven threads\n", n); bad++; }
        if (a[0].wrong.n && !strstr(AT(a[0].wrong, 0).what, "finer=")) { printf("held %u: %s\n", n, AT(a[0].wrong, 0).what); bad++; }
        double most_ = 0., past = 0.;
        for (size_t v = 0; v < f.at.n; v++) {
            const D3 off = dsub(AT(f.at, v), wide(AT(r.at, v)));
            most_ = most(most_, dlen(off));
            if (AT(r.hold, v) == 1.f) past = most(past, dlen(off));
            deep += off.c[1] * off.c[1] / (double)f.at.n;
        }
        deep = sqrt(deep);
        // How often it goes up and down across the middle, where folds run from side to side of it.
        double was = 0.;
        for (uint32_t k = 0; k < n; k++) { const double z = AT(f.at, k * n + n / 2).c[1]; if (fabs(z) > 0.001) { bent += was * z < 0.; was = z; } }
        if (past > 1e-6 || most_ > 0.08) { printf("held %u: %g mm off where it is fixed, %g elsewhere\n", n, past * 1e3, most_ * 1e3); bad++; }
    next:
        mem_close(&with.m);
        mem_close(&own);
    }
    printf("held %zu: %.1f mm deep, %.0f times over\n", only, deep * 1e3, bent);
    const double least_ = MIDDLE * 0.9, most_ = MIDDLE * 1.1;
    if (only == 1 && !(deep > least_ && deep < most_)) { puts("held: other folds than they were: say in MIDDLE how deep, if they are right"); bad++; }
    if ((only == 0 || only == 2) && !(deep > most_ * 0.7 && deep < least_ * 1.4)) { puts("held: other folds of other points"); bad++; }
    if (only == 3 && !(deep < least_ * 0.7)) { puts("held harder it is no nearer"); bad++; }
    return bad != 0;
}
/// `only`: the one of them; each is a run of its own, for under the checkers all together took twenty minutes.
static int gathers(Shelf1 *s, size_t only) {
    // How far from its axis it reaches in the middle of its length, at the most: it puffs, and is in folds.
    static const struct { const char *file, *says; int axis; double far; } ALL[] = {{"puff.npz", NULL, 0, 0.065}, {"once.npz", NULL, 0, 0.065}, {"frill.npz", NULL, -1, 0.}, {"skirt.npz", NULL, 2, 0.06},
        {"far.npz", "and was cut", -1, 0.}, {"leaps.npz", "rest leaps across", -1, 0.}, {"looksin.npz", "look into it", -1, 0.}};
    int bad = 0;
    size_t many = 0;
    for (size_t i = 0; i < sizeof ALL / sizeof *ALL; i++) {
        if (i != only) continue;
        many++;
        Mem own;
        mem_open(&own);
        const Json ask = read_ask(&own, drape_why(&own, "{\"path\": \"%s\", \"rough\": %s}", ALL[i].file, ALL[i].says ? "true" : "false"));
        DrapeAnswer a[2] = {0};
        const char *why = NULL;
        for (int k = 0; k < 2 && !why; k++) why = drape_asked(&own, &ask, &(DrapeAsker){reads, NULL, s, k ? 7u : 1u}, &a[k]);
        bool told = why && ALL[i].says && strstr(why, ALL[i].says);
        for (size_t k = 0; k < a[0].wrong.n; k++) { printf("%s: %s\n", ALL[i].file, AT(a[0].wrong, k).what); told |= ALL[i].says && strstr(AT(a[0].wrong, k).what, ALL[i].says); }
        if (why) printf("%s: %s\n", ALL[i].file, why);
        if (ALL[i].says ? !told : why || a[0].wrong.n) { printf("%s: %s\n", ALL[i].file, ALL[i].says ? "its cause is not told" : "it does not gather"); bad++; }
        if (why) { mem_close(&own); continue; }
        if (a[0].file.n != a[1].file.n || memcmp(a[0].file.p, a[1].file.p, a[0].file.n)) { printf("%s: another on seven threads\n", ALL[i].file); bad++; }
        DrapeFile f;
        if ((why = drape_read(&own, a[0].file.p, a[0].file.n, false, 1., &f))) { printf("%s: what came out %s\n", ALL[i].file, why); bad++; mem_close(&own); continue; }
        if (ALL[i].axis >= 0) {
            double low = INFINITY, high = -INFINITY, far = 0.;
            const int x = ALL[i].axis;
            for (size_t v = 0; v < f.at.n; v++) { low = least(low, AT(f.at, v).c[x]); high = most(high, AT(f.at, v).c[x]); }
            for (size_t v = 0; v < f.at.n; v++) { const D3 p = AT(f.at, v); if (fabs(p.c[x] - (low + high) / 2.) < 0.02) far = most(far, hypot(p.c[(x + 1) % 3], p.c[(x + 2) % 3])); }
            if (far < ALL[i].far) { printf("%s: %g m from its axis\n", ALL[i].file, far); bad++; }
        }
        mem_close(&own);
    }
    printf("gathers: %zu, %d bad\n", many, bad);
    return bad || !many;
}
/// A limb that comes straight down and is bent at its joint by `bend`, `off` out from its skin: rings of ROUND points, from `from` metres along it on.
enum { ROUND_LIMB = 72, RINGS_LIMB = 112 };
static Rag limb(Mem *m, double bend, double off, double from, double long_) {
    Rag r = {0};
    const double curve = 0.05, arc = curve * bend, up = 0.2;
    for (uint32_t i = 0; i < RINGS_LIMB; i++) for (uint32_t j = 0; j < ROUND_LIMB; j++) {
        const double s = from + (long_ - 2. * from + arc) * (double)i / (double)(RINGS_LIMB - 1), a = within((s - up) / curve, 0., bend), on = most(s - up - arc, 0.), g = TAU * (double)j / (double)ROUND_LIMB;
        // Near the skin inside the bend, or its rings would cross there.
        const double ease = off * within(least(s - from, long_ + arc - from - s) / 0.03, 0.2, 1.) * (1. - 0.7 * most(cos(g), 0.) * (fabs(s - up - arc / 2.) < 0.05 + arc / 2.)), far = 0.048 - 0.03 * s + ease, in = far * cos(g);
        const double y = -curve * (1. - cos(a)) - sin(a) * on - cos(a) * in, z = -least(s, up) - curve * sin(a) - cos(a) * on + sin(a) * in;
        PUSH(m, r.at, v3((float)(far * sin(g)), (float)y, (float)z));
        PUSH(m, r.uvs, ((V2){{0.f, 0.f}}));
        if (!i) continue;
        const uint32_t v = i * ROUND_LIMB + j, w = i * ROUND_LIMB + (j + 1) % ROUND_LIMB;
        PUSH(m, r.tris, (Tri){{v - ROUND_LIMB, v, w - ROUND_LIMB}});
        PUSH(m, r.tris, (Tri){{w - ROUND_LIMB, v, w}});
    }
    return r;
}
/// A sleeve that is longer than its arm, and wider: folds inside the bend, none to speak of outside it, and no wider than it was asked. Pinned at both ends, it is told of no fault.
static int sleeves(size_t only) {
    static const struct { double bend; const char *stuff; float pair[2]; } ALL[] = {{0.5, "wool", {0.3f, 0.05f}}, {1.2, "linen", {0.3f, 0.05f}}, {1.75, "leather", {0.2f, 0.05f}}, {1.2, "wool", {0.02f, 0.f}}};
    int bad = only > 3;
    for (size_t i = only; i < 4 && i == only; i++) {
        Mem own;
        mem_open(&own);
        Shelf1 s = {0};
        mem_open(&s.m);
        const Rag arm = limb(&own, ALL[i].bend, 0., 0., 0.5);
        Rag r = limb(&own, ALL[i].bend, 0.012, 0.01, 0.5);
        for (uint32_t j = 0; j < ROUND_LIMB; j++) { PUSH(&own, r.pin, j); PUSH(&own, r.pin, (RINGS_LIMB - 1) * ROUND_LIMB + j); }
        r.pair[0] = ALL[i].pair[0]; r.pair[1] = ALL[i].pair[1];
        keep(&s, "arm.npz", &arm);
        keep(&s, "x.npz", &r);
        const Json ask = read_ask(&own, drape_why(&own, "{\"path\": \"x.npz\", \"on\": \"arm.npz\", \"fabric\": \"%s\"}", ALL[i].stuff));
        DrapeAnswer a[2] = {0};
        DrapeFile f;
        const char *why = NULL;
        for (int k = 0; k < 2 && !why; k++) why = drape_asked(&own, &ask, &(DrapeAsker){reads, NULL, &s, k ? 7u : 1u}, &a[k]);
        if (why || (why = drape_read(&own, a[0].file.p, a[0].file.n, false, 1., &f))) { printf("sleeve %zu: %s\n", i, why); bad++; goto next; }
        if (a[0].file.n != a[1].file.n || memcmp(a[0].file.p, a[1].file.p, a[0].file.n)) { printf("sleeve %zu: another on seven threads\n", i); bad++; }
        for (size_t k = 0; k < a[0].wrong.n; k++) { printf("sleeve %zu: %s\n", i, AT(a[0].wrong, k).what); bad++; }
        // By a quarter of it round: how much longer a line along it is than where it was laid; and how far its rings are from their middles, against that.
        double more[4] = {0}, wide_ = 0.;
        for (uint32_t j = 0; j < ROUND_LIMB; j++) {
            double is = 0., was = 0.;
            for (uint32_t k = 1; k < RINGS_LIMB; k++) { const size_t v = k * ROUND_LIMB + j, o = v - ROUND_LIMB; is += dlen(dsub(AT(f.at, v), AT(f.at, o))); was += dlen(wide(sub(AT(r.at, v), AT(r.at, o)))); }
            more[(j + ROUND_LIMB / 8) / (ROUND_LIMB / 4) % 4] += (is / was - 1.) / (double)(ROUND_LIMB / 4);
        }
        for (size_t v = 0; v < f.at.n; v++) {
            double near = 1.;
            for (size_t k = 0; k < arm.at.n; k += 3) near = least(near, dlen(dsub(AT(f.at, v), wide(AT(arm.at, k)))));
            wide_ = most(wide_, near);
        }
        // Teeth along a crest: points that stand off the even run of those round them, in lengths of a side; its grid is known, so nothing of even.c is asked.
        size_t teeth = 0;
        D3s off = {0};
        SIZED(&own, off, f.at.n);
        for (int turn = 0; turn < 2; turn++) {
            const D3s p = turn ? COPY_OF(&own, off) : f.at;
            for (uint32_t k = 0; k < RINGS_LIMB; k++) for (uint32_t j = 0; j < ROUND_LIMB; j++) {
                const size_t v = k * ROUND_LIMB + j, l = k * ROUND_LIMB + (j + ROUND_LIMB - 1) % ROUND_LIMB, o = k * ROUND_LIMB + (j + 1) % ROUND_LIMB;
                if (k < 2 || k + 3 > RINGS_LIMB) { if (turn || !k || k + 1 == RINGS_LIMB) { AT(off, v) = d3(0., 0., 0.); continue; } }
                D3 s = dadd(AT(p, l), AT(p, o));
                s = dadd(s, dadd(AT(p, v - ROUND_LIMB), AT(p, v + ROUND_LIMB)));
                s = dadd(s, dadd(AT(p, o - ROUND_LIMB), AT(p, l + ROUND_LIMB)));
                AT(off, v) = dsub(dmul(s, 1. / 6.), AT(p, v));
            }
        }
        for (size_t v = 0; v < f.at.n; v++) teeth += dlen(AT(off, v)) > 0.25 * 0.0045;
        printf("sleeve %zu: %zu teeth\n", i, teeth);
        if (teeth > 180) { printf("sleeve %zu: its crests are saws\n", i); bad++; }
        printf("sleeve %zu: %.0f%% more inside the bend, %.0f%% outside it, %.0f mm off at the most\n", i, more[0] * 100., more[2] * 100., wide_ * 1e3);
        const double bent = 0.045 * ALL[i].bend / 0.5;              // what the inside of the bend is shorter by
        if (!(more[0] > ALL[i].pair[0] * 0.5 + bent * 0.5) || !(more[2] < ALL[i].pair[0] * 1.15 + 0.03) || !(more[2] > -0.02) || !(wide_ < 0.035)) { printf("sleeve %zu: that is no sleeve\n", i); bad++; }
    next:
        mem_close(&s.m);
        mem_close(&own);
    }
    printf("sleeves: %d bad\n", bad);
    return bad;
}
/// A skirt of cotton pinned at its waist, cut 2.2 times as wide: how many folds it is in half way down.
static size_t folds_of(const D3s at, uint32_t nu, uint32_t nv) {
    double r[512], mid = 0., wide_ = 0.;
    for (uint32_t i = 0; i < nu; i++) { const D3 p = AT(at, (size_t)i * nv + nv / 2); r[i] = hypot(p.c[0], p.c[1]); mid += r[i] / nu; }
    for (uint32_t i = 0; i < nu; i++) wide_ += fabs(r[i] - mid) / nu;
    // Up through the middle and well beyond it, down as far: once each.
    size_t n = 0;
    bool up = false;
    for (uint32_t i = 0; i < 2 * nu; i++) { const double x = r[i % nu] - mid; if (!up && x > wide_ * 0.4) { up = true; n += i >= nu; } else if (x < -wide_ * 0.4) up = false; }
    return n;
}
static int pleats(size_t only) {
    static const struct { double step, folds; float crease; int fewer; size_t least_, most_; const char *says; } ALL[] = {
        {0.011, 0., -1.f, 0, 3, 14, NULL}, {0.011, 16., -1.f, 0, 15, 17, NULL}, {0.011, 16., 0.f, 0, 3, 13, NULL},
        // One point fewer than it has: all of them are chosen, in another order.
        {0.011, 0., -1.f, 1, 3, 14, NULL}, {0.02, 0., -1.f, 0, 2, 14, "its gathers this stuff folds every"}, {0.02, 20., -1.f, 0, 0, 0, "come out with corners"}, {0.02, 90., -1.f, 0, 0, 0, "a fold hold it"},
    };
    int bad = 0;
    for (size_t i = only; i < sizeof ALL / sizeof *ALL && i == only; i++) {
        Mem own;
        mem_open(&own);
        const double r = 0.12, high = 0.3, cut = TAU * r * 2.2;
        const uint32_t nu = (uint32_t)(cut / ALL[i].step), nv = (uint32_t)(high / ALL[i].step) + 1;
        Shelf1 s = {0};
        mem_open(&s.m);
        Rag g = {.corners = true};
        for (uint32_t a = 0; a < nu; a++) for (uint32_t b = 0; b < nv; b++) {
            const double by = TAU * a / nu, down = (double)b / (nv - 1), out = r + 0.08 * down;
            PUSH(&own, g.at, v3((float)(cos(by) * out), (float)(sin(by) * out), (float)(1. - high * 0.96 * down)));
            PUSH(&own, g.uvs, ((V2){{0.f, 0.f}}));
            if (!b) PUSH(&own, g.pin, a * nv);
            if (ALL[i].crease >= 0.f) PUSH(&own, g.crease, ALL[i].crease);
        }
        for (uint32_t a = 0; a < nu; a++) for (uint32_t b = 0; b + 1 < nv; b++) for (int k = 0; k < 2; k++) {
            const uint32_t us[3] = {k ? a + 1 : a, a, a + 1}, ws[3] = {k ? b + 1 : b, b + 1, b};
            Tri v;
            for (int c = 0; c < 3; c++) { v.v[c] = us[c] % nu * nv + ws[c]; PUSH(&own, g.rest, ((V2){{(float)(cut * us[c] / nu), (float)(high * ws[c] / (nv - 1))}})); }
            PUSH(&own, g.tris, v);
        }
        keep(&s, "p.npz", &g);
        const Json ask = read_ask(&own, drape_why(&own, "{\"path\": \"p.npz\", \"folds\": %g, \"points\": %zu}", ALL[i].folds, ALL[i].fewer ? g.at.n - 1 : (size_t)24000));
        DrapeAnswer a[2] = {0};
        const char *why = NULL;
        for (int k = 0; k < 2 && !why; k++) why = drape_asked(&own, &ask, &(DrapeAsker){reads, NULL, &s, k ? 7u : 1u}, &a[k]);
        bool told = why && ALL[i].says && strstr(why, ALL[i].says);
        for (size_t k = 0; !why && k < a[0].wrong.n; k++) { if (!ALL[i].says) printf("pleats %zu: %s\n", i, AT(a[0].wrong, k).what); told |= ALL[i].says && strstr(AT(a[0].wrong, k).what, ALL[i].says); }
        if (ALL[i].says ? !told : why || a[0].wrong.n) { printf("pleats %zu: %s\n", i, why ? why : ALL[i].says ? "it is not told" : "wrong"); bad++; }
        if (!why && (a[0].file.n != a[1].file.n || memcmp(a[0].file.p, a[1].file.p, a[0].file.n))) { printf("pleats %zu: another on seven threads\n", i); bad++; }
        DrapeFile f;
        if (!why && ALL[i].most_) {
            if ((why = drape_read(&own, a[0].file.p, a[0].file.n, false, 1., &f))) { printf("pleats %zu: %s\n", i, why); bad++; }
            else { const size_t n = folds_of(f.at, nu, nv); if (n < ALL[i].least_ || n > ALL[i].most_) { printf("pleats %zu: %zu folds\n", i, n); bad++; } }
        }
        mem_close(&s.m);
        mem_close(&own);
    }
    printf("pleats %zu: %d bad\n", only, bad);
    return bad || only >= sizeof ALL / sizeof *ALL;
}
/// How many edges of a mesh go through its own triangles, each looked at with each that is near it: none of the means of the fall. Points in one place are one.
static size_t through(Mem *m, const D3s at, const Tris tris) {
    Ids one = {0};
    SIZED(m, one, at.n);
    for (uint32_t i = 0; i < at.n; i++) { uint32_t k = 0; while (dlen(dsub(AT(at, k), AT(at, i))) > 1e-9) k++; AT(one, i) = k; }
    size_t n = 0;
    for (size_t t = 0; t < tris.n; t++) for (int k = 0; k < 3; k++) {
        const uint32_t a = AT(one, AT(tris, t).v[k]), b = AT(one, AT(tris, t).v[(k + 1) % 3]);
        const D3 p = AT(at, a), q = AT(at, b), way = dsub(q, p);
        for (size_t u = 0; u < tris.n; u++) {
            uint32_t v[3];
            bool mine = false, off = false;
            for (int c = 0; c < 3; c++) { v[c] = AT(one, AT(tris, u).v[c]); mine |= v[c] == a || v[c] == b; }
            if (mine) continue;
            const D3 x = AT(at, v[0]), y = AT(at, v[1]), z = AT(at, v[2]);
            for (int c = 0; c < 3; c++) off |= most(p.c[c], q.c[c]) < least(x.c[c], least(y.c[c], z.c[c])) || least(p.c[c], q.c[c]) > most(x.c[c], most(y.c[c], z.c[c]));
            if (off) continue;
            const D3 e = dsub(y, x), f = dsub(z, x), h = dcross(way, f), s = dsub(p, x), g = dcross(s, e);
            const double d = ddot(e, h), i = ddot(s, h) / d, j = ddot(way, g) / d, w = ddot(f, g) / d;
            if (fabs(d) > 1e-20 && i >= 0. && j >= 0. && i + j <= 1. && w > 0. && w < 1.) n++;
        }
    }
    return n;
}
/// A cloth over a ball whose upper third is laid back over it, and that third's end forward again. `cut`: the end goes down through what it lies on.
static Rag hooded(Mem *m, bool cut) {
    enum { N = 41 };
    Rag r = sheet(m, N, 1.f, 0.f);
    for (size_t i = 0; i < r.at.n; i++) {
        V3 *p = &AT(r.at, i);
        const float s = p->c[1] + 0.5f, a = 0.55f, b = 0.3f;
        float y = s, z = 0.26f;
        if (s > a) { y = 2.f * a - s; z = 0.28f + (s - a) * 0.05f; }
        if (s > a + b) { y = 2.f * a - (a + b) + (s - a - b); z = cut ? 0.295f - (s - a - b) * 0.6f : 0.31f; }
        *p = v3(p->c[0], y - 0.3f, z);
    }
    return r;
}
static int layers(Shelf1 *s, size_t only) {
    static const struct { const char *more; bool cut; } ALL[] = {{"", false}, {", \"thick\": 0.004, \"fabric\": \"wool\"", false}, {", \"thick\": 0.008, \"fabric\": \"felt\"", false}, {", \"fabric\": \"linen\"", true}, {", \"thick\": 0.004", true}};
    Mem *m = &s->m;
    const Rag laid = hooded(m, false), cut = hooded(m, true);
    keep(s, "laid.npz", &laid);
    keep(s, "cut.npz", &cut);
    int bad = 0;
    for (size_t i = only; i < sizeof ALL / sizeof *ALL && i == only; i++) {
        Mem own;
        mem_open(&own);
        const Json ask = read_ask(&own, drape_why(&own, "{\"path\": \"%s.npz\", \"on\": [\"ball.npz\"], \"floor\": -0.5, \"gap\": 0.003%s}", ALL[i].cut ? "cut" : "laid", ALL[i].more));
        DrapeAnswer a[2] = {0};
        DrapeFile f;
        const char *why = NULL;
        for (int k = 0; k < 2 && !why; k++) why = drape_asked(&own, &ask, &(DrapeAsker){reads, NULL, s, k ? 7u : 1u}, &a[k]);
        if (why || (why = drape_read(&own, a[0].file.p, a[0].file.n, false, 1., &f))) { printf("layers %zu: %s\n", i, why); bad++; mem_close(&own); continue; }
        if (a[0].file.n != a[1].file.n || memcmp(a[0].file.p, a[1].file.p, a[0].file.n)) { printf("layers %zu: another on seven threads\n", i); bad++; }
        const size_t n = through(&own, f.at, f.tris);
        bool told = false;
        for (size_t k = 0; k < a[0].wrong.n; k++) { printf("layers %zu: %s\n", i, AT(a[0].wrong, k).what); told |= strstr(AT(a[0].wrong, k).what, "goes through itself") != NULL; }
        printf("layers %zu: %zu edges go through it\n", i, n);
        if (n || told) { printf("layers %zu: it goes through itself%s\n", i, told ? ", and says so" : " and does not say so"); bad++; }
        mem_close(&own);
    }
    printf("layers %zu: %d bad\n", only, bad);
    return bad || only >= sizeof ALL / sizeof *ALL;
}
/// A closed round pole from `a` to `b`.
static void pole(Mem *m, Rag *o, V3 a, V3 b, float r) {
    enum { ROUND = 12 };
    const V3 on = unit(sub(b, a)), x = unit(cross(on, fabsf(on.c[2]) < 0.9f ? v3(0.f, 0.f, 1.f) : v3(1.f, 0.f, 0.f))), y = cross(on, x);
    const uint32_t from = (uint32_t)o->at.n, rows = 1u + (uint32_t)ceilf(len(sub(b, a)) / 0.1f);
    for (uint32_t i = 0; i <= rows; i++) for (uint32_t k = 0; k < ROUND; k++) {
        const float t = 6.2831853f * (float)k / (float)ROUND;
        PUSH(m, o->at, add(add(a, mul(sub(b, a), (float)i / (float)rows)), add(mul(x, r * cosf(t)), mul(y, r * sinf(t)))));
        if (!i) continue;
        const uint32_t p = from + (i - 1) * ROUND + k, q = from + (i - 1) * ROUND + (k + 1) % ROUND;
        PUSH(m, o->tris, (Tri){{p, q, q + ROUND}});
        PUSH(m, o->tris, (Tri){{p, q + ROUND, p + ROUND}});
    }
    const uint32_t ends = (uint32_t)o->at.n;
    PUSH(m, o->at, a);
    PUSH(m, o->at, b);
    for (uint32_t k = 0; k < ROUND; k++) {
        const uint32_t n = (k + 1) % ROUND, top = from + rows * ROUND;
        PUSH(m, o->tris, (Tri){{ends, from + n, from + k}});
        PUSH(m, o->tris, (Tri){{ends + 1, top + k, top + n}});
    }
}
static D3s both(Mem *m, const D3s at, Tris *tris, const Rag *post) {
    D3s all = {0};
    for (size_t i = 0; i < at.n; i++) PUSH(m, all, AT(at, i));
    for (size_t i = 0; i < post->at.n; i++) PUSH(m, all, wide(AT(post->at, i)));
    for (size_t t = 0; t < post->tris.n; t++) { Tri q = AT(post->tris, t); for (int k = 0; k < 3; k++) q.v[k] += (uint32_t)at.n; PUSH(m, *tris, q); }
    return all;
}
static int poles(int only) {
    enum { N = 49 };
    static const char *const ASK[] = {", \"fabric\": \"linen\"", "", ", \"fabric\": \"wool\"", ", \"fabric\": \"linen\""};
    int bad = 0;
    for (int i = only; i < 4 && i == only; i++) {
        Mem own;
        mem_open(&own);
        Mem *m = &own;
        Shelf1 with = {.files = {0}};
        mem_open(&with.m);
        Rag post = {0}, r = sheet(m, N, 2.f, 1.f);
        if (i == 0 || i == 3) {
            // Down along three rafters, a centimetre off their middles: within them, and within the ridge pole they lean on.
            const V3 top = v3(0.f, -0.12f, 1.42f), way = unit(v3(0.f, 1.22f, -1.42f)), up = unit(v3(0.f, 1.42f, 1.22f));
            pole(m, &post, v3(-1.2f, -0.03f, 1.3f), v3(1.2f, -0.03f, 1.3f), 0.025f);
            for (int k = -1; k < 2; k++) pole(m, &post, add(add(top, mul(way, 0.04f)), v3((float)k * 0.8f, 0.f, 0.f)), v3((float)k * 0.8f, 1.1f, 0.f), 0.018f);
            for (size_t v = 0; v < r.at.n; v++) { const V3 p = AT(r.at, v); AT(r.at, v) = add(add(top, mul(way, (p.c[1] + 1.f) * 0.9f)), add(mul(up, 0.01f), v3(p.c[0], 0.f, 0.f))); }
            for (uint32_t k = 1; k < N; k += i ? N - 3 : 12) PUSH(m, r.pin, k * N + 3);
            if (i == 3) for (size_t v = 0; v < r.at.n; v++) { const V3 p = AT(r.at, v); PUSH(m, r.rest, ((V2){{p.c[0] * 0.7f, (float)(v % N) * 1.8f / (float)(N - 1)}})); }
        } else if (i == 1) {
            pole(m, &post, v3(-1.2f, 0.f, 1.2f), v3(1.2f, 0.f, 1.2f), 0.004f);
            for (size_t v = 0; v < r.at.n; v++) { const V3 p = AT(r.at, v); AT(r.at, v) = v3(p.c[0] * 0.97f, 0.002f, 0.2f - p.c[1] * 0.5f + 0.5f); }
            for (size_t t = 0; t < post.tris.n; t++) { Tri *q = &AT(post.tris, t); const uint32_t x = q->v[1]; q->v[1] = q->v[2]; q->v[2] = x; }      // inside out: it is turned, and hangs as well
            for (uint32_t k = 0; k < N; k += 6) PUSH(m, r.pin, k * N);
        } else {
            for (int k = 0; k < 9; k++) pole(m, &post, v3((float)k * 0.2f - 0.8f, -1.1f, 0.02f), v3((float)k * 0.2f - 0.7f, 1.1f, 0.03f), 0.02f);
            for (int k = 0; k < 5; k++) pole(m, &post, v3(-1.f, (float)k * 0.4f - 0.9f, 0.06f), v3(1.f, (float)k * 0.4f - 0.7f, 0.07f), 0.018f);
            for (size_t v = 0; v < r.at.n; v++) AT(r.at, v).c[2] = 0.07f;
        }
        keep(&with, "x.npz", &r);
        keep(&with, "poles.npz", &post);
        const Json ask = read_ask(m, drape_why(m, "{\"path\": \"x.npz\", \"on\": [\"poles.npz\"], \"floor\": 0, \"gap\": 0.004%s}", SPOT(ASK, i)));
        DrapeAnswer a[2] = {0};
        DrapeFile f;
        const char *why = NULL;
        for (int k = 0; k < 2 && !why; k++) why = drape_asked(m, &ask, &(DrapeAsker){reads, NULL, &with, k ? 7u : 1u}, &a[k]);
        bool told = false;
        if (i == 3) {
            told = why && strstr(why, "apart, and was cut");
            for (size_t k = 0; k < a[0].wrong.n; k++) told |= strstr(AT(a[0].wrong, k).what, "apart, and was cut") != NULL;
            if (!told) { printf("poles %d: cut too short, and does not say so: %s\n", i, why ? why : a[0].wrong.n ? AT(a[0].wrong, 0).what : "nothing"); bad++; }
            goto next;
        }
        if (why || (why = drape_read(m, a[0].file.p, a[0].file.n, false, 1., &f))) { printf("poles %d: %s\n", i, why); bad++; goto next; }
        if (a[0].file.n != a[1].file.n || memcmp(a[0].file.p, a[1].file.p, a[0].file.n)) { printf("poles %d: another on seven threads\n", i); bad++; }
        for (size_t k = 0; k < a[0].wrong.n; k++) { printf("poles %d: %s\n", i, AT(a[0].wrong, k).what); told = true; }
        if (told) { printf("poles %d: it hangs well, and something is told\n", i); bad++; }
        {
            Tris tris = {0}, alone = {0};
            for (size_t t = 0; t < f.tris.n; t++) PUSH(m, tris, AT(f.tris, t));
            const D3s all = both(m, f.at, &tris, &post), only = both(m, (D3s){0}, &alone, &post);
            const size_t n = through(m, all, tris) - through(m, only, alone);
            double off = 0., low = MOST;
            for (size_t k = 0; k < r.pin.n; k++) off = most(off, dlen(dsub(AT(f.at, AT(r.pin, k)), wide(AT(r.at, AT(r.pin, k))))));
            for (size_t v = 0; v < f.at.n; v++) low = least(low, AT(f.at, v).c[2]);
            printf("poles %d: %zu edges go through, a tie at most %.0f mm off, its foot at %.2f m\n", i, n, off * 1e3, low);
            if (n || off > 0.06 || (i == 1 && low < 0.1)) { printf("poles %d: it does not hang as it was tied\n", i); bad++; }
        }
    next:
        mem_close(&with.m);
        mem_close(&own);
    }
    printf("poles %d: %d bad\n", only, bad);
    return bad || only < 0 || only > 3;
}
/// How a sheet hung over a yard comes out when something more is done to it as it falls.
static int hauled(int only) {
    enum { N = 49 };
    static const char *const IS[] = {"a corner hauled", "two ties", "a tie round nothing", "hauled too far", "pulled aside", "laid through the yard"};
    int bad = 0;
    for (int i = only; i < 6 && i == only; i++) {
        Mem own;
        mem_open(&own);
        Mem *m = &own;
        Shelf1 with = {.files = {0}};
        mem_open(&with.m);
        Rag post = {0}, r = sheet(m, N, 1.2f, 0.f);
        const float high = 1.2f;
        // 0.9 m of it before the yard, 0.3 m behind it, along X.
        const V2 path[] = {{{0.045f, -0.27f}}, {{0.045f, 0.f}}, {{0.032f, 0.032f}}, {{0.f, 0.045f}}, {{-0.032f, 0.032f}}, {{-0.045f, 0.f}}, {{-0.045f, -2.f}}};
        for (size_t v = 0; v < r.at.n; v++) {
            const float x = AT(r.at, v).c[0];
            float along = AT(r.at, v).c[1] + 0.6f;
            size_t k = 0;
            V2 p = path[0];
            for (; k < 5; k++) { const float l = hypotf(path[k + 1].c[0] - path[k].c[0], path[k + 1].c[1] - path[k].c[1]); if (along <= l) break; along -= l; }
            const float l = hypotf(path[k + 1].c[0] - path[k].c[0], path[k + 1].c[1] - path[k].c[1]);
            for (int c = 0; c < 2; c++) p.c[c] = path[k].c[c] + (path[k + 1].c[c] - path[k].c[c]) * along / l;
            AT(r.at, v) = v3(x, p.c[0] * (i == 5 ? 0.45f : 1.f) + 0.004f * sinf(x * 30.f), high + p.c[1]);
        }
        pole(m, &post, v3(-0.8f, 0.f, high), v3(0.8f, 0.f, high), 0.025f);
        for (uint32_t k = 0; k < N; k += 6) PUSH(m, r.pin, k * N + 13);
        const uint32_t corner = N * N - 1;
        const V3 to = i == 3 ? v3(1.4f, -1.2f, 0.4f) : v3(0.45f, -0.45f, 0.5f);
        if (i == 0 || i == 3) { PUSH(m, r.haul, corner); PUSH(m, r.haul_to, to); }
        const float TIES[2][9] = {{-0.3f, 0.f, 1.2f, 1.f, 0.f, 0.f, 0.045f, 0.045f, 0.14f}, {0.25f, 0.f, 1.2f, 1.f, 0.f, 0.f, 0.045f, 0.045f, 0.14f}};
        if (i == 1 || i == 2) for (int k = 0; k < 2; k++) for (int c = 0; c < 9; c++) PUSH(m, r.ties, TIES[k][c] + (i == 2 && c == 2 ? 3.f : 0.f));
        keep(&with, "x.npz", &r);
        keep(&with, "yard.npz", &post);
        const Json ask = read_ask(m, drape_why(m, "{\"path\": \"x.npz\", \"on\": [\"yard.npz\"], \"fabric\": \"linen\", \"gap\": 0.004%s}", i == 4 ? ", \"gravity\": [0, -0.5, -0.866]" : ""));
        DrapeAnswer a[2] = {0};
        DrapeFile f;
        const char *why = NULL, *want = i == 2 ? "has no cloth in it" : i == 3 ? "apart, and was cut" : NULL;
        for (int k = 0; k < 2 && !why; k++) why = drape_asked(m, &ask, &(DrapeAsker){reads, NULL, &with, k ? 7u : 1u}, &a[k]);
        bool told = !want;
        if (!why) why = drape_read(m, a[0].file.p, a[0].file.n, false, 1., &f);
        if (why) { told = want && strstr(why, want); if (!told) { printf("%s: %s\n", SPOT(IS, i), why); bad++; } goto next; }
        if (a[0].file.n != a[1].file.n || memcmp(a[0].file.p, a[1].file.p, a[0].file.n)) { printf("%s: another on seven threads\n", SPOT(IS, i)); bad++; }
        for (size_t k = 0; k < a[0].wrong.n; k++) { if (want) told |= strstr(AT(a[0].wrong, k).what, want) != NULL; else { printf("%s: %s\n", SPOT(IS, i), AT(a[0].wrong, k).what); told = false; } }
        if (!told) { printf("%s: what is told of it is not what is so\n", SPOT(IS, i)); bad++; }
        {
            Tris tris = {0}, alone = {0};
            for (size_t t = 0; t < f.tris.n; t++) PUSH(m, tris, AT(f.tris, t));
            const D3s all = both(m, f.at, &tris, &post), only = both(m, (D3s){0}, &alone, &post);
            const size_t n = i == 3 ? 0 : through(m, all, tris) - through(m, only, alone);
            double low = MOST, tied = 0.;
            D3 foot = d3(0., 0., 0.);
            for (size_t v = 0; v < f.at.n; v++) low = least(low, AT(f.at, v).c[2]);
            for (uint32_t k = 0; k < N; k++) foot = dadd(foot, dmul(AT(f.at, k * N + N - 1), 1. / (double)N));
            for (size_t v = 0; v < f.at.n; v++) { const V3 p = AT(r.at, v); if (fabsf(p.c[0] + 0.3f) < 0.02f && hypotf(p.c[1], p.c[2] - high) < 0.13f) tied = most(tied, hypot(AT(f.at, v).c[1], AT(f.at, v).c[2] - (double)high)); }
            printf("%s: %zu edges go through, low %.2f, its foot at %.2f %.2f, what is tied %.0f mm off\n", SPOT(IS, i), n, low, foot.c[1], foot.c[2], tied * 1e3);
            if (n || (i == 0 && dlen(dsub(AT(f.at, corner), wide(to))) > 1e-5) || (i == 1 && tied > 0.07) || (i == 4 && !(foot.c[1] < -0.3))) { printf("%s: it did not come out so\n", SPOT(IS, i)); bad++; }
        }
    next:
        mem_close(&with.m);
        mem_close(&own);
    }
    printf("hauled %d: %d bad\n", only, bad);
    return bad || only < 0 || only > 5;
}
/// A flat sheet held along its top, its quads cut the one way or the other, and one point of its rim at a time hauled up to where there is cloth enough to come.
static int corners(int only) {
    enum { N = 31 };
    int bad = 0, all = 0;
    for (int at = 0; at < 6; at++) for (int way = 0; way < 2; way++) {
        static const uint32_t POINT[] = {0, N - 1, 3, N / 2, N * 6, N * 7 - 1};
        static const V3 TO[] = {{{0.5f, -0.3f, 1.2f}}, {{0.5f, 0.f, 1.2f}}};
        Mem own;
        mem_open(&own);
        Mem *m = &own;
        Shelf1 with = {.files = {0}};
        mem_open(&with.m);
        Rag r = {0};
        for (uint32_t i = 0; i < N * N; i++) PUSH(m, r.at, v3((float)(i % N) / (N - 1) * 2.f - 1.f, 0.f, 0.4f + (float)(i / N) / (N - 1) * 1.54f));
        for (uint32_t i = 0; i < N * N; i++) {
            if (i % N == N - 1 || i / N == N - 1) continue;
            const Tri q[2][2] = {{{{i, i + 1, i + N + 1}}, {{i, i + N + 1, i + N}}}, {{{i, i + 1, i + N}}, {{i + 1, i + N + 1, i + N}}}};
            for (int k = 0; k < 2; k++) PUSH(m, r.tris, q[only & 1][k]);
        }
        for (uint32_t i = 0; i < N; i++) PUSH(m, r.pin, N * (N - 1) + i);
        const uint32_t p = POINT[at];
        V3 to = TO[way];
        to.c[0] *= AT(r.at, p).c[0] < -0.01f ? -1.f : AT(r.at, p).c[0] > 0.01f ? 1.f : 0.f;
        PUSH(m, r.haul, p);
        PUSH(m, r.haul_to, to);
        keep(&with, "x.npz", &r);
        const Json ask = read_ask(m, "{\"path\": \"x.npz\"}");
        DrapeAnswer a = {0};
        DrapeFile f;
        const char *why = drape_asked(m, &ask, &(DrapeAsker){reads, NULL, &with, only & 2 ? 7u : 1u}, &a);
        if (!why) why = drape_read(m, a.file.p, a.file.n, false, 1., &f);
        const double off = why ? MOST : dlen(dsub(AT(f.at, p), wide(to)));
        all++;
        if (why || off > 1e-5 || a.wrong.n) { bad++; printf("point %u to %.1f %.1f %.1f: %.0f mm off: %s\n", p, (double)to.c[0], (double)to.c[1], (double)to.c[2], off * 1e3, why ? why : a.wrong.n ? AT(a.wrong, 0).what : ""); }
        mem_close(&with.m);
        mem_close(&own);
    }
    printf("corners %d: %d, %d bad\n", only, all, bad);
    return bad != 0;
}
static int refused(Shelf1 *s) {
    static const char *const ALL[][3] = {
        {"s", "{\"on\": \"ball.npz\"}", "path is the cloth"}, {"s", "{\"path\": \"no.npz\", \"floor\": 0}", "no such file"}, {"s", "{\"path\": \"rag.npz\"}", "nothing holds"},
        {"s", "{\"path\": \"rag.npz\", \"floor\": 0, \"fabric\": \"iron\"}", "fabric is one of: cotton"}, {"s", "{\"path\": \"cm.npz\", \"floor\": 0}", "scale=0.01"},
        {"s", "{\"path\": \"rag.npz\", \"floor\": 0, \"thick\": 3}", "thick is metres"}, {"s", "{\"path\": \"rag.npz\", \"floor\": 0, \"finer\": 9}", "0 to 3"}, {"s", "{\"path\": \"rag.npz\", \"floor\": \"low\"}", "floor is a number"},
        {"s", "{\"path\": \"rag.glb\", \"floor\": 0, \"thick\": 0.01}", "give it as an .npz"}, {"s", "{\"path\": \"rag.npz\", \"on\": 7}", "on is the files"}, {"s", "{\"path\": \"rag.npz\", \"floor\": 0, \"points\": 3}", "points is"}, {"s", "{\"path\": \"rag.npz\", \"floor\": 0, \"folds\": 9}", "give rest"}, {"s", "{\"path\": \"rag.npz\", \"floor\": 0, \"folds\": -2}", "folds=-2"},
        {"s", "{\"path\": \"rag.npz\", \"floor\": 0, \"gap\": 3}", "gap=3"}, {"s", "{\"path\": \"rag.npz\", \"floor\": 0, \"rough\": 1}", "true or false"}, {"s", "{\"path\": \"rag.npz\", \"floor\": 0, \"up\": \"x\"}", "up is"},
        {"s", "{\"path\": \"rag.glb\", \"floor\": 0, \"data\": \"rag.glb\"}", "is no .npz"}, {"s", "{\"path\": \"hung.npz\", \"data\": \"ball.npz\", \"gravity\": 1000}", "gravity"},
        {"s", "{\"path\": \"rag.npz\", \"on\": \"bag.npz\", \"scale\": 0}", "scale is"}, {"t", "{\"on\": \"ball.npz\"}", "through is"}, {"t", "{\"through\": [[0, 0, 1]], \"on\": \"ball.npz\"}", "2 to 1000"},
        {"t", "{\"through\": [[0, 0, 1], [0, 0]], \"on\": \"ball.npz\"}", "place 1"}, {"t", "{\"through\": [[0, 0, 1], [0, 0, 1]], \"on\": \"ball.npz\"}", "are one"}, {"t", "{\"through\": [[0, 0, 1], [0, 1, 1]]}", "on is"},
        {"t", "{\"through\": [[0, 0, 1], [0, 1, 1]], \"on\": \"ball.npz\", \"wide\": -1}", "metres"}, {"r", "{\"path\": \"ball.npz\", \"on\": \"ball.npz\"}", "no array o"}, {"r", "{\"path\": \"rag.glb\", \"on\": \"ball.npz\"}", "is no .npz"},
        {"r", "{\"on\": \"ball.npz\"}", "path is an .npz"}, {"s", "{\"path\": \"three.npz\", \"floor\": 0.2}", NULL},
        {"s", "{\"path\": \"pair.npz\", \"floor\": 0}", "is not one tube"},
        {"s", "{\"path\": \"hung.npz\", \"gravity\": [0, 1]}", "gravity is a number"}, {"s", "{\"path\": \"hung.npz\", \"gravity\": \"low\"}", "gravity is a number"},
    };
    int bad = 0;
    for (size_t i = 0; i < sizeof ALL / sizeof *ALL; i++) {
        Mem own;
        mem_open(&own);
        const Json ask = read_ask(&own, ALL[i][1]);
        const DrapeAsker by = {reads, NULL, s, 2};
        DrapeAnswer a = {0};
        DrapeLine l;
        DrapeSeen r;
        const char *why = ALL[i][0][0] == 's' ? drape_asked(&own, &ask, &by, &a) : ALL[i][0][0] == 't' ? drape_line_asked(&own, &ask, &by, &l) : drape_rays_asked(&own, &ask, &by, &r);
        // One is done or not, but never in silence: what is done is told by the same words.
        bool is = ALL[i][2] ? why && strstr(why, ALL[i][2]) : why || a.wrong.n;
        for (size_t k = 0; !why && ALL[i][2] && k < a.wrong.n; k++) is |= strstr(AT(a.wrong, k).what, ALL[i][2]) != NULL;
        if (!is) { printf("%s: %s\n", ALL[i][1], why ? why : "it was done"); for (size_t k = 0; !why && k < a.wrong.n; k++) printf("  %s\n", AT(a.wrong, k).what); bad++; }
        mem_close(&own);
    }
    printf("refused: %zu, %d bad\n", sizeof ALL / sizeof *ALL, bad);
    return bad != 0;
}
static int taut(Shelf1 *s) {
    int bad = 0;
    Mem *m = &s->m;
    const Rag fine = ball(m, 64, 0.2f, 0.f, 0);
    keep(s, "fine.npz", &fine);
    static const struct { const char *ask; double long_; } ALL[] = {
        {"{\"through\": [[-0.6, 0, -0.1], [0, 0, 0.25], [0.6, 0, -0.1]], \"on\": \"fine.npz\", \"wide\": 0.02}", 1.3495},          // two tangents of .5745 and what is between them
        {"{\"through\": [[0.25, 0, 0], [0, 0.25, 0], [-0.25, 0, 0], [0, -0.25, 0]], \"closed\": true, \"on\": \"fine.npz\"}", 1.2629},
        {"{\"through\": [[0.3, -1, 0], [0.3, 1, 0]], \"on\": \"fine.npz\"}", 2.},
    };
    for (size_t i = 0; i < 3; i++) {
        Mem own;
        mem_open(&own);
        const Json ask = read_ask(&own, ALL[i].ask);
        DrapeLine l[2];
        const char *why = NULL;
        for (int k = 0; k < 2 && !why; k++) why = drape_line_asked(&own, &ask, &(DrapeAsker){reads, NULL, s, k ? 7u : 1u}, &l[k]);
        if (why || fabs((double)l[0].long_ - ALL[i].long_) > 0.012 || l[0].file.n != l[1].file.n || memcmp(l[0].file.p, l[1].file.p, l[0].file.n)) { printf("%s: %s %g\n", ALL[i].ask, why ? why : "long", why ? 0. : (double)l[0].long_); bad++; }
        mem_close(&own);
    }
    uint32_t seed = 7;
    V3s o = {0}, d = {0};
    for (int i = 0; i < 3000; i++) {
        V3 p[2];
        for (int k = 0; k < 2; k++) for (int c = 0; c < 3; c++) p[k].c[c] = (float)(next(&seed) % 2001) / 1000.f - 1.f;
        PUSH(m, o, len(p[0]) > 0.3f ? p[0] : v3(0.f, 0.f, 1.f));
        PUSH(m, d, sub(mul(p[1], 0.3f), AT(o, o.n - 1)));
    }
    AT(d, 5) = v3(0.f, 0.f, 0.f);
    AT(o, 6) = v3(NAN, 0.f, 0.f);
    ImportArray a[2] = {{.name = "o", .p = (const uint8_t *)o.p, .rows = o.n, .deep = 1, .each = 3, .kind = 'f', .size = 4}, {.name = "d", .p = (const uint8_t *)d.p, .rows = d.n, .deep = 1, .each = 3, .kind = 'f', .size = 4}};
    PUSH(m, s->files, ((Kept){"rays.npz", import_npz_of(m, a, 2)}));
    PUSH(m, s->files, ((Kept){"near.npz", import_npz_of(m, a, 1)}));
    for (int near = 0; near < 2; near++) {
        const Json ask = read_ask(m, near ? "{\"path\": \"near.npz\", \"on\": [\"fine.npz\"]}" : "{\"path\": \"rays.npz\", \"on\": [\"fine.npz\"]}");
        DrapeSeen r[2];
        for (int k = 0; k < 2; k++) if (drape_rays_asked(m, &ask, &(DrapeAsker){reads, NULL, s, k ? 7u : 1u}, &r[k])) { puts("no rays"); return 1; }
        ImportArrays all = {0};
        if (r[0].file.n != r[1].file.n || memcmp(r[0].file.p, r[1].file.p, r[0].file.n) || import_arrays(m, r[0].file.p, r[0].file.n, NULL, 0, &all) || all.n != 5) { puts("rays: another on seven threads"); return 1; }
        for (size_t i = 0; i < o.n; i++) {
            const double t = import_at(&AT(all, 0), i, 0, 0), body = import_at(&AT(all, 3), i, 0, 0);
            const V3 from = AT(o, i), way = len(AT(d, i)) > 0.f ? unit(AT(d, i)) : AT(d, i);
            const double b = (double)dot(from, way), c = (double)dot(from, from) - 0.04, in = b * b - c, is = i == 6 || (!near && i == 5) ? INFINITY : near ? (double)len(from) - 0.2 : in > 0. && b < 0. ? -b - sqrt(in) : INFINITY;
            // The ball has sides: at its rim either may be so.
            if ((isfinite(is) != isfinite(t) && fabs(in) > 1e-4) || (isfinite(is) && isfinite(t) && fabs(in) > 1e-3 && fabs(is - t) > 0.003) || isfinite(t) != (body == 0.)) { printf("ray %zu: %g, not %g\n", i, t, is); bad++; }
        }
    }
    printf("taut: %d bad\n", bad);
    return bad != 0;
}
static int spoilt(Shelf1 *s, uint32_t from, uint32_t n) {
    static const char *const ASKS[] = {"{\"path\": \"x\", \"on\": \"ball.npz\", \"floor\": -0.2, \"rough\": true}", "{\"path\": \"rag.npz\", \"on\": \"x\", \"rough\": true}", "{\"path\": \"rag.npz\", \"data\": \"x\", \"floor\": 0, \"rough\": true, \"finer\": 1}",
        "{\"path\": \"x\", \"floor\": -0.5, \"rough\": true, \"thick\": 0.01}", "{\"path\": \"x\", \"on\": \"ball.npz\"}", "{\"path\": \"x\", \"on\": \"ball.npz\", \"floor\": -1, \"rough\": true, \"folds\": 7}"};
    size_t done = 0;
    for (uint32_t i = from; i < n; i++) {
        uint32_t seed = i * 7919u + 3u;
        Mem own;
        mem_open(&own);
        Shelf1 with = {.files = COPY_OF(&own, s->files)};
        const Kept of = AT(s->files, next(&seed) % s->files.n);
        Bytes b = COPY_OF(&own, of.b);
        const uint32_t times = 1 + next(&seed) % 6;
        for (uint32_t k = 0; k < times; k++) {
            // Numbers mostly: a place in the list, and a power of two that is none.
            const size_t high = next(&seed), at = ((high << 12) ^ next(&seed)) % b.n;
            const uint32_t how = next(&seed);
            if (how % 2) AT(b, at) = (uint8_t)(how >> 8); else AT(b, at) ^= (uint8_t)(1u << (how >> 1) % 8);
        }
        const uint32_t cut = next(&seed);
        if (cut % 9 == 0) b.n = cut / 9 % b.n;
        PUSH(&own, with.files, ((Kept){"x", b}));
        const char *text = ASKS[next(&seed) % 6];
        const Json ask = read_ask(&own, text);
        const DrapeAsker by = {reads, NULL, &with, 2};
        DrapeAnswer a = {0};
        DrapeSeen r;
        const char *why = text[0] && strstr(text, "thick") == NULL && next(&seed) % 7 == 0 ? drape_rays_asked(&own, &ask, &by, &r) : drape_asked(&own, &ask, &by, &a);
        if (why && !*why) { printf("%u: refused without a reason\n", i); return 1; }
        done += !why;
        mem_close(&own);
    }
    printf("spoilt: %u, %zu of them done\n", n - from, done);
    return n <= from;
}
/// One sleeve in linen and in wool: linen is creased small and sharp, wool lies in fewer, rounder folds. By how often a line along it turns from out to in.
static int stuffs(void) {
    static const char *const OF[] = {"linen", "wool"};
    double bent[2] = {0};
    int bad = 0;
    for (int i = 0; i < 2; i++) {
        Mem own;
        mem_open(&own);
        Shelf1 s = {0};
        mem_open(&s.m);
        const Rag arm = limb(&own, 1.2, 0., 0., 0.5);
        Rag r = limb(&own, 1.2, 0.012, 0.01, 0.5);
        for (uint32_t j = 0; j < ROUND_LIMB; j++) { PUSH(&own, r.pin, j); PUSH(&own, r.pin, (RINGS_LIMB - 1) * ROUND_LIMB + j); }
        r.pair[0] = 0.3f; r.pair[1] = 0.05f;
        keep(&s, "arm.npz", &arm);
        keep(&s, "x.npz", &r);
        const Json ask = read_ask(&own, drape_why(&own, "{\"path\": \"x.npz\", \"on\": \"arm.npz\", \"fabric\": \"%s\"}", OF[i]));
        DrapeAnswer a = {0};
        DrapeFile f;
        const char *why = drape_asked(&own, &ask, &(DrapeAsker){reads, NULL, &s, 3u}, &a);
        if (why || (why = drape_read(&own, a.file.p, a.file.n, false, 1., &f))) { printf("stuff %s: %s\n", OF[i], why); bad++; }
        else {
            for (uint32_t j = 0; j < ROUND_LIMB; j++) for (uint32_t k = 1, was = 0; k + 1 < RINGS_LIMB; k++) {
                const size_t v = k * ROUND_LIMB + j, l = k * ROUND_LIMB + (j + ROUND_LIMB - 1) % ROUND_LIMB, o = k * ROUND_LIMB + (j + 1) % ROUND_LIMB;
                const D3 up = AT(f.at, v + ROUND_LIMB), down = AT(f.at, v - ROUND_LIMB), n = dcross(dsub(up, down), dsub(AT(f.at, o), AT(f.at, l)));
                const double off = ddot(dsub(dmul(dadd(up, down), 0.5), AT(f.at, v)), n) / most(dlen(n), 1e-12);
                const uint32_t is = off > 1.5e-4 ? 1 : off < -1.5e-4 ? 2 : 0;
                bent[i] += is && was && is != was;
                if (is) was = is;
            }
            bent[i] /= (double)ROUND_LIMB;
        }
        mem_close(&s.m);
        mem_close(&own);
    }
    printf("stuffs: linen turns %.1f times, wool %.1f\n", bent[0], bent[1]);
    if (!(bent[0] > bent[1] * 1.15)) { printf("stuffs: one cloth\n"); bad++; }
    return bad;
}
int main(int n, char **of) {
    const char *what = n > 1 ? of[1] : "falls";
    const int only = n > 2 ? atoi(of[2]) : 0;
    Shelf1 s;
    filled(&s);
    const int bad = !strcmp(what, "falls") ? falls(&s) : !strcmp(what, "held") ? held((size_t)only) : !strcmp(what, "sleeve") ? sleeves((size_t)only) : !strcmp(what, "stuffs") ? stuffs() : !strcmp(what, "gathers") ? gathers(&s, (size_t)only) : !strcmp(what, "pleats") ? pleats((size_t)only) : !strcmp(what, "layers") ? layers(&s, (size_t)only) : !strcmp(what, "poles") ? poles(only) : !strcmp(what, "hauled") ? hauled(only) : !strcmp(what, "corners") ? corners(only) : !strcmp(what, "refused") ? refused(&s) : !strcmp(what, "taut") ? taut(&s) : !strcmp(what, "spoilt") ? spoilt(&s, n > 3 ? (uint32_t)atoi(of[3]) : 0, only ? (uint32_t)only : 100) : 2;
    mem_close(&s.m);
    return bad;
}
