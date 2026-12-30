// Strips, tubes and a cap as one piece of mesh, and that joined to a figure. Of src/groom/cards.rs.
#include "groom/strip.h"

/// As few of a line's places as keep it within `off` of itself, its ends and `most_` at the utmost. at: `each` points a place, `n` places.
typedef struct { size_t to; float far; size_t worst; } Span_;
LIST(Span_, Spans);
static Span_ span_of(const V3 *at, size_t each, size_t from, size_t to) {
    Span_ s = {.to = to};
    const V3 *a = at + from * each, *b = at + to * each;
    for (size_t j = from + 1; j < to; j++) {
        const float t = (float)(j - from) / (float)(to - from);
        float far = 0.f;
        for (size_t k = 0; k < each; k++) far = mostf(far, len(sub(at[j * each + k], lerp(a[k], b[k], t))));
        if (far > s.far) { s.far = far; s.worst = j; }
    }
    return s;
}
static void fewest(Mem *m, const V3 *at, size_t each, size_t n, float off, size_t most_, Ids *on) {
    Mem own;
    mem_open(&own);
    // A stretch from each place chosen to the next: only the one that is cut in two is looked at again.
    Spans s = {0};
    on->n = 0;
    PUSH(m, *on, 0);
    PUSH(m, *on, (uint32_t)(n - 1));
    PUSH(&own, s, span_of(at, each, 0, n - 1));
    while (on->n < most_) {
        float far = 0.f;
        size_t k = 0;
        for (size_t i = 0; i < s.n; i++) if (AT(s, i).far > far) { far = AT(s, i).far; k = i; }
        if (far <= off) break;
        const size_t cut = AT(s, k).worst, from = AT(*on, k), to = AT(s, k).to;
        PUSH(m, *on, 0);
        PUSH(&own, s, (Span_){0});
        for (size_t i = on->n - 1; i > k + 1; i--) AT(*on, i) = AT(*on, i - 1);
        for (size_t i = s.n - 1; i > k + 1; i--) AT(s, i) = AT(s, i - 1);
        AT(*on, k + 1) = (uint32_t)cut;
        AT(s, k) = span_of(at, each, from, cut);
        AT(s, k + 1) = span_of(at, each, cut, to);
    }
    mem_close(&own);
}
/// How far to each side a strip may go: that of a brow or a lash stays on its side of the nose.
static V2 own_side(const Groom *g, const GroomRoot *r) {
    const V2 all = {{-FLT_MAX, FLT_MAX}};
    if (g->style.comb.is != COMB_BROW && g->style.comb.is != COMB_LASH) return all;
    float a = -FLT_MAX, b = FLT_MAX;
    for (size_t i = 0; i < g->guides.n / g->n; i++) { const float x = AT(g->guides, i * g->n).c[0]; if (AT(g->side, i) % 2 == 1) a = mostf(a, x); else b = leastf(b, x); }
    if (a >= b || a == -FLT_MAX || b == FLT_MAX) return all;
    const float mid = (a + b) / 2.f, room = 0.05f * (b - a);
    return AT(g->side, r->by[0]) % 2 == 1 ? (V2){{-FLT_MAX, mid - room}} : (V2){{mid + room, FLT_MAX}};
}
/// What a place on a guide hangs on: between two points of it by both, for by the nearer one alone a lock that swings is bent to and fro.
static Hang hold(const Groom *g, const uint16_t by[3], const float w[3], float u) {
    const Along x = along_of(withinf(u, 0.f, 1.f), g->n);
    Share room[3 * 2 * HANGS];
    size_t n = 0;
    for (int k = 0; k < 3; k++) {
        if (!(w[k] > 0.f)) continue;
        for (size_t o = 0; o < 2; o++) {
            const float much = o ? x.t : 1.f - x.t;
            const Hang *h = &AT(g->hang, by[k] * g->n + x.k + o);
            for (int j = 0; j < HANGS && h->c[j].by > 0.f; j++) {
                const float y = w[k] * h->c[j].by * much;
                if (!(y > 0.f)) continue;
                size_t i = 0;
                while (i < n && room[i].bone != h->c[j].bone) i++;
                if (i < n) room[i].by += y;
                else { SPOT(room, n) = (Share){h->c[j].bone, y}; n++; }
            }
        }
    }
    return rig_hang_on((Shares){room, n, n}, 4);
}
static void quad(Mem *m, GroomPiece *p, uint32_t a, uint32_t b, uint32_t c, uint32_t d) { PUSH(m, p->tris, (Tri){{a, b, c}}); PUSH(m, p->tris, (Tri){{a, c, d}}); }
/// How its points from `from` on go with each face shape, by a root's guides.
static void stirred(Mem *m, GroomPiece *to, const Groom *g, const GroomShape *shape, const GroomRoot *r, uint32_t from, uint32_t end) {
    for (uint32_t p = from; p < end; p++) {
        V3 by = {{0.f, 0.f, 0.f}};
        for (int k = 0; k < 3; k++) by = add(by, mul(groom_stir_by(&AT(shape->by, r->by[k]), r->at, AT(to->at, p)), r->w[k]));
        if (by.c[0] != 0.f || by.c[1] != 0.f || by.c[2] != 0.f) PUSH(m, to->stir, (GroomStirred){shape->shape, p, by});
    }
    (void)g;
}
static void point(Mem *m, GroomPiece *to, V3 at, V3 up, V3 side, V2 uv, const Hang *hang) {
    PUSH(m, to->at, at);
    PUSH(m, to->up, up);
    PUSH(m, to->side, side);
    PUSH(m, to->uv, uv);
    PUSH(m, to->hang, *hang);
}
/// span: which part of the picture's width it shows. lead: what share of the picture lies before the middle of the roots on it, and how long that
/// was. The roots on it come to lie where those of the strip are: else a parting is a row of steps, and hair grows out of the brow.
void groom_piece_strip(Mem *m, GroomPiece *to, const Groom *g, const GroomLock *l, const GroomSpot *spot, const float span[2], const float lead[2], float off, size_t most_) {
    const bool flip = span[0] > span[1];
    const size_t n = l->n;
    const GroomRoot *r = &AT(g->locks[1], l->mid);
    const V2 most_side = own_side(g, r);
    Mem own;
    mem_open(&own);
    V3s edge = {0};
    SIZED(&own, edge, n * 2);
    for (size_t j = 0; j < n; j++) for (int k = 0; k < 2; k++) {
        V3 out = mul(l->side[j], l->wide[j]), p = k ? add(l->line[j], out) : sub(l->line[j], out);
        p.c[0] = withinf(p.c[0], most_side.c[0], most_side.c[1]);
        AT(edge, j * 2 + (size_t)k) = p;
    }
    const size_t mid = place((double)roundf(l->lead * (float)(n - 1)));
    const float before = l->lead * lock_long(l);
    const size_t start = mid - least_of(place((double)roundf((float)mid * leastf(lead[1] / mostf(before, 1e-9f), 1.f))), mid);
    Ids on = {0};
    fewest(&own, SPAN(edge, start * 2, (n - start) * 2), 2, n - start, off, most_, &on);
    bool has = false;
    for (size_t i = 0; i < on.n; i++) { AT(on, i) += (uint32_t)start; has |= AT(on, i) == mid; }
    if (mid > start && !has) {
        PUSH(&own, on, 0);
        size_t i = on.n - 1;
        for (; i && AT(on, i - 1) > mid; i--) AT(on, i) = AT(on, i - 1);
        AT(on, i) = (uint32_t)mid;
    }
    const uint32_t from = (uint32_t)to->at.n;
    for (size_t i = 0; i < on.n; i++) {
        const size_t j = AT(on, i);
        const float gone = ((float)j - (float)mid) / (float)(n - 1 - mid);
        float v = j >= mid ? lead[0] + (1.f - lead[0]) * gone : lead[0] * (float)(j - start) / (float)(mid - start);
        v = l->skip + (1.f - l->skip) * v;
        const Hang hang = hold(g, r->by, r->w, mostf(gone, 0.f) * l->end);
        // Three across where it is round: its middle and two sides that lie back.
        const V3 back = l->bulge ? mul(l->up[j], l->bulge[j] * l->wide[j]) : v3(0.f, 0.f, 0.f);
        for (int c = 0, across = l->bulge ? 3 : 2; c < across; c++) {
            const float k = (float)c / (float)(across - 1);
            V3 p = across == 2 ? AT(edge, j * 2 + (size_t)c) : c == 1 ? l->line[j] : sub(AT(edge, j * 2 + (size_t)c / 2), back);
            // A coat's strip that lies along the edge of a foot goes no lower than the floor the beast stands on.
            if (g->varied) p.c[2] = mostf(p.c[2], 0.08f * g->cm);
            // Round, as the lock is that it stands for.
            const V3 up = unit(add(l->out[j], mul(l->side[j], (2.f * k - 1.f) * (g->varied ? 0.45f : 0.3f))));
            point(m, to, p, up, flip ? mul(l->side[j], -1.f) : l->side[j], spot_uv(spot, mix(span[0], span[1], k), v), &hang);
        }
    }
    for (size_t s = 0; s < g->stir.n; s++) stirred(m, to, g, &AT(g->stir, s), r, from, (uint32_t)to->at.n);
    const uint32_t row = l->bulge ? 3 : 2;
    for (uint32_t k = 0; k + 1 < on.n; k++) {
        // Its face is where its way out is.
        const size_t j = AT(on, k);
        const V3 way = sub(l->line[AT(on, k + 1)], l->line[j]);
        for (uint32_t c = 0; c + 1 < row; c++) {
            const uint32_t a = from + k * row + c;
            if (dot(cross(l->side[j], way), l->up[j]) > 0.f) quad(m, to, a, a + 1, a + row + 1, a + row);
            else quad(m, to, a, a + row, a + row + 1, a + 1);
        }
    }
    mem_close(&own);
}
/// A strip of a coat, each of its points going with the strand it follows there.
void groom_piece_laid(Mem *m, GroomPiece *to, const Groom *g, const GroomStrip *s, const GroomSpot *spot, bool flip) {
    const uint32_t n = (s->pieces ? s->pieces : PIECES) + 1, from = (uint32_t)to->at.n;
    while (s->dyed && to->tone.n < from) PUSH(m, to->tone, ((V4){{1.f, 1.f, 1.f, 1.f}}));
    for (uint32_t j = 0; j < n; j++) {
        const GroomRoot *r = &AT(g->locks[1], s->of[j].lock);
        const Hang hang = hold(g, r->by, r->w, s->of[j].u);
        for (int c = 0; c < 2; c++) {
            const float side = c ? 1.f : -1.f;
            V3 p = add(s->line[j], mul(s->side[j], side * s->wide[j]));
            p.c[2] = mostf(p.c[2], 0.08f * g->cm);
            point(m, to, p, unit(add(s->up[j], mul(s->side[j], (s->dyed ? 0.10f : 0.35f) * side))), flip ? mul(s->side[j], -1.f) : s->side[j], spot_uv(spot, (side < 0.f) != flip ? 0.f : 1.f, (float)j / (float)(n - 1)), &hang);
            if (s->dyed) { const V3 q = s->tones[j][c]; PUSH(m, to->tone, ((V4){{q.c[0], q.c[1], q.c[2], 1.f}})); }
        }
        for (size_t k = 0; k < g->stir.n; k++) stirred(m, to, g, &AT(g->stir, k), r, from + j * 2, from + j * 2 + 2);
    }
    for (uint32_t j = 0; j + 1 < n; j++) {
        const uint32_t a = from + j * 2;
        if (dot(cross(s->side[j], sub(s->line[j + 1], s->line[j])), s->up[j]) > 0.f) quad(m, to, a, a + 1, a + 3, a + 2);
        else quad(m, to, a, a + 2, a + 3, a + 1);
    }
}
void groom_piece_nap(Mem *m, GroomPiece *to, const Groom *g, const GroomNap *n, const GroomSpot *spots) {
    const uint32_t from = (uint32_t)to->at.n;
    while (to->tone.n < from) PUSH(m, to->tone, ((V4){{1.f, 1.f, 1.f, 1.f}}));
    for (uint32_t i = 0; i < n->at.n; i++) {
        const GroomRoot *r = &AT(g->roots, AT(n->root, i));
        const Hang hang = hold(g, r->by, r->w, 0.f);
        const V3 c = AT(n->tone, i);
        point(m, to, AT(n->at, i), AT(n->up, i), AT(n->side, i), spot_uv(&spots[AT(n->wears, i / 3)], AT(n->uv, i).c[0], AT(n->uv, i).c[1]), &hang);
        PUSH(m, to->tone, ((V4){{c.c[0], c.c[1], c.c[2], 1.f}}));
        for (size_t k = 0; k < g->stir.n; k++) stirred(m, to, g, &AT(g->stir, k), r, from + i, from + i + 1);
        if (i % 3 == 2) PUSH(m, to->tris, ((Tri){{from + i - 2, from + i - 1, from + i}}));
    }
}
static V3 round_at(const GroomRope *r, size_t j, float a) { return add(mul(AT(r->side, j), cosf(a)), mul(AT(r->up, j), sinf(a))); }
void groom_piece_tube(Mem *m, GroomPiece *to, const Groom *g, const GroomRope *r, const GroomSpot *spot, float off, size_t most_) {
    const size_t n = r->line.n, sides = r->sides;
    Mem own;
    mem_open(&own);
    // Its outline on six sides: a plait goes in and out.
    V3s edge = {0};
    SIZED(&own, edge, n * 6);
    for (size_t j = 0; j < n; j++) for (size_t c = 0; c < 6; c++) {
        const size_t k = c * sides / 6;
        AT(edge, j * 6 + c) = add(AT(r->line, j), mul(round_at(r, j, TAU_ * (float)k / (float)sides), AT(r->round, j * sides + k)));
    }
    Ids on = {0};
    fewest(&own, edge.p, 6, n, off, most_, &on);
    const uint16_t by[3] = {(uint16_t)r->guide, (uint16_t)r->guide, (uint16_t)r->guide};
    const float w[3] = {1.f, 0.f, 0.f};
    const uint32_t from = (uint32_t)to->at.n;
    for (size_t i = 0; i < on.n; i++) {
        const size_t j = AT(on, i);
        const float v = (float)j / (float)(n - 1), less = j == n - 1 || (j == 0 && r->span[0] > 0.f) ? 0.35f : 1.f;
        const Hang hang = hold(g, by, w, mix(r->span[0], r->span[1], v));
        for (size_t k = 0; k <= sides; k++) {
            const float a = TAU_ * (float)k / (float)sides;
            const V3 d = round_at(r, j, a);
            point(m, to, add(AT(r->line, j), mul(d, AT(r->round, j * sides + k % sides) * less)), d, add(mul(AT(r->side, j), -sinf(a)), mul(AT(r->up, j), cosf(a))), spot_uv(spot, (float)k / (float)sides, v), &hang);
        }
    }
    const uint32_t row = (uint32_t)sides + 1;
    const size_t t = to->tris.n;
    for (uint32_t i = 0; i + 1 < on.n; i++) for (uint32_t k = 0; k < sides; k++) { const uint32_t a = from + i * row + k; quad(m, to, a, a + row, a + row + 1, a + 1); }
    // Which way round that is depends on how its sides were laid: outward it is to be.
    for (size_t i = t; i < to->tris.n; i++) {
        uint32_t *f = AT(to->tris, i).v;
        const V3 a = AT(to->at, f[0]), b = AT(to->at, f[1]), c = AT(to->at, f[2]);
        if (dot(cross(sub(b, a), sub(c, a)), AT(to->up, f[0])) < 0.f) { const uint32_t x = f[1]; f[1] = f[2]; f[2] = x; }
    }
    mem_close(&own);
}
void groom_piece_cap(Mem *m, GroomPiece *to, const GroomCap *c, const GroomSpot *spot, float high) {
    const uint32_t from = (uint32_t)to->at.n;
    for (size_t i = 0; i < c->at.n; i++) {
        const V2 uv = groom_flat_of(c, AT(c->at, i));
        const V3 up = AT(c->up, i);
        point(m, to, add(AT(c->at, i), mul(up, high * (0.25f + 0.75f * ease(AT(c->much, i) * 1.4f)))), up, unit(flat_on(v3(1.f, 0.f, 0.f), up)), spot_uv(spot, uv.c[0], uv.c[1]), &AT(c->hang, i));
    }
    for (size_t i = 0; i < c->tris.n; i++) { const uint32_t *v = AT(c->tris, i).v; PUSH(m, to->tris, (Tri){{v[0] + from, v[1] + from, v[2] + from}}); }
}

// ---- joined to a figure
static uint32_t slot_of(Mem *m, Words *names, const char *mat) {
    for (size_t i = 0; i < names->n; i++) if (!strcmp(AT(*names, i), mat)) return (uint32_t)i;
    Words more = {0};                                            // the list may be shared with another version of the figure
    SIZED(m, more, names->n);
    copy(more.p, names->p, names->n * sizeof *names->p);
    PUSH(m, more, mat);
    *names = more;
    return (uint32_t)more.n - 1;
}
static void same_of(Mem *m, Mesh *to, const char *name, uint32_t v, size_t n) {
    Data d = {.kind = OF_U32, .u32 = {0}};
    SIZED(m, d.u32, n);
    FILL(d.u32, v);
    mesh_set(m, to, name, BY_FACE, &d);
}
static const Layer *layer_of(const Mesh *m, const char *name, uint32_t kind) { const Layer *l = mesh_layer(m, name); return l && l->data.kind == kind ? l : NULL; }
void groom_piece_onto(Mem *m, const GroomPiece *p, Figure *f, const char *mat) {
    const size_t n = p->tris.n;
    if (!n) return;
    Mesh add_ = mesh_of_tris(m, p->at, p->tris);
    Data up = {.kind = OF_V3, .v3 = {0}}, side = up, uv = {.kind = OF_V2, .v2 = {0}}, hand = {.kind = OF_F32, .f32 = {0}}, color = {.kind = OF_RGBA8, .rgba = {0}};
    SIZED(m, up.v3, n * 3);
    SIZED(m, side.v3, n * 3);
    SIZED(m, uv.v2, n * 3);
    SIZED(m, hand.f32, n * 3);
    SIZED(m, color.rgba, n * 3);
    for (size_t t = 0; t < n; t++) {
        const uint32_t *v = AT(p->tris, t).v;
        // Which way its picture's green runs beside the other two.
        const V2 a = AT(p->uv, v[0]), b = AT(p->uv, v[1]), c = AT(p->uv, v[2]);
        const float e = (b.c[0] - a.c[0]) * (c.c[1] - a.c[1]), g = (c.c[0] - a.c[0]) * (b.c[1] - a.c[1]);
        for (size_t k = 0; k < 3; k++) {
            const size_t i = t * 3 + k;
            AT(up.v3, i) = AT(p->up, v[k]);
            AT(side.v3, i) = AT(p->side, v[k]);
            AT(uv.v2, i) = AT(p->uv, v[k]);
            AT(hand.f32, i) = e - g < 0.f ? -1.f : 1.f;
            // A coat's own tone; of other hair a game asks each point of a strip how deep in the hair it lies: in the red of its colour, which
            // nothing here reads of hair.
            Rgba q = {{255, 255, 255, 255}};
            if (v[k] < p->tone.n) for (int j = 0; j < 4; j++) q.c[j] = byte_of(AT(p->tone, v[k]).c[j]);
            else if (v[k] < p->open.n) { const float o = roundf(AT(p->open, v[k]) * 255.f); q.c[0] = o >= 255.f ? 255 : o > 0.f ? (uint8_t)o : 0; }
            AT(color.rgba, i) = q;
        }
    }
    mesh_set(m, &add_, "normal", BY_CORNER, &up);
    mesh_set(m, &add_, "uv", BY_CORNER, &uv);
    mesh_set(m, &add_, "tangent", BY_CORNER, &side);
    mesh_set(m, &add_, "tangent_w", BY_CORNER, &hand);
    mesh_set(m, &add_, "color", BY_CORNER, &color);
    // A body that had no colour of its own is white, or the hair would lose its.
    if ((p->tone.n || p->open.n) && !layer_of(&f->mesh, "color", OF_RGBA8)) {
        Data white = {.kind = OF_RGBA8, .rgba = {0}};
        SIZED(m, white.rgba, f->mesh.corners.n);
        FILL(white.rgba, ((Rgba){{255, 255, 255, 255}}));
        mesh_set(m, &f->mesh, "color", BY_CORNER, &white);
    }
    same_of(m, &add_, "mat", slot_of(m, &f->mats, mat), n);
    if (!layer_of(&f->mesh, "mat", OF_U32)) same_of(m, &f->mesh, "mat", 0, faces_of(&f->mesh));
    if (layer_of(&f->mesh, "named", OF_U32)) same_of(m, &add_, "named", slot_of(m, &f->named, mat), n);
    const Layer *part = layer_of(&f->mesh, "part", OF_U32);
    if (part) {
        size_t most_ = 0;
        for (size_t i = 0; i < part->data.u32.n; i++) most_ = most_of(most_, (size_t)AT(part->data.u32, i) + 1);
        most_ = most_of(most_, f->parts.n);
        same_of(m, &add_, "part", (uint32_t)most_, n);
        Words parts = {0};
        SIZED(m, parts, f->parts.n);
        copy(parts.p, f->parts.p, parts.n * sizeof *parts.p);
        while (parts.n < most_) PUSH(m, parts, "");
        PUSH(m, parts, mat);
        f->parts = parts;
    }
    // Layers only one side has are filled up, and what the figure did not have it does not need.
    size_t left = 0;
    for (size_t i = 0; i < add_.layers.n; i++) if (mesh_layer(&f->mesh, AT(add_.layers, i).name)) { AT(add_.layers, left) = AT(add_.layers, i); left++; }
    add_.layers.n = left;
    const uint32_t had = (uint32_t)f->mesh.at.n;
    for (size_t i = 0; i < p->stir.n; i++) {
        const GroomStirred *s = &AT(p->stir, i);
        if (s->shape < f->morphs.n) PUSH(m, AT(f->morphs, s->shape).moves, (Move){s->v + had, s->by});
    }
    mesh_add(m, &f->mesh, &add_);
    for (size_t i = 0; i < p->hang.n; i++) PUSH(m, f->skin, AT(p->hang, i));
}
