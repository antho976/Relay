// The bodies: rings along the middle line, and what stands on them.
#include "serpent/work.h"

SerpentMade serpent_made(Mem *m, const RSerpent *r) {
    const SerpentKind *k = serpent_kind(r->kind);
    if (!k) give_up("a serpent of no kind");
    SerpentMade o = {.of = r, .kind = k, .line = serpent_line(m, r->line, v3((float)r->up.c[0], (float)r->up.c[1], (float)r->up.c[2]), 160), .thick = (float)r->thick * .5f};
    o.trunk = o.line.long_;
    if (k->form != SERPENT_SNAKE) return o;
    // A head is never more than a third of it, and lies straight however its neck comes.
    o.head = leastf((float)r->thick * k->head * (float)r->head, o.line.long_ * .33f);
    o.trunk = o.line.long_ - o.head;
    o.neck = serpent_on(&o.line, o.trunk);
    const SerpentAt nose = serpent_on(&o.line, o.line.long_);
    o.neck.way = unit(sub(nose.at, o.neck.at));
    o.neck.up = unit(sub(o.neck.up, mul(o.neck.way, dot(o.neck.up, o.neck.way))));
    o.neck.side = cross(o.neck.up, o.neck.way);
    o.ball = k->eye[2] * o.head;
    for (int i = 0; i < 2; i++) {
        const float phi = k->eye[1] * PIf / 2.f, a = i ? PIf - phi : phi, e = .06f; const V3 at = snake_out(&o, k->eye[0], a, false);
        // Looked for round the socket, not in it: which way the cheek faces there.
        const V3 x = sub(snake_out(&o, k->eye[0] + e, a, false), snake_out(&o, k->eye[0] - e, a, false)), y = sub(snake_out(&o, k->eye[0], a + .25f, false), snake_out(&o, k->eye[0], a - .25f, false));
        V3 n = unit(cross(x, y));
        if (dot(n, o.neck.side) * (i ? -1.f : 1.f) < 0.f) n = mul(n, -1.f);
        o.looks[i] = unit(add(add(mul(n, .55f), mul(o.neck.side, i ? -.75f : .75f)), mul(o.neck.way, .22f)));
        o.eye[i] = add(at, mul(o.looks[i], -o.ball * .22f));
    }
    return o;
}
float serpent_thick(const SerpentMade *s, float far) {
    const float t = withinf(far / mostf(s->trunk, 1e-9f), 0.f, 1.f);
    if (s->kind->form == SERPENT_ROW) {
        const D2s *p = &s->of->radii;
        if (!p->n) return s->thick;
        size_t i = 0;
        while (i + 1 < p->n && p->p[i + 1].c[0] < (double)t) i++;
        if (i + 1 >= p->n) return (float)p->p[p->n - 1].c[1];
        const double w = p->p[i + 1].c[0] - p->p[i].c[0];
        return (float)(p->p[i].c[1] + (p->p[i + 1].c[1] - p->p[i].c[1]) * within(((double)t - p->p[i].c[0]) / most(w, 1e-9), 0., 1.));
    }
    if (s->kind->form == SERPENT_SLIME) return s->thick;
    return s->thick * serpent_stops(s->kind->body, t);
}
Section serpent_section(const SerpentMade *s, float far) {
    const float r = serpent_thick(s, far);
    switch (s->kind->form) {
        case SERPENT_SNAKE: return (Section){r * 1.03f, r * .97f, r * s->kind->flat};
        case SERPENT_TENTACLE: return (Section){r * 1.02f, r, r * .88f};
        case SERPENT_WORM: return (Section){r * 1.04f, r * .98f, r * s->kind->flat};
        case SERPENT_MAW: return (Section){r, r, r * s->kind->flat};
        case SERPENT_SLIME: case SERPENT_ROW: default: return (Section){r, r, r};
    }
}
static float curved(float c, float box) { return c < 0.f ? -powf(-c, 2.f / box) : powf(c, 2.f / box); }
V3 serpent_place(const SerpentMade *s, float far, float round) {
    const Section c = serpent_section(s, far); const SerpentAt f = far >= s->trunk && s->head > 0.f ? s->neck : serpent_on(&s->line, far); const float x = sinf(round), z = cosf(round), box = z < 0.f && s->kind->flat < 1.f ? 2.35f : 2.f;
    return serpent_across(&f, c.half * curved(x, box), (z > 0.f ? c.top : c.under) * curved(z, box));
}

// ---- a sandworm: plates that lie one over the next, and a rim of lobes that opens
enum { PLATES = 24, LOBES = 6 };
static float plated(float far, float long_) {
    const float x = far / long_ * 24.f, f = x - floorf(x);
    return 1.f + .055f * (1.f - f) * serpent_eased(f / .12f) - .035f * f;
}
static float lobe(float round) { const float c = fabsf(cosf(round * 3.f)); return powf(c, .6f); }
/// The rim and the gullet: how far along beside the end of the line and how wide, both in half thicknesses.
static const float GULLET[][2] = {{0.f, 1.f}, {.16f, .97f}, {.24f, .90f}, {.20f, .80f}, {.05f, .74f}, {-.25f, .68f}, {-.65f, .60f}, {-1.1f, .50f}, {-1.6f, .38f}, {-2.1f, .24f}};
static V3 maw_place(const SerpentMade *s, float along, float wide_, float round) {
    const SerpentAt f = serpent_on(&s->line, s->line.long_); const float r = s->thick, lob = mostf(along + .05f, 0.f) * (.35f + 1.25f * lobe(round));
    const float far = along > 0.f ? lob : along;
    const V3 mid = far < 0.f ? serpent_on(&s->line, s->line.long_ + far * r).at : add(f.at, mul(f.way, far * r));
    const SerpentAt g = {mid, f.way, f.up, f.side};
    return serpent_across(&g, sinf(round) * wide_ * r, cosf(round) * wide_ * r * (cosf(round) < 0.f ? .96f : 1.f));
}

/// How many go round it and along it, for so many triangles.
static void counted(const SerpentMade *s, float tris, size_t least_, size_t *round_, size_t *along) {
    const float ratio = s->trunk / mostf(2.f * PIf * s->thick * .75f, 1e-9f), both = tris * .5f, wish = sqrtf(both / mostf(ratio, .2f)) * 1.35f;
    size_t n = (size_t)withinf(roundf(wish / 2.f) * 2.f, 8.f, 40.f), k = (size_t)mostf(both / (float)n, 2.f);
    if (k < least_) { k = least_; n = (size_t)withinf(roundf(both / (float)k / 2.f) * 2.f, 6.f, 40.f); }
    *round_ = n; *along = k;
}
static uint32_t ring(SnakeSoup *o, const SerpentMade *s, float far, size_t n, float wider) {
    const uint32_t now = (uint32_t)o->pts.n; const SerpentAt f = serpent_on(&s->line, far);
    for (size_t i = 0; i < n; i++) { const V3 p = serpent_place(s, far, 2.f * PIf * (float)i / (float)n); snake_point(o, add(f.at, mul(sub(p, f.at), wider))); }
    return now;
}
static float tail_dense(const void *of, float t) { const SerpentMade *s = of; return 1.f + (s->kind->form == SERPENT_ROW ? 0.f : 1.6f * serpent_step(.05f, 0.f, t)) + (s->head > 0.f ? 2.6f * serpent_step(.955f, 1.f, t) : s->kind->form == SERPENT_ROW ? 0.f : 1.8f * serpent_step(.94f, 1.f, t)); }
static float gravel(float round, float up, uint32_t seed) {
    float o = 0.f;
    for (int i = 0; i < 5; i++) o += sinf(round * (float)(2 + i) + 6.3f * hashed((uint32_t)i, 1, seed)) * sinf(up * (3.f + 1.7f * (float)i) + 6.3f * hashed((uint32_t)i, 2, seed)) / (1.4f + (float)i);
    return o;
}
/// A slime's outline: how high, and how far out, of its whole.
static const float DOME[][2] = {{0.f, 1.01f}, {.018f, 1.045f}, {.05f, 1.05f}, {.10f, 1.03f}, {.18f, 1.005f}, {.28f, .99f}, {.40f, .965f}, {.52f, .92f}, {.64f, .845f}, {.75f, .74f}, {.85f, .595f}, {.93f, .415f}, {.98f, .22f}};
static V3 dome_at(const SerpentMade *s, float up, float out, float round) {
    const SerpentAt f = serpent_on(&s->line, s->line.long_ * up); const float a = gravel(round, up * 2.f, s->of->seed) * .045f, skirt = serpent_step(.16f, 0.f, up), foot = skirt * .035f * sinf(round * 5.f + 6.3f * hashed(4, 4, s->of->seed)) * (1.f + .5f * sinf(round * 3.f + 2.f));
    const float r = s->thick * out * (1.f + a + foot);
    return serpent_across(&f, sinf(round) * r, cosf(round) * r);
}
static void slime(const SerpentMade *s, SnakeSoup *o) {
    const size_t rows = COUNT_OF(DOME), fine = s->of->tris > 2600 ? 2 : 1, n = (size_t)withinf((float)s->of->tris / (float)(rows * fine * 2), 10.f, 80.f); uint32_t was = 0;
    for (size_t k = 0; k + 1 < rows * fine; k++) {
        const size_t i = k / fine; const float t = (float)(k % fine) / (float)fine; const float *z = DOME[i ? i - 1 : 0], *a = DOME[i], *b = DOME[i + 1 < rows ? i + 1 : i], *c = DOME[i + 2 < rows ? i + 2 : rows - 1]; const uint32_t now = (uint32_t)o->pts.n;
        for (size_t j = 0; j < n; j++) snake_point(o, dome_at(s, a[0] + (b[0] - a[0]) * t, a[1] + .5f * t * (b[1] - z[1] + t * (2.f * z[1] - 5.f * a[1] + 4.f * b[1] - c[1] + t * (3.f * (a[1] - b[1]) + c[1] - z[1]))), 2.f * PIf * (float)j / (float)n));
        // Seen from above they go round to the left, and up is ahead: the sides of a dome are those of a body that stands.
        if (k) snake_strip(o, was, now, n, true); else snake_fan(o, snake_point(o, serpent_on(&s->line, 0.f).at), now, n, false);
        was = now;
    }
    snake_fan(o, snake_point(o, dome_at(s, 1.f, 0.f, 0.f)), was, n, true);
}
static void skin(const SerpentMade *s, SnakeSoup *o) {
    size_t n, along; const SerpentKind *k = s->kind; const bool maw = k->form == SERPENT_MAW, bare = k->form == SERPENT_ROW;
    if (k->form == SERPENT_SLIME) { slime(s, o); return; }
    counted(s, (float)s->of->tris * (s->head > 0.f ? .60f : k->form == SERPENT_TENTACLE ? .50f : maw ? .62f : 1.f), maw ? (size_t)PLATES * 4 : (size_t)s->of->bones * 2, &n, &along);
    if (maw) { along = (size_t)PLATES * 4; n = (size_t)withinf(roundf((float)s->of->tris * .62f / (float)(along * 2) / 6.f) * 6.f, 12.f, 48.f); }
    Floats at = {0};
    if (maw) for (size_t i = 0; i <= along; i++) { static const float IN[4] = {.0f, .06f, .14f, .62f}; PUSH(o->m, at, i == along ? 1.f : ((float)(i / 4) + IN[i % 4]) / 24.f); }
    else at = snake_spread(o->m, 0.f, 1.f, along, tail_dense, s);
    uint32_t was = 0;
    for (size_t i = 0; i < at.n; i++) {
        const float far = at.p[i] * s->trunk; const uint32_t now = ring(o, s, far, n, maw && i + 1 < at.n ? plated(far + 1e-5f * s->trunk, s->trunk) : 1.f);
        if (i) snake_strip(o, was, now, n, true);
        else { const SerpentAt f = serpent_on(&s->line, 0.f); snake_fan(o, snake_point(o, sub(f.at, mul(f.way, bare || k->form == SERPENT_TENTACLE ? 0.f : serpent_thick(s, 0.f) * .55f))), now, n, false); }
        was = now;
    }
    if (s->head > 0.f) { snake_skin(s, o, was, n); return; }
    if (maw) {
        // Out over the rim: the rest of the way in is the mouth's.
        for (size_t i = 1; i < 3; i++) { const uint32_t now = (uint32_t)o->pts.n; for (size_t j = 0; j < n; j++) snake_point(o, maw_place(s, GULLET[i][0], GULLET[i][1], 2.f * PIf * (float)j / (float)n)); snake_strip(o, was, now, n, true); was = now; }
        return;
    }
    const SerpentAt f = serpent_on(&s->line, s->line.long_);
    snake_fan(o, snake_point(o, add(f.at, mul(f.way, bare ? 0.f : serpent_thick(s, s->trunk) * .55f))), was, n, true);
}
static size_t maw_round(const SerpentMade *s) { return (size_t)withinf(roundf((float)s->of->tris * .62f / (float)(PLATES * 8) / 6.f) * 6.f, 12.f, 48.f); }
static void gullet(const SerpentMade *s, SnakeSoup *o) {
    const size_t n = maw_round(s); uint32_t was = 0;
    for (size_t i = 2; i < COUNT_OF(GULLET); i++) {
        const uint32_t now = (uint32_t)o->pts.n;
        for (size_t j = 0; j < n; j++) snake_point(o, maw_place(s, GULLET[i][0], GULLET[i][1], 2.f * PIf * (float)j / (float)n));
        if (i > 2) snake_strip(o, was, now, n, true);
        was = now;
    }
    snake_fan(o, snake_point(o, maw_place(s, -2.3f, 0.f, 0.f)), was, n, true);
}
static void maw_teeth(const SerpentMade *s, SnakeSoup *o) {
    // Rings of them down the gullet, those of the first the longest, each leant in and back so that nothing gets out again.
    static const float AT_[5][3] = {{.10f, .775f, .30f}, {-.18f, .695f, .25f}, {-.52f, .63f, .21f}, {-.92f, .545f, .17f}, {-1.38f, .435f, .13f}};
    const SerpentAt f = serpent_on(&s->line, s->line.long_);
    for (int k = 0; k < 5; k++) {
        const int many = 24 - 2 * k;
        for (int i = 0; i < many; i++) {
            const float a = 2.f * PIf * ((float)i + .5f * (float)(k % 2) + .3f * (hashed((uint32_t)i, (uint32_t)k, s->of->seed) - .5f)) / (float)many; const V3 at = maw_place(s, AT_[k][0], AT_[k][1], a), out = add(mul(f.side, sinf(a)), mul(f.up, cosf(a)));
            const float long_ = AT_[k][2] * s->thick * (.72f + .5f * hashed((uint32_t)i, (uint32_t)k + 9, s->of->seed));
            snake_spike(o, add(at, mul(out, long_ * .10f)), add(mul(out, -.90f), mul(f.way, .42f)), mul(f.way, -.55f), long_, long_ * .14f, 6, 4);
        }
    }
}
// ---- suckers
SerpentCups serpent_cups(Mem *m, const SerpentMade *s) {
    SerpentCups o = {0}; const uint32_t rows = s->of->suckers; float far = s->trunk * .045f; const float apart = rows > 1 ? .46f : 0.f;
    if (s->kind->form != SERPENT_TENTACLE || !rows) return o;
    for (uint32_t i = 0; i < 90 && far < s->trunk * .972f; i++) {
        const float r = serpent_thick(s, far), wide_ = r * (rows > 1 ? .345f : .50f); const uint32_t k = i % rows;
        const float a = PIf + (rows > 1 ? ((float)k / (float)(rows - 1) * 2.f - 1.f) * apart * (rows > 2 ? 1.5f : 1.f) : 0.f); const V3 at = serpent_place(s, far, a); const SerpentAt f = serpent_on(&s->line, far); V3 out = sub(at, f.at);
        out = unit(sub(out, mul(f.way, dot(out, f.way))));
        PUSH(m, o, ((SerpentCup){add(at, mul(out, wide_ * .16f)), wide_, out}));
        far += r * (rows > 1 ? .80f / (float)rows * 1.12f : 1.12f);
    }
    return o;
}
static void suckers(const SerpentMade *s, SnakeSoup *o) {
    const SerpentCups all = serpent_cups(o->m, s);
    // Out of the flesh on a short stalk, over a thick rim, down into the cup.
    static const float CUP[][2] = {{.70f, -.62f}, {.74f, -.30f}, {.94f, -.08f}, {1.f, .06f}, {.90f, .16f}, {.72f, .10f}, {.56f, -.08f}, {.26f, -.20f}};
    const float less = withinf(sqrtf((float)s->of->tris / (float)s->kind->tris), .5f, 1.f);                  // fewer told, coarser cups too
    for (size_t i = 0; i < all.n; i++) {
        const SerpentCup *c = &all.p[i]; const V3 x = unit(cross(c->out, fabsf(c->out.c[2]) < .8f ? v3(0.f, 0.f, 1.f) : v3(1.f, 0.f, 0.f))), y = cross(x, c->out); uint32_t was = 0;
        const size_t sides = (size_t)mostf(roundf((c->r > s->thick * .16f ? 12.f : c->r > s->thick * .07f ? 9.f : 6.f) * less), 5.f), rows = c->r > s->thick * .10f * (less < .9f ? 1.8f : 1.f) ? COUNT_OF(CUP) : 6;
        for (size_t k = 0; k < rows; k++) {
            const uint32_t now = (uint32_t)o->pts.n;
            for (size_t j = 0; j < sides; j++) { const float a = 2.f * PIf * (float)j / (float)sides; snake_point(o, add(add(c->at, mul(c->out, CUP[k][1] * c->r)), add(mul(x, cosf(a) * CUP[k][0] * c->r), mul(y, sinf(a) * CUP[k][0] * c->r)))); }
            if (k) snake_strip(o, was, now, sides, true); else snake_fan(o, snake_point(o, add(c->at, mul(c->out, -.7f * c->r))), now, sides, false);
            was = now;
        }
        snake_fan(o, snake_point(o, add(c->at, mul(c->out, -.24f * c->r))), was, sides, true);
    }
}
static void rattle(const SerpentMade *s, SnakeSoup *o) {
    // Hollow rings of horn, each loose in the one before, taller than they are wide.
    const int many = (int)withinf(roundf(8.f * (float)s->of->rattle), 2.f, 24.f); const SerpentAt f = serpent_on(&s->line, 0.f); const float r = serpent_thick(s, 0.f);
    for (int i = 0; i < many; i++) {
        const float at = -r * (.10f + 1.02f * (float)i), big = r * (1.12f - .035f * (float)i) * (i + 1 == many ? .62f : 1.f); uint32_t was = 0;
        static const float SHAPE[][2] = {{-1.05f, .30f}, {-.92f, .62f}, {-.62f, .80f}, {-.42f, .70f}, {-.22f, .98f}, {.12f, 1.06f}, {.40f, .86f}, {.55f, .50f}};
        for (size_t k = 0; k < COUNT_OF(SHAPE); k++) {
            const uint32_t now = (uint32_t)o->pts.n; const SerpentAt g = {add(f.at, mul(f.way, at + SHAPE[k][0] * r * .92f)), f.way, f.up, f.side};
            for (int j = 0; j < 10; j++) { const float a = 2.f * PIf * (float)j / 10.f; snake_point(o, serpent_across(&g, sinf(a) * SHAPE[k][1] * big * .66f, cosf(a) * SHAPE[k][1] * big * 1.10f)); }
            if (k) snake_strip(o, was, now, 10, true); else snake_fan(o, snake_point(o, add(g.at, mul(f.way, -r * .06f))), now, 10, false);
            was = now;
        }
        snake_fan(o, snake_point(o, add(f.at, mul(f.way, at + r * .56f))), was, 10, true);
    }
}
static void core(const SerpentMade *s, SnakeSoup *o) {
    // What floats in it: a kernel, and bubbles that rose to different heights.
    const SerpentAt f = serpent_on(&s->line, s->line.long_ * .40f);
    snake_ball(o, serpent_across(&f, s->thick * .06f, s->thick * .05f), f.way, v3(s->thick * .24f, s->thick * .22f, s->thick * .20f), 24, 14);
    for (int i = 0; i < 9; i++) {
        const float a = 2.4f * (float)i, out = s->thick * (.25f + .38f * hashed((uint32_t)i, 3, s->of->seed)), up = .16f + .55f * hashed((uint32_t)i, 5, s->of->seed), r = s->thick * (.022f + .035f * hashed((uint32_t)i, 6, s->of->seed)); const SerpentAt g = serpent_on(&s->line, s->line.long_ * up);
        snake_ball(o, serpent_across(&g, sinf(a) * out, cosf(a) * out), f.way, v3(r, r, r), 10, 6);
    }
}

// ---- which are of what
const char *serpent_stuff(const RSerpent *r, uint32_t piece) {
    const SerpentKind *k = serpent_kind(r->kind);
    if (!k) return NULL;
    const bool snake = k->form == SERPENT_SNAKE, maw = k->form == SERPENT_MAW;
    switch (piece) {
        case SERPENT_SKIN: return snake ? "Scales" : k->form == SERPENT_WORM ? "Worm" : maw ? "Hide" : k->form == SERPENT_TENTACLE ? "Tentacle" : k->form == SERPENT_SLIME ? "Slime" : "Skin";
        case SERPENT_EYE: return snake ? "SnakeEye" : NULL;
        case SERPENT_MOUTH: return snake ? "SnakeMouth" : maw ? "Maw" : NULL;
        case SERPENT_TEETH: return maw || (snake && !(k->fang > FOLDS)) ? "Fang" : NULL;
        case SERPENT_JAW_TEETH: return snake ? "Fang" : NULL;
        case SERPENT_FANG_L: case SERPENT_FANG_R: return snake && k->fang > 0.f ? "Fang" : NULL;
        case SERPENT_TONGUE: return snake ? "Tongue" : NULL;
        case SERPENT_SUCKERS: return k->form == SERPENT_TENTACLE && r->suckers ? "Sucker" : NULL;
        case SERPENT_RATTLE: return snake && r->rattle > 0. ? "Rattle" : NULL;
        case SERPENT_CORE: return k->form == SERPENT_SLIME ? "SlimeCore" : NULL;
        default: return NULL;
    }
}
const char *serpent_mesh(Mem *m, const RSerpent *r, uint32_t piece, Mesh *out) {
    if (!serpent_kind(r->kind)) return "there is no serpent of that kind";
    if (!serpent_stuff(r, piece)) return "there is nothing of it in that stuff";
    Mem own;
    mem_open(&own);
    const SerpentMade s = serpent_made(&own, r); SnakeSoup o = {.m = &own}; const bool maw = s.kind->form == SERPENT_MAW;
    switch (piece) {
        case SERPENT_SKIN: skin(&s, &o); break;
        case SERPENT_EYE: for (int i = 0; i < 2; i++) snake_ball(&o, s.eye[i], s.looks[i], v3(s.ball, s.ball, s.ball), r->tris < 6000 ? 10 : 16, r->tris < 6000 ? 6 : 10); break;
        case SERPENT_MOUTH: if (maw) gullet(&s, &o); else snake_mouth(&s, &o); break;
        case SERPENT_TEETH: if (maw) maw_teeth(&s, &o); else snake_teeth(&s, &o, false); break;
        case SERPENT_JAW_TEETH: snake_teeth(&s, &o, true); break;
        case SERPENT_FANG_L: snake_fang(&s, &o, true); break;
        case SERPENT_FANG_R: snake_fang(&s, &o, false); break;
        case SERPENT_TONGUE: snake_tongue(&s, &o); break;
        case SERPENT_SUCKERS: suckers(&s, &o); break;
        case SERPENT_RATTLE: rattle(&s, &o); break;
        default: core(&s, &o); break;
    }
    *out = mesh_of_tris(m, o.pts, o.tris);
    mem_close(&own);
    return out->at.n ? NULL : "there is nothing of it";
}
const RSerpentPiece *serpent_of(const RShape *s) {
    while (s->is == SHAPE_SOLID && s->solid->is == SOLID_MOVED) s = &s->solid->moved.of;
    return s->is == SHAPE_SOLID && s->solid->is == SOLID_MODEL && s->solid->model->is == OP_SERPENT ? &s->solid->model->serpent : NULL;
}
