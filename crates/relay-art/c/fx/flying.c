// What the wind carries: leaves, petals, feathers and flakes of ash as things with a face, lit and shaded as all else in the picture; snow,
// rain and dust as flecks drawn over it. The C of src/fx/flying.rs.
//
// They fill the world, not the picture: so many to a cube of it, the same cubes over and over. Where the camera is only chooses which of
// them are made, so what is seen in one picture of a film is where it should be in the next. Each goes a whole number of cubes in a loop and
// turns a whole number of times, so a loop ends as it began.
#include "fx/in.h"

/// How one kind of thing goes through the air.
typedef struct {
    float falls, unlike;         // metres a second it sinks, and how unlike each other they are in it
    float swings, aside, leans;  // swings a second, how far aside in its own length, and how far over it leans at the end of one
    float tumbles;               // how many of them turn over and over instead
    float stirs;                 // how much an eddy moves it, in metres
    float many;                  // how many there are in a picture's air
    V3 wind;                     // the wind it is in when none is told
} Way;
static Way way_in(uint32_t kind) {
    switch (kind) {
        case FX_PETALS: return (Way){0.7f, 0.35f, 1.05f, 1.8f, 1.f, 0.6f, 0.22f, 170.f, {{0.8f, 0.2f, 0.f}}};
        case FX_FEATHERS: return (Way){0.32f, 0.25f, 0.42f, 0.9f, 0.55f, 0.15f, 0.16f, 40.f, {{0.2f, 0.05f, 0.f}}};
        case FX_ASH: return (Way){0.22f, 0.6f, 0.6f, 2.f, 1.1f, 0.6f, 0.3f, 220.f, {{0.35f, 0.1f, 0.05f}}};
        case FX_SNOW: return (Way){0.95f, 0.35f, 0.5f, 7.f, 0.f, 0.f, 0.12f, 900.f, {{0.45f, 0.1f, 0.f}}};
        case FX_RAIN: return (Way){8.f, 0.1f, 0.f, 0.f, 0.f, 0.f, 0.f, 1100.f, {{0.7f, 0.1f, 0.f}}};
        case FX_DUST: return (Way){0.02f, 1.f, 0.12f, 14.f, 0.f, 0.f, 0.1f, 420.f, {{0.03f, 0.01f, 0.01f}}};
        default: return (Way){0.95f, 0.35f, 0.75f, 1.1f, 1.05f, 0.62f, 0.22f, 120.f, {{1.3f, 0.35f, 0.f}}};
    }
}

/// How far off there is anything of them to see: past what the picture is of, and none smaller than a pixel shows.
static float far_of(const FxAsk *a, const Eye *eye, uint32_t across) {
    float one = eye_pixel(eye, sub(eye->at, eye->back), across);
    return eye->flat ? eye->focus * 1.8f : leastf(eye->focus * 1.9f, a->size / mostf(one * (fx_small(a->kind) ? 0.3f : 2.5f), 1e-9f));
}
/// The cube that is the same over and over: how long a side of it is, and how many of them are in it.
static float cube_of(const FxNow *n, const Way *w, float part, float far, uint32_t *many) {
    const FxAsk *a = n->ask;
    float x = n->eye->half[0], y = n->eye->half[1];
    // How much air there is before the camera.
    float air = n->eye->flat ? 4.f * x * y * far : 4.f * x * y * p3(far) / 3.f, lasts = w->falls * mostf(a->speed, 0.05f) * a->round;
    // It sinks through two of them in a loop or more, so that they need not all go alike; and a cube has a few.
    float much = w->many * part * a->many / mostf(air, 1e-9f);
    float side = mostf(mostf(mostf(leastf(far * 0.6f, lasts / 2.f), far * 0.1f), leastf(cbrtf(3.f / mostf(much, 1e-12f)), far)), a->size * 6.f);
    uint32_t all = to_u32(roundf(much * p3(side)));
    *many = all < 1 ? 1 : all > 6000 ? 6000 : all;
    return side;
}

/// How one of them is laid out over the world: at the corners of a leaning box, no other's leaning so. In the same upright cubes they would
/// stand in rows for all to see. `back` says how many of each of its sides a place is.
typedef struct { V3 by[3], back[3]; } Net;
/// As large as a cube `l` a side, by seven numbers of its own.
static Net net_of(float l, const float u[7]) {
    Turn t = turn_of(TAU_F * u[0]);
    Net o = {.by = {mul(v3(t.c, t.s, 0.7f * (u[3] - 0.5f)), 0.8f + 0.5f * u[1]), mul(v3(-t.s, t.c, 0.7f * (u[4] - 0.5f)), 0.8f + 0.5f * u[2]), v3(0.9f * (u[5] - 0.5f), 0.9f * (u[6] - 0.5f), 1.f)}};
    float k = l / cbrtf(dot(o.by[0], cross(o.by[1], o.by[2]))), all = l * l * l;
    for (int i = 0; i < 3; i++) o.by[i] = mul(o.by[i], k);
    for (int i = 0; i < 3; i++) o.back[i] = mul(cross(o.by[(i + 1) % 3], o.by[(i + 2) % 3]), 1.f / all);
    return o;
}
static V3 net_at(const Net *n, V3 q) {
    V3 o;
    for (int k = 0; k < 3; k++) o.c[k] = n->by[0].c[k] * q.c[0] + n->by[1].c[k] * q.c[1] + n->by[2].c[k] * q.c[2];
    return o;
}
static V3 net_told(const Net *n, V3 p) { return v3(dot(n->back[0], p), dot(n->back[1], p), dot(n->back[2], p)); }

/// Five eddies, the same from cube to cube and after a loop: which way each pushes, how often it goes round, and where it begins.
typedef struct { V3 m, to; float turn, from; } Eddy;
static void eddies_of(uint32_t seed, float times_, Eddy out[5]) {
    for (uint32_t i = 0; i < 5; i++) {
#define U(k) luck(seed ^ 0x7374, i, k)
        V3 m = v3(roundf(U(0) * 4.99f - 2.5f), roundf(U(1) * 4.99f - 2.5f), roundf(U(2) * 4.99f - 2.5f));
        bool none = m.c[0] == 0.f && m.c[1] == 0.f && m.c[2] == 0.f;
        out[i] = (Eddy){m, unit(cross(none ? v3(0.f, 0.f, 1.f) : m, v3(U(4) - 0.5f, U(5) - 0.5f, U(6) - 0.3f))), mostf(roundf(times_ * (1.f + 1.5f * U(7))), 1.f) * (U(8) < 0.5f ? 1.f : -1.f), U(9)};
#undef U
    }
}
static V3 stir(const Eddy e[5], V3 p, float phase) {
    V3 out = NOUGHT;
    for (int i = 0; i < 5; i++) out = add(out, mul(e[i].to, sinf(TAU_F * (dot(e[i].m, p) + phase * e[i].turn + e[i].from)) * 0.55f));
    return out;
}

/// One of them, as it is at each moment: how fast in metres a second, how it lies (along it, across it, and out of its face), and which it
/// is, for more numbers of its own.
typedef struct { V3 at, speed, lies[3]; float size; uint32_t own; } One;
LIST(One, Ones);
typedef struct { const FxAsk *a; const Way *w; const Eddy *eddy; Net net; V3 first, goes; float size, swing, yaw, yaws, over, lie, u18, u19, u20; bool tumbles; } Flight;
/// As it is at a part of its loop, in the cube it is in at the middle of the picture, from that cube's corner.
static V3 flight_at(const Flight *f, float ph, V3 lies[3]) {
    const FxAsk *a = f->a;
    const Way *w = f->w;
    V3 p = v3(f->first.c[0] + f->goes.c[0] * ph, f->first.c[1] + f->goes.c[1] * ph, f->first.c[2] + f->goes.c[2] * ph), g = stir(f->eddy, p, ph);
    float th = TAU_F * (f->swing * ph + f->u18), k = f->tumbles ? 0.35f : 1.f;
    Turn y = turn_of(f->yaw + TAU_F * f->yaws * ph);
    V3 ahead = v3(y.c, y.s, 0.f), side = v3(-y.s, y.c, 0.f);
    // Out and up at the end of each swing, down through its middle.
    V3 q = add(net_at(&f->net, p), mul(g, w->stirs * a->wild));
    q = add(q, mul(side, sinf(th) * w->aside * f->size * k * leastf(a->wild, 1.6f)));
    q.c[2] += cosf(2.f * th) * -0.16f * w->aside * f->size * k;
    Turn t = turn_of(f->tumbles ? TAU_F * (f->over * ph + f->u19) : sinf(th) * w->leans * (0.6f + 0.7f * f->u20) + f->lie);
    Turn n = turn_of(f->lie * 0.8f + (f->tumbles ? 0.25f * sinf(th) : 0.22f * cosf(th + 0.9f)));
    // Along it, nose up or down; then over about that.
    V3 up = v3(-ahead.c[0] * n.s, -ahead.c[1] * n.s, n.c);
    lies[0] = v3(ahead.c[0] * n.c, ahead.c[1] * n.c, n.s);
    lies[1] = add(mul(side, t.c), mul(up, t.s));
    lies[2] = add(mul(up, t.c), mul(side, -t.s));
    return q;
}
/// Those as far as `far`, `part` of as many as the kind has, as they are at each of `m` times from the picture's middle; `from_own` is the
/// number of the first.
static void layer(Mem *mem, const FxNow *n, const float *offs, size_t m, float far, float part, uint32_t from_own, Ones *out) {
    const FxAsk *a = n->ask;
    const Eye *eye = n->eye;
    Way w = way_in(a->kind);
    uint32_t many;
    float l = cube_of(n, &w, part, far, &many), round_ = a->round;
    V3 wind = a->told ? a->wind : w.wind, corners[8], c = NOUGHT;
    // The room it is in when it has a place: so far round it. Else the box of the world that the camera looks into.
    if (a->has_at) c = AT(mid_of(n)->at, 0);
    for (int i = 0; i < 8; i++) {
        if (a->has_at) { for (int k = 0; k < 3; k++) corners[i].c[k] = c.c[k] + (i >> k & 1 ? a->wide : -a->wide); continue; }
        float z = far * (i < 4 ? 0.02f : 1.f), k = eye->flat ? 1.f : z;
        corners[i] = add(add(eye->at, mul(eye->back, -z)), add(mul(eye->right, eye->half[0] * k * (i & 1 ? 1.08f : -1.08f)), mul(eye->up, eye->half[1] * k * (i & 2 ? 1.08f : -1.08f))));
    }
    if (a->many <= 0.f) return;
    Mem own;
    mem_open(&own);
    Ones each = {0};
    SIZED(&own, each, m);
    Eddy eddy[5];
    eddies_of(a->seed, 0.25f * round_ * a->speed, eddy);
    for (uint32_t i = from_own; i < from_own + many; i++) {
#define U(k) luck(a->seed ^ 0x666c7969, i, k)
        Flight f = {.a = a, .w = &w, .eddy = eddy, .net = net_of(l, (float[7]){U(22), U(23), U(24), U(25), U(26), U(27), U(28)})};
        V3 low = FAR_UP, high = FAR_DOWN, v;
        for (int e = 0; e < 8; e++) { V3 q = net_told(&f.net, corners[e]); low = lower(low, q); high = upper(high, q); }
        int32_t from[3], to[3];
        for (int k = 0; k < 3; k++) { from[k] = to_i32(floorf(low.c[k])); to[k] = to_i32(floorf(high.c[k])); }
        // Whole cubes in a loop, each way.
        float mine = 1.f + w.unlike * (2.f * U(3) - 1.f);
        for (uint32_t k = 0; k < 3; k++) v.c[k] = (wind.c[k] * (0.75f + 0.5f * U(4 + k)) - (k == 2 ? w.falls * mine : 0.f)) * a->speed * round_;
        v = net_told(&f.net, v);
        for (uint32_t k = 0; k < 3; k++) { f.goes.c[k] = roundf(v.c[k] + (U(7 + k) - 0.5f) * 0.8f); f.first.c[k] = U(k); }
        if (w.falls > 0.1f && net_at(&f.net, f.goes).c[2] >= 0.f) f.goes.c[2] -= 1.f;
        f.size = a->size * (0.6f + 0.75f * powf(U(10), 1.5f));
        f.swing = mostf(roundf(w.swings * a->speed * round_ * (0.7f + 0.6f * U(11))), w.swings > 0.f ? 1.f : 0.f);
        f.tumbles = U(12) < w.tumbles;
        f.yaw = TAU_F * U(13);
        f.yaws = roundf((U(14) - 0.5f) * round_ * 0.5f * a->speed);
        f.over = mostf(roundf(round_ * a->speed * (0.8f + 1.1f * U(15))), 1.f) * (U(16) < 0.5f ? 1.f : -1.f);
        f.lie = (U(17) - 0.5f) * 0.7f;
        f.u18 = U(18);
        f.u19 = U(19);
        f.u20 = U(20);
        V3 lies[3], mid = flight_at(&f, fx_phase(n), lies), home = net_told(&f.net, mid);
        home = net_at(&f.net, v3(floorf(home.c[0]), floorf(home.c[1]), floorf(home.c[2])));
        V3 next = flight_at(&f, fx_phase(n) + 1e-3f / round_, lies), speed = mul(sub(next, mid), 1e3f);
        for (size_t e = 0; e < m; e++) {
            One *o = &AT(each, e);
            *o = (One){.speed = speed, .size = f.size, .own = i};
            o->at = flight_at(&f, fx_phase(n) + offs[e] / round_, o->lies);
        }
        float reach = f.size * 1.2f, u21 = U(21);
        // Counted in 64 bits: `to` may be the last number there is.
        for (int64_t z = from[2]; z <= to[2]; z++) for (int64_t y = from[1]; y <= to[1]; y++) for (int64_t x = from[0]; x <= to[0]; x++) {
            V3 corner = net_at(&f.net, v3((float)x, (float)y, (float)z)), p = add(sub(mid, home), corner), q = sub(p, eye->at);
            float deep = -dot(q, eye->back), k = eye->flat ? 1.f : deep;
            // Not in the lens, nor so large in the picture that there is nothing else.
            if (deep < mostf(f.size * 6.f, far * (a->kind == FX_RAIN ? 0.13f : 0.05f)) || deep > far) continue;
            if (fabsf(dot(q, eye->right)) > eye->half[0] * k + reach || fabsf(dot(q, eye->up)) > eye->half[1] * k + reach) continue;
            if (a->has_at && len(sub(p, c)) > a->wide * (0.75f + 0.25f * u21)) continue;
            for (size_t e = 0; e < m; e++) {
                One o = AT(each, e);
                o.at = add(sub(o.at, home), corner);
                PUSH(mem, out[e], o);
            }
        }
#undef U
    }
    mem_close(&own);
}
#define NEAR_LENS 0.16f          // how many more of them there are near the lens, beside all there are
/// All of them that are before the camera at the middle of the picture, or round its place where it has one.
static Ones *some(Mem *mem, const FxNow *n, const float *offs, size_t m) {
    float far = mostf(far_of(n->ask, n->eye, n->across), 1e-3f);
    Ones *out = one_of(mem, (m ? m : 1) * sizeof *out);
    layer(mem, n, offs, m, far, 1.f, 0, out);
    // Air alike all through would have next to none by the lens: there are more of them near it, large and soft. Not of rain: a drop at the
    // lens is a smear over what is behind it.
    if (!n->ask->has_at && !n->eye->flat && n->ask->kind != FX_RAIN) layer(mem, n, offs, m, far * 0.36f, NEAR_LENS, 1 << 16, out);
    return out;
}

// ---- what they look like
/// A face of one, laid out flat: along it (0 at its stem, 1 at its tip) and across it, how far each place is from its middle rib toward its
/// edge; its triangles.
typedef struct { Mem *mem; V2s at; Floats out; Tris tris; } Cut;
/// By what a shape goes: numbers of its own.
typedef struct { float a[9]; bool near; } Form;
typedef float (*Half)(const Form *f, float s, float side);
typedef float (*Rim)(const Form *f, float th);
static void put(Cut *c, float x, float y, float out) { PUSH(c->mem, c->at, (V2){{x, y}}); PUSH(c->mem, c->out, out); }
static void tri(Cut *c, uint32_t a, uint32_t b, uint32_t d) { PUSH(c->mem, c->tris, (Tri){{a, b, d}}); }
/// Strips across, as wide as `half` says at each of `n` places along, `across` faces from side to side.
static void strips(Cut *c, uint32_t n, uint32_t across, Half half, const Form *f) {
    for (uint32_t i = 0; i <= n; i++) for (uint32_t j = 0; j <= across; j++) {
        float s = (float)i / (float)n, y = (float)j / (float)across * 2.f - 1.f;
        put(c, s, y * half(f, s, signum(y)), fabsf(y));
    }
    for (uint32_t i = 0, w = across + 1; i < n; i++) for (uint32_t j = 0; j < across; j++) {
        uint32_t a = i * w + j;
        tri(c, a, a + w, a + w + 1);
        tri(c, a, a + w + 1, a + 1);
    }
}
/// A star of lobes, as a maple's: its outline by how far it is from its middle each way round.
static void star_of_lobes(Cut *c, uint32_t n, float middle, Rim edge, const Form *f) {
    put(c, middle, 0.f, 0.f);
    for (uint32_t ring = 0; ring < 2; ring++) for (uint32_t i = 0; i < n; i++) {
        float th = TAU_F * (float)i / (float)n, k = ring ? 1.f : 0.5f, r = edge(f, th) * k;
        put(c, middle - r * cosf(th), 0.f + r * sinf(th), k);
        uint32_t a = 1 + ring * n + i, b = 1 + ring * n + (i + 1) % n;
        if (!ring) tri(c, 0, b, a);
        else { tri(c, a - n, b - n, b); tri(c, a - n, b, a); }
    }
}
static void stem(Cut *c, float long_, float thick) {
    uint32_t a = (uint32_t)c->at.n;
    for (int i = 0; i <= 3; i++) {
        float s = 0.03f - long_ * (float)i / 3.f;
        put(c, s, -thick, 0.f);
        put(c, s, thick, 0.f);
    }
    for (uint32_t i = 0; i < 3; i++) { uint32_t b = a + i * 2; tri(c, b, b + 1, b + 3); tri(c, b, b + 3, b + 2); }
}
/// How far a maple's edge is from where its ribs meet, `th` from its stem round.
static float maple(const Form *f, float th) {
    // Where its five lobes point, how long each is, how wide.
    static const float lobes[5][3] = {{PI_F, 0.60f, 0.36f}, {2.16f, 0.53f, 0.33f}, {4.12f, 0.53f, 0.33f}, {1.20f, 0.35f, 0.30f}, {5.08f, 0.35f, 0.30f}};
    float r = 0.2f;
    for (int i = 0; i < 5; i++) {
        float d = fabsf(th - lobes[i][0]) / lobes[i][2];
        if (!(d < 1.6f)) continue;
        // A point, with a tooth on either side of it.
        float tooth = 0.14f * (1.f - leastf(fabsf(d - 0.62f) / 0.2f, 1.f));
        r = mostf(r, lobes[i][1] * mostf(mostf(1.f - d * 0.92f, 0.f) + tooth, 0.24f * (1.6f - d)));
    }
    return r * f->a[0];
}
static float flake(const Form *f, float th) { return f->a[whole_of(roundf(th / TAU_F * 9.f)) % 9]; }
static float petal(const Form *f, float s, float side) { (void)side; return f->a[0] * (0.16f + 0.84f * step(0.f, 0.62f, s)) * sqrtf(mostf(1.f - p2(mostf(s - 0.55f, 0.f) / 0.45f) * 0.72f, 0.f)); }
static float feather(const Form *f, float s, float side) {
    float wide_ = f->a[0], lean = f->a[1], part = 0.f;
    float vane = step(0.1f, 0.24f, s) * powf(mostf(1.f - powf(mostf(s - 0.45f, 0.f) / 0.55f, 2.6f), 0.f), 0.6f);
    // One side of it narrower, here and there parted, loose and downy at its foot.
    for (int i = 2; i < 5; i++) part = mostf(part, 0.45f * mostf(1.f - fabsf((s - f->a[i]) / 0.02f), 0.f));
    float down = 0.3f * (1.f - step(0.15f, 0.4f, s)) * (sinf(s * 160.f + side * 40.f) * 0.5f + 0.5f);
    return 0.006f * (1.f - s) + wide_ * vane * (side < 0.f ? 1.f - 0.6f * lean : 1.f) * (1.f - part - down * vane);
}
/// Lobed all along, as an oak's.
static float oak(const Form *f, float s, float side) { return f->a[0] * powf(leastf(s * 1.06f, 1.f), 0.75f) * sqrtf(mostf(1.f - p5(s), 0.f)) * 1.25f * (0.72f + 0.28f * sinf(s * 26.f + side * 0.6f)); }
static float beech(const Form *f, float s, float side) { (void)side; return f->a[0] * mostf(sinf(PI_F * powf(s, f->a[1])), 0.f) * (f->near ? 1.f + 0.05f * sinf(s * 90.f) : 1.f); }
/// What one of a kind is cut like, by its own number.
static Cut cut_of(Mem *mem, uint32_t kind, uint32_t own, bool near) {
#define U(k) luck(0x63757421, own, k)
    Cut c = {.mem = mem};
    Form f = {.near = near};
    if (kind == FX_PETALS) {
        float notch = U(2) < 0.7f ? 0.09f : 0.f;
        f.a[0] = 0.36f + 0.08f * U(1);
        strips(&c, near ? 8 : 5, 4, petal, &f);
        // Cleft at its tip.
        for (size_t i = 0; i < c.at.n; i++) {
            float x = AT(c.at, i).c[0], o = AT(c.out, i);
            AT(c.at, i).c[0] = x - (notch * (1.f - o) * step(0.75f, 1.f, x) + 0.05f * o * step(0.7f, 1.f, x));
        }
    } else if (kind == FX_FEATHERS) {
        f.a[0] = 0.085f + 0.03f * U(1);
        f.a[1] = 0.25f + 0.5f * U(2);
        f.a[2] = 0.35f + 0.2f * U(3);
        f.a[3] = 0.6f + 0.2f * U(4);
        f.a[4] = 0.45f + 0.4f * U(5);
        strips(&c, near ? 44 : 16, 4, feather, &f);
    } else if (kind == FX_ASH) {
        for (uint32_t k = 0; k < 9; k++) f.a[k] = 0.22f + 0.32f * U(10 + k);
        star_of_lobes(&c, 9, 0.5f, flake, &f);
    } else {
        uint32_t which = to_u32(U(1) * 100.f);
        if (which <= 44) {
            f.a[0] = 0.9f + 0.2f * U(4);
            star_of_lobes(&c, near ? 60 : 30, 0.36f, maple, &f);
            stem(&c, 0.42f, 0.011f);
        } else if (which <= 69) {
            f.a[0] = 0.27f + 0.05f * U(2);
            strips(&c, near ? 28 : 14, 4, oak, &f);
            stem(&c, 0.16f, 0.012f);
        } else {
            f.a[0] = 0.25f + 0.1f * U(2);
            f.a[1] = 0.75f + 0.35f * U(3);
            strips(&c, near ? 20 : 10, 4, beech, &f);
            stem(&c, 0.24f, 0.011f);
        }
    }
#undef U
    return c;
}
/// How far out of its flat a place of one is: curled along it, and up or down to its edges.
static float bent(uint32_t kind, uint32_t own, float s, float y) {
#define U(k) luck(0x62656e74, own, k)
#define SIDE(k) (U(k) * 2.f - 1.f)
    switch (kind) {
        case FX_PETALS: return 1.5f * (0.6f + 0.6f * U(1)) * y * y + 0.28f * (0.5f + U(2)) * p2(s - 0.45f) + 0.06f * SIDE(3) * y;
        case FX_FEATHERS: return 0.34f * (0.6f + 0.7f * U(1)) * p2(s - 0.35f) * 1.4f - 1.6f * y * y;
        case FX_ASH: return 0.8f * SIDE(1) * p2(s - 0.5f) + 0.9f * SIDE(2) * y * y + 0.5f * SIDE(3) * y * (s - 0.5f);
        default: return (0.3f + 0.7f * U(1)) * fabsf(y) * 0.4f + 0.5f * SIDE(2) * p2(s - 0.4f) + 0.3f * SIDE(3) * y * (s - 0.4f) + 0.025f * (sinf(s * 11.f + (float)own) + cosf(y * 14.f));
    }
#undef SIDE
#undef U
}
/// Its colour at a place of it.
static V3 color_of(uint32_t kind, const V3 ramp[3], uint32_t own, float s, float out) {
#define U(k) luck(0x636f6c6f, own, k)
    V3 base = mul(lerp(ramp[0], U(1) < 0.5f ? ramp[1] : ramp[2], U(2)), 0.8f + 0.4f * U(3));
    if (kind == FX_PETALS) return lerp(ramp[1], base, 0.25f + 0.75f * step(0.f, 0.45f, s));                                             // deeper where it was held
    if (kind == FX_FEATHERS) return lerp(mul(ramp[2], 1.04f), base, 0.25f + 0.75f * step(0.f, 0.25f, out) * step(0.05f, 0.3f, s));      // its rib is pale, and its foot
    if (kind == FX_ASH) return mul(base, 0.8f + 0.4f * out);
    // Ribs lighter; its edge and tip gone brown.
    V3 c = lerp(lerp(base, ramp[0], 0.3f), base, step(0.f, 0.18f, out));
    return mul(lerp(c, mul(ramp[2], 0.7f), 0.55f * U(4) * step(0.6f, 1.f, out) * step(0.3f, 1.f, s)), 1.f + 0.25f * (1.f - step(0.f, 0.1f, out)));
#undef U
}
LIST(Cut, Cuts);
static uint8_t byte_down(float x) { return (uint8_t)(withinf(x, 0.f, 1.f) * 255.f); }
bool fx_flying_solid(Mem *mem, const FxNow *n, const float *offs, size_t m, FxSolid *out) {
    const FxAsk *a = n->ask;
    *out = (FxSolid){0};
    if (!m) give_up("things in the air at no moment");
    Mem own;
    mem_open(&own);
    const Ones *all = some(&own, n, offs, m), *mid = &all[m / 2];
    size_t many = mid->n;
    Cuts cuts = {0};
    for (size_t i = 0; i < many; i++) { const One *o = &AT(*mid, i); PUSH(&own, cuts, cut_of(&own, a->kind, o->own, pixel_at(n, o->at) < o->size / 34.f)); }
    V3s face = {0}, ways = {0};
    Rgbas tint = {0}, tints = {0};
    for (size_t e = 0; many && e < m; e++) {
        V3s points = {0};
        Tris tris = {0};
        ways.n = tints.n = 0;
        for (size_t i = 0; i < many; i++) {
            const One *o = &AT(all[e], i);
            const Cut *c = &AT(cuts, i);
            uint32_t base = (uint32_t)points.n;
            SIZED(&own, face, c->at.n);
            SIZED(&own, tint, c->at.n);
            FILL(face, NOUGHT);
            for (size_t k = 0; k < c->at.n; k++) {
                float s = AT(c->at, k).c[0], y = AT(c->at, k).c[1];
                PUSH(&own, points, add(o->at, mul(add(add(mul(o->lies[0], s - 0.45f), mul(o->lies[1], y)), mul(o->lies[2], bent(a->kind, o->own, s, y))), o->size)));
                V3 x = color_of(a->kind, a->ramp, o->own, s, AT(c->out, k));
                AT(tint, k) = (Rgba){{byte_down(x.c[0]), byte_down(x.c[1]), byte_down(x.c[2]), 255}};
            }
            for (size_t t = 0; t < c->tris.n; t++) {
                const uint32_t *v = AT(c->tris, t).v;
                V3 p = AT(points, base + v[0]), w = cross(sub(AT(points, base + v[1]), p), sub(AT(points, base + v[2]), p));
                for (int k = 0; k < 3; k++) AT(face, v[k]) = add(AT(face, v[k]), w);
            }
            for (size_t t = 0; t < c->tris.n; t++) {
                const uint32_t *v = AT(c->tris, t).v;
                PUSH(&own, tris, (Tri){{base + v[0], base + v[1], base + v[2]}});
                for (int k = 0; k < 3; k++) { PUSH(&own, ways, unit(AT(face, v[k]))); PUSH(&own, tints, AT(tint, v[k])); }
            }
        }
        Mesh mesh = mesh_of_tris(mem, points, tris);
        mesh_set(mem, &mesh, "normal", BY_CORNER, &(Data){.kind = OF_V3, .v3 = ways});
        mesh_set(mem, &mesh, "color", BY_CORNER, &(Data){.kind = OF_RGBA8, .rgba = tints});
        PUSH(mem, out->meshes, mesh);
    }
    mem_close(&own);
    uint32_t k = a->kind;
    out->rough = k == FX_PETALS ? 0.55f : k == FX_FEATHERS ? 0.6f : k == FX_ASH ? 0.95f : 0.5f;
    out->over = k == FX_PETALS ? 0.45f : k == FX_ASH ? 0.05f : 0.35f;
    out->sheen = k == FX_PETALS ? 0.10f : k == FX_FEATHERS ? 0.25f : 0.f;
    out->tint = true;
    return many > 0;
}

// ---- flecks: small ones, drawn over the picture where they are, at each of its moments: `c` is how much of the light there each gives back
FxMoments fx_flecks(Mem *mem, const FxNow *n) {
    const FxAsk *a = n->ask;
    bool rain = a->kind == FX_RAIN;
    // Snow is white and thick; a drop of rain is a lens, and shows the sky; dust is seen where light is behind it.
    float hides = a->kind == FX_SNOW ? 0.92f : rain ? 0.05f : 0.12f, gives = a->kind == FX_SNOW ? 2.6f : rain ? 0.42f : 5.f;
    FxMoments out = {0};
    Mem own;
    mem_open(&own);
    Floats offs = {0};
    for (size_t k = 0; k < n->moments; k++) PUSH(&own, offs, fx_off(n, k));
    const Ones *all = some(&own, n, offs.p, offs.n);
    for (size_t k = 0; k < n->moments; k++) {
        FxLines lines = {0};
        for (size_t i = 0; i < all[k].n; i++) {
            const One *o = &AT(all[k], i);
            float u = luck(0x666c6563, o->own, 1);
            V3 c;
            for (int j = 0; j < 3; j++) c.c[j] = (a->ramp[0].c[j] + (a->ramp[2].c[j] - a->ramp[0].c[j]) * u) * gives * a->glow;
            // Rain is a streak in every picture: what an eye makes of a thirtieth of a second.
            V3 tail = rain ? mul(o->speed, -0.028f) : NOUGHT;
            PUSH(mem, lines, (FxLine){{o->at, add(o->at, tail)}, {o->size * 0.5f, o->size * (rain ? 0.3f : 0.5f)}, {c, rain ? mul(c, 0.2f) : c}, !rain, hides});
        }
        PUSH(mem, out, lines);
    }
    mem_close(&own);
    return out;
}
float fx_lens(const FxAsk *a, const Eye *eye, uint32_t across) {
    // What is at a third of the way is spread over a thirtieth of the picture's height.
    float near = leastf(far_of(a, eye, across), eye->focus) / 3.f;
    float open = eye->flat ? 0.f : eye->half[1] * near / 60.f / (1.f - near / eye->focus);
    // Thin streaks thrown so far out of focus are rods; near ones of rain are hardly softer than the rest.
    return a->kind == FX_RAIN ? open * 0.04f : open;
}

// ---- for a game
/// How much of a card one covers: the card's side in its length, and where its middle is along it.
static void card(uint32_t kind, float out[2]) { out[0] = kind == FX_LEAVES ? 1.5f : 1.12f; out[1] = kind == FX_LEAVES ? 0.29f : 0.5f; }
static float turn_in(V2 a, V2 b, V2 c) { return (b.c[0] - a.c[0]) * (c.c[1] - a.c[1]) - (b.c[1] - a.c[1]) * (c.c[0] - a.c[0]); }
LIST(Cell4, Fine);
Bytes fx_flying_shapes(Mem *mem, const FxAsk *a, size_t side) {
    enum { FINE = 3 };
    size_t one = side / 4, big = one * FINE;
    float is[2];
    card(a->kind, is);
    Bytes out = {0};
    if (side > 8192) give_up("a picture of leaves without end");
    SIZED(mem, out, one * 4 * one * 4 * 4);
    if (!one) return out;
    for (uint32_t own = 0; own < 16; own++) {
        Mem now;
        mem_open(&now);
        Cut c = cut_of(&now, a->kind, own, true);
        Fine fine = {0};
        SIZED(&now, fine, big * big);
        V3s tint = {0};
        for (size_t i = 0; i < c.at.n; i++) PUSH(&now, tint, color_of(a->kind, a->ramp, own, AT(c.at, i).c[0], AT(c.out, i)));
        for (size_t t = 0; t < c.tris.n; t++) {
            const uint32_t *v = AT(c.tris, t).v;
            V2 p[3];
            for (int i = 0; i < 3; i++) { V2 q = AT(c.at, v[i]); p[i] = (V2){{((q.c[0] - is[1]) / is[0] + 0.5f) * (float)big, (q.c[1] / is[0] + 0.5f) * (float)big}}; }
            float all = turn_in(p[0], p[1], p[2]);
            if (fabsf(all) < 1e-9f) continue;
            size_t from[2], to[2];
            for (int k = 0; k < 2; k++) {
                float lo = leastf(leastf(p[0].c[k], p[1].c[k]), p[2].c[k]), hi = mostf(mostf(p[0].c[k], p[1].c[k]), p[2].c[k]);
                from[k] = whole_of(mostf(floorf(lo), 0.f));
                to[k] = whole_of(mostf(ceilf(hi), 0.f));
                if (to[k] > big - 1) to[k] = big - 1;
            }
            for (size_t y = from[1]; y <= to[1]; y++) for (size_t x = from[0]; x <= to[0]; x++) {
                V2 at = {{(float)x + 0.5f, (float)y + 0.5f}};
                float w[3] = {turn_in(p[1], p[2], at) / all, turn_in(p[2], p[0], at) / all, turn_in(p[0], p[1], at) / all};
                if (!(w[0] >= -1e-4f && w[1] >= -1e-4f && w[2] >= -1e-4f)) continue;
                Cell4 *f = &AT(fine, y * big + x);
                for (int k = 0; k < 3; k++) f->c[k] = w[0] * AT(tint, v[0]).c[k] + w[1] * AT(tint, v[1]).c[k] + w[2] * AT(tint, v[2]).c[k];
                f->c[3] = 1.f;
            }
        }
        // What is not covered has the colour of the whole, so that its edge is not dark when it is made small.
        float sum[4] = {0};
        for (size_t i = 0; i < fine.n; i++) for (int k = 0; k < 4; k++) sum[k] += fine.p[i].c[k];
        for (size_t i = 0; i < one * one; i++) {
            size_t x = i % one, y = i / one;
            float s[4] = {0};
            for (size_t j = 0; j < FINE * FINE; j++) for (int k = 0; k < 4; k++) s[k] += AT(fine, (y * FINE + j / FINE) * big + x * FINE + j % FINE).c[k];
            uint8_t *p = &AT(out, ((own / 4 * one + y) * one * 4 + own % 4 * one + x) * 4);
            for (int k = 0; k < 4; k++) {
                float v = k == 3 ? s[3] / (float)(FINE * FINE) : sqrtf(s[3] > 0.f ? s[k] / s[3] : sum[k] / mostf(sum[3], 1.f));
                p[k] = (uint8_t)(withinf(v, 0.f, 1.f) * 255.f + 0.5f);
            }
        }
        mem_close(&now);
    }
    return out;
}
float fx_flying_many(const FxAsk *a) { return way_in(a->kind).many * a->many; }
/// What a game needs to know to have them fly alike: metres and seconds.
void fx_flying_told(JsonOut *o, const FxAsk *a) {
    Way w = way_in(a->kind);
    float is[2];
    card(a->kind, is);
    json_open(o, '{');
    fx_put_rounded(o, "falls", w.falls * a->speed);
    fx_put_rounded(o, "unlike", w.unlike);
    fx_put_rounded(o, "swings", w.swings * a->speed);
    fx_put_rounded(o, "aside", w.aside);
    fx_put_rounded(o, "leans", w.leans);
    fx_put_rounded(o, "tumbles", w.tumbles);
    fx_put_rounded(o, "stirs", w.stirs * a->wild);
    fx_put_rounded(o, "many", w.many * a->many);
    fx_put_all_rounded(o, "wind", a->told ? a->wind.c : w.wind.c, 3);
    fx_put_all_rounded(o, "card", is, 2);
    json_close(o, '}');
}
