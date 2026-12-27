// What stays on the card from one picture to the next: the lists meshes are made of, pictures, maps of the world, and the trees rays go
// down. All lists lie in one buffer, the heap, so that a program reads any of them by a number. A list is known by what is in it, so that a
// model read from its file again is not sent again. The C of src/render/gpu/store.rs.
#include "gpu/in.h"
#include "other/blake3/blake3.h"

#define FIRST ((uint64_t)16 << 20)
/// Of lists and of trees each, how many bytes that the last picture had no use for are kept for one that may.
#define KEPT ((uint64_t)512 << 20)

GpuKey gpu_key(const void *a, size_t an, const void *b, size_t bn) {
    blake3_hasher h;
    GpuKey k;
    blake3_hasher_init(&h);
    if (an) blake3_hasher_update(&h, a, an);
    if (bn) blake3_hasher_update(&h, b, bn);
    blake3_hasher_finalize(&h, k.b, sizeof k.b);
    return k;
}
#define FIND(list, k) ({ __auto_type l_ = &(list); size_t f_ = SIZE_MAX; for (size_t i_ = 0; i_ < l_->n; i_++) if (!memcmp(&l_->p[i_].key, (k), sizeof(GpuKey))) { f_ = i_; break; } f_; })
#define DROP(list, i) do { __auto_type of_ = &(list); AT(*of_, i) = of_->p[of_->n - 1]; of_->n--; } while (0)

static bool full(GpuCard *c) { return gpu_no(c, "the scene needs more than the %llu MB that are to be had of the graphics card's memory", (unsigned long long)(c->store.most >> 20)); }
void gpu_store_open(GpuCard *c) {
    GpuStore *s = &c->store;
    uint32_t words = (uint32_t)(FIRST / 4) / GPU_STEP * GPU_STEP;
    s->heap = vk_room(&c->vk, (uint64_t)words * 4, VK_LISTS);
    s->free.n = s->own.n = s->lists.n = s->trees.n = 0;
    PUSH(&c->mem, s->free, (VkGap){0, words});
    s->now = s->most = 0;
}
void gpu_store_empty(GpuCard *c) {
    GpuStore *s = &c->store;
    for (size_t i = 0; i < s->trees.n; i++) vk_fell(&c->vk, &AT(s->trees, i).tree);
    vk_let(&c->vk, &s->heap);
    gpu_store_open(c);
}
uint64_t gpu_store_bytes(const GpuCard *c) {
    uint64_t sum = c->store.heap.size;
    for (size_t i = 0; i < c->store.trees.n; i++) sum += c->store.trees.p[i].bytes;
    return sum;
}

static void give(GpuCard *c, uint32_t at, uint32_t words) {
    VkGaps *f = &c->store.free;
    size_t i = 0;
    while (i < f->n && AT(*f, i).from < at) i++;
    PUSH(&c->mem, *f, (VkGap){0});
    VkGap *g = f->p;
    memmove(g + i + 1, g + i, (f->n - 1 - i) * sizeof *g);
    g[i] = (VkGap){at, words};
    if (i + 1 < f->n && g[i].from + g[i].many == g[i + 1].from) { g[i].many += g[i + 1].many; memmove(g + i + 1, g + i + 2, (f->n - i - 2) * sizeof *g); f->n--; }
    if (i > 0 && g[i - 1].from + g[i - 1].many == g[i].from) { g[i - 1].many += g[i].many; memmove(g + i, g + i + 1, (f->n - i - 1) * sizeof *g); f->n--; }
}
static bool take(GpuCard *c, uint32_t words, uint32_t *at) {
    VkGaps *f = &c->store.free;
    for (size_t i = 0; i < f->n; i++) {
        VkGap *g = &AT(*f, i);
        if (g->many < words) continue;
        *at = g->from;
        *g = (VkGap){g->from + words, g->many - words};
        if (!g->many) { memmove(g, g + 1, (f->n - 1 - i) * sizeof *g); f->n--; }
        return true;
    }
    return false;
}
static void list_gone(GpuCard *c, size_t i) { GpuKept k = AT(c->store.lists, i); DROP(c->store.lists, i); give(c, k.at, k.words); }
static void tree_gone(GpuCard *c, size_t i) { vk_fell(&c->vk, &AT(c->store.trees, i).tree); DROP(c->store.trees, i); }
/// The oldest of those not needed for this picture, of like ones the first by name.
#define OLDEST(list, now) ({ __auto_type o_ = &(list); size_t b_ = SIZE_MAX; for (size_t j_ = 0; j_ < o_->n; j_++) if (o_->p[j_].used < (now) && (b_ == SIZE_MAX || o_->p[j_].used < o_->p[b_].used || (o_->p[j_].used == o_->p[b_].used && memcmp(&o_->p[j_].key, &o_->p[b_].key, sizeof(GpuKey)) < 0))) b_ = j_; b_; })

void gpu_store_next(GpuCard *c, uint64_t most_) {
    GpuStore *s = &c->store;
    s->now++;
    s->most = most_;
    for (size_t i = 0; i < s->own.n; i++) give(c, AT(s->own, i).from, AT(s->own, i).many);
    s->own.n = 0;
    // What the last picture had no use for goes, the oldest first, until no more than so much of all is left.
    uint64_t left = 0;
    for (size_t i = 0; i < s->trees.n; i++) left += s->trees.p[i].bytes;
    for (size_t i; left > KEPT && (i = OLDEST(s->trees, s->now - 1)) != SIZE_MAX;) { left -= AT(s->trees, i).bytes; tree_gone(c, i); }
    left = 0;
    for (size_t i = 0; i < s->lists.n; i++) left += (uint64_t)s->lists.p[i].words * 4;
    for (size_t i; left > KEPT && (i = OLDEST(s->lists, s->now - 1)) != SIZE_MAX;) { left -= (uint64_t)AT(s->lists, i).words * 4; list_gone(c, i); }
    if (s->facts.n > 4096) s->facts.n = 0;
}
/// Lets go of what was longest not needed, a list or a tree; false when all that is left is this picture's.
static bool forget(GpuCard *c) {
    GpuStore *s = &c->store;
    size_t l = OLDEST(s->lists, s->now), t = OLDEST(s->trees, s->now);
    if (l != SIZE_MAX && (t == SIZE_MAX || AT(s->lists, l).used <= AT(s->trees, t).used)) list_gone(c, l);
    else if (t != SIZE_MAX) tree_gone(c, t);
    else return false;
    return true;
}
static bool room(GpuCard *c, uint64_t words, uint32_t *at, uint32_t *n) {
    GpuStore *s = &c->store;
    const uint64_t row = GPU_STEP * 4;
    if (!gpu_well(c)) return false;
    words = ((words ? words : 1) + GPU_STEP - 1) / GPU_STEP * GPU_STEP;
    if (words > UINT32_MAX) return full(c);
    *n = (uint32_t)words;
    while (!take(c, *n, at)) {
        // Larger while there is room for it, else what is old goes.
        uint64_t old = s->heap.size, held = gpu_store_bytes(c) - old, end = 0;
        if (s->free.n) { VkGap g = AT(s->free, s->free.n - 1); if (((uint64_t)g.from + g.many) * 4 == old) end = (uint64_t)g.many * 4; }
        uint64_t need = old - end + words * 4, most_ = s->most > held ? s->most - held : 0;
        if (most_ > c->vk.most_bound) most_ = c->vk.most_bound;
        if (most_ > c->vk.most_room) most_ = c->vk.most_room;
        most_ = most_ / row * row;
        if (need <= most_) {
            uint64_t to = need * 3 / 2 > old * 2 ? need * 3 / 2 : old * 2;
            to = (to < most_ ? to : most_) / row * row;
            VkRoom new = vk_room(&c->vk, to, VK_LISTS);
            if (!new.it) return false;
            vk_copy(&c->vk, &s->heap, 0, &new, 0, old);
            vk_let(&c->vk, &s->heap);
            s->heap = new;
            give(c, (uint32_t)(old / 4), (uint32_t)((to - old) / 4));
        } else if (!forget(c)) return full(c);
    }
    return true;
}
uint32_t gpu_own(GpuCard *c, const void *words, size_t n) {
    uint32_t at, many;
    if (!room(c, n, &at, &many)) return 0;
    PUSH(&c->mem, c->store.own, (VkGap){at, many});
    if (n) vk_write(&c->vk, &c->store.heap, (uint64_t)at * 4, words, n * 4);
    return at;
}
bool gpu_there(GpuCard *c, const GpuKey *key, uint32_t *at) {
    size_t i = FIND(c->store.lists, key);
    if (i == SIZE_MAX) return false;
    AT(c->store.lists, i).used = c->store.now;
    *at = AT(c->store.lists, i).at;
    return true;
}
uint32_t gpu_lay(GpuCard *c, const GpuKey *key, const void *p, size_t bytes) {
    uint32_t at, words;
    if (gpu_there(c, key, &at)) return at;
    if (!room(c, bytes / 4 + (bytes % 4 > 0), &at, &words)) return 0;
    if (bytes) vk_write(&c->vk, &c->store.heap, (uint64_t)at * 4, p, bytes);
    PUSH(&c->mem, c->store.lists, (GpuKept){*key, at, words, c->store.now});
    return at;
}
uint32_t gpu_list(GpuCard *c, const void *p, size_t bytes, GpuKey *key) {
    GpuKey k = gpu_key(p, bytes, NULL, 0);
    if (key) *key = k;
    return gpu_lay(c, &k, p, bytes);
}
bool gpu_fact(const GpuCard *c, const GpuKey *key, uint64_t *is) {
    size_t i = FIND(c->store.facts, key);
    if (i != SIZE_MAX) *is = c->store.facts.p[i].is;
    return i != SIZE_MAX;
}
void gpu_know(GpuCard *c, const GpuKey *key, uint64_t is) { PUSH(&c->mem, c->store.facts, (GpuFact){*key, is}); }
VkTree *gpu_grown(GpuCard *c, const GpuKey *key) {
    size_t i = FIND(c->store.trees, key);
    if (i == SIZE_MAX) return NULL;
    AT(c->store.trees, i).used = c->store.now;
    return &AT(c->store.trees, i).tree;
}
bool gpu_plant(GpuCard *c, const GpuKey *key, const VkFaces *parts, uint32_t n) {
    uint64_t bytes = 0;
    if (!gpu_well(c)) return false;
    for (uint32_t i = 0; i < n; i++) bytes += (uint64_t)parts[i].faces * GPU_TREE;
    while (gpu_store_bytes(c) + bytes > c->store.most) if (!forget(c)) return full(c);
    VkTree t = vk_tree(&c->vk, parts, n, 0);
    if (!t.it) return false;
    PUSH(&c->mem, c->store.trees, (GpuGrown){*key, t, bytes, c->store.now});
    return true;
}
