// Of what lies on the shelf (fuzz_kept.c has the first kinds): what was found of a model before its paint, and a set's pictures. The first byte says which. What is changed at random is now and
// then one that is well, as the part itself writes it.
#include "paint/apply.c"
#include "fuzz/fuzz.h"
#include "mesh/mesh.h"
enum { SIDE = 8 };
static Bytes lies;
#define ZEROES(m, list, want) do { SIZED(m, list, want); memset((list).p, 0, (list).n * sizeof *(list).p); } while (0)
/// In place of paint/shelf.c's (run.sh lets the first of two be the one).
bool shelf_get(Mem *m, const Shelf *s, const char *kind, const ShelfKey *key, Bytes *out) { (void)s; (void)kind; (void)key; *out = (Bytes){0}; bytes_put(m, out, lies.p, lies.n); return true; }
/// And where it pours: into a list.
static Mem *pool;
static Bytes *poured;
void shelf_pour_begin(ShelfPour *p, Shelf *s, const char *kind, const ShelfKey *key) { (void)p; (void)s; (void)kind; (void)key; }
void shelf_pour_end(ShelfPour *p) { (void)p; }
void shelf_pour(ShelfPour *p, Bytes *b) { (void)p; bytes_put(pool, poured, b->p, b->n); b->n = 0; }
void shelf_pour_list(ShelfPour *p, const void *of, size_t n, size_t size) { (void)p; shelf_list(pool, poured, of, n, size); }

static Bytes some(Mem *m, const char *s) { Bytes b = {0}; bytes_put(m, &b, s, strlen(s)); return b; }
/// Two faces of a square.
static Mesh square(Mem *m) {
    V3s at = {0};
    Tris tris = {0};
    for (int i = 0; i < 4; i++) PUSH(m, at, v3((float)(i % 2), (float)(i / 2), 0.f));
    PUSH(m, tris, (Tri){{0, 1, 3}});
    PUSH(m, tris, (Tri){{0, 3, 2}});
    Mesh o = mesh_of_tris(m, at, tris);
    return o;
}
static Baked *found(void) {
    Baked *b = baked_new();
    Mem *m = &b->mem;
    ZEROES(m, b->layout.uv, 6); ZEROES(m, b->layout.flat, 6); ZEROES(m, b->tangent, 6); ZEROES(m, b->layout.piece, 2); ZEROES(m, b->faces, SIDE * SIDE);
    b->faces.p[1] = NONE;
    b->has_high = true;
    ZEROES(m, b->hits, SIDE * SIDE);
    return b;
}
static void well(Mem *m, uint8_t which, Bytes *to) {
    if (!which) { Baked *b = found(); ShelfPour none; pool = m; poured = to; baked_pack(&none, b); drop(KEEP_BAKED, b); return; }
    // As set_write lays it.
    V2s uv = {0};
    V4s tangent = {0};
    ZEROES(m, uv, 6); ZEROES(m, tangent, 6);
    uint64_t n[4] = {1, 0, 0, 1}, files = 1;
    uint32_t flags[3] = {SIDE, 0, 0}, is = 0;
    float f[12] = {0};
    const Bytes png = some(m, "PNG");
    SHELF_LIST(m, to, uv); SHELF_LIST(m, to, tangent); SHELF_ONE(m, to, n); SHELF_ONE(m, to, flags); SHELF_ONE(m, to, f);
    put_text(m, to, "a note");
    SHELF_ONE(m, to, files); SHELF_ONE(m, to, is); SHELF_LIST(m, to, png);
}
size_t LLVMFuzzerCustomMutator(uint8_t *p, size_t n, size_t most_, unsigned seed) {
    if (!n || seed % 61 == 0) {
        Mem m;
        mem_open(&m);
        Bytes b = {0};
        const uint8_t which = (uint8_t)(seed / 61 % 2);
        bytes_put(&m, &b, &which, 1);
        well(&m, which, &b);
        if (b.n <= most_) { copy(p, b.p, b.n); n = b.n; }
        mem_close(&m);
        if (n && seed % 3) return n;
    }
    return LLVMFuzzerMutate(p, n, most_);
}
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    if (!n) return 0;
    Mem m, own;
    mem_open(&m);
    mem_open(&own);
    lies = (Bytes){(uint8_t *)(uintptr_t)(p + 1), n - 1, n - 1};
    if (p[0] % 2) {
        const Shelf shelf = {.dir = "nowhere"};
        const Sheet t = {.size = SIDE};
        Set s = {0};
        if (set_read(&m, &own, &shelf, &t, 6, &s)) { LOOK(s.uv); LOOK(s.tangent); for (size_t i = 0; i < s.maps.files.n; i++) LOOK(s.maps.files.p[i].png); }
    } else {
        const Mesh of = square(&m);
        for (int high = 0; high < 2; high++) {
            Baked *b = baked_new();
            if (baked_unpack(b, &(ShelfRead){p + 1, n - 1}, &of, SIDE, high ? &of : NULL)) {
                LOOK(b->faces); LOOK(b->layout.uv);
                // What asks by these looks no more whether it is there.
                for (size_t i = 0; i < b->hits.n; i++) if (b->hits.p[i].face != NONE && b->hits.p[i].face >= faces_of(&of)) give_up("a hit on a face that is not there");
                for (size_t i = 0; i < b->layout.piece.n; i++) if (b->layout.piece.p[i] != NONE && b->layout.piece.p[i] >= faces_of(&of)) give_up("a piece that is none");
            }
            drop(KEEP_BAKED, b);
        }
    }
    mem_close(&own);
    mem_close(&m);
    return 0;
}
