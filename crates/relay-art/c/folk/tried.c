// Tried on in motion: what each of a crowd wears was cut for others and hung by rules, and nobody looks at fifty people one by one. So everybody walks
// and stands once in all he has on before he is let go: where a cloth is drawn out as he strides its points go over to the bones of those beside them,
// and what comes through the thing over it lies deeper from then on.
#include <float.h>
#include "fig/body.h"
#include "over/in.h"
#include "folk/in.h"

LIST(Ids, FolkIdsList);
enum { POSES = 16, STANDS = 16, EASED = 30, PRESSED = 5, LOOKED = 14 };
#define DRAWN 2.6f                                                 // what judge/clip.c calls torn is drawn out to three times its length
#define APART 0.0025f
/// Where all points are in each pose; `by`: how its bones moved, which stays while weights change.
typedef struct { const Figure *f; const Ids *part; const Flags *loose; V3s *at; Xfs *by; const Ids *some; const Tris *tris; const Ids *place; Floats *deep; Mem *hold; Wide **over; Ids look; bool first; const Flags *has; const Floats *hems; Flags *bare, *came; } Trying;

static void poses_of(Mem *m, const Figure *f, Poses *out) {
    for (size_t i = 0; i < f->clips.n; i++) { const Poses *p = &f->clips.p[i].frames; const size_t want = p->n > 60 ? STANDS : POSES, step = (p->n + want - 1) / want; for (size_t k = 0; k < p->n; k++) if (!(k % (step ? step : 1)) || (p->n <= 60 && !(k % ((p->n + 11) / 12)))) PUSH(m, *out, p->p[k]); }        // and those dress/tear.c looks at
    if (!out->n) return;
    Pose rest = {0};
    for (size_t j = 0; j < f->joints.n; j++) PUSH(m, rest, f->joints.p[j].rest);
    PUSH(m, *out, rest);
}
/// Which way each place faces, of one part at a time.
static V3s faces_of_all(Mem *m, V3s at, const Tris *tris, const Ids *place) {
    V3s o = {0};
    SIZED(m, o, at.n); FILL(o, v3(0.f, 0.f, 0.f));
    for (size_t t = 0; t < tris->n; t++) { const uint32_t *v = tris->p[t].v; const V3 n = cross(sub(AT(at, v[1]), AT(at, v[0])), sub(AT(at, v[2]), AT(at, v[0]))); for (int k = 0; k < 3; k++) o.p[AT(*place, v[k])] = add(o.p[place->p[v[k]]], n); }
    for (size_t v = 0; v < o.n; v++) if (place->p[v] == v) o.p[v] = len(o.p[v]) > 1e-12f ? unit(o.p[v]) : v3(0.f, 0.f, 0.f);
    for (size_t v = 0; v < o.n; v++) o.p[v] = o.p[place->p[v]];
    return o;
}
/// These points anew, or all.
static void put_pose(void *of, size_t from, size_t to) {
    const Trying *w = of;
    for (size_t i = from; i < to; i++) for (size_t k = 0; k < (w->some ? w->some->n : w->f->mesh.at.n); k++) { const size_t v = w->some ? w->some->p[k] : k; const Xf x = rig_blend(w->by[i], &AT(w->f->skin, v)); AT(w->at[i], v) = xf_point(&x, AT(w->f->mesh.at, v)); }
}
static void press_pose(void *of, size_t from, size_t to) {
    Trying *w = of; const size_t parts = w->f->parts.n;
    for (size_t i = from; i < to; i++) {
        Mem m; mem_open(&m);
        const V3s at = w->at[i], up = faces_of_all(&m, at, w->tris, w->place); Ids *of_ = NULL; size_t cap = 0; Floats deep = w->deep[i];
        of_ = mem_grow(&m, NULL, &cap, parts, sizeof *of_);
        for (size_t p = 0; p < parts; p++) of_[p] = (Ids){0};
        for (size_t t = 0; t < w->tris->n; t++) for (int k = 0; k < 3; k++) PUSH(&m, of_[AT(*w->part, t)], w->tris->p[t].v[k]);
        // What is worn over it goes in by a hair's breadth at most from one look to the next: its tree is made once.
        if (w->first) { size_t cap2 = 0; w->over[i] = mem_grow(&w->hold[i], NULL, &cap2, parts, sizeof **w->over); for (size_t p = 1; p < parts; p++) if (!w->loose->p[p] && of_[p].n) w->over[i][p] = bvh_wide_over(&w->hold[i], mesh_tri3s(&m, at, of_[p]), 1); }
        for (size_t q_ = 0; q_ < w->look.n; q_++) {
            const uint32_t t = w->look.p[q_], p = w->part->p[t], *v = w->tris->p[t].v;
            if (w->loose->p[p]) continue;
            static const float IN[7][3] = {{1.f, 0.f, 0.f}, {0.f, 1.f, 0.f}, {0.f, 0.f, 1.f}, {.5f, .5f, 0.f}, {0.f, .5f, .5f}, {.5f, 0.f, .5f}, {.334f, .333f, .333f}};
            for (int j = 0; j < 7; j++) {
                V3 q = {{0}}, n = {{0}}; float by = 0.f;
                for (int k = 0; k < 3; k++) { q = add(q, mul(at.p[v[k]], IN[j][k])); n = add(n, mul(up.p[v[k]], IN[j][k])); }
                if (len(n) < 0.3f) continue;
                n = unit(n);
                for (size_t k = p + 1; k < parts; k++) {
                    Hit hit;
                    if (w->loose->p[k] || !of_[k].n || !wide_ray(&w->over[i][k], add(q, mul(n, APART)), mul(n, -1.f), 0.045f, &hit)) continue;
                    const uint32_t *c = SPAN(of_[k], 3 * (size_t)hit.tri, 3);
                    if (dot(unit(cross(sub(at.p[c[1]], at.p[c[0]]), sub(at.p[c[2]], at.p[c[0]]))), n) > 0.25f) by = mostf(by, hit.t);
                }
                if (by > 0.f) for (int k = 0; k < 3; k++) if (IN[j][k] > 0.f) { float *d = &deep.p[w->place->p[v[k]]]; *d = mostf(*d, by); }
            }
        }
        mem_close(&m);
    }
}
/// How wide a face is across its longest side.
static float wide_of(V3s at, const uint32_t v[3]) { const V3 a = AT(at, v[0]), b = AT(at, v[1]), c = AT(at, v[2]); return len(cross(sub(b, a), sub(c, a))) / mostf(mostf(len(sub(b, a)), len(sub(c, b))), mostf(len(sub(a, c)), 1e-5f)); }
static bool low_down(const Figure *f, uint32_t v) { const FolkLimb is = folk_limb(AT(f->joints, AT(f->skin, v).c[0].bone).name); return is != FOLK_REST && is != FOLK_BACK; }
/// Well over the hem of what it is under nobody sees how thin it gets.
static float deeper(const Floats *hems, size_t part, float z) { float o = 0.f; const float by = 0.03f; for (size_t k = part + 1; k < hems->n; k++) o = mostf(o, by * withinf((z - hems->p[k] - 0.02f) / 0.06f, 0.f, 1.f)); return o; }
/// Places that are drawn apart, by two: all that hang together so hang on the same bones from now on.
typedef struct { float far; uint32_t a, b; } Drawn; LIST(Drawn, Drawns);
static int by_far(const void *a, const void *b) { const Drawn *x = a, *y = b; return x->far != y->far ? (x->far < y->far ? -1 : 1) : x->a != y->a ? (x->a < y->a ? -1 : 1) : (x->b > y->b) - (x->b < y->b); }
static void as_one(Mem *m, Figure *f, const Ids *said, bool shortest, size_t bones_each) {
    // The shortest first: those are drawn out the most.
    Drawns all = {0}; Ids sorted = {0}; const Ids *pairs = &sorted;
    for (size_t e = 0; e + 1 < said->n; e += 2) PUSH(m, all, ((Drawn){len(sub(AT(f->mesh.at, said->p[e]), AT(f->mesh.at, said->p[e + 1]))), said->p[e], said->p[e + 1]}));
    if (all.n && shortest) qsort(all.p, all.n, sizeof *all.p, by_far);
    for (size_t e = 0; e < all.n; e++) { PUSH(m, sorted, all.p[e].a); PUSH(m, sorted, all.p[e].b); }
    Ids one = {0}; FolkIdsList of_one = {0}; V3s lo = COPY_OF(m, f->mesh.at), hi = COPY_OF(m, f->mesh.at);
    for (size_t v = 0; v < f->mesh.at.n; v++) PUSH(m, one, (uint32_t)v);
#define ROOT(x) ({ uint32_t x_ = (x); while (AT(one, x_) != x_) { one.p[x_] = one.p[one.p[x_]]; x_ = one.p[x_]; } x_; })
    for (size_t e = 0; e + 1 < pairs->n; e += 2) { 
        // No more than a hand's breadth: a whole coat that goes along as one is a board.
        const uint32_t a = ROOT(pairs->p[e]), b = ROOT(pairs->p[e + 1]), to = a < b ? a : b; V3 l, h; float far = 0.f;
        if (a == b) continue;
        for (int k = 0; k < 3; k++) { l.c[k] = leastf(lo.p[a].c[k], lo.p[b].c[k]); h.c[k] = mostf(hi.p[a].c[k], hi.p[b].c[k]); far = mostf(far, h.c[k] - l.c[k]); }
        if (far > 0.06f && far > 1.2f * len(sub(f->mesh.at.p[pairs->p[e]], f->mesh.at.p[pairs->p[e + 1]]))) continue;
        one.p[a > b ? a : b] = to; lo.p[to] = l; hi.p[to] = h;
    }
    SIZED(m, of_one, f->mesh.at.n); for (size_t v = 0; v < f->mesh.at.n; v++) of_one.p[v] = (Ids){0};
    for (size_t e = 0; e < pairs->n; e++) { Ids *l = &of_one.p[ROOT(pairs->p[e])]; bool is = false; for (size_t k = 0; k < l->n; k++) is |= l->p[k] == pairs->p[e]; if (!is) PUSH(m, *l, pairs->p[e]); }
    for (size_t v = 0; v < f->mesh.at.n; v++) if (of_one.p[v].n) {
        Shares both = {0}; const Ids *l = &of_one.p[v];
        for (size_t q = 0; q < l->n; q++) for (int j = 0; j < HANGS; j++) { const Share x = f->skin.p[l->p[q]].c[j]; size_t k = 0; if (!(x.by > 0.f)) continue; while (k < both.n && both.p[k].bone != x.bone) k++; if (k < both.n) both.p[k].by += x.by; else PUSH(m, both, x); }
        if (both.n) for (size_t q = 0; q < l->n; q++) f->skin.p[l->p[q]] = rig_hang_on(both, bones_each);
    }
#undef ROOT
}
/// Out of a pleat a skirt faces back in, and what is pressed in there would come out as a horn: what hangs round the legs is in where they are.
static void hung_out(const Figure *f, const Flags *at_part, const Floats *hems, V3s up) {
    const size_t hip = rig_joint(f, "pelvis");
    if (hip == NO_BONE) return;
    float y = 0.f, many = 0.f;
    for (size_t v = 0; v < up.n; v++) if (AT(f->skin, v).c[0].bone == hip) { y += f->mesh.at.p[v].c[1]; many += 1.f; }
    y /= mostf(many, 1.f);
    for (size_t v = 0; v < up.n; v++) if (at_part->p[v] && AT(*hems, at_part->p[v]) < FLT_MAX) {
        const V3 p = f->mesh.at.p[v], way = v3(p.c[0], p.c[1] - y, 0.f);
        if (len(way) > 0.05f && dot(up.p[v], unit(way)) < 0.35f) up.p[v] = unit(way);
    }
}
/// Whether faces that come through are under it wherever they do not, as he moves: those nobody misses.
static void under_pose(void *of, size_t from, size_t to) {
    Trying *w = of; const size_t parts = w->f->parts.n;
    for (size_t i = from; i < to; i++) {
        const V3s at = w->at[i];
        for (size_t q_ = 0; q_ < w->look.n; q_++) {
            const uint32_t t = w->look.p[q_], p = w->part->p[t], *v = w->tris->p[t].v; const V3 a = at.p[v[0]], b = at.p[v[1]], c = at.p[v[2]], n = unit(cross(sub(b, a), sub(c, a))), mid = mul(add(a, add(b, c)), 1.f / 3.f), at_[4] = {mid, mul(add(a, mid), 0.5f), mul(add(b, mid), 0.5f), mul(add(c, mid), 0.5f)};
            // Of a cloth a corner may be out: something of another part is over nearly all of it.
            bool all = true, lap = false; int out = 0;
            for (size_t k = p + 1; k < parts; k++) lap |= w->hems->p[k] < FLT_MAX;
            for (int j = 0; j < 4 && all; j++) {
                bool is = false;
                for (size_t k = p + 1; k < parts && !is; k++) {
                    if (w->loose->p[k] || !w->has->p[k] || (!p && w->hems->p[k] == FLT_MAX) || (w->hems->p[k] < FLT_MAX && AT(w->f->mesh.at, v[0]).c[2] < w->hems->p[k] + 0.06f)) continue;
                    for (int way = 0; way < 2 && !is; way++) { Hit h; is = wide_ray(&w->over[i][k], add(at_[j], mul(n, 1e-4f)), mul(n, way ? -1.f : 1.f), way ? (p && w->hems->p[k] < FLT_MAX ? 0.11f : 0.05f) : 0.15f, &h); if (is && way) w->came[i].p[q_] = 1; }
                }
                out += !is; all = out <= (!p ? 0 : lap ? 2 : 1);
            }
            if (!p && !low_down(w->f, v[0])) all = false;
            if (!all) w->bare[i].p[q_] = 1;
        }
    }
}
/// All that is asked again and again of one who is tried on, for as long as `own` is. False: he has no clips, or is of no parts.
typedef struct { Trying w; Poses poses; Tris tris; Ids place, part, all; Flags at_part; } TriedOn;
static bool tried_on(Mem *own, Mem *m, Figure *f, const Flags *loose, const Floats *hems, TriedOn *o) {
    const Layer *l = mesh_layer(&f->mesh, "part"); const size_t n = f->mesh.at.n; V3s apart = {0};
    *o = (TriedOn){0};
    poses_of(own, f, &o->poses);
    if (!o->poses.n || !l || l->data.kind != OF_U32) return false;
    o->part = l->data.u32;
    for (size_t c = 0; c + 2 < f->mesh.corners.n; c += 3) PUSH(own, o->tris, ((Tri){{f->mesh.corners.p[c], f->mesh.corners.p[c + 1], f->mesh.corners.p[c + 2]}}));
    SIZED(own, o->at_part, n); FILL(o->at_part, 0);
    for (size_t t = 0; t < o->tris.n; t++) for (int k = 0; k < 3; k++) o->at_part.p[o->tris.p[t].v[k]] = (uint8_t)AT(o->part, t);
    // Each part by itself: two that touch are two.
    for (size_t v = 0; v < n; v++) PUSH(own, apart, add(f->mesh.at.p[v], v3(10.f * (float)o->at_part.p[v], 0.f, 0.f)));
    o->place = folk_places(own, apart, 1.5e-3f);
    for (size_t t = 0; t < o->tris.n; t++) if (!loose->p[o->part.p[t]]) PUSH(own, o->all, (uint32_t)t);
    size_t c1 = 0, c2 = 0; const size_t poses = o->poses.n;
    o->w = (Trying){.f = f, .part = &o->part, .loose = loose, .hems = hems, .tris = &o->tris, .place = &o->place, .at = mem_grow(own, NULL, &c1, poses, sizeof(V3s)), .by = mem_grow(own, NULL, &c2, poses, sizeof(Xfs))};
    for (size_t i = 0; i < poses; i++) { o->w.by[i] = (Xfs){0}; rig_moves(own, f, o->poses.p[i], &o->w.by[i]); o->w.at[i] = (V3s){0}; SIZED(own, o->w.at[i], n); }
    f->skin = COPY_OF(m, f->skin); f->mesh.at = COPY_OF(m, f->mesh.at);
    return true;
}
/// What is drawn out as he moves: its weights run into those beside them.
static void ease(Figure *f, TriedOn *on, size_t bones_each, unsigned threads) {
    Mem own; Trying *const w = &on->w; V3s *const at = w->at; const Tris tris = on->tris; const Ids place = on->place, *const part = &on->part, all_ = on->all; const size_t n = f->mesh.at.n, bones = f->joints.n, poses = on->poses.n;
    mem_open(&own);
    const float tall = leastf(dress_size(&own, f), 1.f);            // on somebody small less is torn
    Flags low = {0};
    for (size_t v = 0; v < n; v++) { const FolkLimb is = folk_limb(f->joints.p[AT(f->skin, v).c[0].bone].name); PUSH(&own, low, is == FOLK_SKIRT || is == FOLK_SKIRT_TOP); }
    Ids look = all_, held = {0}; Hangs best = {0}; float least_ = FLT_MAX;
    w->some = NULL;
    share(poses, 1, threads, put_pose, w);
    for (int round = 0; round < EASED; round++) {
        Flags bad = {0}; Ids drawn = {0}; float wrong = 0.f; bool any = false; Mem now; mem_open(&now);
        SIZED(&now, bad, n); FILL(bad, 0);
        for (size_t q = 0; q < look.n; q++) for (int k = 0; k < 3 && part->p[look.p[q]]; k++) {
            const size_t t = look.p[q];
            const uint32_t a = tris.p[t].v[k], b = tris.p[t].v[(k + 1) % 3]; const float r = len(sub(f->mesh.at.p[a], f->mesh.at.p[b]));
            float longest = 0.f;
            for (size_t i = 0; i < poses; i++) longest = mostf(longest, len(sub(at[i].p[a], at[i].p[b])));
            if (!(longest > DRAWN * r && longest - r > 0.008f * tall)) continue;
            bad.p[place.p[a]] = bad.p[place.p[b]] = 1; any = true;
            wrong += longest > 2.9f * r && longest - r > 0.0105f * tall ? 1.f + 100.f * (longest - r) : 0.05f;
            if (place.p[a] != place.p[b]) { PUSH(&now, drawn, place.p[a]); PUSH(&now, drawn, place.p[b]); }
        }
        // A face as thin as a hair is a web when it grows wide, however little longer its sides are.
        for (size_t q = 0; q < look.n; q++) if (part->p[look.p[q]]) {
            const uint32_t *v = tris.p[look.p[q]].v; const float r = wide_of(f->mesh.at, v);
            for (size_t i = 0; i < poses; i++) { const float is = wide_of(at[i], v); if (is > 3.4f * r && is > 0.004f) { wrong += is > 4.f * r ? 1.f : 0.05f; for (int k = 0; k < 3; k++) { const uint32_t a = place.p[v[k]], b = place.p[v[(k + 1) % 3]]; bad.p[a] = 1; if (a != b) { PUSH(&now, drawn, a); PUSH(&now, drawn, b); } } any = true; break; } }
        }
        // The best there was is what he gets, for not every step is one forward.
        if (wrong < least_) { least_ = wrong; best = COPY_OF(&own, f->skin); }
        if (!any) { mem_close(&now); break; }
        // Each other way of it begins from the best so far.
        if (round == EASED * 3 / 5 || round == EASED * 4 / 5) { for (size_t v = 0; v < n; v++) f->skin.p[v] = best.p[v]; w->some = NULL; share(poses, 1, threads, put_pose, w); look = all_; held = (Ids){0}; mem_close(&now); continue; }
        // And what is round it, more and more of it, or the next would only be drawn out instead.
        for (int ring = 0; ring < (round < EASED * 3 / 5 ? 2 + round / 2 : 2); ring++) { const Flags was = COPY_OF(&now, bad); for (size_t t = 0; t < tris.n; t++) { const uint32_t *v = tris.p[t].v; if (was.p[place.p[v[0]]] || was.p[place.p[v[1]]] || was.p[place.p[v[2]]]) for (int k = 0; k < 3; k++) bad.p[place.p[v[k]]] = 1; } }
        Ids slot = {0}, of = {0}; Floats sum = {0}, much = {0};
        SIZED(&now, slot, n); FILL(slot, UINT32_MAX);
        for (size_t v = 0; v < n; v++) if (place.p[v] == v && bad.p[v]) { slot.p[v] = (uint32_t)of.n; PUSH(&now, of, (uint32_t)v); }
        SIZED(&now, sum, of.n * bones); FILL(sum, 0.f); SIZED(&now, much, of.n); FILL(much, 0.f);
        for (size_t t = 0; t < tris.n; t++) for (int k = 0; k < 3; k++) for (int way = 0; way < 2; way++) {
            const uint32_t a = place.p[tris.p[t].v[way ? (k + 1) % 3 : k]], b = place.p[tris.p[t].v[way ? k : (k + 1) % 3]], s = slot.p[a];
            if (s == UINT32_MAX || a == b) continue;
            // Of what hangs, from beside it rather than from over it: a hem that goes along with the hips is drawn out all the more.
            const V3 d = sub(f->mesh.at.p[a], f->mesh.at.p[b]); const float by = 1.f / mostf(len(d) + (low.p[a] ? 8.f * fabsf(d.c[2]) : 0.f), 2e-3f);
            much.p[s] += by;
            for (int j = 0; j < HANGS; j++) if (f->skin.p[b].c[j].by > 0.f) sum.p[s * bones + f->skin.p[b].c[j].bone] += by * f->skin.p[b].c[j].by;
        }
        for (size_t s = 0; s < of.n; s++) if (much.p[s] > 0.f) {
            Shares w = {0}; Hang *h = &f->skin.p[of.p[s]];
            for (size_t j = 0; j < bones; j++) { float by = 0.65f * sum.p[s * bones + j] / much.p[s]; for (int k = 0; k < HANGS; k++) if (h->c[k].by > 0.f && h->c[k].bone == j) by += 0.35f * h->c[k].by; if (by > 2e-3f) PUSH(&now, w, ((Share){(uint16_t)j, by})); }
            if (w.n) *h = rig_hang_on(w, bones_each);
        }
        // What will not be eased, the narrow end of a belt, goes along in one piece.
        if (round > EASED * 3 / 5) {
            for (size_t e = 0; e < drawn.n; e++) PUSH(&own, held, drawn.p[e]);
            as_one(&now, f, &held, round > EASED * 4 / 5, bones_each);
        }
        for (size_t v = 0; v < n; v++) if (bad.p[place.p[v]]) f->skin.p[v] = f->skin.p[place.p[v]];
        // Only there is anything another than it was.
        Ids some = {0}; look = (Ids){0};
        for (size_t v = 0; v < n; v++) if (bad.p[place.p[v]]) PUSH(&now, some, (uint32_t)v);
        for (size_t k = 0; k < all_.n; k++) { const uint32_t *v = tris.p[all_.p[k]].v; if (bad.p[place.p[v[0]]] || bad.p[place.p[v[1]]] || bad.p[place.p[v[2]]]) PUSH(&own, look, all_.p[k]); }
        w->some = &some;
        share(poses, 1, threads, put_pose, w);
        mem_close(&now);
    }
    if (best.n) { for (size_t v = 0; v < n; v++) f->skin.p[v] = best.p[v]; w->some = NULL; share(poses, 1, threads, put_pose, w); }
    mem_close(&own);
}
/// face: points that stay where they are; loose: the parts that are hair.
void folk_tried(Mem *m, Figure *f, const Flags *loose, const Flags *face, const Floats *left, const Floats *hems, size_t bones_each, unsigned threads) {
    Mem own; Flags gone = {0}; TriedOn on;
    mem_open(&own);
    if (!tried_on(&own, m, f, loose, hems, &on)) { mem_close(&own); return; }
    const Tris tris = on.tris; const Ids place = on.place, *const part = &on.part, all_ = on.all; const Flags at_part = on.at_part; const Poses poses = on.poses; const size_t n = f->mesh.at.n;
    size_t c1 = 0, c2 = 0, c3 = 0; Floats *deep = mem_grow(&own, NULL, &c1, poses.n, sizeof *deep); Mem *hold = mem_grow(&own, NULL, &c2, poses.n, sizeof *hold);
    for (size_t i = 0; i < poses.n; i++) { deep[i] = (Floats){0}; SIZED(&own, deep[i], n); }
#define w on.w
    w.deep = deep; w.hold = hold; w.over = mem_grow(&own, NULL, &c3, poses.n, sizeof *w.over);
    const V3s bare = COPY_OF(&own, f->mesh.at);
    for (int again = 0; again < 3; again++) {
    ease(f, &on, bones_each, threads);
    // ---- shown through: it lies deeper
    if (again == 2) break;
    for (size_t i = 0; i < poses.n; i++) mem_open(&hold[i]);
    w.look = all_;
    for (int round = 0; round < PRESSED; round++) {
        Mem now; mem_open(&now);
        for (size_t i = 0; i < poses.n; i++) FILL(deep[i], 0.f);
        w.first = !round;
        share(poses.n, 1, threads, press_pose, &w);
        Floats most_ = {0}; float worst = 0.f;
        SIZED(&now, most_, n); FILL(most_, 0.f);
        for (size_t i = 0; i < poses.n; i++) for (size_t v = 0; v < n; v++) most_.p[v] = mostf(most_.p[v], deep[i].p[v]);
        const V3s up = faces_of_all(&now, f->mesh.at, &tris, &place);
        hung_out(f, &at_part, hems, up);
        for (size_t v = 0; v < n; v++) {
            const float by = most_.p[place.p[v]], room = AT(*left, at_part.p[v]) + (low_down(f, (uint32_t)v) ? deeper(hems, at_part.p[v], bare.p[v].c[2]) : 0.f);
            if (!(by > 0.f) || (v < face->n && face->p[place.p[v]])) continue;
            const V3 to = sub(f->mesh.at.p[v], mul(up.p[v], by * 0.9f + 1e-3f)), off = sub(to, bare.p[v]); const float far = len(off);
            f->mesh.at.p[v] = far > room ? add(bare.p[v], mul(off, room / far)) : to;
            worst = mostf(worst, by);
        }
        Ids left_ = {0}, some = {0};
        for (size_t k = 0; k < w.look.n; k++) { const uint32_t *v = tris.p[w.look.p[k]].v; if (most_.p[place.p[v[0]]] > 0.f || most_.p[place.p[v[1]]] > 0.f || most_.p[place.p[v[2]]] > 0.f) PUSH(&own, left_, w.look.p[k]); }
        for (size_t v = 0; v < n; v++) if (most_.p[place.p[v]] > 0.f) PUSH(&now, some, (uint32_t)v);
        w.look = left_; w.some = &some;
        share(poses.n, 1, threads, put_pose, &w);
        mem_close(&now);
        if (worst < 1e-3f) break;
    }
    if (again) {
        Flags has = {0}, keep = {0}; size_t cap6 = 0, cap7 = 0; w.bare = mem_grow(&own, NULL, &cap6, poses.n, sizeof *w.bare); w.came = mem_grow(&own, NULL, &cap7, poses.n, sizeof *w.came); bool any = false;
        SIZED(&own, has, f->parts.n); FILL(has, 0);
        for (size_t t = 0; t < tris.n; t++) has.p[part->p[t]] = 1;
        w.has = &has; w.look = all_;
        // Most of it one sees in the first pose already, and need not be asked again.
        for (int part_ = 0; part_ < 2; part_++) {
            const size_t from = part_ ? 0 : poses.n - 1, to = part_ ? poses.n : 1; Ids left_ = {0};
            for (size_t i = 0; i < poses.n; i++) { w.bare[i] = (Flags){0}; SIZED(&own, w.bare[i], w.look.n); FILL(w.bare[i], 0); w.came[i] = (Flags){0}; SIZED(&own, w.came[i], w.look.n); FILL(w.came[i], 0); }
            if (part_) share(to, 1, threads, under_pose, &w); else under_pose(&w, from, from + to);
            for (size_t q = 0; q < w.look.n; q++) { bool is = true, came = !part_; for (size_t i = 0; i < poses.n; i++) { is &= !w.bare[i].p[q]; came |= w.came[i].p[q]; } if (is && came) PUSH(&own, left_, w.look.p[q]); }
            w.look = left_;
        }
        SIZED(&own, keep, tris.n); FILL(keep, 1);
        for (size_t q = 0; q < w.look.n; q++) { keep.p[w.look.p[q]] = 0; any = true; }
        if (any) gone = COPY_OF(m, keep);
    }
    for (size_t i = 0; i < poses.n; i++) mem_close(&hold[i]);
    }
    // No leg goes along with the other but where they meet.
    const Pose stands = rig_stands(&own, f); float crotch = 0.f;
    for (size_t j = 0; j < f->joints.n; j++) if (!strncmp(f->joints.p[j].name, "thigh", 5)) crotch = mostf(crotch, AT(stands, j).t.c[2] - 0.12f);
    for (size_t v = 0; v < n; v++) {
        Hang *h = &f->skin.p[v]; const FolkLimb is = folk_limb(f->joints.p[h->c[0].bone].name); Shares some_ = {0}; bool two = false;
        if ((is != FOLK_LEFT && is != FOLK_RIGHT) || (at_part.p[v] ? fabsf(f->mesh.at.p[v].c[0]) < 0.06f : fabsf(f->mesh.at.p[v].c[0]) < 0.035f && f->mesh.at.p[v].c[2] > crotch)) continue;
        for (int j = 0; j < HANGS; j++) if (h->c[j].by > 0.f) { const FolkLimb o = folk_limb(f->joints.p[h->c[j].bone].name); if ((o == FOLK_LEFT || o == FOLK_RIGHT) && o != is) two = true; else PUSH(&own, some_, h->c[j]); }
        if (two && some_.n) *h = rig_hang_on(some_, bones_each);
    }
#undef w
    if (gone.n) *f = fig_with(m, f, gone);
    mem_close(&own);
}

// ---- looked at: what an export looks for in every clip (over/poke.c, over/broken.c) is looked for here, and mended while there is a hand on it
typedef struct { const Figure *f; const LookWorn *worn; Mem *m; Poses poses; Floats *deep; Flags *shown; Ids *cover; float *out; } Looking;       // cover: the garment each came through; out: how much one sees of what does, cm2
static void look_pose(void *of, size_t from, size_t to) {
    const Looking *w = of;
    for (size_t i = from; i < to; i++) {
        Mem m; mem_open(&m);
        const V3s at = rig_posed(&m, w->f, w->poses.p[i], (Floats){0}, 1); const Ids *part = &mesh_layer(&w->f->mesh, "part")->data.u32;
        for (size_t s = 0; s < LOOK_SIDES; s++) {
            const LookSide side = seem_side(s); const LookSight o = seem_from(&m, w->worn, at, &side, false);
            for (size_t k = 0; k < o.through.n; k++) { const LookPatch *q = &o.through.p[k]; w->out[i] = mostf(w->out[i], q->area * 1e4f); if (q->area * 1e4f > (AT(*part, q->worst) ? 0.3f : 0.6f)) for (size_t j = 0; j < q->faces.n; j++) { float *d = &AT(w->deep[i], q->faces.p[j].face); *d = mostf(*d, leastf(q->deep, 0.03f)); AT(w->cover[i], q->faces.p[j].face) = q->garment; } }
            for (size_t k = 0; k < o.shown.n; k++) if (o.shown.p[k].area > 1e-4f) AT(w->shown[i], o.shown.p[k].face) = 1;
        }
        mem_close(&m);
    }
}
static V3 mid_of(const Mesh *x, size_t t) { V3 o = {{0}}; for (int k = 0; k < 3; k++) o = add(o, mul(x->at.p[AT(x->corners, 3 * t + (size_t)k)], 1.f / 3.f)); return o; }
void folk_looked(Mem *m, Figure *f, const Flags *loose, const Flags *hand, const Floats *hems, size_t bones_each, unsigned threads) {
    // Which points stay goes by where they are, for faces go and the points are counted anew.
    Flags stays = COPY_OF(m, *hand); V3s bare = COPY_OF(m, f->mesh.at);
    Figure best = *f; float least_ = FLT_MAX;
    for (int round = 0; round < LOOKED; round++) {
        Mem own; mem_open(&own);
        LookWorn worn; const Ids *part = &mesh_layer(&f->mesh, "part")->data.u32; const size_t faces = faces_of(&f->mesh), n = f->mesh.at.n;
        Looking w = {.f = f, .worn = &worn, .m = &own}; Floats deep = {0}; Flags shown = {0}, drawn = {0}, back = {0}; bool any = false; size_t c1 = 0, c2 = 0, c3 = 0, c4 = 0; Ids cover = {0}; float wrong = 0.f; bool torn = false;
        SIZED(&own, deep, faces); FILL(deep, 0.f); SIZED(&own, shown, faces); FILL(shown, 0); SIZED(&own, drawn, faces); FILL(drawn, 0); SIZED(&own, back, faces); FILL(back, 0);
        if (!seem_worn(&own, f, &worn, threads)) { mem_close(&own); return; }
        for (size_t c = 0; c < f->clips.n; c++) { const Poses *p = &f->clips.p[c].frames; for (size_t i = 0; i < p->n; i += every_of(p->n, 16)) PUSH(&own, w.poses, p->p[i]); }
        w.deep = mem_grow(&own, NULL, &c1, w.poses.n, sizeof *w.deep); w.shown = mem_grow(&own, NULL, &c2, w.poses.n, sizeof *w.shown);
        w.cover = mem_grow(&own, NULL, &c3, w.poses.n, sizeof *w.cover); SIZED(&own, cover, faces); FILL(cover, 0);
        for (size_t i = 0; i < w.poses.n; i++) { w.cover[i] = (Ids){0}; SIZED(&own, w.cover[i], faces); FILL(w.cover[i], 0); w.deep[i] = (Floats){0}; SIZED(&own, w.deep[i], faces); FILL(w.deep[i], 0.f); w.shown[i] = (Flags){0}; SIZED(&own, w.shown[i], faces); FILL(w.shown[i], 0); }
        w.out = mem_grow(&own, NULL, &c4, w.poses.n, sizeof *w.out);
        for (size_t i = 0; i < w.poses.n; i++) w.out[i] = 0.f;
        share(w.poses.n, 1, threads, look_pose, &w);
        for (size_t i = 0; i < w.poses.n; i++) if (w.out[i] > 1.5f) wrong += 5.f + w.out[i];         // which over/poke.c would refuse
        for (size_t i = 0; i < w.poses.n; i++) for (size_t t = 0; t < faces; t++) { if (w.cover[i].p[t]) cover.p[t] = w.cover[i].p[t]; deep.p[t] = mostf(deep.p[t], w.deep[i].p[t]); shown.p[t] |= w.shown[i].p[t]; }
        const TearLook look = seem_asked(&worn);
        for (size_t c = 0; c < f->clips.n; c++) { const Tears l = tear_of(&own, f, &f->clips.p[c], &look, threads); for (size_t i = 0; i < l.n; i++) if (l.p[i].cm2 > 2.f) { wrong += 10.f + l.p[i].cm2; any = torn = true; } }
        // Which faces those are: that finding says one point of it alone.
        const float tall = dress_size(&own, f);
        for (size_t c = 0; c < f->clips.n && torn; c++) for (size_t i = 0; i < f->clips.p[c].frames.n && f->clips.p[c].frames.n <= 60; i += (f->clips.p[c].frames.n + 11) / 12) {
            Mem now; mem_open(&now);
            const V3s at = rig_posed(&now, f, f->clips.p[c].frames.p[i], (Floats){0}, 1);
            for (size_t t = 0; t < faces; t++) if (part->p[t] && !loose->p[part->p[t]]) for (int k = 0; k < 3; k++) {
                const uint32_t a = f->mesh.corners.p[3 * t + (size_t)k], b = f->mesh.corners.p[3 * t + (size_t)((k + 1) % 3)]; const float r = len(sub(f->mesh.at.p[a], f->mesh.at.p[b])), l = len(sub(at.p[a], at.p[b]));
                if (l > 2.8f * r && l - r > 0.010f * tall) drawn.p[t] = 1;
            }
            mem_close(&now);
        }
        const BrokenWhole whole = broken_whole(&own, f, threads);
        for (size_t c = 0; c <= f->clips.n; c++) {
            const BrokenSpots l = broken_check(&own, &whole, c ? &f->clips.p[c - 1] : NULL, threads);
            for (size_t i = 0; i < l.n; i++) {
                const BrokenSpot *s = &l.p[i];
                if (s->kind != BROKEN_LOOSE) wrong += s->cm2 > 4.5f ? s->cm2 : 0.05f * s->cm2;
                if ((s->kind != BROKEN_THROUGH && s->kind != BROKEN_DRAWN && s->kind != BROKEN_BACK) || s->cm2 < 2.f) continue;
                const V3 at = mid_of(&f->mesh, s->face);
                // A scrap of skin that nothing lies on any more, seen from within.
                if (s->kind == BROKEN_BACK) { for (size_t t = 0; t < faces && !part->p[s->face]; t++) if (!part->p[t] && (!shown.p[t] || (round > 1 && low_down(f, f->mesh.corners.p[3 * t]))) && len(sub(mid_of(&f->mesh, t), at)) < 0.06f) back.p[t] = 1; continue; }
                for (size_t t = 0; t < faces; t++) if (part->p[t] == part->p[s->face] && (t == s->face || len(sub(mid_of(&f->mesh, t), at)) < (loose->p[part->p[t]] ? 0.015f : s->kind == BROKEN_THROUGH ? 0.05f : 0.03f))) { if (s->kind == BROKEN_THROUGH) { deep.p[t] = mostf(deep.p[t], round ? 0.015f : 0.008f); if (!cover.p[t] && s->layer < f->parts.n) cover.p[t] = s->layer; } else drawn.p[t] = 1; }
            }
        }
        Tris tris = {0}; V3s apart = {0}; Ids at_part = {0}; SIZED(&own, at_part, n); FILL(at_part, 0);
        for (size_t t = 0; t < faces; t++) { const uint32_t *v = SPAN(f->mesh.corners, 3 * t, 3); PUSH(&own, tris, ((Tri){{v[0], v[1], v[2]}})); for (int k = 0; k < 3; k++) at_part.p[v[k]] = part->p[t]; if (loose->p[part->p[t]]) { back.p[t] = deep.p[t] > 0.f; wrong += (float)back.p[t]; deep.p[t] = 0.f; drawn.p[t] = 0; } any |= deep.p[t] > 0.f || drawn.p[t] || back.p[t]; }     // a strand that comes through a hat is cut there
        for (size_t t = 0; t < faces; t++) wrong += deep.p[t] > 0.f ? 0.1f : 0.f;
        if (wrong < least_) { least_ = wrong; best = *f; }
        if (!any || round == LOOKED - 1 || (round > 4 && least_ < 5.f)) { mem_close(&own); break; }
        for (size_t v = 0; v < n; v++) PUSH(&own, apart, add(f->mesh.at.p[v], v3(10.f * (float)at_part.p[v], 0.f, 0.f)));
        const Ids place = folk_places(&own, apart, 1.5e-3f); const V3s up = faces_of_all(&own, f->mesh.at, &tris, &place);
        { Flags of = {0}; for (size_t v = 0; v < n; v++) PUSH(&own, of, (uint8_t)at_part.p[v]); hung_out(f, &of, hems, up); }
        Floats in = {0}; Ids pairs = {0}; Flags keep = {0}; bool less = false;
        SIZED(&own, in, n); FILL(in, 0.f); SIZED(&own, keep, faces); FILL(keep, 1);
        for (size_t t = 0; t < faces; t++) {
            const uint32_t *v = tris.p[t].v;
            // Of a face nothing goes, whatever is in front of it: what a beard hides is an eye once that is gone. Of a hand what a sleeve hides may.
            for (int k = 0; k < 3 && !part->p[t]; k++) if (AT(stays, v[k]) == 1 || (stays.p[v[k]] && shown.p[t])) back.p[t] = 0;
            if (deep.p[t] > 0.f) for (int k = 0; k < 3; k++) { float *d = &in.p[place.p[v[k]]]; *d = mostf(*d, deep.p[t] + 2e-3f); }
            if (drawn.p[t]) for (int k = 0; k < 3; k++) if (place.p[v[k]] != place.p[v[(k + 1) % 3]]) { PUSH(&own, pairs, place.p[v[k]]); PUSH(&own, pairs, place.p[v[(k + 1) % 3]]); }
            if (back.p[t]) { keep.p[t] = 0; less = true; }
            // What was pressed in and still comes through, and shows nowhere by right, goes.
            if (round && deep.p[t] > 0.f && !shown.p[t] && (part->p[t] || low_down(f, v[0]))) { keep.p[t] = 0; less = true; }
        }
        f->mesh.at = COPY_OF(m, f->mesh.at); f->skin = COPY_OF(m, f->skin);
        for (size_t v = 0; v < n; v++) if (in.p[place.p[v]] > 0.f && !AT(stays, v)) f->mesh.at.p[v] = sub(f->mesh.at.p[v], mul(up.p[v], in.p[place.p[v]]));
        // And what it came through makes room where that lies over it.
        Floats out = {0}; SIZED(&own, out, n); FILL(out, 0.f);
        for (size_t t = 0; t < faces; t++) if (deep.p[t] > 0.f && cover.p[t] && cover.p[t] != part->p[t]) {
            const V3 at = mid_of(&f->mesh, t);
            for (size_t v = 0; v < n; v++) if (at_part.p[v] == cover.p[t]) { const float far = len(sub(f->mesh.at.p[v], at)); if (far < 0.08f) out.p[place.p[v]] = mostf(out.p[place.p[v]], (0.5f * deep.p[t] + 2e-3f) * withinf((0.08f - far) / 0.04f, 0.f, 1.f)); }
        }
        for (size_t v = 0; v < n; v++) if (out.p[place.p[v]] > 0.f) f->mesh.at.p[v] = add(f->mesh.at.p[v], mul(up.p[v], out.p[place.p[v]]));
        // Round for round a point could go on and on: no further in than there is room, and out by the thickness of a finger, or it is a horn on a skirt.
        for (size_t v = 0; v < n; v++) { const V3 off = sub(f->mesh.at.p[v], bare.p[v]); const float far = len(off), room = dot(off, up.p[v]) > 0.f ? 0.018f : 0.05f; if (far > room) f->mesh.at.p[v] = add(bare.p[v], mul(off, room / far)); }
        if (pairs.n) { as_one(&own, f, &pairs, true, bones_each); for (size_t v = 0; v < n; v++) f->skin.p[v] = f->skin.p[place.p[v]]; }
        if (less) {
            // The points that are left, in their order.
            Mesh with = f->mesh; Data was = {.kind = OF_U32}; const Data stood = {.kind = OF_V3, .v3 = bare};
            for (size_t v = 0; v < n; v++) PUSH(&own, was.u32, stays.p[v]);
            with.layers = COPY_OF(&own, f->mesh.layers);
            if (!mesh_set(&own, &with, "stays", BY_POINT, &was) || !mesh_set(&own, &with, "bare", BY_POINT, &stood)) give_up("a layer of another length");
            Figure x = *f; x.mesh = with; x = fig_with(m, &x, keep);
            const Ids *left = &mesh_layer(&x.mesh, "stays")->data.u32; stays = (Flags){0};
            for (size_t v = 0; v < left->n; v++) PUSH(m, stays, (uint8_t)left->p[v]);
            bare = COPY_OF(m, mesh_layer(&x.mesh, "bare")->data.v3);
            size_t k = 0; for (size_t i = 0; i < x.mesh.layers.n; i++) if (strcmp(x.mesh.layers.p[i].name, "stays") && strcmp(x.mesh.layers.p[i].name, "bare")) x.mesh.layers.p[k++] = x.mesh.layers.p[i];
            x.mesh.layers.n = k; *f = x;
        }
        TriedOn on;
        // Easing goes over to those beside them what was held together: now and then it stays so.
        if (!(torn && round > 3 && round % 2) && tried_on(&own, m, f, loose, hems, &on)) ease(f, &on, bones_each, threads);
        mem_close(&own);
    }
    *f = best;
}
