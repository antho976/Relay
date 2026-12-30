#include <float.h>
#include <stdlib.h>
#include "keys/keys.h"

// What stands, held where it stands, and the weight of the body brought over it. A foot stands while its end is as low as it is at rest, whoever moved
// the body over it; the middle of the body's weight is measured from its skin.

typedef struct { size_t of; Flags down; V3s at; Quats turned; V3s rim; } Standing;       // of: its row; at, turned: its end and its foot each frame; rim: what of it is on the floor, as its last bone has it
LIST(Standing, Standings);
typedef struct { V3 at; float much; } Weight;
LIST(Weight, Weights);

static size_t round_to(const Clip *c, int64_t i) {
    const int64_t n = (int64_t)c->frames.n;
    return (size_t)(c->looped && n > 1 ? remi(i, n - 1) : i < 0 ? 0 : i > n - 1 ? n - 1 : i);
}
static size_t foot_bone(const KeysRow *r) { return AT(r->bones, r->foot && r->foot < r->bones.n ? r->foot : r->bones.n - 1); }
/// How much weight each bone has, by the room its skin takes and the skin itself, and where the middle of that is on it.
static Weights weights_of(Mem *m, const KeysBody *b) {
    const Figure *f = b->f;
    Weights o = {0};
    Floats room = {0};
    SIZED(m, o, f->joints.n);
    SIZED(m, room, f->joints.n);
    FILL(o, ((Weight){v3(0.f, 0.f, 0.f), 0.f}));
    FILL(room, 0.f);
    const Mesh *mesh = &f->mesh;
    for (size_t t = 0; t < faces_of(mesh); t++) {
        const uint32_t first = AT(mesh->from, t), end = AT(mesh->from, t + 1);
        if (end < first + 3) continue;
        const size_t j = AT(f->skin, AT(mesh->corners, first)).c[0].bone;
        const V3 o_ = AT(b->rest, j).t, a = sub(AT(mesh->at, mesh->corners.p[first]), o_);
        for (uint32_t k = first + 1; k + 1 < end; k++) {
            const V3 d = sub(AT(mesh->at, AT(mesh->corners, k)), o_), e = sub(AT(mesh->at, AT(mesh->corners, k + 1)), o_);
            const float area = 0.5f * len(cross(sub(d, a), sub(e, a)));
            room.p[j] += dot(a, cross(d, e)) / 6.f;
            o.p[j].at = add(o.p[j].at, mul(add(a, add(d, e)), area / 3.f));
            o.p[j].much += area;
        }
    }
    for (size_t j = 0; j < o.n; j++) {
        Weight *w = &o.p[j];
        if (!(w->much > 0.f)) { if (!faces_of(mesh) && b->kept.p[j]) w->much = 1.f; continue; }
        w->at = quat_turn(quat_inv(b->rest.p[j].r), mul(w->at, 1.f / w->much));
        w->much = fabsf(room.p[j]) + w->much * 0.002f * b->size;
    }
    return o;
}
static V2 middle_of(Weights w, Pose g) {
    double x = 0., y = 0., all = 0.;
    for (size_t j = 0; j < w.n; j++) if (w.p[j].much > 0.f) { const V3 p = trs_point(&AT(g, j), w.p[j].at); x += (double)(p.c[0] * w.p[j].much); y += (double)(p.c[1] * w.p[j].much); all += (double)w.p[j].much; }
    return all > 0. ? (V2){{(float)(x / all), (float)(y / all)}} : (V2){{0.f, 0.f}};
}
static float turn2(V2 a, V2 b, V2 c) { return (b.c[0] - a.c[0]) * (c.c[1] - a.c[1]) - (b.c[1] - a.c[1]) * (c.c[0] - a.c[0]); }
static int by_place(const void *a, const void *b) { const V2 *p = a, *q = b; for (int k = 0; k < 2; k++) if (p->c[k] != q->c[k]) return p->c[k] < q->c[k] ? -1 : 1; return 0; }
/// The way from a place to the nearest inside of what stands, a fifth in from its rim.
static V2 way_in(Mem *m, V2s on, V2 at) {
    V2s hull = {0};
    V2 mid = {{0.f, 0.f}}, best = {{0.f, 0.f}};
    float far = FLT_MAX;
    if (!on.n) return best;
    qsort(on.p, on.n, sizeof *on.p, by_place);
    for (int side = 0; side < 2; side++) {
        const size_t from = hull.n;
        for (size_t i = 0; i < on.n; i++) {
            const V2 p = on.p[side ? on.n - 1 - i : i];
            while (hull.n >= from + 2 && turn2(hull.p[hull.n - 2], hull.p[hull.n - 1], p) <= 0.f) hull.n--;
            PUSH(m, hull, p);
        }
        if (hull.n > from + 1) hull.n--;
    }
    for (size_t i = 0; i < hull.n; i++) for (int k = 0; k < 2; k++) mid.c[k] += hull.p[i].c[k] / (float)hull.n;
    for (size_t i = 0; i < hull.n; i++) for (int k = 0; k < 2; k++) hull.p[i].c[k] = mid.c[k] + (hull.p[i].c[k] - mid.c[k]) * 0.8f;
    bool in = hull.n > 2;
    for (size_t i = 0; i < hull.n; i++) {
        const V2 a = hull.p[i], b = hull.p[(i + 1) % hull.n];
        in &= turn2(a, b, at) >= 0.f;
        const float dx = b.c[0] - a.c[0], dy = b.c[1] - a.c[1], l = dx * dx + dy * dy, u = l > 1e-12f ? clamp01f(((at.c[0] - a.c[0]) * dx + (at.c[1] - a.c[1]) * dy) / l) : 0.f;
        const V2 to = {{a.c[0] + dx * u - at.c[0], a.c[1] + dy * u - at.c[1]}};
        const float d = hypotf(to.c[0], to.c[1]);
        if (d < far) { far = d; best = to; }
    }
    return in ? (V2){{0.f, 0.f}} : best;
}
/// What of a leg touches the floor at rest: in eight ways round its middle the farthest of it.
static void rim_of(Mem *m, const KeysBody *b, Standing *s) {
    const KeysRow *r = &b->rows.p[s->of];
    const Figure *f = b->f;
    const size_t last = r->bones.p[r->bones.n - 1], top = foot_bone(r);
    V3 far[8];
    float most_[8];
    for (int k = 0; k < 8; k++) { far[k] = r->tip; most_[k] = 0.f; }
    Flags of = {0};
    SIZED(m, of, f->joints.n);
    for (size_t j = 0; j < of.n; j++) of.p[j] = rig_under(f, j, top);
    for (size_t v = 0; v < f->skin.n && v < f->mesh.at.n; v++) {
        const V3 p = f->mesh.at.p[v];
        if (!AT(of, f->skin.p[v].c[0].bone) || p.c[2] > r->tip.c[2] + 0.012f * b->size) continue;
        for (int k = 0; k < 8; k++) { const float a = PIf * (float)k / 4.f, d = (p.c[0] - r->tip.c[0]) * cosf(a) + (p.c[1] - r->tip.c[1]) * sinf(a); if (d > most_[k]) { most_[k] = d; far[k] = p; } }
    }
    for (int k = 0; k < 8; k++) PUSH(m, s->rim, trs_from(&(Trs){far[k], STILL, v3(1.f, 1.f, 1.f)}, &AT(b->rest, last)).t);
}
static void see(Mem *m, const KeysBody *b, const Clip *c, Standings all, float extra) {
    Pose g = {0};
    for (size_t k = 0; k < all.n; k++) { all.p[k].down.n = 0; all.p[k].at.n = 0; all.p[k].turned.n = 0; }
    for (size_t i = 0; i < c->frames.n; i++) {
        rig_globals(m, &b->f->joints, c->frames.p[i], &g);
        for (size_t k = 0; k < all.n; k++) {
            const KeysRow *r = &b->rows.p[all.p[k].of];
            const V3 at = keys_tip(r, g);
            PUSH(m, all.p[k].at, at);
            PUSH(m, all.p[k].turned, AT(g, foot_bone(r)).r);
            PUSH(m, all.p[k].down, at.c[2] <= r->tip.c[2] + extra);
        }
    }
}
static void put(const KeysBody *b, const Standing *s, Pose p, Pose g, V3 to, Quat turned) {
    const KeysRow *r = &b->rows.p[s->of];
    keys_put(b->f, r, p, g, r->foot && r->foot < r->bones.n ? &turned : NULL, to, NULL);
}
/// Each stay of a foot on the floor at one place: where it is slowest first.
static void hold(Mem *m, const KeysBody *b, Clip *c, Standings all, const Floats *much, float fade) {
    const size_t n = c->frames.n, w = place((double)ceilf(fade * c->fps));
    Pose g = {0};
    for (size_t k = 0; k < all.n; k++) {
        const Standing *s = &all.p[k];
        V3s off = {0};
        Quats as = {0};
        Floats by = {0};
        SIZED(m, off, n);
        SIZED(m, as, n);
        SIZED(m, by, n);
        FILL(off, v3(0.f, 0.f, 0.f));
        FILL(as, STILL);
        FILL(by, 0.f);
        for (size_t i = 0; i < n;) {
            size_t to = i;
            while (to < n && s->down.p[to]) to++;
            if (to == i) { i++; continue; }
            float quick = 0.f;
            size_t at = i;
            #define PACE(q) ({ const V3 a_ = AT(s->at, (q) ? (q) - 1 : 0), z_ = AT(s->at, (q) + 1 < n ? (q) + 1 : n - 1); hypotf(z_.c[0] - a_.c[0], z_.c[1] - a_.c[1]); })
            for (size_t q = i; q < to; q++) quick = mostf(quick, PACE(q));
            while (at + 1 < to && PACE(at) > 0.1f * quick) at++;
            #undef PACE
            // A loop's last stay is its first, and at the same place.
            const Quat turned = s->turned.p[at];
            V3 there = s->at.p[at];
            there.c[2] = b->rows.p[s->of].tip.c[2];
            const size_t from = i > w ? i - w : 0, till = to + w < n ? to + w : n;
            for (size_t q = from; q < till; q++) {
                const float in = q < i ? 1.f - (float)(i - q) / (float)(w + 1) : q >= to ? 1.f - (float)(q - to + 1) / (float)(w + 1) : 1.f, x = soft01f(in);
                if (x <= by.p[q]) continue;
                by.p[q] = x;
                off.p[q] = q >= i && q < to ? sub(there, s->at.p[q]) : sub(there, s->at.p[q < i ? i : to - 1]);
                as.p[q] = q >= i && q < to ? turned : quat_slerp(s->turned.p[q], turned, x);
            }
            i = to;
        }
        for (size_t i = 0; i < n; i++) {
            const float x = by.p[i] * AT(*much, i);
            if (!(x > 0.f)) continue;
            rig_globals(m, &b->f->joints, c->frames.p[i], &g);
            put(b, s, c->frames.p[i], g, add(s->at.p[i], mul(off.p[i], x)), quat_slerp(s->turned.p[i], as.p[i], AT(*much, i)));
        }
    }
}
/// The body brought over what stands, a little before it must be there, its feet left where they are. The farthest it went, and what was left at the worst.
static void weigh(Mem *m, const KeysBody *b, Clip *c, Standings all, const Floats *much, float by, float out[2]) {
    const size_t n = c->frames.n;
    const Weights w = weights_of(m, b);
    const int64_t lead = (int64_t)place((double)ceilf(0.16f * sqrtf(b->size / 1.6f) * c->fps)) + 1;
    const size_t up = b->f->joints.p[b->body].parent;
    Pose g = {0};
    V2s gone = {0};
    SIZED(m, gone, n);
    FILL(gone, ((V2){{0.f, 0.f}}));
    for (int round = 0; round < 4; round++) {
        V2s need = {0}, on = {0}, wide = {0};
        out[1] = 0.f;
        for (size_t i = 0; i < n; i++) {
            rig_globals(m, &b->f->joints, c->frames.p[i], &g);
            on.n = 0;
            for (size_t k = 0; k < all.n; k++) if (AT(all.p[k].down, i)) {
                const Trs *last = &AT(g, b->rows.p[all.p[k].of].bones.p[b->rows.p[all.p[k].of].bones.n - 1]);
                for (size_t q = 0; q < all.p[k].rim.n; q++) { const V3 p = trs_point(last, all.p[k].rim.p[q]); PUSH(m, on, (V2){{p.c[0], p.c[1]}}); }
            }
            const V2 d = way_in(m, on, middle_of(w, g));
            out[1] = mostf(out[1], hypotf(d.c[0], d.c[1]));
            PUSH(m, need, d);
        }
        if (out[1] < 0.002f * b->size || round == 3) break;
        for (int64_t i = 0; i < (int64_t)n; i++) {
            V2 a = {{0.f, 0.f}};
            for (int64_t k = -lead; k <= lead; k++) { const V2 q = AT(need, round_to(c, i + k)); if (hypotf(q.c[0], q.c[1]) > hypotf(a.c[0], a.c[1])) a = q; }
            PUSH(m, wide, a);
        }
        for (int64_t i = 0; i < (int64_t)n; i++) {
            float sum[2] = {0.f, 0.f}, whole = 0.f;
            for (int64_t k = -lead; k <= lead; k++) { const float x = (float)(lead + 1 - (k < 0 ? -k : k)); const V2 q = AT(wide, round_to(c, i + k)); whole += x; for (int a = 0; a < 2; a++) sum[a] += q.c[a] * x; }
            const float x = AT(*much, i) * by;
            const V3 d = v3(sum[0] / whole * x, sum[1] / whole * x, 0.f);
            if (len(d) < 1e-7f) continue;
            const Pose p = c->frames.p[i];
            rig_globals(m, &b->f->joints, p, &g);
            for (int a = 0; a < 2; a++) gone.p[i].c[a] += d.c[a];
            out[0] = mostf(out[0], hypotf(gone.p[i].c[0], gone.p[i].c[1]));
            AT(p, b->body).t = add(AT(p, b->body).t, up == NO_BONE ? d : quat_turn(quat_inv(AT(g, up).r), d));
            keys_under(b->f, p, g, b->body);
            for (size_t k = 0; k < all.n; k++) put(b, &all.p[k], p, g, AT(all.p[k].at, i), AT(all.p[k].turned, i));
        }
        // It may be asked only part of the way: then once is all.
        if (by < 0.999f) break;
    }
}
bool keys_plant(Mem *mem, const Figure *f, Clip *c, const RActPlant *a, const char **why) {
    Mem own, *m = &own;
    mem_open(m);
    const KeysBody b = keys_body(m, f);
    Standings all = {0};
    const char *said = NULL;
    for (size_t i = 0; i < b.legs.n; i++) { Standing s = {.of = b.legs.p[i]}; rim_of(m, &b, &s); PUSH(m, all, s); }
    if (!all.n) said = "plant(): it has no legs that stand on the floor; name the bones to hold";
    const double whole_ = (double)clip_length(c), from = a->start, to = a->end.is ? a->end.v : whole_, fade = most(a->fade, 1e-6);
    Floats much = {0};
    for (size_t i = 0; i < c->frames.n; i++) {
        const double t = (double)i / (double)c->fps, in = from <= 1e-6 ? 1. : soft01(clamp01((t - from + fade) / fade)), out = to >= whole_ - 1e-6 ? 1. : soft01(clamp01((to + fade - t) / fade));
        PUSH(m, much, (float)least(in, out));
    }
    if (!said) {
        see(m, &b, c, all, 0.02f * b.size);
        bool any = false;
        for (size_t k = 0; k < all.n; k++) for (size_t i = 0; i < all.p[k].down.n; i++) any |= all.p[k].down.p[i];
        if (!any) said = "plant() found no foot that stands on the floor in all of the clip; name the bones to hold";
    }
    // Feet with names were put down by them already.
    if (!said && !a->bones.n && !motion_feet(m, f).n) { hold(m, &b, c, all, &much, (float)a->fade); see(m, &b, c, all, 0.02f * b.size); }
    if (!said && a->weight > 0.) {
        float out[2] = {0.f, 0.f};
        weigh(m, &b, c, all, &much, (float)a->weight, out);
        JsonPairs o = {0};
        member_tell(mem, &o, "weight_moved_cm", member_real(mem, limb_near((double)out[0] * 100., 10.)));
        member_tell(mem, &o, "still_off_cm", member_real(mem, limb_near((double)out[1] * 100., 10.)));
        ADDED(mem, c->did, limb_object(o));
    }
    if (said) *why = rig_words(mem, "%s", said);
    mem_close(m);
    return !said;
}
