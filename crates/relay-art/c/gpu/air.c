// What hangs in a picture's air, put on the card, and the light in it found there before the picture is drawn (wgsl/air.wgsl, mist.wgsl and
// far.wgsl). The C of src/render/gpu/air.rs.
#include "gpu/in.h"

typedef struct { uint64_t places; bool bad; } Taking;
static uint32_t take(Taking *t, uint64_t n) {
    uint64_t at = t->places;
    t->places += n;
    t->bad |= t->places > UINT32_MAX;
    return (uint32_t)at;
}
static GpuRoom room(const GpuPlaces *p, uint32_t at) { return (GpuRoom){.lo = p->lo, .at = at, .per = p->per, .n = {(uint32_t)p->n[0], (uint32_t)p->n[1], (uint32_t)p->n[2]}}; }
/// Two coarse rooms, and where they are worked out.
static void works(Taking *t, const GpuPlaces *p, uint32_t rays, GpuRoom *lamps, GpuRoom *rest, GpuWorks *w, uint32_t was[2]) {
    uint64_t n = (uint64_t)p->n[0] * p->n[1] * p->n[2];
    *lamps = room(p, take(t, n));
    *rest = room(p, take(t, n));
    w->many = (uint32_t)n;
    w->new = take(t, n);
    w->other = take(t, n);
    w->rays = take(t, n * rays);
    was[0] = take(t, n);
    was[1] = take(t, n);
}
static uint32_t cloud_list(GpuCard *c, const Floats *v) { return gpu_list(c, v->p, v->n * 4, NULL); }

/// Puts it there. What the program does not know how to draw is said in words.
bool gpu_hang(GpuCard *c, Mem *m, const GpuJob *job, GpuSetup *s, GpuHanging *out, GpuFires *fires) {
    static const GpuAir none = {.fine = 1.f};
    const GpuAir *air = job->air ? job->air : &none;
    *out = (GpuHanging){0};
    GpuBare *o = &out->air;
    // The first place is nobody's: a room that is not there reads it.
    Taking t = {.places = 8};
    float fine = air->fine;
    uint32_t rays = (uint32_t)place((double)(48.f * fine));
    if (rays < 16) rays = 16;
    uint64_t largest = 0;
    if (air->haze) {
        const Haze *h = air->haze;
        if (h->layers.n > GPU_CLOUDS) return gpu_no(c, "its haze has more than %d layers", GPU_CLOUDS);
        works(&t, &air->places, rays, &o->lamps, &o->rest, &o->works[0], out->was[0]);
        o->mid = h->mid; o->reach = h->reach; o->ahead = h->ahead; o->from = h->sharp; o->way = h->turns; o->long_ = h->turned; o->layers = (uint32_t)h->layers.n;
        for (size_t i = 0; i < h->layers.n; i++) {
            const HazeLayer *l = &h->layers.p[i];
            o->layer[i] = (GpuLayer){.color = l->color, .thick = l->thick, .far = l->far.is ? l->far.at : v3(0.f, 0.f, 0.f), .turns = l->far.is, .low = {l->lies ? l->low[0] : 0.f, l->lies ? l->low[1] : 0.f}, .lies_low = l->lies, .uneven = l->uneven, .billows = l->billows, .seed = (float)l->seed};
        }
        o->stir = gpu_list(c, air->stir, air->stirs * sizeof(Cell4), NULL);
        // The eye's net goes as deep as the ball of haze is.
        const Eye *eye = job->eye;
        const uint32_t *size = job->shot->size;
        float mid = -dot(sub(h->mid, eye->at), eye->back), near_ = mostf(mid - h->reach, h->reach * 1e-3f), far = mid + h->reach;
        if (far > near_) {
            float long_ = (float)(size[0] > size[1] ? size[0] : size[1]), across = mostf(150.f * fine, 24.f);
            size_t n[3] = {place((double)ceilf((float)size[0] / long_ * across)), place((double)ceilf((float)size[1] / long_ * across)), place((double)mostf(64.f * fine, 16.f))};
            for (int k = 0; k < 3; k++) { if (n[k] < 4) n[k] = 4; o->net_n[k] = (uint32_t)n[k]; }
            o->net_near = near_; o->net_far = far;
            o->net = take(&t, n[0] * n[1] * (n[2] + 1));
            largest = n[0] * n[1] * n[2];
        }
    }
    if (air->n > GPU_CLOUDS) return gpu_no(c, "it has more than %d clouds", GPU_CLOUDS);
    o->hung = (uint32_t)air->n;
    for (size_t i = 0; i < air->n; i++) {
        const GpuCloud *h = &air->clouds[i];
        const Puff *p = h->puff;
        const Cloud *a = p->cloud;
        GpuHung *q = &o->cloud[i];
        uint32_t thick = cloud_list(c, &a->thick), blocks = cloud_list(c, &a->blocks), heat = a->heat.n ? cloud_list(c, &a->heat) : GPU_NONE;
        works(&t, &h->coarse, rays, &q->lamps, &q->rest, &o->works[i + 1], out->was[i + 1]);
        uint64_t n = (uint64_t)h->eye.n[0] * h->eye.n[1] * h->eye.n[2];
        if (n > largest) largest = n;
        q->lo = h->lo; q->hi = h->hi; q->step = h->step; q->much = p->thick; q->color = p->color; q->ahead = p->ahead; q->hot = p->fire[0]; q->warm = p->fire[1]; q->glow = p->glow;
        q->thick = thick; q->blocks = blocks; q->heat = heat;
        q->soft = gpu_list(c, h->soft, h->soft_n[0] * h->soft_n[1] * h->soft_n[2] * 4, NULL);
        for (int k = 0; k < 3; k++) { q->n[k] = (uint32_t)a->n[k]; q->wide[k] = (uint32_t)a->wide[k]; q->soft_n[k] = (uint32_t)h->soft_n[k]; }
        q->light = h->light == SIZE_MAX ? 0 : (uint32_t)h->light + 1;
        q->flame = h->light == SIZE_MAX ? GPU_NONE : gpu_own(c, h->flame, h->flames);
        if (q->light) PUSH(m, *fires, (GpuFire){q->light - 1, q->flame});
        q->eye = room(&h->eye, take(&t, n));
    }
    s->far = GPU_NONE;
    if (job->plate) {
        Ids w = {0};
        const Plate *p = job->plate;
        put_u(m, &w, (uint32_t)p->n[0]);
        put_u(m, &w, (uint32_t)p->n[1]);
        for (size_t i = 0; i < p->px.n; i++) put_v(m, &w, p->px.p[i]);
        s->plate = gpu_own(c, w.p, w.n);
        const GpuFar *f = job->far;
        if (f) {
            uint32_t words[32];
            memcpy(words, f->words, sizeof words);
            uint64_t columns = (uint64_t)f->n[0] * f->n[1], many = columns * (f->n[2] + 1);
            out->columns = (uint32_t)columns;
            words[3] = take(&t, many * 2);
            if (f->shafts) {
                if (many > largest) largest = many;
                out->shafts = true;
                out->first = words[3];
                out->many = (uint32_t)many;
            }
            words[15] = gpu_list(c, f->stir, f->stirs * sizeof(Cell4), NULL);
            words[23] = f->sprays ? gpu_own(c, f->spray, f->sprays * 5) : GPU_NONE;
            words[27] = gpu_own(c, f->skies, columns * 6);
            s->far = gpu_own(c, words, 32);
        }
    }
    // A program evens out all of a room at once.
    if (largest > 65535 * 64) return gpu_no(c, "its air is worked out more finely than the shader does");
    o->new = take(&t, largest);
    o->other = take(&t, largest);
    o->rays = rays;
    size_t lights = place((double)(40.f * fine)), some = place((double)(10.f * fine));
    o->lights = lights > 12 ? (uint32_t)lights : 12;
    o->some = some > 4 ? (uint32_t)some : 4;
    if (t.bad) return gpu_no(c, "its air has more places than can be counted");
    if (air->haze || air->n) { s->flags |= ON_HAZE; out->rounds = air->rounds; }
    out->at = gpu_filled(c, ROOM_AIR, o, sizeof *o);
    out->places = t.places;
    return gpu_well(c);
}

// ------------------------------------------------------------------ the light in it
static uint32_t groups_of(uint32_t many) { return (many + 63) / 64; }
/// A room of `many` places evened out on its way from `new` to `to`.
static void even(Mem *m, GpuShorts *all, uint32_t whose, uint32_t many, uint32_t new, uint32_t other, uint32_t to) {
    const uint32_t steps[5][3] = {{new, other, 0}, {other, new, 0}, {new, other, 1}, {other, new, 2}, {new, to, 3}};
    for (int i = 0; i < 5; i++) PUSH(m, *all, (GpuShort){PIPE_MIST_EVEN, {steps[i][0], steps[i][2] | whose << 4, steps[i][1], many}, groups_of(many)});
}
static GpuRoom rest_of(const GpuHanging *a, uint32_t w) { return w ? a->air.cloud[w - 1].rest : a->air.rest; }
static GpuRoom lamps_of(const GpuHanging *a, uint32_t w) { return w ? a->air.cloud[w - 1].lamps : a->air.lamps; }
/// Which of the coarse rooms there are.
#define COARSE(w) for (uint32_t w = 0; w <= GPU_CLOUDS; w++) if (a->air.works[w].many)

/// Goes down all columns of the net of a wide view's air.
void gpu_air_far(GpuRun *r, Mem *m, const GpuHanging *a) {
    gpu_follow(r, PIPE_FAR_DOWN, a->columns, 1, (uint32_t[3]){0}, 0.);
    if (!a->shafts) return;
    // What luck there was in one column's looks goes: twice with those beside it both ways, all the air's and then the mist's.
    GpuShorts all = {0};
    for (uint32_t k = 0, at = a->first; k < 2; k++, at += a->many) for (uint32_t i = 0; i < 4; i++)
        PUSH(m, all, i % 2 ? (GpuShort){PIPE_MIST_EVEN, {a->air.new, 2 | 255 << 4, at, a->many}, groups_of(a->many)} : (GpuShort){PIPE_MIST_EVEN, {at, 1 | 255 << 4, a->air.new, a->many}, groups_of(a->many)});
    gpu_steps(r, &all);
}
/// Each round brings the same share of what the one before it did: so all that would still come is known.
static void goes_on(GpuRun *r, Mem *m, const GpuHanging *a, uint32_t w, const VkRoom *rooms) {
    size_t n = a->air.works[w].many;
    uint32_t rest = rest_of(a, w).at;
    const uint32_t from[3] = {a->was[w][0], a->was[w][1], rest};
    GpuPart parts[3];
    for (int i = 0; i < 3; i++) parts[i] = (GpuPart){*rooms, (uint64_t)from[i] * 16, n * 16};
    const Cell4 *one = gpu_read(r->card, ROOM_READ_ROOMS, parts, 3);
    if (!one) return;
    const Cell4 *two = one + n, *now = two + n;
    double last = -0., before = -0.;
    for (size_t i = 0; i < n; i++) {
        last += (double)((now[i].c[0] - two[i].c[0]) + (now[i].c[1] - two[i].c[1]) + (now[i].c[2] - two[i].c[2]));
        before += (double)((two[i].c[0] - one[i].c[0]) + (two[i].c[1] - one[i].c[1]) + (two[i].c[2] - one[i].c[2]));
    }
    float share_ = (float)within(last / most(before, 1e-9), 0., 0.9), on = share_ / (1.f - share_);
    Cell4s new = {0};
    SIZED(m, new, n);
    for (size_t i = 0; i < n; i++) for (int c = 0; c < 4; c++) new.p[i].c[c] = c < 3 ? now[i].c[c] + mostf(now[i].c[c] - two[i].c[c], 0.f) * on : now[i].c[c];
    vk_write(&r->card->vk, rooms, (uint64_t)rest * 16, new.p, n * 16);
}
/// Finds the light in it, and what is to be said to the program so that paths meet it from here on.
uint32_t gpu_air_light(GpuRun *r, Mem *m, const GpuHanging *a, const VkRoom *rooms) {
    if (!a->rounds) return 0;
    vk_clear(&r->card->vk, rooms);
    vk_send(&r->card->vk);
    COARSE(w) gpu_follow(r, PIPE_MIST_AROUND, a->air.works[w].many, 1, (uint32_t[3]){w}, 0.);
    GpuShorts all = {0};
    COARSE(w) {
        const GpuWorks *k = &a->air.works[w];
        all.n = 0;
        even(m, &all, w, k->many, k->new, k->other, lamps_of(a, w).at);
        gpu_steps(r, &all);
    }
    // Round and round: each place gets what the others threw on in the round before.
    for (size_t round = 0; round < a->rounds && gpu_well(r->card); round++) {
        if (round + 2 >= a->rounds) {
            size_t k = round + 2 - a->rounds;
            all.n = 0;
            COARSE(w) PUSH(m, all, (GpuShort){PIPE_MIST_EVEN, {rest_of(a, w).at, 4, SPOT(a->was[w], k), a->air.works[w].many}, groups_of(a->air.works[w].many)});
            gpu_steps(r, &all);
        }
        COARSE(w) gpu_follow(r, PIPE_MIST_ON, a->air.works[w].many, 1, (uint32_t[3]){w}, 0.);
        all.n = 0;
        COARSE(w) even(m, &all, w, a->air.works[w].many, a->air.works[w].new, a->air.works[w].other, rest_of(a, w).at);
        gpu_steps(r, &all);
    }
    gpu_landed(r);
    COARSE(w) goes_on(r, m, a, w, rooms);
    // What of the lamps goes on to the eye, finely.
    const GpuBare *o = &a->air;
    if (o->net) {
        uint32_t many = o->net_n[0] * o->net_n[1] * o->net_n[2];
        gpu_follow(r, PIPE_MIST_EYE, many, 1, (uint32_t[3]){0}, 0.);
        all.n = 0;
        even(m, &all, 9, many, o->new, o->other, o->other);
        gpu_steps(r, &all);
        all.n = 0;
        PUSH(m, all, (GpuShort){PIPE_MIST_DOWN, {0}, groups_of(o->net_n[0] * o->net_n[1])});
        gpu_steps(r, &all);
    }
    for (uint32_t i = 0; i < o->hung; i++) {
        const GpuRoom *e = &o->cloud[i].eye;
        uint32_t many = e->n[0] * e->n[1] * e->n[2];
        gpu_follow(r, PIPE_MIST_EYE, many, 1, (uint32_t[3]){i + 1}, 0.);
        all.n = 0;
        even(m, &all, 10 + i, many, o->new, o->other, e->at);
        gpu_steps(r, &all);
    }
    gpu_landed(r);
    return ON_AIR_READY | (o->net ? ON_NET : 0);
}
