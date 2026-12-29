// One put together, no more finely than its triangles allow, and each of its stuffs as a mesh.
#include "fish/work.h"
#include "fish/kept.h"

static Fish begun(Mem *m, const RFish *r, float fine, bool plain) {
    size_t cap = 0; FishBuilt *b = mem_grow(m, NULL, &cap, 1, sizeof *b); const FishKind *k = fish_kind(r->kind);
    if (!k) give_up("a fish: no such kind");
    *b = (FishBuilt){.size = (float)r->long_};
    return (Fish){.m = m, .r = r, .k = k, .b = b, .fine = fine, .plain = plain};
}
static void put(Fish *f) {
    switch (f->k->build) { case FISH_FINNED: body_finned(f); break; case FISH_DISC: body_disc(f); break; case FISH_ARMED: body_armed(f); break; case FISH_BELL: body_bell(f); break; }
    f->b->front = f->at;
}
static size_t faces(const FishBuilt *b) { size_t n = 0; for (int s = 0; s < FISH_STUFFS; s++) n += b->part[s].tris.n; return n; }
static FishBuilt *sized(Mem *m, const RFish *r, bool plain) {
    static const float FINE[] = {2.6f, 2.2f, 1.9f, 1.65f, 1.45f, 1.28f, 1.14f, 1.f, 0.88f, 0.77f, 0.68f, 0.6f, 0.52f, 0.45f, 0.38f, 0.32f, 0.26f, 0.2f}; float fine = 0.16f;
    // What is too fine is made to one side and thrown away.
    for (size_t i = 0; i < COUNT(FINE); i++) {
        Mem work; mem_open(&work);
        Fish f = begun(&work, r, FINE[i], plain); put(&f);
        const size_t n = faces(f.b); mem_close(&work);
        if (n <= r->tris) { fine = FINE[i]; break; }
    }
    Fish f = begun(m, r, fine, plain); put(&f);
    for (size_t i = 0; i < f.b->bones.n; i++) f.b->bones.p[i].at = mul(f.b->bones.p[i].at, f.b->size);
    for (int s = 0; s < FISH_STUFFS; s++) for (size_t v = 0; v < f.b->part[s].at.n; v++) f.b->part[s].at.p[v] = mul(f.b->part[s].at.p[v], f.b->size);
    return f.b;
}
const FishBuilt *fish_built(Mem *m, const RFish *r) { return sized(m, r, false); }
const FishBuilt *body_plain(Mem *m, const RFish *r) { return sized(m, r, true); }

bool fish_make(Mem *m, const RFishPiece *r, const FishBuilt *b, unsigned threads, Mesh *out, const char **why) {
    (void)threads;
    if (r->piece >= FISH_STUFFS || !b->part[r->piece].tris.n) { *why = "there is nothing of it in that stuff"; return false; }
    const FishPart *p = &b->part[r->piece]; Mesh o = mesh_of_tris(m, p->at, p->tris); Floats none = {0};
    SIZED(m, none, p->tris.n);
    const Data wear = {.kind = OF_F32, .f32 = none};
    mesh_set(m, &o, "wear", BY_FACE, &wear);
    for (int k = 0; k < SEA_MARKS; k++) { const Data d = {.kind = OF_F32, .f32 = p->mark[k]}; mesh_set(m, &o, SPOT(fish_MARKS, k), BY_POINT, &d); }
    for (int c = 0; c < 4; c++) {
        Floats by = {0};
        for (size_t v = 0; v < p->hang.n; v++) { const Share s = p->hang.p[v].c[c]; PUSH(m, by, (float)s.bone + leastf(s.by, 1.f) * 0.999f); }
        const Data d = {.kind = OF_F32, .f32 = by}; mesh_set(m, &o, SPOT(fish_HANGS, c), BY_POINT, &d);
    }
    *out = o;
    return true;
}
/// Which of its parts there are, without building it again for each: a kind has all it has whatever its size.
bool fish_has(const FishKind *k, FishStuff s) {
    switch (s) {
        case FISH_SKIN: return k->build != FISH_BELL;
        case FISH_EYE: return k->build != FISH_BELL;
        case FISH_FIN: for (size_t i = 0; i < COUNT(k->fin); i++) if (k->fin[i].from > 0.f && !k->fin[i].flesh) return true; return k->build == FISH_BELL;
        case FISH_MOUTH: return k->mouth[0] > 0.f || !strcmp(k->name, "manta") || k->build == FISH_BELL;
        case FISH_TEETH: return k->teeth > 0 || !strcmp(k->name, "whale") || !strcmp(k->name, "ray") || k->build == FISH_ARMED;
        case FISH_STUFFS: break;
    }
    return false;
}
const char *fish_asked(Mem *m, const RFishPiece *p, FishKepts *kept, Mem *long_, pthread_mutex_t *lock, unsigned threads, Mesh *out) {
    const FishBuilt *b = NULL; const char *why = NULL;
    if (p->shoal) return shoal_make(m, p, threads, out, &why) ? NULL : why;
    pthread_mutex_lock(lock);
    for (size_t i = 0; i < kept->n && !b; i++) if (recipe_same(recipe_way_RFish(), &kept->p[i].of, &p->fish)) b = kept->p[i].built;
    if (!b) { b = fish_built(long_, &p->fish); PUSH(long_, *kept, ((FishKept){p->fish, b})); }
    pthread_mutex_unlock(lock);
    return fish_make(m, p, b, threads, out, &why) ? NULL : why;
}
