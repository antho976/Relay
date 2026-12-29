// Embers, sparks, dust, ash and snow in the air of a picture: the motes of src/render/mood.rs.
#include "render/in.h"
#include "render/mood.h"
#include "fluid/four.h"

static bool is(const char *a, const char *b) { return !strcmp(a, b); }
static float share_of(uint32_t x) { return (float)x / 4294967296.f; }

bool mood_mote(const RenderScene *s, const Hangs *h, MoodFloat floats, const void *of, Mote *out) {
    Sampler r = sampler(h->which, 77, h->seed, 0);
    float t;
    if (trace_nearest(s, h->from, h->way, &r, &t) && t < h->far) return false;
    out->lets = s->air ? s->air->lets(s->air->of, h->from, h->way, h->far) : 1.f;
    out->light = h->lit ? floats(of, h->at, h->to, .72f, sample_hash(h->which ^ h->seed), 6) : v3(0.f, 0.f, 0.f);
    return true;
}

typedef enum { DUST, EMBERS, SPARKS, SNOW, ASH } MoteKind;
typedef struct { bool is; float at[2], way[2], longs, r; V3 light; } Dot;
LIST(Dot, Dots);
typedef struct {
    const MotesAsk *a;
    const Eye *eye;
    const Stir *stir;
    MoodSees sees;
    const void *of;
    MoteKind kind;
    bool gives, ends;
    Eye end[2];                // the eye as the lens opens and as it shuts
    float whole[2], corner[2], depth, r, pixel, t, open;
    V3 mid;
    MoodFires fires;
    Dots dots;
} Motes;

static float luck(const Motes *a, uint32_t i, uint32_t k) { return share_of(sample_hash(i ^ sample_hash(a->a->seed ^ k * 0x9e3779b9u))); }
/// One from a fire: `round` is which of its lives this is.
typedef struct { const Motes *a; uint32_t i, round; } Life;
static float own(const Life *l, uint32_t k) { return share_of(sample_hash(l->i ^ sample_hash(l->a->a->seed ^ k * 0x9e3779b9u ^ l->round * 0x85ebca6bu))); }
static V3 flown(const Life *l, const MoodFire *f, float turn, float high, float x) {
    float up = high * (1.f - powf(1.f - x, 1.7f)), wide_ = f->tall * (.06f + .10f * own(l, 14) + .42f * own(l, 15) * powf(x, 1.3f)), curl = f->tall * .15f * x;
    return add(f->foot, v3(wide_ * cosf(turn) + curl * sinf(x * 9.f + own(l, 16) * TAU_F), wide_ * sinf(turn) + curl * cosf(x * 7.4f + own(l, 17) * TAU_F), f->tall * .25f + up));
}

static bool dot_of(const Motes *a, uint32_t i, Dot *out) {
    const Eye *eye = a->eye;
    const MotesAsk *m = a->a;
    float r = a->r, t = a->t, depth = a->depth;
    // Evenly over the picture and through the air round the subject, not evenly in the world: near ones are few.
    float z = depth + r * (luck(a, i, 3) * 3.2f - (eye->flat ? 1.6f : a->kind == DUST ? .9f : 1.9f));
    if (z <= r * .08f) return false;
    float k = eye->flat ? 1.f : z, life = luck(a, i, 9);
    V3 p = add(add(eye->at, mul(eye->back, -z)), add(mul(eye->right, (luck(a, i, 1) * 2.2f - 1.1f) * eye->half[0] * k), mul(eye->up, (luck(a, i, 2) * 2.2f - 1.1f) * eye->half[1] * k)));
    static const float moves[5][2] = {{.02f, .05f}, {.22f, .16f}, {.9f, .35f}, {-.35f, .10f}, {-.10f, .12f}};
    float up = moves[a->kind][0], sway = moves[a->kind][1];
    V3 q = mul(sub(p, a->mid), 1.6f / r), g = stir_at(a->stir, v3(q.c[0] + 40.f, q.c[1] + 40.f, q.c[2] + 40.f - t * .3f));
    V3 v = v3(g.c[0] * sway * r, g.c[1] * sway * r, (up * (.6f + .8f * luck(a, i, 4)) + g.c[2] * sway * .6f) * r);
    if (t > 0.f) {
        // It goes round: past the top it comes in again below.
        float far = 2.2f * eye->half[1] * k, gone = dot(mul(v, t), eye->up);
        p = add(p, mul(v, t));
        float y = dot(sub(p, eye->at), eye->up) + far / 2.f;
        p = add(p, mul(eye->up, -floorf(y / far) * far * (gone != 0.f ? 1.f : 0.f)));
    }
    const MoodFire *fire = a->fires.n ? &AT(a->fires, i % a->fires.n) : NULL;
    if (fire) {
        // Born in the flame, carried up fast by what is hot and slower as that spreads, drawn hither and thither as it goes.
        float lasts = 1.3f + 2.2f * luck(a, i, 11), round = t / lasts + luck(a, i, 9), f = floorf(round);
        Life l = {a, i, (uint32_t)(f >= 2147483648.f ? INT32_MAX : f >= -2147483648.f ? (int32_t)f : f < 0.f ? INT32_MIN : 0)};
        life = round - f;
        float turn = own(&l, 12) * TAU_F, high = fire->tall * (.9f + 2.1f * own(&l, 13) * own(&l, 13));
        p = flown(&l, fire, turn, high, life);
        v = mul(sub(flown(&l, fire, turn, high, leastf(life + .01f, 1.f)), flown(&l, fire, turn, high, mostf(life - .01f, 0.f))), 50.f / lasts);
        z = -dot(sub(p, eye->at), eye->back);
        if (z <= r * .05f) return false;
        if (!eye->flat) life = powf(life, 1.4f);
    }
    V3 to = sub(p, eye->at);
    Hangs h = {.at = p, .far = eye->flat ? z : len(to), .from = eye->flat ? add(p, mul(eye->back, z)) : eye->at, .way = eye->flat ? mul(eye->back, -1.f) : unit(to), .to = unit(sub(eye->at, p)), .which = i, .seed = m->seed, .lit = !a->gives};
    Mote met;
    if (!a->sees(a->of, &h, &met)) return false;
    static const float sizes[5][2] = {{.0008f, .0017f}, {.0016f, .0050f}, {.0014f, .0022f}, {.0030f, .0050f}, {.0022f, .0060f}};
    float grow = luck(a, i, 5) * luck(a, i, 5), size = m->size * r * (sizes[a->kind][0] + sizes[a->kind][1] * grow);
    if (fire) size = fire->tall * (.0022f + .0034f * grow) * m->size * (1.f - .6f * life);
    float near = eye->flat ? 1.f : depth / mostf(z, 1e-6f), mine = mostf(size / a->pixel * near, .35f);
    // As a lens open wide has it: soft by how far it is from where the picture is sharp.
    float blur = m->blur * fabsf(z - depth) / z * .0085f * mostf(a->whole[0], a->whole[1]) * (eye->flat ? .4f : 1.f), wide_ = hypotf(mine, blur);
    V3 light, c;
    if (a->gives) {
        float hot = .35f + .65f * (1.f - life) * (.7f + .3f * sinf(t * 9.f * (1.f + luck(a, i, 6)) + luck(a, i, 7) * TAU_F));
        c = m->color.is ? m->color.at : a->kind == SPARKS ? v3(1.f, .66f, .3f) : v3(1.f, .30f + .16f * hot, .05f + .07f * hot);
        light = mul(c, hot * m->glow * (a->kind == SPARKS ? 14.f : 7.f));
    } else {
        // Lit as it hangs: brightest against the light.
        c = m->color.is ? m->color.at : a->kind == ASH ? v3(.42f, .40f, .38f) : v3(1.f, .98f, .95f);
        for (int e = 0; e < 3; e++) light.c[e] = (met.light.c[e] * (a->kind == DUST ? 2.6f : 9.f) + (a->kind == SNOW ? .16f : .02f)) * c.c[e] * m->glow;
    }
    // As much light over more pixels; what is very soft is let shine a little more than it would.
    // Dust is not: a speck that is no light and still is a white disc on a face is a spot on it.
    float part = powf(mine * mine / (wide_ * wide_), a->kind == DUST ? 1.f : .8f), way[2] = {dot(v, eye->right), -dot(v, eye->up)}, speed = mostf(hypotf(way[0], way[1]), 1e-9f);
    float longs = a->kind == SPARKS ? speed / a->pixel * near * .045f : a->kind == EMBERS ? speed / a->pixel * near * .010f : 0.f;
    // Out of focus it is a disc, however it moves.
    if (blur > mine) longs = 0.f;
    float at[2];
    eye_see(eye, p, at);
    way[0] /= speed; way[1] /= speed;
    light = mul(light, part * met.lets);
    if (a->open > 0.f) {
        // While the lens is open it goes on, and what looks at it does: a streak with as much light in it.
        V3 half = mul(v, a->open / 2.f);
        float from[2], till[2];
        eye_see(a->ends ? &a->end[0] : eye, sub(p, half), from);
        eye_see(a->ends ? &a->end[1] : eye, add(p, half), till);
        float gone[2] = {(till[0] - from[0]) * a->whole[0] / 2.f, (till[1] - from[1]) * a->whole[1] / 2.f}, far = hypotf(gone[0], gone[1]);
        if (far > .1f && isfinite(far)) {
            light = mul(light, (wide_ + longs) / (wide_ + longs + far * 1.13f));
            float on = way[0] * gone[0] + way[1] * gone[1] >= 0.f ? 1.f : -1.f, both[2] = {way[0] * longs + gone[0] * on, way[1] * longs + gone[1] * on};
            longs = mostf(hypotf(both[0], both[1]), 1e-6f);
            way[0] = both[0] / longs; way[1] = both[1] / longs;
        }
    }
    *out = (Dot){true, {at[0] * a->whole[0] - a->corner[0], at[1] * a->whole[1] - a->corner[1]}, {way[0], way[1]}, longs, wide_, light};
    return true;
}
static void dots(void *of, size_t from, size_t to) {
    const Motes *a = of;
    for (size_t i = from; i < to; i++) { Dot d; AT(a->dots, i) = dot_of(a, (uint32_t)i, &d) ? d : (Dot){0}; }
}
static void find(Mem *m, const MotesAsk *q, const size_t size[2], MoodSees sees, const void *of, const Eye *eye, const float part[4], float r, float t, float open, unsigned threads, Dots *out) {
    Motes a = {.a = q, .eye = eye, .stir = stir_new(m, q->seed ^ 0x6d6f7465u), .sees = sees, .of = of, .t = t, .open = open};
    a.kind = is(q->kind, "embers") ? EMBERS : is(q->kind, "sparks") ? SPARKS : is(q->kind, "snow") ? SNOW : is(q->kind, "ash") ? ASH : DUST;
    a.gives = a.kind == EMBERS || a.kind == SPARKS;
    a.ends = eye->goes && open > 0.f;
    if (a.ends) { a.end[0] = eye_gone(eye, &eye->go, -.5f); a.end[1] = eye_gone(eye, &eye->go, .5f); }
    a.whole[0] = (float)size[0] / (part[2] - part[0]); a.whole[1] = (float)size[1] / (part[3] - part[1]);
    a.corner[0] = part[0] * a.whole[0]; a.corner[1] = part[1] * a.whole[1];
    // They are as large as suits what is looked at, not the cliffs behind her.
    a.depth = eye->focus;
    a.mid = sub(eye->at, mul(eye->back, a.depth));
    a.r = leastf(r, mostf(eye->half[0], eye->half[1]) * (eye->flat ? 1.f : a.depth));
    // How wide a pixel is at the subject.
    a.pixel = 2.f * eye->half[0] * (eye->flat ? 1.f : a.depth) / a.whole[0];
    if (a.gives) a.fires = q->fires;
    // From a fire come few of them, and each goes out on its way.
    size_t many = a.fires.n ? place((double)ceilf((float)q->many * .36f)) : q->many;
    SIZED(m, *out, many > UINT32_MAX ? UINT32_MAX : many);
    a.dots = *out;
    share(out->n, 64, threads, dots, &a);
}

typedef struct { Mem *m; Hangings all; } Asked;
static bool asked(const void *of, const Hangs *h, Mote *out) { Asked *a = *(Asked *const *)of; PUSH(a->m, a->all, *h); *out = (Mote){0}; return false; }
Hangings mood_asks(Mem *m, const MotesAsk *q, const size_t size[2], const Eye *eye, const float part[4], float r, float t, float open) {
    Mem own_;
    mem_open(&own_);
    Asked a = {m, {0}}, *to = &a;
    Dots none = {0};
    // One after another, so they come in the order of their numbers.
    find(&own_, q, size, asked, &to, eye, part, r, t, open, 1, &none);
    mem_close(&own_);
    return a.all;
}
void mood_over(const MotesAsk *q, Film *f, MoodSees sees, const void *of, const Eye *eye, const float part[4], float r, float t, float open, unsigned threads) {
    Mem own_;
    mem_open(&own_);
    Dots all = {0};
    find(&own_, q, f->size, sees, of, eye, part, r, t, open, threads, &all);
    size_t w = f->size[0], h = f->size[1];
    for (size_t i = 0; i < all.n; i++) {
        const Dot *m = &all.p[i];
        if (!m->is) continue;
        // Its tail grows faint by as much as it is one: a disc that hardly moves has no line across it.
        float share_ = m->longs / (m->longs + m->r), tail = .75f * (share_ * share_), reach = m->r * 2.2f + m->longs + 1.f;
        size_t x0 = place((double)withinf(m->at[0] - reach, 0.f, (float)w)), x1 = place((double)withinf(m->at[0] + reach, 0.f, (float)w));
        size_t y0 = place((double)withinf(m->at[1] - reach, 0.f, (float)h)), y1 = place((double)withinf(m->at[1] + reach, 0.f, (float)h));
        for (size_t y = y0; y < y1; y++) for (size_t x = x0; x < x1; x++) {
            float dx = (float)x + .5f - m->at[0], dy = (float)y + .5f - m->at[1], along = dx * m->way[0] + dy * m->way[1], on = withinf(along, -m->longs, m->longs);
            float d = hypotf(dx - m->way[0] * on, dy - m->way[1] * on) / m->r;
            // A disc with a soft edge, as an open lens draws it; a point is a bell.
            float k = m->r > 3.f ? ease(1.15f, .85f, d) * (.75f + .35f * d * d) : expf(-d * d * 1.3f);
            k = k * (m->longs > 0.f ? 1.f - tail * fabsf(on / mostf(m->longs, 1e-6f)) : 1.f);
            if (k > 1e-3f) { V3 *l = &AT(f->light, y * w + x); *l = add(*l, mul(m->light, k)); }
        }
    }
    mem_close(&own_);
}
