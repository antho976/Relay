// A face from the first look at the mesh to its shapes.
#include "mimic/in.h"
#include "bones/in.h"
#include <ctype.h>
#include <stdarg.h>
#undef NOWHERE

const char *const mimic_POINTS[3] = {"mouth", "chin", "hinge"};
void mimic_note(Mem *m, MimicHead *h, const char *how, ...) {
    va_list a, b; size_t cap = 0;
    va_start(a, how); va_copy(b, a);
    const int n = vsnprintf(NULL, 0, how, a);
    char *p = mem_grow(m, NULL, &cap, (size_t)(n > 0 ? n : 0) + 1, 1);
    vsnprintf(p, (size_t)(n > 0 ? n : 0) + 1, how, b);
    va_end(a); va_end(b);
    PUSH(m, h->notes, p);
}
static bool holds(const char *name, const char *word) {
    const size_t n = strlen(word);
    for (; *name; name++) { size_t i = 0; while (i < n && name[i] && tolower((unsigned char)name[i]) == word[i]) i++; if (i == n) return true; }
    return false;
}
/// By face, the number of its material.
static Ids mats_of(Mem *m, const Mesh *g) { const Ids *l = open_ids(g, "mat", BY_FACE); Ids o = {0}; if (l) return *l; SIZED(m, o, faces_of(g)); FILL(o, 0); return o; }

/// What each shell is: the two balls, teeth, the skin of the face, and what lies on it.
static bool sorted(Mem *m, MimicHead *h, const char **why) {
    const Mesh *g = &h->f->mesh; size_t many; const Ids shell = bones_shells(m, g, &many), mats = mats_of(m, g); const Words names = h->f->mats; Ids mat = {0}; Flags ball = {0}; bool named = false;
    LIST(V3s, Shells); Shells at = {0}; Floats size = {0}; V3s mid = {0};
    SIZED(m, mat, many); FILL(mat, UINT32_MAX);
    for (size_t i = 0; i < many; i++) { PUSH(m, at, (V3s){0}); PUSH(m, size, 0.f); PUSH(m, mid, mimic_none()); PUSH(m, ball, 0); }
    for (size_t v = 0; v < g->at.n; v++) PUSH(m, at.p[AT(shell, v)], g->at.p[v]);
    for (size_t t = 0; t < faces_of(g); t++) { const uint32_t s = AT(shell, AT(g->corners, t * 3)); if (mat.p[s] == UINT32_MAX) mat.p[s] = AT(mats, t); size.p[s] += len(open_face(g, t)); }
    #define NAME(s) (mat.p[s] < names.n ? names.p[mat.p[s]] : "")
    // ---- eyes: of that material; where there is none, what is round and there twice
    for (size_t s = 0; s < many; s++) named |= !strcmp(NAME(s), h->ask->ball);
    if (!named) for (size_t s = 0; s < many && !named; s++) named = holds(NAME(s), "eye") && !holds(NAME(s), "brow") && !holds(NAME(s), "lash") && !holds(NAME(s), "lid");
    const bool own = named && ({ bool is = false; for (size_t s = 0; s < many; s++) is |= !strcmp(NAME(s), h->ask->ball); is; });
    for (size_t s = 0; s < many; s++) {
        V3 c; float r, off = 0.f;
        if (!at.p[s].n) continue;
        for (size_t i = 0; i < at.p[s].n; i++) mid.p[s] = add(mid.p[s], mul(at.p[s].p[i], 1.f / (float)at.p[s].n));
        if (own) { ball.p[s] = !strcmp(NAME(s), h->ask->ball); continue; }
        if (named) { ball.p[s] = holds(NAME(s), "eye") && !holds(NAME(s), "brow") && !holds(NAME(s), "lash") && !holds(NAME(s), "lid"); continue; }
        if (at.p[s].n < 20 || !mimic_ball(at.p[s], &c, &r)) continue;
        for (size_t i = 0; i < at.p[s].n; i++) off = mostf(off, fabsf(len(sub(at.p[s].p[i], c)) - r));
        ball.p[s] = off < 0.12f * r;
    }
    if (!named) for (size_t s = 0; s < many; s++) if (ball.p[s]) {
        // Its like on the other side: as large, as high.
        bool twin = false; V3 c, d; float r, q;
        if (!mimic_ball(at.p[s], &c, &r)) continue;
        for (size_t o = 0; o < many && !twin; o++) twin = o != s && ball.p[o] && mimic_ball(at.p[o], &d, &q) && fabsf(q - r) < 0.1f * r && fabsf(d.c[2] - c.c[2]) < 0.5f * r && fabsf(d.c[1] - c.c[1]) < 0.5f * r && fabsf(d.c[0] - c.c[0]) > 1.5f * r;
        if (!twin) ball.p[s] = 2;
    }
    float lo = FAR_OFF, hi = -FAR_OFF;
    for (size_t s = 0; s < many; s++) if (ball.p[s] == 1) { lo = leastf(lo, mid.p[s].c[0]); hi = mostf(hi, mid.p[s].c[0]); }
    if (!(hi > lo)) {
        const char *all = ""; for (size_t i = 0; i < names.n && i < 20; i++) all = rig_words(m, "%s%s%s", all, i ? ", " : "", names.p[i]);
        *why = rig_words(m, "mimic() looks for two eyeballs, each a round piece of its own, of a material %s (mat= says another): there %s. It is of %s", h->ask->ball, lo > hi ? "is none" : "is one alone", all);
        return false;
    }
    h->mid = 0.5f * (lo + hi);
    for (int e = 0; e < 2; e++) {
        V3s p = {0}; Tri3s t = {0}; MimicEye *x = &h->eye[e];
        for (size_t s = 0; s < many; s++) if (ball.p[s] == 1 && (mid.p[s].c[0] > h->mid) == !e) for (size_t i = 0; i < at.p[s].n; i++) PUSH(m, p, at.p[s].p[i]);
        for (size_t f = 0; f < faces_of(g); f++) { const uint32_t s = shell.p[AT(g->corners, f * 3)]; if (ball.p[s] == 1 && (mid.p[s].c[0] > h->mid) == !e) PUSH(m, t, open_tri(g, f)); }
        if (!mimic_ball(p, &x->mid, &x->r)) { *why = rig_words(m, "its %s eye is no ball: no lid can slide over it", e ? "right" : "left"); return false; }
        float off = 0.f; for (size_t i = 0; i < p.n; i++) off += fabsf(len(sub(p.p[i], x->mid)) - x->r) / (float)p.n;
        if (off > 0.2f * x->r) { *why = rig_words(m, "its %s eye is no ball: its points lie %.0f %% of its size off one, on the middle; no lid can slide over it", e ? "right" : "left", (double)(100.f * off / x->r)); return false; }
        x->is = true; x->across = v3(e ? -1.f : 1.f, 0.f, 0.f); x->ball = bvh_new(m, t, h->threads);
    }
    h->mid = 0.5f * (h->eye[0].mid.c[0] + h->eye[1].mid.c[0]); h->middle = mul(add(h->eye[0].mid, h->eye[1].mid), 0.5f);
    const float apart = len(sub(h->eye[0].mid, h->eye[1].mid));
    if (!(h->eye[0].mid.c[0] - h->eye[1].mid.c[0] > 0.7f * apart)) { *why = "its eyes do not lie beside each other across x: it is to look to -Y (base(turn=))"; return false; }
    // ---- the skin of the face: the largest shell round the eyes that is neither ball nor tooth
    size_t skin = SIZE_MAX; float best = 0.f;
    for (size_t s = 0; s < many; s++) {
        if (ball.p[s] == 1) continue;
        float near = 0.f; const V3s *p = &at.p[s];
        for (size_t i = 0; i < p->n; i++) near += len(sub(p->p[i], h->middle)) < 3.f * apart ? 1.f : 0.f;
        near = p->n ? size.p[s] * near / (float)p->n : 0.f;
        if (near > best) { best = near; skin = s; }
    }
    if (skin == SIZE_MAX) { *why = "there is no skin round its eyes"; return false; }
    Data d = {.kind = OF_U32}; d.u32 = (Ids){0};
    Tri3s over = {0};
    for (size_t t = 0; t < faces_of(g); t++) if (shell.p[AT(g->corners, t * 3)] == skin) PUSH(m, over, open_tri(g, t));
    const Bvh tree = bvh_new(m, over, h->threads); Ids what = {0};
    for (size_t s = 0; s < many; s++) {
        const char *n = NAME(s); MimicIs is = IS_STILL;
        if (ball.p[s] == 1) is = IS_BALL;
        else if (s == skin) is = IS_SKIN;
        else if (holds(n, "tongue")) is = IS_TONGUE;
        else if (holds(n, "teeth") || holds(n, "tooth") || holds(n, "gum") || holds(n, "fang") || holds(n, "tusk")) is = IS_UPPER;      // which jaw's: told when the mouth is known
        else {
            // A brow, a beard: all of it close to the skin.
            const V3s *p = &at.p[s]; size_t near = 0, tried = 0; Near q;
            for (size_t i = 0; i < p->n; i += p->n / 64 + 1) { tried++; near += bvh_nearest(&tree, p->p[i], 0.12f * apart, &q); }
            if (tried && near == tried) is = IS_ON;
        }
        PUSH(m, what, is);
    }
    for (size_t v = 0; v < g->at.n; v++) PUSH(m, d.u32, what.p[shell.p[v]]);
    h->f->mesh.layers = COPY_OF(m, g->layers);
    open_layer(m, &h->f->mesh, LAYER, BY_POINT, d);
    return true;
}
/// Teeth of its own by where they stand; and of a mouth that has walls already which points those are.
static void inner(Mem *m, MimicHead *h) {
    const Mesh *g = &h->f->mesh; const Ids is = mimic_is(h); const MimicMouth *k = &h->mouth; size_t many; const Ids shell = bones_shells(m, g, &many); Floats z = {0}, n = {0}; float reach; const float line = mimic_line(k, 0.f, &reach), w = k->wide, front = k->axis.c[1] - reach;
    SIZED(m, z, many); SIZED(m, n, many); FILL(z, 0.f); FILL(n, 0.f);
    for (size_t v = 0; v < g->at.n; v++) { z.p[AT(shell, v)] += g->at.p[v].c[2]; n.p[shell.p[v]] += 1.f; }
    for (size_t v = 0; v < g->at.n; v++) if (is.p[v] == IS_UPPER && z.p[shell.p[v]] / n.p[shell.p[v]] < line) is.p[v] = IS_LOWER;
    if (!k->open) return;
    static const V3 WAYS[7] = {{{0.f, -1.f, 0.f}}, {{0.5f, -0.85f, 0.f}}, {{-0.5f, -0.85f, 0.f}}, {{0.f, -0.8f, 0.6f}}, {{0.f, -0.8f, -0.6f}}, {{0.9f, -0.4f, 0.f}}, {{-0.9f, -0.4f, 0.f}}};
    const Ids same = open_same(m, g->at); V3s up = rig_smooth_normals(m, g); size_t found = 0;
    for (size_t v = 0; v < g->at.n; v++) {
        const V3 p = g->at.p[v];
        if (is.p[v] != IS_SKIN || fabsf(p.c[0] - k->axis.c[0]) > 1.3f * w || fabsf(p.c[2] - line) > 1.8f * w || p.c[1] < front - 0.3f * w || p.c[1] > front + 4.5f * w) continue;
        bool out = false;
        for (int i = 0; i < 7 && !out; i++) out = dot(WAYS[i], AT(up, v)) > 0.02f && !bvh_meets(&h->skin, add(p, mul(WAYS[i], 0.004f * w)), WAYS[i], 60.f * w);
        if (!out) { is.p[v] = IS_BAG; found++; }
    }
    for (size_t v = 0; v < g->at.n; v++) if (is.p[v] == IS_BAG) is.p[AT(same, v)] = IS_BAG;
    if (!found) return;
    // Each hangs from the nearest of the lips' edge, of its own side.
    Ids edge = {0};
    for (size_t t = 0; t < faces_of(g); t++) { const uint32_t *v = &AT(g->corners, t * 3 + 2) - 2; bool in = false; for (int c = 0; c < 3; c++) in |= is.p[v[c]] == IS_BAG; for (int c = 0; in && c < 3; c++) if (is.p[v[c]] == IS_SKIN) { const V3 p = g->at.p[v[c]]; float far, o; const float a = mimic_angle(k, p, &far); if (fabsf(p.c[2] - mimic_line(k, a, &o)) < 0.5f * w && fabsf(far - o) < 0.6f * w) PUSH(m, edge, v[c]); } }
    while (h->root.n < g->at.n) { PUSH(m, h->root, UINT32_MAX); PUSH(m, h->deep, 0.f); }
    for (size_t v = 0; v < g->at.n && edge.n; v++) if (is.p[v] == IS_BAG) {
        const V3 p = g->at.p[v]; float best = FAR_OFF; const bool over = p.c[2] > mimic_line(k, mimic_angle(k, p, NULL), NULL) - 0.05f * w * (p.c[1] - front) / w;
        for (size_t i = 0; i < edge.n; i += 1) { const V3 q = g->at.p[edge.p[i]]; const float d = len(sub(q, p)) + ((q.c[2] > mimic_line(k, mimic_angle(k, q, NULL), NULL)) == over ? 0.f : 0.6f * w); if (d < best) { best = d; h->root.p[v] = edge.p[i]; } }
        h->deep.p[v] = mimic_01(best / (1.6f * w));
    }
}
/// The bone that holds the face; a head by itself gets one.
static void hung(Mem *m, MimicHead *h) {
    Figure *f = h->f; const Ids is = mimic_is(h); Floats by = {0}; size_t best = 0;
    if (f->joints.n <= 1) {
        Joints j = COPY_OF(m, f->joints); Pose g = f->joints.n ? rig_stands(m, f) : (Pose){0}; Box3 b;
        if (!j.n) PUSH(m, j, ((Joint){"root", NO_BONE, TRS_HERE}));
        if (!mesh_box(&f->mesh, &b)) return;
        const Trs at = trs_at(v3(h->mid, h->hinge.c[1], h->hinge.c[2]));
        PUSH(m, j, ((Joint){"head", 0, g.n ? trs_from(&at, &g.p[0]) : at}));
        f->joints = j; f->skin = COPY_OF(m, f->skin); FILL(f->skin, rig_whole(1)); h->head = 1; f->loose = 0;
        return;
    }
    const size_t head = rig_joint(f, "head");
    SIZED(m, by, f->joints.n); FILL(by, 0.f);
    for (size_t v = 0; v < is.n; v++) if (is.p[v] == IS_BALL) for (int c = 0; c < HANGS; c++) if (AT(f->skin, v).c[c].by > 0.f) AT(by, f->skin.p[v].c[c].bone) += f->skin.p[v].c[c].by;
    for (size_t j = 1; j < by.n; j++) if (by.p[j] > by.p[best]) best = j;
    h->head = head != NO_BONE ? head : best;
}
static void eyes(Mem *m, MimicHead *h) {
    Figure *f = h->f; const Ids is = mimic_is(h);
    for (int e = 0; e < 2; e++) {
        const char *name = e ? "eye_r" : "eye_l"; const MimicEye *x = &h->eye[e];
        if (rig_joint(f, name) != NO_BONE) continue;
        const Pose g = rig_stands(m, f); Trs at = AT(g, h->head); at.t = x->mid;
        f->joints = COPY_OF(m, f->joints); f->skin = COPY_OF(m, f->skin);
        PUSH(m, f->joints, ((Joint){name, h->head, trs_from(&at, &g.p[h->head])}));
        for (size_t v = 0; v < is.n; v++) if (is.p[v] == IS_BALL && (f->mesh.at.p[v].c[0] > h->mid) == !e) f->skin.p[v] = rig_whole(f->joints.n - 1);
    }
}
bool mimic_make(Mem *to, const HeadLore *lore, const MimicAsk *ask, Figure *f, unsigned threads, const char **why) {
    Mem own, *m = &own; MimicHead h = {.f = f, .threads = threads, .ask = ask, .chin = v3(0.f, FAR_OFF, 0.f)}; MimicFit fit; bool ok = false; V3 one;
    mem_open(m);
    if (!faces_of(&f->mesh) || f->mesh.corners.n != faces_of(&f->mesh) * 3 || f->skin.n != f->mesh.at.n) { *why = "mimic() moves the skin of a head: there is none yet. f.base(\"art/in/head.glb\") or f.add(head, \"Skin\") first"; goto done; }
    f->mesh = mesh_copy(m, &f->mesh);
    // One face, one set of shapes.
    { Morphs l = {0}; for (size_t i = 0; i < f->morphs.n; i++) if (speak_shape(f->morphs.p[i].name) < 0) PUSH(m, l, f->morphs.p[i]); f->morphs = l; }
    if (!sorted(m, &h, why)) goto done;
    mimic_skin(m, &h);
    for (int e = 0; e < 2; e++) {
        const char *side = e ? "right" : "left"; float deep;
        if (!mimic_lids(&h.eye[e], &h.skin)) mimic_note(m, &h, mimic_bare(&h.eye[e], &h.skin, v3(0.f, -1.f, 0.f), &deep) ? "no lids are found round its %s eye: eyeBlink%s moves nothing" : "its %s eye is covered by skin that has no opening: eyeBlink%s moves nothing", side, e ? "Right" : "Left");
        else if (!h.eye[e].lids) mimic_note(m, &h, "no skin lies round its %s eye: eyeBlink%s moves nothing. Lids are skin that lies over the ball above and below it", side, e ? "Right" : "Left");
    }
    if (!mimic_mouth(m, &h, why)) goto done;
    if (mimic_said(ask, "chin", 1, &one)) h.chin = one;
    mimic_opened(m, &h);
    if (!mimic_fit(m, &h, lore, &fit)) { *why = "this face cannot be laid on a usual one: are its eyes, its mouth and its chin where they were said to be?"; goto done; }
    h.hinge = mimic_warped(&fit.here, v3(0.f, BUST_HINGE.c[1], BUST_HINGE.c[2]));
    if (mimic_said(ask, "hinge", 1, &one)) h.hinge = one;
    h.hinge.c[0] = h.mid;
    hung(m, &h);
    if (!mimic_parted(m, &h, why)) goto done;
    inner(m, &h);
    if (!h.mouth.grooved && !h.mouth.open) mimic_note(m, &h, "there is no groove between the corners of its mouth: the lips were cut along the straight line between them");
    mimic_inside(m, &h, lore);
    mimic_shapes(m, &h, lore, &fit);
    eyes(m, &h);
    { size_t k = 0; Mesh *g = &f->mesh; for (size_t i = 0; i < g->layers.n; i++) if (strcmp(g->layers.p[i].name, LAYER)) g->layers.p[k++] = g->layers.p[i]; g->layers.n = k; }
    { Words l = COPY_OF(m, f->notes); for (size_t i = 0; i < h.notes.n; i++) PUSH(m, l, h.notes.p[i]); f->notes = l; }
    ok = true;
done:
    MEM_KEEP(to, m, MEM_ROOT(*f), MEM_ROOT(*why));
    return ok;
}
