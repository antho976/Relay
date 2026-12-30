// Heads made here by a few lines of distances, given a face, for the tools that find memory errors and threads that clash (check.sh). Whole recipes of it: call/test.c.
//   test head           a head pushed out of a ball, closed, its eyes stuck through the skin: it gets every shape, lids and lips meet, nothing comes through, the jaw turns about its hinge
//   test open           the same with a mouth that is open already and has walls: it is not cut again, and the walls go with the lip they lead to
//   test stalk          lips that hang together by a stalk before the corner of the mouth: it is cut through too, and nothing there tears or is left open
//   test told           shapes spoilt by hand are told, each by its own word, and only those
//   test refused        no head, no eyes, one eye, turned aside, a mouth in the air: each with its reason
//   test ball           the ball points lie on, and numbers a b = c by rows
//   test broken <n>     n heads with holes, faces twice, points astray, eyes of any size anywhere: done, or refused with a reason
//   test race <n>       n threads, each with a head
// run: head
// run: open
// run: stalk
// run: told
// run: refused
// run: ball
// run: broken 6
// threads: race 3
#include "mimic/in.h"
#include <pthread.h>

#define SAY(...) do { printf(__VA_ARGS__); putchar('\n'); exit(1); } while (0)
static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static float some(uint32_t *s) { return (float)(next(s) % 65536) / 65535.f; }

// ---- a head, in centimetres from between its eyes
static const V3 EYE = {{3.2f, -7.2f, 0.f}};
static const float BIG = 1.2f;
static float mixed(float a, float b, float k) { const float h = withinf(0.5f + 0.5f * (b - a) / k, 0.f, 1.f); return b + (a - b) * h - k * h * (1.f - h); }
static float egg(V3 p, V3 c, V3 r) { const V3 d = sub(p, c), q = v3(d.c[0] / r.c[0], d.c[1] / r.c[1], d.c[2] / r.c[2]); const float l = len(q), g = len(v3(q.c[0] / r.c[0], q.c[1] / r.c[1], q.c[2] / r.c[2])); return l * (l - 1.f) / mostf(g, 1e-6f); }
static float bar(V3 p, V3 a, V3 b, float r, float to) { const V3 d = sub(b, a); const float t = withinf(dot(sub(p, a), d) / dot(d, d), 0.f, 1.f); return len(sub(p, add(a, mul(d, t)))) - (r + (to - r) * t); }
static V3 lip(float t) { return v3(2.65f * t, -10.35f + 1.35f * t * t, -7.05f - 0.1f * t + 0.12f * sinf(3.1f * t)); }
static float lips(V3 p, V3 off, float rise, float r, float to) { float d = FAR_OFF; for (int i = 0; i < 6; i++) { const float a = (float)i / 6.f, b = (float)(i + 1) / 6.f; V3 x = add(lip(a), off), y = add(lip(b), off); x.c[2] += rise * (1.f - a); y.c[2] += rise * (1.f - b); d = leastf(d, bar(p, x, y, r + (to - r) * a, r + (to - r) * b)); } return d; }
static float head(V3 p) {
    p.c[0] = fabsf(p.c[0]);
    float d = egg(p, v3(0.f, 1.f, 3.3f), v3(7.3f, 9.4f, 8.4f));
    d = mixed(d, egg(p, v3(0.f, -2.7f, -4.2f), v3(5.9f, 6.7f, 7.4f)), 2.f);
    d = mixed(d, bar(p, v3(0.f, -8.3f, 0.9f), v3(0.f, -10.6f, -3.6f), 0.95f, 0.95f), 1.1f);
    d = mixed(d, egg(p, v3(0.f, -7.2f, -7.f), v3(3.4f, 2.7f, 3.f)), 1.6f);
    d = mixed(d, len(sub(p, v3(0.f, -8.4f, -9.9f))) - 1.3f, 1.4f);
    d = mixed(d, lips(p, v3(0.f, 0.34f, 0.f), 0.40f, 0.5f, 0.22f), 0.4f); d = mixed(d, lips(p, v3(0.f, 0.34f, 0.f), -0.48f, 0.58f, 0.22f), 0.4f);
    d = -mixed(-d, lips(p, v3(0.f, -0.12f, 0.f), 0.f, 0.13f, 0.07f), 0.12f);
    d = -mixed(-d, egg(p, add(EYE, v3(0.f, -2.2f, 0.f)), v3(2.f, 1.75f, 1.05f)), 1.f);
    // A lid's shell over the ball, and in it an opening down to a little under the ball's face.
    { const float far = len(sub(p, EYE)), x = (p.c[0] - EYE.c[0]) / 1.45f, z = p.c[2] - 0.1f * (p.c[0] - EYE.c[0]), k = 1.f - x * x, lens = 0.8f * mostf(z - 0.5f * k, -0.42f * k - z);
      d = mixed(d, -mixed(BIG + 0.27f - far, -p.c[1] - 6.9f, 0.3f), 0.45f);
      d = -mixed(-d, mostf(far - BIG - 0.8f, mostf(lens, BIG - 0.22f - far)), 0.1f); }
    return mostf(d, -13.f - p.c[2]);
}
static uint32_t grid(uint32_t round, uint32_t i, uint32_t j) { return 1 + (i - 1) * round + j % round; }
static void ball(Mem *m, V3s *at, Tris *t, V3 mid, float r, uint32_t round, uint32_t rows) {
    const uint32_t k = (uint32_t)at->n, end = k + 1 + (rows - 1) * round;
    PUSH(m, *at, add(mid, v3(0.f, 0.f, r)));
    for (uint32_t i = 1; i < rows; i++) for (uint32_t j = 0; j < round; j++) { const float u = 3.14159265f * (float)i / (float)rows, a = 6.2831853f * (float)j / (float)round; PUSH(m, *at, add(mid, v3(r * sinf(u) * sinf(a), -r * sinf(u) * cosf(a), r * cosf(u)))); }
    PUSH(m, *at, add(mid, v3(0.f, 0.f, -r)));
    for (uint32_t j = 0; j < round; j++) {
        PUSH(m, *t, ((Tri){{k, k + grid(round, 1, j), k + grid(round, 1, j + 1)}})); PUSH(m, *t, ((Tri){{end, k + grid(round, rows - 1, j + 1), k + grid(round, rows - 1, j)}}));
        for (uint32_t i = 1; i + 1 < rows; i++) { PUSH(m, *t, ((Tri){{k + grid(round, i, j), k + grid(round, i + 1, j), k + grid(round, i + 1, j + 1)}})); PUSH(m, *t, ((Tri){{k + grid(round, i, j), k + grid(round, i + 1, j + 1), k + grid(round, i, j + 1)}})); }
    }
}
enum { ROUND = 132, ROWS = 140, SKIN = 2 + (ROWS - 1) * ROUND };
/// A stalk between two faces: both are taken out and their edges joined by six.
static void grown_together(Mem *m, V3s at, Tris *t, Ids *mat, V3 up, V3 low) {
    size_t f[2] = {0, 0}, k = 0; const V3 to[2] = {up, low}; float best[2] = {FAR_OFF, FAR_OFF};
    for (size_t i = 0; i < t->n; i++) for (int s = 0; s < 2; s++) { const Tri x = t->p[i]; const float d = len(sub(mul(add(add(at.p[x.v[0]], at.p[x.v[1]]), at.p[x.v[2]]), 1.f / 3.f), to[s])); if (d < best[s]) { best[s] = d; f[s] = i; } }
    const Tri a = t->p[f[0]], b = t->p[f[1]]; float least_ = FAR_OFF;
    for (size_t j = 0; j < 3; j++) { float d = 0.f; for (size_t i = 0; i < 3; i++) d += len(sub(at.p[a.v[i]], at.p[b.v[(j + 3 - i) % 3]])); if (d < least_) { least_ = d; k = j; } }
    for (size_t i = 0; i < 3; i++) {
        const uint32_t a0 = a.v[i], a1 = a.v[(i + 1) % 3], b0 = b.v[(k + 3 - i) % 3], b1 = b.v[(k + 2 - i + 3) % 3]; const Tri x = {{a0, a1, b1}}, y = {{a0, b1, b0}};
        if (i < 2) { t->p[f[i]] = x; PUSH(m, *t, y); PUSH(m, *mat, 0); } else { PUSH(m, *t, x); PUSH(m, *mat, 0); PUSH(m, *t, y); PUSH(m, *mat, 0); }
    }
}
static bool stalk;
static Figure made(Mem *m, bool eyes) {
    Figure f = {.name = "SK_Head"}; V3s at = {0}; Tris t = {0}; Ids mat = {0}; const V3 mid = v3(0.f, 0.f, -4.5f);
    ball(m, &at, &t, mimic_none(), 1.f, ROUND, ROWS);
    // More of its rows where the face is.
    for (size_t v = 0; v < at.n; v++) { const V3 q = at.p[v]; const float w = sqrtf(q.c[0] * q.c[0] + q.c[1] * q.c[1]), a = atan2f(q.c[0], -q.c[1]), b = a - 0.6f * sinf(a); at.p[v] = v3(w * sinf(b), -w * cosf(b), q.c[2]); }
    // Pushed out to where the head's surface lies.
    for (size_t v = 0; v < at.n; v++) { float r = 20.f; const V3 way = at.p[v]; for (int i = 0; i < 160; i++) { const float d = head(add(mid, mul(way, r))); if (d < 0.004f) break; r -= mostf(0.6f * d, 0.004f); } at.p[v] = add(mid, mul(way, mostf(r, 0.5f))); }
    for (size_t i = 0; i < t.n; i++) PUSH(m, mat, 0);
    if (stalk) { const V3 l = lip(0.72f); grown_together(m, at, &t, &mat, add(l, v3(0.f, -0.1f, 0.3f)), add(l, v3(0.f, -0.1f, -0.3f))); }
    for (int e = 0; eyes && e < 2; e++) ball(m, &at, &t, v3(e ? -EYE.c[0] : EYE.c[0], EYE.c[1], EYE.c[2]), BIG, 24, 16);
    while (mat.n < t.n) PUSH(m, mat, 1);
    for (size_t v = 0; v < at.n; v++) at.p[v] = mul(add(at.p[v], v3(0.f, 0.f, 13.f)), 0.01f);
    f.mesh = mesh_of_tris(m, at, t);
    { Data d = {.kind = OF_U32}; d.u32 = mat; open_layer(m, &f.mesh, "mat", BY_FACE, d); }
    PUSH(m, f.mats, "Skin"); PUSH(m, f.mats, "Eye");
    PUSH(m, f.joints, ((Joint){"root", NO_BONE, TRS_HERE}));
    for (size_t v = 0; v < at.n; v++) PUSH(m, f.skin, rig_whole(0));
    return f;
}
static const MimicAsk PLAIN = {.ball = "Eye", .teeth = true};
static const Morph *shape(const Figure *f, const char *name) { for (size_t i = 0; i < f->morphs.n; i++) if (!strcmp(f->morphs.p[i].name, name)) return &f->morphs.p[i]; SAY("it has no %s", name); }
static V3 goes(const Morph *s, size_t v) { V3 d = mimic_none(); for (size_t i = 0; i < s->moves.n; i++) if (s->moves.p[i].v == v) d = add(d, s->moves.p[i].by); return d; }
static void sound(const Figure *f) {
    for (size_t c = 0; c < f->mesh.corners.n; c++) if (f->mesh.corners.p[c] >= f->mesh.at.n) SAY("a face has a corner that is none of its points");
    if (f->skin.n != f->mesh.at.n) SAY("%zu points, %zu of them held", f->mesh.at.n, f->skin.n);
    for (size_t v = 0; v < f->skin.n; v++) { float all = 0.f; for (int k = 0; k < HANGS; k++) { all += f->skin.p[v].c[k].by; if (f->skin.p[v].c[k].by > 0.f && f->skin.p[v].c[k].bone >= f->joints.n) SAY("a point hangs on no bone"); } if (fabsf(all - 1.f) > 1e-3f) SAY("a point is held by %g", (double)all); }
    for (size_t i = 0; i < f->morphs.n; i++) for (size_t j = 0; j < f->morphs.p[i].moves.n; j++) { const Move x = f->morphs.p[i].moves.p[j]; if (x.v >= f->mesh.at.n || !(len(x.by) < 1e6f)) SAY("%s moves point %u by %g", f->morphs.p[i].name, x.v, (double)len(x.by)); }
    for (size_t i = 0; i < f->mesh.layers.n; i++) if (!strcmp(f->mesh.layers.p[i].name, LAYER)) SAY("it kept the layer it was made with");
}
static Figure faced(Mem *m, unsigned threads) { const char *why = NULL; Figure f = made(m, true); if (!mimic_make(m, skull_lore(m, threads), &PLAIN, &f, threads, &why)) SAY("no face: %s", why); return f; }
static void one_head(unsigned threads) {
    Mem own, *m = &own; mem_open(m);
    const Figure f = faced(m, threads);
    sound(&f);
    if (f.notes.n) SAY("a note: %s", f.notes.p[0]);
    for (int i = 0; i < SPEAK_SHAPES; i++) (void)shape(&f, speak_NAMES[i]);
    if (rig_joint(&f, "eye_l") == NO_BONE || rig_joint(&f, "eye_r") == NO_BONE || rig_joint(&f, "head") == NO_BONE) SAY("it has no bones for its eyes");
    const MimicLooks l = mimic_looks(m, &f, threads);
    for (size_t i = 0; i < l.n; i++) if (l.p[i].bare > 0.f || l.p[i].sunk > 0.f || l.p[i].through > 0.f) SAY("%s: %g mm2 bare, %g mm in the eye, %g mm of teeth out", l.p[i].shape, (double)l.p[i].bare * 1e6, (double)l.p[i].sunk * 1e3, (double)l.p[i].through * 1e3);
    if (mimic_judge(m, &f, threads).n) SAY("it is told: %s", mimic_judge(m, &f, threads).p[0].message);
    // The chin goes down and back, the brow stays, and what the jaw holds keeps its size.
    const Morph *jaw = shape(&f, "jawOpen"); size_t chin = 0, brow = 0; const V3 c = v3(0.f, -0.1f, 0.03f), b = v3(0.f, -0.09f, 0.16f);
    for (size_t v = 0; v < f.mesh.at.n; v++) { if (len(sub(f.mesh.at.p[v], c)) < len(sub(f.mesh.at.p[chin], c))) chin = v; if (len(sub(f.mesh.at.p[v], b)) < len(sub(f.mesh.at.p[brow], b))) brow = v; }
    const V3 went = goes(jaw, chin);
    if (!(went.c[2] < -0.015f && went.c[1] > 0.f) || len(goes(jaw, brow)) > 1e-4f) SAY("the chin goes (%g, %g, %g), the brow %g", (double)went.c[0], (double)went.c[1], (double)went.c[2], (double)len(goes(jaw, brow)));
    for (size_t i = 0; i + 1 < f.morphs.n; i++) { const size_t n = strlen(f.morphs.p[i].name); if (n > 4 && !strcmp(f.morphs.p[i].name + n - 4, "Left")) { char other[64]; (void)snprintf(other, sizeof other, "%.*sRight", (int)n - 4, f.morphs.p[i].name); float a = 0.f, z = 0.f; const Morph *r = shape(&f, other); for (size_t j = 0; j < f.morphs.p[i].moves.n; j++) a += len(f.morphs.p[i].moves.p[j].by); for (size_t j = 0; j < r->moves.n; j++) z += len(r->moves.p[j].by); if (!(a < 1.35f * z && z < 1.35f * a)) SAY("%s goes %g in all and %s %g", f.morphs.p[i].name, (double)a, other, (double)z); } }
    printf("%zu shapes on %zu faces\n", f.morphs.n, faces_of(&f.mesh));
    mem_close(m);
}
/// Its own mouth, taken for one a file brought: made once, its shapes gone.
static void again(void) {
    Mem own, *m = &own; const char *why = NULL; mem_open(m);
    Figure f = faced(m, 1); const size_t had = faces_of(&f.mesh);
    f.morphs = (Morphs){0};
    if (!mimic_make(m, skull_lore(m, 1), &PLAIN, &f, 1, &why)) SAY("no face the second time: %s", why);
    sound(&f);
    if (faces_of(&f.mesh) != had) SAY("a mouth that was open got %zd faces more", (ptrdiff_t)(faces_of(&f.mesh) - had));
    const Morph *jaw = shape(&f, "jawOpen"); V3s to = COPY_OF(m, f.mesh.at); float worst = 0.f; size_t where = 0;
    for (size_t i = 0; i < jaw->moves.n; i++) to.p[jaw->moves.p[i].v] = add(to.p[jaw->moves.p[i].v], jaw->moves.p[i].by);
    for (size_t c0 = 0; c0 < f.mesh.corners.n; c0++) { const uint32_t a = f.mesh.corners.p[c0], b = f.mesh.corners.p[c0 - c0 % 3 + (c0 % 3 + 1) % 3]; const float by = len(sub(to.p[a], to.p[b])) - len(sub(f.mesh.at.p[a], f.mesh.at.p[b])); if (by > worst) { worst = by; where = a; } }
    if (worst > 0.017f) SAY("a wall is torn: an edge grows by %.1f mm when the jaw opens, at (%.3f, %.3f, %.3f)", (double)worst * 1e3, (double)f.mesh.at.p[where].c[0], (double)f.mesh.at.p[where].c[1], (double)f.mesh.at.p[where].c[2]);
    const RigFindings l = mimic_judge(m, &f, 1);
    if (l.n) SAY("it is told: %s", l.p[0].message);
    printf("no edge grows by more than %.1f mm, the most at (%.3f, %.3f, %.3f)\n", (double)worst * 1e3, (double)f.mesh.at.p[where].c[0], (double)f.mesh.at.p[where].c[1], (double)f.mesh.at.p[where].c[2]);
    mem_close(m);
}
static void spoilt(void) {
    Mem own, *m = &own; mem_open(m);
    const Figure f = faced(m, 1); const char *const WORD[4] = {"lids", "eye", "teeth", "under the jaw"};
    for (int k = 0; k < 4; k++) {
        Figure g = f; g.morphs = (Morphs){0};
        for (size_t i = 0; i < f.morphs.n; i++) {
            Morph s = f.morphs.p[i]; const bool lid = !strcmp(s.name, "eyeBlinkLeft");
            if ((k < 2 && lid) || (k == 2 && !strcmp(s.name, "jawForward")) || (k == 3 && !strcmp(s.name, "jawOpen"))) {
                s.moves = COPY_OF(m, s.moves);
                const Ids *mat = open_ids(&f.mesh, "mat", BY_FACE); Flags tooth = {0}; SIZED(m, tooth, f.mesh.at.n); FILL(tooth, 0);
                for (size_t c = 0; c < f.mesh.corners.n; c++) tooth.p[f.mesh.corners.p[c]] |= !strcmp(f.mats.p[mat->p[c / 3]], "Teeth");
                for (size_t j = 0; j < s.moves.n; j++) {
                    Move *x = &s.moves.p[j]; if (k == 0) x->by = mul(x->by, 0.5f);
                    if (k == 1) x->by = add(x->by, v3(0.f, 0.006f, 0.f));
                    if (k == 2 && tooth.p[x->v]) x->by.c[1] -= 0.022f;
                    if (k == 3 && !tooth.p[x->v] && f.mesh.at.p[x->v].c[1] > -0.075f) x->by = mimic_none();
                }
            }
            PUSH(m, g.morphs, s);
        }
        const RigFindings l = mimic_judge(m, &g, 1); bool said = false;
        for (size_t i = 0; i < l.n; i++) said |= strstr(l.p[i].message, WORD[k]) != NULL;
        if (!said) SAY("spoilt so that \"%s\" is to be told: %zu things told%s%s", WORD[k], l.n, l.n ? ", the first " : "", l.n ? l.p[0].message : "");
        printf("%s\n", l.p[0].message);
    }
    mem_close(m);
}
static void refused(void) {
    Mem own, *m = &own; mem_open(m); const HeadLore *l = skull_lore(m, 1);
    static const struct { const char *how, *word; } ALL[7] = {{"nothing", "none yet"}, {"no eyes", "eye"}, {"one eye", "eye"}, {"turned", "beside"}, {"a mouth in the air", "off its skin"}, {"one corner twice", "one place"}, {"flat eyes", "ball"}};
    for (int k = 0; k < 7; k++) {
        Figure f = made(m, k != 1); MimicAsk ask = PLAIN; const char *why = NULL; MimicSaid s = {.name = "mouth"};
        if (k == 0) f = (Figure){0};
        if (k == 2) { Ids c = {0}, mat = {0}; const Ids *was = open_ids(&f.mesh, "mat", BY_FACE); for (size_t t = 0; t < faces_of(&f.mesh); t++) if (f.mesh.at.p[f.mesh.corners.p[t * 3]].c[0] > 0.f || !was->p[t]) { for (int i = 0; i < 3; i++) PUSH(m, c, f.mesh.corners.p[t * 3 + (size_t)i]); PUSH(m, mat, was->p[t]); } Tris t = {0}; for (size_t i = 0; i < c.n; i += 3) PUSH(m, t, ((Tri){{c.p[i], c.p[i + 1], c.p[i + 2]}})); f.mesh = mesh_of_tris(m, f.mesh.at, t); Data d = {.kind = OF_U32}; d.u32 = mat; open_layer(m, &f.mesh, "mat", BY_FACE, d); }
        for (size_t v = 0; k == 3 && v < f.mesh.at.n; v++) { const V3 p = f.mesh.at.p[v]; f.mesh.at.p[v] = v3(-p.c[1], p.c[0], p.c[2]); }
        if (k == 4) { PUSH(m, s.at, v3(-0.02f, -0.3f, 0.05f)); PUSH(m, s.at, v3(0.02f, -0.3f, 0.05f)); PUSH(m, ask.said, s); }
        if (k == 5) { PUSH(m, s.at, v3(0.00001f, -0.1035f, 0.0594f)); PUSH(m, s.at, v3(-0.00001f, -0.1035f, 0.0594f)); PUSH(m, ask.said, s); }
        for (size_t v = 0; k == 6 && v < f.mesh.at.n; v++) if (v > SKIN - 1) f.mesh.at.p[v].c[1] = -0.085f;
        if (mimic_make(m, l, &ask, &f, 1, &why)) SAY("%s: it got a face", ALL[k].how);
        if (!why || !strstr(why, ALL[k].word)) SAY("%s: \"%s\" says nothing of \"%s\"", ALL[k].how, why ? why : "", ALL[k].word);
        printf("%s: %s\n", ALL[k].how, why);
    }
    mem_close(m);
}
static void balls(void) {
    Mem own, *m = &own; uint32_t s = 5; mem_open(m);
    for (int k = 0; k < 40; k++) {
        V3s p = {0}; V3 mid; float r; const V3 c = v3(some(&s) - 0.5f, some(&s) - 0.5f, 1.5f * some(&s)); const float big = 0.01f + 0.1f * some(&s);
        for (int i = 0; i < 60; i++) { const float a = 6.28f * some(&s), z = 1.f - some(&s) * 1.2f, w = sqrtf(mostf(1.f - z * z, 0.f)); PUSH(m, p, add(c, mul(v3(w * cosf(a), -z, w * sinf(a)), big))); }
        if (!mimic_ball(p, &mid, &r) || len(sub(mid, c)) > 0.02f * big || fabsf(r - big) > 0.02f * big) SAY("a ball of %g m is read as one of %g, %g m off", (double)big, (double)r, (double)len(sub(mid, c)));
        enum { N = 9 }; double a[N * N], was[N * N], x[N], b[N];
        for (int i = 0; i < N * N; i++) a[i] = was[i] = (double)some(&s) - 0.5;
        for (int i = 0; i < N; i++) x[i] = (double)some(&s);
        for (int i = 0; i < N; i++) { b[i] = 0.; for (int j = 0; j < N; j++) b[i] += was[i * N + j] * x[j]; }
        if (!mimic_solved(m, a, b, N, 1)) SAY("nine numbers are not solved");
        for (int i = 0; i < N; i++) { double sum = 0.; for (int j = 0; j < N; j++) sum += was[i * N + j] * (b[j] - x[j]); if (!(fabs(sum) < 1e-9)) SAY("nine numbers are solved %g off", sum); }
    }
    V3s one = {0}; V3 mid; float r; for (int i = 0; i < 9; i++) PUSH(m, one, v3(1.f, 2.f, 3.f));
    if (mimic_ball(one, &mid, &r)) SAY("one place is a ball");
    puts("forty balls, forty times nine numbers");
    mem_close(m);
}
static void broken(int n, uint32_t s) {
    int done = 0; Mem own, *m = &own, base; mem_open(&base); const HeadLore *l = skull_lore(&base, 1);
    for (int k = 0; k < n; k++) {
        const char *why = NULL; mem_open(m);
        Figure f = made(m, true); Tris t = {0}; Ids mat = {0}; const Ids *was = open_ids(&f.mesh, "mat", BY_FACE); const float holes = 0.15f * some(&s) * some(&s), off = 0.004f * some(&s), astray = 0.002f * some(&s), move = some(&s) < 0.4f ? 0.03f : 0.f;
        const V3 by = mul(v3(some(&s) - 0.5f, some(&s) - 0.5f, some(&s) - 0.5f), move); const float grow = move > 0.f ? 0.4f + 1.6f * some(&s) : 1.f;
        for (size_t i = 0; i < faces_of(&f.mesh); i++) { const Tri x = {{f.mesh.corners.p[i * 3], f.mesh.corners.p[i * 3 + 1], f.mesh.corners.p[i * 3 + 2]}}; if (some(&s) < holes) continue; for (int two = some(&s) < 0.02f ? 2 : 1; two; two--) { PUSH(m, t, x); PUSH(m, mat, was->p[i]); } if (some(&s) < 0.01f) { PUSH(m, t, ((Tri){{x.v[0], x.v[1], x.v[1]}})); PUSH(m, mat, was->p[i]); } }
        for (size_t v = 0; v < f.mesh.at.n; v++) {
            V3 *p = &f.mesh.at.p[v];
            if (v >= SKIN) { const V3 c = mul(v3(p->c[0] > 0.f ? EYE.c[0] : -EYE.c[0], EYE.c[1], EYE.c[2] + 13.f), 0.01f); *p = add(add(c, mul(sub(*p, c), grow)), by); }
            p->c[0] += off * (some(&s) - 0.5f); p->c[1] += off * (some(&s) - 0.5f); p->c[2] += off * (some(&s) - 0.5f);
            if (some(&s) < astray) *p = mul(*p, 1.f + 40.f * some(&s));
        }
        f.mesh = mesh_of_tris(m, f.mesh.at, t); { Data d = {.kind = OF_U32}; d.u32 = mat; open_layer(m, &f.mesh, "mat", BY_FACE, d); }
        if (mimic_make(m, l, &PLAIN, &f, 1, &why)) { sound(&f); done++; (void)mimic_judge(m, &f, 1); } else if (!why || !*why) SAY("head %d got no face, and no reason", k);
        mem_close(m);
    }
    mem_close(&base);
    printf("%d of %d got a face, the others a reason\n", done, n);
}
typedef struct { int32_t at[6]; bool skin; } Side_;
static int by_side(const void *a, const void *b) { return memcmp(a, b, 6 * sizeof(int32_t)); }
static void stalks(void) {
    Mem own, *m = &own; LIST(Side_, Sides_); Sides_ all = {0}; mem_open(m);
    stalk = true;
    const Figure f = faced(m, 2); sound(&f);
    const Morph *jaw = shape(&f, "jawOpen"); V3s to = COPY_OF(m, f.mesh.at); float worst = 0.f; size_t open = 0;
    for (size_t i = 0; i < jaw->moves.n; i++) to.p[jaw->moves.p[i].v] = add(to.p[jaw->moves.p[i].v], jaw->moves.p[i].by);
    const Ids *mat = open_ids(&f.mesh, "mat", BY_FACE);
    for (size_t c = 0; c < f.mesh.corners.n; c++) {
        const uint32_t a = f.mesh.corners.p[c], b = f.mesh.corners.p[c - c % 3 + (c % 3 + 1) % 3]; const V3 p = f.mesh.at.p[a], q = f.mesh.at.p[b], x = to.p[a], y = to.p[b]; const char *is = f.mats.p[mat->p[c / 3]];
        if (!strcmp(is, "Skin") && fabsf(p.c[2] - 0.0595f) < 0.012f && p.c[1] < -0.07f) worst = mostf(worst, len(sub(x, y)) - len(sub(p, q)));
        if ((strcmp(is, "Skin") && strcmp(is, "Mouth")) || fabsf(p.c[2] + q.c[2] - 0.119f) > 0.03f || p.c[1] + q.c[1] > -0.12f) continue;
        Side_ s = {.skin = !strcmp(is, "Skin")}; int32_t k[2][3]; for (int i = 0; i < 3; i++) { k[0][i] = (int32_t)lroundf(x.c[i] * 1e6f); k[1][i] = (int32_t)lroundf(y.c[i] * 1e6f); }
        const int first = memcmp(k[0], k[1], sizeof k[0]) > 0; memcpy(s.at, k[first], sizeof k[0]); memcpy(s.at + 3, k[!first], sizeof k[0]);
        if (memcmp(k[0], k[1], sizeof k[0])) PUSH(m, all, s);
    }
    qsort(all.p, all.n, sizeof *all.p, by_side);
    for (size_t i = 0, n; i < all.n; i = n) { for (n = i + 1; n < all.n && !by_side(&all.p[i], &all.p[n]); n++) {} bool skin = false; for (size_t j = i; j < n; j++) skin |= all.p[j].skin; if ((n - i) % 2 && skin) { if (!open) printf("open at (%.4f, %.4f, %.4f)\n", (double)all.p[i].at[0] * 1e-6, (double)all.p[i].at[1] * 1e-6, (double)all.p[i].at[2] * 1e-6); open++; } }
    if (open) SAY("%zu edges are left open when the jaw is", open);
    if (worst > 0.008f) SAY("skin hangs between the lips: an edge grows by %.1f mm", (double)worst * 1e3);
    printf("no edge is open, none grows by more than %.1f mm\n", (double)worst * 1e3);
    mem_close(m);
}
static void *racer(void *x) { (void)x; one_head(2); return NULL; }
int main(int n, char **a) {
    const int k = n > 2 ? atoi(a[2]) : 4;
    if (n < 2) return 2;
    if (!strcmp(a[1], "head")) one_head(4);
    else if (!strcmp(a[1], "open")) again();
    else if (!strcmp(a[1], "stalk")) stalks();
    else if (!strcmp(a[1], "told")) spoilt();
    else if (!strcmp(a[1], "refused")) refused();
    else if (!strcmp(a[1], "ball")) balls();
    else if (!strcmp(a[1], "broken")) broken(k, n > 3 ? (uint32_t)atoi(a[3]) : 11);
    else if (!strcmp(a[1], "race")) { pthread_t t[8]; for (int i = 0; i < k && i < 8; i++) if (pthread_create(&t[i], NULL, racer, NULL)) return 2; for (int i = 0; i < k && i < 8; i++) pthread_join(t[i], NULL); }
    else return 2;
    return 0;
}
