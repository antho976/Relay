// See card.h.
#include "stuff/said.h"
#include "ask/card.h"
#include "gpu/told.h"

/// How many threads make lists for the card at most: one picture has it at a time, and those of the others wait.
#define LISTS 6

static uint64_t key_of(const Hangs *h) { return (uint64_t)h->which << 32 | h->seed; }
static size_t slot_of(const CardMotes *l, uint64_t key) {
    size_t at = (size_t)((key * 0x9E3779B97F4A7C15u) >> 32) & (l->n - 1);
    while (l->p[at].is && l->p[at].key != key) at = (at + 1) & (l->n - 1);
    return at;
}
/// Those that are seen; of two that are called the same the last, as in the Rust's map.
static CardMotes known(Mem *m, const Hangings *asks, const GpuMotes *said) {
    CardMotes o = {0};
    size_t n = 16;
    while (n < asks->n * 2) n *= 2;
    SIZED(m, o, n);
    for (size_t i = 0; i < n; i++) o.p[i] = (CardMote){0};
    for (size_t i = 0; i < asks->n && i < said->n; i++) if (said->p[i].is) { uint64_t k = key_of(&asks->p[i]); o.p[slot_of(&o, k)] = (CardMote){k, true, said->p[i].mote}; }
    return o;
}
bool draw_card_sees(const void *of, const Hangs *h, Mote *out) {
    const CardMotes *l = of;
    const CardMote *x = &l->p[slot_of(l, key_of(h))];
    if (x->is) *out = x->mote;
    return x->is;
}

bool draw_by_card(Mem *m, const CardAsk *a, CardDrawn *out, const char **no) {
    const Ask *ask = a->ask;
    *out = (CardDrawn){0};
    *no = "";
    if (!ask->gpu) return false;
    if (a->strands && ask->exact) { *no = "each of its hairs is to be met"; return false; }
    const unsigned threads = a->kit->threads < LISTS ? a->kit->threads : LISTS;
    const AirAsk *aired = a->weather && a->weather->ask.aired ? &a->weather->ask.air : NULL;
    const GpuOpens opens = gpu_opens(a->kit->shelf);
    Hangings asks = {0};
    for (size_t i = 0; i < ask->mood.motes.n; i++) {
        MotesAsk x = ask->mood.motes.p[i];
        x.fires = *a->burn;
        const size_t size[2] = {ask->size[0], ask->size[1]};
        const Hangings some = mood_asks(m, &x, size, a->whole, ask->part, a->r, a->time, a->open);
        for (size_t k = 0; k < some.n; k++) PUSH(m, asks, some.p[k]);
    }
    GpuJob job = {
        .moments = *a->moments, .least = a->least, .tables = a->kit->tables, .opens = &opens, .air = gpu_told_air(m, a->air), .hair = a->hair ? gpu_told_hair(m, a->hair, a->parts) : NULL, .glows = a->glows ? fx_told(m, a->glows) : NULL,
        .lights = a->lights->p, .n = a->lights->n, .world = a->world, .catch_ = a->catch_, .pieces = 1., .stop = a->kit->stop.stop ? &a->kit->stop : NULL, .threads = threads,
    };
    if (a->glows && !job.glows) { *no = "it has an effect the graphics card is not told of"; return false; }
    Wrong w;
    if (a->look) out->look = *a->look;
    else {
        Mem own;
        mem_open(&own);
        GpuJob glance = job;
        Plate plate;
        GpuDone d;
        if (a->weather) {
            plate = sky_plate(&own, a->weather, a->whole, a->quick->size, threads);
            glance.plate = &plate;
            if (aired) glance.far = far_told(&own, a->weather, aired, a->whole, a->quick->size, a->lowest, a->span, .5f, a->sprays->p, a->sprays->n, threads);
        }
        glance.eye = a->whole;
        glance.shot = a->quick;
        const bool is = gpu_film(&own, &glance, &d, &w);
        if (is) out->look = meter_look(&own, &d.film, exp2f(ask->exposure), ask->meter);
        mem_close(&own);
        if (!is) { *no = ask_say(m, "%s", w.why); return false; }
    }
    const Shot shot = draw_shot(ask, out->look, a->until);
    if (a->weather) {
        job.plate = a->plate;
        if (aired) job.far = far_told(m, a->weather, aired, a->eye, ask->size, a->lowest, a->span, ask->draft ? .5f : 1.f, a->sprays->p, a->sprays->n, threads);
    }
    job.eye = a->eye;
    job.shot = &shot;
    job.pooled = !ask->exact;
    job.mid = a->mid;
    job.reach = a->r;
    job.glow = ask->glow;
    job.motes = asks.p;
    job.n_motes = asks.n;
    job.relief = ask->relief != RELIEF_NONE;
    job.span[0] = a->span[0];
    job.span[1] = a->span[1];
    if (!gpu_film(m, &job, &out->done, &w)) { *no = ask_say(m, "%s", w.why); return false; }
    out->motes = known(m, &asks, &out->done.motes);
    return true;
}

const char *draw_who(Mem *m, const char *const *by_hand, size_t n) {
    const char *why = NULL;
    size_t many = 0;
    for (size_t i = 0; i < n; i++) if (by_hand[i]) { if (!many++) why = by_hand[i]; }
    if (!why) return GPU_CARD;
    return ask_say(m, "%sprocessor%s%s", many < n ? ask_say(m, GPU_CARD ", %zu of %zu by the ", many, n) : "", *why ? ": " : "", why);
}
