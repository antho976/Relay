// The air of a picture as a ray finds it. The C of src/render/volume.rs, first half; how it is lit is volume_light.c.
#include "render/volume_in.h"

// ---- boxes and balls
/// Where a ray goes in and out of a box.
static bool boxed(V3 lo, V3 hi, V3 o, V3 d, float far, float out[2]) {
    float a = 0.f, b = far;
    for (int k = 0; k < 3; k++) {
        if (fabsf(d.c[k]) < 1e-12f) {
            if (o.c[k] < lo.c[k] || o.c[k] > hi.c[k]) return false;
            continue;
        }
        float x = (lo.c[k] - o.c[k]) / d.c[k], y = (hi.c[k] - o.c[k]) / d.c[k];
        a = mostf(a, leastf(x, y));
        b = leastf(b, mostf(x, y));
    }
    out[0] = a;
    out[1] = b;
    return b > a;
}
static bool balled(V3 mid, float r, V3 o, V3 d, float far, float out[2]) {
    V3 to = sub(mid, o);
    float b = dot(to, d);
    V3 off = sub(to, mul(d, b));
    float h = r * r - dot(off, off);
    if (h <= 0.f) return false;
    h = sqrtf(h);
    out[0] = mostf(b - h, 0.f);
    out[1] = leastf(b + h, far);
    return out[1] > out[0];
}
static AirRoom room_of(Mem *mem, V3 lo, V3 hi, size_t long_, size_t least) {
    AirRoom r = {.lo = lo};
    V3 size = sub(hi, lo);
    for (int k = 0; k < 3; k++) size.c[k] = mostf(size.c[k], 1e-6f);
    float step = mostf(mostf(size.c[0], size.c[1]), size.c[2]) / (float)long_;
    for (int k = 0; k < 3; k++) {
        size_t n = whole_of(ceilf(size.c[k] / step));
        r.n[k] = n < least ? least : n > long_ ? long_ : n;
        r.per.c[k] = (float)r.n[k] / size.c[k];
    }
    SIZED(mem, r.v, r.n[0] * r.n[1] * r.n[2]);
    return r;
}

// ---- haze
float haze_even(const Haze *h, V3 p) {
    float k = haze_within(h, p), sum = -0.f;
    if (k <= 0.f) return 0.f;
    for (size_t i = 0; i < h->layers.n; i++) sum += layer_at(&h->layers.p[i], p);
    return k * sum;
}
float haze_lets(const Haze *h, V3 o, V3 d, float far) {
    float s[2], sum = -0.f;
    if (!balled(h->mid, h->reach, o, d, far, s)) return 1.f;
    // Exact where it does not lie low (Gauss, five points).
    static const float g[5][2] = {{0.046910077f, 0.11846344f}, {0.23076534f, 0.23931434f}, {0.5f, 0.28444445f}, {0.76923466f, 0.23931434f}, {0.9530899f, 0.11846344f}};
    for (int i = 0; i < 5; i++) sum += haze_even(h, along_ray(o, d, s[0] + (s[1] - s[0]) * g[i][0])) * g[i][1];
    return expf(-(s[1] - s[0]) * sum);
}
F4 airnet_sum(const AirNet *n, V3 p) {
    float at[2], deep = -dot(sub(p, n->eye.at), n->eye.back);
    eye_see(&n->eye, p, at);
    AirLook l = air_look(n->sums, (const size_t[3]){n->n[0], n->n[1], n->n[2] + 1});
    return air_at(&l, _mm_setr_ps(at[0] * (float)n->n[0], at[1] * (float)n->n[1], (deep - n->near) / (n->far - n->near) * (float)n->n[2] + 0.5f, 0.f));
}

// ---- clouds
/// In the cloud's own places.
static V3 own_of(const AirHung *h, V3 p) { V3 q; for (int k = 0; k < 3; k++) q.c[k] = (p.c[k] - h->lo.c[k]) / h->step; return q; }
typedef struct { const Cloud *c; AirHung *h; } Softer;
static void soften(void *of, size_t from, size_t to) {
    const Softer *w = of;
    const Cloud *c = w->c;
    const size_t *n = w->h->soft_n;
    for (size_t i = from; i < to; i++) {
        size_t q[3] = {i % n[0] * 2, i / n[0] % n[1] * 2, i / (n[0] * n[1]) * 2};
        float sum = -0.f;
        for (size_t k = 0; k < 8; k++) {
            size_t p[3] = {q[0] + (k & 1), q[1] + (k >> 1 & 1), q[2] + (k >> 2)};
            sum += p[0] < c->n[0] && p[1] < c->n[1] && p[2] < c->n[2] ? AT(c->thick, p[0] + c->n[0] * (p[1] + c->n[1] * p[2])) : 0.f;
        }
        AT(w->h->soft, i) = sum / 8.f;
    }
}
static AirHung hung_of(Mem *mem, const Puff *puff, float fine, unsigned threads) {
    const Cloud *c = puff->cloud;
    AirHung h = {.puff = *puff, .lo = add(puff->at, mul(c->lo, puff->size)), .hi = add(puff->at, mul(cloud_hi(c), puff->size)), .step = c->step * puff->size};
    size_t most = 0;
    for (int k = 0; k < 3; k++) { h.soft_n[k] = (c->n[k] + 1) / 2; if (c->n[k] > most) most = c->n[k]; }
    size_t n = h.soft_n[0] * h.soft_n[1] * h.soft_n[2];
    SIZED(mem, h.soft, n);
    share(n, 4096, threads, soften, &(Softer){c, &h});
    size_t long_ = whole_of((float)most * 0.5f * fine), few = whole_of(28.f * fine);
    h.eye = room_of(mem, h.lo, h.hi, long_ < 8 ? 8 : long_ > 160 ? 160 : long_, 4);
    h.lamps = room_of(mem, h.lo, h.hi, few > 8 ? few : 8, 4);
    h.rest = room_of(mem, h.lo, h.hi, few > 8 ? few : 8, 4);
    return h;
}
float hung_softly(const AirHung *h, V3 p) {
    const size_t *n = h->soft_n;
    size_t i[3];
    float f[3];
    for (int k = 0; k < 3; k++) {
        float q = (p.c[k] - h->lo.c[k]) / (h->step * 2.f) - 0.5f;
        if (!(q >= 0.f && q < (float)n[k] - 1.f)) return 0.f;
        i[k] = (size_t)q;
        f[k] = q - (float)i[k];
    }
    size_t a = i[0] + n[0] * (i[1] + n[1] * i[2]), up = n[0] * n[1], last = a + up + n[0] + 1;
    if (last >= h->soft.n) out_of_list(__FILE__, __LINE__, last, h->soft.n);
    const float *v = h->soft.p + a;
#define ROW(o) (v[o] + (v[(o) + 1] - v[o]) * f[0])
    float s = ROW(0), t = ROW(n[0]), x = s + (t - s) * f[1];
    s = ROW(up);
    t = ROW(up + n[0]);
    float y = s + (t - s) * f[1];
#undef ROW
    return x + (y - x) * f[2];
}
/// Whether there is nothing at all near a place, and how far on along the ray the next block begins; `per`: one over its way.
static bool hung_empty(const AirHung *h, V3 p, V3 per, float *on) {
    const Cloud *c = h->puff.cloud;
    float q[3];
    size_t i[3];
    for (int k = 0; k < 3; k++) {
        q[k] = (p.c[k] - h->lo.c[k]) / h->step / (float)CLOUD_BLOCK;
        i[k] = whole_of(mostf(q[k], 0.f));
        if (i[k] > c->wide[k] - 1) i[k] = c->wide[k] - 1;
    }
    if (AT(c->blocks, i[0] + c->wide[0] * (i[1] + c->wide[1] * i[2])) > 1e-3f) return false;
    float out = FLT_MAX;
    for (int k = 0; k < 3; k++) {
        float to = per.c[k] >= 0.f ? (float)i[k] + 1.f - q[k] : q[k] - (float)i[k];
        out = leastf(out, mostf(to, 0.f) * (float)CLOUD_BLOCK * h->step * fabsf(per.c[k]));
    }
    *on = mostf(out, h->step * 0.5f);
    return true;
}
static V3 one_over(V3 d) { for (int k = 0; k < 3; k++) d.c[k] = 1.f / (fabsf(d.c[k]) < 1e-9f ? 1e-9f : d.c[k]); return d; }
/// How much of the light gets from one end to the other.
static float hung_lets(const AirHung *h, V3 o, V3 d, float far) {
    float s[2];
    if (!boxed(h->lo, h->hi, o, d, far, s)) return 1.f;
    V3 per = one_over(d);
    float t = s[0], sum = 0.f, step = h->step * 3.f, most = 9.f / mostf(h->puff.thick, 1e-9f), on;
    while (t < s[1] && sum < most) {
        if (hung_empty(h, along_ray(o, d, t + step * 0.01f), per, &on)) { t += on; continue; }
        float go = leastf(step, s[1] - t);
        sum += hung_softly(h, along_ray(o, d, t + go * 0.5f)) * go;
        t += go;
    }
    return expf(-sum * h->puff.thick);
}
/// Its own light at a place, a metre of it.
static V3 hung_burns(const AirHung *h, V3 q, float thick) {
    const Puff *p = &h->puff;
    float is = cloud_hot(p->cloud, q), hot = withinf((is - 0.45f) / 0.5f, 0.f, 1.f), warm = withinf((is - 0.10f) / 0.4f, 0.f, 1.f);
    float a = hot * hot * 1.6f, b = warm * warm * (1.f - hot * 0.5f), k = p->glow * p->thick * thick;
    V3 o;
    for (int i = 0; i < 3; i++) o.c[i] = (p->fire[0].c[i] * a + p->fire[1].c[i] * b) * k;
    return o;
}
typedef struct { const AirHung *h; size_t by, n[3]; V3 *to; } Burning;
static void burning(void *of, size_t from, size_t to) {
    const Burning *w = of;
    const Cloud *c = w->h->puff.cloud;
    size_t by = w->by, layer = w->n[0] * w->n[1];
    for (size_t z = from; z < to; z++) {
        V3 *out = w->to + layer * z;
        for (size_t k = z * by; k < (z + 1) * by && k < c->n[2]; k++) for (size_t y = 0; y < c->n[1]; y++) for (size_t x = 0; x < c->n[0]; x++) {
            size_t at = c->n[0] * (y + c->n[1] * k) + x;
            if (!(AT(c->thick, at) > 1e-3f && AT(c->heat, at) > 0.1f)) continue;
            V3 *o = &out[x / by + w->n[0] * (y / by)];
            // As the eye sees it, between the middles of places too.
            for (int j = 0; j < 8; j++) {
                V3 q = v3((float)x + 0.25f + (float)(j & 1) * 0.5f, (float)y + 0.25f + (float)(j >> 1 & 1) * 0.5f, (float)k + 0.25f + (float)(j >> 2) * 0.5f);
                *o = add(*o, hung_burns(w->h, q, cloud_at(c, q)));
            }
        }
        for (size_t i = 0; i < layer; i++) out[i] = mul(out[i], 1.f / (float)(8 * by * by * by));
    }
}
/// Its fire as a light: what burns in it, in fewer places.
static Flame *hung_flame(Mem *mem, const AirHung *h, unsigned threads) {
    enum { FEW = 36 };
    const Cloud *c = h->puff.cloud;
    size_t most = c->n[0] > c->n[1] ? c->n[0] : c->n[1];
    if (c->n[2] > most) most = c->n[2];
    Burning w = {.h = h, .by = (most + FEW - 1) / FEW};
    if (!w.by) return NULL;
    for (int k = 0; k < 3; k++) w.n[k] = (c->n[k] + w.by - 1) / w.by;
    Mem own;
    mem_open(&own);
    V3s burns = {0};
    SIZED(&own, burns, w.n[0] * w.n[1] * w.n[2]);
    w.to = burns.p;
    share(w.n[2], 1, threads, burning, &w);
    Flame *f = flame_new(mem, h->lo, h->step * (float)w.by, w.n, burns);
    mem_close(&own);
    return f;
}

// ---- all of it
static float told_lets(const void *of, V3 o, V3 d, float far) { return volume_lets(of, o, d, far); }
static AirWay told_along(const void *of, V3 o, V3 d, float far, AirWho who, const float *odds, float pdf, float u) { return volume_along(of, o, d, far, who, odds, pdf, u); }
Air *volume_air(Mem *mem, const Haze *haze, const Puff *puffs, size_t n, float fine, unsigned threads) {
    size_t cap = 0;
    Air *a = mem_grow(mem, NULL, &cap, 1, sizeof *a);
    a->mem = mem;
    a->threads = threads;
    a->fine = fine;
    uint32_t seed = 0;
    if (haze) {
        a->hazy = true;
        a->haze = *haze;
        for (size_t i = 0; i < haze->layers.n; i++) seed ^= haze->layers.p[i].seed;
        V3 r = v3(haze->reach, haze->reach, haze->reach), lo = sub(haze->mid, r), hi = add(haze->mid, r);
        size_t few = whole_of(22.f * fine);
        a->lamps = room_of(mem, lo, hi, few > 8 ? few : 8, 4);
        a->rest = room_of(mem, lo, hi, few > 8 ? few : 8, 4);
    }
    for (size_t i = 0; i < n; i++) PUSH(mem, a->hung, hung_of(mem, &puffs[i], fine, threads));
    a->stir = stir_new(mem, seed ^ 0x68617a65);
    a->told = (SceneAir){.of = a, .lets = told_lets, .along = told_along};
    return a;
}
const SceneAir *volume_told(const Air *a) { return &a->told; }
bool volume_empty(const Air *a) { return !a->hazy && !a->hung.n; }
size_t volume_bytes(const Air *a) {
    size_t sum = ((a->net.is ? a->net.sums.n : 0) + a->lamps.v.n + a->rest.v.n) * 16;
    for (size_t i = 0; i < a->hung.n; i++) {
        const AirHung *h = &a->hung.p[i];
        sum += cloud_bytes(h->puff.cloud) + (h->fire ? flame_bytes(h->fire) : 0) + h->soft.n * 4 + (h->eye.v.n + h->lamps.v.n + h->rest.v.n) * 16;
    }
    return sum;
}
static float fire_worth(const void *of, V3 p, const V3 *n) { return flame_worth(of, p, n); }
static bool fire_aim(const void *of, V3 p, V2 u, Aim *out) { return flame_aim(of, p, u.c, out); }
void volume_lamps(Air *a, Lamps *lights, size_t most) {
    for (size_t i = 0; i < a->hung.n; i++) {
        AirHung *h = &a->hung.p[i];
        if (!(h->puff.glow > 0.f) || !h->puff.cloud->heat.n || lights->n >= most) continue;
        const Flame *f = hung_flame(a->mem, h, a->threads);
        if (!f) continue;
        h->fire = f;
        h->light = lights->n;
        PUSH(a->mem, *lights, light_fire(&(LampFire){f, f->glow, fire_worth, fire_aim}));
    }
}
float volume_lets(const Air *a, V3 o, V3 d, float far) {
    float k = a->hazy ? haze_lets(&a->haze, o, d, far) : 1.f, all = 1.f;
    for (size_t i = 0; i < a->hung.n; i++) all *= hung_lets(&a->hung.p[i], o, d, far);
    return k * all;
}

AirWay volume_along(const Air *a, V3 o, V3 d, float far, AirWho who, const float *odds, float pdf, float u) {
    enum { MANY = 8 };                       // clouds in one ray's way; more hang there unseen
    AirWay out = {1.f, {{0.f, 0.f, 0.f}}, {{0.f, 0.f, 0.f}}};
    const Haze *haze = &a->haze;
    float span[MANY][2], in[2] = {FLT_MAX, 0.f}, t, end;
    bool is[MANY] = {false}, any = false, hazy = a->hazy && balled(haze->mid, haze->reach, o, d, far, in), eye = who == AIR_EYE;
    if (!hazy) { in[0] = FLT_MAX; in[1] = 0.f; }
    t = in[0];
    end = in[1];
    size_t many = a->hung.n < MANY ? a->hung.n : MANY;
    for (size_t k = 0; k < many; k++) {
        is[k] = boxed(a->hung.p[k].lo, a->hung.p[k].hi, o, d, far, span[k]);
        if (is[k]) { t = leastf(t, span[k][0]); end = mostf(end, span[k][1]); any = true; }
    }
    if (t >= end) return out;
    // The eye's way through the haze is known already, all of it from any place to any other.
    const AirNet *net = a->net.is && eye && hazy ? &a->net : NULL;
    Cell4 known = {{0.f, 0.f, 0.f, 1.f}};
    float from = 1.f;
    if (net) {
        known = f4_to(airnet_sum(net, along_ray(o, d, t)));
        from = mostf(known.c[3], 1e-4f);
        if (!any) {
            Cell4 k = f4_to(airnet_sum(net, along_ray(o, d, end)));
            out.lets = leastf(k.c[3] / from, 1.f);
            for (int i = 0; i < 3; i++) out.light.c[i] = mostf((k.c[i] - known.c[i]) / from, 0.f);
            return out;
        }
    }
    FlamePicks picks[MANY];
    if (who == AIR_SHARE) for (size_t k = 0; k < many; k++) if (is[k] && a->hung.p[k].fire) picks[k] = flame_picks(a->hung.p[k].fire, o);
    V3 per = one_over(d);
    // Of the haze this far at a time, of a cloud a place at a time.
    float long_ = net || !hazy ? end - t : (in[1] - in[0]) / 6.f, first = u;
    // How much the clouds alone let through: what the net knows has the haze's own part in it.
    float clouds = 1.f;
    while (t < end && out.lets > 2e-3f) {
        float go = long_ * (first < 1.f && !net ? mostf(first, 0.05f) : 1.f);
        bool inside[MANY] = {false}, near = false;
        for (size_t k = 0; k < many; k++) {
            if (!is[k]) continue;
            const AirHung *h = &a->hung.p[k];
            float on;
            if (t < span[k][0] - 1e-6f * h->step) go = leastf(go, span[k][0] - t);
            else if (t < span[k][1]) {
                if (hung_empty(h, along_ray(o, d, t + h->step * 0.01f), per, &on)) { go = leastf(go, on); continue; }
                float step = h->step * (eye ? 1.25f : 4.f);
                go = leastf(leastf(go, first < 1.f ? step * mostf(first, 0.05f) : step), mostf(span[k][1] - t, h->step * 0.05f));
                inside[k] = near = true;
            }
        }
        first = 1.f;
        // Never less than a number so far out can tell from none, or a ray that only just touches it stands still for good.
        go = mostf(mostf(leastf(go, end - t), 1e-7f), t * 2.4e-7f);
        V3 p = along_ray(o, d, t + go * 0.5f), gives = {{0.f, 0.f, 0.f}}, burns = {{0.f, 0.f, 0.f}};
        t += go;
        float stops = 0.f, on = t - go * 0.5f;
        if (!net && hazy && on >= in[0] && on <= in[1]) {
            float within = haze_within(haze, p);
            if (within > 0.f) {
                V3 l = add(room_at(&a->lamps, p), room_at(&a->rest, p));
                for (size_t i = 0; i < haze->layers.n; i++) {
                    const HazeLayer *y = &haze->layers.p[i];
                    float s = within * layer_at(y, p);
                    V3 color = layer_color(y, haze, p);
                    stops += s;
                    for (int k = 0; k < 3; k++) gives.c[k] += s * color.c[k] * l.c[k];
                }
            }
        }
        if (near) for (size_t n = 0; n < many; n++) {
            if (!inside[n]) continue;
            const AirHung *h = &a->hung.p[n];
            V3 q = own_of(h, p);
            float thick = eye ? cloud_at(h->puff.cloud, q) : hung_softly(h, p);
            if (thick <= 1e-5f) continue;
            float s = thick * h->puff.thick;
            V3 l = add(room_at(&h->rest, p), room_at(eye ? &h->eye : &h->lamps, p));
            stops += s;
            for (int k = 0; k < 3; k++) gives.c[k] += s * h->puff.color.c[k] * l.c[k];
            if (!(h->puff.glow > 0.f)) continue;
            if (eye) gives = add(gives, hung_burns(h, q, thick));
            else if (who == AIR_ALL || (who == AIR_SHARE && !h->fire)) burns = add(burns, hung_burns(h, q, thick));
            else if (who == AIR_SHARE) {
                // The chance of having aimed for this very place, against that of having come by it.
                float x = odds[h->light] * flame_chance(h->fire, &picks[n], p) * on * on, y = pdf / h->fire->deep;
                burns = add(burns, mul(hung_burns(h, q, thick), y * y / mostf(x * x + y * y, 1e-30f)));
            }
        }
        float left = expf(-stops * go);
        if (stops > 0.f) {
            float k = out.lets * (1.f - left) / stops;
            for (int i = 0; i < 3; i++) out.light.c[i] += gives.c[i] * k;
            for (int i = 0; i < 3; i++) out.fire.c[i] += burns.c[i] * k;
        }
        if (net) {
            Cell4 k = f4_to(airnet_sum(net, along_ray(o, d, t)));
            float much = clouds * (1.f + left) * 0.5f / from;
            for (int i = 0; i < 3; i++) out.light.c[i] += mostf(k.c[i] - known.c[i], 0.f) * much;
            known = k;
            clouds *= left;
            out.lets = clouds * leastf(k.c[3] / from, 1.f);
        } else out.lets *= left;
    }
    return out;
}
