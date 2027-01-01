// file/ by itself: each reader gets good files and tens of thousands of spoilt ones, and what is written reads back.
//   test all              everything once, small
//   test spoil <times>    good files with parts cut, flipped, repeated and lengthened
//   test save             saving, and what it leaves when it cannot
//   test speed            how long the large ones take
// With -DFUZZ=1 (JSON), 2 (PNG) or 3 (.glb) it is a libFuzzer target instead: see c/file/fuzz.sh.
// run: all
// run: spoil 30000
// run: save
// threads: all
#include "file/glb.h"
#include "file/near.h"
#include "file/png.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: not so: %s\n", __FILE__, __LINE__, #x); exit(1); } } while (0)

static uint64_t seed = 1;
static uint32_t rnd(uint32_t n) { seed ^= seed << 13; seed ^= seed >> 7; seed ^= seed << 17; return n ? (uint32_t)((seed >> 11) % n) : 0; }

// ---- what every answer has to be, good or not: true if it was read

static bool try_json(const uint8_t *p, size_t n) {
    Mem m;
    mem_open(&m);
    Json j;
    JsonWrong w;
    bool good = json_read(&m, p, n, &j, &w);
    if (good) {
        // Written and read again it is the same text.
        for (int pretty = 0; pretty < 2; pretty++) {
            JsonOut a = json_out(&m, pretty), b = json_out(&m, pretty);
            json_put(&a, &j);
            Json again;
            CHECK(json_read(&m, a.to.p, a.to.n, &again, &w));
            json_put(&b, &again);
            CHECK(a.to.n == b.to.n && !memcmp(a.to.p, b.to.p, a.to.n));
        }
    } else CHECK(w.why[0] && w.line);
    mem_close(&m);
    return good;
}
static bool try_png(const uint8_t *p, size_t n) {
    bool good = false;
    for (int as8 = 0; as8 < 2; as8++) {
        Mem m;
        mem_open(&m);
        Png g;
        Wrong w = {{0}};
        if (png_read(&m, p, n, as8, &g, &w)) {
            good = true;
            CHECK(g.px.n == g.row * g.high && g.wide && g.high);
            unsigned sum = 0;
            for (size_t i = 0; i < g.px.n; i++) sum += g.px.p[i];
            CHECK(sum < UINT32_MAX);
        } else CHECK(w.why[0]);
        mem_close(&m);
    }
    return good;
}
static bool try_glb(const uint8_t *p, size_t n) {
    bool good = false;
    for (int bare = 0; bare < 2; bare++) {
        Mem m;
        mem_open(&m);
        Glb g;
        Wrong w = {{0}};
        if (glb_read(&m, p, n, bare, DECODE_PNG, &g, &w)) {
            good = true;
            CHECK(g.at.n == g.facing.n && g.at.n == g.color.n && (!g.uv.n || g.uv.n == g.at.n) && (bare || g.pieces.n));
            for (size_t i = 0; i < g.faces.n; i++) for (int k = 0; k < 3; k++) CHECK(g.faces.p[i].v[k] < g.at.n);
            if (g.pieces.n) CHECK(AT(g.pieces, g.pieces.n - 1).until == g.faces.n);
            for (size_t i = 0; i < g.pieces.n; i++) CHECK(g.pieces.p[i].texture == NONE16 || g.pieces.p[i].texture < g.textures.n);
        } else CHECK(w.why[0]);
        mem_close(&m);
    }
    return good;
}

/// Sums of a PNG's parts put right, so that what is spoilt inside them is read.
static void sums_right(Bytes *b) {
    Crc c;
    crc_open(&c);
    for (size_t at = 8; b->n >= 12 && at <= b->n - 12; ) {
        uint32_t n;
        memcpy(&n, b->p + at, 4);
        n = __builtin_bswap32(n);
        if (n > b->n - at - 12) { n = (uint32_t)(b->n - at - 12); uint32_t x = __builtin_bswap32(n); memcpy(b->p + at, &x, 4); }
        uint32_t s = __builtin_bswap32(file_crc(&c, 0, b->p + at + 4, (size_t)n + 4));
        memcpy(b->p + at + 8 + n, &s, 4);
        at += 12 + (size_t)n;
    }
}

#ifdef FUZZ
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n);
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    (void)rnd;
    if (FUZZ == 2) {
        // A sum that is right is not to be guessed: each file is read with its own, and with them put right.
        Mem m;
        mem_open(&m);
        Bytes b = {0};
        bytes_put(&m, &b, p, n);
        sums_right(&b);
        try_png(b.p, b.n);
        mem_close(&m);
    }
    bool (*const TRY[3])(const uint8_t *, size_t) = {try_json, try_png, try_glb};
    TRY[FUZZ - 1](p, n);
    return 0;
}
#else

// ---- good files to begin with

static const char *const TEXTS[] = {
    "{\"a\":[1,2.5,-3e10,null,true,false],\"b\":{\"c\":\"\\u00e9\\n\\ud83d\\ude00 plain\",\"c\":[]},\"\":{}}",
    "  [ [ [ ] , { } ] , \"\\\\\\\"\\/\\b\\f\\n\\r\\t\" , 1E5 , 0.1e-7 ]  ",
    "{\"k0\":0,\"k1\":1,\"k2\":2,\"k3\":3,\"k4\":4,\"k5\":5,\"k6\":6,\"k7\":7,\"k8\":8,\"k9\":9,\"k10\":10,\"k11\":11,\"k12\":12,\"k13\":13,\"k14\":14,\"k15\":15,\"k16\":16,\"k17\":17,\"k3\":[]}",
    "[{\"$serde_json::private::Number\":\"1.5e+3\"},12345678901234567890123]",
};

/// A picture of any kind, with the parts files have beside their pixels. Interlaced ones and small bits are packed plainly.
static Bytes picture(Mem *m, uint32_t wide, uint32_t high, unsigned kind, unsigned bits, bool laced, bool packed) {
    Bytes px = {0}, out = {0};
    Wrong w;
    size_t row = ((size_t)wide * png_channels(kind) * bits + 7) / 8;
    if (kind != PNG_PALETTE && bits >= 8 && !laced) {
        uint8_t *p = bytes_more(m, &px, row * high);
        for (size_t i = 0; i < row * high; i++) p[i] = (uint8_t)(i % row / 3 + rnd(4));
        CHECK(png_write(m, &(PngAsk){.wide = wide, .high = high, .kind = (uint8_t)kind, .bits = (uint8_t)bits, .how = packed ? PNG_SMALL : PNG_QUICK, .srgb = true, .key = "said", .text = "of it"}, px.p, px.n, &out, &w));
        return out;
    }
    static const uint8_t PASS[7][4] = {{0, 0, 8, 8}, {4, 0, 8, 8}, {0, 4, 4, 8}, {2, 0, 4, 4}, {0, 2, 2, 4}, {1, 0, 2, 2}, {0, 1, 1, 2}};
    for (int k = 0; k < (laced ? 7 : 1); k++) {
        uint32_t x = laced ? (wide + PASS[k][2] - 1u - PASS[k][0]) / PASS[k][2] : wide, y = laced ? (high + PASS[k][3] - 1u - PASS[k][1]) / PASS[k][3] : high;
        size_t r = ((size_t)x * png_channels(kind) * bits + 7) / 8;
        for (uint32_t i = 0; x && i < y; i++) { PUSH(m, px, (uint8_t)rnd(5)); for (size_t b = 0; b < r; b++) PUSH(m, px, (uint8_t)rnd(256)); }
    }
    CHECK(px.n < 65536);
    Crc sums;
    crc_open(&sums);
    static const uint8_t SIGN[8] = {137, 80, 78, 71, 13, 10, 26, 10};
    bytes_put(m, &out, SIGN, 8);
    Bytes head = {0}, zip = {0};
    uint32_t size[2] = {__builtin_bswap32(wide), __builtin_bswap32(high)};
    bytes_put(m, &head, size, 8);
    uint8_t rest[5] = {(uint8_t)bits, (uint8_t)kind, 0, 0, laced};
    bytes_put(m, &head, rest, 5);
    uint8_t start[7] = {0x78, 1, 1, (uint8_t)px.n, (uint8_t)(px.n >> 8), (uint8_t)~px.n, (uint8_t)(~px.n >> 8)};
    bytes_put(m, &zip, start, 7);
    bytes_put(m, &zip, px.p, px.n);
    uint32_t sum = __builtin_bswap32(file_adler(1, px.p, px.n));
    bytes_put(m, &zip, &sum, 4);
    uint8_t colors[48];
    for (int i = 0; i < 48; i++) colors[i] = (uint8_t)(i * 5);
    struct { const char *name; const void *p; size_t n; } part[] = {{"IHDR", head.p, head.n}, {"PLTE", colors, kind == PNG_PALETTE ? 48 : 0}, {"tRNS", colors, kind == PNG_PALETTE ? 9 : kind == PNG_GREY ? 2 : kind == PNG_RGB ? 6 : 0}, {"IDAT", zip.p, zip.n}, {"IEND", NULL, 0}};
    for (int i = 0; i < 5; i++) {
        if (!part[i].n && i != 4) continue;
        uint32_t n = __builtin_bswap32((uint32_t)part[i].n), c = file_crc(&sums, file_crc(&sums, 0, (const uint8_t *)part[i].name, 4), part[i].p, part[i].n);
        c = __builtin_bswap32(c);
        bytes_put(m, &out, &n, 4);
        bytes_put(m, &out, part[i].name, 4);
        bytes_put(m, &out, part[i].p, part[i].n);
        bytes_put(m, &out, &c, 4);
    }
    return out;
}

/// A sheet of `side` by `side` squares, with everything a mesh may have; `n` triangles are 2 side².
static Bytes model(Mem *m, uint32_t side, GlbLook look) {
    LIST(uint32_t, Whole);
    Floats at = {0}, normal = {0}, uv = {0}, tangent = {0}, sign = {0};
    Whole corner = {0}, mat = {0}, part = {0};
    Bytes color = {0};
    for (uint32_t y = 0; y <= side; y++) for (uint32_t x = 0; x <= side; x++) {
        PUSH(m, at, (float)x * 0.1f); PUSH(m, at, (float)y * 0.1f); PUSH(m, at, sinf((float)(x * y) * 0.01f));
    }
    for (uint32_t y = 0; y < side; y++) for (uint32_t x = 0; x < side; x++) {
        uint32_t a = y * (side + 1) + x, c[6] = {a, a + 1, a + side + 2, a, a + side + 2, a + side + 1};
        for (int k = 0; k < 6; k++) {
            PUSH(m, corner, c[k]);
            uint32_t cx = c[k] % (side + 1), cy = c[k] / (side + 1);
            float l = sqrtf(1.f + (float)(cx % 7) * 0.01f);
            PUSH(m, normal, 0.f); PUSH(m, normal, sqrtf((float)(cx % 7) * 0.01f) / l); PUSH(m, normal, 1.f / l);
            PUSH(m, uv, (float)cx / (float)side); PUSH(m, uv, (float)cy / (float)side);
            PUSH(m, tangent, (float)(k % 2)); PUSH(m, tangent, 0.f); PUSH(m, tangent, 0.f);
            PUSH(m, sign, cx % 9 ? 1.f : -1.f);
            for (int q = 0; q < 4; q++) PUSH(m, color, (uint8_t)(cx * (uint32_t)q));
        }
        for (int k = 0; k < 2; k++) { PUSH(m, mat, x * 3 / side); PUSH(m, part, y % 5); }
    }
    Bytes skin = picture(m, 16, 8, PNG_RGBA, 8, false, true), flat = picture(m, 4, 4, PNG_RGB, 8, false, false);
    const char *mats[3] = {"M_Sheet", "M_leaf \"a\"", "M_Other"};
    GlbMaps maps[2] = {{.material = "M_Sheet", .within = true, .file = {{skin.p, skin.n}, {flat.p, flat.n}, {flat.p, flat.n}, {0}, {flat.p, flat.n}}, .grained = true, .metres = 1.25f, .strength = 0.3f}, {.material = "M_Other"}};
    static const float box[4][3] = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    static const uint32_t sides[12] = {0, 2, 1, 0, 1, 3, 1, 2, 3, 0, 3, 2};
    GlbMesh hull = {.at = box, .corner = sides, .many = 4, .n = 12};
    static const GlbSocket SOCKETS[2] = {{"Lamp", {1.f, 2.f, 3.f}, {0.f, 0.f, 0.f, 1.f}}, {"a \"b\"", {0.f, -0.5f, 0.f}, {0.f, 0.f, 0.6f, 0.8f}}};
    GlbAsk ask = {.sockets = SOCKETS, .n_sockets = 2, .name = "SM_Sheet", .mats = mats, .n_mats = 3, .collision = &hull, .n_collision = 1, .maps = maps, .n_maps = 2, .mesh = {
        .at = (const float (*)[3])(const void *)at.p, .corner = corner.p, .many = at.n / 3, .n = corner.n, .normal = (const float (*)[3])(const void *)normal.p, .uv = (const float (*)[2])(const void *)uv.p,
        .uv2 = (const float (*)[2])(const void *)uv.p, .tangent = (const float (*)[3])(const void *)tangent.p, .tangent_w = sign.p, .color = (const uint8_t (*)[4])(const void *)color.p, .mat = mat.p, .part = part.p}};
    Bytes out = {0};
    Wrong w;
    CHECK(glb_write(m, &ask, look, &out, &w));
    // Y is up in a file; a picture has no use for what is empty.
    static const char LAMP[] = "{\"name\":\"SOCKET_Lamp\",\"translation\":[1.0,3.0,-2.0]";
    CHECK((memmem(out.p, out.n, LAMP, sizeof LAMP - 1) != NULL) == (look == GLB_GAME));
    return out;
}

/// A card on two bones, with a clip.
static Bytes figure(Mem *m) {
    static const char SAID[] = "{\"asset\":{\"version\":\"2.0\"},\"scenes\":[{\"nodes\":[0,1]}],\"nodes\":[{\"mesh\":0,\"skin\":0,\"translation\":[50,0,0]},{\"children\":[2]},{\"translation\":[0,1,0],\"rotation\":[0,0.6,0,0.8]}],"
        "\"meshes\":[{\"name\":\"card\",\"primitives\":[{\"attributes\":{\"POSITION\":0,\"JOINTS_0\":1,\"WEIGHTS_0\":2}},{\"mode\":5,\"attributes\":{\"POSITION\":0}}]}],\"skins\":[{\"joints\":[1,2],\"inverseBindMatrices\":3}],"
        "\"animations\":[{\"name\":\"Walk\",\"samplers\":[{\"input\":4,\"output\":5},{\"input\":4,\"output\":5,\"interpolation\":\"STEP\"}],\"channels\":[{\"sampler\":0,\"target\":{\"node\":1,\"path\":\"translation\"}},{\"sampler\":1,\"target\":{\"node\":2,\"path\":\"scale\"}}]}],"
        "\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\"},{\"bufferView\":1,\"componentType\":5121,\"count\":3,\"type\":\"VEC4\"},{\"bufferView\":2,\"componentType\":5126,\"count\":3,\"type\":\"VEC4\"},"
        "{\"bufferView\":3,\"componentType\":5126,\"count\":2,\"type\":\"MAT4\"},{\"bufferView\":4,\"componentType\":5126,\"count\":2,\"type\":\"SCALAR\"},{\"bufferView\":5,\"componentType\":5126,\"count\":2,\"type\":\"VEC3\"}],"
        "\"bufferViews\":[{\"byteLength\":36},{\"byteOffset\":36,\"byteLength\":12},{\"byteOffset\":48,\"byteLength\":48},{\"byteOffset\":96,\"byteLength\":128},{\"byteOffset\":224,\"byteLength\":8},{\"byteOffset\":232,\"byteLength\":24}]}   ";
    static const float card[9] = {0, 0, 0, 2, 0, 0, 0, 1, 0}, pull[12] = {1, 0, 0, 0, 1, 0, 0, 0, .5f, .5f, 0, 0}, was[32] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, -1, 0, 1}, when[2] = {0, 1}, where[6] = {0, 0, 0, 9, 3, 0};
    static const uint8_t joints[12] = {0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0};
    uint32_t text = (uint32_t)(sizeof SAID - 1) & ~3u;
    Bytes b = {0};
    bytes_put(m, &b, "glTF", 4); bytes_u32(m, &b, 2); bytes_u32(m, &b, 28 + text + 256); bytes_u32(m, &b, text);
    bytes_put(m, &b, "JSON", 4); bytes_put(m, &b, SAID, text); bytes_u32(m, &b, 256); bytes_put(m, &b, "BIN\0", 4);
    bytes_put(m, &b, card, 36); bytes_put(m, &b, joints, 12); bytes_put(m, &b, pull, 48); bytes_put(m, &b, was, 128); bytes_put(m, &b, when, 8); bytes_put(m, &b, where, 24);
    return b;
}

/// A .glb that is only what it says: numbers no view holds are zeros.
static Bytes only_said(Mem *m, const char *json) {
    Bytes b = {0};
    uint32_t n = (uint32_t)strlen(json), pad = -n & 3;
    bytes_put(m, &b, "glTF", 4); bytes_u32(m, &b, 2); bytes_u32(m, &b, 20 + n + pad); bytes_u32(m, &b, n + pad);
    bytes_put(m, &b, "JSON", 4); bytes_put(m, &b, json, n); bytes_put(m, &b, "   ", pad);
    return b;
}

/// A triangle whose places are nothing but changes (sparse), or changes to those of a view: corner 1 to (4, 5, 6). `other`: its numbers are in a second buffer.
static Bytes changes(Mem *m, bool on_view, bool other) {
    const char *base = on_view ? "\"bufferView\":2," : "";
    char json[900];
    snprintf(json, sizeof json, "{\"scenes\":[{\"nodes\":[0]}],\"nodes\":[{\"mesh\":0}],\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0}}]}],"
        "\"accessors\":[{%s\"componentType\":5126,\"count\":3,\"type\":\"VEC3\",\"sparse\":{\"count\":1,\"indices\":{\"bufferView\":0,\"componentType\":5123},\"values\":{\"bufferView\":1}}}],"
        "\"bufferViews\":[{\"byteLength\":2},{\"byteOffset\":4,\"byteLength\":12},{\"buffer\":%d,\"byteOffset\":16,\"byteLength\":36}],\"buffers\":[{\"byteLength\":52}]}", base, other);
    Bytes b = only_said(m, json);
    static const uint16_t WHICH[2] = {1, 0};
    static const float TO[3] = {4.f, 5.f, 6.f}, AT[9] = {7.f, 0.f, 0.f, 7.f, 0.f, 0.f, 7.f, 1.f, 0.f};
    bytes_u32(m, &b, 52); bytes_put(m, &b, "BIN", 4); bytes_put(m, &b, WHICH, 4); bytes_put(m, &b, TO, 12); bytes_put(m, &b, AT, 36);
    return b;
}

// ---- spoiling

/// The file with one to four things done to it.
static Bytes spoilt(Mem *m, const Bytes *good) {
    Bytes b = {0};
    bytes_put(m, &b, good->p, good->n);
    for (uint32_t k = rnd(4) + 1; k && b.n; k--) {
        size_t at = rnd((uint32_t)b.n), len = rnd(b.n - at < 64 ? (uint32_t)(b.n - at) : 64) + 1;
        if (len > b.n - at) len = b.n - at;
        switch (rnd(8)) {
            case 0: b.n = at; break;
            case 1: b.p[at] = (uint8_t)(b.p[at] ^ 1u << rnd(8)); break;
            case 2: b.p[at] = (uint8_t)rnd(256); break;
            case 3: { uint32_t x = rnd(3) ? UINT32_MAX - rnd(8) : rnd(UINT32_MAX); memcpy(b.p + at, &x, len < 4 ? len : 4); break; }
            case 4: { Bytes part = {0}; bytes_put(m, &part, b.p + at, len); bytes_put(m, &part, b.p + at, b.n - at); b.n = at; bytes_put(m, &b, part.p, part.n); break; }
            case 5: memmove(b.p + at, b.p + at + len, b.n - at - len); b.n -= len; break;
            case 6: { static const char WORDS[] = "9999999999-1e999[]{}\",:null0"; for (size_t i = 0; i < len && i < 4; i++) b.p[at + i] = (uint8_t)WORDS[rnd(sizeof WORDS - 1)]; break; }
            default: { uint8_t *p = bytes_more(m, &b, len); for (size_t i = 0; i < len; i++) p[i] = (uint8_t)rnd(256); }
        }
    }
    return b;
}
static void spoil(size_t times) {
    Mem keep;
    mem_open(&keep);
    Bytes png[12], glb[4];
    size_t n_png = 0;
    for (unsigned laced = 0; laced < 2; laced++) {
        png[n_png++] = picture(&keep, 19, 7, PNG_PALETTE, laced ? 4 : 8, laced, false);
        png[n_png++] = picture(&keep, 13, 9, PNG_GREY, laced ? 1 : 2, laced, false);
        png[n_png++] = picture(&keep, 9, 9, PNG_RGB, laced ? 16 : 8, laced, true);
        png[n_png++] = picture(&keep, 40, 5, PNG_RGBA, 8, laced, false);
        png[n_png++] = picture(&keep, 17, 3, PNG_GREY_ALPHA, 16, laced, true);
    }
    glb[0] = model(&keep, 3, GLB_GAME);
    glb[1] = model(&keep, 2, GLB_PARTS);
    glb[2] = figure(&keep);
    glb[3] = changes(&keep, true, false);
    size_t good[3] = {0};
    for (size_t i = 0; i < times; i++) {
        Mem m;
        mem_open(&m);
        const char *t = TEXTS[i % 4];
        Bytes b = spoilt(&m, &(Bytes){(uint8_t *)(uintptr_t)t, strlen(t), 0});
        good[0] += try_json(b.p, b.n);
        b = spoilt(&m, &png[i % n_png]);
        if (i % 4) sums_right(&b);
        good[1] += try_png(b.p, b.n);
        b = spoilt(&m, &glb[i % 4]);
        good[2] += try_glb(b.p, b.n);
        mem_close(&m);
    }
    printf("%zu spoilt files a reader; still read: %zu JSON, %zu PNG, %zu .glb\n", times, good[0], good[1], good[2]);
    mem_close(&keep);
}

// ---- the rest

static void put_at(Mem *m, const char *dir, const char *name) { size_t cap = 0; const size_t n = strlen(dir) + strlen(name) + 2; char *p = mem_grow(m, NULL, &cap, n, 1); snprintf(p, n, "%s/%s", dir, name); FILE *f = fopen(p, "wb"); CHECK(f && !fclose(f)); }
/// What is said of a file that is not there: the one that was meant, and nothing of one that is like none.
static void near_(void) {
    Mem m; mem_open(&m);
    char dir[] = "/tmp/art-near-XXXXXX", path[256];
    CHECK(mkdtemp(dir));
    static const char *const THERE[] = {"rock.glb", "body.glb", "front.png", ".hidden.glb"};
    for (int i = 0; i < 4; i++) put_at(&m, dir, THERE[i]);
    static const struct { const char *asked, *says; } ALL[] = {{"in/rock.glb", ""}, {"in/rok.glb", "; did you mean in/rock.glb?"}, {"in/Rock.GLB", "; did you mean in/rock.glb?"}, {"in/rock.png", "; did you mean in/rock.glb?"}, {"in/chair.glb", "body.glb, rock.glb"}, {"in/none/rock.glb", ": there is no folder in/none"}};
    for (size_t i = 0; i < sizeof ALL / sizeof *ALL; i++) {
        snprintf(path, sizeof path, "%s/%s", dir, ALL[i].asked + 3);
        const char *is = file_near(&m, path, ALL[i].asked);
        if (*ALL[i].says ? !strstr(is, ALL[i].says) : *is != 0) { fprintf(stderr, "%s: said is \"%s\", not \"%s\"\n", ALL[i].asked, is, ALL[i].says); exit(1); }
    }
    // A name longer than any, and one with no letter in it.
    memset(path, 'a', sizeof path - 1); path[sizeof path - 1] = 0;
    CHECK(file_near(&m, path, path)); CHECK(file_near(&m, "", "")); CHECK(file_near(&m, "/", "/"));
    for (int i = 0; i < 4; i++) { snprintf(path, sizeof path, "%s/%s", dir, THERE[i]); CHECK(!unlink(path)); }
    CHECK(!rmdir(dir));
    mem_close(&m);
}
static void all(void) {
    near_();
    Mem m;
    mem_open(&m);
    for (size_t i = 0; i < 4; i++) CHECK(try_json((const uint8_t *)TEXTS[i], strlen(TEXTS[i])));
    // Each number reads back as it was.
    for (int i = 0; i < 300000; i++) {
        uint64_t b = (uint64_t)rnd(UINT32_MAX) << 32 | rnd(UINT32_MAX);
        double x, y;
        memcpy(&x, &b, 8);
        if (!isfinite(x)) continue;
        char t[REAL_ROOM + 1] = {0};
        Json j = {.kind = JSON_NUMBER, .n = real_text(x, t), .text = t};
        CHECK(json_f64(&j, &y) && !memcmp(&x, &y, 8));
        float f = (float)((double)rnd(UINT32_MAX) * pow(10., (double)rnd(70) - 45.));
        if (!isfinite(f)) continue;
        t[real32_text(f, t)] = 0;
        CHECK(strtof(t, NULL) == f);
    }
    // The two sums, of every length up to 300 and in two pieces, against the plainest way.
    Crc c;
    crc_open(&c);
    uint8_t some[300];
    for (size_t i = 0; i < sizeof some; i++) some[i] = (uint8_t)(i % 3 ? rnd(256) : 255);
    for (size_t n = 0; n <= sizeof some; n++) {
        uint32_t x = UINT32_MAX, a = 1, b = 0;
        for (size_t i = 0; i < n; i++) { x ^= some[i]; for (int k = 0; k < 8; k++) x = x >> 1 ^ (x & 1 ? 0xEDB88320u : 0); a = (a + some[i]) % 65521; b = (b + a) % 65521; }
        size_t cut = rnd((uint32_t)n + 1);
        CHECK(file_crc(&c, file_crc(&c, 0, some, cut), some + cut, n - cut) == ~x && file_adler(file_adler(1, some, cut), some + cut, n - cut) == (b << 16 | a));
    }
    unsigned pictures = 0;
    for (unsigned kind = 0; kind < 7; kind++) for (unsigned bits = 1; bits <= 16; bits *= 2) for (int how = 0; how < 4; how++) for (uint32_t wide = 1; wide < 40; wide += 5) {
        if (kind == 1 || kind == 5 || (kind == PNG_PALETTE && bits == 16) || (bits < 8 && kind != PNG_GREY && kind != PNG_PALETTE)) continue;
        Bytes b = picture(&m, wide, 1 + rnd(12), kind, bits, how & 1, how & 2);
        CHECK(try_png(b.p, b.n));
        Png g;
        Wrong w;
        CHECK(png_rgba(&m, b.p, b.n, &g, &w) && g.px.n == (size_t)g.wide * g.high * 4);
        pictures++;
    }
    for (int look = 0; look < 5; look++) { Bytes b = model(&m, 9, (GlbLook)look); CHECK(try_glb(b.p, b.n)); }
    Bytes b = figure(&m);
    CHECK(try_glb(b.p, b.n));
    // Without a scene there are no bones, and a skin of none hung on them all the same: read bare its corners were put by a bone past the end of the list.
    static const char NO_BONES[] = "{\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0}}]}],\"skins\":[{}],\"accessors\":[{\"count\":3,\"type\":\"VEC3\"}]}";
    b = only_said(&m, NO_BONES);
    Glb g;
    Wrong w;
    CHECK(try_glb(b.p, b.n) && !glb_read(&m, b.p, b.n, true, DECODE_PNG, &g, &w));
    // Places that are changes to others, or to none; and numbers of a buffer that is not in the file.
    for (int on = 0; on < 2; on++) {
        b = changes(&m, on, false);
        CHECK(try_glb(b.p, b.n) && glb_read(&m, b.p, b.n, true, DECODE_PNG, &g, &w) && g.at.n == 3);
        float most = -1e9f, least = 1e9f;
        for (size_t i = 0; i < 3; i++) for (int k = 0; k < 3; k++) { const float x = g.at.p[i].v[k]; most = x > most ? x : most; if (!k) least = x < least ? x : least; }
        CHECK(most == (on ? 7.f : 6.f) && least == (on ? 4.f : 0.f));
    }
    b = changes(&m, true, true);
    CHECK(!try_glb(b.p, b.n));
    // Three images of the same bytes are one picture: 600 of them, in a file of 94 kB, took gigabytes.
    CHECK(file_load(&m, "../tests/fuzz/glb/one-picture-thrice.glb", 1 << 20, &b, &w) && glb_read(&m, b.p, b.n, false, DECODE_PNG, &g, &w) && g.textures.n == 1);
    for (size_t i = 0; i < 3; i++) CHECK(AT(g.pieces, i).texture == 0);
    // The 65537th skin was taken for the first.
    static const char FAR_SKIN[] = "{\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0,\"JOINTS_0\":1,\"WEIGHTS_0\":1}}]}],\"nodes\":[{\"mesh\":0,\"skin\":65536}],\"scenes\":[{\"nodes\":[0]}],\"skins\":[{\"joints\":[0]}],\"accessors\":[{\"count\":3,\"type\":\"VEC3\"},{\"count\":3,\"type\":\"VEC4\"}]}";
    b = only_said(&m, FAR_SKIN);
    CHECK(!glb_read(&m, b.p, b.n, true, DECODE_PNG, &g, &w) && strstr(w.why, "a skin it does not have"));
    // A grey picture of a gigabyte is four of them in red, green, blue: it is told so before it is unpacked, and not for what else is wrong with it.
    static const uint8_t WIDE[] = {137, 80, 78, 71, 13, 10, 26, 10, 0, 0, 0, 13, 'I', 'H', 'D', 'R', 0, 0, 125, 0, 0, 0, 128, 232, 8, 0, 0, 0, 0};
    Png wide;
    CHECK(!png_rgba(&m, WIDE, sizeof WIDE, &wide, &w) && strstr(w.why, "take more"));
    // A deep one is refused, a small one that says it is large too.
    Bytes deep = {0};
    for (int i = 0; i < 100000; i++) PUSH(&m, deep, '[');
    CHECK(!try_json(deep.p, deep.n));
    b = picture(&m, 5, 5, PNG_PALETTE, 8, false, false);
    uint32_t large = __builtin_bswap32(INT32_MAX);
    memcpy(b.p + 16, &large, 4);
    memcpy(b.p + 20, &large, 4);
    sums_right(&b);
    CHECK(!try_png(b.p, b.n));
    printf("%u pictures, 300000 numbers\n", pictures);
    mem_close(&m);
}

static void saving(void) {
    char dir[] = "/tmp/relay-art-c-XXXXXX", path[80], link[80], no[80], part[120];
    CHECK(mkdtemp(dir));
    snprintf(path, sizeof path, "%s/a.bin", dir);
    snprintf(link, sizeof link, "%s/link", dir);
    snprintf(no, sizeof no, "%s/none/a.bin", dir);
    Mem m;
    mem_open(&m);
    Wrong w;
    Bytes big = {0}, back = {0};
    for (int i = 0; i < 3000000; i++) PUSH(&m, big, (uint8_t)rnd(256));
    CHECK(file_save(path, big.p, big.n, &w) && file_load(&m, path, big.n, &back, &w) && back.n == big.n && !memcmp(back.p, big.p, big.n));
    CHECK(!file_load(&m, path, big.n - 1, &back, &w));
    CHECK(!chmod(path, 0640) && !symlink("a.bin", link) && file_save(link, "short", 5, &w));
    struct stat s;
    CHECK(!lstat(link, &s) && S_ISLNK(s.st_mode) && !stat(path, &s) && s.st_size == 5 && (s.st_mode & 0777) == 0640);
    CHECK(file_save(path, NULL, 0, &w) && !stat(path, &s) && s.st_size == 0);
    CHECK(!file_save(no, "x", 1, &w) && !file_save(dir, "x", 1, &w));
    // A pipe is no file, and is not waited for.
    CHECK(!unlink(link) && !mkfifo(link, 0600));
    alarm(20);
    CHECK(!file_load(&m, link, 10, &back, &w) && !file_save(link, "x", 1, &w));
    alarm(0);
    // What is wrong with a file of a long name is said in whole letters, or the answer it goes into were no JSON.
    for (size_t odd = 0; odd < 2; odd++) {
        char name[402] = "a";
        for (size_t i = odd; i + 2 < sizeof name; i += 2) memcpy(name + i, "\xc3\xa9", 2);
        CHECK(!file_wrong(&w, "%s: not a file", name) && strlen(w.why) >= sizeof w.why - 2 && utf8_good((const uint8_t *)w.why, strlen(w.why)) == strlen(w.why));
    }
    // And whatever else is quoted, of a file that is no text or cut off in a letter, what is written can be read.
    JsonOut odd = json_out(&m, false);
    Json is;
    JsonWrong bad;
    json_say_n(&odd, "a \xfd\"\xc3\xa9\xc3", 7);
    CHECK(json_read(&m, odd.to.p, odd.to.n, &is, &bad) && is.kind == JSON_TEXT && is.n == 11 && !memcmp(is.text, "a \xef\xbf\xbd\"\xc3\xa9\xef\xbf\xbd", 11));
    // What another left half done under the same name is not touched.
    snprintf(part, sizeof part, "%s.part-%ld-0", path, (long)getpid());
    FILE *f = fopen(part, "w");
    CHECK(f && !fclose(f) && file_save(path, "y", 1, &w) && !stat(part, &s) && !unlink(part));
    // Written as it is made: there once it is whole, and where it is not good what was there before stays.
    FilePour to;
    file_pour_begin(&m, &to, path);
    for (size_t at = 0; at < big.n; at += 70001) file_pour(&to, big.p + at, big.n - at < 70001 ? big.n - at : 70001);
    CHECK(file_load(&m, path, 1, &back, &w) && back.n == 1);
    CHECK(file_pour_end(&to, true) && file_load(&m, path, big.n, &back, &w) && back.n == big.n && !memcmp(back.p, big.p, big.n));
    file_pour_begin(&m, &to, path);
    file_pour(&to, "half", 4);
    CHECK(!file_pour_end(&to, false) && !file_pour_end(&to, true) && !stat(path, &s) && (size_t)s.st_size == big.n);
    file_pour_begin(&m, &to, no);
    file_pour(&to, "x", 1);
    CHECK(!file_pour_end(&to, true));
    CHECK(!unlink(link) && !unlink(path) && !rmdir(dir));   // so nothing else is left there
    mem_close(&m);
    printf("saved, read back, and nothing left beside it\n");
}

static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (double)t.tv_sec * 1e3 + (double)t.tv_nsec / 1e6; }

int main(int n, char **word) {
    const char *what = n > 1 ? word[1] : "all";
    if (!strcmp(what, "all")) all();
    else if (!strcmp(what, "spoil")) spoil(n > 2 ? strtoul(word[2], NULL, 10) : 1000);
    else if (!strcmp(what, "save")) saving();
    else if (!strcmp(what, "seeds") && n > 2) {
        Mem m;
        mem_open(&m);
        Bytes b[3] = {{0}, picture(&m, 9, 9, PNG_PALETTE, 4, true, false), figure(&m)};
        bytes_put(&m, &b[0], TEXTS[0], strlen(TEXTS[0]));
        Bytes c[3] = {{0}, picture(&m, 9, 9, PNG_RGBA, 8, false, true), model(&m, 2, GLB_GAME)};
        bytes_put(&m, &c[0], TEXTS[3], strlen(TEXTS[3]));
        for (int i = 0; i < 3; i++) {
            char path[400];
            Wrong w;
            snprintf(path, sizeof path, "%s/%d/a", word[2], i + 1);
            CHECK(file_save(path, b[i].p, b[i].n, &w));
            snprintf(path, sizeof path, "%s/%d/b", word[2], i + 1);
            CHECK(file_save(path, c[i].p, c[i].n, &w));
        }
        mem_close(&m);
    } else if (!strcmp(what, "speed")) {
        Mem m;
        mem_open(&m);
        // A picture that is half smooth, half grain; a million numbers.
        Bytes px = {0};
        SIZED(&m, px, 2048 * 2048 * 3);
        for (size_t i = 0; i < px.n; i++) { size_t x = i / 3 % 2048, y = i / 3 / 2048; px.p[i] = (uint8_t)((x + y * i % 3) / 9 + (x > 1024 ? rnd(7) : 0)); }
        Floats f = {0};
        for (int i = 0; i < 1000000; i++) PUSH(&m, f, (float)rnd(1 << 24) / (float)(1 << 23) - 1.f);
        double least[3] = {1e9, 1e9, 1e9};
        for (int turn = 0; turn < 15; turn++) {
            Mem own;
            mem_open(&own);
            Bytes out;
            Png back;
            Wrong w;
            double t = now(), u;
            CHECK(png_write(&own, &(PngAsk){.wide = 2048, .high = 2048, .kind = PNG_RGB, .bits = 8}, px.p, px.n, &out, &w));
            u = now(); if (u - t < least[0]) least[0] = u - t;
            t = now();
            CHECK(png_read(&own, out.p, out.n, true, &back, &w));
            u = now(); if (u - t < least[1]) least[1] = u - t;
            CHECK(!memcmp(back.px.p, px.p, px.n));
            t = now();
            size_t sum = 0;
            for (size_t i = 0; i < f.n; i++) { char to[REAL_ROOM]; sum += real32_text(f.p[i], to); }
            u = now(); if (u - t < least[2]) least[2] = u - t;
            CHECK(sum);
            mem_close(&own);
        }
        printf("PNG of 2048 x 2048 written %.1f ms, read %.1f ms; a million f32 %.1f ms\n", least[0], least[1], least[2]);
        mem_close(&m);
    } else return 2;
    return 0;
}
#endif
