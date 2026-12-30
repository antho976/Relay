// What lies on the shelf, spoilt, and a whole recipe that comes upon it: the calls of the daemon over a few small ones, whose files on the shelf are changed
// between two of them. Its sum is put right again most times, as after a bug in what wrote it, so all that reads such a file is handed it in the midst of its
// work, with the model it is of (fuzz_kept.c, fuzz_baked.c and their like hand each to its reader alone). Where the sum is left wrong the file has to be as if
// it were not there. What is changed: [the recipe][the file][two bytes: which of the others are not there][how], and then eight bytes a change.
#include "fuzz/fuzz.h"
#include "fuzz/fuzz_work.h"
#include "make/in.h"
#include "far/far.h"
#include "service/in.h"
#include "paint/shelf.h"
static const struct { const char *recipe, *ask; } STORIES[] = {
    {"a = Asset(\"SM_A\")\na.add(solid.box((.2, .2, .1)).bevel(.01), \"Oak\")\na.texture(size=64, mats={\"Oak\": tex.like(\"oak\")}, high=[solid.box((.2, .2, .1)).bevel(.02)])\na.done()\n", "\"op\":\"build\",\"recipe\":\"r.star\""},
    {"a = Asset(\"SM_A\")\na.add(solid.box((.2, .2, .1)).bevel(.01), \"Oak\")\na.lathe([(0, .1), (.02, .1), (.02, .3), (0, .3)], \"Steel\")\na.texture(size=64, mats={\"Oak\": tex.like(\"oak\"), \"Steel\": tex.like(\"steel\")})\na.done()\n", "\"op\":\"view\",\"recipe\":\"r.star\",\"asset\":\"SM_A\",\"size\":24"},
    {"c = solid.clay(seen=\"right\", unit=.01, at=(16, 26), fine=.03).ball((16, 16), 8).ball((22, 16), 3, mark=\"nose\")\na = Asset(\"SM_Egg\")\na.add(c, \"Clay\")\na.done()\n", "\"op\":\"check\",\"path\":\"r.star\""},
    {"tex.tile(\"T_A\", tex.like(\"bark\", kind=\"oak\"), size=64, metres=1)\n", "\"op\":\"build\",\"recipe\":\"r.star\""},
    {"f = Figure(\"SK_B\")\nf.bone(\"root\").bone(\"pelvis\", \"root\", at=(0, 0, 1)).bone(\"spine\", \"pelvis\", at=(0, 0, 1.3))\nf.add(solid.box((.3, .2, .6), at=(0, 0, 1.2)), \"Cloth\", bone=\"pelvis\")\nc = f.clip(\"Bow\", 1, fps=10)\nc.key(0, \"spine\", (0, 0, 0)).key(1, \"spine\", (30, 0, 0))\nf.done()\n", "\"op\":\"build\",\"recipe\":\"r.star\""},
    {"a = Asset(\"SM_L\")\na.add(world.terrain(size=20, res=33, seed=3), \"Land\")\na.done()\n", "\"op\":\"query\",\"recipe\":\"r.star\",\"q\":{\"bbox\":\"SM_L\"}"},
    {"a = Asset(\"SM_P\")\na.box((.1, .1, .1), (0, 0, .05), \"Oak\")\na.done()\nput(\"SM_P\", (1, 0, 0))\nput(\"SM_P\", (2, 0, 0), 30)\n", "\"op\":\"export\",\"recipe\":\"r.star\",\"dir\":\"out\""},
    {"f = Figure(\"SK_P\")\nf.bone(\"root\").bone(\"pelvis\", \"root\", at=(0, 0, 1))\nf.add(solid.box((.3, .2, .6), at=(0, 0, 1.2)), \"Oak\", bone=\"pelvis\")\nf.texture({\"Oak\": tex.like(\"oak\")}, size=64)\nf.done()\n", "\"op\":\"rig\",\"path\":\"r.star\""},
};
enum { STORY = sizeof STORIES / sizeof *STORIES, HEAD_ = 5, CHANGE = 8 };
typedef struct { const char *path; Bytes b; } ShelfLies;
LIST(ShelfLies, ShelfLieList);
static struct { ShelfLieList l; bool made, ok; } stories[STORY];
static void raw(const char *path, const uint8_t *p, size_t n) {
    FILE *f = fopen(path, "wb");
    if (!f || (n && fwrite(p, 1, n, f) != n) || fclose(f)) give_up("no file");
}
/// A daemon that has just begun: it knows nothing but what lies there, and writes down all it makes.
static const Tree *asked(Mem *m, size_t of, const char *shelf) {
    Service *s = service_open(&(ServiceSet){.threads = 1, .shelf = shelf, .keep = 1});
    MakeTool *t = make_open(&(MakeSet){.threads = 1, .shelf = shelf, .cap = (uint64_t)1 << 30});
    t->stand = afar_stand;
    make_worth(t, 0.);
    s->idle[0].t = t;
    s->idle[0].threads = 1;
    work_put("r.star", STORIES[of].recipe, strlen(STORIES[of].recipe));
    JsonWrong w;
    const char *ask = jot_fmt(m, "{%s,\"root\":\"%s\"}", STORIES[of].ask, work_root);
    const Tree *q = jot_read(m, (Text){ask, strlen(ask)}, &w);
    if (!q) give_up(w.why);
    const Tree *a = service_handle(s, m, q, -1);
    if (a->kind != JSON_OBJECT || !(jot_yes(jot_get(a, "ok")) || jot_get(jot_get(a, "error"), "message")->kind == JSON_TEXT)) give_up("no answer");
    work_told(m, a);
    service_close(s);
    work_gone(jot_fmt(m, "%s/out", work_root));
    work_gone(jot_fmt(m, "%s/.relay-art", work_root));
    return a;
}
static void lying(Mem *m, const char *dir, ShelfLieList *to) {
    DIR *d = opendir(dir);
    for (struct dirent *e; d && (e = readdir(d));) {
        const char *at = jot_fmt(m, "%s/%s", dir, e->d_name);
        struct stat s;
        if (e->d_name[0] == '.' || stat(at, &s)) continue;
        if (S_ISDIR(s.st_mode)) { lying(m, at, to); continue; }
        ShelfLies l = {.path = at};
        Wrong w;
        if (!file_load(m, at, (size_t)1 << 30, &l.b, &w)) give_up(w.why);
        PUSH(m, *to, l);
    }
    if (d) closedir(d);
}
static int by_path(const void *a, const void *b) { return strcmp(((const ShelfLies *)a)->path, ((const ShelfLies *)b)->path); }
static const char *shelf_of(Mem *m, size_t of) { return jot_fmt(m, "%s/shelf-%zu", work_dir, of); }
static void begin(size_t of) {
    if (stories[of].made) return;
    work();
    const char *shelf = shelf_of(&work_mem, of);
    stories[of].ok = jot_yes(jot_get(asked(&work_mem, of, shelf), "ok"));
    if (!stories[of].ok) give_up(jot_fmt(&work_mem, "story %zu is not well", of));
    lying(&work_mem, shelf, &stories[of].l);
    qsort(stories[of].l.p, stories[of].l.n, sizeof(ShelfLies), by_path);
    if (!stories[of].l.n) give_up("nothing lies on the shelf");
    if (getenv("FUZZ_TELL")) for (size_t i = 0; i < stories[of].l.n; i++) fprintf(stderr, "%zu %zu %zu %s\n", of, i, stories[of].l.p[i].b.n, stories[of].l.p[i].path);
    stories[of].made = true;
}
static uint32_t four(const uint8_t *p) { uint32_t x; memcpy(&x, p, 4); return x; }
static void changed(Mem *m, Bytes *b, const uint8_t *c) {
    static const uint32_t ODD[] = {0, 1, 2, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF, 0x7FC00000, 0x7F800000, 0xFF800000, 0x3F800000, 0x10000, 0xFFFF, 0x00800000};
    // The first ones are looked at most: there lie the lengths.
    const uint32_t at_ = four(c);
    const size_t n = b->n, at = n ? (c[4] & 128 ? at_ % 256 : at_) % n : 0;
    const uint32_t by = ODD[c[5] % (sizeof ODD / sizeof *ODD)];
    if (!n) return;
    switch (c[4] % 8) {
        case 0: b->p[at] = c[5]; break;
        case 1: b->p[at] ^= (uint8_t)(1 << c[5] % 8); break;
        case 2: b->n = at; break;
        case 3: { uint32_t x; if (at / 4 * 4 + 4 > n) break; memcpy(&x, b->p + at / 4 * 4, 4); x += (uint32_t)(int8_t)c[5]; memcpy(b->p + at / 4 * 4, &x, 4); break; }
        case 4: case 5: if (at / 4 * 4 + 4 <= n) memcpy(b->p + at / 4 * 4, &by, 4); break;
        case 6: { const size_t k = c[5] + 1u, from = ((size_t)c[6] | (size_t)c[7] << 8) * 4 % n; if (at + k <= n && from + k <= n) memmove(b->p + at, b->p + from, k); break; }
        default: { static const uint8_t NOTHING[256]; bytes_put(m, b, NOTHING, c[5] + 1u); memmove(b->p + at + c[5] + 1, b->p + at, n - at); }
    }
}
size_t LLVMFuzzerCustomMutator(uint8_t *p, size_t n, size_t most_, unsigned seed) {
    if (n < HEAD_ + CHANGE || seed % 97 == 0) {
        const uint32_t x = seed * 2654435761u;
        if (most_ < HEAD_ + CHANGE) return n;
        for (size_t i = 0; i < HEAD_ + CHANGE; i++) p[i] = (uint8_t)((x ^ (seed >> i)) * (2 * i + 1) >> 11);
        return HEAD_ + CHANGE;
    }
    n = LLVMFuzzerMutate(p, n, most_);
    return n < HEAD_ ? HEAD_ : n;
}
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    if (n < HEAD_) return 0;
    const size_t of = p[0] % STORY;
    begin(of);
    const ShelfLieList *l = &stories[of].l;
    const size_t is = p[1] % l->n;
    const unsigned gone = (unsigned)p[2] | (unsigned)p[3] << 8;
    const bool sum = p[4] % 8 != 0;
    Mem m;
    mem_open(&m);
    Bytes b = {0};
    bytes_put(&m, &b, l->p[is].b.p, l->p[is].b.n);
    if (sum) b.n -= 32;
    for (size_t i = HEAD_, many = 0; i + CHANGE <= n && many < 16; i += CHANGE, many++) changed(&m, &b, p + i);
    if (sum) { const ShelfKey tag = shelf_tag(b.p, b.n, l->p[is].path); bytes_put(&m, &b, tag.b, sizeof tag.b); }
    raw(l->p[is].path, b.p, b.n);
    // Whoever finds the finished one looks for nothing it was made of.
    for (size_t i = 0; i < l->n; i++) if (i != is && gone >> i % 16 & 1) unlink(l->p[i].path);
    const bool ok = jot_yes(jot_get(asked(&m, of, shelf_of(&m, of)), "ok"));
    if (!sum && !ok) give_up("a file whose sum is wrong was read");
    // As it was, and nothing more.
    ShelfLieList now = {0};
    lying(&m, shelf_of(&m, of), &now);
    for (size_t i = 0; i < now.n; i++) unlink(now.p[i].path);
    for (size_t i = 0; i < l->n; i++) raw(l->p[i].path, l->p[i].b.p, l->p[i].b.n);
    mem_close(&m);
    return 0;
}
