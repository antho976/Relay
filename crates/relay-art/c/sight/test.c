// The looks by themselves, with no Rust round them, for the tools that find memory errors and threads that clash (check.sh).
//   test truths 1     a made-up box whose layout, density, pictures and turned faces are known: is that what is told and drawn
//   test calls <n>    n looks at made-up bodies, some with points that are no numbers, asked with odd things in them
//   test cleans 1     whether marks too few beside a painted photograph's are told, and nothing else
//   test outlines <n> how far a known outline leaves a painted one's, on n threads
// run: truths 1
// run: outlines 2
// run: cleans 1
// run: calls 160
// threads: truths 1
// threads: outlines 4
// threads: calls 24
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include "sight/in.h"
#include "view/folder.h"

#define SAY(...) do { printf(__VA_ARGS__); exit(1); } while (0)
static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static float real(uint32_t *s) { return (float)next(s) / 16777216.f; }
static uint64_t hashed(uint64_t h, const void *p, size_t n) { const uint8_t *b = p; for (size_t i = 0; i < n; i++) h = (h ^ b[i]) * 1099511628211u; return h; }

static Rgba dots[2][64 * 64];
/// Red above and blue below; green in its roughness on the left half only.
static const Picture PICTURE = {.wide = 64, .high = 64, .px = dots[0]}, OTHER = {.wide = 64, .high = 64, .px = dots[1]};
static void painted(void) {
    for (int i = 0; i < 64 * 64; i++) { dots[0][i] = i < 64 * 32 ? (Rgba){{255, 0, 0, 255}} : (Rgba){{0, 0, 255, 255}}; dots[1][i] = (Rgba){{200, (uint8_t)(i % 64 < 32 ? 255 : 0), 0, 255}}; }
}
/// A box, each side a square of its own in the layout, 3 by 2 of them. `turned`: so many of its first triangles the other way; `wide`: its front's layout
/// so many times as narrow as it is high.
static void box(Mem *m, Mesh *to, V3 mid, V3 half, uint32_t part, size_t turned, float narrow, uint32_t *odd) {
    static const float N[6][3] = {{0, -1, 0}, {1, 0, 0}, {0, 1, 0}, {-1, 0, 0}, {0, 0, 1}, {0, 0, -1}};
    V3s at = {0}, way = {0};
    V2s uv = {0};
    Tris t = {0};
    Ids mat = {0}, of = {0};
    for (uint32_t f = 0; f < 6; f++) {
        const V3 n = v3(N[f][0], N[f][1], N[f][2]), up = f < 4 ? v3(0, 0, 1) : v3(0, 1, 0), right = cross(up, n);
        const uint32_t from = (uint32_t)at.n;
        V2 on[4];
        for (int k = 0; k < 4; k++) {
            const float a = k == 1 || k == 2 ? 1.f : -1.f, b = k > 1 ? 1.f : -1.f;
            const V3 p = add(add(mul(right, a), mul(up, b)), n);
            PUSH(m, at, add(mid, v3(p.c[0] * half.c[0], p.c[1] * half.c[1], p.c[2] * half.c[2])));
            on[k] = (V2){{((float)(f % 3) + .5f + a * .45f * (f ? 1.f : narrow)) / 3.f, ((float)(f / 3) + .5f + b * .45f) / 2.f}};
        }
        for (int k = 0; k < 2; k++) {
            uint32_t v[3] = {0, k ? 2 : 1, k ? 3 : 2};
            if (t.n < turned) { const uint32_t x = v[1]; v[1] = v[2]; v[2] = x; }
            for (int c = 0; c < 3; c++) { PUSH(m, uv, on[v[c]]); PUSH(m, way, n); }
            PUSH(m, t, ((Tri){{from + v[0], from + v[1], from + v[2]}}));
            PUSH(m, mat, part % 2);
            PUSH(m, of, part);
        }
    }
    if (odd && next(odd) % 6 == 0) at.p[next(odd) % at.n].c[next(odd) % 3] = next(odd) % 2 ? NAN : INFINITY;
    if (odd && next(odd) % 6 == 0) uv.p[next(odd) % uv.n].c[next(odd) % 2] = next(odd) % 3 ? 1e30f : NAN;
    Mesh x = mesh_of_tris(m, at, t);
    mesh_set(m, &x, "normal", BY_CORNER, &(Data){.kind = OF_V3, .v3 = way});
    if (!odd || next(odd) % 5) mesh_set(m, &x, "uv", BY_CORNER, &(Data){.kind = OF_V2, .v2 = uv});
    mesh_set(m, &x, "mat", BY_FACE, &(Data){.kind = OF_U32, .u32 = mat});
    mesh_set(m, &x, "part", BY_FACE, &(Data){.kind = OF_U32, .u32 = of});
    if (to->at.n) mesh_add(m, to, &x); else *to = x;
}
static BodyOf body(Mem *m, const Mesh *a) {
    static const char *const MATS[] = {"Steel", "Oak"};
    BodyOf b = review_asset(m, "SM_Box", a, MATS, 2, NULL, (Text){"", 0});
    for (int k = 0; k < 2; k++) {
        Material x = material_plain();
        x.name = MATS[k];
        x.color = v3(1.f, 1.f, 1.f);
        x.rough = x.metal = 1.f;
        x.color_map = material_laid(&PICTURE, 1.f);
        x.orm_map = material_laid(&OTHER, 1.f);
        material_ready(m, &x, 1);
        PUSH(m, b.looks, x);
        PUSH(m, b.more, ((BodyMore){.ao = material_laid(&OTHER, 1.f)}));
    }
    return b;
}
static const char *text(Mem *m, const Doc *d) { JsonOut o = json_out(m, false); stuff_doc_put(&o, d); return ask_say(m, "%.*s", (int)o.to.n, o.to.p); }
static Doc *asked(Mem *m, const char *top, const BodyOf *b, const char *ask, unsigned threads) {
    Json j;
    JsonWrong w;
    return json_read(m, ask, strlen(ask), &j, &w) ? sight_call(m, star_open(m, NULL), top, &j, b, NULL, threads) : NULL;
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
/// What was drawn of faults: how many pixels are of the colour that marks them.
static size_t pink(Mem *m, const char *top, const Doc *d) {
    const Doc *path = stuff_doc_get(d, "path");
    Bytes b = {0};
    Png p;
    Wrong w;
    const char *why;
    if (!path || !folder_read(m, top, ask_say(m, "%.*s", (int)path->n, path->text), &b, &why) || !png_read(m, b.p, b.n, true, &p, &w)) return 0;
    size_t n = 0;
    const unsigned each = png_channels(p.kind);
    for (size_t i = 0; i + 2 < p.px.n; i += each) n += p.px.p[i] > p.px.p[i + 1] + 50 && p.px.p[i + 2] > p.px.p[i + 1] + 30;
    return n;
}
static int truths(void) {
    char top[] = "/tmp/art-sight-XXXXXX";
    if (!mkdtemp(top)) SAY("no folder to be had\n");
    Mem m;
    mem_open(&m);
    Mesh a = {0}, inner = {0};
    // 1 m high and wide; its front drawn a third as wide in its picture as it is high.
    box(&m, &a, v3(0.f, 0.f, 0.f), v3(.5f, .5f, .5f), 0, 1, 1.f / 3.f, NULL);
    const BodyOf b = body(&m, &a);
    const SightFacts f = sight_facts(&m, &b, &a);
    if (f.pieces != 6) SAY("%zu pieces of 6\n", f.pieces);
    for (size_t t = 0; t < 12; t++) {
        if (f.turned.p[t] != (t < 1)) SAY("triangle %zu is told turned %d\n", t, f.turned.p[t]);
        // A side is .3 by .45 of 64 texels; the front a third of .3.
        const float w = 64.f * .3f * (t < 2 ? 1.f / 3.f : 1.f), h = 64.f * .45f;
        if (fabsf(f.stretch.p[t] - h / w) > .01f) SAY("triangle %zu is stretched %.3f, not %.3f\n", t, (double)f.stretch.p[t], (double)(h / w));
        if (fabsf(f.texels.p[t] - sqrtf(w * h)) > .05f) SAY("triangle %zu has %.2f texels a metre, not %.2f\n", t, (double)f.texels.p[t], (double)sqrtf(w * h));
    }
    // A hollow in a closed thing looks inward, and is right; the same by itself is inside out.
    box(&m, &inner, v3(0.f, 0.f, 0.f), v3(.4f, .4f, .4f), 0, 12, 1.f, NULL);
    const BodyOf only = body(&m, &inner);
    const SightFacts g = sight_facts(&m, &only, &inner);
    for (size_t t = 0; t < 12; t++) if (g.turned.p[t] != 2) SAY("a box inside out is not told of\n");
    Mesh both = {0};
    box(&m, &both, v3(0.f, 0.f, 0.f), v3(.5f, .5f, .5f), 0, 0, 1.f, NULL);
    mesh_add(&m, &both, &inner);
    const BodyOf hollow = body(&m, &both);
    const SightFacts k = sight_facts(&m, &hollow, &both);
    for (size_t t = 0; t < 24; t++) if (k.turned.p[t]) SAY("a hollow is told to be wrong\n");
    // Its pictures where the light would read them: the front lies in the lower half of the layout, which is the picture's lower: blue.
    bool looks[LOOKS];
    for (int i = 0; i < LOOKS; i++) looks[i] = true;
    const Sight kit = sight_open(&m, &b, &a, &f, looks, 2);
    const size_t size[2] = {40, 40};
    static const struct { float turn, tilt; Rgba color, rough; } SIDE[] = {{180.f, 0.f, {{0, 0, 255, 255}}, {{0, 0, 0, 255}}}, {-90.f, 0.f, {{255, 0, 0, 255}}, {{255, 255, 255, 255}}}};
    for (int i = 0; i < 2; i++) {
        const SeeCam cam = see_eye(&m, &a, SIDE[i].turn, SIDE[i].tilt, size, .9f);
        SeeSeen seen = {0};
        const SeePhoto c = sight_draw(&m, &kit, LOOK_COLOR, &cam, size, SEE_LIGHT, &seen), r = sight_draw(&m, &kit, LOOK_ROUGH, &cam, size, SEE_LIGHT, &seen);
        const Rgba x = AT(c.px, 20 * 40 + 20), y = AT(r.px, 20 * 40 + 20);
        if (memcmp(&x, &SIDE[i].color, 4) || memcmp(&y, &SIDE[i].rough, 4)) SAY("side %d is #%02x%02x%02x, its roughness %d\n", i, x.c[0], x.c[1], x.c[2], y.c[0]);
        // The same as the light has it.
        Read lit;
        Linear line;
        material_linear(&line);
        const Layer *uv = mesh_layer(&a, "uv");
        const size_t t = AT(seen.tri, 40 * 80 + 40);
        V2 at = {{0.f, 0.f}};
        for (size_t q = 0; q < 3; q++) for (int j = 0; j < 2; j++) at.c[j] += AT(uv->data.v2, t * 3 + q).c[j] / 3.f;
        material_read(&b.looks.p[0], &line, at, v3(1.f, 1.f, 1.f), 1.5f, 0.f, FLT_MAX, &lit);
        for (int j = 0; j < 3; j++) if ((lit.surface.color.c[j] > .5f) != (x.c[j] > 127)) SAY("side %d has another colour than in the light\n", i);
    }
    // Behind a pane of clear glass a red box is red, and grey behind a pane that is none.
    Mesh pane = {0}, two = {0};
    box(&m, &two, v3(0.f, 0.f, .5f), v3(.5f, .5f, .5f), 0, 0, 1.f, NULL);
    box(&m, &pane, v3(0.f, -.8f, .5f), v3(.6f, .02f, .6f), 1, 0, 1.f, NULL);
    mesh_add(&m, &two, &pane);
    for (int clear = 0; clear < 2; clear++) {
        BodyOf seen = body(&m, &two);
        for (int i = 0; i < 2; i++) { Material *x = &seen.looks.p[i]; x->color_map = x->orm_map = (MatLaid){0}; x->color = i ? v3(.8f, .8f, .8f) : v3(.6f, .02f, .02f); x->metal = 0.f; x->glass = i && clear ? 1.f : 0.f; }
        const SeeCam cam = see_eye(&m, &two, 0.f, 0.f, size, .9f);
        const SeePhoto lit = see_photo(&m, &seen, &two, &cam, size, 2, SEE_LIGHT, 1);
        uint32_t red = 0, green = 0;
        for (size_t y = 14; y < 26; y++) for (size_t x = 14; x < 26; x++) { red += AT(lit.px, y * 40 + x).c[0]; green += AT(lit.px, y * 40 + x).c[1]; }
        if ((red > green * 2) != clear) SAY("behind %s it is %u red to %u green\n", clear ? "clear glass" : "a wall", red, green);
    }
    // With the light behind it a thin plate of horn glows, one as thick as a wall does not, and neither does a thin one of iron.
    for (int i = 0; i < 3; i++) {
        Mesh plate = {0};
        box(&m, &plate, v3(0.f, 0.f, .05f), v3(.05f, i == 1 ? .03f : .001f, .05f), 0, 0, 1.f, NULL);
        int was = 0;
        for (int soft = 0; soft < 2; soft++) {
            BodyOf seen = body(&m, &plate);
            Material *x = &seen.looks.p[0];
            x->color_map = x->orm_map = (MatLaid){0}; x->color = v3(.7f, .6f, .4f); x->metal = i == 2 ? 1.f : 0.f; x->rough = .6f; x->soft = soft ? .003f : 0.f;
            const SeeCam cam = see_eye(&m, &plate, 0.f, 0.f, size, .9f);
            const SeeLight behind = {170.f, 10.f, 1.f, false, false};
            const SeePhoto one = see_photo(&m, &seen, &plate, &cam, size, 2, behind, 1), three_ = see_photo(&m, &seen, &plate, &cam, size, 2, behind, 3);
            if (memcmp(one.px.p, three_.px.p, one.px.n * sizeof *one.px.p)) SAY("light under a surface is another on three threads\n");
            const int is = AT(one.px, 20 * 40 + 20).c[0];
            if (soft && (is - was > 12) != (i == 0)) SAY("plate %d, lit from behind: %d without light under its surface and %d with it\n", i, was, is);
            was = is;
        }
    }
    // Clay: a plane is a middle grey from every side and nothing is burnt; a dent of a hundredth and a gap can be read; whatever its looks are; on one thread or three.
    static const float FROM[][2] = {{0.f, 0.f}, {90.f, 0.f}, {180.f, 0.f}, {-90.f, 0.f}, {0.f, 90.f}, {0.f, -90.f}, {40.f, 25.f}};
    Mesh pair = {0};
    box(&m, &pair, v3(-.255f, 0.f, .5f), v3(.25f, .25f, .5f), 0, 0, 1.f, NULL);
    box(&m, &pair, v3(.255f, 0.f, .5f), v3(.25f, .25f, .5f), 1, 0, 1.f, NULL);
    BodyOf clay = body(&m, &pair);
    const size_t big[2] = {200, 200};
    for (size_t i = 0; i < sizeof FROM / sizeof *FROM; i++) {
        const SeeCam cam = see_eye(&m, &pair, FROM[i][0], FROM[i][1], big, .9f);
        const SeePhoto one = see_photo(&m, &clay, &pair, &cam, big, 2, SEE_CLAY, 1), three_ = see_photo(&m, &clay, &pair, &cam, big, 2, SEE_CLAY, 3);
        if (memcmp(one.px.p, three_.px.p, one.px.n * sizeof *one.px.p)) SAY("clay from side %zu is another on three threads\n", i);
        clay.looks.p[1].color = clay.looks.p[0].color = v3(.01f, .5f, .01f);
        const SeePhoto dark = see_photo(&m, &clay, &pair, &cam, big, 2, SEE_CLAY, 2);
        if (memcmp(one.px.p, dark.px.p, one.px.n * sizeof *one.px.p)) SAY("clay has a colour of its own\n");
        int most = 0;
        for (size_t p = 0; p < one.px.n; p++) if (AT(one.px, p).c[3]) most = AT(one.px, p).c[0] > most ? AT(one.px, p).c[0] : most;
        const int flat = AT(one.px, 100 * 200 + 120).c[0], gap = AT(one.px, 100 * 200 + 100).c[0];
        if (most > 225 || (i < 6 && (flat < 100 || flat > 175))) SAY("clay from side %zu: %d at most, a plane is %d\n", i, most, flat);
        if (!i && gap > flat - 40) SAY("a gap in clay is %d on %d\n", gap, flat);
    }
    float used, over;
    sight_flat(&m, &kit, LOOK_UV, 0, (size_t[2]){120, 120}, &used, &over);
    if (fabsf(used - (.81f * 5.f + .27f) / 6.f) > .02f || over > 0.001f) SAY("%.3f of the picture is used, %.3f twice\n", (double)used, (double)over);
    // In words, and close to a place from where that is seen.
    const char *all = text(&m, asked(&m, top, &b, "{\"overlay\":[\"faces\",\"stretch\"]}", 2)), *close = text(&m, asked(&m, top, &b, "{\"near\":[0.5,0,0]}", 2));
    if (!strstr(all, "1 triangles") || !strstr(all, "over 2") || !strstr(all, "4.5")) SAY("%s\n", all);
    if (!strstr(close, "from [90, 0]")) SAY("%s\n", close);
    static const char *const SPELT[] = {"{\"near\":\"[0.5, 0, 0]\"}", "{\"near\":\"0.5,0,0\"}", "{\"near\":\"'(0.5 0 0)'\"}"};
    for (int i = 0; i < 3; i++) {
        // But for the picture's name, which has what was asked in it, letter by letter.
        const char *is = text(&m, asked(&m, top, &b, SPELT[i], 2)), *a_ = strstr(is, "\"tokens\""), *b_ = strstr(close, "\"tokens\"");
        if (!a_ || !b_ || strcmp(a_, b_)) SAY("%s is another place\n%s\n%s\n", SPELT[i], close, is);
    }
    // A fault on its front, one on its back, and one like the first beside it; one inside of it that nothing outside shows; one with no place.
    Tri3s front = {0}, back = {0};
    const Tri3 of = review_tri(&a, 1), at_back = review_tri(&a, 4);
    PUSH(&m, front, of);
    PUSH(&m, back, at_back);
    SightFaults l = {0};
    const Doc *none = NULL;
    Json j;
    JsonWrong w;
    if (!json_read(&m, "{\"overlay\":\"faults\",\"size\":100}", 31, &j, &w) || !sight_for_faults(&j)) SAY("faults is no overlay\n");
    none = sight_faults(&m, star_open(&m, NULL), top, &j, &b, &l, NULL, 2);
    if (stuff_doc_get(none, "path") || !strstr(text(&m, none), "nothing to draw")) SAY("%s\n", text(&m, none));
    PUSH(&m, l, ((SightFault){.check = "turned", .says = "one", .at = v3(.2f, -.5f, .2f), .reach = 1.f, .faces = &front}));
    PUSH(&m, l, ((SightFault){.check = "turned", .says = "two", .at = v3(.22f, -.5f, .2f), .nth = 1, .reach = 1.f, .faces = &front}));
    PUSH(&m, l, ((SightFault){.check = "hole", .says = "three", .error = true, .at = v3(0.f, .5f, 0.f), .reach = 1.f, .faces = &back}));
    PUSH(&m, l, ((SightFault){.check = "floats", .says = "four", .at = v3(NAN, .5f, 0.f)}));
    const Doc *is = sight_faults(&m, star_open(&m, NULL), top, &j, &b, &l, "budget", 2);
    const char *said = text(&m, is);
    if (!strstr(said, "1 hole (0.000, 0.500, 0.000): three") || !strstr(said, "2 turned (0.200, -0.500, 0.200): one; 1 more beside it") || !strstr(said, "budget") || strstr(said, "four")) SAY("%s\n", said);
    if (pink(&m, top, is) < 500) SAY("%zu pixels show what is wrong\n", pink(&m, top, is));
    mem_close(&m);
    gone(top);
    printf("as it is\n");
    return 0;
}

static void spoil(Mem *m, uint32_t *s, Bytes *b, int many) {
    static const char *const ODD[] = {"null", "-1", "0", "1e300", "\"x\"", "[]", "{}", "true", "[1,2,3]", "\"\"", "1e-30", "\"all\"", "\"photo:x\"", "[[1,2],[3,4]]"};
    for (; many; many--) {
        size_t from = next(s) % b->n, to = from;
        while (from && !strchr(":,[", b->p[from - 1])) from--;
        while (to < b->n && !strchr(",]}", b->p[to])) to++;
        const char *odd = SPOT(ODD, next(s) % (sizeof ODD / sizeof *ODD));
        Bytes c = {0};
        bytes_put(m, &c, b->p, from);
        bytes_put(m, &c, odd, strlen(odd));
        if (to < b->n) bytes_put(m, &c, b->p + to, b->n - to);
        *b = c;
    }
}
static int calls(int n) {
    static const char *const ASKS[] = {"{\"size\":40}", "{\"overlay\":\"all\",\"size\":36}", "{\"overlay\":[\"lit\",\"clay\"],\"light\":[\"day\",\"grazing\"],\"from\":[\"below\",[30,-20]],\"size\":32}", "{\"near\":[[0,0,0.5],\"Oak\"],\"across\":0.3,\"size\":40}",
        "{\"away\":[3,40],\"from\":\"back\",\"size\":60}", "{\"overlay\":[\"uv\",\"stretch\",\"texels\",\"faces\",\"parts\"],\"turn\":20,\"tilt\":70,\"size\":40,\"inline\":true}", "{\"near\":\"Steel\",\"from\":[\"+x\",\"-z\"],\"overlay\":\"maps\",\"size\":32}", "{\"at\":[0,0,0],\"zoom\":4,\"views\":\"top\",\"size\":40}"};
    char top[] = "/tmp/art-sight-XXXXXX";
    uint32_t s = 5;
    uint64_t h = 1;
    int good = 0;
    if (!mkdtemp(top)) SAY("no folder to be had\n");
    for (int i = 0; i < n; i++) {
        Mem m;
        mem_open(&m);
        Mesh a = {0};
        const bool odd = i % 16 > 7;
        for (uint32_t k = 0, many = i % 23 == 22 ? 0 : 1 + next(&s) % 4; k < many; k++) {
            V3 at, half;
            for (int c = 0; c < 3; c++) { at.c[c] = real(&s) - .5f; half.c[c] = next(&s) % 9 ? real(&s) * .4f : 0.f; }
            // Drawn before the call: which of a call's words comes first is the compiler's to choose.
            const size_t turned = next(&s) % 5 ? 0 : 12;
            const float narrow = .2f + real(&s);
            box(&m, &a, at, half, k, turned, narrow, odd ? &s : NULL);
        }
        if (!a.at.n) a = mesh_of_tris(&m, (V3s){0}, (Tris){0});
        BodyOf b = body(&m, &a);
        if (i % 7 == 6) b.more.n = 0;
        Bytes t = {0};
        const char *ask = SPOT(ASKS, (size_t)i % 8);
        bytes_put(&m, &t, ask, strlen(ask));
        spoil(&m, &s, &t, i / 8 % 2 ? (int)(next(&s) % 3) : 0);
        const Doc *d = asked(&m, top, &b, ask_say(&m, "%.*s", (int)t.n, t.p), 1 + (unsigned)i % 4);
        // And made-up faults on it, in its faces and beside them, with odd places.
        static const char *const CHECKS[] = {"hole", "foot", "uv_overlap", "in_air", "open"};
        static const char *const TIMES[] = {"{\"overlay\":\"faults\",\"size\":64}", "{\"overlay\":\"faults\",\"size\":70,\"more\":[\"hole\"],\"inline\":true}"};
        SightFaults l = {0};
        Tri3s faces = {0};
        V3s lines = {0};
        for (uint32_t k = next(&s) % 9; k && a.corners.n; k--) { const Tri3 t = review_tri(&a, next(&s) % (a.corners.n / 3)); PUSH(&m, faces, t); PUSH(&m, lines, t.p[0]); PUSH(&m, lines, t.p[1]); }
        for (uint32_t k = next(&s) % 12; k; k--) {
            SightFault f = {.check = SPOT(CHECKS, next(&s) % 5), .says = "it", .how = (SightHow)(next(&s) % 7), .nth = next(&s) % 3, .reach = next(&s) % 3 ? real(&s) : 0.f};
            f.error = next(&s) % 2;
            for (int c = 0; c < 3; c++) f.at.c[c] = next(&s) % 40 ? real(&s) * 1.4f - .7f : next(&s) % 2 ? NAN : 1e30f;
            if (next(&s) % 2) f.faces = &faces;
            if (next(&s) % 2) f.lines = &lines;
            if (next(&s) % 4 == 0) f.of = "Steel";
            PUSH(&m, l, f);
        }
        Json j;
        JsonWrong w;
        const char *q = TIMES[i / 3 % 2];
        if (i % 3 && json_read(&m, q, strlen(q), &j, &w)) { const char *is = text(&m, sight_faults(&m, star_open(&m, NULL), top, &j, &b, &l, i % 3 ? NULL : "x", 1 + (unsigned)i % 4)); if (!strstr(is, top)) h = hashed(h, is, strlen(is)); }
        if (d) { const char *is = text(&m, d); good += !stuff_doc_is(stuff_doc_get(d, "ok"), JSON_FALSE); if (!strstr(is, top)) h = hashed(h, is, strlen(is)); }
        mem_close(&m);
    }
    gone(top);
    if (good < n / 3) SAY("only %d of %d answered\n", good, n);
    printf("%d of %d answered, %016llx\n", good, n, (unsigned long long)h);
    return 0;
}
/// A vase painted before a ground of every kind, and the same one as a camera sees it, wider by what is known: is that what is told, and nothing where it fits.
typedef enum { WHITE, SHADED_, CLEAR, SHADOW, ROOM_, HOLED } Ground;
static float vase(float y) { return y < 60.f || y >= 440.f ? 0.f : 60.f + 30.f * sinf(y * .021f) + (y > 380.f ? 25.f : 0.f); }
static int outlines(unsigned threads) {
    enum { W = 400, H = 500 };
    static const struct { const char *name; Ground on; float left, right, from, to, all; bool top, arm; const char *says[2]; size_t n; } TRY[] = {
        {"it fits", WHITE, 0, 0, 0, 0, 0, false, false, {NULL}, 0}, {"it fits, on grey that changes", SHADED_, 0, 0, 0, 0, 0, false, false, {NULL}, 0}, {"it fits, over a shadow", SHADOW, 0, 0, 0, 0, 0, false, false, {NULL}, 0},
        {"a pixel or two off", WHITE, 2, 2, 100, 400, 1, false, false, {NULL}, 0}, {"wider at one height", WHITE, 14, 7, 200, 280, 0, false, false, {"42 mm (", "28 mm on the left of the picture, 14 mm on the right"}, 1},
        {"wider, on grey", SHADED_, 14, 7, 200, 280, 0, false, false, {"42 mm (", " wider than the photo: 28 mm on the left"}, 1}, {"wider, on a clear ground", CLEAR, 14, 7, 200, 280, 0, false, false, {"42 mm (", "z 0."}, 1},
        {"narrower on one side", WHITE, 0, -12, 180, 300, 0, false, false, {"24 mm (", "narrower than the photo, nearly all of it on the right"}, 1}, {"shorter", WHITE, 0, 0, 0, 0, 0, true, false, {"40 mm (", "shorter than the photo, nearly all of it at the top"}, 1},
        {"all of it aside", WHITE, 0, 0, 0, 0, 12, false, false, {"all of it lies 24 mm too far right", ""}, 1}, {"only its foot", WHITE, 0, 0, 0, 0, 0, false, true, {NULL}, 0}, {"open in the photograph", HOLED, 0, 0, 0, 0, 0, false, false, {"(photo x 20", ", 60 mm wide, and the model is closed"}, 1}, {"a room behind it", ROOM_, 14, 7, 200, 280, 0, false, false, {"not plain", ""}, 1}};
    Mem own, *m = &own;
    mem_open(m);
    int bad = 0;
    for (size_t t = 0; t < sizeof TRY / sizeof *TRY; t++) {
        PlateOf plate = {.w = W, .h = H, .by = 1.f};
        SightShape s = {.w = W, .h = H, .by = {1.f, 1.f}, .turn = {1.f, 0.f, 0.f, 0.f}};
        SIZED(m, plate.px, W * H); SIZED(m, s.on, W * H); SIZED(m, s.metre, W * H); SIZED(m, s.at, W * H);
        uint32_t dice = 7;
        for (size_t i = 0; i < W * H; i++) {
            const float x = (float)(i % W) + .5f, y = (float)(i / W) + .5f;
            const bool in = fabsf(x - 200.f) < vase(y) && !(TRY[t].on == HOLED && fabsf(x - 200.f) < 15.f && fabsf(y - 250.f) < 30.f);
            const float under = TRY[t].on == SHADOW && y > 400.f ? .5f * expf(-hypotf((x - 230.f) / 90.f, (y - 440.f) / 18.f)) : 0.f;
            const int grain = (int)(next(&dice) % 5) - 2, ground = TRY[t].on == SHADED_ ? (int)(150.f + y * .12f) : TRY[t].on == ROOM_ ? (int)(120.f + 60.f * sinf(x * .05f) * cosf(y * .04f)) : (int)(253.f * (1.f - under));
            const int is = (in ? 60 + (int)(x * .2f) : ground) + ((TRY[t].on == WHITE || TRY[t].on == HOLED) && !in ? 0 : grain);
            const uint8_t c = (uint8_t)(is > 255 ? 255 : is);
            plate.px.p[i] = (Rgba){{c, c, in ? (uint8_t)30 : c, TRY[t].on == CLEAR && !in ? 0 : 255}};
            const bool there = y > TRY[t].from && y < TRY[t].to;
            const float off = x - 200.f - TRY[t].all, half = TRY[t].top && y < 80.f ? 0.f : TRY[t].arm && y < 380.f ? 0.f : vase(y);
            s.on.p[i] = half > 0.f && off > -half - (there ? TRY[t].left : 0.f) && off < half + (there ? TRY[t].right : 0.f);
            s.metre.p[i] = .002f; s.at.p[i] = v3((x - 200.f) * .002f, 0.f, (500.f - y) * .002f);
        }
        const SightWords l = sight_outline(m, &plate, &s, threads);
        printf("%s:", TRY[t].name);
        for (size_t i = 0; i < l.n; i++) printf(" %s;", l.p[i]);
        printf("\n");
        bool good = l.n == TRY[t].n;
        for (int k = 0; k < 2 && good && l.n; k++) good = strstr(l.p[0], TRY[t].says[k]) != NULL;
        if (!good) { printf("BAD\n"); bad++; }
    }
    mem_close(m);
    return bad != 0;
}
/// Two stuffs side by side, bent and lit, with marks as strong as is said in the photograph and in the model: is only the one that is far too clean told?
static int cleans(void) {
    enum { W = 300, H = 270 };
    static const struct { const char *name; float photo, model, light, hard; int soft, folds; size_t wide; const char *says; } TRY[] = {
        {"as many", .2f, .2f, .1f, 1.f, 0, 0, 150, NULL}, {"a little fewer", .2f, .13f, .1f, 1.f, 0, 0, 150, NULL}, {"three times fewer", .24f, .08f, .1f, 1.f, 0, 0, 150, "3.0 times as strong on Coat"},
        {"three times fewer, and in shadow", .24f, .08f, .015f, 1.f, 0, 0, 150, "times as strong on Coat"}, {"a harder light", .15f, .15f, .1f, 1.7f, 0, 0, 150, NULL}, {"too dark to tell", .24f, .08f, .003f, 1.f, 0, 0, 150, NULL},
        {"a soft photograph", .24f, .08f, .1f, 1.f, 4, 0, 150, NULL}, {"folds and no marks", .02f, .015f, .1f, 1.f, 0, 1, 150, NULL}, {"too small a piece", .24f, .08f, .1f, 1.f, 0, 0, 15, NULL}, {"the model has more", .08f, .3f, .1f, 1.f, 0, 0, 150, NULL}};
    static const char *const NAMES[] = {"Coat", "Hat", NULL};
    Mem own, *m = &own;
    mem_open(m);
    int bad = 0;
    for (size_t t = 0; t < sizeof TRY / sizeof *TRY; t++) {
        SightMarks s = {.w = W, .h = H, .names = NAMES, .names_n = 3};
        Floats dots[2] = {{0}, {0}};
        SIZED(m, s.photo, W * H); SIZED(m, s.model, W * H); SIZED(m, s.metre, W * H); SIZED(m, s.stuff, W * H);
        uint32_t dice = 11;
        for (int e = 0; e < 2; e++) { SIZED(m, dots[e], W * H); for (size_t i = 0; i < W * H; i++) dots[e].p[i] = ((float)(next(&dice) % 2001) / 1000.f - 1.f) * 1.732f; }
        for (size_t i = 0; i < W * H; i++) {
            const size_t x = i % W, y = i / W;
            const bool hat = x >= 150;
            float dot_ = dots[0].p[i];
            if (TRY[t].soft) { dot_ = 0.f; for (int k = 0; k < 49; k++) dot_ += dots[0].p[(y + (size_t)(k / 7)) % H * W + (x + (size_t)(k % 7)) % W] / 49.f; }
            const float form = .5f * sinf((float)x * .02f) * cosf((float)y * .017f) + (TRY[t].folds ? .5f * sinf((float)(x + y) * .16f) : 0.f);
            s.photo.p[i] = TRY[t].light * expf(TRY[t].hard * (form + dot_ * (hat ? .2f : TRY[t].photo)));
            s.model.p[i] = .3f * expf(.5f * sinf((float)y * .02f) + dots[1].p[i] * (hat ? .2f : TRY[t].model));
            s.metre.p[i] = .0015f;
            s.stuff.p[i] = hat ? 1 : x < TRY[t].wide ? 0 : UINT32_MAX;
        }
        const char *l = sight_marks(m, &s);
        printf("%s: %s\n", TRY[t].name, l ? l : "nothing");
        if (TRY[t].says ? !l || !strstr(l, TRY[t].says) || strstr(l, "Hat") : l != NULL) { printf("BAD\n"); bad++; }
    }
    mem_close(m);
    return bad != 0;
}
int main(int argc, char **argv) {
    if (argc < 3) return 2;
    if (!strcmp(argv[1], "cleans")) return cleans();
    if (!strcmp(argv[1], "outlines")) return outlines((unsigned)atoi(argv[2]));
    painted();
    return !strcmp(argv[1], "truths") ? truths() : !strcmp(argv[1], "calls") ? calls(atoi(argv[2])) : 2;
}
