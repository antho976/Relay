// What stands for others far away, by itself, for the tools that find memory errors and threads that clash (check.sh).
//   test all <recipe>        each stand-in of it on one thread, on eight, and from the shelf: the same to the last byte; and what it says of itself holds
//   test fuzz <recipe> <n>   n times one of its lines, spoilt at random: made, or refused with a reason
//   test race <recipe> <n>   n threads that make it at once with one tool and one shelf
//   test ball <n>            n rays at a ball whose sheet is worked out and not drawn: what the shaders do finds the ball, its faces and its depth
//   test see <side> <..>     what see.c has where some rays go, for far/twin.py, which holds the shaders of both engines against it
//   test sides 1             which side, and which moment, a card that turns has for whoever looks
// run: ball 4000
// run: sides 1
// run: all ../tests/whole/far.star
// run: fuzz ../tests/whole/far.star 60
// threads: race ../tests/whole/far.star 3
#include "far/in.h"
#include "make/make.h"
#include <dirent.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#define SAY(...) do { printf(__VA_ARGS__); exit(1); } while (0)
static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static float unit_(uint32_t *s) { return (float)(next(s) % 65536) / 65536.f; }
static uint64_t hashed(uint64_t h, const void *p, size_t n) { const uint8_t *b = p; for (size_t i = 0; i < n; i++) h = (h ^ b[i]) * 1099511628211u; return h; }

// ---- see.c, held against what is known
static uint8_t byte(float x) { return (uint8_t)(withinf(x, 0.f, 1.f) * 255.f + .5f); }
static Picture blank(Mem *m, size_t side, Rgba **px) {
    Rgbas p = {0};
    SIZED(m, p, side * side);
    *px = p.p;
    return (Picture){.wide = side, .high = side, .px = p.p};
}
/// A ball of `r` metres in the middle: a picture from every side, by its equation.
static void ball(int many) {
    enum { CELL = 48, VIEWS = 12, SIDE = CELL * VIEWS };
    size_t hit = 0, weak = 0;
    float worst = 0.f;
    for (int all = 0; all < 2; all++) {
        Mem m;
        mem_open(&m);
        Rgba *bc, *nm, *orm;
        const float reach = 1.f, r = .8f;
        AfarSheet s = {.f = {.is = RSTAND_IMPOSTOR, .views = VIEWS, .wide = VIEWS, .all = all, .mid = v3(3.f, -2.f, 1.f), .reach = reach, .high = reach, .cell = {{1.f / (float)VIEWS, 1.f / (float)VIEWS}}}};
        const Picture color = blank(&m, SIDE, &bc), normal = blank(&m, SIDE, &nm), depth = blank(&m, SIDE, &orm);
        s.color = &color; s.normal = &normal; s.orm = &depth;
        for (uint32_t y = 0; y < SIDE; y++) for (uint32_t x = 0; x < SIDE; x++) {
            const V3 way = afar_way(VIEWS, all, x / CELL, y / CELL);
            V3 right, up;
            afar_ways(way, &right, &up);
            const float u = (((float)(x % CELL) + .5f) / (float)CELL * 2.f - 1.f) * reach, v = (1.f - ((float)(y % CELL) + .5f) / (float)CELL * 2.f) * reach, d = u * u + v * v, z = sqrtf(mostf(r * r - d, 0.f));
            // Its colour is the way it faces, in the thing's own space: from every side the same at the same place.
            const V3 n = mul(add(add(mul(right, u), mul(up, v)), mul(way, z)), 1.f / mostf(sqrtf(d + z * z), 1e-6f));
            const bool on = d < r * r;
            bc[y * SIDE + x] = (Rgba){{byte(material_to_srgb(n.c[0] * .5f + .5f)), byte(material_to_srgb(n.c[1] * .5f + .5f)), byte(material_to_srgb(n.c[2] * .5f + .5f)), on ? 255 : 0}};
            nm[y * SIDE + x] = (Rgba){{byte(u / r * .5f + .5f), byte(v / r * .5f + .5f), 255, 255}};
            orm[y * SIDE + x] = (Rgba){{255, 128, 0, byte(z / reach * .5f + .5f)}};
        }
        for (uint32_t i = 0; i < VIEWS * VIEWS; i++) {
            V3 right, up;
            const V3 way = afar_way(VIEWS, all, i % VIEWS, i / VIEWS);
            afar_ways(way, &right, &up);
            if (fabsf(dot(way, way) - 1.f) > 1e-5f || fabsf(dot(right, way)) > 1e-5f || fabsf(dot(cross(right, up), way) - 1.f) > 1e-5f || (!all && way.c[2] < -1e-6f)) SAY("view %u looks nowhere\n", i);
        }
        uint32_t dice = 3;
        for (int i = 0; i < many; i++) {
            // One after the other: in one call each compiler asks in an order of its own.
            const float x = unit_(&dice) * 2.f - 1.f, y = unit_(&dice) * 2.f - 1.f, z = unit_(&dice) * (all ? 2.f : 1.f) - (all ? 1.f : 0.f) + 1e-4f;
            const V3 to = unit(v3(x, y, z));
            const float away = 4.f + unit_(&dice) * 40.f, u = (unit_(&dice) * 2.f - 1.f) * reach, v = (unit_(&dice) * 2.f - 1.f) * reach;
            V3 right, up;
            afar_ways(to, &right, &up);
            const V3 eye = add(s.f.mid, mul(to, away)), on = add(s.f.mid, add(add(mul(to, reach), mul(right, u)), mul(up, v)));
            AfarDot d;
            afar_see(&s, eye, on, 0.f, &d);
            const V3 dir = unit(sub(on, eye)), o = sub(eye, s.f.mid);
            const float b = dot(o, dir), under = b * b - dot(o, o) + r * r, near = sqrtf(mostf(dot(o, o) - b * b, 0.f));
            // At its rim a picture has few pixels for much of it.
            if (near > r * 1.06f && d.there > .3f) SAY("%.2f of it where nothing is, %.3f from the middle\n", (double)d.there, (double)near);
            if (near > r * .85f) continue;
            const V3 at = add(o, mul(dir, -b - sqrtf(under))), n = mul(at, 1.f / r);
            const float turned = acosf(withinf(dot(n, d.n), -1.f, 1.f)), out = fabsf(dot(at, to) - d.out);
            // Three pictures tell of one place, and where it is steep one of them may miss it: seldom, and what is there is right all the same.
            weak += d.there < .7f;
            if (turned > .2f || out > .08f) SAY("at %.3f from the middle, seen from %.2f %.2f %.2f: %.2f of it, facing %.2f another way, %.3f m from where it is\n", (double)near, (double)to.c[0], (double)to.c[1], (double)to.c[2], (double)d.there, (double)turned, (double)out);
            for (int k = 0; k < 3; k++) if (fabsf(d.color.c[k] - (n.c[k] * .5f + .5f)) > .1f) SAY("its colour is that of another place\n");
            worst = mostf(worst, turned);
            hit++;
        }
        mem_close(&m);
    }
    if (weak * 1000 > hit) SAY("%zu of %zu rays see through the ball\n", weak, hit);
    printf("%zu rays on the ball, %.0f degrees off at most\n", hit, (double)to_degrees(worst));
}
static void sides(void) {
    enum { CELL = 8, VIEWS = 8, FRAMES = 3, WIDE = 6, ROWS = 4, SIDE = 64 };
    Mem m;
    mem_open(&m);
    Rgba *bc, *nm, *orm;
    AfarSheet s = {.f = {.is = RSTAND_TURNING, .views = VIEWS, .frames = FRAMES, .wide = WIDE, .mid = v3(0.f, 0.f, 1.f), .reach = .5f, .high = 1.f, .cell = {{(float)CELL / (float)SIDE, (float)CELL / (float)SIDE}}}};
    const Picture color = blank(&m, SIDE, &bc), normal = blank(&m, SIDE, &nm), rest = blank(&m, SIDE, &orm);
    s.color = &color; s.normal = &normal; s.orm = &rest;
    for (uint32_t i = 0; i < SIDE * SIDE; i++) {
        const uint32_t k = i / SIDE / CELL * WIDE + i % SIDE / CELL;
        bc[i] = (Rgba){{byte(material_to_srgb((float)(k % VIEWS) / 10.f)), byte(material_to_srgb((float)(k / VIEWS) / 10.f)), 0, 255}};
        nm[i] = (Rgba){{128, 128, 255, 255}}; orm[i] = (Rgba){{255, 255, 0, 128}};
    }
    for (uint32_t t = 0; t < FRAMES; t++) for (uint32_t side = 0; side < VIEWS; side++) for (int off = -1; off < 2; off++) {
        // The first is seen from its front, -Y, and the next from its left hand, +X.
        const float turn = ((float)side + (float)off * .45f) / (float)VIEWS * TAU_F;
        const V3 eye = v3(sinf(turn) * 9.f, -cosf(turn) * 9.f, 1.6f);
        AfarDot d;
        s.moment = t;
        afar_see(&s, eye, s.f.mid, 0.f, &d);
        if (d.there < .99f || fabsf(d.color.c[0] - (float)side / 10.f) > .01f || fabsf(d.color.c[1] - (float)t / 10.f) > .01f) SAY("side %u at moment %u: it shows side %.1f at %.1f\n", side, t, (double)d.color.c[0] * 10., (double)d.color.c[1] * 10.);
        if (dot(d.n, unit(v3(eye.c[0], eye.c[1], 0.f))) < .9f) SAY("side %u faces away\n", side);
    }
    mem_close(&m);
    printf("%d sides at %d moments\n", VIEWS, FRAMES);
}

/// `at`: rays (an eye and a spot, 6 numbers each), then the colour, normal and orm as bare pixels, `side` of them a side, then the numbers of AfarFacts.
static void see(int side, char **at) {
    Mem m;
    mem_open(&m);
    Picture p[3];
    Bytes rays = {0};
    Wrong w;
    float k[14];
    if (!file_load(&m, at[0], 1 << 28, &rays, &w)) SAY("%s\n", w.why);
    for (int i = 0; i < 3; i++) {
        Bytes b = {0};
        if (!file_load(&m, at[1 + i], 1 << 28, &b, &w)) SAY("%s\n", w.why);
        if (b.n != (size_t)side * (size_t)side * 4) SAY("%s is another size\n", at[1 + i]);
        p[i] = (Picture){.wide = (size_t)side, .high = (size_t)side, .px = (const Rgba *)b.p};
    }
    for (int i = 0; i < 14; i++) k[i] = (float)atof(at[4 + i]);
    const AfarSheet s = {.f = {.is = k[0] > 0.f ? RSTAND_TURNING : RSTAND_IMPOSTOR, .views = (uint32_t)k[1], .frames = (uint32_t)k[2], .wide = (uint32_t)k[3], .all = k[4] > 0.f, .mid = v3(k[5], k[6], k[7]), .reach = k[8], .high = k[9], .cell = {{k[10], k[11]}}, .tilt = k[12]},
        .color = &p[0], .normal = &p[1], .orm = &p[2], .moment = (uint32_t)k[13]};
    for (size_t i = 0; i + 24 <= rays.n; i += 24) {
        float r[6];
        AfarDot d;
        memcpy(r, rays.p + i, sizeof r);
        afar_see(&s, v3(r[0], r[1], r[2]), v3(r[3], r[4], r[5]), 0.f, &d);
        const float o[11] = {d.there, d.color.c[0], d.color.c[1], d.color.c[2], d.n.c[0], d.n.c[1], d.n.c[2], d.shade, d.rough, d.metal, d.out};
        fwrite(o, sizeof *o, 11, stdout);
    }
    mem_close(&m);
}

// ---- whole recipes
static void told(void *of, const Mesh *made, const RAssetRecipe *a) {
    AfarFacts f;
    const bool is = afar_facts(a, made, &f);
    if (is != !!a->stand) SAY("%.*s: %s\n", (int)a->name.n, a->name.p, is ? "stands for nothing, and says it does" : "does not say what it stands for");
    if (!is) return;
    atomic_fetch_add((_Atomic size_t *)of, 1);
    if (f.is != a->stand->is || !(f.metres >= 1.f) || (!(f.reach > 0.f) && (f.is == RSTAND_IMPOSTOR || f.is == RSTAND_TURNING)) || !f.draws || f.outline < .6f || f.outline > 1.f || f.color < .6f || f.color > 1.f)
        SAY("%.*s: from %.1f m on, outline %.2f and colour %.2f the same\n", (int)a->name.n, a->name.p, (double)f.metres, (double)f.outline, (double)f.color);
    if (a->stand->from.is && fabs(a->stand->from.v - (double)f.metres) > .01) SAY("%.*s takes over from where it was not told to\n", (int)a->name.n, a->name.p);
    if (faces_of(made) >= f.tris) SAY("%.*s: %zu faces for %u\n", (int)a->name.n, a->name.p, faces_of(made), f.tris);
}
static uint64_t make(MakeTool *t, const Text text, size_t *files, bool must) {
    Mem m;
    mem_open(&m);
    MakeFiles out;
    MakeNotes notes;
    MakeWrong wrong;
    uint64_t h = 14695981039346656037u;
    if (make_recipe(t, &m, &(MakeAsk){.file = "far.star", .text = text.p, .n = text.n, .root = "../tests/whole"}, &out, &notes, &wrong)) {
        for (size_t i = 0; i < out.n; i++) { h = hashed(h, out.p[i].name, strlen(out.p[i].name)); h = hashed(h, out.p[i].b.p, out.p[i].b.n); }
        *files += out.n;
    } else {
        if (must) SAY("%u:%u: %s\n", wrong.line, wrong.col, wrong.message);
        if (!wrong.message || !*wrong.message || out.n) SAY("refused without a reason\n");
        if (getenv("SAID")) printf("  %s\n", wrong.message);
        h = 1;
    }
    mem_close(&m);
    return h;
}
static uint64_t alone(const Text text, unsigned threads, const char *shelf, size_t *files, _Atomic size_t *stood) {
    MakeTool *t = make_open(&(MakeSet){.threads = threads, .shelf = shelf});
    t->stand = afar_stand;
    t->seen = told; t->seen_of = stood;
    const uint64_t h = make(t, text, files, true);
    make_close(t);
    return h;
}
static void gone(const char *path) {
    DIR *d = opendir(path);
    if (!d) return;
    for (struct dirent *e; (e = readdir(d));) {
        char at[4096];
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..") || snprintf(at, sizeof at, "%s/%s", path, e->d_name) >= (int)sizeof at) continue;
        if (e->d_type == DT_DIR) gone(at); else unlink(at);
    }
    closedir(d);
    rmdir(path);
}
typedef struct { MakeTool *t; Text text; uint64_t h; } Run;
static void *runs(void *of) { Run *r = of; size_t f = 0; r->h = make(r->t, r->text, &f, true); return NULL; }

int main(int argc, char **argv) {
    if (argc < 3) return 2;
    if (!strcmp(argv[1], "ball")) { ball(atoi(argv[2])); return 0; }
    if (!strcmp(argv[1], "sides")) { sides(); return 0; }
    if (!strcmp(argv[1], "see")) { if (argc < 21) return 2; see(atoi(argv[2]), argv + 3); return 0; }
    Mem m;
    Bytes file = {0};
    Wrong w;
    mem_open(&m);
    if (!file_load(&m, argv[2], 1 << 20, &file, &w)) SAY("%s\n", w.why);
    const Text text = {(const char *)file.p, file.n};
    const int many = argc > 3 ? atoi(argv[3]) : 1;
    char shelf[] = "/tmp/art-far-XXXXXX";
    size_t files = 0;
    if (!strcmp(argv[1], "all")) {
        if (!mkdtemp(shelf)) SAY("no folder to be had\n");
        _Atomic size_t stood = 0;
        const uint64_t one = alone(text, 1, NULL, &files, &stood);
        const size_t first = stood;
        if (!first) SAY("nothing stands for anything\n");
        if (alone(text, 8, shelf, &files, &stood) != one) SAY("eight threads make another\n");
        if (alone(text, 2, shelf, &files, &stood) != one) SAY("off the shelf it is another\n");
        gone(shelf);
        printf("%zu stand for others, %zu files, %016llx\n", first, files / 3, (unsigned long long)one);
    } else if (!strcmp(argv[1], "race")) {
        if (!mkdtemp(shelf)) SAY("no folder to be had\n");
        MakeTool *t = make_open(&(MakeSet){.threads = 2, .shelf = shelf});
        t->stand = afar_stand;
        pthread_t on[8];
        Run r[8];
        const int n = many > 8 ? 8 : many;
        for (int i = 0; i < n; i++) { r[i] = (Run){t, text, 0}; if (pthread_create(&on[i], NULL, runs, &r[i])) return 1; }
        for (int i = 0; i < n; i++) pthread_join(on[i], NULL);
        for (int i = 1; i < n; i++) if (r[i].h != r[0].h) SAY("two threads made two things\n");
        make_close(t);
        gone(shelf);
        printf("%d threads, all the same\n", n);
    } else {
        static const char *const ODD[] = {"None", "-1", "0", "1e300", "1e-9", "\"x\"", "()", "[]", "(0, 0)", "a", ")", "(", ",", "=", "99999", "*", "2.5", "True", "7", "4", "5", "8", ".5", "256", "512", "1.5", "16", "30"};
        LIST(Text, Lines);
        Lines l = {0};
        uint32_t s = 11;
        MakeTool *t = make_open(&(MakeSet){.threads = 2});
        t->stand = afar_stand;
        int good = 0;
        for (size_t from = 0, i = 0; i < text.n; i++) if (text.p[i] == '\n') { if (i > from && text.p[from] != '#') PUSH(&m, l, ((Text){text.p + from, i - from})); from = i + 1; }
        for (int i = 0; i < many; i++) {
            // Only what stands for others is spoilt: a line's own words after its last ".done(", and the rest as it is.
            const Text x = AT(l, next(&s) % l.n);
            const char *far = memmem(x.p, x.n, "far.", 4);
            const size_t begins = far ? (size_t)(far - x.p) : 0;
            size_t at = begins + next(&s) % (x.n - begins), rest;
            // Most often what an option is said to be.
            const char *after = next(&s) % 4 ? "=" : "(,=[ ";
            for (int k = 0; k < 400 && !strchr(after, x.p[at]); k++) at = begins + next(&s) % (x.n - begins);
            rest = at = at + 1 < x.n ? at + 1 : at;
            while (rest < x.n && !strchr("(),=[] ", x.p[rest])) rest++;
            const char *odd = SPOT(ODD, next(&s) % (sizeof ODD / sizeof *ODD));
            Bytes b = {0};
            bytes_put(&m, &b, x.p, at);
            bytes_put(&m, &b, odd, strlen(odd));
            bytes_put(&m, &b, x.p + rest, x.n - rest);
            PUSH(&m, b, '\n');
            if (argc > 4) printf("%.*s", (int)b.n, (const char *)b.p);
            files = 0;
            make(t, (Text){(const char *)b.p, b.n}, &files, false);
            good += files > 0;
        }
        make_close(t);
        printf("%d spoilt, %d made all the same\n", many, good);
    }
    mem_close(&m);
    return 0;
}
