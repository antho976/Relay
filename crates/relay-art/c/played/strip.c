// The worst moment of what was found, as a small strip: five pictures of it, the moment itself in the middle and framed, near by over the whole body.
#include <float.h>
#include "mesh/bvh.h"
#include "motion/move.h"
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
static void put_box(Mem *m, Stage *to, const char *name, V3 lo, V3 hi) {
    static const uint32_t SIDES[6][4] = {{0, 2, 3, 1}, {4, 5, 7, 6}, {0, 1, 5, 4}, {2, 6, 7, 3}, {0, 4, 6, 2}, {1, 3, 7, 5}};
    Mesh o = {0};
    for (int i = 0; i < 8; i++) PUSH(m, o.at, v3(i & 1 ? hi.c[0] : lo.c[0], i & 2 ? hi.c[1] : lo.c[1], i & 4 ? hi.c[2] : lo.c[2]));
    PUSH(m, o.from, 0);
    for (int i = 0; i < 6; i++) { for (int k = 0; k < 4; k++) PUSH(m, o.corners, SIDES[i][k]); PUSH(m, o.from, (uint32_t)o.corners.n); }
    stage_put(m, to, name, &o, false);
}
/// The clip with a piece of floor under it, where what is told goes by that: none is in the file. Of a foot that slides, a peg behind where it stood first, and over
/// a ground that goes by the body goes instead: then the peg stays, and how far off the foot comes is what it slides. `turn`: from the side of its way.
static Clip floored(Mem *m, const PlayedBody *b, const Clip *c, const PlayedFault *l, V3 under, Stage *to, float *turn) {
    const bool slides = !strcmp(l->is.check, "slide");
    Clip o = *c;
    if (!slides && strcmp(l->is.check, "ground") && strcmp(l->is.check, "balance")) return o;
    const float half = 0.42f * b->high, thick = 0.012f * b->high;
    *to = (Stage){.floored = true, .floor = l->floor_};
    size_t k = 0;
    while (k < b->feet.n && b->feet.p[k] != l->bone) k++;
    if (slides && k < b->feet.n) {
        o.frames = (Poses){0};
        for (size_t i = 0; i < c->frames.n; i++) {
            Pose p = {0};
            for (size_t j = 0; j < c->frames.p[i].n; j++) {
                Trs x = c->frames.p[i].p[j];
                if (j < b->f->joints.n && b->f->joints.p[j].parent == NO_BONE) x.t = sub(x.t, mul(l->way, (float)i / c->fps));
                PUSH(m, p, x);
            }
            PUSH(m, o.frames, p);
        }
        V3s at[2] = {{0}, {0}};
        V3 mid[2] = {{{0.f}}, {{0.f}}};
        for (int e = 0; e < 2; e++) {
            Pose p = {0};
            clip_at(m, &o, e ? l->to : l->from, &p);
            at[e] = rig_points(m, b->f, p, b->soles.p[k]);
            for (size_t q = 0; q < at[e].n; q++) mid[e] = add(mid[e], mul(at[e].p[q], 1.f / (float)at[e].n));
        }
        V3 d = sub(mid[1], mid[0]);
        d.c[2] = 0.f;
        const float far = len(d);
        if (far > 1e-6f * b->high && at[0].n) {
            d = mul(d, 1.f / far);
            float back = 0.f;
            for (size_t q = 0; q < at[0].n; q++) back = leastf(back, dot(sub(at[0].p[q], mid[0]), d));
            const V3 peg = add(mid[0], mul(d, back - 0.012f * b->high)), w = v3(0.005f * b->high, 0.005f * b->high, 0.f);
            put_box(m, to, "where it stood", v3(peg.c[0] - w.c[0], peg.c[1] - w.c[1], l->floor_), v3(peg.c[0] + w.c[0], peg.c[1] + w.c[1], l->floor_ + 0.13f * b->high));
            // From that side of its way on which the other leg does not stand before it.
            V3 other = v3(0.f, 0.f, 0.f);
            Pose p = {0};
            clip_at(m, &o, l->at, &p);
            const Pose g = rig_where(m, b->f, p);
            for (size_t q = 0; q < b->feet.n; q++) other = add(other, mul(AT(g, b->feet.p[q]).t, 1.f / (float)b->feet.n));
            const float r = atan2f(d.c[1], d.c[0]);
            const V3 out = sub(AT(g, l->bone).t, other);
            *turn = to_degrees(r) + (sinf(r) * out.c[0] - cosf(r) * out.c[1] < 0.f ? 180.f : 0.f);
            under = mid[0];
        }
    }
    put_box(m, to, "floor", v3(under.c[0] - half, under.c[1] - half, l->floor_ - thick), v3(under.c[0] + half, under.c[1] + half, l->floor_));
    o.stage = to;
    o.things = to->things.n;
    return o;
}
ViewSheet played_strip(Mem *out, const PlayedBody *b, const Clip *c, const PlayedFault *l) {
    Mem own, *m = &own;
    mem_open(m);
    const float end = clip_length(c), gap = withinf((l->to - l->from) * 0.5f, strcmp(l->is.check, "jump") && strcmp(l->is.check, "loop") ? leastf(0.12f, mostf(end / 5.f, 1.f / c->fps)) : 1.f / c->fps, leastf(0.25f, mostf(end / 4.f, 1.f / c->fps)));
    Pose pose = {0};
    clip_at(m, c, l->at, &pose);
    const Pose g = rig_where(m, b->f, pose);
    const size_t bone = l->bone != NO_BONE ? l->bone : NO_BONE;
    // Where it is seen best: from where the part itself lies open.
    V3 spot = bone == NO_BONE ? v3(0.f, 0.f, b->low + 0.5f * b->high) : trs_point(&AT(g, bone), AT(b->middle, bone));
    float turn = !strcmp(l->is.check, "balance") || !strcmp(l->is.check, "ground") ? 90.f : seen_from(m, b, pose, spot, bone == NO_BONE ? NO_BONE : AT(b->main, bone));
    const Figure f = coloured(m, b, bone, l->other);
    Stage stage;
    const Clip on = floored(m, b, c, l, spot, &stage, &turn);
    c = &on;
    ReelSight view = {REEL_SOLID, turn, 12.f};
    ReelAsk ask = {.paint = REEL_MATERIALS, .views = {&view, 1, 1}, .cell = 190, .follow = true};
    // The moment in the middle, or as near to it as the clip has pictures on both sides.
    const bool loop = !strcmp(l->is.check, "loop"), slides = !strcmp(l->is.check, "slide");
    int from = -2, mark = 2;
    while (!loop && from < 0 && l->at + gap * (float)from < -0.5f * gap) { from++; mark--; }
    while (!loop && from > -4 && l->at + gap * (float)(from + 4) > end + 0.5f * gap) { from--; mark++; }
    for (int k = from; k <= from + 4; k++) {
        float t = l->at + gap * (float)k;
        if (slides) { mark = 4; t = l->from + (l->to - l->from) * (float)(k - from) / 4.f; }           // from where it stood to how far it came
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
        // Of what jumps the camera would jump too: from what it hangs on, or what the joint that turned does.
        const size_t from_ = !strcmp(l->is.check, "jump") ? AT(b->f->joints, l->other != NO_BONE ? l->other : bone).parent : NO_BONE;
        if (from_ != NO_BONE) { near.near = from_; near.reach = withinf(1.2f * len(sub(AT(g, bone).t, AT(g, from_).t)) + 0.05f * b->high, near.reach, 0.6f * b->high); }
        ViewSheet close = near.reach < 0.33f * b->high ? reel_strip(m, &f, c, &near, b->threads) : (ViewSheet){0};             // (near by is no nearer then)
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
