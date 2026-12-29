// The looking of a review by itself, with no Rust round it, for the tools that find memory errors and threads that clash (check.sh).
//   test cut <n>      n made-up pictures, their subject cut out by what is said of it, some of that odd: and two of them told apart
//   test bodies <n>   n made-up bodies, some with points that are no numbers and parts of nothing: seen, asked of, and found fault with
//   test calls <n>    n calls of a snapshot, a brief and a review in a folder of its own, asked and kept with odd things in them
//   test rounds <n>   n made-up pipes with a second beside them, whose way round is asked for and is known
//   test matches <n>  n matches of a picture with a made-up body or another picture, asked and kept with odd things in them
// run: cut 40
// run: bodies 24
// run: rounds 40
// run: calls 400
// run: matches 36
// threads: cut 6
// threads: bodies 4
// threads: calls 27
// threads: matches 4
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include "ask/look.h"
#include "view/folder.h"
#include "file/png.h"
#include "review/apart.h"
#include "review/brief.h"
#include "review/match.h"
#include "review/snap.h"
#include "review/verdict.h"

#define SAY(...) do { printf(__VA_ARGS__); exit(1); } while (0)
static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static float real(uint32_t *s) { return (float)next(s) / 16777216.f; }
/// Three one after the other: the arguments of a call are worked out in an order that each compiler chooses.
static V3 three(uint32_t *s) { V3 v; for (int k = 0; k < 3; k++) v.c[k] = real(s); return v; }
static Rgba dyed(uint32_t *s) { Rgba c = {{0, 0, 0, 255}}; for (int k = 0; k < 3; k++) c.c[k] = (uint8_t)next(s); return c; }
static uint64_t hashed(uint64_t h, const void *p, size_t n) { const uint8_t *b = p; for (size_t i = 0; i < n; i++) h = (h ^ b[i]) * 1099511628211u; return h; }
/// A NaN is a NaN, whichever.
static uint64_t floats(uint64_t h, const float *p, size_t n) { for (size_t i = 0; i < n; i++) { uint32_t b = 1; if (p[i] == p[i]) memcpy(&b, &p[i], 4); h = hashed(h, &b, 4); } return h; }

static bool always(const void *of, uint32_t part, ApartWay way) { (void)of; return part == 1 && way < 2; }
static int cut(int n) {
    static const char *const SAID[] = {"null", "{\"box\":[0.2,0.1,0.8,0.95]}", "{\"box\":[8,4,40,44]}", "{\"polygon\":[[0.2,0.2],[0.8,0.2],[0.5,0.9]]}", "{\"landmarks\":{\"head_top\":[0.5,0.1],\"pelvis\":[0.5,0.5],\"sole_l\":[0.55,0.9]}}",
        "{\"box\":[1e30,-1e30,2,3]}", "{\"polygon\":[[1e30,0],[0,1e30],[-1e30,3]]}", "{\"box\":[0,0,0,0]}", "{\"landmarks\":{\"chin\":[1e20,-4],\"neck\":[\"a\"]}}", "{\"polygon\":[[0,0],[0,0],[0,0]]}", "[]", "{\"box\":3}"};
    uint32_t s = 17;
    uint64_t h = 1;
    int good = 0;
    for (int i = 0; i < n; i++) {
        Mem m;
        mem_open(&m);
        size_t w = 1 + next(&s) % 70, t = 1 + next(&s) % 70;
        Rgbas px[2] = {{0}, {0}};
        Flags on[2] = {{0}, {0}};
        Rgba back = dyed(&s), own = dyed(&s);
        bool clear = next(&s) % 4 == 0;
        for (int k = 0; k < 2; k++) {
            float cx = .3f + real(&s) * .4f, cy = .3f + real(&s) * .4f, r = .1f + real(&s) * .4f;
            for (size_t p = 0; p < w * t; p++) {
                float x = ((float)(p % w) + .5f) / (float)w - cx, y = ((float)(p / w) + .5f) / (float)t - cy;
                bool is = x * x + y * y < r * r || (fabsf(x) < r * .3f && y > 0.f);
                Rgba c = is ? own : back;
                for (int j = 0; j < 3; j++) c.c[j] = (uint8_t)(c.c[j] ^ (next(&s) & 7));
                if (clear && !is) c.c[3] = 0;
                PUSH(&m, px[k], c);
                PUSH(&m, on[k], is);
            }
        }
        Bytes file;
        Wrong bad;
        PngAsk ask = {.wide = (uint32_t)w, .high = (uint32_t)t, .kind = PNG_RGBA, .bits = 8};
        if (!png_write(&m, &ask, px[0].p, w * t * 4, &file, &bad)) SAY("%s\n", bad.why);
        PlateOf p;
        CutOf a, b;
        const char *why = NULL;
        const char *said = SPOT(SAID, (size_t)i % (sizeof SAID / sizeof *SAID));
        Json j;
        JsonWrong jw;
        if (!json_read(&m, said, strlen(said), &j, &jw)) SAY("%s\n", jw.why);
        if (!snap_read(&m, file.p, file.n, 16 + next(&s) % 90, 2, &p, &why)) { if ((w >= 16 && t >= 16) || !why) SAY("not read: %s\n", why ? why : ""); mem_close(&m); continue; }
        bool mask = i % 5 == 4, one = subject_of(&m, &p, &j, mask ? file.p : NULL, mask ? file.n : 0, 1, &a, &why), two = subject_of(&m, &p, &j, mask ? file.p : NULL, mask ? file.n : 0, 4, &b, &why);
        if (one != two || (one && (a.mask.n != b.mask.n || memcmp(a.mask.p, b.mask.p, a.mask.n)))) SAY("four threads cut another\n");
        if (one) { size_t box[4]; subject_bounds(&a, box); h = hashed(hashed(h, a.mask.p, a.mask.n), box, sizeof box); good++; } else h = hashed(h, why, strlen(why));
        for (uint32_t k = 0; k < 4; k++) { size_t q = next(&s) % file.n; file.p[q] = (uint8_t)next(&s); }
        size_t some = next(&s) % 2 ? file.n : next(&s) % file.n;
        snap_read(&m, file.p, some, 40, 2, &p, &why);
        // The two pictures beside each other.
        ApartGround g = {w, t, sides_side(&m, px[0], on[0], 2), sides_side(&m, px[1], on[1], 2), 3};
        ApartKnown k = {0};
        for (size_t q = 0; q < w * t; q++) { PUSH(&m, k.part, on[1].p[q] ? (uint32_t)(q % w * 3 / w) : UINT32_MAX); PUSH(&m, k.region, on[1].p[q] ? (uint32_t)(q / w * 4 / t) : UINT32_MAX); PUSH(&m, k.metre, .01f); }
        Flags apart;
        ApartOnlys only = sides_only(&m, &g, &k, .01f, &apart);
        ApartOffs off = sides_outline(&m, &g, &k, &apart, always, NULL);
        ApartWides wide_ = sides_widths(&m, &g, 7);
        Ids spread = sides_spread(&m, &g, &k.region);
        Floats detail[3];
        sides_mend(&g);
        sides_detail(&m, &g.want, w, t, 3, detail);
        ApartColours c = sides_colours(&m, &g.want.lab, 4);
        float f[2] = {sides_meets(&g), sides_moved(&g.want.lab, &g.mine.lab)};
        for (size_t q = 0; q < off.n; q++) h = floats(h, &off.p[q].by, 1);
        for (size_t q = 0; q < only.n; q++) h = floats(h, only.p[q].size.c, 2);
        for (size_t q = 0; q < wide_.n; q++) h = floats(h, &wide_.p[q].at, 3);
        for (size_t q = 0; q < c.n; q++) h = floats(h, c.p[q].lab.c, 3);
        for (int q = 0; q < 3; q++) h = floats(h, detail[q].p, detail[q].n);
        h = floats(hashed(h, spread.p, spread.n * 4), f, 2);
        mem_close(&m);
    }
    printf("%d of %d cut out, %016llx\n", good, n, (unsigned long long)h);
    return 0;
}

/// A box or a ball of triangles, some of them turned over.
static void piece(Mem *m, uint32_t *s, Mesh *to, uint32_t part) {
    static const uint32_t SIDES6[12][3] = {{0, 2, 1}, {1, 2, 3}, {4, 5, 6}, {5, 7, 6}, {0, 1, 4}, {1, 5, 4}, {2, 6, 3}, {3, 6, 7}, {0, 4, 2}, {2, 4, 6}, {1, 3, 5}, {3, 7, 5}};
    V3s at = {0}, way = {0};
    V2s uv = {0};
    Tris t = {0};
    Ids mat = {0}, of = {0};
    V3 mid = three(s), size = add(mul(three(s), .3f), v3(.1f, .1f, .1f));
    mid = v3(mid.c[0] - .5f, mid.c[1] * .5f, mid.c[2]);
    if (next(s) % 5 == 0) size.c[1] = 0.f;
    bool turned = next(s) % 4 == 0;
    for (int i = 0; i < 8; i++) PUSH(m, at, v3(mid.c[0] + (i & 1 ? size.c[0] : -size.c[0]), mid.c[1] + (i & 2 ? size.c[1] : -size.c[1]), mid.c[2] + (i & 4 ? size.c[2] : -size.c[2])));
    if (next(s) % 9 == 0) { size_t i = next(s) % 8, k = next(s) % 3; at.p[i].c[k] = next(s) % 2 ? NAN : INFINITY; }
    for (int i = 0; i < 12; i++) {
        Tri x = {{SIDES6[i][0], SIDES6[i][turned ? 2 : 1], SIDES6[i][turned ? 1 : 2]}};
        Tri3 p = {{at.p[x.v[0]], at.p[x.v[1]], at.p[x.v[2]]}};
        V3 n = unit(cross(sub(p.p[1], p.p[0]), sub(p.p[2], p.p[0])));
        PUSH(m, t, x);
        PUSH(m, mat, part % 3);
        PUSH(m, of, part);
        for (int k = 0; k < 3; k++) { PUSH(m, way, i % 5 ? n : v3(n.c[1], n.c[2], n.c[0])); V3 q = three(s); PUSH(m, uv, ((V2){{q.c[0], q.c[1]}})); }
    }
    Mesh x = mesh_of_tris(m, at, t);
    mesh_set(m, &x, "normal", BY_CORNER, &(Data){.kind = OF_V3, .v3 = way});
    mesh_set(m, &x, "uv", BY_CORNER, &(Data){.kind = OF_V2, .v2 = uv});
    mesh_set(m, &x, "mat", BY_FACE, &(Data){.kind = OF_U32, .u32 = mat});
    mesh_set(m, &x, "part", BY_FACE, &(Data){.kind = OF_U32, .u32 = of});
    if (to->at.n) mesh_add(m, to, &x); else *to = x;
}
static uint64_t said(Mem *m, uint64_t h, const Doc *d) { JsonOut o = json_out(m, false); stuff_doc_put(&o, d); return hashed(h, o.to.p, o.to.n); }
static int bodies(int n) {
    static const char *const NAMES[] = {"SM_Cup", "Sm_Wood_Table_02", "\xc3\x89t", "x"}, *const MATS[] = {"Gold", "Logo_Hair", "Glass"};
    static const char *const ASKS[] = {"{\"fit\":[\"Gold\",\"Glass\"]}", "{\"parts\":true}", "{\"sym\":true}", "{\"see\":\"Gold\"}", "{\"see\":[0,0,0.5],\"turn\":400}", "{\"see\":[1e38,-1e38,0]}", "{\"sym\":\"all\",\"x\":1e30,\"near\":-1}", "{\"fit\":3}", "{\"see\":\"Glass\",\"from\":[0,0,0],\"to\":[0,0,0]}", "{\"sizes\":1}", "{\"sizes\":1,\"round\":[0.1,0.1,0.1],\"way\":[0,1,1]}", "{\"sizes\":1,\"round\":[1e38,0,-1e38],\"way\":[1e38,1e38,1]}", "{\"sizes\":1,\"round\":\"head:9\"}", "7"};
    static Rgba dots[64];
    static const Picture picture = {8, 8, dots};
    uint32_t s = 41;
    uint64_t h = 1;
    size_t faults = 0;
    for (int i = 0; i < 64; i++) dots[i] = (Rgba){{(uint8_t)(i * 4), (uint8_t)(i % 8 * 30), 90, 255}};
    for (int i = 0; i < n; i++) {
        Mem m;
        mem_open(&m);
        Star *star = star_open(&m, NULL);
        Mesh a = {0}, less = {0};
        for (uint32_t k = 0, many = i % 11 == 10 ? 0 : 1 + next(&s) % 6; k < many; k++) piece(&m, &s, &a, k + next(&s) % 2);
        if (!a.at.n) a = mesh_of_tris(&m, (V3s){0}, (Tris){0});
        for (int k = 0; k < 2; k++) piece(&m, &s, &less, 0);
        BodyOf b = review_asset(&m, NAMES[i % 4], &a, MATS, 3, NULL, (Text){"", 0});
        for (int k = 0; k < 3; k++) {
            Material x = material_plain();
            x.color = three(&s);
            x.rough = real(&s);
            if (k == 2) x.glass = .9f;
            if (i % 2) x.color_map = x.orm_map = material_laid(&picture, 1.f);
            material_ready(&m, &x, 2);
            PUSH(&m, b.looks, x);
        }
        b.painted = i % 2;
        Doc *cost[2];
        const char *why;
        Faults f = fault_look(&m, &b, &less, 1, fault_on(&m, star, "mobile", &why), 1, &cost[0]), g = fault_look(&m, &b, &less, 1, NULL, 4, &cost[1]);
        if (f.n < g.n) SAY("four threads find more\n");
        for (size_t k = 0; k < g.n; k++) if (strcmp(f.p[k].text, g.p[k].text) || strcmp(f.p[k].check, g.p[k].check)) SAY("four threads find another: %s\n", g.p[k].text);
        for (size_t k = 0; k < f.n; k++) {
            SeePhoto p;
            V2 on;
            h = hashed(floats(h, &f.p[k].worth, 1), f.p[k].text, strlen(f.p[k].text));
            if (k < 3 && fault_close(&m, star, &b, &f.p[k], 24, 2, &p, &on)) h = floats(hashed(h, p.px.p, p.px.n * 4), on.c, 2);
        }
        faults += f.n;
        h = said(&m, h, cost[0]);
        for (int k = 0; k < 3; k++) {
            const char *q = SPOT(ASKS, next(&s) % (sizeof ASKS / sizeof *ASKS));
            Json j;
            JsonWrong w;
            if (!json_read(&m, q, strlen(q), &j, &w)) SAY("%s\n", w.why);
            const Doc *d = measure_ask(&m, star, &b, &j, 2, &why);
            h = d ? said(&m, h, d) : why ? hashed(h, why, strlen(why)) : h;
        }
        SeePaper paper = see_paper(&m, 60, 30);
        size_t small[2] = {20, 14};
        V3 eye = three(&s);
        SeeCam cam = see_eye(&m, &a, eye.c[0] * 400.f, eye.c[1] * 90.f, small, 2.f * eye.c[2]);
        SeePhoto p = see_photo(&m, &b, &a, &cam, small, 1 + (size_t)i % 3, SEE_LIGHT, 3);
        uint32_t to[4];
        for (int k = 0; k < 4; k++) to[k] = next(&s) % (k % 2 ? 40 : 80);
        see_put(&paper, &p, to[0], to[1]);
        see_fill(&paper, to[2], to[3], 9, 90, (Rgba){{1, 2, 3, 4}});
        see_frame(&paper, (int64_t)(next(&s) % 90) - 20, -3, 30, 300, (Rgba){{1, 2, 3, 255}});
        see_say(&paper, NAMES[i % 4], (int64_t)(next(&s) % 90) - 20, 9, 1 + i % 3, (Rgba){{255, 255, 255, 255}});
        Bytes png = see_png(&m, &paper);
        h = hashed(h, png.p, png.n);
        mem_close(&m);
    }
    printf("%d bodies, %zu faults, %016llx\n", n, faults, (unsigned long long)h);
    return 0;
}
/// What stands in for whoever builds a recipe: bodies by its text's length.
static BodyOf *made_of(Mem *m, uint32_t seed, const char *name) {
    static const char *const MATS[] = {"Gold", "Logo_Hair", "Glass"};
    LIST(Mesh, Shapes);
    LIST(BodyOf, Bodies);
    Shapes room = {0};
    Bodies all = {0};
    PUSH(m, room, (Mesh){0});
    PUSH(m, all, (BodyOf){0});
    Mesh *a = room.p;
    BodyOf *b = all.p;
    uint32_t s = seed;
    for (uint32_t k = 0; k < 3 && seed; k++) piece(m, &s, a, k);
    if (!seed) *a = mesh_of_tris(m, (V3s){0}, (Tris){0});
    *b = review_asset(m, name, a, MATS, 3, NULL, (Text){"", 0});
    for (int k = 0; k < 3; k++) { Material x = material_plain(); x.color = three(&s); material_ready(m, &x, 1); PUSH(m, b->looks, x); }
    return b;
}
static const char *key_of(Mem *m, uint32_t n) { return ask_say(m, "%064x", n); }
static bool prints(const void *of, Mem *m, const char *rel, Text recipe, SnapPrints *out, Doc **bad) {
    (void)of;
    if (recipe.n % 7 == 6) { *bad = folder_fail(m, rel); return false; }
    for (uint32_t i = 0; i < recipe.n % 7; i++) PUSH(m, *out, snap_print(m, made_of(m, (uint32_t)recipe.n / 9 + i, ask_say(m, "SM_%u", i)), key_of(m, (uint32_t)recipe.n), 2));
    return true;
}
static bool thing(const void *of, Mem *m, const char *rel, const char *name, BriefBody *out, Doc **bad) {
    (void)of;
    if (!name || strncmp(name, "SM_", 3)) { *bad = folder_fail(m, rel); return false; }
    uint32_t seed = strcmp(name, "SM_NONE") ? (uint32_t)strlen(name) : 0;
    *out = (BriefBody){made_of(m, seed, name), key_of(m, seed)};
    return true;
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
/// Puts something odd in the place of a value or more of a text of JSON.
static void spoil(Mem *m, uint32_t *s, Bytes *b, int many) {
    static const char *const ODD[] = {"null", "-1", "0", "1e300", "\"x\"", "[]", "{}", "true", "\"SM_1\"", "[1,2,3]", "\"\\u00e9\"", "\"\"", "18446744073709551615", "{\"a\":{\"part\":\"all\"}}"};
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
    static const char *const ASKS[] = {"{\"path\":\"a.star\",\"label\":\"one\"}", "{\"path\":\"a.star\",\"meant\":[\"SM_0\",\"SM_9\"],\"against\":\"last\"}", "{\"path\":\"a.star\",\"against\":\"one\",\"keep\":false}", "{\"path\":\"a.star\",\"against\":\"3\"}",
        "{\"path\":\"a.star\",\"asset\":\"SM_0\",\"set\":{\"must\":[\"a gold lid\",\"a halo behind\"],\"size\":[1,2,3],\"tris\":9,\"clips\":[\"Walk\"],\"reference\":\"a.star\",\"score\":{\"all\":50}}}", "{\"path\":\"a.star\",\"asset\":\"SM_0\",\"met\":{\"lid\":{\"part\":\"Gold\"},\"2\":{\"material\":\"glass\"}}}",
        "{\"path\":\"a.star\",\"asset\":\"SM_0\",\"drop\":{\"halo\":\"the owner wants plain cloth, said on Monday\"}}", "{\"path\":\"a.star\"}", "{\"path\":\"a.star\",\"accept\":[{\"check\":\"z_fight\",\"of\":\"gold\",\"why\":\"the player never sees that lining under its lid\"}]}"};
    char top[] = "/tmp/art-review-XXXXXX", at[64];
    uint32_t s = 91;
    uint64_t h = 1;
    int good = 0;
    if (!mkdtemp(top) || snprintf(at, sizeof at, "%s/a.star", top) >= (int)sizeof at) SAY("no folder to be had\n");
    for (int i = 0; i < n; i++) {
        Mem m;
        mem_open(&m);
        Star *star = star_open(&m, NULL);
        size_t which = (size_t)i % 9;
        const char *a = SPOT(ASKS, which);
        Bytes b = {0};
        bytes_put(&m, &b, a, strlen(a));
        spoil(&m, &s, &b, i / 9 % 3);
        if (i % 4 == 0) {
            FILE *f = fopen(at, "wb");
            for (uint32_t k = next(&s) % 60; f && k; k--) fputc('#', f);
            if (!f || fclose(f)) SAY("no file to be had\n");
            // And what was kept is gone now and then, or once it is spoilt nothing would be answered any more.
            if (i % 16 == 0) { unlink(ask_say(&m, "%s/art.brief.json", top)); unlink(ask_say(&m, "%s/.relay-art/snap/a/snaps.json", top)); }
        }
        // What is kept may be anything too.
        const char *file = i % 2 ? "art.brief.json" : ".relay-art/snap/a/snaps.json", *why = NULL;
        Bytes was;
        if (i % 11 == 10 && folder_read(&m, top, file, &was, &why) && was.n) {
            for (int t = 0; t < 3; t++) { size_t q = next(&s) % was.n; was.p[q] = (uint8_t)(next(&s) % 2 ? '0' + next(&s) % 10 : next(&s)); }
            if (!folder_write(&m, top, file, was.p, was.n, &why)) SAY("%s\n", why);
        }
        Json j;
        JsonWrong w;
        if (json_read(&m, b.p, b.n, &j, &w)) {
            const SnapMaker snaps = {NULL, prints};
            const BriefMaker briefs = {NULL, thing};
            Doc *d;
            if (which < 4) d = snap_call(&m, star, top, &j, &snaps);
            else if (which < 8) d = brief_call(&m, star, top, &j, &briefs, 2);
            else {
                Leaves l;
                if (!leave_read(&m, star, &j, &l, &why)) d = folder_fail(&m, why);
                else {
                    VerdictOf of[2];
                    for (uint32_t k = 0; k < 2; k++) { Doc *cost; of[k].body = made_of(&m, (uint32_t)i + k, k ? "SM_B" : "SM_A"); of[k].found = fault_look(&m, of[k].body, NULL, 0, NULL, 2, &cost); of[k].cost = cost; }
                    d = verdict_of(&m, top, "a.star", i % 2, of, 1 + (size_t)i / 9 % 2, &l, NULL, false, 3);
                }
            }
            bool no = stuff_doc_is(stuff_doc_get(d, "ok"), JSON_FALSE);
            if (!no) good++;
            // (Whose folder it is is in some of its words.)
            JsonOut o = json_out(&m, false);
            stuff_doc_put(&o, d);
            if (!memmem(o.to.p, o.to.n, top, strlen(top))) h = hashed(h, o.to.p, o.to.n);
        }
        mem_close(&m);
    }
    gone(top);
    printf("%d of %d answered, %016llx\n", good, n, (unsigned long long)h);
    return 0;
}
/// Every match kept has a number of its own, though one is asked again; and what is kept and cannot be read is told of and left as it is.
static void numbered(const char *top) {
    static const char *const OF = "nmnk";
    static const char KEPT[] = ".relay-art/match/mine.json", HALF[] = "{\"looks\": [{\"id\": 1";
    Mem m;
    mem_open(&m);
    Star *star = star_open(&m, NULL);
    const char *why;
    Bytes b;
    Json j;
    JsonWrong w;
    for (int i = 0; i < 4; i++) {
        Rgbas px = {0};
        Bytes file;
        Wrong bad;
        PngAsk ask = {.wide = 32, .high = 32, .kind = PNG_RGBA, .bits = 8};
        for (int p = 0; p < 32 * 32; p++) PUSH(&m, px, ((Rgba){{(uint8_t)(i == 3 ? 200 : 20 * OF[i] % 251), 90, 30, (uint8_t)(abs(p % 32 - 16) < 6 + i && abs(p / 32 - 16) < 9 ? 255 : 0)}}));
        if (!png_write(&m, &ask, px.p, 32 * 32 * 4, &file, &bad)) SAY("%s\n", bad.why);
        if (i != 2 && !folder_write(&m, top, ask_say(&m, "%c.png", OF[i]), file.p, file.n, &why)) SAY("%s\n", why);
        if (!i && !folder_write(&m, top, "mine.png", file.p, file.n, &why)) SAY("%s\n", why);
    }
    const MatchMaker k = {NULL, thing};
    for (int i = 0; i < 5; i++) {
        const char *a = ask_say(&m, "{\"reference\":\"%c.png\",\"mine\":\"mine.png\"}", OF[i % 4]);
        if (i == 4 && !folder_write(&m, top, KEPT, HALF, sizeof HALF - 1, &why)) SAY("%s\n", why);
        if (!json_read(&m, a, strlen(a), &j, &w)) SAY("%s\n", a);
        if (stuff_doc_is(stuff_doc_get(match_call(&m, star, top, &j, &k, 2), "ok"), JSON_FALSE) != (i == 4)) SAY("match %d: %s\n", i, i == 4 ? "what cannot be read is no matter" : "refused");
        if (!folder_read(&m, top, KEPT, &b, &why)) SAY("%s\n", why);
        if (i == 4) { if (b.n != sizeof HALF - 1 || memcmp(b.p, HALF, b.n)) SAY("what could not be read was written over\n"); break; }
        if (!json_read(&m, b.p, b.n, &j, &w)) SAY("what is kept cannot be read\n");
        const Doc *all = stuff_doc_get(stuff_doc(&m, &j), "looks");
        for (size_t x = 0; x < all->of.n; x++) for (size_t y = 0; y < x; y++) {
            uint64_t p = 0, q = 0;
            if (!stuff_doc_u64(stuff_doc_get(all->of.p[x].is, "id"), &p) || !stuff_doc_u64(stuff_doc_get(all->of.p[y].is, "id"), &q) || p == q) SAY("two matches of one number\n");
        }
    }
    mem_close(&m);
}
static int matches(int n) {
    static const char *const ASKS[] = {"{\"reference\":\"a.png\",\"path\":\"a.star\",\"asset\":\"SM_A\"}", "{\"reference\":\"b.png\",\"path\":\"a.star\",\"asset\":\"SM_AB\",\"turn\":20,\"against\":1}", "{\"reference\":\"a.png\",\"mine\":\"b.png\",\"mine_says\":{\"box\":[0.1,0.1,0.9,0.9]}}",
        "{\"reference\":\"a.png\",\"path\":\"a.star\",\"asset\":\"SM_ABC\",\"landmarks\":{\"Gold\":[0.4,0.3],\"Glass\":[0.6,0.7],\"logo_hair\":[0.5,0.5]},\"tilt\":3}", "{\"reference\":\"b.png\",\"path\":\"a.star\",\"asset\":\"SM_NONE\",\"lens\":35}", "{\"reference\":\"b.png\",\"mine\":\"b.png\",\"mask\":\"a.png\",\"against\":false}"};
    char top[] = "/tmp/art-match-XXXXXX";
    uint32_t s = 7;
    uint64_t h = 1;
    int good = 0;
    if (!mkdtemp(top)) SAY("no folder to be had\n");
    numbered(top);
    for (int i = 0; i < n; i++) {
        Mem m;
        mem_open(&m);
        Star *star = star_open(&m, NULL);
        const char *a = SPOT(ASKS, (size_t)i % 6), *why;
        Bytes b = {0};
        bytes_put(&m, &b, a, strlen(a));
        spoil(&m, &s, &b, i / 6 % 3 ? (int)(next(&s) % 2) : 0);
        for (int k = 0; k < 2 && i % 6 == 0; k++) {
            size_t w = 20 + next(&s) % 50, t = 20 + next(&s) % 50;
            float cx = .3f + real(&s) * .4f, cy = .3f + real(&s) * .4f, r = .15f + real(&s) * .3f;
            Rgba back = dyed(&s), own = dyed(&s);
            Rgbas px = {0};
            Bytes file;
            Wrong bad;
            PngAsk ask = {.wide = (uint32_t)w, .high = (uint32_t)t, .kind = PNG_RGBA, .bits = 8};
            for (size_t p = 0; p < w * t; p++) { float x = ((float)(p % w) + .5f) / (float)w - cx, y = ((float)(p / w) + .5f) / (float)t - cy; bool is = x * x + y * y < r * r || (fabsf(x) < r * .3f && y > 0.f); Rgba c = is ? own : back; if (!is && k) c.c[3] = 0; PUSH(&m, px, c); }
            if (!png_write(&m, &ask, px.p, w * t * 4, &file, &bad)) SAY("%s\n", bad.why);
            if (!folder_write(&m, top, k ? "b.png" : "a.png", file.p, file.n, &why)) SAY("%s\n", why);
        }
        const char *kept = ask_say(&m, ".relay-art/match/%s.json", i % 2 ? "SM_AB" : "SM_A");
        Bytes was;
        if (i % 3 == 2 && folder_read(&m, top, kept, &was, &why) && was.n) { spoil(&m, &s, &was, 3); if (!folder_write(&m, top, kept, was.p, was.n, &why)) SAY("%s\n", why); }
        Json j;
        JsonWrong w;
        if (json_read(&m, b.p, b.n, &j, &w)) {
            const MatchMaker k = {NULL, thing};
            Doc *d = match_call(&m, star, top, &j, &k, 1 + (unsigned)i % 4);
            if (!stuff_doc_is(stuff_doc_get(d, "ok"), JSON_FALSE)) good++;
            JsonOut o = json_out(&m, false);
            stuff_doc_put(&o, d);
            if (!memmem(o.to.p, o.to.n, top, strlen(top))) h = hashed(h, o.to.p, o.to.n);
        }
        mem_close(&m);
    }
    gone(top);
    printf("%d of %d matched, %016llx\n", good, n, (unsigned long long)h);
    return 0;
}
/// A pipe of 48 sides from below to above, closed by nothing.
static void pipe_(Mem *m, V3s *at, Tris *t, V3 c, float r, float half) {
    for (int k = 0; k < 48; k++) {
        const uint32_t n = (uint32_t)at->n;
        for (int j = 0; j < 2; j++) for (int e = 0; e < 2; e++) {
            const float w = (float)((k + j) % 48) * 6.2831853f / 48.f;
            PUSH(m, *at, v3(c.c[0] + r * sinf(w), c.c[1] - r * cosf(w), c.c[2] + (e ? half : -half)));
        }
        PUSH(m, *t, ((Tri){{n, n + 2, n + 3}}));
        PUSH(m, *t, ((Tri){{n, n + 3, n + 1}}));
    }
}
static double num_of(Mem *m, const Doc *d) { return d && d->text ? strtod(ask_say(m, "%.*s", (int)d->n, d->text), NULL) : -1.; }
static int rounds(int n) {
    static const char *const MATS[] = {"Skin", "Hair"};
    uint32_t s = 5;
    for (int i = 0; i < n; i++) {
        Mem m;
        mem_open(&m);
        Star *star = star_open(&m, NULL);
        V3s at = {0};
        Tris t = {0};
        const float r = .1f + real(&s) * .4f, off = i % 3 ? real(&s) * .05f : 0.f, high = real(&s) * .8f - .4f;
        const V3 c = v3(real(&s) - .5f, real(&s) - .5f, 1.f);
        const int many = 4 + (int)(next(&s) % 40);
        pipe_(&m, &at, &t, c, r, .5f);
        pipe_(&m, &at, &t, v3(c.c[0] + r * 2.5f, c.c[1], c.c[2]), r, .5f);
        Mesh a = mesh_of_tris(&m, at, t);
        Ids of = {0};
        for (size_t k = 0; k < t.n; k++) PUSH(&m, of, 0);
        mesh_set(&m, &a, "mat", BY_FACE, &(Data){.kind = OF_U32, .u32 = of});
        BodyOf b = review_asset(&m, "SM_Pipe", &a, MATS, 2, NULL, (Text){"", 0});
        const char *q = ask_say(&m, "{\"sizes\":\"SM_Pipe\",\"round\":[%f,%f,%f],\"way\":[0,0,1],\"points\":%d,\"off\":%f}", (double)c.c[0], (double)c.c[1], (double)(c.c[2] + high), many, (double)off), *why = "";
        Json j;
        JsonWrong w;
        if (!json_read(&m, q, strlen(q), &j, &w)) SAY("%s\n", w.why);
        const Doc *d = measure_ask(&m, star, &b, &j, 1, &why), *l = stuff_doc_get(stuff_doc_get(d, "round"), "points");
        if ((l ? l->of.n : 0) != (size_t)many) SAY("%s: %zu places, not %d (%s)\n", q, l ? l->of.n : 0, many, why);
        float before = -1.f;
        for (int k = 0; k < many; k++) {
            const Doc *p = stuff_doc_at(l, (size_t)k);
            const float x = (float)num_of(&m, stuff_doc_at(p, 0)) - c.c[0], y = (float)num_of(&m, stuff_doc_at(p, 1)) - c.c[1], far = hypotf(x, y) - off;
            float turned = atan2f(x, -y);
            if (turned < -1e-2f) turned += 6.2831853f;
            if (far > r + .002f || far < r * .9978f - .002f) SAY("%s: place %d lies %.4f from the middle, not %.4f\n", q, k, (double)far, (double)r);
            if (!k && fabsf(turned) > .02f) SAY("%s: the first is not in front\n", q);
            if (turned <= before) SAY("%s: place %d is not further round\n", q, k);
            before = turned;
        }
        if (fabs(num_of(&m, stuff_doc_get(stuff_doc_get(d, "round"), "cm")) - (double)(r * 628.31853f)) > (double)r * 1.) SAY("%s: not so far round\n", q);
        mem_close(&m);
    }
    printf("%d gone round\n", n);
    return 0;
}
int main(int argc, char **argv) {
    if (argc < 3) return 2;
    int n = atoi(argv[2]);
    return !strcmp(argv[1], "cut") ? cut(n) : !strcmp(argv[1], "bodies") ? bodies(n) : !strcmp(argv[1], "rounds") ? rounds(n) : !strcmp(argv[1], "calls") ? calls(n) : !strcmp(argv[1], "matches") ? matches(n) : 2;
}
