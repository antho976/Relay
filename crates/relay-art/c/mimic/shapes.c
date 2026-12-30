// The shapes: each point of the skin goes as the place of a scanned face it lies on does; then lids, lips and jaw are seen to on their own.
#include "mimic/in.h"
#include "base/sort.h"
#include "bones/in.h"
#undef NOWHERE

#define DEG 0.017453292f
enum { ACROSS = 25, ARCH_A = 145, ARCH_Z = 40 };
/// What one of its points is on the usual face. tri: UINT32_MAX for none.
typedef struct { uint32_t tri, weld; V3 q, n, as[3]; float by[3], own; bool right, above; } Lies;       // as: how a step along x, y and z of the usual face goes here
LIST(Lies, Lieses);
typedef struct { uint32_t v; float across, up, far, clear, wide, off, side; bool over, lash; } Lid;  // clear: how far off the ball it is; wide: how much of a lid's it is; off: how far from the lid's edge along the skin, in the ball's size
LIST(Lid, Lids);
typedef struct { uint32_t v; float t, by; bool over; } Lip;                                // t: across, 0 to ACROSS - 1; by: how much it follows where the lips are drawn to
LIST(Lip, Lips);
typedef struct { bool is; float low, high, far[ARCH_A][ARCH_Z]; } Arch;                    // the front of a row of teeth, round the mouth's axis
typedef struct { uint32_t a, b; float to_a, to_b; } Beside;                                // and how much either counts for the other
LIST(Beside, Besides);
typedef struct {
    MimicHead *h; const HeadLore *lore; const MimicFit *fit; Ids is, edge; Tris tris; Lieses lies; Lids lid[2]; Lips lips; Besides beside, round; Floats many, corner; Ids at_corner; Ids on; V3s on_by; Floats cling; Tri3s near[2]; Tris near_of[2]; Arch arch[2]; Flags arched;
    int soft, spread; bool fine, tongue; V3s open; V3s *all; float fold;
} Work;

static Quat turn_of(float by) { return quat_axis(v3(1.f, 0.f, 0.f), by); }
static V3 swung(const MimicHead *h, V3 p, float by) { return add(h->hinge, quat_turn(turn_of(by), sub(p, h->hinge))); }
static float much(const Work *w, int shape) {
    const char *name = speak_NAMES[shape];
    for (size_t i = w->h->ask->much.n; i-- > 0;) { const MimicMuch *a = &w->h->ask->much.p[i]; const size_t n = strlen(a->shape); if (!strcmp(a->shape, name) || (!strncmp(a->shape, name, n) && (!strcmp(name + n, "Left") || !strcmp(name + n, "Right")))) return a->by; }
    return 1.f;
}

// ---- where each point lies
typedef struct { float c[6]; } Spread_;
/// What lies round a point counts for it so that their middle is the point itself: else a way that grows evenly over uneven faces comes out in ridges.
static void evened(V3s at, Besides l, Floats many) {
    Mem own, *m = &own; LIST(Spread_, Spreads_); Spreads_ sq = {0}; V3s sum = {0}, by = {0}; Floats low = {0};
    mem_open(m);
    SIZED(m, sq, at.n); memset(sq.p, 0, at.n * sizeof *sq.p); SIZED(m, sum, at.n); FILL(sum, mimic_none()); SIZED(m, by, at.n); FILL(by, mimic_none()); SIZED(m, low, at.n); FILL(low, 0.f);
    #define EACH for (size_t i = 0; i < l.n; i++) for (int s = 0; s < 2; s++)
    #define OF const uint32_t v = s ? l.p[i].b : l.p[i].a, o = s ? l.p[i].a : l.p[i].b; const V3 e = sub(AT(at, o), AT(at, v))
    EACH { OF; float *q = sq.p[v].c; q[0] += e.c[0] * e.c[0]; q[1] += e.c[0] * e.c[1]; q[2] += e.c[0] * e.c[2]; q[3] += e.c[1] * e.c[1]; q[4] += e.c[1] * e.c[2]; q[5] += e.c[2] * e.c[2]; sum.p[v] = add(sum.p[v], e); }
    for (size_t v = 0; v < at.n; v++) {
        const float *q = sq.p[v].c, more = 0.03f * (q[0] + q[3] + q[5]); const V3 b = sum.p[v];
        if (!(more > 0.f)) continue;
        const double a = q[0] + more, d = q[3] + more, f = q[5] + more, c01 = q[1], c02 = q[2], c12 = q[4], A = d * f - c12 * c12, B = c02 * c12 - c01 * f, C = c01 * c12 - c02 * d, det = a * A + c01 * B + c02 * C;
        if (!(det > 0.)) continue;
        by.p[v] = v3((float)((A * b.c[0] + B * b.c[1] + C * b.c[2]) / det), (float)((B * b.c[0] + (a * f - c02 * c02) * b.c[1] + (c01 * c02 - a * c12) * b.c[2]) / det), (float)((C * b.c[0] + (c01 * c02 - a * c12) * b.c[1] + (a * d - c01 * c01) * b.c[2]) / det));
    }
    // None may count for less than nothing: at an edge they stay as they were, more or less.
    EACH { OF; low.p[v] = mostf(low.p[v], dot(e, by.p[v])); }
    EACH { OF; const float x = 1.f - dot(e, by.p[v]) * (low.p[v] > 0.9f ? 0.9f / low.p[v] : 1.f); if (s) l.p[i].to_b = x; else l.p[i].to_a = x; many.p[v] += x; }
    #undef OF
    #undef EACH
    mem_close(m);
}
static void lies_on(Mem *m, Work *w) {
    const MimicHead *h = w->h; const Mesh *g = &h->f->mesh; const Scan *s = &w->lore->scan; const CageNet *net = &AT(s->base.nets, 0); const MimicMouth *k = &h->mouth; Flags above = {0}; const Ids weld = mimic_weld(m, h, &above);
    Tris all[3] = {{0}, {0}, {0}}; Bvh tree[3];
    // A place over the line between the lips is looked for on the upper lip alone, and one under it on the lower: where they meet the two are one place.
    for (size_t f = 0; f < cage_faces(net); f++) {
        size_t n, low = 0, up = 0; const uint32_t *v = cage_face(net, f, &n); bool in = false;
        for (size_t i = 0; i < n; i++) { in |= (AT(s->is, v[i]) & 3) != 0; if (AT(s->lip, v[i]) <= 14) { if (AT(s->upper, v[i])) up++; else low++; } }
        for (size_t i = 2; !in && i < n; i++) { const Tri t = {{v[0], v[i - 1], v[i]}}; PUSH(m, all[2], t); if (low < n) PUSH(m, all[1], t); if (up < n) PUSH(m, all[0], t); }
    }
    for (int i = 0; i < 3; i++) { Tri3s t = {0}; for (size_t j = 0; j < all[i].n; j++) PUSH(m, t, ((Tri3){{AT(s->base.on, all[i].p[j].v[0]), AT(s->base.on, all[i].p[j].v[1]), AT(s->base.on, all[i].p[j].v[2])}})); tree[i] = bvh_new(m, t, h->threads); }
    const V3s up = rig_smooth_normals(m, g);
    SIZED(m, w->lies, g->at.n);
    // Under a face that is fuller than its own the nearest place leaps from one to the next, and what goes with it goes in ridges: the way there is made even, and from there it is looked for again.
    V3s way = {0}; int round = 0;
    SIZED(m, way, g->at.n); FILL(way, mimic_none());
again:
    w->tris.n = 0;
    for (size_t v = 0; v < g->at.n; v++) {
        Lies l = {.tri = UINT32_MAX, .weld = AT(weld, v), .above = above.p[v]}; const V3 p = g->at.p[v]; float far; Near at;
        const float a = mimic_angle(k, p, &far); const bool near = a > k->from - 0.05f && a < k->to + 0.05f && fabsf(p.c[2] - mimic_line(k, a, NULL)) < 0.7f * k->wide;
        if (w->is.p[v] == IS_SKIN) {
            const V3 there = mimic_warped(&w->fit->there, p); V3 q = add(there, way.p[v]); l.right = q.c[0] < 0.f; q.c[0] = fabsf(q.c[0]);
            const int which = near ? l.above : 2;
            if (bvh_nearest(&tree[which], q, 5.f, &at)) {
                const Tri t = AT(all[which], at.tri); const Carried c = skull_shares(at.at, t, s->base.on); float own = 0.f;
                l.tri = w->tris.n > UINT32_MAX - 1 ? UINT32_MAX : (uint32_t)w->tris.n; PUSH(m, w->tris, t);
                for (int i = 0; i < 3; i++) { l.by[i] = c.by.c[i]; own += c.by.c[i] * AT(s->own, t.v[i]); }
                l.q = v3(l.right ? -at.at.c[0] : at.at.c[0], at.at.c[1], at.at.c[2]); l.n = AT(up, v);
                way.p[v] = sub(l.q, there);
                // Over a wide step: how far a jaw goes is not to hang on what lies right beside.
                for (int i = 0; i < 3; i++) { V3 e = mimic_none(); e.c[i] = 1.5f; l.as[i] = mul(sub(mimic_warped(&w->fit->here, add(l.q, e)), mimic_warped(&w->fit->here, sub(l.q, e))), 1.f / 3.f); }
                l.own = mimic_01(own) * (1.f - mimic_soft((len(way.p[v]) - 1.2f) / 3.f));
            }
        }
        w->lies.p[v] = l;
    }
    if (round) return;
    // ---- which lie beside which
    LIST(uint64_t, Longs); Longs ed = {0}; float sum = 0.f; size_t near = 0;
    for (size_t c = 0; c < g->corners.n; c++) {
        const uint32_t x = g->corners.p[c], y = AT(g->corners, c - c % 3 + (c % 3 + 1) % 3); const uint32_t a = AT(w->lies, x).weld, b = AT(w->lies, y).weld;
        if (w->is.p[x] != IS_SKIN || w->lies.p[x].tri == UINT32_MAX || a == b) continue;
        PUSH(m, ed, (uint64_t)(a < b ? a : b) << 32 | (a < b ? b : a));
        const float d = fabsf(g->at.p[x].c[2] - mimic_line(k, 0.f, NULL)); if (d < 1.5f * k->wide && fabsf(g->at.p[x].c[0] - h->mid) < 1.5f * k->wide) { sum += len(sub(g->at.p[x], g->at.p[y])); near++; }
    }
    sort_numbers(ed.p, ed.n);
    SIZED(m, w->many, g->at.n); FILL(w->many, 0.f);
    for (size_t i = 0; i < ed.n; i++) if (!i || ed.p[i] != ed.p[i - 1]) PUSH(m, w->beside, ((Beside){(uint32_t)(ed.p[i] >> 32), (uint32_t)ed.p[i], 1.f, 1.f}));
    evened(g->at, w->beside, w->many);
    const float edge = near ? sum / (float)near / h->cm : 1.f, x = 0.20f / mostf(edge, 1e-3f);
    w->soft = (int)withinf(x * x, 0.f, 16.f); w->fine = edge < 0.16f;
    // ---- beside the corners, where all that the lips part by has to go into the skin between
    { const float n = 0.22f * k->wide / (h->cm * mostf(edge, 1e-3f)); w->spread = (int)withinf(4.f * n * n, 0.f, 260.f); }
    SIZED(m, w->corner, g->at.n); FILL(w->corner, 0.f);
    for (int i = 0; i < 2; i++) {
        float out; const float a = i ? k->to : k->from, z = mimic_line(k, a, &out); const V3 at = v3(k->axis.c[0] + out * sinf(a), k->axis.c[1] - out * cosf(a), z);
        for (size_t v = 0; v < g->at.n; v++) if (w->many.p[v] > 0.f) w->corner.p[v] = mostf(w->corner.p[v], 1.f - mimic_soft(len(sub(g->at.p[v], at)) / (0.4f * k->wide)));
    }
    for (size_t i = 0; i < w->beside.n; i++) { const Beside e = w->beside.p[i]; if (w->corner.p[e.a] > 0.f || w->corner.p[e.b] > 0.f) PUSH(m, w->round, e); }
    for (uint32_t v = 0; v < g->at.n; v++) if (w->corner.p[v] > 0.f) PUSH(m, w->at_corner, v);
    // ---- once more from places that lie evenly
    { V3s sum = {0}; const float n = 0.5f / mostf(edge, 1e-3f); const int many = (int)withinf(2.f * n * n, 0.f, 60.f);
      SIZED(m, sum, g->at.n);
      for (int times = 0; times < many; times++) {
          FILL(sum, mimic_none());
          for (size_t i = 0; i < w->beside.n; i++) { const Beside e = w->beside.p[i]; sum.p[e.a] = add(sum.p[e.a], mul(way.p[e.b], e.to_a)); sum.p[e.b] = add(sum.p[e.b], mul(way.p[e.a], e.to_b)); }
          for (size_t v = 0; v < g->at.n; v++) if (w->many.p[v] > 0.f) way.p[v] = lerp(way.p[v], mul(sum.p[v], 1.f / w->many.p[v]), 0.5f);
      }
      for (size_t v = 0; v < g->at.n; v++) if (w->is.p[v] == IS_SKIN) way.p[v] = way.p[weld.p[v]];
      round++;
      if (many) goto again; }
}

// ---- lids
/// How far each is from the edge along the skin: a brow that hangs over the lid is near it through the air and far along the way the lid is drawn.
typedef struct { uint32_t to, next; float far; } Way_;
LIST(Way_, Ways_);
static void from_edge(const Work *w, const MimicEye *e, Lids l) {
    Mem own, *m = &own; const V3s at = w->h->f->mesh.at; Ids first = {0}, of = {0}, line = {0}; Ways_ ways = {0}; Flags in = {0}; Floats best = {0};
   
    mem_open(m);
    SIZED(m, of, at.n); FILL(of, UINT32_MAX);
    for (size_t i = 0; i < l.n; i++) {
        const uint32_t v = AT(w->lies, l.p[i].v).weld;
        if (AT(of, v) == UINT32_MAX) { of.p[v] = (uint32_t)best.n; PUSH(m, best, FAR_OFF); PUSH(m, first, UINT32_MAX); PUSH(m, in, 0); }
        best.p[of.p[v]] = leastf(best.p[of.p[v]], l.p[i].off);
    }
    for (size_t i = 0; i < w->beside.n; i++) {
        const uint32_t a = of.p[w->beside.p[i].a], b = of.p[w->beside.p[i].b]; const float d = len(sub(at.p[w->beside.p[i].a], at.p[w->beside.p[i].b])) / e->r;
        if (a == UINT32_MAX || b == UINT32_MAX) continue;
        PUSH(m, ways, ((Way_){b, first.p[a], d})); first.p[a] = (uint32_t)ways.n - 1;
        PUSH(m, ways, ((Way_){a, first.p[b], d})); first.p[b] = (uint32_t)ways.n - 1;
    }
    for (size_t i = 0; i < best.n; i++) if (best.p[i] == 0.f) { PUSH(m, line, (uint32_t)i); in.p[i] = 1; }
    for (size_t i = 0; i < line.n && line.n < 40 * best.n + 40; i++) {
        const uint32_t a = line.p[i]; in.p[a] = 0;
        for (uint32_t k = first.p[a]; k != UINT32_MAX; k = ways.p[k].next) { const Way_ x = ways.p[k]; const float d = best.p[a] + x.far; if (d < best.p[x.to] - 1e-6f) { best.p[x.to] = d; if (!in.p[x.to]) { in.p[x.to] = 1; PUSH(m, line, x.to); } } }
    }
    for (size_t i = 0; i < l.n; i++) l.p[i].off = best.p[of.p[AT(w->lies, l.p[i].v).weld]];
    mem_close(m);
}
static void lids_on(Mem *m, Work *w) {
    const MimicHead *h = w->h; const Mesh *g = &h->f->mesh; bool lashes = false; size_t shells = 0; Ids shell = {0}; V3s mean = {0}; Floats many = {0};
    // Lashes go with the edge of the lid they grow on, each row or tuft whole.
    for (size_t v = 0; v < w->is.n; v++) lashes |= w->is.p[v] == IS_LASH;
    if (lashes) { shell = bones_shells(m, g, &shells); SIZED(m, mean, shells); SIZED(m, many, shells); FILL(mean, mimic_none()); FILL(many, 0.f); for (size_t v = 0; v < g->at.n; v++) { mean.p[AT(shell, v)] = add(mean.p[AT(shell, v)], g->at.p[v]); many.p[shell.p[v]] += 1.f; } }
    for (int s = 0; s < 2; s++) {
        const MimicEye *e = &h->eye[s];
        if (!e->is || !e->lids) continue;
        for (size_t v = 0; v < g->at.n; v++) {
            const V3 d = sub(g->at.p[v], e->mid); float low, high;
            const bool lash = w->is.p[v] == IS_LASH;
            if ((w->is.p[v] != IS_SKIN && !lash) || len(d) > 2.5f * e->r || dot(d, e->ahead) < -0.2f * e->r) continue;
            const MimicView a = mimic_view(e, g->at.p[v]); mimic_rims(e, a.across, &low, &high);
            if (lash) { float a_, b_; const uint32_t of = AT(shell, v); const MimicView c = mimic_view(e, mul(mean.p[of], 1.f / many.p[of])); mimic_rims(e, c.across, &a_, &b_); PUSH(m, w->lid[s], ((Lid){.v = (uint32_t)v, .across = a.across, .up = a.up, .far = a.far, .clear = a.far, .wide = 1.f, .side = 1.f, .over = c.up > 0.5f * (a_ + b_), .lash = true})); continue; }
            const float mid = 0.5f * (low + high), off = a.up > high ? a.up - high : a.up < low ? low - a.up : 0.f, side = mostf(mostf(e->from - a.across, a.across - e->to), 0.f);
            PUSH(m, w->lid[s], ((Lid){(uint32_t)v, a.across, a.up, a.far, a.far - mimic_round(e, unit(d)), (1.f - mimic_soft((a.far / e->r - 1.35f) / 0.9f)) * (1.f - mimic_soft(sqrtf(off * off + side * side) / (42.f * DEG))), off <= 1.5f * DEG && side <= 0.f && a.far < 1.7f * e->r ? 0.f : FAR_OFF, 1.f - mimic_soft((side - 6.f * DEG) / (24.f * DEG)), a.up > mid, false}));
        }
        from_edge(w, e, w->lid[s]);
    }
    // What of the skin is near each, to look at them again when they are closed.
    for (int s = 0; s < 2; s++) {
        const MimicEye *e = &h->eye[s];
        for (size_t t = 0; e->lids && t < faces_of(g); t++) { const uint32_t *v = &AT(g->corners, t * 3 + 2) - 2; bool in = w->is.p[v[0]] == IS_SKIN; for (int c = 0; c < 3; c++) { const V3 d = sub(g->at.p[v[c]], e->mid); in = in && len(d) < 2.2f * e->r && dot(d, e->ahead) > -0.1f * e->r; } if (in) PUSH(m, w->near_of[s], ((Tri){{v[0], v[1], v[2]}})); }
    }
}
/// How much of the way from the upper lid's edge to the lower's each goes.
static bool lid_goes(int shape, float *up, float *low) {
    static const struct { const char *name; float up, low; } GO[] = {{"eyeBlink", 0.86f, 0.14f}, {"eyeLookDown", 0.50f, -0.08f}, {"eyeLookUp", -0.16f, 0.05f}, {"eyeSquint", 0.18f, 0.36f}, {"eyeWide", -0.24f, -0.04f}, {"cheekSquint", 0.f, 0.20f}};
    for (size_t i = 0; i < sizeof GO / sizeof *GO; i++) if (!strncmp(speak_NAMES[shape], GO[i].name, strlen(GO[i].name))) { *up = GO[i].up; *low = GO[i].low; return true; }
    *up = *low = 0.f;
    return false;
}
static void lids_go(const Work *w, V3s by, int side, float up, float low, float over, const float *more, bool alone, float how) {
    const MimicEye *e = &w->h->eye[side]; const Mesh *g = &w->h->f->mesh; float rim[2][ACROSS], many[2][ACROSS], meet[ACROSS];
    // One lid may lie farther off the ball than the other: they come together, or one looks in between them from beside.
    for (int o = 0; o < 2; o++) for (int c = 0; c < ACROSS; c++) rim[o][c] = many[o][c] = 0.f;
    for (size_t i = 0; alone && i < w->lid[side].n; i++) {
        const Lid *l = &w->lid[side].p[i]; const float at = (l->across - e->from) / (e->to - e->from) * (float)(ACROSS - 1);
        for (int c = 0; l->off <= 0.f && !l->lash && c < ACROSS; c++) { const float t = 1.f - fabsf(at - (float)c) / 2.f; if (t > 0.f) { rim[l->over][c] += t * l->far; many[l->over][c] += t; } }
    }
    for (int c = 0; c < ACROSS; c++) { for (int o = 0; o < 2; o++) if (many[o][c] > 0.f) rim[o][c] /= many[o][c]; for (int o = 0; o < 2; o++) if (many[o][c] == 0.f) rim[o][c] = many[1 - o][c] > 0.f ? rim[1 - o][c] : e->r; meet[c] = leastf(0.5f * (rim[0][c] + rim[1][c]), 1.12f * e->r); }
    for (size_t i = 0; i < w->lid[side].n; i++) {
        const Lid *l = &w->lid[side].p[i]; float a, b, x = mimic_01((l->across - e->from) / (e->to - e->from)) * (float)(ACROSS - 1); size_t k = place((double)x); k = k < ACROSS - 1 ? k : ACROSS - 2; x -= (float)k;
        mimic_rims(e, l->across, &a, &b);
        const float open = b - a, extra = more[k] + (more[k + 1] - more[k]) * x, ends = mimic_soft(open / (8.f * DEG)), go = how * l->side * (l->over ? -(up * open + 0.6f * over * ends + 0.6f * extra) : low * open + 0.4f * over * ends + 0.4f * extra);
        const float span = mostf(l->over ? 0.75f : 0.6f, 1.9f * fabsf(go)), f = 1.f - mimic_soft(l->off / span), near = l->lash ? 1.f : 1.f - mimic_soft((l->far / e->r - (alone ? 1.9f : 1.5f)) / (alone ? 0.6f : 0.9f)), off = l->up - (l->over ? b : a);
        // An edge that is ragged where the skin was made is drawn straight where two are to meet.
        const float even = alone && !l->lash ? -0.8f * off * (1.f - mimic_soft(fabsf(off) / ((22.f - 13.f * ends) * DEG))) * l->side : 0.f;
        // Skin that comes down over the ball lies on it, whatever it hung on before.
        const float rest = meet[k] + (meet[k + 1] - meet[k]) * x, own = rim[l->over][k] + (rim[l->over][k + 1] - rim[l->over][k]) * x, far = alone ? l->far + how * l->side * ((rest - own) * (1.f - mimic_soft(l->off / 0.55f)) + leastf(1.06f * rest - l->far, 0.f) * (l->lash ? 0.f : 1.f) * mimic_soft(l->off / 0.25f) * f * near) : l->far;
        const V3 to = add(e->mid, mul(mimic_way(e, l->across, withinf(l->up + go * f * near + even, -2.8f, 2.8f)), far)), d = sub(to, AT(g->at, l->v));
        AT(by, l->v) = alone ? d : add(mul(by.p[l->v], 1.f - l->wide), mul(d, 1.f));
    }
}
/// Above the edge the skin is drawn along evenly, whatever folds it lay in.
static void lids_eased(Mem *m, const Work *w, V3s by, int side) {
    V3s sum = {0}; Floats much_ = {0}; Flags in = {0};
    SIZED(m, sum, by.n); SIZED(m, much_, by.n); SIZED(m, in, by.n); FILL(much_, 0.f); FILL(in, 0);
    for (size_t i = 0; i < w->lid[side].n; i++) { const Lid *l = &w->lid[side].p[i]; const uint32_t v = AT(w->lies, l->v).weld; in.p[v] = 1; much_.p[v] = 0.6f * mimic_soft((l->off - 0.06f) / 0.2f) * (1.f - mimic_soft((l->far / w->h->eye[side].r - 1.9f) / 0.5f)); }
    Besides near = {0};
    for (size_t i = 0; i < w->beside.n; i++) if (in.p[w->beside.p[i].a] && in.p[w->beside.p[i].b]) PUSH(m, near, w->beside.p[i]);
    for (int times = 0; times < 5 * w->soft; times++) {
        for (size_t i = 0; i < w->lid[side].n; i++) sum.p[AT(w->lies, w->lid[side].p[i].v).weld] = mimic_none();
        for (size_t i = 0; i < near.n; i++) { const Beside e = near.p[i]; sum.p[e.a] = add(sum.p[e.a], mul(sub(by.p[e.b], by.p[e.a]), e.to_a)); sum.p[e.b] = add(sum.p[e.b], mul(sub(by.p[e.a], by.p[e.b]), e.to_b)); }
        for (size_t i = 0; i < w->lid[side].n; i++) { const uint32_t v = w->lies.p[w->lid[side].p[i].v].weld; if (v == w->lid[side].p[i].v && w->many.p[v] > 0.f) by.p[v] = add(by.p[v], mul(sum.p[v], much_.p[v] / w->many.p[v])); }
    }
    for (size_t i = 0; i < w->lid[side].n; i++) { const uint32_t x = w->lid[side].p[i].v; by.p[x] = by.p[w->lies.p[x].weld]; }
}
/// Nothing comes nearer to the ball than it was.
static void lids_clear(const Work *w, V3s by, int side) {
    const MimicEye *e = &w->h->eye[side]; const Mesh *g = &w->h->f->mesh;
    for (size_t i = 0; i < w->lid[side].n; i++) {
        const Lid *l = &w->lid[side].p[i]; const V3 p = add(AT(g->at, l->v), AT(by, l->v)), d = sub(p, e->mid); const float far = len(d), least_ = leastf(l->clear, 0.05f * e->r);
        if (l->lash || l->far > 1.7f * e->r || dot(d, e->ahead) < 0.f || !(far > 1e-9f)) continue;
        const V3 way = mul(d, 1.f / far); const float to = mimic_round(e, way) + least_;
        // What lies on the ball stays on it.
        if (far < to || (l->clear < 0.02f * e->r && l->clear > -0.02f * e->r)) by.p[l->v] = sub(add(e->mid, mul(way, to)), g->at.p[l->v]);
    }
}
/// How far each stretch across stays open, as an angle; the largest is what comes back.
static float lids_open(Mem *m, const Work *w, V3s by, int side, float gap[ACROSS]) {
    const MimicEye *e = &w->h->eye[side]; const Mesh *g = &w->h->f->mesh; Tri3s t = {0}; float worst = 0.f;
    for (size_t i = 0; i < w->near_of[side].n; i++) { const uint32_t *v = w->near_of[side].p[i].v; PUSH(m, t, ((Tri3){{add(AT(g->at, v[0]), AT(by, v[0])), add(AT(g->at, v[1]), AT(by, v[1])), add(AT(g->at, v[2]), AT(by, v[2]))}})); }
    const Bvh skin = bvh_new(m, t, 1);
    for (int i = 0; i < ACROSS; i++) {
        const float x = e->from + (e->to - e->from) * withinf((float)i / (float)(ACROSS - 1), 0.02f, 0.98f), step = 0.7f * DEG; float low, high, run = 0.f, deep; gap[i] = 0.f;
        mimic_rims(e, x, &low, &high);
        for (float u = low - 0.05f; u < high + 0.05f; u += step) { if (mimic_bare(e, &skin, mimic_way(e, x, u), &deep) || mimic_seen(e, &skin, mimic_way(e, x, u))) { run += step; gap[i] = mostf(gap[i], run); } else run = 0.f; }
        worst = mostf(worst, gap[i]);
    }
    // Past the corners too: there one sees in from beside.
    for (int s = 0; s < 2; s++) for (int i = 1; i <= 4; i++) {
        const float x = s ? e->to + 0.06f * (float)i : e->from - 0.06f * (float)i, step = 1.2f * DEG; float low, high, run = 0.f, deep; const int at = s ? ACROSS - 1 : 0;
        mimic_rims(e, x, &low, &high);
        for (float u = low - 0.3f; u < high + 0.3f; u += step) { if (!mimic_bare(e, &skin, mimic_way(e, x, u), &deep) && mimic_seen(e, &skin, mimic_way(e, x, u))) { run += step; gap[at] = mostf(gap[at], run); } else run = 0.f; }
        worst = mostf(worst, gap[at]);
    }
    return worst;
}

// ---- lips and teeth
static void arch_of(const Work *w, MimicIs what, Arch *a) {
    const MimicHead *h = w->h; const Mesh *g = &h->f->mesh; const MimicMouth *k = &h->mouth;
    a->low = FAR_OFF; a->high = -FAR_OFF;
    for (size_t v = 0; v < g->at.n; v++) if (w->is.p[v] == what) { a->low = leastf(a->low, g->at.p[v].c[2]); a->high = mostf(a->high, g->at.p[v].c[2]); }
    for (int i = 0; i < ARCH_A; i++) for (int z = 0; z < ARCH_Z; z++) a->far[i][z] = 0.f;
    if (!(a->high > a->low)) return;
    a->is = true;
    for (size_t t = 0; t < faces_of(g); t++) {
        const uint32_t *v = &AT(g->corners, t * 3 + 2) - 2;
        if (w->is.p[v[0]] != what) continue;
        for (int i = 0; i <= 3; i++) for (int j = 0; i + j <= 3; j++) {
            const V3 p = add(add(mul(g->at.p[v[0]], (float)i / 3.f), mul(g->at.p[v[1]], (float)j / 3.f)), mul(g->at.p[v[2]], (float)(3 - i - j) / 3.f)); float far; const float x = (mimic_angle(k, p, &far) + 3.1416f) / 6.2832f * (float)(ARCH_A - 1), z = (p.c[2] - a->low) / (a->high - a->low) * (float)(ARCH_Z - 1);
            if (x < -0.5f || x > (float)ARCH_A - 0.5f) continue;
            float *c = &SPOT(SPOT(a->far, (size_t)(x + 0.5f)), (size_t)withinf(z + 0.5f, 0.f, (float)(ARCH_Z - 1))); *c = mostf(*c, far);
        }
    }
    // Between two teeth it goes on.
    for (int times = 0; times < 3; times++) for (int z = 0; z < ARCH_Z; z++) { float last = a->far[0][z]; for (int i = 1; i + 1 < ARCH_A; i++) { const float own = a->far[i][z]; if (own == 0.f) a->far[i][z] = mostf(last, a->far[i + 1][z]); last = own; } }
}
static float arch_at(const Arch *a, float angle, float z) {
    const float x = (angle + 3.1416f) / 6.2832f * (float)(ARCH_A - 1), y = (z - a->low) / (a->high - a->low) * (float)(ARCH_Z - 1);
    if (!a->is || x < 0.f || y < -2.f || x > (float)(ARCH_A - 1) || y > (float)(ARCH_Z + 1)) return 0.f;
    const size_t i = place((double)x), j = place((double)withinf(y, 0.f, (float)(ARCH_Z - 1))); float o = 0.f;
    for (size_t p = i; p <= i + 1 && p < ARCH_A; p++) for (size_t q = j; q <= j + 1 && q < ARCH_Z; q++) o = mostf(o, SPOT(SPOT(a->far, p), q));
    return o;
}
/// Lips stay in front of the teeth of either jaw, wherever that is now.
static void lips_clear(Mem *m, const Work *w, V3s by, float jaw, V3 aside) {
    const MimicHead *h = w->h; const Mesh *g = &h->f->mesh; const MimicMouth *k = &h->mouth; const float thick = 0.035f * k->wide; V3s push = {0}, sum = {0}; bool any = false;
    SIZED(m, push, by.n); SIZED(m, sum, by.n); FILL(push, mimic_none());
    for (size_t v = 0; v < g->at.n; v++) for (int i = 0; i < 2; i++) {
        if (!(w->arched.p[v] & (1 << i))) continue;
        V3 p = add(g->at.p[v], by.p[v]); float far;
        if (i) p = swung(h, sub(p, aside), -jaw);
        const float a = mimic_angle(k, p, &far), out = arch_at(&w->arch[i], a, p.c[2]) + thick;
        if (out == thick || far >= out || far < out - 0.9f * k->wide) continue;
        p.c[0] = k->axis.c[0] + out * sinf(a); p.c[1] = k->axis.c[1] - out * cosf(a);
        if (i) p = add(swung(h, p, jaw), aside);
        const V3 d = sub(p, add(g->at.p[v], by.p[v]));
        by.p[v] = add(by.p[v], d); push.p[v] = add(push.p[v], d); any = true;
    }
    // What lies beside goes along, or each tooth shows through as a bump.
    for (int times = 0; any && times < 6 * w->soft; times++) {
        FILL(sum, mimic_none());
        for (size_t i = 0; i < w->beside.n; i++) { const Beside e = w->beside.p[i]; sum.p[e.a] = add(sum.p[e.a], mul(push.p[e.b], e.to_a)); sum.p[e.b] = add(sum.p[e.b], mul(push.p[e.a], e.to_b)); }
        for (size_t v = 0; v < by.n; v++) if (w->many.p[v] > 0.f) { const V3 a = mul(sum.p[v], 0.98f / w->many.p[v]); if (dot(a, a) > dot(push.p[v], push.p[v])) { by.p[v] = add(by.p[v], sub(a, push.p[v])); push.p[v] = a; } }
    }
    for (size_t v = 0; any && v < by.n; v++) if (w->lies.p[v].weld != v && w->is.p[v] == IS_SKIN) by.p[v] = AT(by, w->lies.p[v].weld);
}
static void lips_on(Mem *m, Work *w) {
    const MimicHead *h = w->h; const Mesh *g = &h->f->mesh; const MimicMouth *k = &h->mouth; Flags at = {0};
    SIZED(m, at, g->at.n); FILL(at, 0);
    for (size_t v = 0; v < h->root.n; v++) if (h->root.p[v] != UINT32_MAX) AT(at, h->root.p[v]) = 1;
    // A mouth with no walls behind it: where the skin ends.
    if (!w->edge.n) for (size_t v = 0; v < g->at.n; v++) if (at.p[v]) PUSH(m, w->edge, (uint32_t)v);
    for (int i = 0; i < 2; i++) arch_of(w, i ? IS_LOWER : IS_UPPER, &w->arch[i]);
    SIZED(m, w->arched, g->at.n); FILL(w->arched, 0);
    for (size_t v = 0; v < g->at.n; v++) if (w->is.p[v] == IS_SKIN) {
        const V3 p = g->at.p[v]; float far, out; const float a = mimic_angle(k, p, &far), z = mimic_line(k, a, &out), side = mostf(mostf(k->from - a, a - k->to), 0.f) * out;
        if (p.c[1] > k->axis.c[1] + 2.5f * k->wide || fabsf(p.c[2] - z) > 1.6f * k->wide || far < out - 0.5f * k->wide) continue;
        for (int i = 0; i < 2; i++) if (w->arch[i].is && far > arch_at(&w->arch[i], a, p.c[2])) w->arched.p[v] |= (uint8_t)(1 << i);
        const float off = sqrtf((p.c[2] - z) * (p.c[2] - z) + side * side), by = 1.f - mimic_soft((off - 0.03f * k->wide) / (0.62f * k->wide));
        if (by > 0.f) PUSH(m, w->lips, ((Lip){(uint32_t)v, mimic_01((a - k->from) / (k->to - k->from)) * (float)(ACROSS - 1), by, AT(w->lies, v).above}));
    }
}
/// `by` is changed until the lips stand to each other as they do at rest.
static void lips_meet(const Work *w, V3s by) {
    const MimicHead *h = w->h; const Mesh *g = &h->f->mesh; const MimicMouth *k = &h->mouth;
    for (int times = 0; times < 4; times++) {
        V3 sum[2][ACROSS]; float many[2][ACROSS];
        for (int o = 0; o < 2; o++) for (int i = 0; i < ACROSS; i++) { sum[o][i] = mimic_none(); many[o][i] = 0.f; }
        for (size_t i = 0; i < w->edge.n; i++) {
            const uint32_t v = w->edge.p[i]; const float x = mimic_01((mimic_angle(k, AT(g->at, v), NULL) - k->from) / (k->to - k->from)) * (float)(ACROSS - 1); const int over = AT(w->lies, v).above; const V3 d = AT(by, v);
            for (int c = 0; c < ACROSS; c++) { const float t = 1.f - fabsf(x - (float)c) / 1.5f; if (t > 0.f) { sum[over][c] = add(sum[over][c], mul(d, t)); many[over][c] += t; } }
        }
        V3 gap[ACROSS];
        for (int c = 0; c < ACROSS; c++) gap[c] = many[0][c] > 0.f && many[1][c] > 0.f ? sub(mul(sum[1][c], 1.f / many[1][c]), mul(sum[0][c], 1.f / many[0][c])) : mimic_none();
        for (size_t i = 0; i < w->lips.n; i++) {
            const Lip *l = &w->lips.p[i]; size_t c = place((double)l->t); c = c < ACROSS - 1 ? c : ACROSS - 2; const V3 d = lerp(SPOT(gap, c), SPOT(gap, c + 1), l->t - (float)c);
            AT(by, l->v) = add(AT(by, l->v), mul(d, (l->over ? -0.5f : 0.5f) * l->by));
        }
    }
}

// ---- one shape
static V3 went(const Work *w, const Lies *l, const V3 *left, const V3 *right) {
    const V3 *of = l->right ? right : left; const Tri *t = &AT(w->tris, l->tri); V3 d = mimic_none();
    for (int i = 0; i < 3; i++) d = add(d, mul(of[t->v[i]], l->by[i]));
    if (l->right) d.c[0] = -d.c[0];
    return d;
}
/// Under the teeth of a lower jaw that opens skin stays under them, wherever the throat of a usual head would be: what they would come through goes with the jaw, and what lies beside it some of the way.
static void floor_holds(const Work *w, V3s by, float turns) {
    enum { CELLS = 48 };
    Mem own, *m = &own; const MimicHead *h = w->h; const Mesh *g = &h->f->mesh; const float wide = h->mouth.wide, cell = 0.09f * wide, x0 = h->mouth.axis.c[0] - 0.5f * (float)CELLS * cell; float low[2][CELLS][CELLS], front = FAR_OFF; Floats goes = {0}, sum = {0}; Flags held = {0}; bool any = false;
    mem_open(m);
    for (int k = 0; k < 2; k++) for (int i = 0; i < CELLS; i++) for (int j = 0; j < CELLS; j++) low[k][i][j] = FAR_OFF;
    for (size_t v = 0; v < g->at.n; v++) if (w->is.p[v] == IS_LOWER) front = leastf(front, leastf(g->at.p[v].c[1], swung(h, g->at.p[v], turns).c[1]));
    // How low they reach, at rest and with the jaw open.
    #define CELL(p, i, j) const int i = (int)floorf(withinf((p.c[0] - x0) / cell, -2.f, 2.f * (float)CELLS)), j = (int)floorf(withinf((p.c[1] - front) / cell + 1.f, -2.f, 2.f * (float)CELLS))
    for (size_t v = 0; v < g->at.n; v++) for (int k = 0; k < 2 && w->is.p[v] == IS_LOWER; k++) {
        const V3 p = k ? swung(h, g->at.p[v], turns) : g->at.p[v]; CELL(p, i, j);
        for (int a = i - 1; a <= i + 1; a++) for (int b = j - 1; b <= j + 1; b++) if (a >= 0 && b >= 0 && a < CELLS && b < CELLS) low[k][a][b] = leastf(low[k][a][b], p.c[2]);
    }
    SIZED(m, goes, g->at.n); FILL(goes, 0.f); SIZED(m, held, g->at.n); FILL(held, 0); SIZED(m, sum, g->at.n);
    for (size_t v = 0; v < g->at.n; v++) {
        if (w->is.p[v] != IS_SKIN || w->lies.p[v].above || w->lies.p[v].weld != v || !(w->many.p[v] > 0.f)) continue;
        const V3 p = g->at.p[v], q = add(p, by.p[v]); CELL(p, i, j); CELL(q, a, b);
        if (i < 0 || j < 0 || i >= CELLS || j >= CELLS || a < 0 || b < 0 || a >= CELLS || b >= CELLS || low[0][i][j] == FAR_OFF || low[1][a][b] == FAR_OFF) continue;
        if (p.c[2] < low[0][i][j] && q.c[2] > low[1][a][b] - leastf(0.05f * wide, 0.7f * (low[0][i][j] - p.c[2]))) { goes.p[v] = 1.f; held.p[v] = 1; any = true; }
    }
    #undef CELL
    for (int times = 0; any && times < 90; times++) {
        FILL(sum, 0.f);
        for (size_t i = 0; i < w->beside.n; i++) { const Beside e = w->beside.p[i]; sum.p[e.a] += goes.p[e.b] * e.to_a; sum.p[e.b] += goes.p[e.a] * e.to_b; }
        for (size_t v = 0; v < g->at.n; v++) if (!held.p[v] && w->many.p[v] > 0.f) goes.p[v] = sum.p[v] / w->many.p[v];
    }
    for (size_t v = 0; any && v < g->at.n; v++) if (goes.p[v] > 0.f) by.p[v] = lerp(by.p[v], sub(swung(h, g->at.p[v], turns), g->at.p[v]), mimic_soft(goes.p[v]));
    mem_close(m);
}
static bool nothing(V3 d) { return fabsf(d.c[0]) < 1e-5f && fabsf(d.c[1]) < 1e-5f && fabsf(d.c[2]) < 1e-5f; }
static void soften(Mem *m, const Work *w, V3s by) {
    V3s sum = {0}; const size_t n = by.n;
    SIZED(m, sum, n);
    for (int times = 0; times < w->soft; times++) {
        FILL(sum, mimic_none());
        for (size_t i = 0; i < w->beside.n; i++) { const Beside e = w->beside.p[i]; sum.p[e.a] = add(sum.p[e.a], mul(by.p[e.b], e.to_a)); sum.p[e.b] = add(sum.p[e.b], mul(by.p[e.a], e.to_b)); }
        for (size_t v = 0; v < n; v++) if (w->many.p[v] > 0.f) by.p[v] = lerp(by.p[v], mul(sum.p[v], 1.f / w->many.p[v]), 0.5f);
    }
    for (int times = 0; times < w->spread; times++) {
        for (size_t i = 0; i < w->round.n; i++) { const Beside e = w->round.p[i]; sum.p[e.a] = sum.p[e.b] = mimic_none(); }
        for (size_t i = 0; i < w->round.n; i++) { const Beside e = w->round.p[i]; sum.p[e.a] = add(sum.p[e.a], mul(by.p[e.b], e.to_a)); sum.p[e.b] = add(sum.p[e.b], mul(by.p[e.a], e.to_b)); }
        for (size_t i = 0; i < w->at_corner.n; i++) { const uint32_t v = w->at_corner.p[i]; by.p[v] = lerp(by.p[v], mul(sum.p[v], 1.f / w->many.p[v]), 0.5f * w->corner.p[v]); }
    }
}
static void inside_goes(const Work *w, V3s by, int shape, float jaw, float how) {
    const MimicHead *h = w->h; const Mesh *g = &h->f->mesh; const bool tongue = !strncmp(speak_NAMES[shape], "tongue", 6); const V3 aside = speak_aside(shape, how);
    // Its tongue, where it has one of its own: from its tip to its root as the usual one.
    float tip = FAR_OFF, root = -FAR_OFF;
    for (size_t v = 0; v < g->at.n; v++) if (w->is.p[v] == IS_TONGUE) { tip = leastf(tip, g->at.p[v].c[1]); root = mostf(root, g->at.p[v].c[1]); }
    for (size_t v = 0; v < g->at.n; v++) {
        const uint32_t is = w->is.p[v]; const V3 p = g->at.p[v]; V3 d = mimic_none();
        if (is != IS_LOWER && is != IS_TONGUE && is != IS_WALL) continue;
        if (jaw != 0.f) d = sub(swung(h, p, jaw), p);
        if (is == IS_TONGUE && tongue) {
            V3 q = add(h->at_usual, mul(sub(p, h->at_here), 1.f / h->cm));
            if (v >= h->first && v - h->first < h->usual.n) q = h->usual.p[v - h->first]; else q.c[1] = -9.06f + 5.16f * mimic_01((p.c[1] - tip) / mostf(root - tip, 1e-6f));
            const V3 a = speak_inside(shape, q, 1.f, &q, 0.f, BUST_HINGE); d = add(d, mul(v3(a.c[0], a.c[1] * h->squeeze, a.c[2]), h->cm * how));
        }
        by.p[v] = add(d, mul(aside, h->cm));
        if (is == IS_WALL) by.p[v] = mul(by.p[v], h->deep.p[v]);
    }
}
/// How the skin goes that a point lies on.
static V3 lain(const Work *w, V3s by, size_t v) {
    const uint32_t *t = &AT(w->h->f->mesh.corners, (size_t)w->on.p[v] * 3 + 2) - 2; V3 d = mimic_none();
    for (int i = 0; i < 3; i++) d = add(d, mul(by.p[t[i]], w->on_by.p[v].c[i]));
    return d;
}
static void one(Mem *m, const Work *w, int shape, V3s by) {
    const MimicHead *h = w->h; const Mesh *g = &h->f->mesh; const float how = much(w, shape); const char *name = speak_NAMES[shape]; const bool opens = !strcmp(name, "jawOpen"), closes = !strcmp(name, "mouthClose"), blinks = !strncmp(name, "eyeBlink", 8);
    const float jaw = opens ? SPEAK_JAW * how : 0.f; float up, low; const bool lid = lid_goes(shape, &up, &low); const int side = strlen(name) > 5 && !strcmp(name + strlen(name) - 5, "Right");
    FILL(by, mimic_none());
    if (how == 0.f) return;
    if (shape < SPEAK_RECORDED && strcmp(name, "tongueOut") && !blinks) {
        const V3s left = speak_scanned(m, &w->lore->scan, shape), right = speak_scanned(m, &w->lore->scan, speak_twin(shape)), open = closes ? speak_scanned(m, &w->lore->scan, speak_shape("jawOpen")) : (V3s){0};
        // Lips that close are those of a jaw that is open: both are laid on together, and what the jaw did taken off.
        const float turns = closes ? SPEAK_JAW * much(w, speak_shape("jawOpen")) : jaw;
        for (size_t v = 0; v < g->at.n; v++) {
            const Lies *l = &w->lies.p[v];
            if (l->tri == UINT32_MAX || l->weld != v || l->own <= 0.f) continue;
            V3 d = went(w, l, left.p, right.p); float turn = 0.f;
            if (closes) d = add(d, went(w, l, open.p, open.p));
            if (opens || closes) { const V3 r = sub(quat_turn(turn_of(SPEAK_JAW), sub(l->q, v3(0.f, BUST_HINGE.c[1], BUST_HINGE.c[2]))), sub(l->q, v3(0.f, BUST_HINGE.c[1], BUST_HINGE.c[2]))); turn = mimic_01(dot(d, r) / mostf(dot(r, r), 1e-6f)); d = sub(d, mul(r, turn)); }
            if (w->fine && !opens) d = add(d, mul(l->n, speak_fold(shape, l->q, l->n, w->fold)));
            V3 o = mimic_none();
            if (!nothing(d)) o = add(add(mul(l->as[0], d.c[0]), mul(l->as[1], d.c[1])), mul(l->as[2], d.c[2]));
            if (turn > 0.f) o = add(o, mul(sub(swung(h, g->at.p[v], turns), g->at.p[v]), turn / (opens ? how : 1.f)));
            by.p[v] = mul(o, l->own * (closes ? 1.f : how));
        }
        soften(m, w, by);
        if (opens || closes) floor_holds(w, by, turns);
        for (size_t v = 0; v < g->at.n; v++) if (w->lies.p[v].weld != v && w->is.p[v] == IS_SKIN) by.p[v] = AT(by, w->lies.p[v].weld);
    }
    for (size_t v = 0; v < w->on.n; v++) if (w->on.p[v] != UINT32_MAX && w->is.p[v] == IS_LASH) by.p[v] = lain(w, by, v);
    // ---- lids
    for (int e = 0; e < 2; e++) {
        if (!h->eye[e].lids) continue;
        if (lid && e == side) {
            float more[ACROSS] = {0.f}, gap[ACROSS];
            const V3s was = COPY_OF(m, by);
            for (int times = 0; times < 6; times++) {
                copy(by.p, was.p, was.n * sizeof *was.p);
                lids_go(w, by, e, up, low, blinks ? 0.05f : 0.f, more, blinks, how); lids_eased(m, w, by, e); lids_clear(w, by, e);
                if (!blinks || how < 0.999f || lids_open(m, w, by, e, gap) <= 0.f) break;
                for (int i = 0; i < ACROSS; i++) { const float a = mostf(gap[i], 0.7f * mostf(gap[i ? i - 1 : 0], gap[i + 1 < ACROSS ? i + 1 : i])); if (a > 0.f) more[i] += a + 0.015f; }
            }
        } else lids_clear(w, by, e);
    }
    // ---- lips
    const V3 aside = mul(speak_aside(shape, how), h->cm);
    if (closes) {
        V3s both = {0}; SIZED(m, both, by.n);
        for (size_t v = 0; v < by.n; v++) both.p[v] = w->is.p[v] == IS_SKIN ? by.p[v] : w->open.p[v];
        lips_meet(w, both);
        lips_clear(m, w, both, SPEAK_JAW * much(w, speak_shape("jawOpen")), mimic_none());
        for (size_t v = 0; v < by.n; v++) by.p[v] = mul(sub(both.p[v], w->open.p[v]), how);
    } else lips_clear(m, w, by, jaw, aside);
    // ---- what goes with them
    for (size_t v = 0; v < h->root.n; v++) if (h->root.p[v] != UINT32_MAX && w->is.p[v] == IS_BAG) {
        const uint32_t r = h->root.p[v]; const float deep = h->deep.p[v]; V3 d = mimic_none();
        // The floor goes down with the jaw; beside the corners the walls are the cheek's.
        const float side = fabsf(mimic_01((mimic_angle(&h->mouth, g->at.p[r], NULL) - h->mouth.from) / (h->mouth.to - h->mouth.from)) * 2.f - 1.f), mid = 1.f - side * side * side;
        if (jaw != 0.f && !AT(w->lies, r).above) d = mul(lerp(AT(by, r), sub(swung(h, g->at.p[v], jaw), g->at.p[v]), mid), 1.f - 0.75f * deep * deep);
        const bool own = jaw != 0.f && v < h->jaw.n;
        if (own) d = mul(sub(swung(h, g->at.p[v], jaw), g->at.p[v]), h->jaw.p[v] * (1.f - 0.75f * deep * deep));
        { const float t = mimic_soft(deep / (own ? 0.25f : 0.75f)); by.p[v] = add(mul(AT(by, r), 1.f - t), mul(d, t)); }
        // Close behind the cheek it goes with that, or it comes out of it.
        if (!own && w->on.p[v] != UINT32_MAX) by.p[v] = lerp(by.p[v], lain(w, by, v), w->cling.p[v]);
    }
    inside_goes(w, by, shape, jaw, how);
    for (size_t v = 0; v < w->on.n; v++) if (w->on.p[v] != UINT32_MAX && w->is.p[v] == IS_ON) by.p[v] = lain(w, by, v);
}
typedef struct { const Work *w; Mem *own; MoveList *out; } Job_;
static void some(void *of, size_t from, size_t to) {
    const Job_ *j = of; const float least_ = 1.5e-4f * j->w->h->mouth.wide;
    for (size_t s = from; s < to; s++) {
        Mem *m = &j->own[s]; V3s by = {0}; MoveList l = {0};
        SIZED(m, by, j->w->h->f->mesh.at.n);
        one(m, j->w, (int)s, by);
        for (size_t v = 0; v < by.n; v++) if (len(by.p[v]) > least_) PUSH(m, l, ((Move){(uint32_t)v, by.p[v]}));
        j->out[s] = l;
    }
}
void mimic_shapes(Mem *to, MimicHead *h, const HeadLore *lore, const MimicFit *fit) {
    Mem own, *m = &own, each[SPEAK_SHAPES]; const Mesh *g = &h->f->mesh; Work w = {.h = h, .lore = lore, .fit = fit, .fold = 0.6f}; MoveList out[SPEAK_SHAPES] = {{0}};
    mem_open(m);
    w.is = mimic_is(h);
    lies_on(m, &w); lids_on(m, &w); lips_on(m, &w);
    // ---- what lies on the skin
    SIZED(m, w.on, g->at.n); SIZED(m, w.on_by, g->at.n); SIZED(m, w.cling, g->at.n); FILL(w.on, UINT32_MAX); FILL(w.cling, 0.f);
    { Tri3s t[3] = {{0}}; Ids of[3] = {{0}}; Bvh tree[3]; bool any = false;
      for (size_t v = 0; v < g->at.n; v++) { any |= w.is.p[v] == IS_ON || w.is.p[v] == IS_LASH || w.is.p[v] == IS_BAG; w.tongue |= w.is.p[v] == IS_TONGUE; }
      for (size_t f = 0; any && f < faces_of(g); f++) if (w.is.p[AT(g->corners, f * 3)] == IS_SKIN) for (int k = w.lies.p[AT(g->corners, f * 3)].above;; k = 2) { PUSH(m, t[k], open_tri(g, f)); PUSH(m, of[k], (uint32_t)f); if (k == 2) break; }
      for (int k = 0; k < 3; k++) tree[k] = bvh_new(m, t[k], h->threads);
      for (size_t v = 0; any && v < g->at.n; v++) if (w.is.p[v] == IS_ON || w.is.p[v] == IS_LASH || (w.is.p[v] == IS_BAG && h->deep.p[v] > 0.1f)) { Near n; const int k = w.is.p[v] != IS_BAG ? 2 : w.lies.p[h->root.p[v]].above; if (bvh_nearest(&tree[k], g->at.p[v], w.is.p[v] != IS_BAG ? FAR_OFF : 0.6f * h->mouth.wide, &n)) { w.cling.p[v] = 1.f - mimic_soft((n.d / h->mouth.wide - 0.2f) / 0.4f); w.on.p[v] = AT(of[k], n.tri); w.on_by.p[v] = skull_shares(n.at, (Tri){{AT(g->corners, (size_t)w.on.p[v] * 3), AT(g->corners, (size_t)w.on.p[v] * 3 + 1), AT(g->corners, (size_t)w.on.p[v] * 3 + 2)}}, g->at).by; } } }
    // What closes a mouth asks how far it was open.
    SIZED(m, w.open, g->at.n);
    { Mem a; mem_open(&a); one(&a, &w, speak_shape("jawOpen"), w.open); mem_close(&a); }
    for (size_t i = 0; i < SPEAK_SHAPES; i++) mem_open(&each[i]);
    Job_ job = {&w, each, out};
    share(SPEAK_SHAPES, 1, h->threads, some, &job);
    h->f->morphs = COPY_OF(to, h->f->morphs);
    for (size_t i = 0; i < SPEAK_SHAPES; i++) {
        if (out[i].n) { const MoveList l = COPY_OF(to, out[i]); PUSH(to, h->f->morphs, ((Morph){speak_NAMES[i], l})); }
        mem_close(&each[i]);
    }
    if (!w.tongue) mimic_note(to, h, h->tongued ? "its tongue is of one piece with its gums and cannot come out: tongueOut is left out" : "it has no tongue: tongueOut moves nothing and is left out");
    mem_close(m);
}
