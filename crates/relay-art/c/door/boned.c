// The same with bones: a skin, its skeleton as it stands when the skin was made, clips and shapes of the skin, all as arrays.
#include "door/door.h"
#include "bones/bones.h"
#include "fig/fig.h"

static const char *numbers(Door *d, const char *name, size_t rows, size_t deep, size_t each, Floats *out) {
    Mem *m = d->m;
    const ImportArray *a = door_any(d, name);
    if (!a) return jot_fmt(m, "there is no array `%s`", name);
    if (a->rows != rows || a->deep * a->each != deep * each) return jot_fmt(m, "`%s` is (%zu, %zu, %zu), and it is to be (%zu, %zu, %zu)", name, a->rows, a->deep, a->each, rows, deep, each);
    SIZED(m, *out, rows * deep * each);
    for (size_t r = 0; r < rows; r++) for (size_t k = 0; k < deep * each; k++) {
        const float x = (float)import_at(a, r, k / a->each, k % a->each);
        if (!(fabsf(x) < 1e9f)) return jot_fmt(m, "`%s`[%zu, %zu] is no number", name, r, k);
        out->p[r * deep * each + k] = x;
    }
    return NULL;
}
static V3 three_at(Floats l, size_t i) { return v3(AT(l, i * 3), AT(l, i * 3 + 1), AT(l, i * 3 + 2)); }
static Quat turn_at(Floats l, size_t i) { return quat_norm((Quat){{AT(l, i * 4), AT(l, i * 4 + 1), AT(l, i * 4 + 2), AT(l, i * 4 + 3)}}); }

/// A round's last frame is its first one again, for an engine starts over there. One that was given without it, and is but a step from it, gets it.
static void closed(Mem *m, Clip *c) {
    const size_t n = c->frames.n;
    if (n < 3) return;
    float step = 0.f, off = 0.f, went = 0.f, far = 0.f;
    #define APART(a, b, turn, way) for (size_t j = 0; j < (a)->n; j++) { turn = mostf(turn, quat_degrees(quat_mul(quat_inv((a)->p[j].r), (b)->p[j].r))); way = mostf(way, len(sub((a)->p[j].t, (b)->p[j].t))); }
    for (size_t i = 1; i < n; i++) APART(&c->frames.p[i - 1], &c->frames.p[i], step, went)
    APART(&c->frames.p[n - 1], &c->frames.p[0], off, far)
    #undef APART
    if ((off <= step * .25f + .05f && far <= went * .25f + 1e-5f) || off > step * 1.5f + .05f || far > went * 1.5f + 1e-5f) return;
    PUSH(m, c->frames, c->frames.p[0]);
    if (c->morphs.n) PUSH(m, c->morphs, c->morphs.p[0]);
}
const char *door_write_boned(Door *d, Bytes *glb) {
    Mem *m = d->m;
    const DoorNames names = door_names(d, "bones"), mats = door_names(d, "mats"), clips = door_names(d, "clips"), shapes = door_names(d, "shapes");
    Figure f = {.name = "SK_Door", .mesh = d->in.p[0].mesh};
    const size_t points = f.mesh.at.n, n = names.n;
    const char *why;
    Text t;
    if (jot_word(jot_get(d->req, "name"), &t) && t.n) f.name = jot_word_of(m, t);
    if (!n || n > UINT16_MAX) return "bones are 1 to 65,535 names";
    Floats up, at = {0}, turn = {0}, j = {0}, w = {0};
    up = (Floats){0};
    if ((why = numbers(d, "up", n, 1, 1, &up)) || (why = numbers(d, "at", n, 1, 3, &at)) || (why = numbers(d, "turn", n, 1, 4, &turn)) || (why = numbers(d, "j", points, 1, 4, &j)) || (why = numbers(d, "w", points, 1, 4, &w))) return why;
    Pose stands = {0};
    for (size_t i = 0; i < n; i++) {
        Trs g = TRS_HERE;
        g.t = three_at(at, i); g.r = turn_at(turn, i);
        PUSH(m, stands, g);
        const float p = AT(up, i);
        if (!(p < (float)i)) return jot_fmt(m, "bone %zu, %s, hangs on bone %g: each comes after the one it hangs on, and the first has -1", i, names.p[i], (double)p);
        const bool root = p < 0.f;
        PUSH(m, f.joints, ((Joint){names.p[i], root ? NO_BONE : (size_t)p, root ? g : trs_from(&g, &AT(stands, (size_t)p))}));
    }
    SIZED(m, f.skin, points);
    for (size_t v = 0; v < points; v++) {
        Shares s = {0};
        for (size_t k = 0; k < 4; k++) {
            const float b = AT(j, v * 4 + k), by = AT(w, v * 4 + k);
            if (!(b >= 0.f && b < (float)n)) return jot_fmt(m, "joints[%zu, %zu] is %g, and there are %zu bones", v, k, (double)b, n);
            if (by < 0.f) return jot_fmt(m, "weights[%zu, %zu] is %g, below 0", v, k, (double)by);
            if (by > 0.f) PUSH(m, s, ((Share){(uint16_t)b, by}));
        }
        if (!s.n) return jot_fmt(m, "point %zu hangs on no bone: its weights are all 0", v);
        f.skin.p[v] = rig_hang_on(s, 4);
    }
    if (!mesh_layer(&f.mesh, "normal")) (void)mesh_give(m, &f.mesh, "normal", BY_CORNER, &(Data){.kind = OF_V3, .v3 = door_ways_of(m, &f.mesh, door_real(d, "sharp", 50.), d->threads)});
    if (!mesh_layer(&f.mesh, "uv")) { V2s l = {0}; SIZED(m, l, f.mesh.corners.n); FILL(l, ((V2){{0.f, 0.f}})); (void)mesh_give(m, &f.mesh, "uv", BY_CORNER, &(Data){.kind = OF_V2, .v2 = l}); }
    if (!mesh_layer(&f.mesh, "mat")) { Ids l = {0}; SIZED(m, l, faces_of(&f.mesh)); FILL(l, 0); (void)mesh_give(m, &f.mesh, "mat", BY_FACE, &(Data){.kind = OF_U32, .u32 = l}); }
    // Four numbers a point, 0 to 1, as its colour and just as they are: of a mesh that an engine reads and nobody sees.
    if (door_any(d, "says")) {
        Floats says = {0};
        Rgbas l = {0};
        if ((why = numbers(d, "says", points, 1, 4, &says))) return why;
        SIZED(m, l, f.mesh.corners.n);
        for (size_t i = 0; i < l.n; i++) for (size_t k = 0; k < 4; k++) AT(l, i).c[k] = (uint8_t)(255. * within(AT(says, AT(f.mesh.corners, i) * 4 + k), 0., 1.) + .5);
        (void)mesh_give(m, &f.mesh, "color", BY_CORNER, &(Data){.kind = OF_RGBA8, .rgba = l});
    }
    for (size_t i = 0; i < mats.n; i++) PUSH(m, f.mats, mats.p[i]);
    if (!f.mats.n) PUSH(m, f.mats, "M");
    for (size_t i = 0; i < shapes.n; i++) {
        Floats by = {0};
        Morph o = {.name = shapes.p[i]};
        if ((why = numbers(d, jot_fmt(m, "shape%zu", i), points, 1, 3, &by))) return jot_fmt(m, "shape %s: %s", shapes.p[i], why);
        for (size_t v = 0; v < points; v++) { const V3 x = three_at(by, v); if (len(x) > 0.f) PUSH(m, o.moves, ((Move){(uint32_t)v, x})); }
        PUSH(m, f.morphs, o);
    }
    f.close = true;
    for (size_t i = 0; i < clips.n; i++) {
        const ImportArray *a = door_any(d, jot_fmt(m, "turn%zu", i));
        const Tree *about = jot_at(jot_get(d->req, "clip"), i);
        double fps = 30.;
        (void)jot_f64(jot_get(about, "fps"), &fps);
        if (!a || !a->rows || a->rows > 36000 || !(fps >= 1. && fps <= 240.)) return jot_fmt(m, "clip %s: (frames, bones, 4) turns, 36,000 frames at most, at 1 to 240 a second", clips.p[i]);
        Floats turns = {0}, moves = {0};
        if ((why = numbers(d, jot_fmt(m, "turn%zu", i), a->rows, n, 4, &turns)) || (door_any(d, jot_fmt(m, "move%zu", i)) && (why = numbers(d, jot_fmt(m, "move%zu", i), a->rows, n, 3, &moves)))) return jot_fmt(m, "clip %s: %s", clips.p[i], why);
        Clip c = {.name = clips.p[i], .fps = (float)fps, .looped = jot_yes(jot_get(about, "loop")), .thin = true};
        for (size_t k = 0; k < a->rows; k++) {
            Pose p = {0};
            for (size_t b = 0; b < n; b++) {
                // From how it stands: turned about its own axes, moved in those of the one it hangs on.
                Trs x = AT(f.joints, b).rest;
                x.r = quat_norm(quat_mul(x.r, turn_at(turns, k * n + b)));
                if (moves.n) x.t = add(x.t, three_at(moves, k * n + b));
                PUSH(m, p, x);
            }
            PUSH(m, c.frames, p);
        }
        const char *much = jot_fmt(m, "amount%zu", i);
        if (shapes.n && door_any(d, much)) {
            Floats by = {0};
            if ((why = numbers(d, much, a->rows, 1, shapes.n, &by))) return jot_fmt(m, "clip %s: %s", clips.p[i], why);
            for (size_t k = 0; k < a->rows; k++) PUSH(m, c.morphs, ((Floats){by.p + k * shapes.n, shapes.n, shapes.n}));
        }
        if (c.looped) closed(m, &c);
        PUSH(m, f.clips, c);
    }
    DoorPics pics;
    if ((why = door_pics(d, f.mats.n, &pics))) return why;
    FigMaps maps = {0};
    for (size_t i = 0; i < pics.n; i++) {
        static const FigMapIs IS[DOOR_PICS] = {FIG_COLOR, FIG_NORMAL, FIG_ORM, FIG_GLOW, FIG_CLEAR};
        if (!pics.p[i].any) continue;
        FigMap o = {.material = f.mats.p[i], .size = pics.p[i].size, .within = true};
        for (size_t k = 0; k < DOOR_PICS; k++) SPOT(o.file, IS[k]) = pics.p[i].file[k];
        PUSH(m, maps, o);
    }
    const Bytes bare = fig_write(m, &f, &maps, true);
    return door_dressed(d, &bare, glb);
}
