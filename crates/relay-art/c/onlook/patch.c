// Where a player who stands as near as they can would look: small pieces of it, all equally large, chosen by what can be measured in them and not by its maker. Every piece that is seen from
// outside is a candidate.
#include "onlook/in.h"
#include <strings.h>

enum { GRID = 64, FAR = 320, MANY = 420 };
static const float GRID_F = 64.f;
typedef struct { const OnlookModel *a; const Ids *shell, *slot; const V2s *uv; Linear line; float wide; OnlookPatch *of; } Rate;
typedef struct { bool is; uint32_t tri, shell, slot; float z; V3 color, way, at; bool back; } Dot;

static V2 laid(const Rate *r, uint32_t t, V3 w) {
    V2 uv = {{0.f, 0.f}};
    if (r->uv) for (size_t c = 0; c < 3; c++) for (int d = 0; d < 2; d++) uv.c[d] += AT(*r->uv, (size_t)t * 3 + c).c[d] * w.c[c];
    return uv;
}
static Dot dot_at(const Rate *r, const SeeCam *cam, float x, float y) {
    const OnlookModel *a = r->a;
    V3 o, d;
    Hit h;
    Dot q = {.shell = UINT32_MAX, .slot = UINT32_MAX};
    see_ray(cam, x, y, &o, &d);
    // A leaf card is what is drawn on it: where there is nothing the next counts.
    float past = 0.f;
    for (int go = 0; go < 6; go++) {
        if (!bvh_ray(&a->tree, add(o, mul(d, past)), d, FLT_MAX, &h)) return q;
        past += h.t;
        const Tri3 t = review_tri(a->body.mesh, h.tri);
        const V3 w = see_weights(add(o, mul(d, past)), t.p[0], t.p[1], t.p[2]);
        const uint32_t k = AT(*r->slot, h.tri);
        const Material *x = k < a->lit.n ? &a->lit.p[k] : NULL;
        if (x && x->holes != HOLES_NONE && material_there(x, &r->line, laid(r, h.tri, w), 1.f) < .5f) { past += r->wide * 1e-4f; continue; }
        q.is = true;
        q.tri = h.tri;
        q.shell = AT(*r->shell, h.tri);
        q.slot = k;
        q.z = past;
        q.color = x ? material_tint(x, &r->line, laid(r, h.tri, w)) : v3(.2f, .2f, .2f);
        q.way = unit(cross(sub(t.p[1], t.p[0]), sub(t.p[2], t.p[0])));
        q.at = add(o, mul(d, past));
        q.back = dot(q.way, d) > 0.f;
        return q;
    }
    return q;
}
typedef struct { uint32_t k; float n; V3 sum; } Stuff;
static float tone_off(V3 a, V3 b) { float d = 0.f; for (int c = 0; c < 3; c++) { const float e = cbrtf(a.c[c]) - cbrtf(b.c[c]); d += e * e; } return sqrtf(d); }
static uint16_t top_of(uint16_t *of, uint16_t k) { while (of[k] != k) k = of[k] = of[of[k]]; return k; }
static void rest_of(const Rate *r, const Dot *g, OnlookPatch *p) {
    Stuff s[STUFFS] = {{0}};
    size_t n = 0, meet = 0, there = 0, coarse = 0;
    for (int y = 0; y < GRID; y++) for (int x = 0; x < GRID; x++) {
        const Dot *q = &g[y * GRID + x];
        if (!q->is) continue;
        size_t i = 0;
        there++;
        while (i < n && s[i].k != q->slot) i++;
        if (i < STUFFS) { if (i == n) s[n++] = (Stuff){.k = q->slot}; s[i].n += 1.f; s[i].sum = add(s[i].sum, q->color); }
        for (int d = 0; d < 2; d++) {
            if (x + 1 == GRID || y + 1 == GRID) break;
            const Dot *o = &g[(y + d) * GRID + x + 1 - d];
            const bool step = !o->is || fabsf(o->z - q->z) > r->wide * .035f;
            meet += !step && o->shell != q->shell;
            if (!step && o->shell == q->shell && o->tri != q->tri) { const float c = dot(o->way, q->way); coarse += c < .97f && c > .5f; }
        }
    }
    // Each stuff by how much of the picture it is and in how many pieces that stand apart, as the ends of fingers do.
    static _Thread_local uint16_t of[GRID * GRID];
    static _Thread_local uint16_t many[GRID * GRID];
    for (int k = 0; k < GRID * GRID; k++) { of[k] = (uint16_t)k; many[k] = 0; }
    for (int k = 0; k < GRID * GRID; k++) for (int d = 0; d < 2; d++) {
        const int o = k + (d ? GRID : 1);
        if ((d ? k / GRID : k % GRID) + 1 == GRID || !g[k].is || !g[o].is || g[o].slot != g[k].slot || g[o].shell != g[k].shell) continue;
        // A skin seen aslant goes back far from dot to dot, and is no other piece.
        if (fabsf(g[o].z - g[k].z) > r->wide * .035f && fabsf(dot(sub(g[o].at, g[k].at), g[k].way)) > r->wide * .02f) continue;
        const uint16_t u = top_of(of, (uint16_t)k), v = top_of(of, (uint16_t)o);
        of[u > v ? u : v] = u < v ? u : v;
    }
    for (int k = 0; k < GRID * GRID; k++) if (g[k].is) many[top_of(of, (uint16_t)k)]++;
    p->stuffs = (uint32_t)n;
    for (size_t i = 0; i < n; i++) p->stuff[i] = (OnlookStuff){.is = s[i].k, .share = s[i].n / (GRID * GRID)};
    for (int k = 0; k < GRID * GRID; k++) if (many[k] >= 6) for (size_t i = 0; i < n; i++) if (p->stuff[i].is == g[k].slot) { p->stuff[i].pieces++; p->stuff[i].apart += sqrtf((float)many[k] / (GRID * GRID)); }
    // What tells nothing: a flat face of one colour, and the inside of an open end, whose wall looks at its other wall.
    size_t dull = 0, back = 0, asked = 0;
    for (int y = 2; y < GRID - 2; y += 4) for (int x = 2; x < GRID - 2; x += 4) {
        const Dot *q = &g[y * GRID + x];
        if (!q->is) continue;
        asked++;
        back += q->back;
        // Flat as far as an eighth of the picture to three sides at least.
        int sides = 0;
        for (int d = 0; d < 4; d++) {
            const int x_ = x + (d == 0) * 8 - (d == 1) * 8, y_ = y + (d == 2) * 8 - (d == 3) * 8;
            if (x_ < 0 || y_ < 0 || x_ >= GRID || y_ >= GRID) continue;
            const Dot *o = &g[y_ * GRID + x_];
            sides += o->is && o->slot == q->slot && dot(o->way, q->way) > .99f && fabsf(dot(sub(o->at, q->at), q->way)) < r->wide * .004f && tone_off(o->color, q->color) < .13f;
        }
        const bool flat = sides >= 3;
        const V3 out = q->back ? mul(q->way, -1.f) : q->way;
        // Within an open end there is a wall all round.
        const V3 u = unit(cross(out, fabsf(out.c[2]) < .8f ? v3(0.f, 0.f, 1.f) : v3(1.f, 0.f, 0.f))), v = cross(out, u), from = add(q->at, mul(out, r->wide * .01f));
        int walls = 0;
        Hit h;
        for (int d = 0; d < 6 && !flat; d++) { const float w = (float)d * 1.0471976f; walls += bvh_between(&r->a->tree, from, add(from, mul(add(mul(out, .36f), mul(add(mul(u, cosf(w)), mul(v, sinf(w))), .93f)), r->wide * 1.2f)), &h); }
        dull += flat || walls >= 5;
    }
    p->dull = asked ? (float)dull / (float)asked : 1.f;
    p->back = asked ? (float)back / (float)asked : 1.f;
    p->there = (float)there / (GRID * GRID);
    p->is[PATCH_MEET] = (float)meet / GRID_F;
    p->is[PATCH_COARSE] = there ? (float)coarse / (float)there : 0.f;
    // Of any two stuffs that both take a good piece of it the two whose colours are least apart.
    float least_ = FLT_MAX;
    for (size_t i = 0; i < n; i++) for (size_t j = 0; j < i; j++) {
        if (s[i].n < GRID * GRID * .1f || s[j].n < GRID * GRID * .1f) continue;
        const V3 u = mul(s[i].sum, 1.f / s[i].n), v = mul(s[j].sum, 1.f / s[j].n);
        const float d = tone_off(u, v);
        if (d < least_) { least_ = d; p->two[0] = s[i].k; p->two[1] = s[j].k; }
    }
    p->is[PATCH_TONE] = least_ < FLT_MAX ? 1.f / (1.f + least_ / .05f) : 0.f;
    for (size_t i = 0; i < n; i++) for (int c = 0; c < 2; c++) if (s[i].n > p->share[c]) { if (!c) { p->share[1] = p->share[0]; p->most[1] = p->most[0]; } p->share[c] = s[i].n; p->most[c] = s[i].k; break; }
    for (int c = 0; c < 2; c++) p->share[c] /= (float)(GRID * GRID);
}
static void rated(void *of, size_t from, size_t to) {
    const Rate *r = of;
    for (size_t i = from; i < to; i++) {
        OnlookPatch *p = &r->of[i];
        static _Thread_local Dot g[GRID * GRID];
        const SeeCam cam = onlook_cam(&p->eye);
        for (int k = 0; k < GRID * GRID; k++) g[k] = dot_at(r, &cam, ((float)(k % GRID) + .5f) / GRID_F, ((float)(k / GRID) + .5f) / GRID_F);
        rest_of(r, g, p);
    }
}

/// By point the first that lies in the same place, and by triangle which piece it hangs together with.
static Ids same_of(Mem *m, const V3s *at) {
    size_t room = 1;
    Ids o = {0}, to = {0};
    while (room < at->n * 2 + 2) room *= 2;
    SIZED(m, to, room);
    FILL(to, UINT32_MAX);
    for (size_t i = 0; i < at->n; i++) {
        uint32_t b[3];
        V3 p = add(at->p[i], v3(0.f, 0.f, 0.f));              // of the two zeros one
        memcpy(b, &p, sizeof b);
        size_t h = (size_t)((b[0] * 0x9E3779B97F4A7C15ull ^ b[1] * 0xC2B2AE3D27D4EB4Full ^ b[2] * 0x165667B19E3779F9ull) >> 24) & (room - 1);
        while (AT(to, h) != UINT32_MAX && memcmp(&AT(*at, AT(to, h)), &at->p[i], sizeof p)) h = (h + 1) & (room - 1);
        if (AT(to, h) == UINT32_MAX) AT(to, h) = (uint32_t)i;
        PUSH(m, o, AT(to, h));
    }
    return o;
}
static uint32_t root(Ids *of, uint32_t v) { while (AT(*of, v) != v) { AT(*of, v) = AT(*of, AT(*of, v)); v = AT(*of, v); } return v; }
static Ids shells_of(Mem *m, const Mesh *s, const Ids *same) {
    Ids of = {0}, name = {0}, o = {0};
    for (size_t i = 0; i < s->at.n; i++) PUSH(m, of, (uint32_t)i);
    for (size_t c = 0; c < s->corners.n; c++) { const uint32_t a = root(&of, AT(*same, AT(s->corners, c - c % 3))), b = root(&of, AT(*same, AT(s->corners, c))); if (a != b) AT(of, a > b ? a : b) = a < b ? a : b; }
    SIZED(m, name, s->at.n);
    FILL(name, UINT32_MAX);
    uint32_t many = 0;
    for (size_t t = 0; t < s->corners.n / 3; t++) { uint32_t *k = &AT(name, root(&of, AT(*same, AT(s->corners, t * 3)))); if (*k == UINT32_MAX) *k = many++; PUSH(m, o, *k); }
    return o;
}

static bool named(const char *t, const char *word) { for (const size_t n = strlen(word); *t; t++) if (!strncasecmp(t, word, n)) return true; return false; }
static bool clear_(const OnlookModel *a, V3 at, V3 way, float far) { Hit h; return !bvh_between(&a->tree, add(at, mul(way, far * .01f)), add(at, mul(way, far)), &h); }
/// `k`: what rates them, for places that are found later.
typedef struct { Rate rate; Ids shell, slot; unsigned threads; } Rater;
static OnlookPatches pieces(Onlook *o, const OnlookModel *a, float wide, uint32_t side, Rater *k_) {
    static const float FROM[][2] = {{0.f, 8.f}, {45.f, 12.f}, {90.f, 8.f}, {135.f, 12.f}, {180.f, 8.f}, {-135.f, 12.f}, {-90.f, 8.f}, {-45.f, 12.f}, {0.f, 45.f}, {90.f, 45.f}, {180.f, 45.f}, {-90.f, 45.f}, {0.f, 82.f}};
    Mem *m = o->m;
    const Mesh *s = a->body.mesh;
    const unsigned threads = o->with->threads;
    const size_t tris = s->corners.n / 3;
    const Ids same = same_of(m, &s->at);
    Ids slot = {0};
    const Layer *l = mesh_layer(s, "mat");
    SIZED(m, slot, tris);
    for (size_t t = 0; t < tris; t++) slot.p[t] = l && l->data.kind == OF_U32 ? AT(l->data.u32, t) : 0;
    // ---- each piece of what is seen, once
    typedef struct { int32_t at[3], way; } Cell;
    typedef struct { Cell is; uint32_t n; float face; V3 at, way; } Seat;
    LIST(Seat, Seats);
    Seats seats = {0};
    SIZED(m, seats, 1 << 15);
    FILL(seats, ((Seat){.n = 0}));
    size_t many = 0;
    for (size_t k = 0; k < sizeof FROM / sizeof *FROM; k++) {
        const size_t size[2] = {FAR, FAR};
        const SeeCam cam = see_eye(m, s, FROM[k][0], FROM[k][1], size, .96f);
        const SeeSeen g = see_seen(m, s, &cam, size, NULL, threads);
        for (size_t i = 0; i < g.tri.n; i++) {
            const uint32_t t = g.tri.p[i];
            V3 from, d;
            if (t == SEE_NONE) continue;
            see_ray(&cam, ((float)(i % g.w) + .5f) / (float)g.w, ((float)(i / g.w) + .5f) / (float)g.h, &from, &d);
            const V3 p = add(from, mul(d, cam.eye.flat ? g.z.p[i] : g.z.p[i] / mostf(-dot(d, cam.eye.back), 1e-6f)));
            const Tri3 q = review_tri(s, t);
            V3 n = unit(cross(sub(q.p[1], q.p[0]), sub(q.p[2], q.p[0])));
            if (dot(n, d) > 0.f) n = mul(n, -1.f);
            const V3 way = unit(add(n, mul(d, -1.f)));
            const float face = -dot(n, d);
            if (face < .25f) continue;
            const int axis = fabsf(n.c[2]) > .75f ? 4 : (int)floorf((atan2f(n.c[1], n.c[0]) + 3.9269908f) / 1.5707963f) & 3;
            const Cell c = {{(int32_t)floorf(p.c[0] / (wide * .8f)), (int32_t)floorf(p.c[1] / (wide * .8f)), (int32_t)floorf(p.c[2] / (wide * .8f))}, axis};
            size_t h = ((size_t)(uint32_t)c.at[0] * 73856093u ^ (size_t)(uint32_t)c.at[1] * 19349663u ^ (size_t)(uint32_t)c.at[2] * 83492791u ^ (size_t)axis * 2654435761u) & (seats.n - 1);
            size_t go = 0;
            while (seats.p[h].n && memcmp(&seats.p[h].is, &c, sizeof c) && go++ < 64) h = (h + 1) & (seats.n - 1);
            Seat *u = &seats.p[h];
            if (u->n && memcmp(&u->is, &c, sizeof c)) continue;
            if (!u->n) { u->is = c; many++; }
            u->n++;
            // The one nearest the middle of its cell, and seen straight.
            const float off = len(sub(p, mul(v3((float)c.at[0] + .5f, (float)c.at[1] + .5f, (float)c.at[2] + .5f), wide * .8f))) / wide, good = face - off;
            if (u->n == 1 || good > u->face) { u->face = good; u->at = p; u->way = clear_(a, p, way, wide * 2.3f) ? way : mul(d, -1.f); }
        }
    }
    // No more than there is time for, as they come by their cell's place in the table.
    OnlookPatches out = {0};
    const size_t each = (many + MANY - 1) / MANY;
    size_t nth = 0;
    for (size_t i = 0; i < seats.n; i++) {
        const Seat *u = &seats.p[i];
        if (!u->n || nth++ % (each ? each : 1)) continue;
        OnlookPatch p = {.at = u->at, .seen = u->n, .most = {UINT32_MAX, UINT32_MAX}, .two = {UINT32_MAX, UINT32_MAX}};
        p.eye = (OnlookEye){.from = add(u->at, mul(u->way, wide * 85.f / 36.f)), .to = u->at, .lens = 85.f, .size = {side, side}, .part = {0.f, 0.f, 1.f, 1.f}};
        PUSH(m, out, p);
    }
    static const char *const WORDS[] = {"hand", "fist", "finger", "palm", "paw", "grip", "haft", "handle", "face", "head", "mouth", "muzzle", "nose", "eye"};
    k_->shell = shells_of(m, s, &same);
    k_->slot = slot;
    Rate r = {.a = a, .shell = &k_->shell, .slot = &k_->slot, .wide = wide, .of = out.p};
    const Layer *uv = mesh_layer(s, "uv");
    if (uv && uv->data.kind == OF_V2 && uv->data.v2.n >= s->corners.n) r.uv = &uv->data.v2;
    material_linear(&r.line);
    share(out.n, 1, threads, rated, &r);
    for (size_t i = 0; i < out.n; i++) for (int k = 0; k < 2; k++) {
        OnlookPatch *p = &out.p[i];
        if (p->most[k] >= a->body.mats.n || p->share[k] < .1f) continue;
        for (size_t w = 0; w < sizeof WORDS / sizeof *WORDS; w++) if (named(AT(a->body.mats, p->most[k]), WORDS[w])) p->is[PATCH_NAMED] = mostf(p->is[PATCH_NAMED], p->share[k]);
    }
    k_->rate = r;
    onlook_lap(o, "pieces");
    return out;
}
static float facing(const OnlookPatch *p, V3 from) { return dot(unit(sub(p->eye.from, p->at)), unit(sub(from, p->at))); }
static const OnlookStuff *has(const OnlookPatch *p, uint32_t k) { for (uint32_t i = 0; i < p->stuffs; i++) if (p->stuff[i].is == k) return &p->stuff[i]; return NULL; }
/// How well a stuff is seen in a place: the more of it, and in the more pieces beside each other, the better.
static float shows(const OnlookPatch *p, uint32_t k) { const OnlookStuff *q = has(p, k); return q ? q->apart : 0.f; }
static bool apart_(const OnlookPatches *l, const OnlookPatch *p, float wide, bool turned) {
    for (size_t j = 0; j < l->n; j++) {
        const OnlookPatch *q = &l->p[j];
        // From another side it is another picture: a hand's back and its fingers.
        if (len(sub(q->at, p->at)) <= wide && !(turned && dot(unit(sub(q->eye.from, q->at)), unit(sub(p->eye.from, p->at))) < .5f)) return false;
    }
    return true;
}
/// The place for a stuff that none shows yet: where there is most of it, and there from the side where most of its pieces are seen and nothing hides them.
static bool stuff_place(const Rater *k, const OnlookPatches *all, const OnlookPatches *out, V3 from, float wide, uint32_t is, OnlookPatch *to) {
    const OnlookPatch *best = NULL;
    float most = 0.f;
    for (size_t i = 0; i < all->n; i++) {
        const OnlookPatch *p = &all->p[i];
        const float good = shows(p, is) * (1.f - p->dull) * (facing(p, from) > .35f ? 1.f : .8f);
        if (good > most && p->back < .5f && apart_(out, p, wide, true)) { best = p; most = good; }
    }
    if (!best) return false;
    *to = *best;
    V3 mid = {{0.f, 0.f, 0.f}};
    float n = 0.f;
    const SeeCam cam = onlook_cam(&best->eye);
    for (int i = 0; i < GRID * GRID; i++) { const Dot q = dot_at(&k->rate, &cam, ((float)(i % GRID) + .5f) / GRID_F, ((float)(i / GRID) + .5f) / GRID_F); if (q.is && q.slot == is) { mid = add(mid, q.at); n++; } }
    if (!(n > 0.f)) return true;
    mid = mul(mid, 1.f / n);
    enum { TURNS = 12, TILTS = 3, TRIES = TURNS * TILTS };
    OnlookPatch l[TRIES];
    for (int i = 0; i < TRIES; i++) {
        const float a = (float)(i % TURNS) * 6.2831853f / (float)TURNS, b = (float)(i / TURNS) * .6f - (k->rate.a->big < 1.2f ? .5f : .1f);
        l[i] = (OnlookPatch){.at = mid, .seen = best->seen, .most = {UINT32_MAX, UINT32_MAX}, .two = {UINT32_MAX, UINT32_MAX}, .eye = best->eye};
        l[i].eye.to = mid;
        l[i].eye.from = add(mid, mul(v3(cosf(a) * cosf(b), sinf(a) * cosf(b), sinf(b)), wide * 85.f / 36.f));
    }
    Rate r = k->rate;
    r.of = l;
    share(TRIES, 1, k->threads, rated, &r);
    for (int i = 0; i < TRIES; i++) {
        const float good = shows(&l[i], is) * (1.f - l[i].dull) * (facing(&l[i], from) > .35f ? 1.f : .8f);
        if (good > most && l[i].back < .3f && apart_(out, &l[i], wide, true)) { most = good; *to = l[i]; }
    }
    return true;
}
OnlookPatches onlook_patches(Onlook *o, const OnlookModel *a, V3 from, float wide, uint32_t side) {
    static const OnlookKind PLAN[] = {PATCH_MEET, PATCH_MEET, PATCH_LARGE, PATCH_MIDDLE, PATCH_COARSE, PATCH_NAMED, PATCH_TONE, PATCH_STUFF, PATCH_LARGE, PATCH_MEET, PATCH_MEET, PATCH_MEET};
    enum { MOST = 8 };
    Mem *m = o->m;
    Rater k_ = {.threads = o->with->threads};
    const OnlookPatches all = pieces(o, a, wide, side, &k_);
    OnlookPatches out = {0};
    Flags may = {0};
    const V3 mid = mul(add(a->lo, a->hi), .5f), d = sub(a->hi, a->lo);
    // First what is a fair part of its picture, lies over the ground it stands on, and looks to where the player is; where none is left, what need not.
    for (size_t i = 0; i < all.n; i++) {
        const OnlookPatch *p = &all.p[i];
        const bool is = p->there > .5f && (a->big < 1.2f || p->at.c[2] - a->lo.c[2] > .12f);
        PUSH(m, may, (uint8_t)(is ? facing(p, from) > .35f ? 2 : 1 : 0));
    }
    // Of each stuff how finely it is made, triangles for what is seen of it, and how well it is seen where it is best.
    const size_t stuffs = a->body.mats.n ? a->body.mats.n : 1;
    Floats fine = {0}, seen = {0}, best_ = {0};
    for (size_t k = 0; k < stuffs; k++) { PUSH(m, fine, 0.f); PUSH(m, seen, 0.f); PUSH(m, best_, 0.f); }
    for (size_t t = 0; t < k_.slot.n; t++) if (k_.slot.p[t] < stuffs) fine.p[k_.slot.p[t]] += 1.f;
    for (size_t i = 0; i < all.n; i++) for (uint32_t j = 0; j < all.p[i].stuffs; j++) { const OnlookStuff *q = &all.p[i].stuff[j]; if (q->is < stuffs) { seen.p[q->is] += q->share; best_.p[q->is] = mostf(best_.p[q->is], q->apart); } }
    for (size_t k = 0; k < stuffs; k++) fine.p[k] /= mostf(seen.p[k], 1e-3f);
    for (size_t k = 0; k < sizeof PLAN / sizeof *PLAN && out.n < MOST; k++) {
        const OnlookKind why = SPOT(PLAN, k);
        if (why == PATCH_STUFF) {
            // First what no place shows; while places are left, what none shows well.
            for (float least_ = .6f; out.n < MOST && least_ < 1.f;) {
                size_t is = stuffs;
                for (size_t j = 0; j < stuffs; j++) {
                    bool shown = best_.p[j] < .1f;
                    for (size_t i = 0; i < out.n && !shown; i++) shown = shows(&out.p[i], (uint32_t)j) > least_ * best_.p[j];
                    if (!shown && (is == stuffs || fine.p[j] > fine.p[is])) is = j;
                }
                if (is == stuffs) { least_ += .3f; continue; }
                best_.p[is] = 0.f;
                OnlookPatch p;
                if (stuff_place(&k_, &all, &out, from, wide, (uint32_t)is, &p)) { p.why = why; p.two[0] = (uint32_t)is; PUSH(m, out, p); }
            }
            continue;
        }
        const bool bare = why == PATCH_LARGE || why == PATCH_MIDDLE;
        const OnlookPatch *best = NULL;
        for (int least_ = 2; least_ >= 0 && !best; least_--) {
            float worst = why == PATCH_NAMED ? .1f : why == PATCH_TONE ? .3f : -FLT_MAX;
            for (size_t i = 0; i < all.n; i++) {
                const OnlookPatch *p = &all.p[i];
                V3 off = sub(p->at, mid);
                for (int c = 0; c < 3; c++) off.c[c] /= d.c[c] + 1e-6f;
                float is = why == PATCH_LARGE ? (float)p->seen : why == PATCH_MIDDLE ? -len(off) : SPOT(p->is, why);
                if (bare && p->dull > .15f) { if (least_) continue; is -= 1e6f; }
                if (AT(may, i) >= least_ && is > worst && apart_(&out, p, wide, false)) { best = p; worst = is; }
            }
            if (why != PATCH_MEET && !bare) break;
        }
        if (best) { PUSH(m, out, *best); out.p[out.n - 1].why = why; }
    }
    onlook_lap(o, "places");
    return out;
}
static const char *stuff(const OnlookModel *a, uint32_t k) { return k < a->body.mats.n ? a->body.mats.p[k] : "no stuff"; }
const char *onlook_patch_said(Mem *m, const OnlookModel *a, const OnlookPatch *p, float wide) {
    const char *at = SAY("%s %s", onlook_place(m, a, p->at), stuff(a, p->most[0]));
    switch (p->why) {
    case PATCH_LARGE: return SAY("%s: a large bare piece of what is seen", at);
    case PATCH_MIDDLE: return SAY("%s: the middle, where the eye rests", at);
    case PATCH_COARSE: return SAY("%s: triangles turn 15 degrees or more from the next over %.0f %% of it", at, (double)p->is[PATCH_COARSE] * 50.);
    case PATCH_STUFF: { const OnlookStuff *q = has(p, p->two[0]); return SAY("%s %s: seen best from here, %u %s", onlook_place(m, a, p->at), stuff(a, p->two[0]), q ? q->pieces : 0, q && q->pieces == 1 ? "piece" : "pieces beside each other"); }
    case PATCH_NAMED: return SAY("%s: by its name", at);
    case PATCH_TONE: return SAY("%s: %s and %s, colours %.1f %% apart", at, stuff(a, p->two[0]), stuff(a, p->two[1]), (double)(1.f / p->is[PATCH_TONE] - 1.f) * 5.);
    default: return p->is[PATCH_MEET] * wide < .01f ? at : SAY("%s: loose pieces meet along %.2g m", at, (double)(p->is[PATCH_MEET] * wide));
    }
}
