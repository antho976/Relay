// What is behind the lips: walls, and teeth where the head has none.
#include "mimic/in.h"
#include "solid/solid.h"

/// Faces put to the mesh as it is, its points after those there are.
void mimic_added(Mem *m, MimicHead *h, V3s at, Tris tris, Ids is, Ids like, uint32_t face, const char *mat, V3 color) {
    Figure *f = h->f; Mesh *g = &f->mesh; const uint32_t first = (uint32_t)g->at.n; Mesh o = mesh_of_tris(m, at, tris); V3s up = {0}; Words mats = COPY_OF(m, f->mats); uint32_t slot = 0; Ids faces = {0}, corners = {0};
    if (!tris.n) return;
    if (mat) {
        while (slot < mats.n && strcmp(mats.p[slot], mat)) slot++;
        if (slot == mats.n) {
            const bool looks = f->look.materials.n == mats.n; Json j; JsonWrong w;
            PUSH(m, mats, mat);
            if (looks) {
                const char *text = rig_words(m, "{\"name\":\"%s\",\"doubleSided\":true,\"pbrMetallicRoughness\":{\"baseColorFactor\":[%.3f,%.3f,%.3f,1],\"metallicFactor\":0,\"roughnessFactor\":0.35}}", mat, (double)color.c[0], (double)color.c[1], (double)color.c[2]);
                if (!json_read(m, text, strlen(text), &j, &w)) give_up("a material that was not written");
                Jsons all = COPY_OF(m, f->look.materials); PUSH(m, all, j); f->look.materials = all;
            }
            f->mats = mats;
        }
    }
    // How it looks round, by itself.
    SIZED(m, up, at.n); FILL(up, mimic_none());
    for (size_t t = 0; t < tris.n; t++) { const V3 n = open_face(&o, t); for (int k = 0; k < 3; k++) AT(up, tris.p[t].v[k]) = add(up.p[tris.p[t].v[k]], n); PUSH(m, faces, face); for (uint32_t k = 0; k < 3; k++) PUSH(m, corners, face * 3 + k); }
    for (size_t i = 0; i < g->layers.n; i++) {
        const Layer *l = &g->layers.p[i]; Data d = data_pick(m, &l->data, l->by == BY_POINT ? like : l->by == BY_FACE ? faces : corners);
        if (!strcmp(l->name, "normal") && l->by == BY_CORNER && d.kind == OF_V3) for (size_t c = 0; c < corners.n; c++) d.v3.p[c] = unit(AT(up, AT(o.corners, c)));
        else if (!strcmp(l->name, "color") && mat && d.kind == OF_RGBA8) FILL(d.rgba, ((Rgba){{255, 255, 255, 255}}));
        else if (!strcmp(l->name, "mat") && mat && d.kind == OF_U32) FILL(d.u32, slot);
        else if (!strcmp(l->name, "uv") && mat && l->by == BY_CORNER && d.kind == OF_V2) for (size_t c = 0; c < corners.n; c++) { const V3 p = sub(AT(o.at, AT(o.corners, c)), at.p[0]); d.v2.p[c] = (V2){{p.c[0], p.c[1] + p.c[2]}}; }
        else if (!strcmp(l->name, LAYER)) d.u32 = is;
        PUSH(m, o.layers, ((Layer){l->name, l->by, d}));
    }
    f->skin = COPY_OF(m, f->skin);
    for (size_t v = 0; v < at.n; v++) PUSH(m, f->skin, AT(f->skin, AT(like, v)));
    *g = mesh_copy(m, g);
    mesh_add(m, g, &o);
    if (h->cut.n) for (size_t v = 0; v < at.n; v++) PUSH(m, h->cut, AT(h->cut, AT(like, v)));
    while (h->deep.n < first) { PUSH(m, h->deep, 0.f); PUSH(m, h->root, UINT32_MAX); }
}

// ---- walls
/// Which stretch of the edge is the upper lip's: `turned`, the ring from its right corner to its left goes over it.
typedef struct { size_t right, left; bool over; } Lips;
static bool lips_of(const MimicHead *h, const Ids *r, Lips *out) {
    const MimicMouth *k = &h->mouth; const Mesh *g = &h->f->mesh; float lo = FAR_OFF, hi = -FAR_OFF, mean[2] = {0.f}; size_t many[2] = {0};
    for (size_t i = 0; i < r->n; i++) { const float a = mimic_angle(k, AT(g->at, r->p[i]), NULL); if (a < lo) { lo = a; out->right = i; } if (a > hi) { hi = a; out->left = i; } }
    // By the skin beside each: of the upper lip it lies above the edge.
    for (size_t t = 0; t < faces_of(g); t++) for (int c = 0; c < 3; c++) {
        const uint32_t a = AT(g->corners, t * 3 + (size_t)c), b = AT(g->corners, t * 3 + (size_t)(c + 1) % 3), x = AT(g->corners, t * 3 + (size_t)(c + 2) % 3);
        for (size_t i = 0; i < r->n; i++) if (r->p[i] == a && r->p[(i + 1) % r->n] == b) { const size_t on = (i + r->n - out->right) % r->n < (out->left + r->n - out->right) % r->n; mean[on] += AT(g->at, x).c[2] - 0.5f * (AT(g->at, a).c[2] + AT(g->at, b).c[2]); many[on]++; }
    }
    if (!many[0] || !many[1] || out->right == out->left) return false;
    out->over = mean[1] / (float)many[1] > mean[0] / (float)many[0];
    return true;
}
static void walls(Mem *m, MimicHead *h, const Ids *r, const Lips *l, float arch) {
    enum { WALL = 7 }; static const float BACK[WALL] = {0.f, 0.055f, 0.075f, 0.34f, 0.70f, 0.90f, 1.f}, UP[WALL] = {0.f, 0.06f, 0.95f, 1.15f, 0.95f, 0.45f, 0.f}, IN[WALL] = {1.f, 1.03f, 1.12f, 1.28f, 1.12f, 0.6f, 0.04f};
    const MimicMouth *k = &h->mouth; const Mesh *g = &h->f->mesh; const float w = k->wide; const uint32_t n = (uint32_t)r->n; V3s at = {0}; Tris tris = {0}; Ids is = {0}, like = {0}; Floats deep = {0}; float reach, front = 0.f;
    const float z = mimic_line(k, 0.f, &reach); front = k->axis.c[1] - reach;
    // As deep as the head has room for behind it.
    float far = 2.1f * w; { Hit t; if (bvh_ray(&h->skin, v3(h->mid, front + 0.5f * w, z), v3(0.f, 1.f, 0.f), 6.f * w, &t)) far = leastf(far, 0.72f * (t.t + 0.5f * w)); }
    const V3 pole = v3(k->axis.c[0], front + far, z - 0.12f * w), heart = v3(k->axis.c[0], front + 0.5f * far, z);
    for (int row = 0; row < WALL; row++) for (uint32_t i = 0; i < n; i++) {
        const V3 p = AT(g->at, r->p[i]); const float a = mimic_angle(k, p, NULL), side = mimic_01((a - k->from) / (k->to - k->from)) * 2.f - 1.f, round = sqrtf(mostf(1.f - side * side * side * side, 0.f));
        const bool over = ((i + n - (uint32_t)l->right) % n <= (l->left + n - l->right) % n) == l->over; const float tall = (over ? 0.72f : -0.66f) * w * round;
        V3 q = v3(pole.c[0] + (p.c[0] - pole.c[0]) * leastf(IN[row], mostf(arch + 0.12f, 1.f)), p.c[1] + (pole.c[1] - p.c[1]) * BACK[row], p.c[2] + (pole.c[2] - p.c[2]) * BACK[row] * BACK[row] + tall * UP[row]);
        // Behind the skin, whichever way the lips fall back over it.
        if (row) { float out; const float b = mimic_angle(k, q, &out), skin = mimic_outer(h, k, b, q.c[2]) - 0.13f * w; if (fabsf(b) < 1.5f && skin > 0.f && out > skin) { q.c[0] = k->axis.c[0] + skin * sinf(b); q.c[1] = k->axis.c[1] - skin * cosf(b); } }
        if (row) { const V3 d = sub(q, heart); const float l_ = len(d); Hit t; if (l_ > 1e-9f && row > 1 && bvh_ray(&h->skin, heart, mul(d, 1.f / l_), 1.12f * l_, &t)) q = add(heart, mul(d, 0.86f * t.t / l_)); }
        PUSH(m, at, q); PUSH(m, is, IS_BAG); PUSH(m, like, r->p[i]); PUSH(m, deep, (float)row / (float)(WALL - 1));
    }
    for (uint32_t row = 0; row + 1 < WALL; row++) for (uint32_t i = 0; i < n; i++) { const uint32_t a = row * n + i, b = row * n + (i + 1) % n; PUSH(m, tris, ((Tri){{b, a, a + n}})); PUSH(m, tris, ((Tri){{b, a + n, b + n}})); }
    for (uint32_t i = 1; i + 1 < n; i++) PUSH(m, tris, ((Tri){{(WALL - 1) * n, (WALL - 1) * n + i + 1, (WALL - 1) * n + i}}));
    const Ids roots = COPY_OF(m, like);
    mimic_added(m, h, at, tris, is, like, 0, "Mouth", v3(0.30f, 0.07f, 0.07f));
    for (size_t i = 0; i < roots.n; i++) { PUSH(m, h->root, roots.p[i]); PUSH(m, h->deep, deep.p[i]); }
}

// ---- teeth: those of the usual head, as wide as this mouth is
static void one(Mem *m, MimicHead *h, V3s at, Tris tris, MimicIs what, const char *mat, V3 color) {
    V3s here = {0}; Ids is = {0}, like = {0};
    if (!tris.n) return;
    for (size_t i = 0; i < at.n; i++) { const V3 q = sub(at.p[i], h->at_usual); PUSH(m, here, add(h->at_here, mul(v3(q.c[0], q.c[1] * h->squeeze, q.c[2]), h->cm))); PUSH(m, is, what); PUSH(m, like, 0); }
    // They hang on the head whole.
    const size_t first = h->f->mesh.at.n;
    mimic_added(m, h, here, tris, is, like, 0, mat, color);
    for (size_t v = first; v < h->f->skin.n; v++) h->f->skin.p[v] = rig_whole(h->head);
    if (!h->usual.n) h->first = first;
    while (h->first + h->usual.n < first) PUSH(m, h->usual, mimic_none());
    for (size_t i = 0; i < at.n; i++) PUSH(m, h->usual, at.p[i]);
    while (h->root.n < h->f->mesh.at.n) { PUSH(m, h->root, UINT32_MAX); PUSH(m, h->deep, 0.f); }
}
static void mirrored(Mem *m, V3s *at, Tris *t) {
    const size_t n = at->n, k = t->n; Ids to = {0};
    for (size_t i = 0; i < n; i++) { const V3 p = at->p[i]; if (p.c[0] <= 1e-4f) { at->p[i].c[0] = 0.f; PUSH(m, to, (uint32_t)i); } else { PUSH(m, to, (uint32_t)at->n); PUSH(m, *at, v3(-p.c[0], p.c[1], p.c[2])); } }
    for (size_t i = 0; i < k; i++) { const Tri x = t->p[i]; PUSH(m, *t, ((Tri){{to.p[x.v[0]], to.p[x.v[2]], to.p[x.v[1]]}})); }
}
/// Whether a place is in the head, and not nearer than that to where one comes out of it.
static bool within_skin(const MimicHead *h, V3 p, V3 way, float least_) {
    Hit t; float past = 0.f; int out = 0; bool near = false;
    for (int i = 0; i < 40 && bvh_next(&h->skin, p, way, past, 100.f * h->mouth.wide, &t); i++) {
        const Tri3 x = AT(h->skin.tris, t.tri); const bool leaves = dot(cross(sub(x.p[1], x.p[0]), sub(x.p[2], x.p[0])), way) > 0.f;
        if (!i) near = leaves && t.t < least_;
        out += leaves ? 1 : -1; past = t.t + 1e-5f * h->mouth.wide;
    }
    return out > 0 && !near;
}
static void teeth(Mem *m, MimicHead *h, const HeadLore *lore, bool has, bool tongue) {
    static const struct { const char *name; float back; MimicIs is; const char *mat; } ALL[4] = {{"upper", 0.08f, IS_UPPER, "Teeth"}, {"lower", 0.08f, IS_LOWER, "Teeth"}, {"gum", 0.30f, IS_UPPER, "Mouth"}, {"tongue", 0.30f, IS_LOWER, "Mouth"}};
    const Scan *s = &lore->scan; const MimicMouth *k = &h->mouth; LIST(V3s, Each); LIST(Tris, EachTris); Each at = {0}; EachTris tris = {0};
    for (int i = 0; i < 4; i++) for (size_t e = 0; e < s->extra.n; e++) {
        const ScanExtra *x = &s->extra.p[e]; V3s p = {0}; Tris t = {0};
        if (strcmp(x->name, ALL[i].name)) continue;
        for (size_t v = 0; v < x->at.n; v++) {
            V3 q = x->at.p[v];
            // The tongue of a scan is grown to its gum: it is the floor under one that comes out.
            if (i == 3) { const float on = speak_tongue(q); q.c[1] += 0.5f * on; q.c[2] += on * leastf(-8.35f - q.c[2], 0.f); }
            PUSH(m, p, v3(mostf(q.c[0], 0.f), q.c[1] + ALL[i].back, q.c[2]));
        }
        // Of the palate what is seen: its pillars hang behind the walls here.
        for (size_t f = 0; f + 1 < x->from.n; f++) { bool back = false; for (uint32_t a = x->from.p[f]; i >= 2 && a < x->from.p[f + 1]; a++) back |= AT(p, AT(x->v, a)).c[1] > (i == 2 ? -6.4f : -5.f); if (!back) for (uint32_t a = x->from.p[f], j = a + 2; j < x->from.p[f + 1]; j++) PUSH(m, t, ((Tri){{AT(x->v, a), AT(x->v, j - 1), AT(x->v, j)}})); }
        mirrored(m, &p, &t);
        PUSH(m, at, p); PUSH(m, tris, t);
        break;
    }
    if (at.n != 4) return;
    // A head of few faces gets teeth of few: thinned to a budget later, the face would go for them. Gums stay: a coarse one comes through a lip.
    { size_t skin = 0, all = 0; const Mesh *g = &h->f->mesh; const Ids is = mimic_is(h);
      for (size_t t = 0; t < faces_of(g); t++) skin += AT(is, AT(g->corners, t * 3)) == IS_SKIN;
      for (size_t i = 0; i < 2; i++) all += tris.p[i].n;
      const double by = within(0.4 * (double)skin, 1600., (double)all) / mostf((float)all, 1.f);
      for (size_t i = 0; i < 2 && by < 0.9; i++) {
          const Mesh whole = mesh_of_tris(m, at.p[i], tris.p[i]); Mesh low = {0};
          if (solid_fewer(m, &whole, (size_t)(by * (double)tris.p[i].n), 0.f, &low)) continue;
          V3s p = COPY_OF(m, low.at); Tris t = {0};
          for (size_t f = 0; f < faces_of(&low); f++) PUSH(m, t, ((Tri){{low.corners.p[f * 3], low.corners.p[f * 3 + 1], low.corners.p[f * 3 + 2]}}));
          at.p[i] = p; tris.p[i] = t;
      } }
    // Behind the lips by a lip's thickness, wherever they are.
    float shift = 0.f;
    for (int round = 0; round < 24; round++) {
        bool through = false;
        for (int i = 0; i < 2 && !through; i++) for (size_t v = 0; v < at.p[i].n && !through; v += 3) {
            const V3 q = sub(at.p[i].p[v], h->at_usual), p = add(h->at_here, mul(v3(q.c[0], q.c[1] * h->squeeze, q.c[2]), h->cm)); float far; const float a = mimic_angle(k, p, &far), out = mimic_outer(h, k, a, p.c[2]);
            through = p.c[1] < k->axis.c[1] && out > 0.f && far > out - 0.20f * k->wide;
        }
        if (!through) break;
        shift += 0.05f * k->wide; h->at_here.c[1] += 0.05f * k->wide;
    }
    // Not through the chin, up the nose or out of a cheek: smaller, and of so flat a mouth as low as it has room for.
    float tall[2] = {0.f, 0.f}, small = 1.f; const float cm = h->cm;
    for (int time = 0; time < 6 && !has && !(tall[0] > 0.f && tall[1] > 0.f); time++) {
        small = 1.f - 0.12f * (float)time; h->cm = cm * small;
        for (int row = 0; row < 2; row++) {
            tall[row] = 0.f;
            for (float x = 1.f; x > 0.4f && tall[row] == 0.f; x *= 0.85f) {
                bool in = true;
                for (int i = row; i < 4; i += 2) for (size_t v = 0; v < at.p[i].n && in; v += 2) { const V3 q = sub(at.p[i].p[v], h->at_usual), p = add(h->at_here, mul(v3(q.c[0], q.c[1] * h->squeeze, q.c[2] * x), h->cm)); in = (i >= 2 && at.p[i].p[v].c[1] > (i == 2 ? -6.4f : -5.f)) || (within_skin(h, p, v3(0.f, 0.f, row ? -1.f : 1.f), 0.06f * k->wide) && within_skin(h, p, v3(q.c[0] < 0.f ? -1.f : 1.f, 0.f, 0.f), 0.06f * k->wide)); }
                if (in) tall[row] = x;
            }
        }
    }
    for (int row = 0; row < 2 && !has; row++) {
        for (int i = row; i < 4; i += 2) { if (tall[row] > 0.f) for (size_t v = 0; v < at.p[i].n; v++) at.p[i].p[v].c[2] = h->at_usual.c[2] + (at.p[i].p[v].c[2] - h->at_usual.c[2]) * tall[row]; else tris.p[i].n = 0; }
        if (tall[row] == 0.f) mimic_note(m, h, "there is no room for %s teeth in it: they are left out", row ? "lower" : "upper");
    }
    if (shift > 1.1f * k->wide) mimic_note(m, h, "the teeth lie %.3g m behind its lips: there is no room for them before that", (double)shift);
    for (size_t i = 0; i < 4 && !has; i++) one(m, h, at.p[i], tris.p[i], ALL[i].is, ALL[i].mat, ALL[i].mat[0] == 'T' ? v3(0.83f, 0.79f, 0.69f) : v3(0.52f, 0.20f, 0.19f));
    if (tongue) return;
    const Rind t = speak_own_tongue(m, 18, 12); V3s p = {0}; Tris f = {0};
    for (size_t i = 0; i < t.at.n; i++) PUSH(m, p, v3(t.at.p[i].c[0], t.at.p[i].c[1], t.at.p[i].c[2]));
    for (size_t i = 0; i < t.tris.n; i++) PUSH(m, f, t.tris.p[i]);
    mirrored(m, &p, &f);
    one(m, h, p, f, IS_TONGUE, "Mouth", v3(0.52f, 0.20f, 0.19f));
}
/// A point of an edge that the cut made, of a small ring or of the mouth's own.
typedef struct { V3 at; bool small; uint32_t v; } Stuck;
LIST(Stuck, Stucks);
static int by_stuck(const void *p, const void *q) {
    const Stuck *a = p, *b = q; const int o = memcmp(a->at.c, b->at.c, sizeof a->at.c);
    return o ? o : a->small != b->small ? a->small - b->small : (a->v > b->v) - (a->v < b->v);
}
void mimic_inside(Mem *m, MimicHead *h, const HeadLore *lore) {
    const Mesh *g = &h->f->mesh; const MimicMouth *k = &h->mouth; const Ids is = mimic_is(h), same = mimic_weld(m, h, NULL); const Scan *s = &lore->scan; bool has = false, tongue = false; float reach;
    const OpenRings rings = open_borders(m, g, same);
    for (size_t v = 0; v < is.n; v++) { has |= is.p[v] == IS_UPPER || is.p[v] == IS_LOWER; tongue |= is.p[v] == IS_TONGUE; }
    tongue |= h->tongued;
    const float z = mimic_line(k, 0.f, &reach); const Ids up = s->base.line[0], low = s->base.line[1]; const V3 a = AT(s->base.on, AT(up, 0)), b = AT(s->base.on, AT(low, 0)), c = AT(s->base.on, AT(up, up.n - 1));
    h->at_usual = mul(add(a, b), 0.5f); h->at_here = v3(k->axis.c[0], k->axis.c[1] - reach, z); h->cm = k->wide / c.c[0];
    float corner; (void)mimic_line(k, k->to, &corner);
    h->squeeze = withinf((k->axis.c[1] - corner * cosf(k->to) - h->at_here.c[1]) / (h->cm * (c.c[1] - h->at_usual.c[1])), 0.5f, 1.15f);
    // And its last tooth no nearer to where the jaw turns.
    h->squeeze = leastf(h->squeeze, mostf((h->hinge.c[1] - h->at_here.c[1]) / (h->cm * (BUST_HINGE.c[1] - h->at_usual.c[1])), 0.4f));
    if (h->ask->teeth && !(has && tongue)) teeth(m, h, lore, has, tongue);
    // How wide the teeth are: walls go round them, and no farther out than they have to.
    const Ids what = mimic_is(h); float arch = 0.f;
    for (size_t v = 0; v < what.n; v++) if (what.p[v] == IS_UPPER || what.p[v] == IS_LOWER) arch = mostf(arch, fabsf(h->f->mesh.at.p[v].c[0] - k->axis.c[0]));
    size_t mouth = SIZE_MAX; Lips lips = {0}; Ids by = {0};
    for (size_t i = 0; i < rings.n; i++) {
        const Ids *r = &rings.p[i]; size_t near = 0; Lips l = {0};
        for (size_t j = 0; j < r->n; j++) { float far, out; const V3 p = AT(h->f->mesh.at, r->p[j]); const float a = mimic_angle(k, p, &far), z = mimic_line(k, a, &out); near += is.p[r->p[j]] == IS_SKIN && fabsf(p.c[2] - z) < 0.5f * k->wide && fabsf(far - out) < 0.6f * k->wide && a > k->from - 0.5f && a < k->to + 0.5f; }
        PUSH(m, by, near * 10 >= r->n * 9);
        if (by.p[i] && mouth == SIZE_MAX && lips_of(h, r, &l)) { mouth = i; lips = l; }
    }
    if (mouth == SIZE_MAX) goto end;
    // Lips that hung together by a stalk before their corner have each a stump of it: that is closed. What else is open there of both lips stays shut.
    for (size_t i = 0; i < rings.n; i++) {
        const Ids *r = &rings.p[i]; bool side[3] = {false, false, false}; V3s at = {0}; Tris tris = {0}; Ids what = {0}, like = {0}; uint32_t face = 0;
        if (i == mouth || !by.p[i] || r->n > 60) continue;
        for (size_t j = 0; j < r->n; j++) side[r->p[j] < h->cut.n ? AT(h->cut, r->p[j]) : 0] = true;
        if (side[0] || side[1] == side[2]) continue;
        for (size_t j = 0; j < r->n; j++) { PUSH(m, at, AT(h->f->mesh.at, r->p[j])); PUSH(m, what, IS_SKIN); PUSH(m, like, r->p[j]); if (j > 1) PUSH(m, tris, ((Tri){{0, (uint32_t)j, (uint32_t)j - 1}})); }
        while (face + 1 < faces_of(&h->f->mesh) && AT(h->f->mesh.corners, face * 3) != r->p[0] && AT(h->f->mesh.corners, face * 3 + 1) != r->p[0] && AT(h->f->mesh.corners, face * 3 + 2) != r->p[0]) face++;
        mimic_added(m, h, at, tris, what, like, face, NULL, mimic_none());
        by.p[i] = 0;
    }
    { Mesh *g_ = &h->f->mesh; Stucks all = {0}; Ids to = {0};
      for (size_t i = 0; i < rings.n; i++) for (size_t j = 0; by.p[i] && j < rings.p[i].n; j++) { const uint32_t v = rings.p[i].p[j]; PUSH(m, all, ((Stuck){AT(g_->at, v), i != mouth, v})); }
      if (all.n) qsort(all.p, all.n, sizeof *all.p, by_stuck);
      for (uint32_t v = 0; v < g_->at.n; v++) PUSH(m, to, v);
      for (size_t i = 0, k_; i < all.n; i = k_) for (k_ = i + 1; k_ < all.n && !memcmp(all.p[k_].at.c, all.p[i].at.c, sizeof all.p[i].at.c); k_++) if (all.p[k_].small && to.p[all.p[k_].v] == all.p[k_].v) { bool own = false; for (size_t q = i; q < k_ && !all.p[q].small; q++) own |= all.p[q].v == all.p[k_].v; if (!own) to.p[all.p[k_].v] = all.p[i].v; }
      for (size_t c = 0; c < g_->corners.n; c++) g_->corners.p[c] = AT(to, g_->corners.p[c]); }
    walls(m, h, &rings.p[mouth], &lips, arch / k->wide);
end:
    while (h->root.n < h->f->mesh.at.n) { PUSH(m, h->root, UINT32_MAX); PUSH(m, h->deep, 0.f); }
}
