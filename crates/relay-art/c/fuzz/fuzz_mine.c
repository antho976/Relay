// A mesh of a maker's own, whatever is in it, under what a recipe does to it: every call on a solid, an edit, a coat of paint, bones that are found, a figure
// taken apart. [which recipe, from 128 on asked of the daemon][the call's words]0[the file: .glb, .npz, .ply, .stl, .obj, .fbx, or six bytes that say a mesh made here]. fuzz_brought.c has the
// files and one recipe each, fuzz_make.c the calls and only sound shapes; faults that take both, a call and a mesh nobody would draw, are here.
#define OWN_CHANGES
#include "fuzz/fuzz_bodies.h"
#include "fuzz/fuzz_file.h"
#include "fuzz/fuzz_recipe.h"
#include "fuzz/fuzz_work.h"
#include "far/far.h"
#include "model/npz.h"
#define KEEP "def keep(v):\n    k = type(v)\n    if k == \"solid\": a.add(v, \"Kept\")\n    elif k == \"field\": a.add(s.push(v, fine=.2), \"Kept\")\n    elif k in (\"kit\", \"piece\"): a.add(v)\n    print(v)\n"
#define BEGIN "a = Asset(\"SM_A\")\ns = solid.box((1, 1, 1))\no = solid.file(\"in.%1$s\")\n"
/// %1$s: how the file's name ends; %2$s: the words.
static const char *const RECIPES[] = {
    KEEP BEGIN "keep(%2$s)\na.done()\n",
    KEEP BEGIN "a.add(s, \"First\")\nkeep(%2$s)\na.texture({\"First\": tex.like(\"pine\"), \"Kept\": tex.like(\"oak\")}, size=64)\na.done(tris=400)\n",
    BEGIN "a.add(o, \"Oak\")\na.texture({\"Oak\": tex.mat(tex.like(\"pine\"), %2$s)}, size=64)\na.done()\n",
    "o = solid.file(\"in.%1$s\")\nn = Figure(\"SK_N\")\nn.add(o, \"Skin\")\n%2$s\nn.done()\n",
    "f = Figure(\"SK_F\").base(\"in.%1$s\")\n%2$s\nf.done()\n",
    BEGIN "a.add(o, \"Oak\")\na.done(%2$s)\n",
    KEEP BEGIN "a.add(o, \"Oak\")\na.box((.2, .2, .2), at=(0, 0, 2), mat=\"Steel\")\na.done()\n%2$s\n",
    KEEP BEGIN "k = world.kit(o)\n%2$s\na.add(k)\na.done()\n",
    "%2$s\n" BEGIN "a.add(o, \"Oak\")\na.texture({\"Oak\": tex.like(\"pine\")}, size=64)\na.done()\n",
    KEEP BEGIN "a.add(o, \"Oak\")\na.add(solid.adopt(\"in.%1$s\"), \"Pine\")\na.texture({\"Oak\": tex.adopt(\"in.%1$s\"), \"Pine\": %2$s}, size=64)\na.done()\n",
    "%2$s\nf = Figure(\"SK_F\").base(\"in.%1$s\")\nf.texture({\"Skin\": tex.like(\"leather\")}, size=64)\nf.done()\n",
    "f = Figure(\"SK_F\").base(\"in.%1$s\")\nf.texture({\"Skin\": %2$s}, size=64)\nf.done()\n",
    // %3$s: a body of sticks: taken apart, with the file as a part to put on it; of another look; painted, with a clip after what was taken and put.
    "%3$so = solid.file(\"in.%1$s\")\n%2$s\nf.done()\n",
    "%2$s\n%3$sf.texture({\"Skin\": tex.like(\"leather\")}, size=64)\nf.done()\n",
    "%3$sf.texture({\"Skin\": tex.like(\"leather\")}, size=64)\no = solid.file(\"in.%1$s\")\n%2$s\nc = f.clip(\"Own\", 1)\nc.key(0, \"head\", (0, 0, 40))\nc.key(1, \"head\", (0, 0, 0))\nf.done()\n",
};
enum { RECIPES_ = sizeof RECIPES / sizeof *RECIPES };
static size_t words_(const uint8_t *p, size_t n) { const uint8_t *e = n > 1 ? memchr(p + 1, 0, n - 1) : NULL; return e ? (size_t)(e - p) - 1 : n - 1; }

static uint32_t mine_dice(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
/// The same as a .glb with ways out, places on its pictures, colours, bones' shares: each as long as it should be or not, and with odd numbers in it, by `how`.
static Bytes layered(Mem *m, V3s at, Ids f, uint32_t how, uint32_t *luck) {
    static const char *const NAME[] = {"NORMAL", "TEXCOORD_0", "COLOR_0", "TANGENT", "TEXCOORD_1"}, *const TYPE[] = {"VEC3", "VEC2", "VEC4", "VEC4", "VEC2"};
    static const uint32_t WIDE[] = {3, 2, 4, 4, 2};
    static const float ODD[] = {NAN, INFINITY, -INFINITY, 1e30f, 0.f, -1.f, 1e-45f, 3.4e38f};
    Bytes bin = {0}, o = {0};
    bytes_put(m, &bin, at.p, at.n * 12);
    const size_t faces = bin.n;
    bytes_put(m, &bin, f.p, f.n * 4);
    const char *with = "", *views = jot_fmt(m, "{\"buffer\":0,\"byteLength\":%zu},{\"buffer\":0,\"byteOffset\":%zu,\"byteLength\":%zu}", faces, faces, f.n * 4);
    const char *acc = jot_fmt(m, "{\"bufferView\":0,\"componentType\":5126,\"count\":%zu,\"type\":\"VEC3\"},{\"bufferView\":1,\"componentType\":5125,\"count\":%zu,\"type\":\"SCALAR\"}", at.n, f.n);
    for (uint32_t k = 0; k < 5; k++) {
        if (!(how >> k & 1u)) continue;
        // One in four is of another length than there are points.
        const uint32_t dice = mine_dice(luck);
        const size_t n = dice % 4u ? at.n : dice % 3u == 0 ? at.n + 1 + dice % 9u : at.n / 2u, from = bin.n, all = n * WIDE[k];
        for (size_t i = 0; i < all; i++) {
            const float x = mine_dice(luck) % 64u == 0 && how & 128u ? ODD[mine_dice(luck) % 8u] : k == 0 ? (i % 3u == 2) : (float)(i % 11u) * .1f;
            bytes_put(m, &bin, &x, 4);
        }
        with = jot_fmt(m, "%s,\"%s\":%zu", with, NAME[k], strlen(with) ? 0u + (size_t)atoi(strrchr(with, ':') + 1) + 1u : (size_t)2);
        views = jot_fmt(m, "%s,{\"buffer\":0,\"byteOffset\":%zu,\"byteLength\":%zu}", views, from, all * 4);
        acc = jot_fmt(m, "%s,{\"bufferView\":%zu,\"componentType\":5126,\"count\":%zu,\"type\":\"%s\"}", acc, (size_t)atoi(strrchr(with, ':') + 1), n, TYPE[k]);
    }
    const char *mats = how & 32u ? "{\"name\":\"Glass\",\"extensions\":{\"KHR_materials_transmission\":{\"transmissionFactor\":1}}}" : "{\"name\":\"Leaf\",\"doubleSided\":true}";
    Bytes text = {0};
    const char *all = jot_fmt(m, "{\"asset\":{\"version\":\"2.0\"},\"scene\":0,\"scenes\":[{\"nodes\":[0]}],\"nodes\":[{\"mesh\":0%s}],\"materials\":[%s],\"meshes\":[{\"name\":\"Mine\",\"primitives\":[{\"attributes\":{\"POSITION\":0%s},\"indices\":1,\"material\":0%s}]}],\"accessors\":[%s],\"bufferViews\":[%s],\"buffers\":[{\"byteLength\":%zu}]}",
        how & 64u ? ",\"scale\":[-1,1,0]" : "", mats, with, how & 256u ? ",\"mode\":5" : "", acc, views, bin.n);
    bytes_put(m, &text, all, strlen(all));
    while (text.n % 4) PUSH(m, text, ' ');
    bytes_put(m, &o, "glTF", 4);
    bytes_u32(m, &o, 2);
    bytes_u32(m, &o, (uint32_t)(28 + text.n + bin.n));
    bytes_u32(m, &o, (uint32_t)text.n);
    bytes_put(m, &o, "JSON", 4);
    bytes_put(m, &o, text.p, text.n);
    bytes_u32(m, &o, (uint32_t)bin.n);
    bytes_put(m, &o, "BIN", 4);
    bytes_put(m, &o, bin.p, bin.n);
    return o;
}
static uint32_t least_of(uint32_t a, uint32_t b) { return a < b ? a : b; }
/// Six bytes, `M` first: the shape, how many of it, what is odd in it, a second one of those, and luck. From 128 on the first is a .glb with layers (`layered`), else an .npz.
static Bytes drawn(Mem *m, const uint8_t *p, size_t n, uint32_t most_) {
    uint32_t luck = n > 5 ? p[5] * 7919u + 1u : 1u;
    const uint32_t shape = n > 1 ? p[1] % 128u % 9u : 0u, size = n > 2 ? p[2] : 9u;
    const uint32_t many = shape == 1 && size == 255u ? 1000000u : least_of(most_, size < 200u ? 1u + size % 100u * (1u + size / 100u * 9u) : 1000u * (size - 199u));
    V3s at = {0};
    Ids f = {0};
    const uint32_t side = 2u + (uint32_t)sqrtf((float)many);
    for (uint32_t i = 0; i < many + 3u; i++) {
        const float a = (float)(i % side), b = (float)(i / side), t = (float)i * .37f;
        const V3 q = shape == 0 ? v3(a * .05f, b * .05f, 0.f)                                  // a flat sheet
            : shape == 1 ? v3(.5f, .5f, .5f)                                                    // all in one place
            : shape == 2 ? v3((float)i * .01f, 0.f, 0.f)                                        // on a line
            : shape == 3 ? v3(cosf(t) * .5f, sinf(t) * .5f, (float)i / (float)many)             // a band round and round
            : shape == 4 ? v3((float)(mine_dice(&luck) % 100u) * .01f, (float)(mine_dice(&luck) % 100u) * .01f, (float)(mine_dice(&luck) % 100u) * .01f)
            : shape == 5 ? v3((float)(i & 1u), (float)(i >> 1 & 1u), (float)(i >> 2 & 1u))      // a cube's corners over and over
            : shape == 6 ? v3(a * .05f, b * .05f, sinf(a) * cosf(b) * .1f)
            : shape == 7 ? v3((float)(i % 3u) * 1e-5f, (float)(i % 7u) * 1e-5f, (float)i * 1e-6f)
                         : v3((float)(i % 97u), (float)(i % 89u), (float)(i % 83u));
        PUSH(m, at, q);
    }
    for (uint32_t i = 0; i < many; i++) {
        uint32_t c[3] = {i, i + 1u, i + 2u};
        if (shape == 0 || shape == 6) { c[1] = i + 1u; c[2] = i + side; if (i & 1u) { c[0] = i + side; c[1] = i; c[2] = i + side - 1u; } }
        if (shape == 4) for (int k = 0; k < 3; k++) c[k] = mine_dice(&luck);
        if (shape == 5) for (int k = 0; k < 3; k++) c[k] = i * (uint32_t)(k + 1) + (uint32_t)k;
        for (int k = 0; k < 3; k++) PUSH(m, f, c[k] % (uint32_t)at.n);
    }
    bool colors = false;
    static const float ODD[] = {NAN, INFINITY, -INFINITY, 1e30f, 9.9e8f, -9.9e8f, 1e-38f, 1e-45f, -0.f, 1e6f, 1e-7f, 3.4e38f};
    for (int k = 3; k < 5; k++) {
        const uint32_t how = (size_t)k < n ? p[k] : 0u;
        const size_t one = mine_dice(&luck) % (at.n ? at.n : 1u), face = f.n < 3u ? 0u : mine_dice(&luck) % (f.n / 3u);
        switch (how % 16u) {
            case 1: if (at.n) AT(at, one).c[how / 16u % 3u] = ODD[how % 12u]; break;
            case 2: if (at.n) FILL(at, AT(at, one)); break;
            case 3: if (f.n) AT(f, face * 3u) = (uint32_t)at.n + how / 16u; break;
            case 4: if (f.n) AT(f, face * 3u) = AT(f, face * 3u + 1u); break;
            case 5: for (size_t i = 0; i < at.n; i++) for (int j = 0; j < 3; j++) at.p[i].c[j] *= how & 128u ? 1e8f : 1e-8f; break;
            case 6: for (size_t i = 0; i < f.n; i += 3) { const uint32_t was = f.p[i]; f.p[i] = f.p[i + 1]; f.p[i + 1] = was; } break;
            case 7: for (size_t i = 0; i < f.n; i++) f.p[i] = f.p[i % 3u]; break;                // one face as many times
            case 8: colors = true; break;
            case 9: f.n = 0; break;
            case 10: if (at.n > how / 16u) at.n = how / 16u; break;
            case 11: for (size_t i = 0; i < at.n; i++) at.p[i].c[how / 16u % 3u] = 0.f; break;
            case 12: if (at.n) AT(at, one).c[how / 16u % 3u] = 9e8f; break;
            default: break;
        }
    }
    if (n > 1 && p[1] & 128u) return layered(m, at, f, mine_dice(&luck) % 512u, &luck);
    ImportArray of[3] = {{.name = "v", .p = (const uint8_t *)at.p, .rows = at.n, .deep = 1, .each = 3, .kind = 'f', .size = 4}, {.name = "f", .p = (const uint8_t *)f.p, .rows = f.n / 3u, .deep = 1, .each = 3, .kind = 'i', .size = 4},
        {.name = "c", .p = (const uint8_t *)at.p, .rows = at.n, .deep = 1, .each = 3, .kind = 'f', .size = 4}};
    return import_npz_of(m, of, colors ? 3 : 2);
}
static const char *ends(const uint8_t *p, size_t n) {
    return n > 4 && !memcmp(p, "glTF", 4) ? "glb" : n > 4 && !memcmp(p, "PK\3\4", 4) ? "npz" : n && *p == 'M' ? n > 1 && p[1] & 128 ? "glb" : "npz" : n > 3 && !memcmp(p, "ply", 3) ? "ply" : n > 7 && !memcmp(p, "Kaydara", 7) ? "fbx" : n > 5 && !memcmp(p, "solid", 5) ? "stl" : "obj";
}
static const char *const SAID[] = {"\"top\"", "\"bottom\"", "\"sides\"", "\"edges\"", "\"points\"", "\"sharp\"", "\"last\"", "\"last.side\"", "\"last.rim\"", "\"open\"", "\"all\"", "\"x\"", "\"-x\"", "\"y\"", "\"z\"", "\"up\"", "\"wood\"", "\"build\"", "\"crease\"", "\"smooth\"", "\"stamp\"",
    "\"inflate\"", "\"Oak\"", "\"Leg\"", "\"Hips\"", "\"front\"", "\"star\"", "\"fbm\"", "\"linear\"", "\"hands\"", "\"edges\"", "\"hull\"", "\"mesh\"", "\"#8a3b20\""};
size_t LLVMFuzzerCustomMutator(uint8_t *p, size_t n, size_t most_, unsigned seed) {
    static uint8_t own[FILE_ROOM];
    if (n < 3 || most_ < 16 || n > sizeof own) { memcpy(p, "\0o\0M\0\11\0\0\0", 10); return 10; }
    const size_t k = words_(p, n), from = 2 + k > n ? n : 2 + k;
    if (seed % 41 == 0) { p[0] = (uint8_t)(seed / 41 % RECIPES_ | (seed / 41 / RECIPES_ % 2 ? 128 : 0)); return n; }
    if (seed % 5 < 2) {                                                     // the words, the file as it is
        memcpy(own, p, n);
        const size_t rest = n - from, room = most_ - rest - 2;
        if (most_ < rest + 2 + 4) return n;
        size_t now = text_said(p + 1, k, room < k + 200 ? room : k + 200, seed / 5, SAID, sizeof SAID / sizeof *SAID);
        for (size_t i = 0; i < now; i++) if (!p[1 + i]) p[1 + i] = ' ';
        p[1 + now] = 0;
        copy(p + 2 + now, own + from, rest);
        return 2 + now + rest;
    }
    if (from < n && p[from] == 'M' && seed % 3) {
        for (unsigned x = seed / 15, many = 1 + x % 3, i = 0; i < many; i++, x = x * 2654435761u + 1u) { const size_t at = from + 1 + (x >> 4) % 5; if (at < n) p[at] = (uint8_t)(x >> 12); }
        return n;
    }
    return from + file_changed(p + from, n - from, most_ - from, seed / 5);
}
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    static MakeTool *t;
    if (n < 2) return 0;
    if (!t) { work(); t = tool(); t->stand = afar_stand; }
    Mem m;
    mem_open(&m);
    const size_t k = words_(p, n), from = 2 + k > n ? n : 2 + k;
    Bytes file = {0}, words = {0};
    bytes_put(&m, &file, p + from, n - from);
    bytes_put(&m, &words, p + 1, k);
    PUSH(&m, words, 0);
    // What looks at every face from every point takes a minute where thousands lie in one place, which nobody makes: such a mesh is no larger there.
    static const char *const HEAVY[] = {"sculpt", "push", "cracks", "ball", "meld", "clay", "scatter", "array", "worn", "take", "change"};
    uint32_t most_ = 60000;
    for (size_t i = 0; i < sizeof HEAVY / sizeof *HEAVY; i++) if (strstr((const char *)words.p, HEAVY[i])) most_ = 3000;
    // What is adopted is cut as fine as its size asks, and painted: of thousands of triangles that each go through all of it two million and more, a minute by the program itself.
    const unsigned which = (p[0] & 127) % RECIPES_;
    if (which == 9) most_ = 300;
    // Clay asks at each of its million points how often a line crosses the mesh: of 60 triangles thrown anywhere (shape 4) 37 s, of a thousand minutes. Thirty are as tangled.
    static const char *const CLAY[] = {"ball", "meld", "clay"};
    if (file.n > 1 && file.p[1] % 128u % 9u == 4u) for (size_t i = 0; i < sizeof CLAY / sizeof *CLAY; i++) if (strstr((const char *)words.p, CLAY[i])) most_ = 30;
    if (file.n && file.p[0] == 'M') file = drawn(&m, p + from, n - from, most_);
    const char *end = ends(p + from, n - from), *rel = jot_fmt(&m, "in.%s", end);
    work_put(rel, file.p, file.n);
    const char *text = jot_fmt(&m, RECIPES[(p[0] & 127) % RECIPES_], end, (const char *)words.p, BODIES[words.n % 7u ? 3 : words.n % BODIES_]);
    // A find to be tried by the program itself: FUZZ_KEEP=<folder> writes the recipe and its file there.
    const char *keep = getenv("FUZZ_KEEP");
    if (keep) for (int i = 0; i < 2; i++) {
        FILE *f = fopen(jot_fmt(&m, "%s/%s", keep, i ? rel : "mine.star"), "wb");
        if (!f || fwrite(i ? file.p : (const uint8_t *)text, 1, i ? file.n : strlen(text), f) != (i ? file.n : strlen(text)) || fclose(f)) give_up("nothing can be kept there");
    }
    // From 128 on as the daemon has it: built, looked at and told, with what is read of it long after it was made.
    if (p[0] & 128) {
        JsonWrong bad;
        const char *ask = jot_fmt(&m, "{\"op\":\"%s\",\"%s\":\"mine.star\",\"root\":\"%s\"}", words.n % 4u ? "build" : "check", words.n % 4u ? "recipe" : "path", work_root);
        work_put("mine.star", text, strlen(text));
        work_ask(&m, jot_read(&m, (Text){ask, strlen(ask)}, &bad));
        unlink(jot_fmt(&m, "%s/%s", work_root, rel));
        mem_close(&m);
        return 0;
    }
    MakeFiles out;
    MakeNotes notes;
    MakeWrong wrong;
    if (make_recipe(t, &m, &(MakeAsk){.file = "mine.star", .text = text, .n = strlen(text), .root = work_root}, &out, &notes, &wrong)) for (size_t i = 0; i < out.n; i++) {
        LOOK(out.p[i].b);
        if (strchr(out.p[i].name, '/')) give_up("a file that would lie elsewhere");
    }
    else if (!wrong.message || !*wrong.message) give_up("refused without a reason");
    unlink(jot_fmt(&m, "%s/%s", work_root, rel));
    mem_close(&m);
    return 0;
}
