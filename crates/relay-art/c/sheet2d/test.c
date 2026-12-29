// Asks for sets of pictures by themselves, with no Rust round them (check.sh).
//   test words <n>    n asks of a set, spoilt at random: read, or refused with a reason; what is left of the ask has no set in it
//   test pixels <n>   n pictures made pixel art: only colours of the palette, no more than were asked for, a line one pixel wide, and in a clip
//                     that hardly changes fewer pixels that change with `steady` than without
//   test pack <n>     n heaps of pictures laid into one: none over another, their gap kept, each found again where the file says
//   test tiles 1      cells of all grids and many sizes: beside one another each pixel is one's and nobody else's
//   test lines 1      a line round a disc is as wide as was asked, a frame's inside is where the thing is
//   test sets <n>     n whole sets of a small recipe, with one thread and with three: the same files, the same words
// run: words 6000
// run: pixels 40
// run: pack 60
// run: tiles 1
// run: lines 1
// run: sets 12
// threads: sets 9
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include "sheet2d/in.h"

#define SAY(...) do { printf(__VA_ARGS__); exit(1); } while (0)
static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static float some(uint32_t *s) { return (float)(next(s) % 4096) / 4096.f; }
static uint64_t hashed(uint64_t h, const void *p, size_t n) { const uint8_t *b = p; for (size_t i = 0; i < n; i++) h = (h ^ b[i]) * 1099511628211u; return h; }

// A block, a tall stick, two grounds, and one with bones who wears a hat and a belt.
static const char RECIPE[] =
    "tex.tile(\"T_Slab\", tex.like(\"stone\"), metres=1, size=64)\ntex.tile(\"T_Sand\", tex.like(\"sand\"), metres=2, size=64)\n"
    "a = Asset(\"SM_Block\")\na.add(solid.box((1, 1, .5), at=(0, 0, .25)), \"Gold\")\na.done()\n"
    "p = Asset(\"SM_Stick\")\np.add(solid.box((.1, .1, 1.2), at=(0, 0, .6)), \"Oak\")\np.done()\n"
    "f = Figure(\"SK_Own\")\nf.bone(\"root\")\nf.bone(\"head\", \"root\", (0, 0, .4))\nf.cap(\"root\", \"head\", .08, .07)\nf.grow(.03, tris=300)\n"
    "f.add(solid.box((.24, .24, .06), at=(0, 0, .46)), \"Hat\", bone=\"head\")\nf.add(solid.box((.22, .22, .06), at=(0, 0, .15)), \"Belt\", bone=\"root\")\nf.done()\n"
    "c = f.clip(\"Nod\", .4, fps=10, loop=True)\nc.key(0, \"head\", (0, 0, 0))\nc.key(.2, \"head\", (30, 0, 0))\nc.key(.4, \"head\", (0, 0, 0))\n"
    "put(\"SM_Block\", (0, 0, 0))\nput(\"SM_Block\", (2, 0, 0), 20)\nput(\"SM_Stick\", (1, 1, 0))\n"
    "render(\"Set\", set=\"icons\", of=[\"SM_Block\", \"SM_Stick\"], size=16, samples=1)\n";
static const char *const ASKS[] = {
    "{\"name\":\"Set\"}",
    "{\"set\":{\"kind\":\"icons\",\"frame\":\"hex\",\"outline\":{\"color\":\"#101010\",\"width\":1,\"ink\":true},\"scale\":\"same\",\"apart\":true},\"of\":[{\"of\":\"SM_Block\",\"rim\":\"#ffcc00\"},\"SM_Stick\"],\"size\":24,\"samples\":1}",
    "{\"set\":{\"kind\":\"cards\"},\"of\":[{\"of\":\"SM_Stick\",\"title\":\"Stick\",\"text\":\"Long and straight, of oak\"}],\"size\":[48,68],\"samples\":1}",
    "{\"set\":{\"kind\":\"portraits\",\"frame\":{\"shape\":\"circle\",\"back\":\"#203040\"}},\"of\":\"SK_Own\",\"size\":24,\"samples\":1}",
    "{\"set\":{\"kind\":\"sprites\",\"pixel\":{\"colors\":6},\"outline\":true,\"ways\":3,\"fps\":5,\"mirror\":true},\"of\":\"SK_Own\",\"size\":16,\"samples\":1}",
    "{\"set\":{\"kind\":\"sprites\",\"metre\":20,\"clips\":[\"Nod\"],\"ways\":[0,90],\"fps\":5},\"of\":[\"SK_Own\"],\"samples\":1,\"relief\":true}",
    "{\"set\":{\"kind\":\"doll\"},\"of\":\"SK_Own\",\"size\":[24,40],\"samples\":1}",
    "{\"set\":{\"kind\":\"tiles\",\"blend\":true},\"of\":[\"T_Slab\",\"T_Sand\",\"SM_Block\"],\"size\":[32,16],\"samples\":1}",
    "{\"set\":{\"kind\":\"tiles\",\"grid\":\"hex\",\"pixel\":\"gameboy\",\"ways\":[0,90]},\"of\":[\"T_Slab\",\"SM_Block\"],\"size\":[16,16],\"samples\":1}",
    "{\"set\":{\"kind\":\"map\",\"style\":\"drawn\"},\"size\":48,\"samples\":1}",
    "{\"set\":{\"kind\":\"map\",\"style\":\"plan\"},\"cut\":0.3,\"size\":48,\"samples\":1}",
    "{\"set\":{\"kind\":\"map\",\"style\":\"real\",\"metre\":12},\"samples\":1}",
};
enum { MANY = sizeof ASKS / sizeof *ASKS };

/// An ask with one of its words, numbers or brackets put for another, or a byte that is anything.
static Bytes spoilt(Mem *m, const char *a, uint32_t *s, uint32_t times) {
    static const char *const ODD[] = {"null", "-1", "0", "1e300", "-1e-9", "\"x\"", "[]", "{}", "[0,0]", "true", "false", "99999999999", "0.5", "\"map\"", "[1,2,3]", "\"#12\"", "\"tiles\"", "[[1,2],3]", "{\"kind\":4}", "\"\\u00e9\"", "\"\"", "\"sprites\"", "[\"#fff\",\"#000\"]"};
    Bytes b = {0};
    bytes_put(m, &b, a, strlen(a));
    for (; times; times--) {
        size_t at = next(s) % b.n, to = at;
        if (next(s) % 8 == 0) { b.p[at] = (uint8_t)next(s); continue; }
        while (at && !strchr(":,[", b.p[at - 1])) at--;
        while (to < b.n && !strchr(",]}", b.p[to])) to++;
        const char *odd = SPOT(ODD, next(s) % (sizeof ODD / sizeof *ODD));
        Bytes c = {0};
        bytes_put(m, &c, b.p, at);
        bytes_put(m, &c, odd, strlen(odd));
        if (to > at) bytes_put(m, &c, b.p + to, b.n - to);
        b = c;
    }
    return b;
}
static int words(int n) {
    uint32_t s = 3;
    int good = 0, bad = 0, none = 0;
    uint64_t h = 1;
    for (int i = 0; i < n; i++) {
        Mem m;
        mem_open(&m);
        const Bytes b = spoilt(&m, SPOT(ASKS, 1 + next(&s) % (MANY - 1)), &s, (uint32_t)i % 4);
        Star *star = star_open(&m, NULL);
        Json j, rest;
        JsonWrong w;
        DeckAsk a;
        if (!json_read(&m, b.p, b.n, &j, &w) || j.kind != JSON_OBJECT || json_get(&j, "set")->kind == JSON_NULL) none++;
        else if (deck_read(star, &j, &a, &rest)) {
            good++;
            if (json_get(&rest, "set")->kind != JSON_NULL) SAY("a picture of a set is asked for as a set\n");
            if (a.kind >= DECK_KINDS || a.grid >= DECK_GRIDS || a.style >= DECK_STYLES || a.frame.shape >= DECK_SHAPES) SAY("a kind there is none of\n");
            if (a.pixel.is && (a.pixel.these.n ? a.pixel.these.n > 256 : a.pixel.colors < 2 || a.pixel.colors > 256)) SAY("a palette of %u\n", a.pixel.colors);
        } else {
            const StarWrong *why = star_wrong(star);
            if (!why || !why->why.n) SAY("refused without a reason: %.*s\n", (int)b.n, (const char *)b.p);
            h = hashed(h, why->why.p, why->why.n);
            bad++;
        }
        mem_close(&m);
    }
    printf("%d read, %d refused, %d no ask of a set, %016llx\n", good, bad, none, (unsigned long long)h);
    return 0;
}
/// A disc with a light side, that lies a little further on each time, in the grain a path tracer leaves.
static Print disc(Mem *m, size_t w, size_t h, float r, float on, uint32_t *s, float grain) {
    Print p = print_empty(m, w, h);
    for (size_t y = 0; y < h; y++) for (size_t x = 0; x < w; x++) {
        const float dx = (float)x + .5f - (float)w / 2.f - on, dy = (float)y + .5f - (float)h / 2.f, a = withinf(r - hypotf(dx, dy) + .5f, 0.f, 1.f), lit = .5f - dx / r * .35f - dy / r * .1f + (some(s) - .5f) * grain;
        AT(p.px, y * w + x) = (RenderPixel){{lit * .8f * a, lit * .5f * a, lit * .25f * a, a}};
    }
    return p;
}
static int pixels(int n) {
    uint32_t s = 5;
    float crawl[2] = {0.f, 0.f};
    for (int i = 0; i < n; i++) {
        Mem m;
        mem_open(&m);
        const size_t by = 1 + next(&s) % 4, w = 8 + next(&s) % 40, h = 8 + next(&s) % 40;
        const uint32_t want = 2 + next(&s) % 20;
        const float r = (float)(w < h ? w : h) * .4f * (float)by, grain = some(&s) * .2f;
        DeckCels cels = {0};
        for (int k = 0; k < 2; k++) { const Print p = disc(&m, w * by, h * by, r, (float)k * .3f, &s, grain); PUSH(&m, cels, deck_cel(&m, &p, by)); }
        const V3s pal = deck_palette(&m, cels.p, cels.n, want);
        if (!pal.n || pal.n > want) SAY("%zu colours where %u were asked for\n", pal.n, want);
        for (int steady = 0; steady < 2; steady++) {
            const DeckPixel how = {.is = true, .colors = want, .dither = some(&s) * .5f, .steady = steady ? .7f : 0.f};
            Ids a = deck_colored(&m, &cels.p[0], &pal, &how, NULL, NULL), b = deck_colored(&m, &cels.p[1], &pal, &how, &cels.p[0], &a);
            for (size_t k = 0; k < a.n; k++) if (a.p[k] > pal.n || (a.p[k] > 0) != (cels.p[0].there.p[k] >= .5f)) SAY("a pixel of a colour there is none of, or where nothing is\n");
            crawl[steady] += deck_crawl(&cels.p[0], &a, &cels.p[1], &b);
            const Print on = deck_colors(&m, &cels.p[1], &b, &pal);
            for (size_t k = 0; k < b.n; k++) if (on.px.p[k].c[3] != (b.p[k] ? 1.f : 0.f)) SAY("pixel art is there or not, and nothing between\n");
            // Round it goes a line, one pixel wide, over nothing that was there.
            Ids l = b;
            l.p = NULL; l.n = l.cap = 0;
            SIZED(&m, l, b.n);
            copy(l.p, b.p, b.n * sizeof *b.p);
            deck_pixel_line(&l, (size_t[2]){w, h}, 999);
            for (size_t y = 0; y < h; y++) for (size_t x = 0; x < w; x++) {
                const size_t k = y * w + x;
                const bool beside = (x && b.p[k - 1]) || (x + 1 < w && b.p[k + 1]) || (y && b.p[k - w]) || (y + 1 < h && b.p[k + w]);
                if (b.p[k] ? l.p[k] != b.p[k] : (l.p[k] == 999) != beside) SAY("a line of pixels is not one wide at %zu %zu\n", x, y);
            }
        }
        mem_close(&m);
    }
    if (crawl[1] >= crawl[0]) SAY("steady: %.4f of the pixels change, and %.4f without\n", (double)(crawl[1] / (float)n), (double)(crawl[0] / (float)n));
    // What a colour is and back.
    for (int i = 0; i < 1000; i++) { const V3 c = v3(some(&s), some(&s), some(&s)), d = deck_unlab(deck_lab(c)); if (len(sub(c, d)) > 2e-3f) SAY("a colour comes back as another\n"); }
    printf("%d of pixels, %.4f change and %.4f with steady\n", n, (double)(crawl[0] / (float)n), (double)(crawl[1] / (float)n));
    return 0;
}
static int pack(int n) {
    uint32_t s = 9;
    size_t alike = 0;
    for (int i = 0; i < n; i++) {
        Mem m;
        mem_open(&m);
        DeckCells c = {0};
        const size_t many = 1 + next(&s) % 30, gap = next(&s) % 5;
        const bool trim = i % 3 != 0;
        const size_t same[2] = {4 + next(&s) % 40, 4 + next(&s) % 40};
        for (size_t k = 0; k < many; k++) {
            DeckCell q = {.name = "x", .size = {same[0], same[1]}};
            if (trim) q.size[0] = 1 + next(&s) % 60, q.size[1] = 1 + next(&s) % 60;
            q.pic = print_empty(&m, q.size[0], q.size[1]);
            if (k && next(&s) % 6 == 0) { const DeckCell *o = &c.p[next(&s) % k]; q.size[0] = o->size[0]; q.size[1] = o->size[1]; q.pic = o->pic; }
            else if (next(&s) % 9) for (size_t t = 0; t < 1 + next(&s) % 50; t++) AT(q.pic.px, next(&s) % q.pic.px.n) = (RenderPixel){{some(&s), some(&s), some(&s), 1.f}};
            PUSH(&m, c, q);
        }
        size_t size[2];
        const char *why = deck_pack(&m, &c, gap, trim, size);
        if (why) SAY("%s\n", why);
        const Bytes sheet = deck_sheet(&m, &c, size, true, false, 2);
        for (size_t a = 0; a < c.n; a++) {
            const DeckCell *q = &c.p[a];
            alike += q->as != a;
            if (q->as > a || c.p[q->as].as != q->as) SAY("one is as one that is none\n");
            if (q->cut[0] && (q->at[0] < gap || q->at[1] < gap || q->at[0] + q->cut[0] + gap > size[0] || q->at[1] + q->cut[1] + gap > size[1])) SAY("one lies over the edge\n");
            for (size_t b = 0; b < a && q->as == a; b++) {
                const DeckCell *o = &c.p[b];
                if (o->as != b || !q->cut[0] || !o->cut[0]) continue;
                if (q->at[0] < o->at[0] + o->cut[0] + gap && o->at[0] < q->at[0] + q->cut[0] + gap && q->at[1] < o->at[1] + o->cut[1] + gap && o->at[1] < q->at[1] + q->cut[1] + gap) SAY("two lie closer than %zu\n", gap);
            }
            // Put back together it is what it was.
            for (size_t y = 0; y < q->size[1]; y++) for (size_t x = 0; x < q->size[0]; x++) {
                const bool in = x >= q->off[0] && y >= q->off[1] && x < q->off[0] + q->cut[0] && y < q->off[1] + q->cut[1];
                const float is = AT(q->pic.px, y * q->size[0] + x).c[3];
                const uint8_t got = in ? AT(sheet, ((q->at[1] + y - q->off[1]) * size[0] + q->at[0] + x - q->off[0]) * 4 + 3) : 0;
                if ((is > .5f) != (got > 127)) SAY("a picture is not found again where it lies\n");
            }
        }
        mem_close(&m);
    }
    printf("%d heaps, %zu pictures there already\n", n, alike);
    return 0;
}
static int tiles(void) {
    int many = 0;
    for (int grid = 0; grid < DECK_GRIDS; grid++) for (long w = 8; w <= 130; w += w < 24 ? 2 : 14) for (long h = grid == DECK_HEXES ? 8 : 4; h <= 130; h += grid == DECK_HEXES ? 12 : h < 20 ? 2 : 14) {
        const DeckAsk a = {.kind = DECK_TILES, .grid = (uint8_t)grid};
        const DeckJob j = {.a = &a, .told = {.tile = {(size_t)w, (size_t)h}}};
        for (long y = 0; y < h; y++) for (long x = 0; x < w; x++) {
            int on = 0;
            for (long u = -3; u <= 3; u++) for (long v = -3; v <= 3; v++) {
                const long dx = grid == DECK_ISO ? (u - v) * w / 2 : grid == DECK_FLAT ? u * w : u * w + v * (w / 2), dy = grid == DECK_ISO ? (u + v) * h / 2 : grid == DECK_FLAT ? v * h : v * (h / 4 * 3);
                on += deck_set_on(&j, x - dx, y - dy);
            }
            if (on != 1) SAY("%s of %ld by %ld: %d tiles have the pixel %ld %ld\n", deck_grids[grid], w, h, on, x, y);
        }
        many++;
    }
    printf("%d sizes of cells\n", many);
    return 0;
}
static int lines(void) {
    Mem m;
    uint32_t s = 3;
    mem_open(&m);
    for (int k = 1; k <= 6; k++) {
        const float r = 20.f, width = (float)k;
        Print p = disc(&m, 80, 80, r, 0.f, &s, 0.f);
        deck_outline(&m, &p, v3(1.f, 0.f, 0.f), width);
        double all = 0.;
        for (size_t i = 0; i < p.px.n; i++) all += (double)p.px.p[i].c[3];
        const double is = sqrt(all / 3.14159265) - (double)r;
        if (fabs(is - (double)width) > .3) SAY("a line %g wide is %.2f\n", (double)width, is);
    }
    static const size_t SIZE[2] = {96, 128};
    size_t in[4];
    deck_window(SIZE, in);
    if (!in[2] || !in[3] || in[0] + in[2] > 96 || in[1] + in[3] > 128) SAY("a card's picture is not on it\n");
    mem_close(&m);
    printf("lines and a card\n");
    return 0;
}

/// Every file of a folder, as one number; or gone, and the folder with them.
static uint64_t folder(const char *path, bool gone) {
    uint64_t h = 0;
    DIR *d = opendir(path);
    if (!d) return 0;
    for (struct dirent *e; (e = readdir(d));) {
        char at[4096];
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..") || snprintf(at, sizeof at, "%s/%s", path, e->d_name) >= (int)sizeof at) continue;
        if (e->d_type == DT_DIR) { h += folder(at, gone); continue; }
        if (gone) { unlink(at); continue; }
        FILE *f = strstr(at, ".last.json") ? NULL : fopen(at, "rb");       // how long it took is said in it
        if (!f) continue;
        uint64_t one = hashed(7, e->d_name, strlen(e->d_name));
        uint8_t b[4096];
        for (size_t n; (n = fread(b, 1, sizeof b, f)) > 0;) one = hashed(one, b, n);
        fclose(f);
        h += one;
    }
    closedir(d);
    if (gone) rmdir(path);
    return h;
}
/// The files a set says it wrote are there, and its JSON finds each picture within the sheet.
static void looked(Mem *m, const char *root, const Doc *v) {
    Json j;
    JsonWrong w;
    Bytes b;
    const char *why;
    const Doc *files = stuff_doc_get(v, "files"), *path = stuff_doc_get(v, "path");
    if (!path || !folder_read(m, root, ask_say(m, "%.*s", (int)path->n, path->text), &b, &why)) SAY("no picture was written\n");
    for (size_t i = 0; files && i < files->of.n; i++) {
        const Doc *f = files->of.p[i].is;
        if (!folder_read(m, root, ask_say(m, "%.*s", (int)f->n, f->text), &b, &why)) SAY("%.*s was not written\n", (int)f->n, f->text);
        if (f->n < 5 || memcmp(f->text + f->n - 5, ".json", 5)) continue;
        if (!json_read(m, b.p, b.n, &j, &w)) SAY("%.*s is no JSON\n", (int)f->n, f->text);
        const Json *of = json_get(&j, "frames"), *size = json_get(json_get(&j, "meta"), "size");
        double wide, high, x, y, p, q;
        if (!of->n || !json_f64(json_get(size, "w"), &wide) || !json_f64(json_get(size, "h"), &high)) SAY("a set of nothing\n");
        for (size_t k = 0; k < of->n; k++) {
            const Json *at = json_get(&of->pairs[k].is, "frame");
            if (!json_f64(json_get(at, "x"), &x) || !json_f64(json_get(at, "y"), &y) || !json_f64(json_get(at, "w"), &p) || !json_f64(json_get(at, "h"), &q) || x < 0. || y < 0. || x + p > wide || y + q > high) SAY("a picture lies outside the sheet\n");
        }
    }
}
static uint64_t asked(const char *root, unsigned threads, const char *said) {
    Mem m;
    mem_open(&m);
    MakeTool *made = make_open(&(MakeSet){.threads = threads});
    const AskMaker maker = ask_maker(made);
    const AskTool t = {.root = root, .maker = &maker, .threads = threads, .set = deck_made};
    Json j;
    JsonWrong w;
    const char *ask = ask_say(&m, "{\"path\":\"a.star\",%s", said + 1);
    if (!json_read(&m, (const uint8_t *)ask, strlen(ask), &j, &w)) SAY("no JSON\n");
    Doc *d = ask_render(&m, &t, &j);
    const Doc *why = stuff_doc_get(stuff_doc_get(d, "error"), "message");
    if (why) SAY("%s: %.*s\n", said, (int)why->n, why->text);
    if (!stuff_doc_get(d, "set")) SAY("%s: no set\n", said);
    looked(&m, root, d);
    (void)stuff_doc_take(d, "ms");
    (void)stuff_doc_take(d, "took");
    const Bytes b = folder_text(&m, d);
    const uint64_t h = hashed(1, b.p, b.n);
    if (getenv("SAID")) printf("%.*s\n", (int)b.n, (const char *)b.p);
    make_close(made);
    mem_close(&m);
    return h;
}
static int sets(int n) {
    char dir[2][32] = {"/tmp/art-set-XXXXXX", "/tmp/art-set-XXXXXX"};
    uint64_t h = 1;
    for (int i = 0; i < 2; i++) {
        Mem m;
        const char *why;
        mem_open(&m);
        if (!mkdtemp(dir[i]) || !folder_write(&m, dir[i], "a.star", RECIPE, sizeof RECIPE - 1, &why)) SAY("no folder to be had\n");
        mem_close(&m);
    }
    for (int i = 0; i < n; i++) {
        const uint64_t a = asked(dir[0], 1, SPOT(ASKS, (size_t)i % MANY)), b = asked(dir[1], 3, SPOT(ASKS, (size_t)i % MANY));
        if (a != b) SAY("three threads say another thing of %s\n", SPOT(ASKS, (size_t)i % MANY));
        h = (h ^ a) * 1099511628211u;
    }
    const uint64_t a = folder(dir[0], false), b = folder(dir[1], false);
    for (int i = 0; i < 2; i++) folder(dir[i], true);
    if (a != b) SAY("three threads make other files\n");
    printf("%d sets, %016llx %016llx\n", n, (unsigned long long)h, (unsigned long long)a);
    return 0;
}
int main(int argc, char **argv) {
    if (argc < 3) return 2;
    const int n = atoi(argv[2]);
    setenv("RELAY_ART_GPU", "0", 1);
    return !strcmp(argv[1], "words") ? words(n) : !strcmp(argv[1], "pixels") ? pixels(n) : !strcmp(argv[1], "pack") ? pack(n) : !strcmp(argv[1], "tiles") ? tiles() : !strcmp(argv[1], "lines") ? lines() : !strcmp(argv[1], "sets") ? sets(n) : 2;
}
