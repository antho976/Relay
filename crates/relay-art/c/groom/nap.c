// What lies under the strips of a coat grown by a maker's own numbers: the skin it grows on, once more, a little out of it, and on it a picture of short
// dense hair that goes the way the coat goes there and has its colour in the points. Without it every gap between two strips is a patch of skin.
// It has the strips' own material and pictures.
#include "groom/strip.h"

enum { NAP_SIDE = 256, NAP_HAIRS = 1500 };
#define NAP_WIDE 0.015f                                         /* metres across its picture */
#define NAP_LONG 0.024f                                         /* and along it */
#define NAP_BARE 0.30f                                          /* where its hairs would cover less of the skin than this the skin is seen between them */
#define NAP_FULL 0.80f                                          /* and from here on nothing of it is */

/// What the coat is at a corner of it. hides: how many times over its hairs would cover the skin there; root: the strand it goes with.
typedef struct { uint32_t root; float hides, long_; V3 tone, way; } Here;
LIST(Here, Heres);
typedef struct { const Groom *g; const GroomPosed *p; const GroomCells *near; const Bvh *whole_; V3s roots, ups, at, up; float light; Heres out; } Asking;
static void ask_some(void *of, size_t from, size_t to) {
    const Asking *a = of;
    const Groom *g = a->g;
    const size_t n = a->p->n;
    const float far = a->near->cell;
    for (size_t v = from; v < to; v++) {
        V3 p = AT(a->at, v);
        const V3 up = AT(a->up, v);
        // A corner of large triangles stands well out of the skin: what grows there is asked where the skin is.
        Near on;
        if (a->whole_ && bvh_nearest(a->whole_, p, 0.02f, &on) ) { const uint32_t *t = AT(g->cap->tris, on.tri).v; const V3 q = AT(g->cap->at, t[0]); if (dot(cross(sub(AT(g->cap->at, t[1]), q), sub(AT(g->cap->at, t[2]), q)), up) > 0.f) p = on.at; }
        Here o = {.root = UINT32_MAX};
        float best = FLT_MAX, some = 0.f, hued = 0.f;
        GroomTint tint = {.bright = 1.f};
        V3 root = {{0.f, 0.f, 0.f}}, tip = root, mid = root;
        int32_t b[3];
        cell_key(p, far, b);
        for (int i = 0; i < 27; i++) {
            const uint32_t cell = map_get(&a->near->at, (uint32_t)(b[0] + i % 3 - 1), (uint32_t)(b[1] + i / 3 % 3 - 1), (uint32_t)(b[2] + i / 9 - 1));
            if (cell == UINT32_MAX) continue;
            const uint32_t *in = heap_at(&a->near->in, cell);
            for (size_t k = 0, many = heap_n(&a->near->in, cell); k < many; k++) {
                const uint32_t q = in[k];
                const float d = len(sub(AT(a->roots, q), p));
                // Only what grows on this side: an ear is thin.
                if (d >= far || dot(AT(a->ups, q), up) < 0.2f) continue;
                const GroomRoot *r = &AT(g->roots, q);
                float l = 0.f;
                for (int j = 0; j < 3; j++) l += r->w[j] * AT(g->tie, r->by[j]).c[2];
                some += 1.f;
                mid = add(mid, sub(AT(a->roots, q), p));
                o.long_ += l;
                o.hides += l * r->long_ * 2e-6f * g->style.wide * r->wide;
                // Its colour by the nearer ones: a stripe is to have an edge.
                const float by = sq(sq(1.f - sq(d / far)));
                hued += by;
                if (g->tones.n) root = add(root, mul(AT(g->tones, q), by));
                if (g->tips.n) tip = add(tip, mul(AT(g->tips, q), by));
                if (d < best) { best = d; o.root = q; }
            }
        }
        // None where the nearest is some way off and all of them are to one side: over a nose or an eye beside it. By luck alone some corner in a thousand
        // has none so near, with others all round.
        if (best > 0.27f * far && len(mid) > 0.25f * far * some) o.root = UINT32_MAX;
        if (o.root != UINT32_MAX) {
            const GroomRoot *r = &AT(g->roots, o.root);
            o.long_ /= some;
            // By the edge of it a part of what is looked at has none: so many as there are where it begins.
            o.hides /= 3.14159265f * sq(far);
            if (g->tones.n) tint.own = (RV3Opt){true, mul(root, 1.f / mostf(hued, 1e-6f))};
            if (g->tips.n) tint.tip = (RV3Opt){true, mul(tip, 1.f / mostf(hued, 1e-6f))};
            V3 glow;
            // It is seen between the hairs, some way up them, and less light gets there the longer they are: light goes from hair to hair there, and
            // each takes its own of it, so dark hair is much darker deep in it and white hair hardly.
            o.tone = groom_look_at(&g->look, &tint, 0.45f, &glow);
            for (int j = 0; j < 3; j++) o.tone.c[j] = powf(mostf(o.tone.c[j], 0.f), mix(1.f, 1.25f, ease(o.long_ / 0.03f))) * strip_bright(o.long_) / a->light;
            for (int j = 0; j < 3; j++) { const V3 *l = SPAN(a->p->at, (size_t)r->by[j] * n, n); o.way = add(o.way, mul(sub(l[n / 2], l[0]), r->w[j])); }
        }
        AT(a->out, v) = o;
    }
}
/// Whether a coat's colour changes from one corner to the next so much that one picture cannot have both.
static bool two_hued(const Here *a, const Here *b) {
    if (a->root == UINT32_MAX || b->root == UINT32_MAX) return false;
    float d = 0.f;
    for (int k = 0; k < 3; k++) d += sq(sqrtf(mostf(a->tone.c[k], 0.f)) - sqrtf(mostf(b->tone.c[k], 0.f)));
    return d > 0.02f;
}
/// Each triangle over which it does, as four, while there are no more than so many. false: there was none.
static bool split_at_hues(Mem *m, Mesh *skin, Heres is, size_t most_) {
    Mesh to = {.at = {0}};
    for (size_t i = 0; i < skin->at.n; i++) PUSH(m, to.at, AT(skin->at, i));
    Tris all = {0};
    for (size_t t = 0; t < faces_of(skin); t++) {
        const uint32_t *v = SPAN(skin->corners, t * 3, 3);
        bool two = false;
        const bool room = all.n + 4 + faces_of(skin) - t <= most_;
        for (int k = 0; k < 3 && room; k++) { const uint32_t a = v[k], b = v[(k + 1) % 3]; two |= len(sub(AT(skin->at, a), AT(skin->at, b))) > 0.004f && two_hued(&AT(is, a), &AT(is, b)); }
        if (!two) { PUSH(m, all, ((Tri){{v[0], v[1], v[2]}})); continue; }
        uint32_t mid[3];
        for (int k = 0; k < 3; k++) { mid[k] = (uint32_t)to.at.n; PUSH(m, to.at, lerp(AT(skin->at, v[k]), AT(skin->at, v[(k + 1) % 3]), 0.5f)); }
        for (int k = 0; k < 3; k++) PUSH(m, all, ((Tri){{v[k], mid[k], mid[(k + 2) % 3]}}));
        PUSH(m, all, ((Tri){{mid[0], mid[1], mid[2]}}));
    }
    if (to.at.n == skin->at.n) return false;
    *skin = mesh_of_tris(m, to.at, all);
    return true;
}
GroomNap groom_nap(Mem *m, const Groom *g, const GroomPosed *p, const Figure *on, size_t tris, float light, const GroomCardsWith *with) {
    GroomNap out = {0};
    if (!g->cap || !g->cap->tris.n || tris < 100) return out;
    Mem own;
    mem_open(&own);
    Mesh skin = mesh_of_tris(&own, g->cap->at, g->cap->tris);
    // Where its colours change it is to have more of them.
    const size_t first = with->pictured ? tris / 2 : tris;
    Bvh whole_;
    const bool less_ = on && with->fewer && faces_of(&skin) > first;
    if (less_) {
        whole_ = bvh_new(&own, mesh_tri3s(&own, skin.at, skin.corners), with->threads);
        const Figure all = {.name = on->name, .joints = on->joints, .mats = on->mats, .mesh = skin, .skin = g->cap->hang};
        Figure few;
        // Where it cannot be of fewer it is left as it is.
        if (with->fewer(with->of, &own, &all, first, &few) && faces_of(&few.mesh)) { skin = few.mesh; groom_above(&skin, &whole_, with->threads); }
    }
    Asking a = {.g = g, .p = p, .whole_ = less_ ? &whole_ : NULL, .at = skin.at, .light = light};
    a.up = groom_outward(&own, &skin);
    double area = 0.;
    for (size_t t = 0; t < g->cap->tris.n; t++) { const uint32_t *v = AT(g->cap->tris, t).v; const V3 b = AT(g->cap->at, v[0]); area += (double)len(cross(sub(AT(g->cap->at, v[1]), b), sub(AT(g->cap->at, v[2]), b))) / 2.; }
    for (size_t i = 0; i < g->roots.n; i++) { PUSH(&own, a.roots, AT(g->roots, i).at); PUSH(&own, a.ups, unit(v4_way(&AT(p->ground, (size_t)AT(g->roots, i).by[0] * p->n)))); }
    // Some ninety strands about each corner, or how close they stand is as luck has it, and no closer than two millimetres round it.
    const GroomCells near = groom_cells(&own, a.roots.p, a.roots.n, withinf((float)sqrt(area / (double)most_of(g->roots.n, 1) * 28.), 2e-3f, 0.03f));
    a.near = &near;
    for (int turn = 0; ; turn++) {
        SIZED(&own, a.out, skin.at.n);
        share(skin.at.n, 32, with->threads, ask_some, &a);
        if (!with->pictured || turn == 3 || !split_at_hues(&own, &skin, a.out, tris)) break;
        a.at = skin.at;
        a.up = groom_outward(&own, &skin);
        a.out = (Heres){0};
    }
    // Which triangles have some, how thick it is there, and which corners are where it ends: at an eye, a nose.
    Floats thick = {0}, open = {0};
    SIZED(&own, thick, faces_of(&skin));
    SIZED(&own, open, skin.at.n);
    FILL(open, 0.f);
    for (size_t t = 0; t < faces_of(&skin); t++) {
        const uint32_t *v = SPAN(skin.corners, t * 3, 3);
        float hides = 0.f;
        bool all = true;
        for (int k = 0; k < 3; k++) { const Here *h = &AT(a.out, v[k]); all &= h->root != UINT32_MAX; hides += h->hides / 3.f; }
        AT(thick, t) = !all || hides < NAP_BARE ? 0.f : hides;
        if (!(AT(thick, t) > 0.f)) for (int k = 0; k < 3; k++) AT(open, v[k]) = 1.f;
    }
    for (size_t t = 0; t < faces_of(&skin); t++) {
        const uint32_t *v = SPAN(skin.corners, t * 3, 3);
        const float hides = AT(thick, t), ends = AT(open, v[0]) + AT(open, v[1]) + AT(open, v[2]);
        if (!(hides > 0.f) || ends > 2.5f) continue;
        // Laid on its picture as the hair goes there, each triangle by itself: where two meet the hairs of one end, as they do in a coat.
        const V3 q[3] = {AT(skin.at, v[0]), AT(skin.at, v[1]), AT(skin.at, v[2])}, mid = mul(add(add(q[0], q[1]), q[2]), 1.f / 3.f), up = unit(face_way(&skin, t));
        const V3 lies = add(add(AT(a.out, v[0]).way, AT(a.out, v[1]).way), AT(a.out, v[2]).way);
        V3 way = flat_on(lies, up);
        way = len(way) > 1e-6f ? unit(way) : unit(cross(up, fabsf(up.c[2]) < 0.8f ? v3(0.f, 0.f, 1.f) : v3(1.f, 0.f, 0.f)));
        const V3 side = cross(way, up);
        float reach[2] = {0.f, 0.f}, x[3][2];
        for (int k = 0; k < 3; k++) { x[k][0] = dot(sub(q[k], mid), side) / NAP_WIDE; x[k][1] = dot(sub(q[k], mid), way) / NAP_LONG; for (int c = 0; c < 2; c++) reach[c] = mostf(reach[c], fabsf(x[k][c])); }
        const float less = leastf(1.f, 0.49f / mostf(mostf(reach[0], reach[1]), 1e-6f));
        const bool edge = ends > 0.f && hides >= NAP_FULL;
        float put[2];
        for (uint32_t c = 0; c < 2; c++) { const float room = 0.5f - reach[c] * less; put[c] = 0.5f + room * (2.f * luck_of(g->seed, (uint32_t)t, 140 + c) - 1.f); }
        for (int k = 0; k < 3; k++) {
            const Here *h = &AT(a.out, v[k]);
            const V3 out_ = AT(a.up, v[k]);
            PUSH(m, out.at, add(q[k], mul(out_, nap_high(h->long_))));
            PUSH(m, out.up, out_);
            // Lit as the coat is there, not a triangle at a time.
            const V3 own_way = flat_on(h->way, out_), own_side = cross(unit(own_way), out_);
            PUSH(m, out.side, len(own_way) > 1e-6f && dot(own_side, side) > 0.3f ? unit(own_side) : side);
            PUSH(m, out.uv, ((V2){{put[0] + less * x[k][0], edge ? mix(0.02f, 0.98f, AT(open, v[k])) : put[1] + less * x[k][1]}}));
            PUSH(m, out.root, h->root);
            PUSH(m, out.tone, h->tone);
        }
        PUSH(m, out.kind, edge ? NAP_EDGE : hides < NAP_FULL ? NAP_THIN : NAP_DENSE);
    }
    mem_close(&own);
    return out;
}
/// Its picture: hairs a millimetre or two apart one over the other, all the way across. Thin: a quarter of them, and the skin between. At its edge: dense
/// at one end, and single hairs of all lengths at the other, or it ends in a cut.
GroomSheet groom_nap_sheet(Mem *m, const Groom *g, float light, NapKind kind) {
    GroomSheet out = groom_sheet_new(m, NAP_SIDE, NAP_SIDE);
    out.long_ = NAP_LONG / NAP_WIDE;
    const float w = (float)NAP_SIDE, rough = groom_rough(g);
    if (kind == NAP_DENSE) groom_sheet_ground(&out, v3(0.45f * light, 0.45f * light, 0.45f * light), 0.5f);
    const uint32_t many = kind == NAP_DENSE ? NAP_HAIRS : NAP_HAIRS / 4, seed = g->seed + 7919u * (uint32_t)kind;
    for (uint32_t i = 0; i < many; i++) {
#define OWN(k) luck_of(seed, i, k)
        // Those that grow farthest along lie under those that grow before them.
        const float long_ = w * (kind == NAP_EDGE ? mix(0.3f, 1.f, OWN(150)) : mix(0.16f, 0.42f, OWN(150)));
        const float from = kind == NAP_EDGE ? -0.05f * w * OWN(151) : w * (1.f - 1.35f * ((float)i + OWN(151)) / (float)many), x = w * OWN(152), aside = 0.20f * long_ * (OWN(153) - 0.5f), bend = 0.16f * long_ * (OWN(154) - 0.5f);
        const float half = mix(0.45f, 0.95f, OWN(155)), own = mix(0.85f, 1.08f, OWN(156)), id = OWN(157);
        V2 was = {{x, from}};
        for (int j = 1; j <= 6; j++) {
            const float u = (float)j / 6.f, deep = mix(0.62f, 1.f, ease(u / 0.6f)), lit = own * mix(1.f, deep, 0.3f);
            const V2 now = {{x + aside * u + bend * u * u, from + long_ * u}};
            const GroomInk ink = {v3(leastf(light * lit, 0.98f), leastf(light * lit, 0.98f), leastf(light * lit, 0.98f)), {{0.f, 0.f, 0.f}}, leastf(own * deep, 1.f), id, rough, 0.f, 0.f};
            groom_sheet_line(&out, was, now, half * (1.f - 0.7f * u * u), 1.f, &ink);
            was = now;
        }
#undef OWN
    }
    // As light as the strips are.
    groom_sheet_lit(&out, 0.95f * light);
    groom_sheet_fill(&out);
    return out;
}
void groom_nap_sheets(Mem *m, Mem *pics, const Groom *g, float light, bool pictured, GroomNaps *of, GroomSheets *out) {
    const size_t had = out->n;
    typedef struct { V3 sum; float n; uint32_t at; } Worn;
    LIST(Worn, Worns);
    Mem own;
    mem_open(&own);
    // The hues of what lies under a coat are its own: it is darker than the strips.
    GroomStrips as = {0};
    for (size_t x = 0; x < of->n && pictured; x++) for (size_t t = 0; t < AT(*of, x).kind.n; t++) {
        const V3 *c = SPAN(AT(*of, x).tone, t * 3, 3), tone = mul(add(add(c[0], c[1]), c[2]), 1.f / 3.f);
        PUSH(&own, as, ((GroomStrip){.pieces = 1, .tones = {{tone, tone}, {tone, tone}}}));
    }
    const GroomHues hues = groom_hues(&own, &as);
    Worns worn = {0};
    SIZED(&own, worn, most_of(hues.n, 1) * NAP_KINDS);
    FILL(worn, ((Worn){0}));
    for (int turn = 0; turn < 2; turn++) {
        size_t all = 0;
        for (size_t x = 0; x < of->n; x++) {
            GroomNap *n = &AT(*of, x);
            for (uint32_t t = 0; t < n->kind.n; t++) {
                Worn *w = &AT(worn, (hues.n > 1 ? groom_hue_of(&hues, &AT(as, all), 1.f) : 0) * NAP_KINDS + AT(n->kind, t));
                if (turn) PUSH(m, n->wears, w->at); else { w->sum = add(w->sum, pictured ? AT(as, all).tones[0][0] : v3(1.f, 1.f, 1.f)); w->n += 1.f; }
                all++;
            }
        }
        if (turn) break;
        GroomSheet plain[NAP_KINDS];
        for (int k = 0; k < NAP_KINDS; k++) plain[k] = groom_nap_sheet(&own, g, light, (NapKind)k);
        for (size_t i = 0; i < worn.n; i++) {
            Worn *w = &AT(worn, i);
            if (!(w->n > 0.f)) continue;
            w->at = (uint32_t)(out->n - had);
            const V3 tone = mul(w->sum, 1.f / w->n);
            PUSH(pics, *out, groom_sheet_hued(pics, &plain[i % NAP_KINDS], NULL, &tone));
        }
    }
    if (pictured) for (size_t x = 0; x < of->n; x++) FILL(AT(*of, x).tone, v3(1.f, 1.f, 1.f));
    mem_close(&own);
}
