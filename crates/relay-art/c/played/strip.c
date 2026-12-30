// The worst moment of what was found, as a small strip: five pictures of it, the moment itself in the middle and framed, near by over the whole body.
#include <float.h>
#include "mesh/bvh.h"
#include "played/played.h"
#include "reel/reel.h"

/// Round the body, the way from which that place is best seen: with nothing before it, and from the front rather than from behind.
static float seen_from(Mem *m, const PlayedBody *b, Pose pose, V3 spot, size_t part) {
    Tri3s tris = {0};
    const V3s at = rig_posed(m, b->f, pose, (Floats){0}, b->threads);
    const Ids *c = &b->f->mesh.corners;
    for (size_t t = 0; t + 2 < c->n; t += 3) {
        const size_t j = AT(b->own, c->p[t]);
        if (part != NO_BONE && j < b->main.n && b->main.p[j] == part) continue;
        PUSH(m, tris, ((Tri3){{AT(at, c->p[t]), AT(at, c->p[t + 1]), AT(at, c->p[t + 2])}}));
    }
    if (!tris.n) return 35.f;
    const Bvh tree = bvh_on(m, tris, b->threads);
    float best = 35.f, most_ = -1.f;
    for (int k = 0; k < 8; k++) {
        const float turn = 35.f + 45.f * (float)k, r = to_radians(turn), tilt = to_radians(12.f);
        const V3 to = v3(sinf(r) * cosf(tilt), -cosf(r) * cosf(tilt), sinf(tilt)), side = v3(cosf(r), sinf(r), 0.f);
        float open = k == 0 || k == 7 ? 0.3f : k == 1 || k == 6 ? 0.2f : 0.f;
        for (int q = 0; q < 9; q++) {
            const V3 o = add(spot, add(mul(side, 0.03f * b->high * (float)(q % 3 - 1)), v3(0.f, 0.f, 0.03f * b->high * (float)(q / 3 - 1))));
            open += !bvh_meets(&tree, add(o, mul(to, 0.02f * b->high)), to, 4.f * b->high);
        }
        if (open > most_) { most_ = open; best = turn; }
    }
    return best;
}
static Json colour(Mem *m, float r, float g, float b) {
    Json o = {0};
    JsonWrong w;
    const char *s = rig_words(m, "{\"pbrMetallicRoughness\":{\"baseColorFactor\":[%.3f,%.3f,%.3f,1]}}", (double)r, (double)g, (double)b);
    if (!json_read(m, s, strlen(s), &o, &w)) give_up("what was just written is no JSON");
    return o;
}
static void framed(ViewSheet *s, const uint32_t a[4]) {
    for (uint32_t y = a[1]; y < a[1] + a[3] && y < s->high; y++) for (uint32_t x = a[0]; x < a[0] + a[2] && x < s->wide; x++) {
        if (x >= a[0] + 3 && x + 3 < a[0] + a[2] && y >= a[1] + 3 && y + 3 < a[1] + a[3]) continue;
        uint8_t *p = SPAN(s->rgba, ((size_t)y * s->wide + x) * 4, 4);
        p[0] = 255; p[1] = 122; p[2] = 60; p[3] = 255;
    }
}
/// The two parts in question in colours of their own, all else grey.
static Figure coloured(Mem *m, const PlayedBody *b, size_t x, size_t y) {
    Figure f = *b->f;
    f.mats = (Words){0};
    f.look = (FileLook){0};
    PUSH(m, f.mats, "rest"); PUSH(m, f.mats, "one"); PUSH(m, f.mats, "other");
    PUSH(m, f.look.materials, colour(m, .42f, .44f, .5f));
    PUSH(m, f.look.materials, colour(m, .95f, .25f, .06f));
    PUSH(m, f.look.materials, colour(m, .04f, .35f, .85f));
    f.mesh = mesh_copy(m, &b->f->mesh);
    Ids mat = {0};
    for (size_t t = 0; t + 2 < f.mesh.corners.n; t += 3) {
        const size_t j = AT(b->own, f.mesh.corners.p[t]), k = j < b->main.n ? b->main.p[j] : 0;
        PUSH(m, mat, x != NO_BONE && k == AT(b->main, x) ? 1u : y != NO_BONE && k == AT(b->main, y) ? 2u : 0u);
    }
    mesh_set(m, &f.mesh, "mat", BY_FACE, &(Data){.kind = OF_U32, .u32 = mat});
    return f;
}
ViewSheet played_strip(Mem *out, const PlayedBody *b, const Clip *c, const PlayedFault *l) {
    Mem own, *m = &own;
    mem_open(m);
    const float end = clip_length(c), gap = withinf((l->to - l->from) * 0.5f, 1.f / c->fps, leastf(0.25f, mostf(end / 4.f, 1.f / c->fps)));
    Pose pose = {0};
    clip_at(m, c, l->at, &pose);
    const Pose g = rig_where(m, b->f, pose);
    const size_t bone = l->bone != NO_BONE ? l->bone : NO_BONE;
    // Where it is seen best: from where the part itself lies open.
    V3 spot = bone == NO_BONE ? v3(0.f, 0.f, b->low + 0.5f * b->high) : trs_point(&AT(g, bone), AT(b->middle, bone));
    const float turn = !strcmp(l->is.check, "balance") || !strcmp(l->is.check, "ground") ? 90.f : seen_from(m, b, pose, spot, bone == NO_BONE ? NO_BONE : AT(b->main, bone));
    const Figure f = coloured(m, b, bone, l->other);
    ReelSight view = {REEL_SOLID, turn, 12.f};
    if (!strcmp(l->is.check, "slide")) view = (ReelSight){REEL_SIDE, 0.f, 0.f};
    ReelAsk ask = {.paint = REEL_MATERIALS, .views = {&view, 1, 1}, .cell = 190, .follow = true};
    // The moment in the middle, or as near to it as the clip has pictures on both sides.
    const bool loop = !strcmp(l->is.check, "loop");
    int from = -2, mark = 2;
    while (!loop && from < 0 && l->at + gap * (float)from < -0.5f * gap) { from++; mark--; }
    while (!loop && from > -4 && l->at + gap * (float)(from + 4) > end + 0.5f * gap) { from--; mark++; }
    for (int k = from; k <= from + 4; k++) {
        float t = l->at + gap * (float)k;
        if (loop) t = k <= 0 ? end + gap * (float)k : gap * (float)(k - 1);           // over the end and on from the beginning
        PUSH(m, ask.times, withinf(t, 0.f, end));
    }
    ViewSheet whole_ = reel_strip(m, &f, c, &ask, b->threads), o = whole_;
    if (whole_.panes.n > (size_t)mark) framed(&whole_, whole_.panes.p[mark].area);
    if (bone != NO_BONE) {
        // Near by, the camera stays where it is: what moves is seen to.
        ReelAsk near = ask;
        near.close = true;
        near.near = bone;
        near.reach = 0.16f * b->high;
        ViewSheet close = reel_strip(m, &f, c, &near, b->threads);
        if (close.panes.n > (size_t)mark) framed(&close, close.panes.p[mark].area);
        const uint32_t w = close.wide > whole_.wide ? close.wide : whole_.wide;
        o = (ViewSheet){.wide = w, .high = close.high + whole_.high};
        SIZED(m, o.rgba, (size_t)w * o.high * 4);
        for (size_t i = 0; i < o.rgba.n; i++) o.rgba.p[i] = ((const uint8_t[4]){46, 48, 52, 255})[i % 4];
        for (uint32_t y = 0; y < close.high; y++) copy(SPAN(o.rgba, (size_t)y * w * 4, (size_t)close.wide * 4), SPAN(close.rgba, (size_t)y * close.wide * 4, (size_t)close.wide * 4), (size_t)close.wide * 4);
        for (uint32_t y = 0; y < whole_.high; y++) copy(SPAN(o.rgba, (size_t)(y + close.high) * w * 4, (size_t)whole_.wide * 4), SPAN(whole_.rgba, (size_t)y * whole_.wide * 4, (size_t)whole_.wide * 4), (size_t)whole_.wide * 4);
        o.panes = close.panes;
        for (size_t i = 0; i < whole_.panes.n; i++) { ViewPane p = whole_.panes.p[i]; p.area[1] += close.high; PUSH(m, o.panes, p); }
    }
    MEM_KEEP(out, m, MEM_ROOT(o));
    return o;
}
