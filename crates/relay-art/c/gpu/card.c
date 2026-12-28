// The graphics card: found and opened when a picture first needs it, once for as long as the program runs, and its memory given back when
// nothing was drawn for a while. The C of src/render/gpu/card.rs.
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>
#include "gpu/in.h"

/// After so many seconds without a picture all that is on the card is let go of.
#define QUIET 20.
/// Of the memory that is free, how much one picture may take with all that is kept for the next: the desktop, a game or an engine has the rest.
#define SHARE .6
#define STUCK 20.
#define ENDS "the program ends"

static void nap(int ms) { nanosleep(&(struct timespec){ms / 1000, ms % 1000 * 1000000L}, NULL); }

// ------------------------------------------------------------------ what it is told and says
bool gpu_well(const GpuCard *c) { return !c->bad && vk_well(&c->vk); }
bool gpu_no(GpuCard *c, const char *how, ...) {
    if (c->bad) return false;
    va_list a;
    va_start(a, how);
    vsnprintf(c->no.why, sizeof c->no.why, how, a);
    va_end(a);
    c->bad = true;
    return false;
}
bool gpu_left(const GpuCard *c) { return c->stop && c->stop->stop && c->stop->stop(c->stop->of); }

/// Milliseconds from where the next pieces are smaller, below what keeps the card busy too.
#define LONG 200.
/// A piece took so long. The driver takes the card away from who holds it for seconds, and until then the desktop stands still: so many of
/// the smallest that took five times as long, and the picture is not for the card.
bool gpu_took(GpuHeld *h, double ms, Wrong *w) {
    if (ms <= LONG) {
        h->slow = 0;
        if (ms < LONG / 10.) h->least = least(h->least * 1.25, 1.);
        return true;
    }
    h->slow = h->least <= GPU_LEAST && ms > LONG * 5. ? h->slow + 1 : 0;
    h->least = most(h->least / 4., GPU_LEAST);
    return gpu_too_long(h) ? file_wrong(w, "even the smallest piece of its work holds the graphics card for %.1f s", ms / 1e3) : true;
}

// ------------------------------------------------------------------ its memory
uint64_t gpu_bytes(const GpuCard *c) {
    uint64_t sum = gpu_store_bytes(c);
    for (int i = 0; i < ROOMS; i++) sum += c->rooms[i].size;
    return sum;
}
uint64_t gpu_budget(const GpuCard *c) {
    uint64_t whole, used;
    vk_memory(&c->vk, &whole, &used);
    return (uint64_t)((double)((whole > used ? whole - used : 0) + gpu_bytes(c)) * SHARE);
}
void gpu_free(GpuCard *c) {
    for (int i = 0; i < ROOMS; i++) vk_let(&c->vk, &c->rooms[i]);
    gpu_store_empty(c);
    vk_rest(&c->vk);
}
VkRoom gpu_room(GpuCard *c, GpuWhat name, uint64_t bytes) {
    VkRoom *r = &c->rooms[name];
    // A list of none is still one the program could read a first of.
    bytes = ((bytes > 256 ? bytes : 256) + 15) / 16 * 16;
    // Far too large a one is a large picture's, long done.
    if (r->size < bytes || r->size > bytes * 8 + (1 << 24)) {
        // Too much for this card's programs is no fault of the card, which would be let go of and, the second time, left alone.
        if (name < ROOM_READ && bytes > c->vk.most_bound) { gpu_no(c, "a list of %llu MB is more than a program of it reads", (unsigned long long)(bytes >> 20)); return (VkRoom){0}; }
        vk_let(&c->vk, r);
        if (gpu_well(c)) *r = vk_room(&c->vk, bytes, name >= ROOM_READ ? VK_BACK : VK_LISTS);
    }
    return *r;
}
VkRoom gpu_filled(GpuCard *c, GpuWhat name, const void *p, uint64_t bytes) {
    VkRoom r = gpu_room(c, name, bytes);
    if (r.it && bytes) vk_write(&c->vk, &r, 0, p, bytes);
    return r;
}
const void *gpu_read(GpuCard *c, GpuWhat name, const GpuPart *parts, size_t n) {
    uint64_t all = 0, at = 0;
    for (size_t i = 0; i < n; i++) all += parts[i].many;
    VkRoom to = gpu_room(c, name, all);
    if (!gpu_well(c)) return NULL;
    for (size_t i = 0; i < n; i++) { vk_copy(&c->vk, &parts[i].of, parts[i].from, &to, at, parts[i].many); at += parts[i].many; }
    return vk_wait(&c->vk, vk_send(&c->vk), STUCK) ? to.seen : NULL;
}

// ------------------------------------------------------------------ the one there is
/// The one way for work to the card. Shut when the program ends: a program of the card whose code goes away while it runs is a fault of the
/// whole card, the desktop's part of it too.
static pthread_mutex_t door = PTHREAD_MUTEX_INITIALIZER;
static bool shut;
static Vk *_Atomic open_;          // written under `door`; `gpu_open` looks without it, where a program falls too
/// Who holds this has the card, `all` what there is of it.
static pthread_mutex_t slot = PTHREAD_MUTEX_INITIALIZER;
static struct { enum { NEW, NONE, OPEN } is; Wrong why; GpuCard *card; double used; int lost; bool quiet; PFN_vkGetInstanceProcAddr start; } all;

static GpuCard *volatile given_up;
static void card_close(GpuCard *c) {
    pthread_mutex_lock(&door);
    open_ = NULL;
    pthread_mutex_unlock(&door);
    Vk *v = &c->vk;
    // What it is still at has to end first, for its programs go now.
    if (!v->lost && v->sent > v->done) {
        VkSemaphoreWaitInfo ask = {.sType = VK_STRUCTURE_TYPE_SEMAPHORE_WAIT_INFO, .semaphoreCount = 1, .pSemaphores = &v->line, .pValues = &v->sent};
        if (v->WaitSemaphores(v->own, &ask, (uint64_t)5e9) == VK_TIMEOUT) { c->before = given_up; given_up = c; return; }      // left as it is, all of it: see vk_close
        v->done = v->sent;
    }
    gpu_pipes_close(v, &c->pipes);
    for (int i = 0; i < ROOMS; i++) vk_let(v, &c->rooms[i]);
    vk_let(v, &c->store.heap);
    for (size_t i = 0; i < c->store.trees.n; i++) vk_fell(v, &AT(c->store.trees, i).tree);
    vk_close(v);
    mem_close(&c->mem);
    free(c);
}
static GpuCard *card_open(Wrong *w) {
    const char *say = getenv("RELAY_ART_GPU");
    if (say && (!strcmp(say, "0") || !strcmp(say, "off"))) { file_wrong(w, "RELAY_ART_GPU says to leave the graphics card alone"); return NULL; }
    GpuCard *c = calloc(1, sizeof *c);
    if (!c) give_up("out of memory");
    // One that shares the processor's memory and its heat is no help to it; "any" takes a driver that is all processor too, so that the tests
    // hold the programs where there is no card.
    if (!vk_open(&c->vk, say && !strcmp(say, "any"), all.start, w)) { free(c); return NULL; }
    mem_open(&c->mem);
    pthread_mutex_lock(&door);
    bool late = shut;
    if (!late) open_ = &c->vk;
    pthread_mutex_unlock(&door);
    c->vk.door = &door;
    c->vk.shut = &shut;
    gpu_pipes_open(&c->vk, &c->pipes, &c->mem);
    gpu_store_open(c);
    for (int i = 0; i < PIPES; i++) c->pace[i] = gpu_pipes[i].pace;
    c->step = .03;
    c->held = (GpuHeld){1., 0};
    if (!late && vk_well(&c->vk)) return c;
    if (late) file_wrong(w, ENDS); else file_wrong(w, "the graphics card: %s", c->vk.fault.why);
    card_close(c);
    return NULL;
}
/// One thread looks after the card's memory while there is any to look after.
static void *quiet(void *none) {
    (void)none;
    for (;;) {
        nap(1000);
        // Held by a picture: it is not quiet.
        if (pthread_mutex_trylock(&slot)) continue;
        bool more = all.is == OPEN && shoot_now() - all.used < QUIET;
        if (!more) {
            if (all.is == OPEN) gpu_free(all.card);
            all.quiet = false;
        }
        pthread_mutex_unlock(&slot);
        if (!more) return NULL;
    }
}
// ---- with other programs
/// In the file they share: whose turn it is, and how often the card was lost. The first bytes of it are others' (service_lock).
enum { TURN = 4096, LOSSES = 4104 };
static _Atomic int ours;
void gpu_shared(int file) { ours = file; }
bool gpu_open(void) { return open_ != NULL; }
static bool turn(bool take) {
    if (ours <= 0) return true;
    struct flock l = {.l_type = take ? F_WRLCK : F_UNLCK, .l_whence = SEEK_SET, .l_start = TURN, .l_len = 1};
    return !fcntl(ours, F_SETLK, &l) || (errno != EAGAIN && errno != EACCES && errno != EINTR);
}
static int losses(int more) {
    int n = 0;
    if (ours <= 0) return all.lost += more;
    if (pread(ours, &n, sizeof n, LOSSES) != sizeof n) n = 0;
    n += more;
    if (more) (void)!pwrite(ours, &n, sizeof n, LOSSES);
    return n;
}
static const char LOST[] = "the graphics card was lost twice: it is left alone until the program is started again";
/// Lets the next one have it.
static void leave(void) { turn(false); pthread_mutex_unlock(&slot); }
GpuCard *gpu_hold(const Stop *stop, Wrong *w) {
    // Asked for again and again, so that a call that waits here for nobody ends.
    while (pthread_mutex_trylock(&slot)) {
        if (stop && stop->stop && stop->stop(stop->of)) { file_wrong(w, "nobody waits for it any more"); return NULL; }
        nap(3);
    }
    while (!turn(true)) {
        if (stop && stop->stop && stop->stop(stop->of)) { pthread_mutex_unlock(&slot); file_wrong(w, "nobody waits for it any more"); return NULL; }
        nap(3);
    }
    if (all.is == NEW) {
        if (losses(0) > 1) file_wrong(&all.why, LOST); else all.card = card_open(&all.why);
        all.is = all.card ? OPEN : NONE;
    }
    if (all.is == NONE) { *w = all.why; leave(); return NULL; }
    all.card->bad = false;
    all.card->stop = stop;
    return all.card;
}
void gpu_let(GpuCard *c) {
    c->stop = NULL;
    all.used = shoot_now();
    if (!vk_well(&c->vk)) {
        // It did not do as it should: all of it is let go of, and the next picture opens it anew. Twice is no accident of another program's
        // any more, and each time the desktop feels it.
        card_close(c);
        all.card = NULL;
        all.is = losses(1) > 1 ? NONE : NEW;
        if (all.is == NONE) file_wrong(&all.why, LOST);
    } else if (!all.quiet) {
        pthread_t t;
        all.quiet = !pthread_create(&t, NULL, quiet, NULL);
        if (all.quiet) pthread_detach(t);
    }
    leave();
}
void gpu_through(void (*start)(void)) {
    pthread_mutex_lock(&slot);
    if (all.is == OPEN) card_close(all.card);
    all.card = NULL;
    all.is = NEW;
    all.lost = 0;
    all.start = (PFN_vkGetInstanceProcAddr)start;
    pthread_mutex_unlock(&slot);
}
const char *gpu_rest(void) {
    pthread_mutex_lock(&door);
    shut = true;
    Vk *v = open_;
    bool idle = true;
    if (v) {
        // Whoever draws cannot send meanwhile, nor close it.
        VkSemaphoreWaitInfo ask = {.sType = VK_STRUCTURE_TYPE_SEMAPHORE_WAIT_INFO, .semaphoreCount = 1, .pSemaphores = &v->line, .pValues = &v->sent};
        idle = v->WaitSemaphores(v->own, &ask, (uint64_t)5e9) != VK_TIMEOUT;
    }
    pthread_mutex_unlock(&door);
    if (!v) return "not in use";
    if (!idle) return "still at work after 5 s";
    // Whose picture it was at comes to an end where it would send more, but not out of the middle of making a program.
    for (int i = 0; i < 400; i++) {
        if (pthread_mutex_trylock(&slot)) { nap(5); continue; }
        if (all.is == OPEN) card_close(all.card);
        all.card = NULL;
        all.is = NONE;
        file_wrong(&all.why, ENDS);
        pthread_mutex_unlock(&slot);
        return "let go of";
    }
    return "at rest";
}

// ------------------------------------------------------------------ the end of the program
// The driver goes on with new programs in threads of its own, and what one of them works with was taken from under it when a program ended
// soon after. What is asked for last is done first at an end, and the driver asks for things of its own whenever it comes to them: so this
// is asked for by the main thread before `main`, as something of its own that wants to be closed, which the C library sees to before all else.
static void *closes(void *none) { (void)gpu_rest(); return none; }
static void at_end(void *none) {
    (void)none;
    pthread_mutex_lock(&door);
    bool is = open_ != NULL;
    pthread_mutex_unlock(&door);
    pthread_t t;
    // By another thread: what this one had of its own is gone by now.
    if (is && !pthread_create(&t, NULL, closes, NULL)) pthread_join(t, NULL);
}
extern int __cxa_thread_atexit_impl(void (*f)(void *), void *of, void *by);
extern void *__dso_handle;
__attribute__((constructor)) static void first(void) { __cxa_thread_atexit_impl(at_end, NULL, &__dso_handle); }

// ------------------------------------------------------------------ asked for from outside
bool gpu_name(char out[256], Wrong *w) {
    GpuCard *c = gpu_hold(NULL, w);
    if (!c) return false;
    memcpy(out, c->vk.name, sizeof c->vk.name);
    gpu_let(c);
    return true;
}
bool gpu_film(Mem *m, const GpuJob *job, GpuDone *out, Wrong *w) {
    // Time spent on another picture's turn is none of this one's.
    double from = shoot_now();
    *out = (GpuDone){0};
    GpuCard *c = gpu_hold(job->stop, w);
    if (!c) return false;
    Shot shot = *job->shot;
    if (shot.until != 0.) shot.until += shoot_now() - from;
    GpuJob own = *job;
    own.shot = &shot;
    bool ok = gpu_draw(c, m, &own, out) && gpu_well(c);
    // Why the card did not do it says more than what came of that.
    if (!vk_well(&c->vk)) file_wrong(w, "the graphics card: %s", c->vk.fault.why);
    else if (!ok) *w = c->no;
    if (vk_well(&c->vk)) gpu_keep(&c->vk, &c->pipes);
    if (!ok) *out = (GpuDone){0};
    gpu_let(c);
    return ok;
}
uint64_t gpu_seen(uint32_t which, uint64_t room, uint8_t *out) {
    Wrong w;
    GpuCard *c = gpu_hold(NULL, &w);
    if (!c) return 0;
    VkRoom of = which < ROOMS ? c->rooms[which] : c->store.heap;
    uint64_t n = of.size;
    if (n && room == n) {
        const void *got = gpu_read(c, ROOM_READ, &(GpuPart){of, 0, n}, 1);
        if (got) memcpy(out, got, n); else n = 0;
    }
    gpu_let(c);
    return n;
}
