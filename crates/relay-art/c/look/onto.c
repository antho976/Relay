// A new form wears what the old one had: its colours, what each place of it hangs on, and pictures of its own where the look has any.
#include "look/in.h"
#include "paint/bake.h"
#include "tex/noise.h"

#define FLAT ((Wrap){{0, 0, 0}})

void guise_onto_normals(Mem *m, Mesh *io, float sharp) {
    Data d = {.kind = OF_V3};
    d.v3 = (V3s){0};
    const size_t n = faces_of(io);
    SIZED(m, d.v3, n * 3);
    if (sharp <= 0.f) { for (size_t f = 0; f < n; f++) for (size_t k = 0; k < 3; k++) d.v3.p[f * 3 + k] = unit(face_way(io, f)); }
    else {
        // Points at one place are one here, whatever they wear.
        Mem own;
        mem_open(&own);
        Mesh bare = mesh_of_tris(&own, io->at, (Tris){0});
        bare.from = io->from;
        bare.corners = io->corners;
        bare = mesh_weld(&own, &bare, 1e-6f, 1);
        const bool same = faces_of(&bare) == n;
        const Mesh *of = same ? &bare : io;
        Ids start = {0}, round_ = {0};
        SIZED(&own, start, of->at.n + 2);
        FILL(start, 0);
        for (size_t c = 0; c < n * 3; c++) AT(start, AT(of->corners, c) + 2)++;
        for (size_t i = 2; i < start.n; i++) start.p[i] += start.p[i - 1];
        SIZED(&own, round_, n * 3);
        for (size_t c = 0; c < n * 3; c++) round_.p[AT(start, AT(of->corners, c) + 1)++] = (uint32_t)(c / 3);
        const float lim = cosf(sharp * .0174532925f);
        for (size_t c = 0; c < n * 3; c++) {
            const uint32_t v = AT(of->corners, c);
            const V3 own_ = unit(face_way(io, c / 3));
            V3 all = v3(0.f, 0.f, 0.f);
            for (uint32_t k = AT(start, v); k < AT(start, v + 1); k++) { const V3 w = face_way(io, AT(round_, k)); if (dot(unit(w), own_) > lim) all = add(all, w); }
            d.v3.p[c] = len(all) > 1e-20f ? unit(all) : own_;
        }
        mem_close(&own);
    }
    if (!mesh_set(m, io, "normal", BY_CORNER, &d)) give_up("a way for each corner that is not");
}

// ---- what each point hangs on
typedef struct { uint32_t f; V3 share; } On;
LIST(On, Ons);
typedef struct { const Skin *s; const Mesh *to; Ons *on; } Finding;
static void find_some(void *of, size_t from, size_t to) {
    const Finding *q = of;
    for (size_t i = from; i < to; i++) {
        Near near;
        AT(*q->on, i) = (On){UINT32_MAX, {{1.f, 0.f, 0.f}}};
        if (!bvh_nearest(&q->s->tree, AT(q->to->at, i), 1e3f, &near)) continue;
        const uint32_t f = AT(q->s->face, near.tri);
        const Tri3 t = guise_tone_tri(&q->s->g->mesh, f);
        AT(*q->on, i) = (On){f, guise_tone_share(near.at, &t)};
    }
}
void guise_onto_hangs(Mem *m, const Guised *g, const Skin *s, Guised *out, unsigned threads) {
    if (!g->hangs.n) return;
    Mem own;
    mem_open(&own);
    Ons on = {0};
    SIZED(&own, on, out->mesh.at.n);
    Finding q = {s, &out->mesh, &on};
    share(on.n, 64, threads, find_some, &q);
    for (size_t i = 0; i < on.n; i++) {
        GuiseHang o = {0};
        if (on.p[i].f != UINT32_MAX) {
            struct { uint16_t bone; float by; } all[3 * GUISE_HANGS];
            size_t n = 0;
            for (size_t k = 0; k < 3; k++) {
                const GuiseHang *h = &AT(g->hangs, AT(g->mesh.corners, (size_t)on.p[i].f * 3 + k));
                for (int j = 0; j < GUISE_HANGS; j++) {
                    const float by = h->c[j].by * on.p[i].share.c[k];
                    if (by <= 0.f) continue;
                    size_t a = 0;
                    while (a < n && SPOT(all, a).bone != h->c[j].bone) a++;
                    if (a == n) { SPOT(all, n).bone = h->c[j].bone; SPOT(all, n).by = 0.f; n++; }
                    SPOT(all, a).by += by;
                }
            }
            // The four that hold most: so few points do not bend by more.
            float sum = 0.f;
            for (int k = 0; k < 4; k++) {
                size_t best = SIZE_MAX;
                for (size_t a = 0; a < n; a++) if (all[a].by > 0.f && (best == SIZE_MAX || all[a].by > all[best].by)) best = a;
                if (best == SIZE_MAX) break;
                o.c[k].bone = all[best].bone; o.c[k].by = all[best].by;
                sum += all[best].by;
                all[best].by = 0.f;
            }
            for (int k = 0; k < 4 && sum > 0.f; k++) o.c[k].by /= sum;
        }
        if (o.c[0].by <= 0.f) o.c[0].by = 1.f;
        PUSH(m, out->hangs, o);
    }
    V3s moved = {0};
    SIZED(&own, moved, g->mesh.at.n);
    for (size_t k = 0; k < g->morphs.n; k++) {
        const GuiseMoves *of = &g->morphs.p[k];
        GuiseMoves o = {0};
        for (size_t i = 0; i < of->n; i++) AT(moved, of->p[i].v) = of->p[i].by;
        for (uint32_t i = 0; i < on.n; i++) {
            if (on.p[i].f == UINT32_MAX) continue;
            V3 by = v3(0.f, 0.f, 0.f);
            for (size_t c = 0; c < 3; c++) by = add(by, mul(AT(moved, AT(g->mesh.corners, (size_t)on.p[i].f * 3 + c)), on.p[i].share.c[c]));
            if (len(by) > 5e-5f) PUSH(m, o, ((GuiseMove){i, by}));
        }
        for (size_t i = 0; i < of->n; i++) AT(moved, of->p[i].v) = v3(0.f, 0.f, 0.f);
        PUSH(m, out->morphs, o);
    }
    mem_close(&own);
}

// ---- one swatch a face
static uint32_t mat_of(const Mesh *m, size_t f) { const Layer *l = mesh_layer(m, "mat"); return l && l->data.kind == OF_U32 ? AT(l->data.u32, f) : 0; }
static V3 tint_of(const Mesh *m, size_t f) { const Layer *l = mesh_layer(m, "tint"); return l && l->data.kind == OF_V3 ? AT(l->data.v3, f) : v3(0.f, 0.f, 0.f); }
static uint32_t bit_of(const Mesh *m, size_t f) { const Layer *l = mesh_layer(m, "bit"); return l && l->data.kind == OF_U32 ? AT(l->data.u32, f) : 0; }
static uint32_t kin_of(const Mesh *m, size_t f) { const Layer *l = mesh_layer(m, "kin"); return l && l->data.kind == OF_U32 ? AT(l->data.u32, f) : 0; }
/// The face that says what a place looks like: the nearest, or what lies on it. `kin`: the one part it may be of, from 1: a flat piece of shirt cuts
/// into the chest under it and is a shirt's all the same; 0: any.
static bool looked(const Skin *s, V3 p, V3 way, uint32_t kin, uint32_t *f, V3 *at) {
    Hit h;
    if (s->over > 0.f && bvh_ray(&s->tree, add(p, mul(way, s->over)), mul(way, -1.f), s->over * 1.5f, &h)) { *f = AT(s->face, h.tri); *at = add(p, mul(way, s->over - h.t)); return true; }
    Near near;
    if (!bvh_nearest(&s->tree, p, 1e3f, &near)) return false;
    *f = AT(s->face, near.tri);
    *at = near.at;
    if (kin && s->part && AT(*s->part, *f) + 1 != kin) {
        static const float OFF[6] = {.008f, .02f, .04f, -.008f, -.02f, -.04f};
        for (int k = 0; k < 6; k++) if (bvh_nearest(&s->tree, add(p, mul(way, SPOT(OFF, k))), 1e3f, &near) && AT(*s->part, AT(s->face, near.tri)) + 1 == kin) { *f = AT(s->face, near.tri); *at = near.at; break; }
    }
    return true;
}
static bool tinted(V3 c) { return c.c[0] > 0.f || c.c[1] > 0.f || c.c[2] > 0.f; }
static void unlayered(Mesh *io, const char *name) { size_t n = 0; for (size_t i = 0; i < io->layers.n; i++) if (strcmp(io->layers.p[i].name, name)) io->layers.p[n++] = io->layers.p[i]; io->layers.n = n; }
#define CLEARER(body) ((body) ? 1.3f : 1.16f)        // how much stronger a colour is than life: a body's cloth is painted dusty
typedef struct { const Guised *g; const Skin *s; const Hues *h; const Mesh *to; Labs *had; Ids *fin; V2s *uv; Ids *mat; const Ids *slots; bool body; const Parts *parts; } Swatching;
static void swatch_some(void *of, size_t from, size_t to) {
    const Swatching *q = of;
    for (size_t f = from; f < to; f++) {
        const uint32_t slot = mat_of(q->to, f);
        const uint32_t mat = AT(*q->slots, slot);
        if (!mat) {
            const V3 tint = tint_of(q->to, f);
            const Tri3 t = guise_tone_tri(q->to, (uint32_t)f);
            Lab o = {0.f, 0.f, 0.f};
            Finish_ fin = FINISH_MATTE;
            if (tinted(tint)) { o = guise_hue_lab(tint); o.a *= 1.25f; o.b *= 1.25f; }
            else {
                static const float AT_[7][3] = {{.3334f, .3333f, .3333f}, {.6f, .2f, .2f}, {.2f, .6f, .2f}, {.2f, .2f, .6f}, {.45f, .45f, .1f}, {.45f, .1f, .45f}, {.1f, .45f, .45f}};
                const V3 across = cross(sub(t.p[1], t.p[0]), sub(t.p[2], t.p[0])), face = unit(across);
                // A long thin one looks at no more than it covers: a hoop has not the colour of its staves.
                const float wide = mostf(len(across) / mostf(len(sub(t.p[1], t.p[0])), mostf(len(sub(t.p[2], t.p[1])), mostf(len(sub(t.p[0], t.p[2])), 1e-9f))), .25f * sqrtf(len(across)));
                Lab one[7]; float w[7]; Tone tone[7]; size_t n = 0;
                for (int k = 0; k < 7; k++) {
                    const float *a = SPOT(AT_, k);
                    const V3 p = add(add(mul(t.p[0], a[0]), mul(t.p[1], a[1])), mul(t.p[2], a[2]));
                    uint32_t g;
                    V3 there;
                    if (!looked(q->s, p, face, kin_of(q->to, f), &g, &there)) continue;
                    // What this face is of was said by the piece it came from: a neighbour that is nearer by a hair says nothing.
                    const uint32_t kin = kin_of(q->to, f);
                    const float same = (q->s->over > 0.f || guise_tone_slot(q->s, g) == slot) && (!kin || !q->s->part || AT(*q->s->part, g) + 1 == kin) ? 1.f : .05f;
                    const Tri3 on = guise_tone_tri(&q->g->mesh, g);
                    SPOT(tone, n) = guise_tone_at(q->s, g, guise_tone_share(there, &on), wide * .5f);
                    SPOT(one, n) = guise_tone_calm(q->s, q->parts, g, guise_hue_lab(SPOT(tone, n).color));
                    SPOT(w, n) = same * (k ? 1.f : 1.5f);
                    n++;
                }
                // Of all that were seen the one the others are most like: a face half on one thing has that one's colour, not a mud of both.
                size_t best = 0; float least_ = HUGE_VALF;
                for (size_t i = 0; i < n; i++) { float far = 0.f; for (size_t k = 0; k < n; k++) far += SPOT(w, k) * sqrtf(guise_hue_far(one[i], one[k])); far /= mostf(SPOT(w, i), .01f); if (far < least_) { least_ = far; best = i; } }
                float all = 0.f, shade = 0.f;
                for (size_t k = 0; k < n; k++) {
                    if (guise_hue_far(one[k], one[best]) > .02f) continue;
                    o.l += one[k].l * w[k]; o.a += one[k].a * w[k]; o.b += one[k].b * w[k]; shade += tone[k].shade * w[k]; all += w[k];
                }
                if (all > 0.f) { o.l /= all; o.a /= all; o.b /= all; shade /= all; } else { o = guise_hue_lab(AT(q->s->slots, slot).plain.color); shade = 1.f; }
                const Tone *k = n ? &tone[best] : &AT(q->s->slots, slot).plain;
                if (.2126f * k->glow.c[0] + .7152f * k->glow.c[1] + .0722f * k->glow.c[2] > .12f) fin = FINISH_GLOW;
                else fin = k->metal > .5f ? FINISH_METAL : k->rough < .30f ? FINISH_GLOSS : FINISH_MATTE;
                // A wide face of a shirt is the shirt's: a button's colour has run into it where the picture is small.
                const uint32_t kin = kin_of(q->to, f);
                if (q->body && kin > 1 && kin <= q->parts->c.n && len(across) > .004f && guise_hue_far(o, AT(q->parts->c, kin - 1)) > .012f) o = AT(q->parts->c, kin - 1);
                // Clearer than life, darker where it lies deep, and no two sides of a thing quite alike.
                o.l *= q->body ? .95f + .05f * shade : .82f + .18f * shade;
                const uint32_t bit = bit_of(q->to, f);
                if (bit) o.l += .11f * (chance01(bit * 2654435761u + 43u) - .42f);
                o.a *= CLEARER(q->body); o.b *= CLEARER(q->body);
            }
            AT(*q->had, f) = o;
            AT(*q->fin, f) = fin;
        }
        AT(*q->mat, f) = mat;
        for (size_t k = 0; k < 3; k++) AT(*q->uv, f * 3 + k) = (V2){{.5f, .5f}};
    }
}
/// A flat side is of one colour however many triangles it is cut into: `had`, one a face, is evened over it. Which face each face's side began with.
static Ids sided(Mem *m, const Mesh *to, const Ids *fin, Labs *had, unsigned threads) {
    Ids which = {0};
    for (uint32_t f = 0; f < faces_of(to); f++) PUSH(m, which, f);
    Mem own;
    mem_open(&own);
    const size_t n = faces_of(to);
    Mesh bare = mesh_of_tris(&own, to->at, (Tris){0});
    bare.from = to->from; bare.corners = to->corners;
    bare = mesh_weld(&own, &bare, 1e-6f, 1);
    if (faces_of(&bare) == n) {
        const EdgeMap e = edges_of(&own, &bare, threads);
        Ids next = {0}, side = {0}, todo = {0};
        SIZED(&own, next, n * 3);
        SIZED(&own, side, n);
        FILL(next, UINT32_MAX);
        FILL(side, UINT32_MAX);
        for (size_t i = 0; i < e.ends.n; i++) {
            uint32_t two[2];
            if (!edge_twins(&e, i, two)) continue;
            const uint32_t k = AT(e.start, i), a = AT(e.corners, k), b = AT(e.corners, k + 1);
            AT(next, a) = b / 3; AT(next, b) = a / 3;
        }
        for (uint32_t f = 0; f < n; f++) {
            if (side.p[f] != UINT32_MAX) continue;
            const V3 way = unit(face_way(to, f));
            const size_t from = todo.n;
            PUSH(&own, todo, f);
            side.p[f] = f;
            Lab sum = {0.f, 0.f, 0.f};
            float all = 0.f;
            for (size_t i = from; i < todo.n; i++) {
                const uint32_t x = AT(todo, i);
                const float by = len(face_way(to, x)) + 1e-12f;
                const Lab c = AT(*had, x);
                sum.l += c.l * by; sum.a += c.a * by; sum.b += c.b * by; all += by;
                for (size_t k = 0; k < 3; k++) {
                    const uint32_t y = AT(next, (size_t)x * 3 + k);
                    if (y == UINT32_MAX || side.p[y] != UINT32_MAX || mat_of(to, y) != mat_of(to, f) || kin_of(to, y) != kin_of(to, f) || bit_of(to, y) != bit_of(to, f) || AT(*fin, y) != AT(*fin, f)) continue;
                    if (dot(unit(face_way(to, y)), way) < .9998f || guise_hue_far(AT(*had, y), AT(*had, f)) > .008f) continue;
                    side.p[y] = f;
                    PUSH(&own, todo, y);
                }
            }
            for (size_t i = from; i < todo.n; i++) { AT(*had, AT(todo, i)) = (Lab){sum.l / all, sum.a / all, sum.b / all}; AT(which, AT(todo, i)) = f; }
        }
    }
    mem_close(&own);
    return which;
}
/// The materials a form keeps: `first` for all that is painted here, and those that are seen through as they were. `to`: each slot's new place.
static void kept(Mem *m, const RGuise *look, const Guised *g, const Skin *s, const char *first, Guised *out, Ids *to) {
    PUSH(m, out->mats, first);
    for (size_t i = 0; i < s->slots.n; i++) {
        bool used = false;
        for (size_t f = 0; !used && f < faces_of(&out->mesh); f++) used = mat_of(&out->mesh, f) == i;
        bool cover = false;
        for (size_t k = 0; guise_is(look) == GUISE_RETRO && i < g->mats.n && k < look->covers.n; k++) cover |= recipe_is(look->covers.p[k], g->mats.p[i]);
        if ((AT(s->slots, i).is != SLOT_CLEAR && !cover) || i >= g->mats.n || !used) { PUSH(m, *to, 0); continue; }
        PUSH(m, *to, (uint32_t)out->mats.n);
        PUSH(m, out->mats, g->mats.p[i]);
        for (size_t k = 0; k < g->worn.n; k++) if (recipe_is(g->worn.p[k].name, g->mats.p[i])) PUSH(m, out->worn, g->worn.p[k]);
    }
}
/// The colour of each face, and what is to say where it lies in a picture.
static void coloured(Mem *m, const RGuise *look, const Guised *g, const Skin *s, const Hues *h, const char *material, Guised *out, Data *uv_, Data *mat_, Labs *had_, Ids *fin_, unsigned threads) {
    const size_t n = faces_of(&out->mesh);
    Ids slots = {0};
    kept(m, look, g, s, material, out, &slots);
    Data uv = {.kind = OF_V2}, mat = {.kind = OF_U32};
    uv.v2 = (V2s){0};
    mat.u32 = (Ids){0};
    SIZED(m, uv.v2, n * 3);
    SIZED(m, mat.u32, n);
    const Parts parts = g->hangs.n ? guise_tone_parts(m, s, h, CLEARER(true)) : (Parts){0};
    Labs had = {0};
    Ids fin = {0};
    SIZED(m, had, n);
    SIZED(m, fin, n);
    FILL(had, ((Lab){0.f, 0.f, 0.f}));
    FILL(fin, 0);
    Swatching q = {g, s, h, &out->mesh, &had, &fin, &uv.v2, &mat.u32, &slots, g->hangs.n > 0, &parts};
    share(n, 64, threads, swatch_some, &q);
    *uv_ = uv; *mat_ = mat; *had_ = had; *fin_ = fin;
}
void guise_onto_swatches(Mem *m, const RGuise *look, const Guised *g, const Skin *s, const Hues *h, Guised *out, unsigned threads) {
    const size_t n = faces_of(&out->mesh);
    Data uv, mat; Labs had; Ids fin;
    coloured(m, look, g, s, h, "M_Palette", out, &uv, &mat, &had, &fin, threads);
    // No two sides of a thing are quite alike; a body's are.
    const Ids side = g->hangs.n ? (Ids){0} : sided(m, &out->mesh, &fin, &had, threads);
    for (size_t f = 0; f < n; f++) {
        if (AT(mat.u32, f)) continue;
        const float by = side.n && !bit_of(&out->mesh, f) ? .05f * (chance01(AT(side, f) * 2654435761u + 41u) - .5f) : 0.f;
        const V2 at = guise_hue_place(guise_hue_beside(h, AT(had, f), by), (Finish_)AT(fin, f));
        for (size_t k = 0; k < 3; k++) AT(uv.v2, f * 3 + k) = at;
    }
    unlayered(&out->mesh, "tint");
    unlayered(&out->mesh, "bit");
    unlayered(&out->mesh, "kin");
    unlayered(&out->mesh, "fine");
    if (!mesh_set(m, &out->mesh, "uv", BY_CORNER, &uv) || !mesh_set(m, &out->mesh, "mat", BY_FACE, &mat)) give_up("a swatch for each face that is not");
    PUSH(m, out->sheets, guise_hue_sheet(m, h, "M_Palette"));
}

/// Where two faces meet at an angle, or one ends: three a face.
static Flags creases(Mem *m, const Mesh *to, float flat, unsigned threads) {
    const size_t n = faces_of(to);
    Flags crease = {0};
    SIZED(m, crease, n * 3);
    FILL(crease, 1);
    Mesh bare = mesh_of_tris(m, to->at, (Tris){0});
    bare.from = to->from; bare.corners = to->corners;
    bare = mesh_weld(m, &bare, 1e-6f, 1);
    if (faces_of(&bare) == n) {
        const EdgeMap e = edges_of(m, &bare, threads);
        for (size_t i = 0; i < e.ends.n; i++) {
            uint32_t two[2];
            if (!edge_twins(&e, i, two) || dot(unit(face_way(to, two[0])), unit(face_way(to, two[1]))) < flat) continue;
            for (uint32_t k = AT(e.start, i); k < AT(e.start, i + 1); k++) AT(crease, AT(e.corners, k)) = 0;
        }
    }
    return crease;
}

// ---- one card for a whole crowd: eight triangles in its picture, one for each way its three sides are folds or not
enum { CARD = 512, CARD_CELL = CARD / 4 };
#define CARD_IN .06f                                                // how far within its cell a triangle lies
#define CARD_PLAIN .87f                                             // how light a card is, as a screen has it, beside its folds
GuiseSheet guise_onto_card(Mem *m, const char *material) {
    Mem own;
    mem_open(&own);
    Bytes c = {0}, o = {0};
    SIZED(&own, c, CARD * CARD * 3);
    SIZED(&own, o, CARD * CARD * 3);
    for (size_t y = 0; y < CARD; y++) for (size_t x = 0; x < CARD; x++) {
        const size_t cell = y / CARD_CELL % 2 * 4 + x / CARD_CELL, at = (y * CARD + x) * 3;
        const float u = (((float)(x % CARD_CELL) + .5f) / (float)CARD_CELL - CARD_IN) / (1.f - 2.f * CARD_IN), v = (((float)(y % CARD_CELL) + .5f) / (float)CARD_CELL - CARD_IN) / (1.f - 2.f * CARD_IN);
        // Sides: from the first corner to the second, from that to the third, and back.
        const float far[3] = {v, (1.f - u - v) * .70710678f, u};
        float on = 0.f;
        for (size_t k = 0; k < 3; k++) if (cell >> k & 1) on = mostf(on, 1.f - smoothstep((far[k] / .035f - .4f) / .8f));
        const float fibre = noise_smooth(v3((float)x / 2.f, (float)y / 9.f, 0.f), 79, FLAT) + noise_smooth(v3((float)x / 11.f, (float)y / 2.5f, 3.f), 80, FLAT) - 1.f, light = CARD_PLAIN + .025f * fibre;
        for (size_t k = 0; k < 3; k++) { AT(c, at + k) = (uint8_t)(withinf(light + (1.f - light) * on, 0.f, 1.f) * 255.f + .5f); AT(o, at + k) = k == 0 ? 255 : k == 1 ? 235 : 0; }
    }
    GuiseSheet s = {.material = material, .size = CARD};
    s.pic[GUISE_COLOR] = guise_tone_png(m, c.p, CARD, 3, true);
    s.pic[GUISE_ORM] = guise_tone_png(m, o.p, CARD, 3, false);
    mem_close(&own);
    return s;
}
void guise_onto_cards(Mem *m, const RGuise *look, const Guised *g, const Skin *s, const Hues *h, Guised *out, unsigned threads) {
    const size_t n = faces_of(&out->mesh);
    Data uv, mat, color = {.kind = OF_RGBA8}; Labs had; Ids fin;
    coloured(m, look, g, s, h, "M_Card", out, &uv, &mat, &had, &fin, threads);
    color.rgba = (Rgbas){0};
    const Flags crease = creases(m, &out->mesh, .92f, threads);
    const float plain = 1.f / guise_hue_linear(CARD_PLAIN);
    for (size_t f = 0; f < n; f++) {
        Lab c = guise_hue_drawn(h, AT(had, f), 1.f);
        c.l = withinf(c.l * .90f + .10f + .03f * (chance01((uint32_t)f * 7919u + 3u) - .5f), .12f, .97f);
        const V3 lit = mul(guise_hue_light(c), plain);
        const uint32_t cell = (uint32_t)AT(crease, f * 3) | (uint32_t)AT(crease, f * 3 + 1) << 1 | (uint32_t)AT(crease, f * 3 + 2) << 2;
        for (size_t k = 0; k < 3; k++) {
            const float x = (float)(cell % 4) + (k == 1 ? 1.f - CARD_IN : CARD_IN), y = (float)(cell / 4) + (k == 2 ? 1.f - CARD_IN : CARD_IN);
            AT(uv.v2, f * 3 + k) = (V2){{x / 4.f, 1.f - y / 4.f}};
            PUSH(m, color.rgba, ((Rgba){{(uint8_t)(withinf(lit.c[0], 0.f, 1.f) * 255.f + .5f), (uint8_t)(withinf(lit.c[1], 0.f, 1.f) * 255.f + .5f), (uint8_t)(withinf(lit.c[2], 0.f, 1.f) * 255.f + .5f), 255}}));
        }
    }
    unlayered(&out->mesh, "tint");
    unlayered(&out->mesh, "bit");
    unlayered(&out->mesh, "kin");
    unlayered(&out->mesh, "fine");
    if (!mesh_set(m, &out->mesh, "uv", BY_CORNER, &uv) || !mesh_set(m, &out->mesh, "color", BY_CORNER, &color) || !mesh_set(m, &out->mesh, "mat", BY_FACE, &mat)) give_up("a card for each face that is not");
}

// ---- one grain for a whole crowd: pixels of a few tones, laid over all of them at one size
enum { PIXELS = 64 };
#define PIXEL .008f                                                 // metres
#define PIXEL_PLAIN .85f                                            // how light it is, as a screen has it
static float on_screen(float x) { return x <= .0031308f ? 12.92f * x : 1.055f * powf(x, 1.f / 2.4f) - .055f; }
GuiseSheet guise_onto_pixel(Mem *m, const char *material) {
    Mem own;
    mem_open(&own);
    Bytes c = {0}, o = {0};
    for (uint32_t y = 0; y < PIXELS; y++) for (uint32_t x = 0; x < PIXELS; x++) {
        // Threads and dirt in four tones; it comes round at its sides, for it repeats.
        const uint32_t lump = (y / 4 * 73856093u) ^ (x / 4 * 19349663u), one = (y * 83492791u) ^ (x * 2654435761u);
        const float by = .45f * chance01(lump + 11u) + .40f * chance01(one + 5u) + .15f * (float)((x ^ y) & 1), light = PIXEL_PLAIN + (floorf(by * 4.f) / 3.f - .5f) * .13f;
        for (int k = 0; k < 3; k++) { PUSH(&own, c, (uint8_t)(withinf(light, 0.f, 1.f) * 255.f + .5f)); PUSH(&own, o, k == 0 ? 255 : k == 1 ? 235 : 0); }
    }
    GuiseSheet s = {.material = material, .size = PIXELS};
    s.pic[GUISE_COLOR] = guise_tone_png(m, c.p, PIXELS, 3, true);
    s.pic[GUISE_ORM] = guise_tone_png(m, o.p, PIXELS, 3, false);
    mem_close(&own);
    return s;
}
void guise_onto_pixels(Mem *m, const RGuise *look, const Guised *g, const Skin *s, const Hues *h, Guised *out, unsigned threads) {
    const size_t n = faces_of(&out->mesh); const Layer *normal = mesh_layer(&out->mesh, "normal");
    Data uv, mat, color = {.kind = OF_RGBA8}; Labs had; Ids fin;
    coloured(m, look, g, s, h, "M_Pixels", out, &uv, &mat, &had, &fin, threads);
    color.rgba = (Rgbas){0};
    const float plain = 1.f / guise_hue_linear(PIXEL_PLAIN);
    for (size_t f = 0; f < n; f++) {
        const Tri3 t = guise_tone_tri(&out->mesh, (uint32_t)f);
        const V3 w = face_way(&out->mesh, (uint32_t)f), way = unit(w), mid = mul(add(add(t.p[0], t.p[1]), t.p[2]), 1.f / 3.f);
        int a = 0;
        for (int k = 1; k < 3; k++) if (fabsf(w.c[k]) > fabsf(w.c[a])) a = k;
        const int u = a == 0 ? 1 : 0, v = a == 2 ? 1 : 2;
        const bool face_ = guise_tone_fine(out, AT(out->mesh.corners, f * 3)) > .5f;
        for (size_t k = 0; k < 3; k++) {
            // Each corner as what is there is, where that is the same stuff; on a head whatever it is: an eye is a dark corner.
            const V3 p = add(mul(t.p[k], .8f), mul(mid, .2f)); uint32_t of; V3 at; Lab c = AT(had, f);
            if (looked(s, p, normal ? AT(normal->data.v3, f * 3 + k) : way, kin_of(&out->mesh, f), &of, &at)) {
                const Tri3 q = guise_tone_tri(&g->mesh, of); const Lab x = guise_hue_lab(guise_tone_at(s, of, guise_tone_share(at, &q), face_ ? .004f : .02f).color);
                if (face_ || guise_hue_far(x, c) < .012f) c = x;
            }
            c = guise_hue_drawn(h, c, 1.f);
            c.a *= 1.12f; c.b *= 1.12f;
            // As few tones as its screen had.
            const V3 lit = guise_hue_light(c); V3 o;
            for (int q = 0; q < 3; q++) o.c[q] = withinf(guise_hue_linear(roundf(on_screen(withinf(lit.c[q], 0.f, 1.f)) * 31.f) / 31.f) * plain, 0.f, 1.f);
            PUSH(m, color.rgba, ((Rgba){{(uint8_t)(o.c[0] * 255.f + .5f), (uint8_t)(o.c[1] * 255.f + .5f), (uint8_t)(o.c[2] * 255.f + .5f), 255}}));
            AT(uv.v2, f * 3 + k) = (V2){{SPOT(t.p, k).c[u] / (PIXEL * (float)PIXELS), 1.f - SPOT(t.p, k).c[v] / (PIXEL * (float)PIXELS)}};
        }
    }
    unlayered(&out->mesh, "tint");
    unlayered(&out->mesh, "bit");
    unlayered(&out->mesh, "kin");
    unlayered(&out->mesh, "fine");
    if (!mesh_set(m, &out->mesh, "uv", BY_CORNER, &uv) || !mesh_set(m, &out->mesh, "color", BY_CORNER, &color) || !mesh_set(m, &out->mesh, "mat", BY_FACE, &mat)) give_up("a grain for each face that is not");
}

// ---- pictures of its own
typedef struct {
    const RGuise *look; GuiseIs is;
    const Guised *g; const Skin *s; const Hues *h;
    const Model *model; const Mesh *to; const Ids *faces; const Small *dark; const Small *edge;
    size_t side; float metres;               // how wide a pixel is
    const Flags *crease;                     // three a face: which of its edges is one
    uint8_t *color, *normal, *orm, *glow;
    float large;
    const Guised *after;                     // what it is painted for, with what its points hang on
    float own; const V3s *lump;                         // for each face of the old form the colour of the piece it is of, all in all; NULL: none
} Painting;
static V3s lumps_of(Mem *m, const Skin *s) {
    const Mesh *of = &s->g->mesh;
    const size_t n = faces_of(of);
    Ids piece = {0};
    V3s sum = {0}, out = {0};
    Floats w = {0};
    const size_t many = guise_form_pieces(m, of, &piece);
    SIZED(m, sum, many);
    SIZED(m, w, many);
    SIZED(m, out, n);
    FILL(w, 0.f);
    FILL(sum, v3(0.f, 0.f, 0.f));
    for (uint32_t f = 0; f < n; f++) {
        const float by = len(face_way(of, f));
        const V3 c = guise_tone_at(s, f, v3(.3334f, .3333f, .3333f), sqrtf(by)).color;
        const uint32_t p = AT(piece, f);
        AT(sum, p) = add(AT(sum, p), mul(c, by));
        AT(w, p) += by;
    }
    for (size_t f = 0; f < n; f++) { const uint32_t p = AT(piece, f); AT(out, f) = mul(AT(sum, p), 1.f / mostf(AT(w, p), 1e-20f)); }
    return out;
}
static float bumps(const Painting *q, V3 p) {
    if (q->is == GUISE_CLAY) {
        // The ridges of a thumb, in patches that each lie their own way, and what tools and dust left between them.
        const V3 a = mul(p, 1.f / (q->large * .055f));
        const float patch = noise_smooth(a, 5, FLAT), turn = 9.f * noise_smooth(mul(a, .7f), 8, FLAT);
        const V3 w = v3(cosf(turn), sinf(turn), .6f * cosf(turn * 1.7f));
        const float ridge = sinf(6.2831853f * (dot(p, w) / (q->large * .0042f) + 2.2f * noise_smooth(mul(a, 2.1f), 3, FLAT)));
        return q->large * (.0004f * ridge * smoothstep((patch - .56f) * 6.f) + .0034f * (noise_smooth(mul(a, 1.3f), 21, FLAT) - .5f) + .0006f * (noise_smooth(mul(a, 7.f), 22, FLAT) - .5f));
    }
    // Fibres that lie every way.
    const V3 a = mul(p, 1.f / (q->large * .02f));
    return q->large * (.0010f * (noise_smooth(v3(a.c[0] * 6.f, a.c[1], a.c[2] * 2.f), 31, FLAT) - .5f) + .0010f * (noise_smooth(v3(a.c[0], a.c[1] * 6.f, a.c[2] * 7.f), 32, FLAT) - .5f));
}
static uint8_t byte(float x) { return (uint8_t)(withinf(x, 0.f, 1.f) * 255.f + .5f); }
static float from_line(V3 p, V3 a, V3 b) { const V3 d = sub(b, a); const float t = withinf(dot(sub(p, a), d) / mostf(dot(d, d), 1e-20f), 0.f, 1.f); return len(sub(p, add(a, mul(d, t)))); }
static void paint_rows(void *of, size_t from, size_t to) {
    const Painting *q = of;
    static const float DITHER[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
    for (size_t y = from; y < to; y++) for (size_t x = 0; x < q->side; x++) {
        const size_t at = y * q->side + x;
        const uint32_t f = AT(*q->faces, at);
        uint8_t *c = q->color + at * 3, *n = q->normal ? q->normal + at * 3 : NULL, *o = q->orm + at * 3;
        if (n) { n[0] = n[1] = 128; n[2] = 255; }
        o[0] = 255; o[1] = 200; o[2] = 0;
        c[0] = c[1] = c[2] = 128;
        if (f == UINT32_MAX) continue;
        const float px = (float)x + .5f, py = (float)y + .5f;
        const Spot spot = bake_spot(q->model, f, q->side, px, py, true, NULL);
        const V3 tint = tint_of(q->to, f);
        Tone tone = {.rough = .8f, .shade = 1.f};
        if (tinted(tint)) tone.color = tint;
        else {
            uint32_t g;
            V3 there;
            if (!looked(q->s, spot.p, unit(face_way(q->to, f)), kin_of(q->to, f), &g, &there)) continue;
            const Tri3 t = guise_tone_tri(&q->g->mesh, g);
            const float wide = q->is == GUISE_RETRO ? q->metres * 1.4f : q->large * (q->is == GUISE_CLAY ? .035f : .022f) * (q->g->hangs.n ? .25f : 1.f);
            tone = guise_tone_at(q->s, g, guise_tone_share(there, &t), wide);
            if (q->is == GUISE_RETRO) {
                // So wide a pixel has a brick and its joint in it: the mean of four places, not whichever it hit.
                V3 fr[3];
                bake_frame(q->model, f, q->side, px, py, fr);
                for (int k = 0; k < 4; k++) {
                    uint32_t j;
                    if (!looked(q->s, add(spot.p, add(mul(unit(fr[0]), q->metres * (k & 1 ? .3f : -.3f)), mul(unit(fr[1]), q->metres * (k & 2 ? .3f : -.3f)))), unit(face_way(q->to, f)), kin_of(q->to, f), &j, &there)) continue;
                    const Tri3 on = guise_tone_tri(&q->g->mesh, j);
                    tone.color = add(tone.color, guise_tone_at(q->s, j, guise_tone_share(there, &on), wide).color);
                    if (k == 3) tone.color = mul(tone.color, .2f);
                }
            }
            if (q->lump) tone.color = add(mul(tone.color, q->own), mul(AT(*q->lump, g), 1.f - q->own));
        }
        const float u = px / (float)q->side, v = py / (float)q->side;
        const float dark = q->dark ? 1.f - small_at(q->dark, u, v) : 0.f, edge = q->edge ? small_at(q->edge, u, v) : 0.f;
        Lab lab = guise_hue_lab(tone.color);
        lab = guise_hue_drawn(q->h, lab, 1.f);
        float rough = tone.rough, metal = tone.metal;
        if (q->is == GUISE_CLAY) {
            // Clay comes in a few strong colours; a lump is of one, with a little of another left in it.
            const float speck = noise_smooth(mul(spot.p, 1.f / (q->large * .010f)), 77, FLAT) - .5f, streak = noise_smooth(mul(spot.p, 1.f / (q->large * .10f)), 78, FLAT) - .5f;
            lab.a *= 1.3f; lab.b *= 1.3f;
            lab.l = withinf(lab.l * .86f + .16f + .035f * speck + .05f * streak - .10f * dark * dark, .10f, .95f);
            rough = .62f + .12f * speck; metal = 0.f;
        } else if (q->is == GUISE_PAPER) {
            const float fibre = noise_smooth(v3(spot.p.c[0] / (q->large * .003f), spot.p.c[1] / (q->large * .012f), spot.p.c[2] / (q->large * .010f)), 79, FLAT) - .5f;
            const float sheet = chance01(AT(q->model->layout->piece, f) * 7919u + 3u) - .5f;
            lab.a *= 1.10f; lab.b *= 1.10f;
            lab.l = withinf(lab.l * .90f + .10f + .030f * fibre + .030f * sheet - .13f * dark, .12f, .97f);
            // The white of the card shows where it is folded or was cut.
            const Tri3 t = guise_tone_tri(q->to, f);
            float line = HUGE_VALF;
            for (size_t k = 0; k < 3; k++) if (AT(*q->crease, (size_t)f * 3 + k)) line = leastf(line, from_line(spot.p, SPOT(t.p, k), SPOT(t.p, (k + 1) % 3)));
            const float w = mostf(q->large * (q->g->hangs.n ? .0012f : .0028f), q->metres * 1.1f), on = 1.f - smoothstep((line / w - .4f) / .8f);
            lab.l += (.97f - lab.l) * on * (q->g->hangs.n ? .22f * (1.f - guise_tone_fine(q->after, AT(q->to->corners, (size_t)f * 3))) : .38f);
            if (!q->g->hangs.n) { lab.a *= 1.f - .6f * on; lab.b *= 1.f - .6f * on; }
            rough = .92f; metal = 0.f;
        } else {
            lab.a *= 1.12f; lab.b *= 1.12f;
            lab.l = withinf(lab.l * (1.f - (q->g->hangs.n ? .16f : .45f) * dark * (1.f - .3f * tone.shade)) + .05f * edge, 0.f, 1.f);
        }
        const V3 lit = guise_hue_light(lab);
        for (int k = 0; k < 3; k++) {
            float s = guise_hue_srgb(SPOT(lit.c, k));
            // Fifteen bits a colour, and the pattern that machine laid over it.
            if (q->is == GUISE_RETRO) s = floorf(s * 31.f + (SPOT(DITHER, (y % 4) * 4 + x % 4) + .5f) / 16.f) / 31.f;
            c[k] = byte(s);
        }
        o[0] = byte(1.f - dark * (q->is == GUISE_RETRO ? .3f : .75f)); o[1] = byte(rough); o[2] = byte(q->is == GUISE_RETRO && metal > .5f ? 1.f : 0.f);
        if (q->glow) for (int k = 0; k < 3; k++) q->glow[at * 3 + (size_t)k] = byte(guise_hue_srgb(SPOT(tone.glow.c, k)));
        if (n) {
            V3 fr[3];
            bake_frame(q->model, f, q->side, px, py, fr);
            const float e = mostf(q->metres * .75f, q->large * 2e-4f), h0 = bumps(q, spot.p);
            const float dx = (bumps(q, add(spot.p, mul(unit(fr[0]), e))) - h0) / e, dy = (bumps(q, add(spot.p, mul(unit(fr[1]), e))) - h0) / e;
            const V3 w = unit(v3(-dx, -dy, 1.f));
            for (int k = 0; k < 3; k++) n[k] = byte(SPOT(w.c, k) * .5f + .5f);
        }
    }
}
typedef struct { const Slot *set; size_t side, level; Painting q; uint8_t *c, *n, *o; } Kneading;
static void knead_rows(void *of, size_t from, size_t to) {
    const Kneading *w = of;
    const Mip *mip = &SPOT(w->set->pic[GUISE_COLOR].c, w->level);
    for (size_t y = from; y < to; y++) for (size_t x = 0; x < w->side; x++) {
        const size_t at = (y * w->side + x) * 3;
        const uint8_t *px = mip->px + (y * mip->side / w->side * mip->side + x * mip->side / w->side) * 4;
        const V3 p = v3(((float)x + .5f) * w->q.metres, ((float)y + .5f) * w->q.metres, 0.f);
        Lab lab = guise_hue_lab(v3(guise_hue_linear((float)px[0] / 255.f), guise_hue_linear((float)px[1] / 255.f), guise_hue_linear((float)px[2] / 255.f)));
        // The same as a lump of clay by itself has (paint_rows), but for its colour: that is each one's own.
        const float speck = noise_smooth(mul(p, 1.f / (w->q.large * .010f)), 77, FLAT) - .5f, streak = noise_smooth(mul(p, 1.f / (w->q.large * .10f)), 78, FLAT) - .5f;
        lab.a *= 1.3f; lab.b *= 1.3f;
        lab.l = withinf(lab.l * .86f + .10f + .035f * speck + .05f * streak, .10f, .97f);
        const V3 lit = guise_hue_light(lab);
        const float e = mostf(w->q.metres * .75f, w->q.large * 2e-4f), h0 = bumps(&w->q, p);
        const V3 way = unit(v3(-(bumps(&w->q, add(p, v3(e, 0.f, 0.f))) - h0) / e, (bumps(&w->q, add(p, v3(0.f, e, 0.f))) - h0) / e, 1.f));
        for (size_t k = 0; k < 3; k++) { w->c[at + k] = byte(guise_hue_srgb(SPOT(lit.c, k))); w->n[at + k] = byte(SPOT(way.c, k) * .5f + .5f); }
        w->o[at] = 255; w->o[at + 1] = byte(.62f + .12f * speck); w->o[at + 2] = 0;
    }
}
void guise_onto_kneaded(Mem *m, const Slot *set, double across, uint32_t side, unsigned threads, GuiseSheet *out) {
    Mem own;
    mem_open(&own);
    Bytes px[3] = {{0}, {0}, {0}};
    for (int k = 0; k < 3; k++) SIZED(&own, px[k], (size_t)side * side * 3);
    Kneading w = {.set = set, .side = side, .q = {.is = GUISE_CLAY, .metres = (float)(across / (double)side), .large = 1.8f}, .c = px[0].p, .n = px[1].p, .o = px[2].p};
    // Half as fine as it could be: clay has no weave.
    while (w.level + 1 < set->pic[GUISE_COLOR].n && set->pic[GUISE_COLOR].c[w.level].side * 2 > side) w.level++;
    share(side, 8, threads, knead_rows, &w);
    out->size = side;
    out->pic[GUISE_COLOR] = guise_tone_png(m, px[0].p, side, 3, true);
    out->pic[GUISE_NORMAL] = guise_tone_png(m, px[1].p, side, 3, false);
    out->pic[GUISE_ORM] = guise_tone_png(m, px[2].p, side, 3, false);
    mem_close(&own);
}
/// A face so thin that it has the middle of no pixel has those it goes through, or it would have the colour of nothing.
static void slivers(const Mesh *of, const Layout *l, size_t side, const Flags *on, Ids faces) {
    for (uint32_t f = 0; f < faces_of(of); f++) {
        if (!AT(*on, f)) continue;
        const V2 *t = SPAN(l->uv, (size_t)f * 3, 3);
        float long_ = 0.f;
        for (int k = 0; k < 3; k++) long_ = mostf(long_, hypotf(t[k].c[0] - t[(k + 1) % 3].c[0], t[k].c[1] - t[(k + 1) % 3].c[1]));
        const int n = (int)withinf(ceilf(long_ * (float)side * 2.f), 1.f, 512.f);
        // Its border is enough: what is wide has the middles inside.
        for (int k = 0; k < 3; k++) for (int i = 0; i <= n; i++) {
            const float by = (float)i / (float)n, u = t[k].c[0] * (1.f - by) + t[(k + 1) % 3].c[0] * by, v = t[k].c[1] * (1.f - by) + t[(k + 1) % 3].c[1] * by;
            const size_t x = (size_t)withinf(u * (float)side, 0.f, (float)side - 1.f), y = (size_t)withinf((1.f - v) * (float)side, 0.f, (float)side - 1.f);
            uint32_t *is = &AT(faces, y * side + x);
            if (*is == UINT32_MAX) *is = f;
        }
    }
}
/// What no face has takes the colour beside it, over and over: seen from far off, or by a hair past a border, there is no grey.
static void spread(Mem *m, uint8_t *px, const Ids *faces, size_t side) {
    Ids now = {0}, then = {0};
    Flags has = {0};
    SIZED(m, has, side * side);
    for (size_t at = 0; at < side * side; at++) { has.p[at] = AT(*faces, at) != UINT32_MAX; if (has.p[at]) PUSH(m, now, (uint32_t)at); }
    while (now.n) {
        then.n = 0;
        for (size_t i = 0; i < now.n; i++) {
            const size_t at = now.p[i], x = at % side, y = at / side;
            const size_t by[4] = {x ? at - 1 : at, x + 1 < side ? at + 1 : at, y ? at - side : at, y + 1 < side ? at + side : at};
            for (int k = 0; k < 4; k++) { const size_t to = by[k]; if (AT(has, to)) continue; has.p[to] = 1; memcpy(px + to * 3, px + at * 3, 3); PUSH(m, then, (uint32_t)to); }
        }
        const Ids was = now;
        now = then; then = was;
    }
}
static V2s uv_of(const Mesh *m) { const Layer *l = mesh_layer(m, "uv"); if (!l || l->data.kind != OF_V2) give_up("pictures on what has no place in them"); return l->data.v2; }
void guise_onto_tangents(Mem *m, Mesh *io, V4s *out) {
    V4s t = bake_tangents(m, io, uv_of(io));
    Data d = {.kind = OF_V3}, w = {.kind = OF_F32};
    d.v3 = (V3s){0};
    w.f32 = (Floats){0};
    for (size_t i = 0; i < t.n; i++) { PUSH(m, d.v3, v3(t.p[i].c[0], t.p[i].c[1], t.p[i].c[2])); PUSH(m, w.f32, t.p[i].c[3]); }
    if (!mesh_set(m, io, "tangent", BY_CORNER, &d) || !mesh_set(m, io, "tangent_w", BY_CORNER, &w)) give_up("a tangent for each corner that is not");
    if (out) *out = t;
}
void guise_onto_pictures(Mem *m, const RGuise *look, const Guised *g, const Skin *s, const Hues *h, Guised *out, unsigned threads) {
    const GuiseIs is = guise_is(look);
    const char *material = guise_say(m, "M_%s", !strncmp(g->name, "SM_", 3) || !strncmp(g->name, "SK_", 3) ? g->name + 3 : g->name);
    Ids slots = {0};
    kept(m, look, g, s, material, out, &slots);
    Mem own;
    mem_open(&own);
    Mesh *to = &out->mesh;
    const size_t n = faces_of(to);
    Flags on = {0};
    Data mat = {.kind = OF_U32};
    mat.u32 = (Ids){0};
    SIZED(&own, on, n);
    SIZED(m, mat.u32, n);
    for (size_t f = 0; f < n; f++) { mat.u32.p[f] = AT(slots, mat_of(to, f)); on.p[f] = mat.u32.p[f] == 0; }
    Box3 box;
    if (!mesh_box(to, &box)) box = (Box3){0};
    const float large = withinf(len(sub(box.hi, box.lo)), .02f, 1e4f);
    uint32_t side = look->size;
    if (!side) side = is == GUISE_RETRO ? (large > 4.f ? 512 : g->hangs.n ? 256 : 128) : large > 4.f ? 2048 : 1024;
    const Layout l = uv_unwrap(&own, to, on, (UvAsk){.size = side, .margin = is == GUISE_RETRO ? 1 : 4}, (Floats){0}, threads);
    Data uv = {.kind = OF_V2};
    uv.v2 = (V2s){0};
    SIZED(m, uv.v2, l.uv.n);
    copy(uv.v2.p, l.uv.p, l.uv.n * sizeof *l.uv.p);
    for (size_t f = 0; f < n; f++) if (!on.p[f]) for (size_t k = 0; k < 3; k++) AT(uv.v2, f * 3 + k) = (V2){{.5f, .5f}};
    if (!mesh_set(m, to, "uv", BY_CORNER, &uv)) give_up("a place in the picture for each corner that is not");
    V4s tangent;
    guise_onto_tangents(m, to, &tangent);
    const Model model = bake_model(&own, to, &l, tangent);
    size_t twice;
    Ids faces = bake_raster(&own, &l, side, is == GUISE_RETRO ? 1 : 4, threads, &twice);
    slivers(to, &l, side, &on, faces);
    Fields want = {0};
    PUSH(&own, want, ((Field){.is = F_AO, .a = (double)large * .16}));
    PUSH(&own, want, ((Field){.is = F_EDGE, .a = (double)large * .012}));
    const Probes seen = bake_probes(&own, &model, NULL, want, side > 1024 ? 1024 : side, threads);
    const Flags crease = creases(&own, to, is == GUISE_PAPER ? .92f : .985f, threads);
    bool glows = false;
    for (size_t i = 0; i < s->slots.n; i++) glows |= s->slots.p[i].pic[GUISE_GLOW].n > 0 || len(s->slots.p[i].plain.glow) > .01f;
    Bytes px[4] = {{0}, {0}, {0}, {0}};
    for (int k = 0; k < 4; k++) if ((k != 1 || is != GUISE_RETRO) && (k != 3 || glows)) { SIZED(&own, px[k], (size_t)side * side * 3); FILL(px[k], 0); }
    Painting q = {.after = out, .look = look, .is = is, .g = g, .s = s, .h = h, .model = &model, .to = to, .faces = &faces, .dark = &seen.p[0].small, .edge = &seen.p[1].small, .side = side,
        .metres = 1.f / mostf(l.said.density, 1e-6f), .crease = &crease, .color = px[0].p, .normal = px[1].p, .orm = px[2].p, .glow = px[3].p, .large = is == GUISE_RETRO ? large : withinf(large, .3f, 4.f)};
    V3s lump = {0};
    if (is == GUISE_CLAY && !g->hangs.n) { lump = lumps_of(&own, s); q.lump = &lump; q.own = large > 15.f ? .85f : .3f; }     // a whole valley is not of one lump
    share(side, 8, threads, paint_rows, &q);
    for (int k = 0; k < 4; k++) if (px[k].n) spread(&own, px[k].p, &faces, side);
    GuiseSheet o = {.material = material, .size = side};
    o.pic[GUISE_COLOR] = guise_tone_png(m, px[0].p, side, 3, true);
    if (px[1].n) o.pic[GUISE_NORMAL] = guise_tone_png(m, px[1].p, side, 3, false);
    o.pic[GUISE_ORM] = guise_tone_png(m, px[2].p, side, 3, false);
    if (px[3].n) o.pic[GUISE_GLOW] = guise_tone_png(m, px[3].p, side, 3, true);
    unlayered(to, "tint");
    unlayered(to, "bit");
    unlayered(to, "kin");
    unlayered(to, "fine");
    if (!mesh_set(m, to, "mat", BY_FACE, &mat)) give_up("a material for each face that is not");
    PUSH(m, out->sheets, o);
    mem_close(&own);
}
