// Many of a kind in one mesh. Each is the same plain fish with the same UVs, turned and sized its own way, and nothing of it has a bone: the colour of a point
// says where on its fish it is and which fish, and the material (Godot's relay_art_shoal.gdshader, Unreal's M_Art_Shoal) works out the rest from the time. A
// thousand of them are one draw call and no work for the game.
#include "fish/work.h"

/// How much of its line's length the red of a point covers: past its tail there is a fin.
#define REACH 1.25f

static float chance(uint32_t seed, size_t i, uint32_t k) {
    uint32_t x = seed * 0x9e3779b9u ^ ((uint32_t)i + 1u) * 0x85ebca6bu ^ (k + 1u) * 0xc2b2ae35u;
    x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16;
    return (float)(x >> 8) * 0x1p-24f;
}

// ---- one of them
/// All its stuffs in one, about the middle of its line. place: along its line, as the material has it; wing: out on a wing.
typedef struct { V3s at; Tris tris; Floats mark[SEA_MARKS], place, wing; V2s uv; } Plain;

static uint32_t root_of(Ids *up, uint32_t v) { while (AT(*up, v) != v) { AT(*up, v) = AT(*up, AT(*up, v)); v = AT(*up, v); } return v; }
/// Its things apart from each other, counted from 0: its body, each fin, each eye.
static size_t things(Mem *m, const FishPart *p, Ids *of) {
    Ids up = {0}, name = {0}; size_t n = 0;
    for (uint32_t v = 0; v < p->at.n; v++) { PUSH(m, up, v); PUSH(m, name, UINT32_MAX); PUSH(m, *of, 0); }
    for (size_t t = 0; t < p->tris.n; t++) for (int k = 1; k < 3; k++) { const uint32_t a = root_of(&up, p->tris.p[t].v[0]), b = root_of(&up, p->tris.p[t].v[k]); if (a != b) AT(up, a) = b; }
    for (uint32_t v = 0; v < p->at.n; v++) { const uint32_t r = root_of(&up, v); if (AT(name, r) == UINT32_MAX) AT(name, r) = (uint32_t)n++; AT(*of, v) = AT(name, r); }
    return n;
}
/// Where on the picture: its body on the lower part, both flanks on the same place, and what stands off it in a row above.
static Plain plain_of(Mem *m, const RFish *r, const FishBuilt *b) {
    Plain o = {0}; const FishKind *k = fish_kind(r->kind); const bool disc = k->build == FISH_DISC; size_t cells = 0, cell = 0; Ids of[FISH_STUFFS] = {{0}}; size_t many[FISH_STUFFS]; float half = 1e-6f;
    for (int s = 0; s < FISH_STUFFS; s++) { SPOT(many, s) = things(m, &b->part[s], &SPOT(of, s)); cells += SPOT(many, s); }
    for (size_t v = 0; v < b->part[FISH_SKIN].at.n; v++) half = mostf(half, fabsf(X(b->part[FISH_SKIN].at.p[v])));
    for (int s = 0; s < FISH_STUFFS; s++) {
        const FishPart *p = &b->part[s]; const uint32_t from = (uint32_t)o.at.n; Box3s box = {0};
        SIZED(m, box, SPOT(many, s));
        for (size_t c = 0; c < box.n; c++) box.p[c] = (Box3){v3(1e9f, 1e9f, 1e9f), v3(-1e9f, -1e9f, -1e9f)};
        for (size_t v = 0; v < p->at.n; v++) { Box3 *x = &AT(box, AT(SPOT(of, s), v)); for (int c = 0; c < 3; c++) { x->lo.c[c] = leastf(x->lo.c[c], p->at.p[v].c[c]); x->hi.c[c] = mostf(x->hi.c[c], p->at.p[v].c[c]); } }
        // The largest thing of its skin is its body.
        size_t body = SIZE_MAX; float large = 0.f;
        for (size_t c = 0; s == FISH_SKIN && c < box.n; c++) { const float l = len(sub(box.p[c].hi, box.p[c].lo)); if (l > large) large = l, body = c; }
        for (size_t v = 0; v < p->at.n; v++) {
            const V3 at = p->at.p[v]; const float along = Y(at) / b->size + b->front;
            PUSH(m, o.at, at); PUSH(m, o.place, withinf(along / REACH, 0.f, 1.f)); PUSH(m, o.wing, disc ? withinf(fabsf(X(at)) / half, 0.f, 1.f) : 0.f);
            // An eye is told by a lip's mark, which nothing plain has.
            for (int c = 0; c < SEA_MARKS; c++) PUSH(m, o.mark[c], c == SEA_LIP ? (s == FISH_EYE ? 1.f : 0.f) : c == SEA_EYE && s != FISH_EYE ? 0.f : p->mark[c].p[v]);
        }
        for (size_t t = 0; t < p->tris.n; t++) {
            const Tri f = p->tris.p[t];
            // The back of an eye, which nobody sees, is left out.
            if (s == FISH_EYE && p->mark[SEA_EYE].p[f.v[0]] + p->mark[SEA_EYE].p[f.v[1]] + p->mark[SEA_EYE].p[f.v[2]] > 2.97f) continue;
            const size_t c = AT(SPOT(of, s), f.v[0]); const Box3 *x = &AT(box, c); const V3 d = sub(x->hi, x->lo);
            PUSH(m, o.tris, ((Tri){{f.v[0] + from, f.v[1] + from, f.v[2] + from}}));
            const float mean = (p->mark[SEA_ROUND].p[f.v[0]] + p->mark[SEA_ROUND].p[f.v[1]] + p->mark[SEA_ROUND].p[f.v[2]]) / 3.f, left = 0.01f + 0.98f * (float)(cell + c) / (float)cells, wide = 0.98f / (float)cells;
            V2 on[3];
            for (int e = 0; e < 3; e++) {
                const uint32_t v = f.v[e]; const V3 at = p->at.p[v]; float u, w;
                if (s == FISH_SKIN && c == body) {
                    u = 0.01f + 0.98f * (Y(at) - Y(x->lo)) / mostf(Y(d), 1e-6f); w = 0.01f + 0.64f * p->mark[SEA_ROUND].p[v];
                    // A flat one from above and from below, a half each.
                    if (disc) { const float over = 0.5f + 0.5f * X(at) / half; w = 0.01f + 0.64f * (Y(at) - Y(x->lo)) / mostf(Y(d), 1e-6f); u = (mean > 0.5f ? 0.01f : 0.51f) + 0.48f * over; }
                } else {
                    float a = p->mark[SEA_RAY].p[v], q = p->mark[SEA_OUT].p[v];
                    // What has no rays is seen from its flattest side.
                    if (s == FISH_EYE || s == FISH_MOUTH || s == FISH_TEETH) { const int flat = X(d) <= Y(d) && X(d) <= Z(d) ? 0 : Y(d) <= Z(d) ? 1 : 2, i = flat == 0 ? 1 : 0, j = flat == 2 ? 1 : 2; a = (at.c[i] - x->lo.c[i]) / mostf(d.c[i], 1e-6f); q = (at.c[j] - x->lo.c[j]) / mostf(d.c[j], 1e-6f); }
                    u = left + wide * (0.04f + 0.92f * withinf(a, 0.f, 1.f)); w = 0.68f + 0.31f * withinf(q, 0.f, 1.f);
                }
                on[e] = (V2){{u, w}};
            }
            // A rim has no width there: a sliver, or it would have no picture at all.
            const float room = (on[1].c[0] - on[0].c[0]) * (on[2].c[1] - on[0].c[1]) - (on[2].c[0] - on[0].c[0]) * (on[1].c[1] - on[0].c[1]);
            if (fabsf(room) < 2e-6f) { const float in = on[1].c[0] > 0.5f ? -0.004f : 0.004f, low = on[2].c[1] > 0.5f ? -0.004f : 0.004f; on[1].c[0] += in; on[2].c[1] += low; }
            for (int e = 0; e < 3; e++) PUSH(m, o.uv, on[e]);
        }
        cell += SPOT(many, s);
    }
    return o;
}

// ---- where each is
typedef struct { V3 at; float yaw, pitch, size; } Placed;
LIST(Placed, Placeds);
/// Somewhere in the form, in shares of its radius.
static V3 somewhere(RShoalForm form, uint32_t seed, size_t i, uint32_t k) {
    const float a = chance(seed, i, k), b = chance(seed, i, k + 1), c = chance(seed, i, k + 2), turn = FTAU * a;
    switch (form) {
        case SHOAL_FORM_RING: { const float r = 0.30f * sqrtf(b), q = FTAU * c, out = 0.70f + r * cosf(q); return v3(out * cosf(turn), out * sinf(turn), 0.8f * r * sinf(q)); }
        case SHOAL_FORM_BALL: { const float z = 2.f * b - 1.f, r = cbrtf(0.10f + 0.90f * c), w = sqrtf(mostf(1.f - z * z, 0.f)); return v3(r * w * cosf(turn), r * w * sinf(turn), 0.9f * r * z); }
        default: { const float z = 2.f * b - 1.f, r = cbrtf(c), w = sqrtf(mostf(1.f - z * z, 0.f)); return v3(0.66f * r * w * cosf(turn), r * w * sinf(turn), 0.45f * r * z); }
    }
}
static Placeds placed(Mem *m, const RFishPiece *p) {
    const RShoal *w = p->shoal; const float big = (float)w->radius, vary = (float)w->vary; Placeds o = {0};
    for (size_t i = 0; i < w->many; i++) {
        V3 best = {{0.f, 0.f, 0.f}}; float far = -1.f;
        // Of some places the one furthest from all that are there: they keep apart, as fish do.
        for (uint32_t t = 0; t < 10; t++) {
            const V3 at = mul(somewhere(w->form, w->seed, i, 10 + 3 * t), big); float near = 1e18f;
            // One beside another is nearer to it than one behind.
            if (w->form != SHOAL_FORM_SCHOOL && len(v3(X(at), Y(at), 0.f)) < 0.22f * big) continue;
            for (size_t j = 0; j < o.n; j++) { const V3 d = sub(at, o.p[j].at); near = leastf(near, dot(d, d)); }
            if (near > far) far = near, best = at;
        }
        if (far < 0.f) best = v3(0.6f * big, 0.f, 0.f);
        const float ahead = w->form == SHOAL_FORM_SCHOOL ? 0.f : atan2f(Y(best), X(best)) + FPI, loose = 0.30f * vary;
        PUSH(m, o, ((Placed){best, ahead + loose * (chance(w->seed, i, 1) - 0.5f) * 2.f, 0.6f * loose * (chance(w->seed, i, 2) - 0.5f) * 2.f, 1.f + 0.45f * vary * (chance(w->seed, i, 3) - 0.6f)}));
    }
    return o;
}

bool shoal_make(Mem *m, const RFishPiece *p, unsigned threads, Mesh *out, const char **why) {
    (void)threads;
    const RShoal *w = p->shoal; const FishKind *k = fish_kind(p->fish.kind); Mem work; Plain o = {0};
    if (!w || !k || !w->many) { *why = "a shoal of no fish"; return false; }
    mem_open(&work);
    const Plain one = plain_of(&work, &p->fish, body_plain(&work, &p->fish)); const Placeds all = placed(&work, p);
    Floats which = {0}, own = {0};
    for (size_t i = 0; i < all.n; i++) {
        const Placed *x = &all.p[i]; const uint32_t from = (uint32_t)o.at.n; const Quat q = quat_mul(quat_axis(v3(0.f, 0.f, 1.f), x->yaw), quat_axis(v3(1.f, 0.f, 0.f), x->pitch)); const float a = chance(w->seed, i, 5), b = chance(w->seed, i, 6);
        for (size_t v = 0; v < one.at.n; v++) {
            PUSH(m, o.at, add(x->at, quat_turn(q, mul(one.at.p[v], x->size)))); PUSH(m, o.place, one.place.p[v]); PUSH(m, o.wing, one.wing.p[v]); PUSH(m, which, a); PUSH(m, own, b);
            for (int c = 0; c < SEA_MARKS; c++) PUSH(m, o.mark[c], one.mark[c].p[v]);
        }
        for (size_t t = 0; t < one.tris.n; t++) { const uint32_t *v = one.tris.p[t].v; PUSH(m, o.tris, ((Tri){{v[0] + from, v[1] + from, v[2] + from}})); for (int e = 0; e < 3; e++) PUSH(m, o.uv, one.uv.p[t * 3 + (size_t)e]); }
    }
    mem_close(&work);
    Mesh mesh = mesh_of_tris(m, o.at, o.tris); Floats none = {0};
    SIZED(m, none, o.tris.n);
    const struct { const char *name; Floats v; } lay[4] = {{"mark:own_r", o.place}, {"mark:own_g", which}, {"mark:own_b", own}, {"mark:wind", o.wing}};
    const Data wear = {.kind = OF_F32, .f32 = none}, uv = {.kind = OF_V2, .v2 = o.uv};
    mesh_set(m, &mesh, "wear", BY_FACE, &wear); mesh_set(m, &mesh, "uv", BY_CORNER, &uv);
    for (int c = 0; c < SEA_MARKS; c++) { const Data d = {.kind = OF_F32, .f32 = o.mark[c]}; mesh_set(m, &mesh, SPOT(fish_MARKS, c), BY_POINT, &d); }
    for (int c = 0; c < 4; c++) { const Data d = {.kind = OF_F32, .f32 = lay[c].v}; mesh_set(m, &mesh, lay[c].name, BY_POINT, &d); }
    *out = mesh;
    return true;
}

// ---- how it looks and moves
RSwims shoal_swims(const RFishPiece *p) {
    const FishKind *k = fish_kind(p->fish.kind); const RShoal *w = p->shoal; const double size = p->fish.long_; const bool disc = k->build == FISH_DISC;
    const double often = (double)moves_beats(k, (float)size, false), usual = often * (double)k->stride * size, speed = w->speed > 0. ? w->speed : usual;
    // Faster is more beats and a little wider ones, as in a clip.
    const double beat = often * pow(most(speed / most(usual, 1e-6), 0.05), 0.85), wide_ = within(pow(speed / most(usual, 1e-6), 0.25), 0.6, 1.35);
    RSwims o = {.beat = beat, .waves = (double)k->waves, .long_ = size, .drift = size * 0.35 * (0.4 + w->vary), .up = k->wave == WAVE_UP && !disc};
    if (disc) o.wing = (double)k->wave_[2] * size * wide_; else for (int i = 0; i < 3; i++) o.out.c[i] = (double)k->wave_[i] * size * wide_;
    if (w->form != SHOAL_FORM_SCHOOL) o.around = speed / (w->radius * 0.7);
    return o;
}
RTextMats shoal_mats(Mem *m, const RFishPiece *p) { RTextMats o = {0}; const RLayers l = coat_plain(m, &p->fish); PUSH(m, o, ((RTextMat){T("Shoal"), {l}})); return o; }
RStuffs shoal_stuffs(Mem *m, const RFishPiece *p, RSpan span) {
    RStuffs o = {0}; size_t cap = 0; RSwims *w = mem_grow(m, NULL, &cap, 1, sizeof *w); *w = shoal_swims(p);
    PUSH(m, o, ((RStuff){.name = T("Shoal"), .swims = w, .marks = true, .span = span}));
    return o;
}
/// Where the material has a point `t` seconds on: the same sum as in the two of them (src/godot/relay_art_shoal.gdshader, SWIMS in relay-cli's art_grown.py).
V3 shoal_point(const RSwims *w, V3 p, float place, float which, float own, float wing, double t) {
    const float s = place * REACH, q = (float)(w->beat * (0.85 + 0.3 * (double)own) * t) + which * 7.f, long_ = (float)w->long_, r = mostf(sqrtf(X(p) * X(p) + Y(p) * Y(p)), 1e-4f); const bool round_ = w->around != 0.;
    const V3 side = w->up ? v3(0.f, 0.f, 1.f) : round_ ? v3(X(p) / r, Y(p) / r, 0.f) : v3(1.f, 0.f, 0.f), ahead = round_ ? v3(-Y(p) / r, X(p) / r, 0.f) : v3(0.f, -1.f, 0.f);
    const float near = mostf(0.3f - s, 0.f) / 0.3f, far = powf(mostf(s - 0.3f, 0.f) / 0.7f, 1.6f), mid = (float)w->out.c[1], out = mid + ((float)w->out.c[0] - mid) * near * near + ((float)w->out.c[2] - mid) * leastf(far, 1.5f);
    V3 o = add(p, mul(side, out * sinf(FTAU * ((float)w->waves * s - q))));
    o = add(o, v3(0.f, 0.f, (float)w->wing * powf(wing, 1.2f) * sinf(FTAU * (q - (float)w->waves * s - 0.12f * wing))));
    // Each wanders a little about its place, no two alike.
    const float a = FTAU * which, x = (float)t * (0.5f + 0.4f * own) / sqrtf(mostf(long_, 0.05f)); const float drift = (float)w->drift;
    o = add(o, add(mul(ahead, drift * sinf(x * 0.9f + a)), v3(0.f, 0.f, 0.45f * drift * sinf(x * 0.7f + a * 3.f))));
    const float turn = (float)(w->around * t), c = cosf(turn), n = sinf(turn);
    return v3(X(o) * c - Y(o) * n, X(o) * n + Y(o) * c, Z(o));
}
