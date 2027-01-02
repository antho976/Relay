// Where a player who stands as near as they can would look: small pieces of it, all equally large, chosen by what can be measured in them and not by its maker. Every piece that is seen from
// outside is a candidate.
#include "onlook/in.h"
#include <strings.h>

enum { GRID = 64, FAR = 320, MANY = 420 };
static const float GRID_F = 64.f;
typedef struct { const OnlookModel *a; const Ids *shell, *slot; const V2s *uv; Linear line; float wide; OnlookPatch *of; } Rate;
typedef struct { bool is; uint32_t tri, shell, slot; float z; V3 color, way; } Dot;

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
        return q;
    }
    return q;
}
typedef struct { uint32_t k; float n; V3 sum; } Stuff;
static void rest_of(const Rate *r, const Dot *g, OnlookPatch *p) {
    enum { STUFFS = 24 };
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
    p->there = (float)there / (GRID * GRID);
    p->is[PATCH_MEET] = (float)meet / GRID_F;
    p->is[PATCH_COARSE] = there ? (float)coarse / (float)there : 0.f;
    // Of any two stuffs that both take a good piece of it the two whose colours are least apart.
    float least_ = FLT_MAX;
    for (size_t i = 0; i < n; i++) for (size_t j = 0; j < i; j++) {
        if (s[i].n < GRID * GRID * .1f || s[j].n < GRID * GRID * .1f) continue;
        const V3 u = mul(s[i].sum, 1.f / s[i].n), v = mul(s[j].sum, 1.f / s[j].n);
        float d = 0.f;
        for (int c = 0; c < 3; c++) { const float e = cbrtf(u.c[c]) - cbrtf(v.c[c]); d += e * e; }
        if (d < least_) { least_ = d; p->two[0] = s[i].k; p->two[1] = s[j].k; }
    }
    p->is[PATCH_TONE] = least_ < FLT_MAX ? 1.f / (1.f + sqrtf(least_) / .05f) : 0.f;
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
static OnlookPatches pieces(Onlook *o, const OnlookModel *a, float wide, uint32_t side) {
    static const float FROM[][2] = {{0.f, 8.f}, {45.f, 12.f}, {90.f, 8.f}, {135.f, 12.f}, {180.f, 8.f}, {-135.f, 12.f}, {-90.f, 8.f}, {-45.f, 12.f}, {0.f, 45.f}, {90.f, 45.f}, {180.f, 45.f}, {-90.f, 45.f}, {0.f, 82.f}};
    Mem *m = o->m;
    const Mesh *s = a->body.mesh;
    const unsigned threads = o->with->threads;
    const size_t tris = s->corners.n / 3;
    const Ids same = same_of(m, &s->at), shell = shells_of(m, s, &same);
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
    Rate r = {.a = a, .shell = &shell, .slot = &slot, .wide = wide, .of = out.p};
    const Layer *uv = mesh_layer(s, "uv");
    if (uv && uv->data.kind == OF_V2 && uv->data.v2.n >= s->corners.n) r.uv = &uv->data.v2;
    material_linear(&r.line);
    share(out.n, 1, threads, rated, &r);
    for (size_t i = 0; i < out.n; i++) for (int k = 0; k < 2; k++) {
        OnlookPatch *p = &out.p[i];
        if (p->most[k] >= a->body.mats.n || p->share[k] < .1f) continue;
        for (size_t w = 0; w < sizeof WORDS / sizeof *WORDS; w++) if (named(AT(a->body.mats, p->most[k]), WORDS[w])) p->is[PATCH_NAMED] = mostf(p->is[PATCH_NAMED], p->share[k]);
    }
    onlook_lap(o, "pieces");
    return out;
}
OnlookPatches onlook_patches(Onlook *o, const OnlookModel *a, V3 from, float wide, uint32_t side) {
    static const OnlookKind PLAN[] = {PATCH_MEET, PATCH_MEET, PATCH_LARGE, PATCH_LARGE, PATCH_MIDDLE, PATCH_COARSE, PATCH_NAMED, PATCH_TONE};
    Mem *m = o->m;
    const OnlookPatches all = pieces(o, a, wide, side);
    OnlookPatches out = {0};
    Flags may = {0};
    const V3 mid = mul(add(a->lo, a->hi), .5f), d = sub(a->hi, a->lo);
    size_t facing = 0;
    // What is a fair part of its picture, lies over the ground it stands on, and looks to where the player is; where hardly any does, it need not.
    for (size_t i = 0; i < all.n; i++) {
        const OnlookPatch *p = &all.p[i];
        const bool is = p->there > .5f && (a->big < 1.2f || p->at.c[2] - a->lo.c[2] > .12f), to = dot(unit(sub(p->eye.from, p->at)), unit(sub(from, p->at))) > .35f;
        PUSH(m, may, (uint8_t)(is ? to ? 2 : 1 : 0));
        facing += is && to;
    }
    const uint8_t least_ = facing > 24 ? 2 : facing ? 1 : 0;
    for (size_t k = 0; k < sizeof PLAN / sizeof *PLAN; k++) for (OnlookKind why = PLAN[k];; why = PATCH_MEET) {
        const OnlookPatch *best = NULL;
        float worst = why == PATCH_NAMED ? .1f : why == PATCH_TONE ? .3f : -FLT_MAX;
        for (size_t i = 0; i < all.n; i++) {
            const OnlookPatch *p = &all.p[i];
            V3 off = sub(p->at, mid);
            for (int c = 0; c < 3; c++) off.c[c] /= d.c[c] + 1e-6f;
            const float is = why == PATCH_LARGE ? (float)p->seen : why == PATCH_MIDDLE ? -len(off) : SPOT(p->is, why);
            bool free_ = AT(may, i) >= least_ && is > worst;
            for (size_t j = 0; j < out.n && free_; j++) free_ = len(sub(out.p[j].at, p->at)) > wide;
            if (free_) { best = p; worst = is; }
        }
        if (best) { PUSH(m, out, *best); out.p[out.n - 1].why = why; }
        if (best || why == PATCH_MEET) break;
    }
    return out;
}
static const char *stuff(const OnlookModel *a, uint32_t k) { return k < a->body.mats.n ? a->body.mats.p[k] : "no stuff"; }
const char *onlook_patch_said(Mem *m, const OnlookModel *a, const OnlookPatch *p, float wide) {
    const char *at = SAY("%s %s", onlook_place(m, a, p->at), stuff(a, p->most[0]));
    switch (p->why) {
    case PATCH_LARGE: return SAY("%s: a large bare piece of what is seen", at);
    case PATCH_MIDDLE: return SAY("%s: the middle, where the eye rests", at);
    case PATCH_COARSE: return SAY("%s: triangles turn 15 degrees or more from the next over %.0f %% of it", at, (double)p->is[PATCH_COARSE] * 50.);
    case PATCH_NAMED: return SAY("%s: by its name", at);
    case PATCH_TONE: return SAY("%s: %s and %s, colours %.1f %% apart", at, stuff(a, p->two[0]), stuff(a, p->two[1]), (double)(1.f / p->is[PATCH_TONE] - 1.f) * 5.);
    default: return p->is[PATCH_MEET] * wide < .01f ? at : SAY("%s: loose pieces meet along %.2g m", at, (double)(p->is[PATCH_MEET] * wide));
    }
}
