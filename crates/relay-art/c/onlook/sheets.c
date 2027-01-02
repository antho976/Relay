// The two sheets a maker is given unasked: the whole as a stranger sees it, in clay and as a black shape, with how it was before under it; and what a player's eye is nearest to. Neither says that
// anything is well. All by c/review's quick pictures, a second or two.
#include "onlook/in.h"

enum { SIDE = 300, LARGEST = 460, WIDE = 1560, PATCH = 388, ROW = 4, GAP = 3 };
static const Rgba PALE = {{226, 226, 222, 255}}, INK = {{240, 240, 240, 255}};

OnlookReach onlook_reach(const OnlookModel *a, OnlookReach r) {
    if (!(r.seen > 0.f)) r.seen = mostf(1.5f, 2.f * a->big);
    if (!(r.near > 0.f)) r.near = .5f;
    return r;
}
bool onlook_bare(const OnlookModel *a) {
    for (size_t i = 0; i < a->lit.n; i++) if (a->lit.p[i].color_map.of || a->lit.p[i].normal_map.of) return false;
    return true;
}
/// A player standing before it a little to its left: at a thing as large as themselves their eye is 1.65 m over the ground, down on a small one they look. What is seen from less than a metre
/// is in their hands, its front away from them.
static V3 stands(const OnlookModel *a, float far, float turn) {
    const V3 mid = mul(add(a->lo, a->hi), .5f);
    if (a->big < 1.2f) return add(mid, mul(sight_toward(far < 1.f ? 180.f - turn : turn, 35.f), far));
    V3 o = add(mid, mul(sight_toward(turn, 0.f), far));
    o.c[2] = a->lo.c[2] + 1.65f;
    return o;
}
/// All of it from there, as large as the picture is.
static OnlookEye whole_from(const OnlookModel *a, V3 from, uint32_t side) {
    OnlookEye e = {.from = from, .to = mul(add(a->lo, a->hi), .5f), .lens = 20.f, .size = {side, side}, .part = {0.f, 0.f, 1.f, 1.f}};
    const SeeCam c = onlook_cam(&e);
    const Mesh *s = a->body.mesh;
    float out = 1e-3f;
    for (size_t i = 0; i < s->corners.n; i++) {
        const V3 p = AT(s->at, s->corners.p[i]);
        if (see_far(&c, p) < .05f) continue;
        const V2 q = see_at(&c, p);
        out = mostf(out, mostf(fabsf(q.c[0] - .5f), fabsf(q.c[1] - .5f)));
    }
    e.lens = withinf(20.f * .48f / out, 8.f, 2000.f);
    // Of what is beside it only a little.
    const SeeCam k = onlook_cam(&e);
    float lo[2] = {.5f, .5f}, hi[2] = {.5f, .5f};
    for (size_t i = 0; i < s->corners.n; i++) {
        const V3 p = AT(s->at, s->corners.p[i]);
        if (see_far(&k, p) < .05f) continue;
        const V2 q = see_at(&k, p);
        for (int d = 0; d < 2; d++) { lo[d] = leastf(lo[d], q.c[d]); hi[d] = mostf(hi[d], q.c[d]); }
    }
    for (int d = 0; d < 2; d++) { e.part[d] = withinf(lo[d] - .02f, 0.f, .45f); e.part[d + 2] = withinf(hi[d] + .02f, .55f, 1.f); }
    return e;
}
static SeePhoto clay_of(Onlook *o, const OnlookModel *a, const OnlookEye *e) {
    const SeeCam cam = onlook_cam(e);
    size_t px[2];
    for (int k = 0; k < 2; k++) { const size_t n = place((double)((float)e->size[k] * (e->part[k + 2] - e->part[k])) + .5); px[k] = n < 16 ? 16 : n > 1024 ? 1024 : n; }
    BodyOf b = a->form;
    b.painted = true;
    b.looks = a->clay;
    return see_photo(o->m, &b, b.mesh, &cam, px, 2, SEE_CLAY, o->with->threads);
}
/// Only what of it is there, black, half as large.
static void shape(SeePaper *p, const SeePhoto *of, size_t x, size_t y) {
    see_fill(p, x, y, of->w / 2, of->h / 2, PALE);
    for (size_t j = 0; j + 1 < of->h; j += 2) for (size_t i = 0; i + 1 < of->w; i += 2) {
        uint32_t there = 0;
        for (size_t k = 0; k < 4; k++) there += AT(of->px, (j + k / 2) * of->w + i + k % 2).c[3];
        const uint32_t light = 226 - there * 210 / 1020;
        see_dot(p, (int64_t)(x + i / 2), (int64_t)(y + j / 2), (Rgba){{(uint8_t)light, (uint8_t)light, (uint8_t)light, 255}});
    }
}
SeePaper onlook_stranger(Onlook *o, const OnlookModel *a, const OnlookModel *b, OnlookReach r) {
    static const float WAYS[4][2] = {{0.f, 6.f}, {90.f, 6.f}, {180.f, 6.f}, {-90.f, 6.f}};
    static const char *const NAMES[4] = {"front", "left", "back", "right"};
    Mem *m = o->m;
    OnlookEye eyes[5] = {whole_from(a, stands(a, r.seen, 25.f), SIDE)};
    SeePhoto is[2][5];
    size_t high = 0, across = 0;
    float sum = 0.f;
    for (size_t k = 0; k < 4; k++) eyes[k + 1] = onlook_whole(o, a, WAYS[k], NAMES[k], SIDE).eye;
    // As large as five beside each other can be.
    for (size_t k = 0; k < 5; k++) sum += eyes[k].part[2] - eyes[k].part[0];
    const uint32_t side = (uint32_t)withinf((float)(WIDE - 5 * GAP) / mostf(sum, .1f), 100.f, (float)LARGEST);
    for (size_t k = 0; k < 5; k++) eyes[k].size[0] = eyes[k].size[1] = side;
    for (size_t v = 0; v < (b ? 2 : 1); v++) for (size_t k = 0; k < 5; k++) { is[v][k] = clay_of(o, v ? b : a, &eyes[k]); if (is[v][k].h > high) high = is[v][k].h; if (!v) across += is[v][k].w + GAP; }
    const size_t each = high + high / 2 + 2 * SIGHT_HEAD + GAP;
    SeePaper p = see_paper(m, across, each * (b ? 2 : 1));
    // How large it is there on a screen of 1080 rows that shows 50 degrees from top to bottom.
    const double rows = (double)(a->hi.c[2] - a->lo.c[2]) / (2. * (double)r.seen * .4663) * 1080.;
    for (size_t v = 0; v < (b ? 2 : 1); v++) for (size_t k = 0, x = 0; k < 5; k++) {
        const SeePhoto *q = &is[v][k];
        const size_t y = v * each;
        see_put(&p, q, x, y + SIGHT_HEAD);
        shape(&p, q, x, y + 2 * SIGHT_HEAD + high);
        see_say(&p, SAY("%s%s", v ? "before, " : b ? "now, " : "", k ? NAMES[k - 1] : SAY("player at %.2g m, %.0f rows of 1080", (double)r.seen, rows)), (int64_t)x + 1, (int64_t)y + 1, 1, INK);
        x += q->w + GAP;
    }
    onlook_lap(o, "whole sheet");
    return p;
}
/// Of a body what is in a picture or round it: its shadows are then as fine as the picture, and what hangs far over it does not darken it.
static BodyOf round_it(Mem *m, const BodyOf *b, const SeeCam *cam, V3 at, float wide, Mesh *own) {
    const Mesh *s = b->mesh;
    Flags keep = {0};
    BodyOf o = *b;
    o.part = (Ids){0};
    for (size_t t = 0; t < s->corners.n / 3; t++) {
        const Tri3 q = review_tri(s, t);
        V2 lo = {{9.f, 9.f}}, hi = {{-9.f, -9.f}};
        bool is = false, behind = false;
        for (int c = 0; c < 3; c++) {
            is |= len(sub(q.p[c], at)) < 1.2f * wide;
            if (see_far(cam, q.p[c]) < 1e-4f) { behind = true; continue; }
            const V2 p = see_at(cam, q.p[c]);
            for (int k = 0; k < 2; k++) { lo.c[k] = leastf(lo.c[k], p.c[k]); hi.c[k] = mostf(hi.c[k], p.c[k]); }
        }
        is |= behind ? hi.c[0] > -1.f : lo.c[0] < 1.f && lo.c[1] < 1.f && hi.c[0] > 0.f && hi.c[1] > 0.f;
        PUSH(m, keep, is);
        if (is) PUSH(m, o.part, AT(b->part, t));
    }
    *own = mesh_keep(m, s, keep);
    o.mesh = own;
    return o;
}
SeePaper onlook_closest(Onlook *o, const OnlookModel *a, OnlookReach r, Doc *said) {
    // Two ninths of a screen that shows 80 degrees across.
    const float wide = .37f * r.near;
    Mem *m = o->m;
    const OnlookPatches l = onlook_patches(o, a, stands(a, r.seen, 0.f), wide, PATCH);
    const size_t rows = (l.n + ROW - 1) / ROW, each = PATCH + SIGHT_HEAD + GAP, size[2] = {PATCH, PATCH};
    SeePaper p = see_paper(m, ROW * (PATCH + GAP), rows ? rows * each : 1);
    const bool bare = onlook_bare(a);
    for (size_t i = 0; i < l.n; i++) {
        const OnlookPatch *q = &l.p[i];
        const SeeCam cam = onlook_cam(&q->eye);
        const size_t x = i % ROW * (PATCH + GAP), y = i / ROW * each;
        const char letter[2] = {(char)('A' + i), 0}, *line = onlook_patch_said(m, a, q, wide);
        SeeLight light = SEE_LIGHT;
        light.clean = true;
        BodyOf b = a->body;
        if (bare) { b = a->form; b.painted = true; b.looks = a->clay; light = SEE_CLAY; }
        light.key = 1.4f;
        Mem own;
        Mesh part;
        mem_open(&own);
        b = round_it(&own, &b, &cam, q->at, wide, &part);
        const SeePhoto is = see_photo(m, &b, b.mesh, &cam, size, 2, light, o->with->threads);
        mem_close(&own);
        see_put(&p, &is, x, y + SIGHT_HEAD);
        see_say(&p, SAY("%.*s", PATCH / 4, strchr(line, ']') ? strchr(line, ']') + 2 : line), (int64_t)x + 1, (int64_t)y + 1, 1, INK);
        see_say(&p, letter, (int64_t)x + 4, (int64_t)y + SIGHT_HEAD + 4, 4, INK);
        stuff_doc_add(m, said, stuff_doc_text(m, SAY("%s %s", letter, line)));
    }
    onlook_lap(o, "near sheet");
    return p;
}
