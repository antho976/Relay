// What goes about while the lens is open, and hair as strands: what the card follows as boxes and no triangles. The C of src/render/gpu/goes.rs
// and hair.rs.
//
// The same mesh at an odd number of moments goes straight on from each to the next. A tree of a card holds still, so each part of the time has
// one of its own, of boxes, one for each triangle and as large as its way through that part; which triangle is where a ray meets such a box the
// program works out for the path's own moment (wgsl/walk.wgsl, `met`). A strand's parts lie each in a box of a tree of their own, and beside
// them what each strand and kind of hair is like and how dense it all lies (wgsl/hair.wgsl).
#include "gpu/in.h"
#include "other/blake3/blake3.h"

/// A slanting part of a strand fills next to nothing of the box round it, and a ray through hair is asked of every box it meets: so each part
/// lies in several, end to end, as long as there are no more than this of all of them.
static const uint32_t CUTS[] = {6, 3, 2, 1};
#define MOST_BOXES 9000000u
/// What the program masks hair's tree by.
enum { HAIR_MASK = 16 };

// ------------------------------------------------------------------ what goes about
static const Thing *thing_at(const Moments *moments, size_t k, size_t thing) { return &AT(AT(*moments, k), thing); }
/// Whether any point of a thing is ever so far from where it is in the middle of the time.
bool gpu_goes(const Moments *moments, size_t thing, float least_) {
    const Thing *mid = thing_at(moments, moments->n / 2, thing);
    for (size_t k = 0; k < moments->n; k++) {
        const Thing *t = thing_at(moments, k, thing);
        if (t->mesh->at.p == mid->mesh->at.p && !memcmp(&t->xf, &mid->xf, sizeof t->xf)) continue;
        size_t n = t->mesh->at.n < mid->mesh->at.n ? t->mesh->at.n : mid->mesh->at.n;
        for (size_t i = 0; i < n; i++) if (len(sub(xf_point(&t->xf, t->mesh->at.p[i]), xf_point(&mid->xf, mid->mesh->at.p[i]))) > least_) return true;
    }
    return false;
}
/// Puts one more on the card, a thing at each moment; one more than which it is.
uint32_t gpu_going_add(GpuCard *c, Mem *m, GpuGoing *g, const Moments *moments, size_t thing, GpuGoer goer) {
    for (size_t k = 0; k < moments->n; k++) {
        const Thing *t = thing_at(moments, k, thing);
        uint32_t pos = gpu_list(c, t->mesh->at.p, t->mesh->at.n * sizeof(V3), NULL), ways = GPU_NONE;
        const Layer *l = mesh_layer(t->mesh, "normal");
        if (l && l->data.kind == OF_V3) ways = gpu_list(c, l->data.v3.p, l->data.v3.n * sizeof(V3), NULL);
        for (int i = 0; i < 12; i++) put_d(m, &g->words, t->xf.m[i / 4][i % 4]);
        put_u(m, &g->words, pos); put_u(m, &g->words, ways); put_u(m, &g->words, 0); put_u(m, &g->words, 0);
        for (size_t i = 0; i < t->mesh->at.n; i++) { V3 q = xf_point(&t->xf, t->mesh->at.p[i]); g->lo = lower(g->lo, q); g->hi = upper(g->hi, q); }
    }
    PUSH(m, g->all, goer);
    return (uint32_t)g->all.n;
}
/// Says it all to the program.
void gpu_going_told(GpuCard *c, GpuGoing *g, GpuSetup *s) {
    if (!g->all.n) return;
    float far = 1e-6f;
    for (int k = 0; k < 3; k++) far = mostf(mostf(far, fabsf(g->lo.c[k])), fabsf(g->hi.c[k]));
    // None of its trees reaches into the next, and no ray that is followed in one leaves its place.
    float more = far * 1e-4f;
    for (int k = 0; k < 3; k++) { s->goes_lo.c[k] = g->lo.c[k] - more; s->goes_hi.c[k] = g->hi.c[k] + more; }
    s->steps = g->steps;
    s->goes_wide = (s->goes_hi.c[0] - s->goes_lo.c[0]) * 1.5f;
    s->movers = gpu_own(c, g->words.p, g->words.n);
}
/// Grows its trees and puts them into the picture's, after those that stand still. `boxes`: a list they are made in.
void gpu_going_grow(GpuRun *r, Mem *m, GpuLoaded *on, const GpuSetup *s, const VkRoom *boxes) {
    GpuCard *c = r->card;
    const GpuGoing *g = &on->going;
    LIST(VkGrow, Grows);
    Grows all = {0};
    VkGroup film = gpu_lists(r, boxes);
    SIZED(m, all, g->all.n * g->steps);
    on->goers = NULL;
    size_t cap = 0;
    on->goers = mem_grow(m, NULL, &cap, all.n, sizeof *on->goers);
    uint32_t at = 0;
    for (size_t i = 0; i < all.n && gpu_well(c); i++) {
        const GpuGoer *o = &AT(g->all, i / g->steps);
        uint32_t k = (uint32_t)(i % g->steps), groups = (o->faces + 63) / 64;
        gpu_boxes(r, PIPE_GOES_BOXES, &film, (uint32_t[4]){o->faces, o->inst, k, at * 2}, (uint32_t[3]){groups < 65535 ? groups : 65535, (groups + 65534) / 65535, 1});
        // Or a box may be told of twice, as it happens to come: glass that goes about would take of the light twice.
        AT(all, i) = (VkGrow){.parts = {{.at = boxes->at + (uint64_t)at * GPU_BOX, .faces = o->faces, .boxes = true}}, .n = 1};
        on->goers[i] = vk_tree(&c->vk, AT(all, i).parts, 1, 0);
        on->n_goers = i + 1;
        AT(all, i).tree = &on->goers[i];
        float x = s->goes_wide * (float)(k + 1);
        AT(on->puts, on->still + i) = (VkPut){true, {{1.f, 0.f, 0.f, x}, {0.f, 1.f, 0.f, 0.f}, {0.f, 0.f, 1.f, 0.f}}, o->inst, (uint8_t)(4 | o->seen << 3), on->goers[i].at};
        at += o->faces;
    }
    if (gpu_well(c)) { vk_grow(&c->vk, all.p, all.n); vk_grow_over(&c->vk, &on->over, &on->puts); vk_send(&c->vk); }
    vk_part(&c->vk, &film);
}

// ------------------------------------------------------------------ hair
/// The tree over so many parts: how many boxes it has, how many for each of them, its name, and whether it stands already. Of as many as
/// there is room for.
static bool combed_tree(GpuCard *c, uint32_t many, const GpuKey *of, GpuCombed *out, uint32_t *cuts) {
    if (!gpu_well(c)) return false;
    GpuKey names[4];
    for (int i = 0; i < 4; i++) {
        blake3_hasher h;
        blake3_hasher_init_derive_key(&h, "relay-art hair");
        blake3_hasher_update(&h, of, sizeof *of);
        blake3_hasher_update(&h, &CUTS[i], 4);
        blake3_hasher_finalize(&h, names[i].b, sizeof names[i].b);
    }
#define FEW(i) (CUTS[i] == 1 || (uint64_t)many * CUTS[i] <= MOST_BOXES)
    for (int i = 0; i < 4; i++) if (FEW(i) && gpu_grown(c, &names[i])) { *out = (GpuCombed){many * CUTS[i], names[i], true}; *cuts = CUTS[i]; return true; }
    uint64_t room = c->store.most / 6;
    for (int i = 0; i < 4 && vk_well(&c->vk); i++) {
        uint64_t n = (uint64_t)many * CUTS[i];
        if (!FEW(i) || !(CUTS[i] == 1 || n * (GPU_TREE + GPU_BOX) <= room)) continue;
        // One there is no room for says so, and a smaller one is tried.
        c->bad = false;
        VkFaces f = {.faces = (uint32_t)n, .boxes = true};
        if (gpu_plant(c, &names[i], &f, 1)) { *out = (GpuCombed){(uint32_t)n, names[i], false}; *cuts = CUTS[i]; return true; }
    }
    return false;
}
/// Puts it there, all but its tree where there is none yet: that is grown once the programs run.
bool gpu_combed(GpuCard *c, Mem *m, const GpuHair *h, GpuSetup *s, GpuCombed *out) {
    if (h->n >= (size_t)1 << 27) return gpu_no(c, "its hair has more parts than can be counted");
    // Strips alone are no parts of it: they are met as any triangle is.
    GpuKey key = {0};
    Ids about = {0}, words = {0};
    uint32_t many = (uint32_t)h->n;
    put_u(m, &about, many ? gpu_list(c, h->parts, h->n * sizeof *h->parts, &key) : GPU_NONE);
    put_u(m, &about, many ? gpu_list(c, h->own, h->strands * 16, NULL) : GPU_NONE);
    // Each kind says where its table lies, and all of them lie one after another.
    for (size_t i = 0; i < h->n_kinds; i++) {
        const GpuHairKind *k = &h->kinds[i];
        uint32_t at = gpu_list(c, k->table, k->many * sizeof *k->table, NULL);
        for (int j = 0; j < 24; j++) { if (j == 3) put_u(m, &words, (uint32_t)place((double)k->numbers[3])); else put_f(m, &words, k->numbers[j]); }
        put_u(m, &words, at); put_f(m, &words, k->numbers[24]); put_f(m, &words, k->numbers[25]); put_u(m, &words, 0);
    }
    put_u(m, &about, gpu_own(c, words.p, words.n));
    put_u(m, &about, gpu_list(c, h->at, h->n_at * sizeof *h->at, NULL));
    put_u(m, &about, gpu_list(c, h->open, h->n_open * 4, NULL));
    for (int k = 0; k < 3; k++) put_u(m, &about, (uint32_t)h->cells[k]);
    put_v(m, &about, h->lo); put_f(m, &about, h->cell);
    uint32_t cuts = 1;
    *out = (GpuCombed){0, key, true};
    if (many && !combed_tree(c, many, &key, out, &cuts)) return false;
    put_u(m, &about, cuts);
    s->hair = gpu_own(c, about.p, about.n);
    return gpu_well(c);
}
/// Its place in the tree over all.
VkPut gpu_combed_put(GpuCard *c, const GpuCombed *h) {
    const VkTree *t = gpu_grown(c, &h->key);
    if (!t) give_up("hair without its tree");
    return (VkPut){true, {{1.f, 0.f, 0.f, 0.f}, {0.f, 1.f, 0.f, 0.f}, {0.f, 0.f, 1.f, 0.f}}, 0, HAIR_MASK, t->at};
}
/// Grows its tree and puts it into the picture's, in the place `at`.
void gpu_combed_grow(GpuRun *r, GpuLoaded *on, size_t at, const VkRoom *boxes) {
    enum { ONCE_ = 65535 * 64 };
    GpuCard *c = r->card;
    uint32_t parts = on->hair.parts;
    VkGroup film = gpu_lists(r, boxes);
    for (uint32_t from = 0; from < parts && gpu_well(c); from += ONCE_) {
        uint32_t some = parts - from < ONCE_ ? parts - from : ONCE_;
        gpu_boxes(r, PIPE_HAIR_BOXES, &film, (uint32_t[4]){parts, from, 0, 0}, (uint32_t[3]){(some + 63) / 64, 1, 1});
    }
    if (gpu_well(c)) {
        AT(on->puts, at) = gpu_combed_put(c, &on->hair);
        VkGrow one = {gpu_grown(c, &on->hair.key), {{.at = boxes->at, .faces = parts, .boxes = true}}, 1};
        vk_grow(&c->vk, &one, 1);
        vk_grow_over(&c->vk, &on->over, &on->puts);
        vk_send(&c->vk);
        on->hair.grown = true;
    }
    vk_part(&c->vk, &film);
}
