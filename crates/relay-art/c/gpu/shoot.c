// A picture run through the card's programs: light for the pool, samples where they are still wanted, the cleaning, and back. All work is
// sent in pieces that take a few milliseconds each, so that whoever else uses the card, above all the desktop, has its turn between them. The C
// of src/render/gpu/shoot.rs and asks.rs.
#include "gpu/in.h"

/// How long one piece of work is to take, in milliseconds, and how long it may before the card is thought to be lost, in seconds.
#define PIECE 5.
#define STUCK 20.
/// Steps of its paths a pixel may take in one piece: as few as it takes for many to be at work at once, for the card does thousands as fast
/// as it does one.
enum { STEPS_LEAST = 16, STEPS_MOST = 256 };
#define WIDE 65536.
/// The least that is asked for at once, in groups: below it a piece takes as long as its longest path, however few they are.
enum { GROUPS = 64, GROUPS_MOST = 65535 };
/// How fast the card was with the last picture says little of this one: it begins with so small a part of that.
#define BEGIN (1. / 8.)
/// Pieces on their way at once: one worked at, one waiting.
enum { FLYING = 3 };
/// How much more than the last piece the next may be.
#define RISE 1.25
/// Samples of a pixel that are taken one after another (paths.wgsl).
enum { RUN = 16 };
/// Bytes a pixel of a band takes: its samples, what it wants, where it is listed, and all the cleaning works in; and a spare place for more
/// runs of one.
enum { SUM = 128, PIXEL = SUM + 4 + 12 + 16 * 8, MORE = SUM + 4 + 24 };
enum { TILE = 16 };
/// Rows round a band the cleaning looks at too, in whole tiles (render/shoot.c).
enum { MARGIN = 112 };
/// Places for patches the pool begins with, and the most it may come to have.
enum { PATCHES = 1 << 18, MOST_PATCHES = 1 << 24 };
/// Pixels of a relief that are asked for at once.
enum { ONCE_ASKED = 1 << 20 };

static uint32_t few(uint32_t a, uint32_t b) { return a < b ? a : b; }
static uint32_t many_(uint32_t a, uint32_t b) { return a > b ? a : b; }
static uint32_t up(uint32_t a, uint32_t by) { return a / by + (a % by > 0); }
/// The Rust's `as u32`.
static uint32_t cut(double x) { return x >= 4294967295. ? UINT32_MAX : x > 0. ? (uint32_t)x : 0; }
/// How many spare places there are, as paths.wgsl has it too.
static uint64_t spares(uint64_t px) { return px < 1 << 14 ? 1 << 14 : px > 1 << 17 ? 1 << 17 : px; }

// ------------------------------------------------------------------ pieces of work
static uint64_t send(GpuRun *r, Pipe pipe, const VkGroup *second, const uint32_t say[4], const uint32_t groups[3]) {
    GpuCard *c = r->card;
    bool clean = pipe >= PIPE_RESOLVE && pipe <= PIPE_OUT;
    VkPipeline p = gpu_get(&c->vk, &c->pipes, pipe, r->with);
    if (!gpu_well(c)) return c->vk.sent;
    VkGiven g = {clean ? c->pipes.clean : c->pipes.paths, {r->scene.it, second->it}};
    vk_run(&c->vk, p, &g, say, groups);
    return vk_send(&c->vk);
}
/// The same as part of a longer piece, which whoever asks sends.
void gpu_boxes(GpuRun *r, Pipe pipe, const VkGroup *film, const uint32_t say[4], const uint32_t groups[3]) {
    GpuCard *c = r->card;
    VkPipeline p = gpu_get(&c->vk, &c->pipes, pipe, r->with);
    if (!gpu_well(c)) return;
    VkGiven g = {c->pipes.paths, {r->scene.it, film->it}};
    vk_run(&c->vk, p, &g, say, groups);
}
static void flies(GpuRun *r, uint64_t sent, Pipe pipe, double work, double at) { SPOT(r->flying, r->n) = (GpuPiece){sent, pipe, work, at}; r->n++; }
/// What was sent at `at` is done now, in so many pieces: so much work, or below nought so many steps where the card was not kept busy.
static void learn(GpuRun *r, Pipe pipe, double work, double at, size_t pieces) {
    GpuCard *c = r->card;
    double now = shoot_now(), ms = (now - most(at, r->last)) * 1e3;
    Wrong w;
    r->last = now;
    // (One that is all processor holds up nobody's desktop.)
    if (!c->vk.soft && !gpu_took(&c->held, ms / (double)(pieces ? pieces : 1), &w)) { gpu_no(c, "%s", w.why); return; }
    if (work > 0.) {
        // Down at once and up by little: a piece of sky is done sooner than one of hair, and says nothing of it.
        double *pace = &c->pace[pipe];
        *pace = most(within(work / most(ms, 0.05), *pace * 0.2, *pace * RISE), 0.5);
    } else if (work < 0.) c->step = within(within(ms / -work, c->step * 0.5, c->step * 2.), 1e-3, 0.3);
}
/// Waits for the piece sent first, and learns from how long it took.
static void land(GpuRun *r) {
    if (!r->n) return;
    GpuPiece p = r->flying[0];
    memmove(r->flying, r->flying + 1, --r->n * sizeof p);
    if (vk_wait(&r->card->vk, p.sent, STUCK)) learn(r, p.pipe, p.work, p.at, 1);
}
void gpu_landed(GpuRun *r) { while (r->n) land(r); }
static void one_free(GpuRun *r) { while (r->n >= FLYING) land(r); }
/// The least of something in one piece, as the card has shown itself here.
static uint32_t least_of(const GpuRun *r, uint32_t of) { return many_(cut((double)of * r->card->held.least), 1); }
static uint32_t groups_for(const GpuRun *r, double items, uint32_t wide_, uint32_t left) {
    uint32_t lo = least_of(r, GROUPS);
    return few(few(many_(up(cut(items), wide_), lo), GROUPS_MOST), up(left, wide_));
}
bool gpu_follow(GpuRun *r, Pipe pipe, uint32_t many, uint32_t each, const uint32_t say[3], double until) {
    uint32_t wide_ = gpu_pipes[pipe].wide;
    for (uint64_t at = 0; at < many && gpu_well(r->card);) {
        if (until != 0. && shoot_now() >= until) { gpu_landed(r); return false; }
        one_free(r);
        uint32_t left = many - (uint32_t)at, groups = groups_for(r, r->card->pace[pipe] * PIECE / (double)each, wide_, left);
        double now = shoot_now();
        uint64_t sent = send(r, pipe, &r->film, (uint32_t[4]){(uint32_t)at, say[0], say[1], say[2]}, (uint32_t[3]){groups, 1, 1});
        flies(r, sent, pipe, (double)few(groups * wide_, left) * (double)each, now);
        at += (uint64_t)groups * wide_;
    }
    return gpu_well(r->card);
}
/// One pass over the `many` places of a list, as many steps each as leave the card busy all through a piece. False when the time ran out.
static bool pass(GpuRun *r, uint32_t many, uint32_t list, double until) {
    for (uint64_t at = 0; at < many && gpu_well(r->card);) {
        if (until != 0. && shoot_now() >= until) { gpu_landed(r); return false; }
        one_free(r);
        double work = r->card->pace[PIPE_PATHS] * PIECE;
        uint32_t left = many - (uint32_t)at, steps = few(many_(cut(least(work / least(WIDE, (double)many), PIECE / r->card->step)), least_of(r, STEPS_LEAST)), STEPS_MOST);
        uint32_t groups = groups_for(r, work / (double)steps, 64, left);
        double now = shoot_now();
        uint64_t sent = send(r, PIPE_PATHS, &r->film, (uint32_t[4]){(uint32_t)at, list, many, steps}, (uint32_t[3]){groups, 1, 1});
        // How fast it is shows where the card has all it can do at once; elsewhere, how long a step is (below nought).
        double some = (double)few(groups * 64, left);
        bool full = some >= WIDE / 4. && some * (double)steps >= work * 0.5;
        flies(r, sent, PIPE_PATHS, full ? some * (double)steps : -(double)steps, now);
        at += (uint64_t)groups * 64;
    }
    return gpu_well(r->card);
}
/// What was counted since `uncount`; nought when something went wrong.
typedef struct { uint32_t c[8]; } Counts;
static Counts counted(GpuRun *r) {
    Counts out = {0};
    GpuCard *c = r->card;
    if (gpu_left(c)) gpu_no(c, "nobody waits for it any more");
    if (!gpu_well(c)) return out;
    const void *got = gpu_read(c, ROOM_READ_COUNTS, &(GpuPart){r->counts, 0, 32}, 1);
    if (!got) return out;
    memcpy(&out, got, sizeof out);
    // What was sent before is done with it, all of it together.
    if (r->n) {
        GpuPiece p = r->flying[0];
        bool alike = true;
        double work = 0.;
        for (size_t i = 0; i < r->n; i++) { alike &= r->flying[i].pipe == p.pipe && r->flying[i].work * p.work > 0.; work += r->flying[i].work; }
        learn(r, p.pipe, alike ? work : 0., p.at, r->n);
        r->n = 0;
    }
    r->last = shoot_now();
    if (out.c[6]) gpu_no(c, "its light goes more ways through glass and cloth than the shader keeps");
    return gpu_well(c) ? out : (Counts){0};
}
static void uncount(GpuRun *r) { static const uint8_t none[32]; if (gpu_well(r->card)) vk_write(&r->card->vk, &r->counts, 0, none, sizeof none); }
/// A program over all rows of the band, some at a time. `second`: which of the cleaning's groups, or -1 for the film's.
static void rows(GpuRun *r, Pipe pipe, int second, uint32_t mode, const uint32_t size[2], uint32_t side) {
    uint32_t step = many_(up(600000 / many_(size[0], 1), side) * side, side);
    for (uint64_t y = 0; y < size[1] && gpu_well(r->card); y += step) {
        one_free(r);
        uint64_t sent = send(r, pipe, second < 0 ? &r->film : &SPOT(r->cleans, second), (uint32_t[4]){(uint32_t)y, mode, 0, 0}, (uint32_t[3]){up(size[0], side), up(few(step, size[1] - (uint32_t)y), side), 1});
        flies(r, sent, pipe, 0., shoot_now());
    }
}
void gpu_steps(GpuRun *r, const GpuShorts *all) {
    for (size_t at = 0; at < all->n && gpu_well(r->card);) {
        one_free(r);
        uint32_t much = 0;
        while (at < all->n && (!much || much + all->p[at].groups < 16384)) {
            const GpuShort *s = &all->p[at++];
            gpu_boxes(r, s->pipe, &r->film, s->say, (uint32_t[3]){s->groups, 1, 1});
            much += s->groups;
        }
        flies(r, vk_send(&r->card->vk), PIPE_MIST_EVEN, 0., shoot_now());
    }
}
VkGroup gpu_lists(GpuRun *r, const VkRoom *last) {
    VkRoom all[GPU_FILM];
    memcpy(all, r->films, sizeof r->films);
    all[GPU_FILM - 1] = *last;
    return vk_group(&r->card->vk, r->card->pipes.film, all, GPU_FILM, NULL);
}

// ------------------------------------------------------------------ what is asked besides the picture
/// Does a program over many items with another list in the place of what the light in the air lies in.
static void asked(GpuRun *r, const VkRoom *rooms, Pipe pipe, uint32_t many, uint32_t each, const uint32_t say[3]) {
    VkGroup was = r->film;
    r->film = gpu_lists(r, rooms);
    gpu_follow(r, pipe, many, each, say, 0.);
    gpu_landed(r);
    vk_part(&r->card->vk, &r->film);
    r->film = was;
}
static void put_4(Mem *m, Ids *w, V3 v, uint32_t x) { put_v(m, w, v); put_u(m, w, x); }
static uint32_t bits(float x) { uint32_t b; memcpy(&b, &x, 4); return b; }
/// Each asked for by four rows of four numbers, and answered in one.
static const Cell4 *answers(GpuRun *r, Mem *m, Ids *words, uint32_t n, uint32_t each) {
    put_to(m, words, (size_t)n * 20);
    VkRoom rooms = gpu_filled(r->card, ROOM_ASKS, words->p, words->n * 4);
    asked(r, &rooms, PIPE_MOTES, n, each, (uint32_t[3]){0, 0, n});
    return gpu_read(r->card, ROOM_READ, &(GpuPart){rooms, (uint64_t)n * 64, (uint64_t)n * 16}, 1);
}
/// Whether each mote is seen, and in what light it hangs.
void gpu_motes(GpuRun *r, Mem *m, const GpuJob *job, Mem *keep, GpuMotes *out) {
    if (!job->n_motes) return;
    if (job->n_motes > UINT32_MAX / 128) { gpu_no(r->card, "it has %zu motes", job->n_motes); return; }
    Ids w = {0};
    for (size_t i = 0; i < job->n_motes; i++) {
        const Hangs *h = &job->motes[i];
        put_4(m, &w, h->at, bits(h->far)); put_4(m, &w, h->from, h->which); put_4(m, &w, h->way, h->seed); put_4(m, &w, h->to, bits(h->lit ? 1.f : 0.f));
    }
    const Cell4 *got = answers(r, m, &w, (uint32_t)job->n_motes, 7);
    SIZED(keep, *out, got ? job->n_motes : 0);
    for (size_t i = 0; i < out->n; i++) out->p[i] = got[i].c[3] >= 0.f ? (GpuMote){true, {got[i].c[3], v3(got[i].c[0], got[i].c[1], got[i].c[2])}} : (GpuMote){0};
}
/// The light that gets to each place and goes on to the eye.
void gpu_flecks(GpuRun *r, Mem *m, const GpuJob *job, const V3s *of, V3s *light) {
    Ids w = {0};
    for (size_t i = 0; i < of->n; i++) {
        put_4(m, &w, of->p[i], 0);
        put_to(m, &w, w.n + 4);
        put_4(m, &w, v3(0.f, 0.f, 0.f), job->shot->seed);
        put_4(m, &w, unit(sub(job->eye->at, of->p[i])), bits(2.f));
    }
    const Cell4 *got = answers(r, m, &w, (uint32_t)of->n, 24);
    SIZED(m, *light, got ? of->n : 0);
    for (size_t i = 0; i < light->n; i++) light->p[i] = v3(got[i].c[0], got[i].c[1], got[i].c[2]);
}
/// The way each pixel's surface faces, and how near it is.
void gpu_relief(GpuRun *r, const uint32_t of[2], const float span[2], Mem *keep, RenderRelief *out) {
    uint32_t all = of[0] * of[1];
    for (int k = 0; k < 2; k++) { Print *p = k ? &out->depth : &out->normal; *p = (Print){.size = {of[0], of[1]}}; SIZED(keep, p->px, all); }
    VkRoom rooms = gpu_room(r->card, ROOM_ASKS, (uint64_t)few(all, ONCE_ASKED) * 32);
    for (uint32_t from = 0; from < all && gpu_well(r->card); from += few(ONCE_ASKED, all - from)) {
        uint32_t some = few(ONCE_ASKED, all - from);
        asked(r, &rooms, PIPE_RELIEF, some, 16, (uint32_t[3]){from, bits(span[1]), bits(span[0])});
        const Cell4 *got = gpu_read(r->card, ROOM_READ, &(GpuPart){rooms, 0, (uint64_t)some * 32}, 1);
        if (!got) return;
        for (uint32_t i = 0; i < some; i++) { memcpy(&AT(out->normal.px, from + i), &got[i * 2], 16); memcpy(&AT(out->depth.px, from + i), &got[i * 2 + 1], 16); }
    }
}

// ------------------------------------------------------------------ the picture
typedef struct {
    GpuCard *c;
    Mem *m, *keep;
    const GpuJob *job;
    GpuLoaded *on;
    GpuSetup s;
    uint64_t budget;
    uint32_t patches, rows, margin, out;
    VkRoom setup, tiles, told, pool_sums, pool, rooms;
    double end;
    GpuRun run;
    // As it comes: how bright, how noisy, the most samples of a pixel, the noisiest place.
    double all[2];
    uint32_t top, worst_at[2];
    float worst;
    bool late;
} Drawing;
static void say_setup(Drawing *d, const GpuSetup *s) { if (gpu_well(d->c)) vk_write(&d->c->vk, &d->setup, 0, s, sizeof *s); }

/// Lists for as many rows at once as there is room for, and the rows round them that the cleaning needs.
static bool rooms_for(Drawing *d, VkRoom *hair, VkRoom *boxes) {
    GpuCard *c = d->c;
    const Vk *v = &c->vk;
    uint32_t w = d->s.size[0], h = d->s.size[1];
    bool clean = d->job->shot->clean;
    uint64_t extra = spares((uint64_t)w * h), bound = v->most_bound < v->most_room ? v->most_bound : v->most_room;
    uint64_t held = gpu_store_bytes(c) + (uint64_t)d->patches * 48 + d->on->air.places * 16 + gpu_going_boxes(&d->on->going) * (GPU_BOX + 130) + (d->on->haired ? gpu_combed_boxes(&d->on->hair) : 0) + extra * MORE;
    uint64_t left = d->budget > held ? d->budget - held : 0, limit = v->most_bound / SUM > extra ? (v->most_bound / SUM - extra) * PIXEL : 0;
    if (left > limit) left = limit;
    d->out = d->job->glow ? 48 : 32;
    uint64_t room = left / ((PIXEL + 2 * (uint64_t)d->out) * w);
    d->margin = clean ? MARGIN : 0;
    d->rows = h;
    if (room < h) {
        uint32_t some = (uint32_t)room;
        d->rows = (some > 2 * d->margin ? some - 2 * d->margin : 0) / TILE * TILE;
        if (d->rows < 4 * TILE) return gpu_no(c, "the picture needs more than the %llu MB that are to be had of the graphics card's memory", (unsigned long long)(d->budget >> 20));
    }
    uint32_t high = d->rows == h ? h : few(d->rows + 2 * d->margin, h), across = up(w, TILE);
    uint64_t px = (uint64_t)w * high;
    GpuRun *r = &d->run;
    r->films[0] = gpu_room(c, ROOM_SUMS, (px + extra) * SUM);
    r->films[1] = gpu_room(c, ROOM_WANTS, (px + extra) * 4);
    r->films[2] = gpu_room(c, ROOM_LIST, px * 12 + extra * 24);
    r->films[3] = d->tiles = gpu_room(c, ROOM_TILES, (uint64_t)across * up(high, TILE) * 16);
    r->films[4] = d->pool_sums = gpu_room(c, ROOM_POOL_SUMS, (uint64_t)d->patches * 32);
    r->films[5] = d->pool = gpu_room(c, ROOM_POOL, (uint64_t)d->patches * 16);
    r->films[6] = r->counts = gpu_room(c, ROOM_COUNTS, 32);
    d->rooms = gpu_room(c, ROOM_ROOMS, d->on->air.places * 16);
    uint64_t many = gpu_going_boxes(&d->on->going);
    if (many * GPU_BOX > bound) return gpu_no(c, "%llu boxes of what goes about are more than a list holds", (unsigned long long)many);
    *boxes = gpu_room(c, ROOM_BOXES, many * GPU_BOX);
    for (GpuWhat k = ROOM_WAYS; k <= ROOM_DIM2; k++) gpu_room(c, k, clean ? px * 16 : 16);
    d->told = gpu_room(c, ROOM_TOLD, px * d->out);
    if (d->job->pooled) { d->s.pool_mid = d->job->mid; d->s.pool_reach = d->job->reach; d->s.pool_mask = d->patches - 1; d->s.flags |= ON_POOL; }
    if (d->on->haired && !d->on->hair.grown) *hair = gpu_room(c, ROOM_HAIR_BOXES, gpu_combed_boxes(&d->on->hair));
    d->setup = gpu_filled(c, ROOM_SETUP, &d->s, sizeof d->s);
    return gpu_well(c);
}
static void groups(Drawing *d) {
    GpuCard *c = d->c;
    GpuRun *r = &d->run;
    const VkRoom scene[GPU_SCENE] = {d->setup, c->store.heap, d->on->insts, d->on->geos, d->on->mats, d->on->lamps, d->on->air.at}, *q = c->rooms;
    r->scene = vk_group(&c->vk, c->pipes.scene, scene, GPU_SCENE, &d->on->over.it);
    r->film = gpu_lists(r, &d->rooms);
    static const GpuWhat order[3][6] = {{ROOM_TINT, ROOM_TINT2, ROOM_LIGHT, ROOM_LIGHT2, ROOM_DIM, ROOM_DIM2}, {ROOM_TINT2, ROOM_TINT, ROOM_LIGHT, ROOM_LIGHT2, ROOM_DIM, ROOM_DIM2}, {ROOM_TINT, ROOM_TINT2, ROOM_LIGHT2, ROOM_LIGHT, ROOM_DIM2, ROOM_DIM}};
    for (int k = 0; k < 3; k++) {
        VkRoom all[GPU_CLEANS] = {r->films[0], q[ROOM_WAYS], q[ROOM_UNSURE]};
        for (int i = 0; i < 6; i++) all[3 + i] = q[order[k][i]];
        all[9] = d->told;
        r->cleans[k] = vk_group(&c->vk, c->pipes.cleans, all, GPU_CLEANS, NULL);
    }
}
static void groups_gone(Drawing *d) {
    Vk *v = &d->c->vk;
    vk_part(v, &d->run.scene);
    vk_part(v, &d->run.film);
    for (int k = 0; k < 3; k++) vk_part(v, &d->run.cleans[k]);
    for (size_t i = 0; i < d->on->n_goers; i++) vk_fell(v, &d->on->goers[i]);
    d->on->n_goers = 0;
}
/// Which programs it takes.
static void readied(Drawing *d, bool hair_grows, bool flecks) {
    const GpuJob *job = d->job;
    Pipe all[PIPES];
    size_t n = 0;
#define NEED(yes, ...) do { const Pipe some[] = {__VA_ARGS__}; for (size_t i = 0; (yes) && i < sizeof some / sizeof *some; i++) SPOT(all, n++) = some[i]; } while (0)
    NEED(true, PIPE_PATHS, PIPE_PARTED, PIPE_JOINED, PIPE_WANTING, PIPE_TELLING, PIPE_OUT);
    NEED(job->pooled, PIPE_SCOUTS, PIPE_KEPT);
    NEED(job->shot->clean, PIPE_RESOLVE, PIPE_SETTLE, PIPE_READY, PIPE_OVER, PIPE_SPREAD, PIPE_GRAVEN, PIPE_APART, PIPE_NEAR, PIPE_LEVEL);
    NEED(d->run.with & WITH_AIR, PIPE_MIST_AROUND, PIPE_MIST_ON, PIPE_MIST_EYE, PIPE_MIST_DOWN);
    // The air of a wide view is evened out by the same one.
    NEED(d->run.with & WITH_AIR || d->on->air.shafts, PIPE_MIST_EVEN);
    NEED(d->run.with & WITH_GOING, PIPE_GOES_BOXES);
    NEED(hair_grows, PIPE_HAIR_BOXES);
    NEED(job->plate && job->far, PIPE_FAR_DOWN);
    NEED(job->n_motes || flecks, PIPE_MOTES);
    NEED(job->relief, PIPE_RELIEF);
#undef NEED
    gpu_ready(&d->c->vk, &d->c->pipes, all, n, d->run.with, job->threads);
}
/// Light for the pool. False: it did not find room, or something went wrong.
static bool pooled(Drawing *d) {
    GpuRun *r = &d->run;
    Vk *v = &d->c->vk;
    if (!gpu_well(d->c)) return false;
    vk_clear(v, &d->pool_sums);
    vk_clear(v, &d->pool);
    vk_send(v);
    uint32_t blocks = up(d->s.size[0], 4) * up(d->s.size[1], 4), done = 0;
    static const uint32_t rounds[] = {1, 1, 2, 4, 8};
    for (int i = 0; i < 5; i++) {
        uint32_t round = rounds[i], some;
        uncount(r);
        // About five paths each: one that looks, and from each place it tells of another.
        gpu_follow(r, PIPE_SCOUTS, blocks * round, 5, (uint32_t[3]){0, done, blocks * round}, 0.);
        done += round;
        for (uint32_t first = 0; first < d->patches && gpu_well(d->c); first += some) {
            some = few(d->patches - first, 1 << 21);
            flies(r, send(r, PIPE_KEPT, &r->film, (uint32_t[4]){first, 0, 0, 0}, (uint32_t[3]){up(some, 64), 1, 1}), PIPE_KEPT, 0., shoot_now());
        }
        Counts c = counted(r);
        if (!gpu_well(d->c) || c.c[4] || c.c[5] > d->patches / 2) return false;
        if (d->end != 0. && shoot_now() >= d->end) break;
    }
    return true;
}
/// All samples a band wants, until it is as clean as asked, or the time is over.
static void sampled(Drawing *d, const uint32_t size[2], double until) {
    GpuRun *r = &d->run;
    GpuCard *c = d->c;
    uncount(r);
    rows(r, PIPE_WANTING, -1, 0, size, TILE);
    for (bool first = true; gpu_well(c); first = false) {
        Counts n = counted(r);
        if (!n.c[0]) return;
        // As many pixels at once as there are spare places for the runs of.
        uint32_t more = many_(up(n.c[2], RUN), 1) - 1, some = many_(more ? (uint32_t)spares((uint64_t)size[0] * size[1]) / more : n.c[0], 1);
        for (uint32_t begin = 0; begin < n.c[0] && gpu_well(c); begin += few(some, n.c[0] - begin)) {
            uint32_t own = few(some, n.c[0] - begin), many = own, list = 2, turns = 0;
            if (more) {
                uncount(r);
                gpu_follow(r, PIPE_PARTED, own, 1, (uint32_t[3]){begin, own, 0}, 0.);
                many = counted(r).c[3];
                list = 0;
            }
            while (many && !d->late && gpu_well(c)) {
                // Each turn brings each of them a sample at least, and none wants more than a run of them.
                if (++turns > 2 * RUN) { gpu_no(c, "its samples come to no end"); return; }
                uncount(r);
                d->late = !pass(r, many, list, first ? 0. : until);
                many = counted(r).c[3];
                list = !list;
            }
            if (more) gpu_follow(r, PIPE_JOINED, own, 1, (uint32_t[3]){begin, own, 0}, 0.);
            if (d->late) return;
        }
        uncount(r);
        rows(r, PIPE_WANTING, -1, 1, size, TILE);
    }
}
static void cleaned(GpuRun *r, const uint32_t size[2]) {
    static const struct { Pipe pipe; int second; uint32_t mode; } all[] = {{PIPE_RESOLVE, 0, 0}, {PIPE_SETTLE, 0, 1}, {PIPE_SETTLE, 1, 2}, {PIPE_READY, 0, 0}, {PIPE_OVER, 0, 0}, {PIPE_SPREAD, 0, 0}, {PIPE_GRAVEN, 2, 0}, {PIPE_APART, 2, 0}};
    for (size_t i = 0; i < sizeof all / sizeof *all; i++) rows(r, all[i].pipe, all[i].second, all[i].mode, size, 8);
    for (int level = 0; level < 5; level++) {
        int g = level % 2 ? 0 : 2;
        rows(r, PIPE_NEAR, g, 1u << level, size, 8);
        rows(r, PIPE_LEVEL, g, 1u << level, size, 8);
    }
    rows(r, PIPE_APART, 0, 1, size, 8);
}
/// A band of the picture as the card has it, put into the film.
static void told(Drawing *d, Film *f, uint32_t from, uint32_t to, uint32_t top) {
    uint32_t w = d->s.size[0], across = up(w, TILE), high = to - from, step = d->out / 16;
    uint64_t row = (uint64_t)w * d->out;
    GpuPart parts[2] = {{d->told, (from - top) * row, high * row}, {d->tiles, (uint64_t)((from - top) / TILE) * across * 16, (uint64_t)up(high, TILE) * across * 16}};
    const Cell4 *px = gpu_read(d->c, ROOM_READ, parts, 2);
    if (!px) return;
    for (size_t i = 0, n = (size_t)w * high; i < n; i++, px += step) {
        PUSH(d->keep, f->light, v3(px[0].c[0], px[0].c[1], px[0].c[2]));
        PUSH(d->keep, f->clear, px[0].c[3]);
        PUSH(d->keep, f->shade, ((V2){{px[1].c[0], px[1].c[1]}}));
        PUSH(d->keep, f->subject, px[1].c[2]);
        if (d->job->glow) PUSH(d->keep, f->glow, v3(px[2].c[0], px[2].c[1], px[2].c[2]));
    }
    struct { uint32_t mean; float noise, worst; uint32_t top; } t;
    for (uint32_t i = 0; i < up(high, TILE) * across; i++) {
        memcpy(&t, px + i, sizeof t);
        d->all[0] += (double)t.mean;
        d->all[1] += (double)t.noise;
        d->top = many_(d->top, t.top);
        if (t.top > d->s.samples) { gpu_no(d->c, "more samples came than were asked for"); return; }
        if (t.worst > d->worst) { d->worst = t.worst; d->worst_at[0] = i % across * TILE; d->worst_at[1] = from + i / across * TILE; }
    }
}
/// What of its lines are things and no light, lit by all there is but the effects themselves.
static void flecks_lit(Drawing *d, const Ids *which, const V3s *at) {
    GpuCard *c = d->c;
    GpuSetup dark = d->s;
    dark.flags &= ~(uint32_t)(ON_POOL | ON_GLOWS_GO);
    say_setup(d, &dark);
    V3s light = {0};
    gpu_flecks(&d->run, d->m, d->job, at, &light);
    if (!gpu_well(c)) return;
    Ids w = {0};
    gpu_strokes(d->m, d->job->glows, which, &light, &w);
    vk_write(&c->vk, &c->store.heap, (uint64_t)d->on->lines * 4, w.p, w.n * 4);
}
/// `more`: the pool's light did not find room.
static bool drawn(Drawing *d, GpuDone *out, bool *more) {
    GpuCard *c = d->c;
    const GpuJob *job = d->job;
    const Shot *shot = job->shot;
    uint32_t w = d->s.size[0], h = d->s.size[1];
    VkRoom hair = {0}, boxes = {0};
    GpuRun *r = &d->run;
    *r = (GpuRun){.card = c};
    if (!rooms_for(d, &hair, &boxes)) return false;
    groups(d);
    out->bytes = gpu_bytes(c);
    bool going = d->on->going.all.n > 0;
    r->with = (job->air && (job->air->haze || job->air->n) ? WITH_AIR : 0) | (going ? WITH_GOING : 0) | (d->on->haired ? WITH_HAIR : 0) | (job->plate ? WITH_SKY : 0) | (job->glows ? WITH_GLOWS : 0);
    Ids which = {0};
    V3s at = {0};
    if (job->glows) for (size_t i = 0, mid = job->glows->moments / 2 * job->glows->many; i < job->glows->many; i++) {
        const GpuLine *l = &job->glows->lines[mid + i];
        if (l->hides > 0.f) { PUSH(d->m, which, (uint32_t)i); PUSH(d->m, at, mul(add(l->at[0], l->at[1]), 0.5f)); }
    }
    // Programs are made once and kept: a picture that is given a second does not lose it to them.
    double begun = shoot_now();
    readied(d, hair.it != VK_NULL_HANDLE, which.n > 0);
    if (!gpu_well(c)) return false;
    r->last = shoot_now();
    d->end = shot->until != 0. ? shot->until + (r->last - begun) : 0.;

    if (going) gpu_going_grow(r, d->m, d->on, &d->s, &boxes);
    if (hair.it && gpu_well(c)) gpu_combed_grow(r, d->on, d->on->still + d->on->going.all.n * d->on->going.steps, &hair);
    GpuSetup dark = d->s;
    dark.flags &= ~(uint32_t)ON_POOL;
    say_setup(d, &dark);
    if (!gpu_well(c)) return false;
    uint32_t lit = gpu_air_light(r, d->m, &d->on->air, &d->rooms);
    gpu_air_far(r, d->m, &d->on->air);
    d->s.flags |= lit;
    if (which.n) flecks_lit(d, &which, &at);
    say_setup(d, &d->s);
    if (job->pooled && !pooled(d)) { *more = gpu_well(c); return false; }

    d->all[0] = d->all[1] = 0.;
    d->top = 0;
    d->worst = 0.f;
    d->worst_at[0] = d->worst_at[1] = 0;
    d->late = false;
    Film *f = &out->film;
    *f = (Film){.size = {w, h}, .done = true};
    for (uint32_t from = 0; from < h && gpu_well(c);) {
        uint32_t to = few(from + d->rows, h), a = from > d->margin ? from - d->margin : 0, b = few(to + d->margin, h), size[2] = {w, b - a};
        d->s.band_top = a;
        d->s.band_rows = b - a;
        say_setup(d, &d->s);
        double now = shoot_now(), until = d->end != 0. ? now + most(d->end - now, 0.) * ((double)(to - from) / (double)(h - from)) : 0.;
        sampled(d, size, until);
        if (shot->clean) cleaned(r, size);
        rows(r, PIPE_OUT, 0, (uint32_t)shot->clean | (uint32_t)job->glow << 1, size, 8);
        rows(r, PIPE_TELLING, -1, 0, size, TILE);
        gpu_landed(r);
        if (gpu_well(c)) told(d, f, from, to, a);
        from = to;
    }
    if (!gpu_well(c)) return false;
    gpu_motes(r, d->m, job, d->keep, &out->motes);
    if (job->relief && gpu_well(c)) gpu_relief(r, d->s.size, job->span, d->keep, &out->relief);
    if (!gpu_well(c)) return false;
    double n = (double)w * (double)h;
    f->noise = (float)sqrt(d->all[1] / n);
    f->mean = (float)(d->all[0] / n);
    f->top = d->top;
    f->worst = d->worst;
    memcpy(f->worst_at, d->worst_at, sizeof f->worst_at);
    f->late = d->late;
    f->done = !d->late && (d->top < d->s.samples || f->noise <= shot->noise);
    out->moves = going || (job->glows && gpu_shines_go(job->glows));
    return true;
}
static bool tried(GpuCard *c, Mem *keep, const GpuJob *job, GpuDone *out) {
    const Shot *shot = job->shot;
    const Eye *eye = job->eye;
    uint32_t w = shot->size[0], h = shot->size[1];
    *out = (GpuDone){0};
    if (!w || !h) return gpu_no(c, "it is a picture of no size");
    if ((uint64_t)w * h > INT32_MAX) return gpu_no(c, "it is a picture of more pixels than the card counts");
    uint64_t budget = gpu_budget(c);
    if (job->most && job->most < budget) budget = job->most;
    // What another program took meanwhile is not to be had by what is kept here.
    if (gpu_bytes(c) > budget) gpu_free(c);
    gpu_store_next(c, budget * 3 / 5);
    Mem own;
    mem_open(&own);
    GpuLoaded on;
    bool ok = gpu_load(c, job, &own, keep, &on);
    if (ok) {
        GpuSetup s = on.setup;
        s.size[0] = w; s.size[1] = h; s.seed = shot->seed; s.depth = shot->rules.depth;
        s.at = eye->at; s.flat = eye->flat; s.right = eye->right; s.lens = eye->lens; s.up = eye->up; s.focus = eye->focus; s.back = eye->back; s.clamp = shot->rules.clamp;
        memcpy(s.sees, eye->half, sizeof s.sees); memcpy(s.off, eye->off, sizeof s.off);
        s.behind = shot->rules.behind; s.exposure = shot->exposure; s.noise = shot->noise;
        s.samples = shot->samples < 1 ? 1 : few(shot->samples, SAMPLE_MOST);
        eye_pixels(eye, w, s.pixel);
        s.flags |= (shot->rules.caustics ? ON_CAUSTICS : 0) | (shot->rules.world ? ON_SEE_WORLD : 0) | (shot->clean ? ON_CLEANS : 0);
        if (eye->goes) { s.flags |= ON_MOVES | ON_EYE_GOES; s.about = eye->go.about; s.spin = eye->go.spin; s.shift = eye->go.shift; s.pan_x = eye->go.pan[0]; s.pan_y = eye->go.pan[1]; }
        for (uint32_t patches = job->pooled ? PATCHES : 1;; patches *= 8) {
            // With more room for the pool's light it is drawn from the beginning, so that it is the same each time.
            Drawing d = {.c = c, .m = &own, .keep = keep, .job = job, .on = &on, .s = s, .budget = budget, .patches = patches};
            bool more = false;
            ok = drawn(&d, out, &more);
            gpu_landed(&d.run);
            groups_gone(&d);
            if (ok || !more) break;
            if (patches >= MOST_PATCHES) { gpu_no(c, "its light is on more patches than there is room for"); break; }
        }
        out->notes = on.notes;
    }
    vk_fell(&c->vk, &on.over);
    mem_close(&own);
    return ok;
}
bool gpu_draw(GpuCard *c, Mem *m, const GpuJob *job, GpuDone *out) {
    uint64_t had = gpu_bytes(c);
    if (!job->moments.n || job->moments.n % 2 == 0) give_up("an even number of moments");
    for (int i = 0; i < PIPES; i++) c->pace[i] = least(c->pace[i], most(c->pace[i], gpu_pipes[i].pace) * BEGIN);
    c->held = (GpuHeld){1., 0};
    if (job->pieces < 1.) {
        c->held.least = most(job->pieces, GPU_LEAST);
        for (int i = 0; i < PIPES; i++) c->pace[i] *= job->pieces;
    }
    bool ok = tried(c, m, job, out);
    if (!ok && had && !gpu_too_long(&c->held) && vk_well(&c->vk) && !gpu_left(c)) {
        // What was kept from other pictures may be what there was no room beside.
        gpu_free(c);
        c->bad = false;
        ok = tried(c, m, job, out);
    }
    // Of what it was in the middle of nothing is to be taken for whole.
    if (!ok && vk_well(&c->vk)) gpu_free(c);
    return ok;
}
