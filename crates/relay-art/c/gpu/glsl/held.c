// The new programs held against the old ones (held.sh builds this twice, with the programs of gpu/spirv and with those of gpu/glsl/spirv):
//   held <from> <to> <file> [plain]     draws the made-up pictures of gpu/test.c by these seeds on whatever card there is (RELAY_ART_GPU=any), and
//                                       writes down all that came back, and what each program left in its lists, word for word
// `plain`: balls, lamps and a sky alone. Without: air, smoke, hair, effects, covers, water too, all of numbers that no recipe makes.
#define main test_main
#include "gpu/test.c"
#undef main

static const char *const ROOM[ROOMS] = {"sums", "wants", "list", "tiles", "pool sums", "pool", "counts", "rooms", "boxes", "ways", "unsure", "tint", "tint2", "light", "light2", "dim",
    "dim2", "told", "hair boxes", "setup", "insts", "geos", "mats", "lamps", "air", "asks", "read", "read counts", "read rooms"};
/// One list: whose it is, its name, how many words, the words.
static void note(FILE *f, uint32_t seed, const char *name, const void *p, size_t words) {
    char head[24] = {0};
    snprintf(head, sizeof head, "%s", name);
    uint32_t n[2] = {seed, (uint32_t)words};
    must(fwrite(n, 4, 2, f) == 2 && fwrite(head, 1, sizeof head, f) == sizeof head && fwrite(p, 4, words, f) == words, "written");
}
/// Whether each program is without what its kind of picture is without: base.glsl's five constants, as pack.py wrote them.
static uint32_t kinds(void) {
    uint32_t n = 0;
    Mem own;
    mem_open(&own);
    for (int p = 0; p < PIPES; p++) for (uint32_t with = 0; with < WITHS; with++) {
        const uint32_t want = gpu_alike((Pipe)p, with);
        const Ids w = gpu_words(&own, (Pipe)p, want);
        uint32_t of[WITHS], many = 0;                                                             // id of each constant by its number
        for (size_t i = 5; i < w.n; i += AT(w, i) >> 16) {
            const uint32_t op = AT(w, i) & 0xffff;
            if (op == 71 && AT(w, i + 2) == 1) { SPOT(of, AT(w, i + 3)) = AT(w, i + 1); many++; }     // OpDecorate, SpecId
            if (op != 48 && op != 49) continue;                                                   // OpSpecConstantTrue, OpSpecConstantFalse
            for (uint32_t k = 0; k < many; k++) if (SPOT(of, k) == AT(w, i + 2)) { must((op == 48) == (want >> k & 1), "a program is with what it should be without: pack.py and gpu_alike"); n++; }
        }
    }
    mem_close(&own);
    return n;
}
int main(int argc, char **argv) {
    if (argc < 4) return 2;
    ready();
    plain = argc > 4;
    fprintf(stderr, "%u constants are as they should be\n", kinds());
    char name[256];
    Wrong w;
    if (!gpu_name(name, &w)) { fprintf(stderr, "no card: %s\n", w.why); return 1; }
    FILE *f = fopen(argv[3], "wb");
    must(f != NULL, "a file");
    uint32_t drawn = 0, all = 0;
    for (uint32_t seed = (uint32_t)atoi(argv[1]); seed < (uint32_t)atoi(argv[2]); seed++, all++) {
        Mem mem;
        mem_open(&mem);
        Set o;
        uint32_t s = seed;
        set(&mem, &o, &s, false);
        o.shot.until = 0.;
        GpuDone d;
        const double from = shoot_now();
        w.why[0] = 0;
        const bool is = gpu_film(&mem, &o.job, &d, &w);
        fprintf(stderr, "%u: %s, %.1f s: %zu lights,%s%s%s%s%s%s\n", seed, is ? "drawn" : w.why, shoot_now() - from, o.job.n, o.job.air ? " air" : "", o.job.far ? " far" : "", o.job.glows ? " glows" : "", o.job.hair ? " hair" : "", o.job.moments.n > 1 ? " moves" : "", o.job.pooled ? " pool" : "");
        note(f, seed, is ? "drawn" : "not drawn", NULL, 0);
        if (is) {
            drawn++;
            const Film *m = &d.film;
            note(f, seed, "film light", m->light.p, m->light.n * 3); note(f, seed, "film clear", m->clear.p, m->clear.n); note(f, seed, "film subject", m->subject.p, m->subject.n);
            note(f, seed, "film shade", m->shade.p, m->shade.n * 2); note(f, seed, "film glow", m->glow.p, m->glow.n * 3);
            for (size_t i = 0; i < d.motes.n; i++) if (d.motes.p[i].is) note(f, seed, "mote", &d.motes.p[i].mote, sizeof(Mote) / 4);
            note(f, seed, "relief", d.relief.normal.px.p, d.relief.normal.px.n * 4); note(f, seed, "relief deep", d.relief.depth.px.p, d.relief.depth.px.n * 4);
            for (uint32_t k = 0; k < ROOM_SETUP; k++) {
                const uint64_t n = gpu_seen(k, 0, NULL);
                Bytes room = {0};
                if (!n || n > 64 << 20) continue;
                SIZED(&mem, room, n);
                if (gpu_seen(k, n, room.p) == n) note(f, seed, ROOM[k], room.p, n / 4);
            }
        }
        mem_close(&mem);
        GpuCard *c = gpu_hold(NULL, &w);
        if (!c) continue;
        for (int p = 0; p < PIPES; p++) for (int k = 0; k < WITHS; k++) if (c->pipes.made[p][k]) { fprintf(stderr, "ran %s\n", gpu_pipes[p].entry); break; }
        gpu_let(c);
    }
    fclose(f);
    printf("%u of %u drawn on %s\n", drawn, all, name);
    return 0;
}
