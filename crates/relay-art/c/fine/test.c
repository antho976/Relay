// c/fine by itself (check.sh): a tile lies at its true size and straight, whatever the model's own UVs do; stitches; what is refused and with what words; what is
// told of a weave and of pixels, and what is not; and files with bytes wrong.
//   test true           sheets, bands and bent cloth with skewed UVs: metres on the second set are metres on the thing
//   test seams          two pieces side by side go on into each other
//   test plain          the same for viewers that know no tiles
//   test stitches       threads along a line, on a surface
//   test refused        each wrong call, by its words
//   test told           weaves too large, askew and as they should be; a blurred piece beside a sharp one
//   test spoilt <n>     n files with bytes wrong: refused with a reason, or written
//   test race <n>       the same on n threads
// run: true
// run: seams
// run: plain
// run: stitches
// run: refused
// run: told
// run: spoilt 400
// threads: race 4
#include <stdio.h>
#include <stdlib.h>
#include "ask/look.h"
#include "fine/open.h"
#include "fine/tell.h"
#include "probe/pack.h"
#include "probe/probe.h"

static unsigned bad;
static void hold(bool is, const char *what) { if (!is) { bad++; printf("BAD  %s\n", what); } }
static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
#define F(...) jot_fmt(m, __VA_ARGS__)

/// A sheet `w` by `h` metres, bent about its upright by `bent` (radians over its width), its UVs skewed, squeezed and laid from `at`; `from`: where on it it begins.
typedef struct { float w, h, bent, from, at[2], skew; } Sheet;
typedef struct { V3s at, way; V2s uv; Ids corners; } Sheets;
static V3 on_sheet(const Sheet *s, float x, float z) {
    if (s->bent == 0.f) return v3(x, 0.f, z);
    const float r = 1.f / s->bent, a = x * s->bent;
    return v3(r * sinf(a), r * (1.f - cosf(a)), z);
}
static void sheet(Mem *m, Sheets *o, const Sheet *s) {
    enum { N = 12 };
    const uint32_t from = (uint32_t)o->at.n;
    for (int j = 0; j <= N; j++) for (int i = 0; i <= N; i++) {
        const float u = (float)i / (float)N, v = (float)j / (float)N, x = s->from + u * s->w;
        const V3 p = on_sheet(s, x, v * s->h), q = on_sheet(s, x + 1e-3f, v * s->h), way = unit(cross(sub(q, p), v3(0.f, 0.f, 1.f)));
        PUSH(m, o->at, v3(p.c[0], p.c[2], -p.c[1])); PUSH(m, o->way, v3(way.c[0], way.c[2], -way.c[1]));
        PUSH(m, o->uv, ((V2){{s->at[0] + .3f * u + s->skew * v, s->at[1] + .4f * (1.f - v)}}));
    }
    for (uint32_t j = 0; j < N; j++) for (uint32_t i = 0; i < N; i++) {
        const uint32_t a = from + j * (N + 1) + i, q[6] = {a, a + 1, a + N + 1, a + 1, a + N + 2, a + N + 1};
        for (int k = 0; k < 6; k++) PUSH(m, o->corners, q[k]);
    }
}
static void part(Mem *m, Bytes *bin, const char **views, const void *p, size_t n) { *views = F("%s%s{\"buffer\":0,\"byteOffset\":%zu,\"byteLength\":%zu}", *views, **views ? "," : "", bin->n, n); bytes_put(m, bin, p, n); }
static Bytes glb(Mem *m, const Sheets *s, const char *mat) {
    Bytes bin = {0}, out = {0};
    const char *views = "";
    part(m, &bin, &views, s->at.p, s->at.n * 12); part(m, &bin, &views, s->way.p, s->way.n * 12); part(m, &bin, &views, s->uv.p, s->uv.n * 8); part(m, &bin, &views, s->corners.p, s->corners.n * 4);
    const char *t = F("{\"asset\":{\"version\":\"2.0\",\"generator\":\"a test\"},\"scene\":0,\"scenes\":[{\"nodes\":[0]}],\"nodes\":[{\"mesh\":0,\"name\":\"Bag\"}],\"meshes\":[{\"name\":\"SM_Bag\",\"primitives\":[{\"attributes\":{\"POSITION\":0,\"NORMAL\":1,\"TEXCOORD_0\":2},\"indices\":3,\"material\":0}]}],"
        "\"materials\":[{\"name\":\"%s\"}],\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"type\":\"VEC3\",\"count\":%zu},{\"bufferView\":1,\"componentType\":5126,\"type\":\"VEC3\",\"count\":%zu},{\"bufferView\":2,\"componentType\":5126,\"type\":\"VEC2\",\"count\":%zu},{\"bufferView\":3,\"componentType\":5125,\"type\":\"SCALAR\",\"count\":%zu}],"
        "\"bufferViews\":[%s],\"buffers\":[{\"byteLength\":%zu}]}", mat, s->at.n, s->at.n, s->at.n, s->corners.n, views, bin.n);
    Bytes text = {0};
    bytes_put(m, &text, t, strlen(t));
    while (text.n % 4) PUSH(m, text, ' ');
    const uint32_t head[] = {0x46546C67, 2, (uint32_t)(28 + text.n + bin.n), (uint32_t)text.n, 0x4E4F534A}, then[] = {(uint32_t)bin.n, 0x004E4942};
    bytes_put(m, &out, head, sizeof head); bytes_put(m, &out, text.p, text.n); bytes_put(m, &out, then, sizeof then); bytes_put(m, &out, bin.p, bin.n);
    return out;
}
static FineLay lay_of(const char *tile) { return (FineLay){.tile = tile, .size = 1., .strong = 1.}; }
/// The second set as it was written, read by hand: what the file's first surface has under TEXCOORD_1.
static V2s second(Mem *m, const Bytes *b, const char *key) {
    FineFile f;
    V2s o = {0};
    if (!weft_open(m, b->p, b->n, &f)) { hold(false, f.why); return o; }
    uint64_t a = 0, v = 0, at = 0;
    const Tree *is = f.parts.p[0].is, *acc;
    if (!jot_u64(jot_get(jot_get(is, "attributes"), key), &a)) return o;
    acc = AT(*weft_list(&f, "accessors"), a).is;
    if (!jot_u64(jot_get(acc, "bufferView"), &v)) return o;
    jot_u64(jot_get(AT(*weft_list(&f, "bufferViews"), v).is, "byteOffset"), &at);
    SIZED(m, o, f.parts.p[0].at.n);
    memcpy(o.p, f.bin.p + at, o.n * sizeof *o.p);
    return o;
}
/// How far from true: the most any edge is longer or shorter on the set than on the thing; `lean`: how far off level its level edges lie, degrees.
static float off_by(const Sheets *s, const V2s *uv, float *lean) {
    float o = 0.f;
    *lean = 0.f;
    for (size_t c = 0; c < s->corners.n; c++) {
        const uint32_t a = s->corners.p[c], b = s->corners.p[c / 3 * 3 + (c + 1) % 3];
        const V2 p = AT(*uv, a), q = AT(*uv, b);
        const float is = len(sub(AT(s->at, a), AT(s->at, b))), on = hypotf(p.c[0] - q.c[0], p.c[1] - q.c[1]);
        o = mostf(o, fabsf(on / is - 1.f));
        if (fabsf(s->at.p[a].c[1] - s->at.p[b].c[1]) < 1e-6f) *lean = mostf(*lean, fabsf(remainderf(atan2f(p.c[1] - q.c[1], p.c[0] - q.c[0]) * 57.29578f, 90.f)));
    }
    return o;
}
static Bytes put(Mem *m, const Bytes *b, const FineWish *w, FineTold *told, const char *what) {
    Bytes out = {0};
    const char *why = weft_put(m, b->p, b->n, w, 2, &out, told);
    if (why) { hold(false, F("%s: %s", what, why)); }
    return out;
}
static void true_(void) {
    static const Sheet ALL[] = {{.5f, .4f, 0.f, 0.f, {.1f, .1f}, .2f}, {.5f, .4f, 3.f, 0.f, {.1f, .1f}, .2f}, {.6f, .05f, 0.f, 0.f, {.1f, .1f}, 0.f}, {2.f, 1.f, 1.f, -.5f, {0.f, 0.f}, -.0f}};
    for (size_t i = 0; i < sizeof ALL / sizeof *ALL; i++) {
        Mem own, *m = &own;
        mem_open(m);
        Sheets s = {0};
        FineWish w = {0};
        FineTold told = {0};
        float lean;
        sheet(m, &s, &ALL[i]);
        const Bytes b = glb(m, &s, "Cloth");
        PUSH(m, w.lays, lay_of("cordura"));
        const Bytes out = put(m, &b, &w, &told, "a sheet");
        const V2s uv = out.n ? second(m, &out, "TEXCOORD_1") : (V2s){0};
        if (uv.n != s.at.n) { hold(false, "a second set is written"); mem_close(m); continue; }
        const float off = off_by(&s, &uv, &lean);
        hold(off < .01f, F("sheet %zu is laid %.1f %% off its true size", i, (double)off * 100.));
        hold(lean < .5f, F("sheet %zu lies %.2f degrees crooked", i, (double)lean));
        hold(told.laid.n == 1 && told.laid.p[0].pieces == 1 && fabs(told.laid.p[0].area / (double)(ALL[i].w * ALL[i].h) - 1.) < .01 && told.laid.p[0].off < .01, "what is told of it");
        // The first set is as it was, and so is all that was in the file.
        FineFile f;
        hold(weft_open(m, out.p, out.n, &f) && f.parts.p[0].uv.n == s.uv.n && !memcmp(f.parts.p[0].uv.p, s.uv.p, s.uv.n * sizeof *s.uv.p), "its own UVs are left alone");
        mem_close(m);
    }
    printf("true: %zu sheets\n", sizeof ALL / sizeof *ALL);
}
static void seams(void) {
    Mem own, *m = &own;
    mem_open(m);
    Sheets s = {0};
    FineWish w = {0};
    FineTold told = {0};
    // One cloth in two pieces, the second lying elsewhere in the picture.
    sheet(m, &s, &(Sheet){.3f, .4f, 1.5f, 0.f, {0.f, 0.f}, .1f});
    const size_t half = s.at.n;
    sheet(m, &s, &(Sheet){.3f, .4f, 1.5f, .3f, {.5f, .5f}, -.1f});
    const Bytes b = glb(m, &s, "Cloth");
    PUSH(m, w.lays, lay_of("cordura"));
    const Bytes out = put(m, &b, &w, &told, "two pieces");
    const V2s uv = out.n ? second(m, &out, "TEXCOORD_1") : (V2s){0};
    float gap = 0.f;
    size_t met = 0;
    if (uv.n == s.at.n) for (size_t i = 0; i < half; i++) for (size_t k = half; k < s.at.n; k++) if (len(sub(s.at.p[i], s.at.p[k])) < 1e-5f) { met++; gap = mostf(gap, hypotf(uv.p[i].c[0] - uv.p[k].c[0], uv.p[i].c[1] - uv.p[k].c[1])); }
    hold(met == 13 && gap < 2e-4f, F("a thread goes on over the seam: %zu points, %.2f mm apart", met, (double)gap * 1e3));
    mem_close(m);
    printf("seams: %zu points\n", met);
}
static void plain(void) {
    Mem own, *m = &own;
    mem_open(m);
    Sheets s = {0};
    FineTold told = {0};
    sheet(m, &s, &(Sheet){.3f, .4f, 0.f, 0.f, {0.f, 0.f}, .1f});
    sheet(m, &s, &(Sheet){.3f, .4f, 0.f, .5f, {.5f, .5f}, 0.f});
    const Bytes b = glb(m, &s, "Cloth");
    FineWish w = {.plain = true};
    FineLay l = lay_of("cordura");
    PUSH(m, l.at, v3(.1f, 0.f, .2f));
    PUSH(m, w.lays, l);
    const Bytes out = put(m, &b, &w, &told, "plain");
    FineFile f;
    if (out.n && weft_open(m, out.p, out.n, &f)) {
        const Tree *mats = weft_list(&f, "materials");
        hold(told.draws == 1 && f.parts.n == 2 && mats->n == 2, "what wears the tile is a draw of its own");
        size_t with = 0;
        for (size_t i = 0; i < mats->n; i++) {
            const Tree *n = jot_get(mats->p[i].is, "normalTexture");
            uint64_t set = 0;
            if (jot_none(n)) continue;
            with++;
            hold(jot_u64(jot_get(n, "texCoord"), &set) && set == 1 && !jot_none(jot_get(jot_get(n, "extensions"), "KHR_texture_transform")), "its relief lies on the set in metres");
        }
        hold(with == 1, "one of the two has the relief");
        ProbeFile p;
        Bytes again = {0};
        bytes_put(m, &again, out.p, out.n);
        const char *why = probe_plain(m, &again, false);
        if (!why) why = probe_read(m, again.p, again.n, &p);
        hold(!why && p.tris.n == s.corners.n / 3 && !p.left.n, "others read it, and leave nothing out");
    } else hold(false, "it is read again");
    // Laid again, and then not for plain viewers: its own relief is what it was. Two surfaces of one material wear one more, not two.
    const Bytes own_ = glb(m, &s, "Cloth\",\"normalTexture\":{\"index\":0,\"scale\":0.25},\"doubleSided\":true,\"alphaMode\":\"OPAQUE\"}],\"textures\":[{}],\"more\":[{\"x\":\"");
    FineWish all = {.plain = true};
    PUSH(m, all.lays, lay_of("cordura"));
    Bytes now = own_;
    for (int i = 0; i < 3; i++) {
        all.plain = i < 2;
        FineTold more = {0};
        now = put(m, &now, &all, &more, "again");
        if (!now.n || !weft_open(m, now.p, now.n, &f)) { hold(false, "laid again it is read"); break; }
        const Tree *is = AT(*weft_list(&f, "materials"), f.parts.p[0].mat).is, *kept = all.plain ? jot_get(jot_get(jot_get(is, "extras"), "relay_grain"), "normal") : jot_get(is, "normalTexture");
        double scale = 0.;
        hold(jot_f64(jot_get(kept, "scale"), &scale) && fabs(scale - .25) < 1e-9, F("laid %d times, its own relief is kept", i + 1));
    }
    mem_close(m);
    printf("plain: two draws\n");
}
static void stitches(void) {
    Mem own, *m = &own;
    mem_open(m);
    Sheets s = {0};
    FineWish w = {0};
    FineTold told = {0};
    sheet(m, &s, &(Sheet){.5f, .4f, 3.f, 0.f, {0.f, 0.f}, .1f});
    const Bytes b = glb(m, &s, "Cloth");
    const Sheet is = {.5f, .4f, 3.f, 0.f, {0.f, 0.f}, 0.f};
    FineSeam l = {.length = .003, .gap = .001, .wide = .0007, .color = {.5f, .4f, .2f}};
    // A little off the cloth on purpose: they lie on it all the same.
    for (int i = 0; i < 6; i++) PUSH(m, l.line, add(on_sheet(&is, .05f + .08f * (float)i, .2f), v3(0.f, -.004f, 0.f)));
    PUSH(m, w.seams, l);
    const Bytes out = put(m, &b, &w, &told, "stitches");
    FineFile f;
    hold(told.stitches >= 95 && told.stitches <= 105 && told.tris == told.stitches * 16 && told.draws == 1, F("a stitch each four millimetres of forty centimetres: %zu", told.stitches));
    if (out.n && weft_open(m, out.p, out.n, &f) && f.parts.n == 2) {
        float far = 0.f;
        // Off the round of the cloth by no more than a thread or so, and the flat of its triangles.
        for (size_t i = 0; i < f.parts.p[1].at.n; i++) { const V3 p = f.parts.p[1].at.p[i]; far = mostf(far, fabsf(hypotf(p.c[0], p.c[1] - 1.f / 3.f) - 1.f / 3.f)); }
        hold(far < .0018f, F("they lie on the cloth: %.2f mm off", (double)far * 1e3));
    } else hold(false, "they are a surface of their own");
    // A tile laid on all of it later is not laid on the threads.
    FineWish then = {0};
    PUSH(m, then.lays, lay_of("cordura"));
    const Bytes laid = put(m, &out, &then, &told, "laid after");
    if (laid.n && weft_open(m, laid.p, laid.n, &f) && f.parts.n == 2) {
        for (size_t i = 0; i < 2; i++) hold(jot_none(jot_get(jot_get(AT(*weft_list(&f, "materials"), f.parts.p[i].mat).is, "extras"), "relay_grain")) == (i == 1), "the cloth has the tile and the threads have not");
    } else hold(false, "laid after sewing it is read");
    mem_close(m);
    printf("stitches: sewn\n");
}
static void refused(void) {
    Mem own, *m = &own;
    mem_open(m);
    Sheets s = {0};
    sheet(m, &s, &(Sheet){.5f, .4f, 0.f, 0.f, {0.f, 0.f}, .1f});
    const Bytes b = glb(m, &s, "Cloth");
    static const char *const SAYS[] = {"its materials are Cloth", "mm off the model", "in that box", "shorter than one stitch", "a picture of its own tile"};
    static const uint8_t NONE[9] = "\x89PNG rot";
    static const FineOwn OWN = {.normal = {NONE, 8}, .size = {.02f, .02f}};
    for (int i = 0; i < 5; i++) {
        FineWish w = {0};
        FineTold told = {0};
        Bytes out = {0};
        FineLay l = lay_of("cordura");
        if (i == 0) l.on = "Leather";
        if (i == 1) PUSH(m, l.at, v3(0.f, -3.f, 0.f));
        if (i == 2) { l.boxed = true; l.box = (Box3){v3(5.f, 5.f, 5.f), v3(6.f, 6.f, 6.f)}; }
        if (i == 4) { l.tile = NULL; l.own = &OWN; }
        if (i == 3) { FineSeam q = {.length = .003, .gap = .001, .wide = .0007}; PUSH(m, q.line, v3(.1f, 0.f, .1f)); PUSH(m, q.line, v3(.1005f, 0.f, .1f)); PUSH(m, w.seams, q); } else PUSH(m, w.lays, l);
        const char *why = weft_put(m, b.p, b.n, &w, 1, &out, &told);
        hold(why && strstr(why, SAYS[i]), F("refusal %d says: %s", i, why ? why : "nothing"));
    }
    // A hull is no surface, whatever it wears.
    Bytes dull = {0}, never = {0};
    FineTold none = {0};
    FineWish any = {0};
    PUSH(m, any.lays, lay_of("cordura"));
    bytes_put(m, &dull, b.p, b.n);
    for (size_t i = 0; i + 6 < dull.n; i++) if (!memcmp(dull.p + i, "SM_Bag", 6)) memcpy(dull.p + i, "UCX_Ba", 6);
    const char *hull = weft_put(m, dull.p, dull.n, &any, 1, &never, &none);
    hold(hull && strstr(hull, "no surface"), F("a hull says: %s", hull ? hull : "nothing"));
    Bytes bare = {0}, clad = {0};
    bytes_put(m, &bare, b.p, b.n);
    for (size_t i = 0; i + 12 < bare.n; i++) if (!memcmp(bare.p + i, "\"material\":0", 12)) memcpy(bare.p + i, "\"no_matter\":", 12), bare.p[i + 11] = '0', bare.p[i + 10] = ':', bare.p[i + 9] = '"';
    FineWish one = {0};
    FineTold of = {0};
    FineFile f;
    PUSH(m, one.lays, lay_of("cordura"));
    const char *no = weft_put(m, bare.p, bare.n, &one, 1, &clad, &of);
    hold(!no && weft_open(m, clad.p, clad.n, &f) && !jot_none(jot_get(jot_get(AT(*weft_list(&f, "materials"), f.parts.p[0].mat).is, "extras"), "relay_grain")), F("what has no material wears the tile: %s", no ? no : "it does not"));
    Bytes odd = {0}, out = {0};
    bytes_put(m, &odd, b.p, b.n);
    for (size_t i = 0; i + 12 < odd.n; i++) if (!memcmp(odd.p + i, "\"material\":0", 12)) odd.p[i + 11] = '5';
    FineWish w = {0};
    FineTold told = {0};
    PUSH(m, w.lays, lay_of("cordura"));
    const char *why = weft_put(m, odd.p, odd.n, &w, 1, &out, &told);
    hold(why && strstr(why, "has material 5"), F("a material that is not there says: %s", why ? why : "nothing"));
    LET_GO(m, odd);
    odd = (Bytes){0};
    bytes_put(m, &odd, b.p, b.n);
    for (size_t i = 0; i + 11 < odd.n; i++) if (!memcmp(odd.p + i, "\"nodes\":[0]", 11)) odd.p[i + 9] = '1';
    why = weft_put(m, odd.p, odd.n, &w, 1, &out, &told);
    hold(why && strstr(why, "names number 1 of its nodes"), F("a node that is not there says: %s", why ? why : "nothing"));
    mem_close(m);
    printf("refused: 6\n");
}

/// A sheet as `review` has it, its relief a weave of threads `pitch` metres wide that stand square in the picture.
static Faults told_of(Mem *m, const char *name, float w, float h, float pitch, float skew, float turn, bool blurred) {
    enum { SIDE = 1024 };
    size_t room[2] = {0};
    Mesh *mesh = mem_grow(m, NULL, &room[0], 1, sizeof *mesh);
    *mesh = (Mesh){0};
    Layer l = {.name = "uv", .by = BY_CORNER};
    BodyOf b = {.name = "SM_Bag", .mesh = mesh};
    Rgbas px = {0};
    V2s uv = {0};
    Picture *of = mem_grow(m, NULL, &room[1], 1, sizeof *of);
    SIZED(m, px, SIDE * SIDE);
    const float each = 1.f / (float)SIDE, c = cosf(turn), s = sinf(turn);           // metres a pixel: the picture is a metre wide
    for (int y = 0; y < SIDE; y++) for (int x = 0; x < SIDE; x++) {
        const float a = ((float)x * c + (float)y * s) * each / pitch * 3.1415927f, d = ((float)y * c - (float)x * s) * each / pitch * 3.1415927f;
        px.p[y * SIDE + x] = pitch > 0.f ? (Rgba){{(uint8_t)(128.f + 60.f * cosf(a) * sinf(d)), (uint8_t)(128.f + 60.f * sinf(a) * cosf(d)), 230, 255}} : (Rgba){{(uint8_t)(100 + (x / 8 * 37 + y / 8 * 91) % 60), (uint8_t)(100 + (x / 8 * 53 + y / 8 * 17) % 60), 230, 255}};
    }
    *of = (Picture){.wide = SIDE, .high = SIDE, .px = px.p};
    enum { N = 8 };
    for (int part_ = 0; part_ < 1 + blurred; part_++) {
        const uint32_t from = (uint32_t)mesh->at.n;
        V2s on = {0};
        for (int j = 0; j <= N; j++) for (int i = 0; i <= N; i++) {
            const float x = w * (float)i / (float)N, z = h * (float)j / (float)N, less = part_ ? .15f : 1.f;
            PUSH(m, mesh->at, v3(x + (float)part_ * w, 0.f, z));
            PUSH(m, on, ((V2){{(x + skew * z) * less + .02f, z * less + .02f}}));
        }
        for (uint32_t j = 0; j < N; j++) for (uint32_t i = 0; i < N; i++) {
            const uint32_t a = j * (N + 1) + i, q[6] = {a, a + 1, a + N + 1, a + 1, a + N + 2, a + N + 1};
            for (int k = 0; k < 6; k++) { if (k % 3 == 0) PUSH(m, mesh->from, (uint32_t)mesh->corners.n); PUSH(m, mesh->corners, from + q[k]); PUSH(m, uv, AT(on, q[k])); }
        }
    }
    PUSH(m, mesh->from, (uint32_t)mesh->corners.n);
    l.data.kind = OF_V2; l.data.v2 = uv;
    PUSH(m, mesh->layers, l);
    Material x = material_plain();
    x.name = name;
    x.normal_map = material_laid(of, 1.f); x.color_map = x.normal_map;
    PUSH(m, b.mats, name); PUSH(m, b.looks, x);
    return weft_faults(m, &b, 2);
}
static void told(void) {
    static const struct { const char *what, *name; float w, h, pitch, skew, turn; bool blurred; const char *check; } ALL[] = {
        {"threads of four millimetres", "Cloth", .5f, .4f, .004f, 0.f, 0.f, false, "weave_large"},
        {"threads of 1.6 millimetres", "Cloth", .5f, .4f, .0032f / 2.f, 0.f, 0.f, false, NULL},
        {"a knit", "Knit_Wool", .5f, .4f, .004f, 0.f, 0.f, false, NULL},
        {"a grip", "Rubber", .5f, .4f, .004f, 0.f, 0.f, false, NULL},
        {"no weave at all", "Cloth", .5f, .4f, 0.f, 0.f, 0.f, false, NULL},
        {"a weave pulled askew", "Cloth", .5f, .4f, .0024f, .6f, 0.f, false, "weave_askew"},
        {"a weave crooked on its strap", "Strap", .7f, .09f, .0024f, 0.f, .35f, false, "weave_askew"},
        {"a strap that is well", "Strap", .7f, .09f, .0024f, 0.f, 0.f, false, NULL},
        {"cloth cut on the bias", "Strap", .7f, .09f, .0024f, 0.f, .7853982f, false, NULL},
        {"blurred beside sharp", "Paint", .3f, .3f, 0.f, 0.f, 0.f, true, "texels_apart"},
    };
    for (size_t i = 0; i < sizeof ALL / sizeof *ALL; i++) {
        Mem own, *m = &own;
        mem_open(m);
        const Faults l = told_of(m, ALL[i].name, ALL[i].w, ALL[i].h, ALL[i].pitch, ALL[i].skew, ALL[i].turn, ALL[i].blurred);
        const char *is = "nothing";
        for (size_t k = 0; k < l.n; k++) is = k ? F("%s; %s", is, l.p[k].text) : l.p[k].text;
        hold(ALL[i].check ? l.n == 1 && !strcmp(l.p[0].check, ALL[i].check) && l.p[0].worth >= 1.f && l.p[0].at.is : !l.n, F("%s: told %s", ALL[i].what, is));
        mem_close(m);
    }
    printf("told: %zu\n", sizeof ALL / sizeof *ALL);
}
static uint32_t spoilt(uint32_t many, uint32_t seed, bool say) {
    uint32_t h = 0x811c9dc5u, got = 0;
    for (uint32_t i = 0; i < many; i++) {
        Mem own, *m = &own;
        uint32_t s = seed + i * 7919u;
        mem_open(m);
        Sheets q = {0};
        sheet(m, &q, &(Sheet){.3f, .2f, 2.f, 0.f, {0.f, 0.f}, .1f});
        Bytes b = glb(m, &q, "Cloth"), out = {0};
        for (uint32_t k = next(&s) % 5; k--;) {
            const size_t from = next(&s) % 3 ? 20 : 0, most_ = next(&s) % 2 && b.n > 1400 ? 1300 : b.n - from, at = from + next(&s) % most_;
            b.p[at] = (uint8_t)next(&s);
        }
        const uint32_t cut = next(&s) % 8, left = next(&s);
        if (!cut) b.n = left % b.n;
        FineWish w = {.plain = next(&s) % 2};
        FineTold told_ = {0};
        FineSeam l = {.length = .003, .gap = .001, .wide = .0007};
        PUSH(m, w.lays, lay_of("leather"));
        PUSH(m, l.line, v3(0.f, 0.f, .1f)); PUSH(m, l.line, v3(.1f, 0.f, .1f));
        if (next(&s) % 2) PUSH(m, w.seams, l);
        const char *why = probe_plain(m, &b, false);
        if (!why) why = weft_put(m, b.p, b.n, &w, 2, &out, &told_);
        hold(!why || *why, "refused without a reason");
        got += !why;
        for (size_t k = 0; k < out.n; k++) h = (h ^ out.p[k]) * 0x01000193u;
        mem_close(m);
    }
    if (say) printf("spoilt: %u of %u written, %08x\n", got, many, h);
    return h;
}
typedef struct { uint32_t of[8]; } Races;
static void raced(void *of, size_t from, size_t to) { for (size_t i = from; i < to; i++) ((Races *)of)->of[i] = spoilt(6, (uint32_t)i % 2, false); }
int main(int n, char **a) {
    const char *how = n > 1 ? a[1] : "true";
    const uint32_t many = n > 2 ? (uint32_t)strtoul(a[2], NULL, 10) : 8;
    if (!strcmp(how, "true")) true_();
    if (!strcmp(how, "seams")) seams();
    if (!strcmp(how, "plain")) plain();
    if (!strcmp(how, "stitches")) stitches();
    if (!strcmp(how, "refused")) refused();
    if (!strcmp(how, "told")) told();
    if (!strcmp(how, "spoilt")) spoilt(many, 1u, true);
    if (!strcmp(how, "race")) { Races r; share(8, 1, many, raced, &r); for (int i = 2; i < 8; i++) hold(r.of[i] == r.of[i % 2], "the same on every thread"); printf("race: %u threads\n", many); }
    return bad ? 1 : 0;
}
