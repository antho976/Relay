// What is told of a model's file by itself, with no program round it (check.sh): models with one fault each, which has to be found where it was put, and
// nothing else; pictures of normals the right way round and not; two models a known way apart; a .gltf in pieces; and files with some bytes wrong.
//   test planted        each fault, and the sound one
//   test again          what a second reader found
//   test meant          what a maker plainly meant, and the same where it is a fault
//   test odd            files made elsewhere, one for each odd thing they say (odd.h); their pictures, colours and materials
//   test crowd <n>      n times two triangles in one and the same place: told of soon, not after so many times so many looks
//   test spoilt <n>     n files with bytes wrong: refused with a reason, or told of
//   test places <n>     n places apart, all of which are told of
//   test broken <n>     n of the odd ones with bytes wrong
//   test first          what `look` has to say of a file by itself, and of what was meant so nothing
//   test swung          a door on a pin before a wire: at which degree
//   test race <n>       the same on n threads
// run: planted
// run: again
// run: meant
// run: odd
// run: crowd 30000
// run: spoilt 60
// run: places 5000
// run: broken 1200
// run: swung
// run: first
// threads: race 4
#include <stdio.h>
#include <stdlib.h>
#include <sys/resource.h>
#include <unistd.h>
#include <time.h>
#include "file/png.h"
#include "probe/odd.h"
#include "probe/great.h"
#include "probe/pack.h"
#include "probe/unpack.h"
#include "ask/look.h"

#ifndef __has_feature
#define __has_feature(x) 0
#endif
#define F(...) jot_fmt(m, __VA_ARGS__)
static unsigned bad;
static void hold(bool is, const char *what) { if (!is) { bad++; printf("BAD  %s\n", what); } }
static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }

/// A mesh being put together; places as this tool has them, Z up.
/// `tan`: 0 without tangents, 1 with those of its UVs, -1 with the third way turned over; `hung`: on a bone that stands turned.
typedef struct { V3s at; V2s uv; Tris tris; const char *name, *more; int tan; bool hung; V3s way; bool no_uv; } Part;      // way: normals of its own; no_uv: it says none
LIST(Part, Parts);
static uint32_t point(Mem *m, Part *o, V3 p, float u, float v) { PUSH(m, o->at, p); PUSH(m, o->uv, ((V2){{u, v}})); return (uint32_t)o->at.n - 1; }
static void face(Mem *m, Part *o, uint32_t a, uint32_t b, uint32_t c) { PUSH(m, o->tris, ((Tri){{a, b, c}})); }
/// A box whose six sides lie beside each other in a sixth part of the picture's width each, `cut` squares a side. `open`: without its top.
static void box(Mem *m, Part *o, V3 lo, V3 hi, uint32_t cut, bool open, float row) {
    const float longest = mostf(hi.c[0] - lo.c[0], mostf(hi.c[1] - lo.c[1], hi.c[2] - lo.c[2])) * 6.3f;
    for (int s = 0; s < 6; s++) {
        const int a = s / 2, b = (a + 1) % 3, c = (a + 2) % 3;
        if (open && s == 5) continue;
        const uint32_t from = (uint32_t)o->at.n;
        for (uint32_t i = 0; i <= cut; i++) for (uint32_t j = 0; j <= cut; j++) {
            V3 p;
            const float x = (float)i / (float)cut * (hi.c[b] - lo.c[b]), y = (float)j / (float)cut * (hi.c[c] - lo.c[c]);
            p.c[a] = s % 2 ? hi.c[a] : lo.c[a];
            p.c[b] = lo.c[b] + x;
            p.c[c] = lo.c[c] + y;
            // v runs down in a file: turned over where the side looks back, so that no piece lies mirrored.
            point(m, o, p, ((float)s + .01f) / 6.f + x / longest, row + (s % 2 ? .16f - y / longest : y / longest));
        }
        for (uint32_t i = 0; i < cut; i++) for (uint32_t j = 0; j < cut; j++) {
            const uint32_t q = from + i * (cut + 1) + j, r = q + cut + 1;
            if (s % 2) { face(m, o, q, r, r + 1); face(m, o, q, r + 1, q + 1); } else { face(m, o, q, r + 1, r); face(m, o, q, q + 1, r + 1); }
        }
    }
}
static void ball(Mem *m, Part *o, V3 mid, float r) {
    enum { ROUND = 48, HIGH = 24 };
    const uint32_t from = (uint32_t)o->at.n;
    for (int j = 0; j <= HIGH; j++) for (int i = 0; i <= ROUND; i++) {
        const float a = 6.2831853f * (float)(i % ROUND) / (float)ROUND, b = 3.1415927f * (float)j / (float)HIGH, s = j % HIGH ? sinf(b) : 0.f;
        point(m, o, add(mid, v3(r * s * cosf(a), r * s * sinf(a), r * cosf(b))), .02f + .96f * (float)i / (float)ROUND, .52f + .46f * (float)j / (float)HIGH);
    }
    for (uint32_t j = 0; j < HIGH; j++) for (uint32_t i = 0; i < ROUND; i++) {
        const uint32_t q = from + j * (ROUND + 1) + i, r_ = q + ROUND + 1;
        if (j) face(m, o, q, r_, q + 1);
        if (j + 1 < HIGH) face(m, o, q + 1, r_, r_ + 1);
    }
}
typedef struct { Bytes bin; const char *views, *acc; size_t n; } Out;
static size_t held(Mem *m, Out *o, const void *p, size_t n, const char *acc) {
    o->views = F("%s%s{\"buffer\":0,\"byteOffset\":%zu,\"byteLength\":%zu}", o->views, o->n ? "," : "", o->bin.n, n);
    if (acc) o->acc = F("%s%s{\"bufferView\":%zu,%s}", o->acc, *o->acc ? "," : "", o->n, acc);
    bytes_put(m, &o->bin, p, n);
    while (o->bin.n % 4) PUSH(m, o->bin, 0);
    return o->n++;
}
/// The tangents of its UVs, as a file has them: along u, and which way round the third lies, that is up the picture.
static Floats tangents(Mem *m, const Part *p, const V3s *way) {
    V3s along = {0}, up = {0};
    Floats o = {0};
    SIZED(m, along, p->at.n);
    SIZED(m, up, p->at.n);
    FILL(along, v3(0.f, 0.f, 0.f));
    FILL(up, v3(0.f, 0.f, 0.f));
    for (size_t t = 0; t < p->tris.n; t++) {
        const uint32_t *v = p->tris.p[t].v;
        const V3 b = sub(AT(p->at, v[1]), AT(p->at, v[0])), d = sub(AT(p->at, v[2]), AT(p->at, v[0]));
        const V2 q = AT(p->uv, v[0]), q1 = AT(p->uv, v[1]), q2 = AT(p->uv, v[2]);
        const float u1 = q1.c[0] - q.c[0], w1 = q1.c[1] - q.c[1], u2 = q2.c[0] - q.c[0], w2 = q2.c[1] - q.c[1], side = copysignf(1.f, u1 * w2 - u2 * w1);
        for (int k = 0; k < 3; k++) {
            AT(along, v[k]) = add(AT(along, v[k]), mul(sub(mul(b, w2), mul(d, w1)), side));
            AT(up, v[k]) = add(AT(up, v[k]), mul(sub(mul(d, u1), mul(b, u2)), -side));
        }
    }
    for (size_t i = 0; i < p->at.n; i++) {
        const V3 g = unit(along.p[i]), n = v3(way->p[i].c[0], -way->p[i].c[2], way->p[i].c[1]);
        const float w = dot(cross(n, g), up.p[i]) < 0.f ? -1.f : 1.f;
        PUSH(m, o, g.c[0]); PUSH(m, o, g.c[2]); PUSH(m, o, -g.c[1]); PUSH(m, o, w * (float)p->tan);
    }
    return o;
}
/// `pictures`: NULL or a normal picture; `split`: the text of a .gltf that names its numbers `a%20b.bin`, which lie in `bin`.
static Bytes written(Mem *m, const Parts *l, const Bytes *picture, bool split, Bytes *bin) {
    Out o = {.views = "", .acc = ""};
    const char *meshes = "", *nodes = "", *top = "", *mats = "", *skins = "";
    // What only some of them have comes after what all have.
    typedef struct { Bytes b; const char *acc; } More;
    LIST(More, Mores);
    Mores after = {0};
    for (size_t i = 0; i < l->n; i++) {
        const Part *p = &l->p[i];
        V3s at = {0}, way = {0};
        SIZED(m, way, p->at.n);
        FILL(way, v3(0.f, 0.f, 0.f));
        for (size_t t = 0; t < p->tris.n; t++) {
            const uint32_t *v = p->tris.p[t].v;
            const V3 n = cross(sub(AT(p->at, v[1]), AT(p->at, v[0])), sub(AT(p->at, v[2]), AT(p->at, v[0])));
            for (int k = 0; k < 3; k++) AT(way, v[k]) = add(AT(way, v[k]), n);
        }
        for (size_t k = 0; k < p->at.n; k++) { const V3 a = p->at.p[k], n = unit(way.p[k]); PUSH(m, at, v3(a.c[0], a.c[2], -a.c[1])); way.p[k] = v3(n.c[0], n.c[2], -n.c[1]); }
        for (size_t k = 0; k < p->way.n; k++) { const V3 n = p->way.p[k]; AT(way, k) = v3(n.c[0], n.c[2], -n.c[1]); }
        held(m, &o, at.p, at.n * 12, F("\"componentType\":5126,\"type\":\"VEC3\",\"count\":%zu", at.n));
        held(m, &o, way.p, way.n * 12, F("\"componentType\":5126,\"type\":\"VEC3\",\"count\":%zu", at.n));
        held(m, &o, p->uv.p, p->uv.n * 8, F("\"componentType\":5126,\"type\":\"VEC2\",\"count\":%zu", at.n));
        held(m, &o, p->tris.p, p->tris.n * 12, F("\"componentType\":5125,\"type\":\"SCALAR\",\"count\":%zu", p->tris.n * 3));
        const char *mine = "";
        if (p->tan) {
            const Floats t = tangents(m, p, &way);
            mine = F(",\"TANGENT\":%zu", l->n * 4 + after.n);
            More x = {.acc = F("\"componentType\":5126,\"type\":\"VEC4\",\"count\":%zu", at.n)};
            bytes_put(m, &x.b, t.p, t.n * 4);
            PUSH(m, after, x);
        }
        if (p->hung) {
            mine = F("%s,\"JOINTS_0\":%zu,\"WEIGHTS_0\":%zu", mine, l->n * 4 + after.n, l->n * 4 + after.n + 1);
            More x = {.acc = F("\"componentType\":5121,\"type\":\"VEC4\",\"count\":%zu", at.n)}, w = {.acc = F("\"componentType\":5126,\"type\":\"VEC4\",\"count\":%zu", at.n)};
            for (size_t k = 0; k < at.n * 4; k++) { const float one = k % 4 ? 0.f : 1.f; PUSH(m, x.b, 0); bytes_put(m, &w.b, &one, 4); }
            PUSH(m, after, x);
            PUSH(m, after, w);
            skins = F(",\"skins\":[{\"joints\":[%zu]}]", l->n);
        }
        meshes = F("%s%s{\"primitives\":[{\"attributes\":{\"POSITION\":%zu,\"NORMAL\":%zu%s%s},\"indices\":%zu,\"material\":%zu}]}", meshes, i ? "," : "", i * 4, i * 4 + 1, p->no_uv ? "" : F(",\"TEXCOORD_0\":%zu", i * 4 + 2), mine, i * 4 + 3, i);
        // The second of them stands where its node puts it.
        nodes = F("%s%s{\"mesh\":%zu,\"name\":\"%s\"%s}", nodes, i ? "," : "", i, p->name, i == 1 ? ",\"translation\":[0,0.25,0],\"scale\":[1,1,1]" : p->hung ? ",\"skin\":0" : "");
        top = F("%s%s%zu", top, i ? "," : "", i);
        mats = F("%s%s{\"name\":\"m%zu\"%s%s}", mats, i ? "," : "", i, picture && !(p->more && strstr(p->more, "metallicRoughnessTexture")) ? ",\"normalTexture\":{\"index\":0}" : "", p->more ? p->more : "");
    }
    for (size_t i = 0; i < after.n; i++) held(m, &o, after.p[i].b.p, after.p[i].b.n, after.p[i].acc);
    // The bone stands turned a quarter round, and what hangs on it with it.
    if (*skins) { nodes = F("%s,{\"name\":\"bone\",\"rotation\":[0,0.70710678,0,0.70710678]}", nodes); top = F("%s,%zu", top, l->n); }
    const char *pictures = "";
    if (picture) { const size_t v = held(m, &o, picture->p, picture->n, NULL); pictures = F(",\"images\":[{\"bufferView\":%zu,\"mimeType\":\"image/png\"}],\"textures\":[{\"source\":0}]", v); }
    const char *t = F("{\"asset\":{\"version\":\"2.0\",\"generator\":\"a test\"},\"scene\":0,\"scenes\":[{\"nodes\":[%s]}],\"nodes\":[%s],\"meshes\":[%s],\"materials\":[%s],\"accessors\":[%s],\"bufferViews\":[%s],\"buffers\":[{\"byteLength\":%zu%s}]%s%s}",
        top, nodes, meshes, mats, o.acc, o.views, o.bin.n, split ? ",\"uri\":\"a%20b.bin\"" : "", pictures, skins);
    Bytes out = {0}, text = {0};
    bytes_put(m, &text, t, strlen(t));
    if (split) { *bin = o.bin; return text; }
    while (text.n % 4) PUSH(m, text, ' ');
    const uint32_t head[] = {0x46546C67, 2, (uint32_t)(28 + text.n + o.bin.n), (uint32_t)text.n, 0x4E4F534A}, then[] = {(uint32_t)o.bin.n, 0x004E4942};
    bytes_put(m, &out, head, sizeof head);
    bytes_put(m, &out, text.p, text.n);
    bytes_put(m, &out, then, sizeof then);
    bytes_put(m, &out, o.bin.p, o.bin.n);
    return out;
}
typedef struct { ProbeFile f; ProbeForm s; ProbeSkins skins; ProbeFinds l; } Told;
static const char *told(Mem *m, const Bytes *b, unsigned threads, Told *o) {
    const bool marked = o->f.marked;
    *o = (Told){0};
    const char *why = probe_read(m, b->p, b->n, &o->f);
    if (why) return why;
    o->f.marked = marked;
    o->s = probe_form(m, &o->f, threads, &o->l);
    o->skins = probe_skin(m, &o->f, &o->s, threads, &o->l);
    probe_great(m, &o->f, NULL, threads);              // whatever is wrong with a file, that comes through too
    return NULL;
}
static const ProbeFind *found(const Told *o, const char *check) { for (size_t i = 0; i < o->l.n; i++) if (!strcmp(o->l.p[i].check, check)) return &o->l.p[i]; return NULL; }
/// That it was found, and within `near` of where it was put; and what else was.
static void put(Mem *m, const char *name, const Parts *l, const Bytes *picture, const char *check, V3 at, float near, unsigned threads) {
    const Bytes b = written(m, l, picture, false, NULL);
    Told o = {0}, with = {.f.marked = true};
    const char *why = told(m, &b, threads, &o), *others = "";
    if (why) { hold(false, F("%s: %s", name, why)); return; }
    const ProbeFind *f = check ? found(&o, check) : NULL;
    if (check) {
        hold(f != NULL, F("%s: no %s", name, check));
        if (f && near > 0.f) { float d = 1e9f; for (size_t i = 0; i < f->at.n; i++) d = leastf(d, len(sub(f->at.p[i].at, at))); hold(d <= near, F("%s: %s is %g m from where it was put", name, check, (double)d)); }
    }
    static const char *const LOUD[] = {"hole", "turned", "inside_out", "through", "spike", "normal_green", "normal_mirrored", "uv_stretch"};
    for (size_t i = 0; f && i < sizeof LOUD / sizeof *LOUD; i++) if (!strcmp(LOUD[i], check)) hold(!f->quiet, F("%s: %s is told only to who asks", name, check));
    // Which faces, only for who asks for them, near the place; and all else the same.
    if (f && !told(m, &b, threads, &with)) {
        const ProbeFind *g = found(&with, check);
        hold(!f->marks.faces.n && !f->marks.lines.n, F("%s: faces gathered that nobody asked for", name));
        hold(g && !strcmp(g->message, f->message) && with.l.n == o.l.n, F("%s: with its faces it is told otherwise", name));
        float d = 1e9f;
        for (size_t i = 0; g && i < g->marks.faces.n; i++) d = leastf(d, len(sub(nearest_on(at, &g->marks.faces.p[i]), at)));
        for (size_t i = 0; g && i < g->marks.lines.n; i++) d = leastf(d, len(sub(g->marks.lines.p[i], at)));
        const bool any = g && (g->marks.faces.n || g->marks.lines.n);
        // A hole is told of at its middle, and its rim is what is marked: so far off as it is wide.
        const float wide = !strcmp(check, "hole") && f->at.n ? f->at.p[0].much / 6.2831853f : 0.f;
        if (any && near > 0.f) hold(d <= near + .1f + wide, F("%s: its faces are %g m from where it was put", name, (double)d));
        static const char *const NAMED[] = {"hole", "crowded", "turned", "in_air", "thin", "slot", "spike", "uv_overlap", "uv_stretch", "uv_lost"};
        for (size_t i = 0; i < sizeof NAMED / sizeof *NAMED; i++) if (!strcmp(NAMED[i], check)) hold(any, F("%s: which faces is not known", name));
    }
    for (size_t i = 0; i < o.l.n; i++) if (!o.l.p[i].quiet && &o.l.p[i] != f && strcmp(o.l.p[i].check, "bare")) others = F("%s %s", others, o.l.p[i].check);
    printf("%s: %s%s%s\n", name, f ? f->message : "nothing", *others ? "; and" : "", others);
    if (!check) hold(!*others, F("%s: found in what is sound:%s", name, others));
}
static Parts sound(Mem *m) {
    Parts l = {0};
    Part a = {.name = "body"};
    box(m, &a, v3(-.2f, -.15f, 0.f), v3(.2f, .15f, .3f), 12, false, .02f);
    PUSH(m, l, a);
    return l;
}
/// Bumps as a picture of normals, `w` wide and high: of glTF's way round, with green turned over where `green`; in its right half of a mirrored piece.
static Bytes bumps(Mem *m, uint32_t w, bool green, bool half) {
    Bytes px = {0}, out = {0};
    Wrong no = {{0}};
    for (size_t y = 0; y < w; y++) for (size_t x = 0; x < w; x++) {
        const float a = (float)x * .21f, b = (float)y * .17f, dx = .5f * cosf(a + .3f * sinf(b)), dy = -.4f * sinf(b) + .5f * cosf(a + .3f * sinf(b)) * .3f * cosf(b);
        // Height sin(a + .3 sin b) + cos b: the normal leans against its slope; y of a picture runs down, green up.
        const bool turn = green || (half && x >= w / 2);
        const V3 n = unit(v3(-dx, turn ? -dy : dy, 1.f));
        for (int k = 0; k < 3; k++) PUSH(m, px, (uint8_t)(n.c[k] * 127.5f + 127.5f));
    }
    const PngAsk ask = {.wide = w, .high = w, .kind = PNG_RGB, .bits = 8};
    if (!png_write(m, &ask, px.p, px.n, &out, &no)) give_up("a picture that cannot be written");
    return out;
}
static Bytes picture_of(Mem *m, uint32_t w, int painted) {
    Bytes px = {0}, out = {0};
    Wrong no = {{0}};
    // Soft swatches, eight by four, each from light to dark; or spots over all of it (1), or a grain that runs to the right (2).
    for (uint32_t y = 0; y < w; y++) for (uint32_t x = 0; x < w; x++) for (uint32_t k = 0; k < 3; k++) {
        const uint32_t s = x * 8 / w + 8 * (y * 4 / w);
        const float down = (float)(y % (w / 4)) / (float)(w / 4);
        PUSH(m, px, painted ? (uint8_t)(90 + (((x / (painted == 2 ? 60 : 5)) * 7919 + (y / (painted == 2 ? 2 : 5)) * 104729 + k * 31) % 13) * 8) : (uint8_t)((float)(60 + (s * 37 + k * 71) % 160) * (1.f - .5f * down)));
    }
    const PngAsk ask = {.wide = w, .high = w, .kind = PNG_RGB, .bits = 8};
    if (!png_write(m, &ask, px.p, px.n, &out, &no)) give_up("a picture that cannot be written");
    return out;
}
static const char *beside_(void *of, Mem *m, const char *name, Bytes *out) {
    const Bytes *b = of;
    if (strcmp(name, "a b.bin")) return "there is no such file";
    bytes_put(m, out, b->p, b->n);
    return NULL;
}
static void planted(unsigned threads) {
    Mem own, *m = &own;
    const V3 none = v3(0.f, 0.f, 0.f);
    mem_open(m);
    Parts l = sound(m);
    put(m, "sound", &l, NULL, NULL, none, 0.f, threads);

    AT(l, 0).tris.p[700] = AT(l, 0).tris.p[--AT(l, 0).tris.n];
    { const Tri t = sound(m).p[0].tris.p[700]; put(m, "a face gone", &l, NULL, "hole", mul(add(add(AT(l.p[0].at, t.v[0]), AT(l.p[0].at, t.v[1])), AT(l.p[0].at, t.v[2])), 1.f / 3.f), .002f, threads); }

    l = sound(m);
    { Tri *t = &AT(l.p[0].tris, 700); const V3 at = AT(l.p[0].at, t->v[0]); const uint32_t a = t->v[1]; t->v[1] = t->v[2]; t->v[2] = a; put(m, "a face turned over", &l, NULL, "turned", at, .05f, threads); }

    l = sound(m);
    box(m, &l.p[0], v3(.4f, 0.f, .2f), v3(.41f, .01f, .21f), 1, false, .3f);
    put(m, "a crumb", &l, NULL, "in_air", v3(.405f, .005f, .205f), .002f, threads);

    l = sound(m);
    box(m, &l.p[0], v3(-.02f, -.02f, .13f), v3(.02f, .02f, .17f), 1, false, .3f);
    put(m, "one let deep into the body", &l, NULL, NULL, none, 0.f, threads);

    l = sound(m);
    { V3 *p = &AT(l.p[0].at, 5 * 169 + 84); p->c[2] += .15f; put(m, "a spike", &l, NULL, "spike", *p, .001f, threads); }

    // Two walls on one foot, 0.4 mm between them.
    l = (Parts){0};
    { static const float ROUND[8][2] = {{-.1f, 0.f}, {.1f, 0.f}, {.1f, .3f}, {.0002f, .3f}, {.0002f, .1f}, {-.0002f, .1f}, {-.0002f, .3f}, {-.1f, .3f}};
      static const uint32_t CAP[6][3] = {{0, 1, 4}, {0, 4, 5}, {1, 2, 4}, {2, 3, 4}, {0, 5, 7}, {5, 6, 7}};
      Part p = {.name = "body"};
      for (int k = 0; k < 2; k++) for (int i = 0; i < 8; i++) point(m, &p, v3(ROUND[i][0], k ? .1f : -.1f, ROUND[i][1]), .5f + ROUND[i][0] + (k ? .25f : -.25f), ROUND[i][1]);
      for (uint32_t i = 0; i < 6; i++) { face(m, &p, CAP[i][0], CAP[i][1], CAP[i][2]); face(m, &p, 8 + CAP[i][0], 8 + CAP[i][2], 8 + CAP[i][1]); }
      for (uint32_t i = 0; i < 8; i++) { const uint32_t j = (i + 1) % 8; face(m, &p, i, i + 8, j); face(m, &p, j, i + 8, j + 8); }
      PUSH(m, l, p); }
    put(m, "a slot", &l, NULL, "slot", v3(0.f, 0.f, .2f), .1f, threads);

    l = sound(m);
    box(m, &l.p[0], v3(-.1f, -.1f, .2999f), v3(.1f, -.0995f, .4f), 6, false, .3f);
    put(m, "a thin wall", &l, NULL, "thin", v3(0.f, -.1f, .35f), .1f, threads);

    l = sound(m);
    for (size_t i = 0; i < l.p[0].tris.n; i++) { uint32_t *v = l.p[0].tris.p[i].v, a = v[1]; v[1] = v[2]; v[2] = a; }
    put(m, "all inside out", &l, NULL, "inside_out", none, 0.f, threads);

    // A hollow ball whose inner wall comes out on one side.
    l = (Parts){0};
    { Part p = {.name = "ball"};
      ball(m, &p, v3(0.f, 0.f, .3f), .3f);
      const size_t from = p.tris.n, first = p.at.n;
      ball(m, &p, v3(0.f, 0.f, .3f), .28f);
      for (size_t i = from; i < p.tris.n; i++) { uint32_t *v = p.tris.p[i].v, a = v[1]; v[1] = v[2]; v[2] = a; }
      PUSH(m, l, p);
      put(m, "a hollow ball", &l, NULL, NULL, none, 0.f, threads);
      for (size_t i = first; i < p.at.n; i++) if (p.at.p[i].c[0] > .24f) p.at.p[i].c[0] += .06f;
      l.p[0] = p;
      put(m, "a hollow ball whose inner wall comes out", &l, NULL, "through", v3(.33f, 0.f, .3f), .1f, threads); }

    // A pane that stands on the box by its node, and a rod through its middle.
    l = sound(m);
    { Part p = {.name = "pane", .more = ",\"alphaMode\":\"BLEND\",\"pbrMetallicRoughness\":{\"baseColorFactor\":[1,1,1,0.2]}"};
      box(m, &p, v3(-.1f, -.002f, .049f), v3(.1f, .002f, .25f), 4, false, .3f);
      PUSH(m, l, p);
      put(m, "a pane", &l, NULL, NULL, none, 0.f, threads);
      Part r = {.name = "rod"};
      box(m, &r, v3(-.005f, -.1f, .395f), v3(.005f, .1f, .405f), 1, false, .5f);
      PUSH(m, l, r);
      put(m, "a rod through a pane", &l, NULL, "glass", v3(0.f, 0.f, .4f), .01f, threads); 
      // A flame is seen through as well, and what it burns on stands in it: no pane.
      l.p[l.n - 2].more = ",\"alphaMode\":\"BLEND\",\"emissiveFactor\":[1,0.4,0.1],\"pbrMetallicRoughness\":{\"baseColorFactor\":[1,1,1,0.2]}";
      Told o = {0};
      const Bytes b = written(m, &l, NULL, false, NULL);
      told(m, &b, threads, &o);
      hold(!found(&o, "glass") && !found(&o, "glass_rim"), "a wick in a flame is told of as cutting glass"); }

    l = sound(m);
    for (int i = 0; i < 3; i++) box(m, &l.p[0], v3(i ? -.5f : .5f, i == 2 ? .4f : -.4f, i ? 0.f : .005f), v3(i ? -.45f : .55f, i == 2 ? .45f : -.35f, .1f), 1, false, .3f + .17f * (float)i);
    { Told o = {0}; const Bytes b = written(m, &l, NULL, false, NULL); told(m, &b, threads, &o); const ProbeFind *f = found(&o, "foot"); hold(f && fabsf(AT(f->at, 0).much - .005f) < 1e-4f, "a short leg is not told of"); }
    // One of four that goes 1 cm under what the others stand on, and none where they stand level.
    for (int low = 0; low < 2; low++) {
        l = sound(m);
        l.n = 0;
        Part p = {.name = "table"};
        box(m, &p, v3(-.5f, -.5f, .4f), v3(.5f, .5f, .5f), 1, false, .1f);
        for (int i = 0; i < 4; i++) {
            const float x = i & 1 ? .4f : -.5f, y = i & 2 ? .4f : -.5f;
            box(m, &p, v3(x, y, low && !i ? -.01f : 0.f), v3(x + .1f, y + .1f, .41f), 1, false, .2f + .15f * (float)i);
        }
        PUSH(m, l, p);
        Told o = {0};
        const Bytes b = written(m, &l, NULL, false, NULL);
        told(m, &b, threads, &o);
        const ProbeFind *f = found(&o, "foot");
        hold(low ? f && fabsf(AT(f->at, 0).much - .01f) < 1e-4f : !f, low ? "a foot under the floor is not told of" : "level feet are told of");
    }

    const Bytes right = bumps(m, 512, false, false), green = bumps(m, 512, true, false), both = bumps(m, 512, false, true);
    l = sound(m);
    { Told o = {0}; const Bytes b = written(m, &l, &right, false, NULL); hold(!told(m, &b, threads, &o) && AT(o.skins, 0).bends[0] < -.5, "normals the right way round are not seen as such"); printf("normals: %.2f\n", o.skins.p[0].bends[0]); }
    put(m, "normals with green down", &l, &green, "normal_green", none, 0.f, threads);
    { Part *p = &l.p[0]; for (size_t i = 3 * 169; i < p->uv.n; i++) p->uv.p[i].c[0] = 1.5f - p->uv.p[i].c[0]; }
    put(m, "normals wrong on mirrored pieces", &l, &both, "normal_mirrored", v3(0.f, .15f, .15f), .3f, threads);
    { const Bytes b = written(m, &l, &right, false, NULL); Told o = {0}; told(m, &b, threads, &o); hold(!found(&o, "normal_mirrored") && !found(&o, "normal_green"), "sound normals on mirrored pieces are told of"); }
    // A file whose tangents have the third way turned over wants green down: it is right by its own, on a turned bone as well, and is lit so.
    for (int k = 0; k < 8; k++) {
        const bool down = k & 1, over = k & 2, hung = k & 4;
        l = sound(m);
        l.p[0].tan = over ? -1 : 1;
        l.p[0].hung = hung;
        const Bytes b = written(m, &l, down ? &green : &right, false, NULL);
        Told o = {0};
        const char *why = told(m, &b, threads, &o);
        hold(!why, why ? why : "");
        if (why) continue;
        hold((found(&o, "normal_green") != NULL) == (down != over), F("tangents: green %s, the third way %s%s: told wrongly", down ? "down" : "up", over ? "turned over" : "as it is", hung ? ", on a bone" : ""));
        Rgba dot[4] = {{{10, 20, 255, 255}}, {{128, 200, 250, 255}}, {{0, 0, 0, 0}}, {{255, 255, 255, 9}}};
        const Picture of = {.wide = 2, .high = 2, .px = dot};
        MatLaid one = {.of = &of};
        LookReliefs mats = {0};
        PUSH(m, mats, &one);
        look_by_tangents(m, b.p, b.n, mats);
        const Picture *now = one.of;
        hold(over ? now != &of && now->px[0].c[1] == 235 && now->px[0].c[0] == 10 && now->px[0].c[2] == 255 && now->px[3].c[3] == 9 : now == &of, "a picture is not turned over by its file's tangents, or without need");
    }
    // What lies under another piece and comes out through it; and the same with a hand's breadth between; and a card of a coat of many,
    // whose root is in the skin.
    for (int k = 0; k < 4; k++) {
        l = (Parts){0};
        Part in = {.name = "skin"}, out = {.name = "coat"};
        ball(m, &in, v3(0.f, 0.f, .5f), .30f);
        ball(m, &out, v3(0.f, 0.f, .5f), .305f);
        for (size_t i = 0; i < in.at.n; i++) { V3 *q = &in.at.p[i]; if (q->c[0] > .27f) q->c[0] += k ? k == 2 ? .002f : .01f : 0.f; }
        if (k == 3) {
            in.more = ",\"alphaMode\":\"MASK\"";
            for (int q = 0; q < 120; q++) { const uint32_t n = (uint32_t)in.at.n; const V3 p = v3((float)(q % 12) * .01f, (float)(q / 12) * .01f, .9f); PUSH(m, in.at, p); PUSH(m, in.at, add(p, v3(.004f, 0.f, 0.f))); PUSH(m, in.at, add(p, v3(0.f, .004f, 0.f))); for (int v = 0; v < 3; v++) PUSH(m, in.uv, ((V2){{0.f, 0.f}})); PUSH(m, in.tris, ((Tri){{n, n + 1, n + 2}})); }
        }
        PUSH(m, l, in);
        for (size_t i = 0; i < out.at.n; i++) out.at.p[i].c[2] -= .25f;               // its node lifts it by as much
        PUSH(m, l, out);
        const Bytes b = written(m, &l, NULL, false, NULL);
        Told o = {0};
        const char *why = told(m, &b, threads, &o);
        hold(!why, why ? why : "");
        if (why) continue;
        probe_out(m, &o.f, &o.s, threads, &o.l);
        const ProbeFind *f = found(&o, "shows");
        hold((f != NULL) == (k == 1), k == 1 ? "what comes out through its coat is not told of" : "what lies under its coat is told to come out");
        if (f) { printf("shows: %s\n", f->message); hold(len(sub(AT(f->at, 0).at, v3(.31f, 0.f, .5f))) < .1f, "what comes out is told of at another place"); }
    }
    // A bow's limb that goes out of its closed grip, whose end is cut aslant and uneven, as meant; and a bump of it that comes out in the middle of the grip.
    for (int k = 0; k < 2; k++) {
        l = (Parts){0};
        for (int p = 0; p < 2; p++) {
            Part x = {.name = p ? "grip" : "limb"};
            const uint32_t round = p ? 15 : 13, long_ = p ? 4 : 59;
            const float half = p ? .06f : .3f, r = p ? .0143f : .011f;
            for (uint32_t i = 0; i <= long_ + 2; i++) for (uint32_t j = 0; j < round; j++) {
                const float a = (float)j * 6.2831853f / (float)round, q = (float)(i < 1 ? 0 : i > long_ + 1 ? long_ : i - 1) / (float)long_, y = (2.f * q - 1.f) * half;
                const float bump = !p && k && fabsf(y) < .011f && sinf(a) < -.7f ? .008f : 0.f, w = i < 1 || i > long_ + 1 ? 0.f : r + bump;
                PUSH(m, x.at, v3(w * cosf(a), y + (p && !k ? 1.5f * w * sinf(a) * (y < 0.f ? -1.f : 1.f) + (w > 0.f && (q < .1f || q > .9f) ? .008f * sinf(1.9f * (float)j) : 0.f) : 0.f), w * sinf(a) - (p ? .25f : 0.f)));      // its node lifts it by as much
                PUSH(m, x.uv, ((V2){{(float)j / (float)round, q}}));
                if (i == long_ + 2) continue;
                const uint32_t v = i * round + j, e = i * round + (j + 1) % round;
                if (i > 0) PUSH(m, x.tris, (Tri){{v, v + round, e}});
                if (i <= long_) PUSH(m, x.tris, (Tri){{e, v + round, e + round}});
            }
            PUSH(m, l, x);
        }
        const Bytes b = written(m, &l, NULL, false, NULL);
        Told o = {0};
        const char *why = told(m, &b, threads, &o);
        hold(!why, why ? why : "");
        if (why) continue;
        probe_out(m, &o.f, &o.s, threads, &o.l);
        if (found(&o, "shows")) printf("%s\n", found(&o, "shows")->message);
        hold((found(&o, "shows") != NULL) == (k == 1), k ? "a limb's bump that comes out of the grip is not told of" : "a limb that leaves its grip at the end is told to come out through it");
    }
    // A strap laid on a board that waves: well over it, sunk in at its crests, and a peg's depth down in it.
    for (int k = 0; k < 3; k++) {
        l = (Parts){0};
        for (int p = 0; p < 2; p++) {
            Part x = {.name = p ? "coat" : "strap"};
            enum { LONG = 120, WIDE = 12 };
            const float half = p ? .5f : .1f, up = p ? -.25f : k ? k > 1 ? -.02f : .0005f : .004f;          // its node lifts the board by as much
            for (uint32_t i = 0; i <= LONG; i++) for (uint32_t j = 0; j <= WIDE; j++) {
                const float a = (float)i / (float)LONG - .5f;
                PUSH(m, x.at, v3(a, half * (2.f * (float)j / (float)WIDE - 1.f), up + (p ? .002f * sinf(40.f * a) : 0.f)));
                PUSH(m, x.uv, ((V2){{(float)i / (float)LONG, (float)j / (float)WIDE}}));
                if (i == LONG || j == WIDE) continue;
                const uint32_t v = i * (WIDE + 1) + j, w = v + WIDE + 1;
                PUSH(m, x.tris, (Tri){{v, w, w + 1}});
                PUSH(m, x.tris, (Tri){{v, w + 1, v + 1}});
            }
            PUSH(m, l, x);
        }
        const Bytes b = written(m, &l, NULL, false, NULL);
        Told o = {0};
        const char *why = told(m, &b, threads, &o);
        hold(!why, why ? why : "");
        if (why) continue;
        probe_out(m, &o.f, &o.s, threads, &o.l);
        const ProbeFind *f = found(&o, "sunk");
        if (f) printf("sunk: %s\n", f->message);
        hold((f != NULL) == (k == 1), k == 1 ? "a strap that sank into its coat is not told of" : "a strap that lies on its coat, or a peg in its hole, is told to be sunk");
    }
    // A ridge of horn with its root in the skin all along, and not a strap that sank; and a beak's roof on its own flesh over a tongue, which is not under that tongue.
    for (int k = 0; k < 2; k++) {
        l = (Parts){0};
        for (int p = 0; p < 2; p++) {
            Part x = {.name = p ? "skin" : "horn"};
            enum { ACROSS = 44, MOST = 512 };
            V2 way[MOST];                                           // along x and up
            uint32_t n = 0;
#define TO(x0, z0, x1, z1, many) for (int i = 0; i < (many); i++) { const float u = (float)i / (float)(many); SPOT(way, n) = (V2){{(x0) + ((x1) - (x0)) * u, (z0) + ((z1) - (z0)) * u}}; n++; }
            if (!k && !p) { TO(-.007f, -.003f, .007f, -.003f, 7) TO(.007f, -.003f, 0.f, .004f, 7) TO(0.f, .004f, -.007f, -.003f, 8) }
            else if (!k) { TO(.3f, 0.f, -.3f, 0.f, 200) }
            else if (!p) { TO(.19f, .02f, -.19f, .02f, 190) TO(-.19f, .02f, -.19f, 0.f, 1) TO(-.19f, 0.f, .19f, 0.f, 190) TO(.19f, 0.f, .19f, .02f, 1) }
            else { TO(1.8f, .01f, -.22f, .01f, 60) TO(-.22f, .01f, -.22f, -.05f, 20) TO(-.22f, -.05f, .2f, -.05f, 200) TO(.2f, -.05f, .2f, -.06f, 5) TO(.2f, -.06f, -.2f, -.06f, 200) }
#undef TO
            const float wide = k ? p ? .025f : .022f : .5f;
            for (uint32_t i = 0; i < n; i++) for (uint32_t j = 0; j <= ACROSS; j++) {
                const float y = wide * (2.f * (float)j / (float)ACROSS - 1.f), at = way[i].c[0];
                const bool thick = k && p && i > 285 && at * at + y * y < 7e-5f;     // in its middle the tongue is as thick as is looked through
                PUSH(m, x.at, v3(at, y, way[i].c[1] - (thick ? .2f : 0.f) - (p ? .25f : 0.f)));        // its node lifts it by as much
                PUSH(m, x.uv, ((V2){{(float)i / (float)n, (float)j / (float)ACROSS}}));
                if ((p && i + 1 == n) || j == ACROSS) continue;
                const uint32_t v = i * (ACROSS + 1) + j, w = (i + 1) % n * (ACROSS + 1) + j;
                PUSH(m, x.tris, k && p ? ((Tri){{v, w + 1, v + 1}}) : ((Tri){{v, v + 1, w + 1}}));
                PUSH(m, x.tris, k && p ? ((Tri){{v, w, w + 1}}) : ((Tri){{v, w + 1, w}}));
            }
            // The beak is shut at its sides.
            for (uint32_t i = 0; k && !p && i < 190; i++) for (uint32_t q = 0; q < 2; q++) {
                const uint32_t e = q * ACROSS, u = i * (ACROSS + 1) + e, v = (i + 1) * (ACROSS + 1) + e, w = (380 - i) * (ACROSS + 1) + e, z = (381 - i) * (ACROSS + 1) + e;
                PUSH(m, x.tris, q ? ((Tri){{u, w, v}}) : ((Tri){{u, v, w}}));
                PUSH(m, x.tris, q ? ((Tri){{u, z, w}}) : ((Tri){{u, w, z}}));
            }
            PUSH(m, l, x);
        }
        const Bytes b = written(m, &l, NULL, false, NULL);
        Told o = {0};
        const char *why = told(m, &b, threads, &o);
        hold(!why, why ? why : "");
        if (why) continue;
        probe_out(m, &o.f, &o.s, threads, &o.l);
        const ProbeFind *f = found(&o, k ? "shows" : "sunk");
        hold(!f, f ? F("%s: %s", k ? "a beak's roof over a tongue" : "the root of a ridge of horn", f->message) : "");
    }
    // A sleeve let into an armhole, one of its folds out of it beside the seam; and a lining that reaches as far in as the coat does, out of it there too.
    for (int k = 0; k < 2; k++) {
        l = (Parts){0};
        for (int p = 0; p < 2; p++) {
            Part x = {.name = p ? "coat" : "sleeve"};
            enum { ROUND = 96, LONG = 80 };
            const float from = p ? 0.f : k ? .02f : .48f, to = p ? .5f : 1.f;
            for (uint32_t i = 0; i < ROUND; i++) for (uint32_t j = 0; j <= LONG; j++) {
                const float a = (float)i * 6.2831853f / (float)ROUND, z = from + (to - from) * (float)j / (float)LONG, fold = !p && fabsf(z - .49f) < .008f && a > 1.f && a < 1.3f ? .008f : 0.f;
                PUSH(m, x.at, v3(((p ? .105f : .1f) + fold) * cosf(a), ((p ? .105f : .1f) + fold) * sinf(a), p ? z - .25f : z));      // its node lifts it by as much
                PUSH(m, x.uv, ((V2){{(float)i / (float)ROUND, (float)j / (float)LONG}}));
                if (j == LONG) continue;
                const uint32_t v = i * (LONG + 1) + j, w = (i + 1) % ROUND * (LONG + 1) + j;
                PUSH(m, x.tris, (Tri){{v, w, w + 1}});
                PUSH(m, x.tris, (Tri){{v, w + 1, v + 1}});
            }
            PUSH(m, l, x);
        }
        const Bytes b = written(m, &l, NULL, false, NULL);
        Told o = {0};
        const char *why = told(m, &b, threads, &o);
        hold(!why, why ? why : "");
        if (why) continue;
        probe_out(m, &o.f, &o.s, threads, &o.l);
        if (found(&o, "shows")) printf("%s\n", found(&o, "shows")->message);
        hold((found(&o, "shows") != NULL) == (k == 1), k ? "a lining that comes out of its coat is not told of" : "a sleeve sewn into its armhole is told to come out");
    }
    l = sound(m);
    for (size_t i = 0; i < 169; i++) { l.p[0].uv.p[i].c[0] = l.p[0].uv.p[i].c[0] * .2f; l.p[0].uv.p[i + 169].c[0] -= 1.f / 6.f; }
    const Bytes spots = picture_of(m, 512, true);
    put(m, "a side pressed together", &l, &spots, "uv_stretch", v3(-.2f, 0.f, .15f), .2f, threads);
    put(m, "two sides on one place", &l, &right, "uv_overlap", none, 0.f, threads);

    // Two balls, the one a centimetre larger all round.
    { Parts x = {0}, y = {0}; Part p = {.name = "a"}, q = {.name = "b"}; ball(m, &p, v3(0.f, 0.f, .5f), .3f); ball(m, &q, v3(0.f, 0.f, .5f), .31f); PUSH(m, x, p); PUSH(m, y, q);
      const Bytes a = written(m, &x, NULL, false, NULL), b = written(m, &y, NULL, false, NULL);
      Told o = {0}, u = {0}; hold(!told(m, &a, threads, &o) && !told(m, &b, threads, &u), "a ball is not read");
      const ProbeBeside g = probe_beside(m, &o.s, &u.s, threads), self = probe_beside(m, &o.s, &o.s, threads);
      printf("beside: %.3f mm, itself %.4f mm\n", g.both * 1e3, self.both * 1e3);
      hold(fabs(g.both - .01) < 2e-4 && fabs(g.mine.worst - .01) < 3e-4, "two balls 10 mm apart are not 10 mm apart"); hold(self.both < 1e-6, "a ball is apart from itself");
      for (size_t i = 0; i < 1225; i++) if (q.at.p[i].c[0] > .25f) q.at.p[i].c[0] += .05f;
      y.n = 0; PUSH(m, y, q); const Bytes c = written(m, &y, NULL, false, NULL); told(m, &c, threads, &u);
      const ProbeBeside h = probe_beside(m, &u.s, &o.s, threads); hold(h.mine.at.n && len(sub(h.mine.at.p[0].at, v3(.34f, 0.f, .5f))) < .12f && !strcmp(h.mine.at.p[0].also, "too far out"), "a bulge is not where it was put"); }

    // The same in pieces, as a .gltf.
    l = sound(m);
    { Bytes bin = {0}, all = {0}, twice = {0}; const Bytes t = written(m, &l, NULL, true, &bin); Told o = {0};
      const char *why = probe_pack(m, t.p, t.n, (ProbeFrom){&bin, beside_}, &all); hold(!why, why ? why : ""); hold(!why && !told(m, &all, threads, &o) && o.f.tris.n == 1728, "a .gltf is not what it was");
      const char *up = "{\"buffers\":[{\"uri\":\"../a%20b.bin\"}]}", *at = "{\"buffers\":[{\"uri\":\"%2e%2e/a\"}]}", *in = "{\"buffers\":[{\"uri\":\"data:x;base64,AAEC\"}]}";
      hold(probe_pack(m, (const uint8_t *)up, strlen(up), (ProbeFrom){&bin, beside_}, &twice) && probe_pack(m, (const uint8_t *)at, strlen(at), (ProbeFrom){&bin, beside_}, &twice), "a file outside its folder is read");
      hold(!probe_pack(m, (const uint8_t *)in, strlen(in), (ProbeFrom){NULL, NULL}, &twice) && twice.n && twice.p[twice.n - 2] == 2, "data: is not read"); }
    mem_close(m);
}
static bool loud(const Told *o, const char *check) { for (size_t i = 0; i < o->l.n; i++) if (!o->l.p[i].quiet && !strcmp(o->l.p[i].check, check)) return true; return false; }
/// Cards cut out of a picture, each `cols` by `rows` pieces and drawn out five to one: hair is laid so in long strips, and in broad ones it is a fault.
static void drawn_out(Mem *m, unsigned threads) {
    for (int k = 0; k < 2; k++) {
        const uint32_t cols = k ? 9 : 4, rows = k ? 9 : 14;
        Parts l = {0};
        Part p = {.name = "hair", .more = ",\"alphaMode\":\"MASK\",\"doubleSided\":true,\"pbrMetallicRoughness\":{\"baseColorTexture\":{\"index\":0}}"};
        for (uint32_t i = 0; i < 144; i++) {
            const float x = (float)(i % 12), y = (float)(i / 12);
            const uint32_t from = (uint32_t)p.at.n, wide = cols + 1;
            for (uint32_t r = 0; r <= rows; r++) for (uint32_t c = 0; c <= cols; c++) { const float u = (float)c / (float)cols, v = (float)r / (float)rows; point(m, &p, v3(.05f * x + .04f * u, .05f * y, .2f * v), (x + .9f * u) / 12.f, (y + .9f * v) / 12.f); }
            for (uint32_t r = 0; r < rows; r++) for (uint32_t c = 0; c < cols; c++) { const uint32_t a = from + r * wide + c; face(m, &p, a, a + 1, a + 1 + wide); face(m, &p, a, a + 1 + wide, a + wide); }
        }
        PUSH(m, l, p);
        const Bytes picture = bumps(m, 1024, false, false), b = written(m, &l, &picture, false, NULL);
        Told o = {0};
        hold(!told(m, &b, threads, &o), "cards are not read");
        hold(found(&o, "uv_stretch") && loud(&o, "uv_stretch") == (k == 1), k ? "broad cards drawn out are not told" : "strips of hair drawn out are told");
    }
}
/// A lock of fur that runs out in one point far off: cut out by its picture nobody sees that point, and of solid stuff it is a spike.
static void runs_out(Mem *m, unsigned threads) {
    for (int k = 0; k < 2; k++) {
        enum { WIDE = 9, LONG = 20 };
        Parts l = {0};
        Part p = {.name = "fur", .more = k ? ",\"doubleSided\":true" : ",\"alphaMode\":\"MASK\",\"doubleSided\":true"};
        for (uint32_t r = 0; r < LONG; r++) for (uint32_t c = 0; c < WIDE; c++) point(m, &p, v3(.01f * (float)c, 0.f, .01f * (float)r), (float)c / 9.f, .5f * (float)r / 20.f);
        for (uint32_t r = 0; r + 1 < LONG; r++) for (uint32_t c = 0; c + 1 < WIDE; c++) { const uint32_t a = r * WIDE + c; face(m, &p, a, a + 1, a + 1 + WIDE); face(m, &p, a, a + 1 + WIDE, a + WIDE); }
        const uint32_t end = point(m, &p, v3(.04f, 0.f, .45f), .5f, 1.f), last = (LONG - 1) * WIDE;
        for (uint32_t c = 0; c + 1 < WIDE; c++) face(m, &p, last + c, last + c + 1, end);
        PUSH(m, l, p);
        const Bytes b = written(m, &l, NULL, false, NULL);
        Told o = {0};
        hold(!told(m, &b, threads, &o), "a lock is not read");
        hold(loud(&o, "spike") == (k == 1), k ? "a spike of solid stuff is not told" : "a lock's own end is told as a spike");
    }
}
/// What a maker plainly meant is no fault: nothing of it is told but to who asks (c/cloud/78.md). Each beside the same where it is one.
static void meant(unsigned threads) {
    Mem own, *m = &own;
    mem_open(m);
    drawn_out(m, threads);
    runs_out(m, threads);
    // A leaf, a card of cloth, drawn from both sides and from one; and one that lies on a wall, where nobody gets behind it.
    for (int k = 0; k < 3; k++) {
        Parts l = {0};
        Part p = {.name = "leaf", .more = k == 1 ? ",\"doubleSided\":true" : ""};
        const uint32_t a = point(m, &p, v3(-.2f, 0.f, .1f), 0.f, 0.f);
        point(m, &p, v3(.2f, 0.f, .1f), .4f, 0.f); point(m, &p, v3(.2f, 0.f, .5f), .4f, .4f); point(m, &p, v3(-.2f, 0.f, .5f), 0.f, .4f);
        face(m, &p, a, a + 1, a + 2); face(m, &p, a, a + 2, a + 3);
        if (k == 2) box(m, &p, v3(-.5f, .001f, 0.f), v3(.5f, .1f, .6f), 4, false, .5f);
        PUSH(m, l, p);
        const Bytes b = written(m, &l, NULL, false, NULL);
        Told o = {0};
        hold(!told(m, &b, threads, &o), "a leaf is not read");
        hold(loud(&o, "one_sided") == !k && !loud(&o, "hole"), k == 1 ? "a leaf seen from both sides is told of" : k ? "a card on a wall is told of" : "a leaf drawn from one side only is not told of");
    }
    // A box without its bottom: on the ground, a hand over it, and with its open side up.
    for (int k = 0; k < 3; k++) {
        Parts l = {0};
        Part p = {.name = "lid"};
        const float at = k == 1 ? .02f : 0.f;
        box(m, &p, v3(-.2f, -.15f, at), v3(.2f, .15f, at + .3f), 6, true, .02f);
        if (k < 2) for (size_t i = 0; i < p.at.n; i++) { p.at.p[i].c[2] = 2.f * at + .3f - p.at.p[i].c[2]; p.at.p[i].c[0] = -p.at.p[i].c[0]; }
        if (k == 1) box(m, &p, v3(-.1f, -.1f, 0.f), v3(.1f, .1f, .1f), 2, false, .4f);
        PUSH(m, l, p);
        const Bytes b = written(m, &l, NULL, false, NULL);
        Told o = {0};
        hold(!told(m, &b, threads, &o), "a lid is not read");
        hold(loud(&o, "hole") == (k == 2) && !loud(&o, "inside_out"), k == 2 ? "an open box is not told of" : "what is open below is told of");
        hold(!loud(&o, "in_air"), "a lid, as high as a gown is for its width, is taken for a ground that stands over the floor");
    }
    // The ground a post stands on, open below: its rim on the floor, two centimetres over it, and on ground that lies lower at one end; and a ring, the seam of a hem, where that stood too high.
    for (int k = 0; k < 4; k++) {
        Parts l = {0};
        Part p = {.name = "ground"};
        enum { N = 12 };
        for (int i = 0; i <= N; i++) for (int j = 0; j <= N; j++) {
            const float x = (float)i / (float)N, y = (float)j / (float)N;
            point(m, &p, v3(x - .5f, y - .5f, .4f * x * (1.f - x) * y * (1.f - y) * 4.f + (k & 1 ? .02f : k ? .15f * x : 0.f)), x * .5f, y * .5f);
        }
        for (uint32_t i = 0; i < N; i++) for (uint32_t j = 0; j < N; j++) { const uint32_t v = i * (N + 1) + j; if (k == 3 && i && i < N - 1 && j && j < N - 1) continue; face(m, &p, v, v + N + 1, v + N + 2); face(m, &p, v, v + N + 2, v + 1); }
        box(m, &p, v3(-.05f, -.05f, 0.f), v3(.05f, .05f, .8f), 2, false, .7f);
        PUSH(m, l, p);
        const Bytes b = written(m, &l, NULL, false, NULL);
        Told o = {0};
        hold(!told(m, &b, threads, &o), "a ground is not read");
        hold(loud(&o, "in_air") == (k == 1), k == 1 ? "a ground whose rim stands 2 cm over the floor is not told of" : "a ground is told to stand over the floor");
    }
    // A bit of plaster left in the air beside its wall, over a floor; the same as a stuff of its own, a fly that may well be there; lying on the floor; and shut in by a cupboard.
    for (int k = 0; k < 4; k++) {
        Parts l = {0};
        Part wall = {.name = "wall"}, fly = {.name = "fly"};
        box(m, &wall, v3(-.5f, 0.f, .101f), v3(.5f, .1f, 1.f), 6, false, .02f);
        box(m, &wall, v3(-.5f, -.5f, 0.f), v3(.5f, .1f, .1f), 6, false, .02f);
        const V3 at = v3(.1f, -.02f, k == 2 ? .1f : .5f);
        // A cupboard without a back, against the wall; the second part of a file stands 25 cm higher (written()).
        for (int b = 0; k == 3 && b < 5; b++) {
            static const float L[5][6] = {{0.f, -.1f, .4f, .2f, -.08f, .6f}, {.001f, -.09f, .401f, .02f, .01f, .599f}, {.18f, -.09f, .401f, .199f, .01f, .599f}, {.01f, -.091f, .402f, .19f, .011f, .42f}, {.01f, -.091f, .58f, .19f, .011f, .598f}};
            box(m, &fly, v3(L[b][0], L[b][1], L[b][2] - .25f), v3(L[b][3], L[b][4], L[b][5] - .25f), 2, false, .9f);
        }
        box(m, k == 1 ? &fly : &wall, at, add(at, v3(.008f, .008f, .008f)), 1, false, .9f);
        PUSH(m, l, wall);
        if (k & 1) PUSH(m, l, fly);
        const Bytes b = written(m, &l, NULL, false, NULL);
        Told o = {0};
        hold(!told(m, &b, threads, &o) && o.s.pieces.n == (k == 3 ? 8 : 3), "a wall, its floor and a bit are not read as three pieces");
        hold(loud(&o, "in_air") == !k, k ? "a fly, a bit on the floor or one shut in a cupboard is told to hang in the air" : "a bit left in the air beside its wall is not told of");
    }
    // One UV layout, a side of it pressed together and a side with no place at all, on soft swatches, on something painted, and on wood whose grain runs the long way of its pixels.
    for (int k = 0; k < 3; k++) {
        const Bytes pic = picture_of(m, 512, k);
        Parts l = sound(m);
        l.p[0].more = "";
        for (size_t i = 0; i < 169; i++) { l.p[0].uv.p[i].c[0] *= .2f; l.p[0].uv.p[i + 169] = (V2){{.5f, .5f}}; }
        const Bytes b = written(m, &l, &pic, false, NULL);
        Told o = {0};
        hold(!told(m, &b, threads, &o), "a painted box is not read");
        hold(found(&o, "uv_stretch") && found(&o, "uv_lost"), "UVs without a place are not known");
        hold(loud(&o, "uv_stretch") == (k == 1) && (k == 2 || loud(&o, "uv_lost") == (k == 1)), k == 2 ? "wood that is the finer across its grain is told of" : k ? "what is painted and stretched is not told of" : "a box coloured from soft swatches is told of");
        if (k == 2) continue;
        l = sound(m);
        for (size_t i = 0; i < 2 * 169; i++) for (int c = 0; c < 2; c++) l.p[0].uv.p[i].c[c] *= .25f;
        const Bytes coarse = written(m, &l, &pic, false, NULL);
        o = (Told){0};
        hold(!told(m, &coarse, threads, &o) && found(&o, "texels_uneven"), "a side with few pixels is not known");
        hold(loud(&o, "texels_uneven") == (k == 1), k ? "a painted side with few pixels is not told of" : "a swatch with few pixels is told of");
    }
    mem_close(m);
}
/// What the second reader found (28 Dec 2026).
static void again(unsigned threads) {
    Mem own, *m = &own;
    const V3 none = v3(0.f, 0.f, 0.f);
    Told o = {0};
    mem_open(m);
    // A ring that stands on the ground, open above and below: its upper rim is a hole whichever of the two comes first in the file.
    for (int up = 0; up < 2; up++) {
        Parts l = {0};
        Part p = {.name = "ring"};
        for (int k = 0; k < 2; k++) for (int i = 0; i < 32; i++) { const float a = 6.2831853f * (float)i / 32.f; point(m, &p, v3(.2f * cosf(a), .2f * sinf(a), k == up ? 0.f : .1f), (float)i / 32.f, (float)k * .1f); }
        for (uint32_t i = 0; i < 32; i++) { const uint32_t j = (i + 1) % 32, a = up ? 32 + i : i, b = up ? 32 + j : j, c = up ? i : 32 + i, d = up ? j : 32 + j; face(m, &p, a, b, d); face(m, &p, a, d, c); }
        PUSH(m, l, p);
        put(m, up ? "a ring, its upper rim first" : "a ring, its lower rim first", &l, NULL, "hole", v3(0.f, 0.f, .1f), .01f, threads);
    }
    // A bell open below, a hole in its side, and three bosses whose feet stand open on it: the hole comes first, the feet are no holes. Without the hole nothing is wrong.
    for (int k = 0; k < 2; k++) {
        enum { ROUND = 48, HIGH = 16 };
        Parts l = {0};
        Part p = {.name = "bell"};
        for (int j = 0; j <= HIGH; j++) for (int i = 0; i < ROUND; i++) {
            const float a = 6.2831853f * (float)i / (float)ROUND, b = .02f + (float)j / (float)HIGH * 1.9f;
            point(m, &p, v3(.2f * sinf(b) * cosf(a), .2f * sinf(b) * sinf(a), .3f + .2f * cosf(b)), (float)i / (float)ROUND, (float)j / (float)HIGH);
        }
        for (uint32_t j = 0; j < HIGH; j++) for (uint32_t i = 0; i < ROUND; i++) {
            const uint32_t q = j * ROUND, r = q + ROUND, n = (i + 1) % ROUND;
            if (!k && j > 6 && j < 9 && i > 10 && i < 14) continue;
            face(m, &p, q + i, r + i, r + n); face(m, &p, q + i, r + n, q + n);
        }
        point(m, &p, v3(0.f, 0.f, .5f), .5f, .5f);
        for (uint32_t i = 0; i < ROUND; i++) face(m, &p, (HIGH + 1) * ROUND, i, (i + 1) % ROUND);
        for (int b = 0; b < 3; b++) {
            const float a = 3.f + (float)b;
            const V3 out = v3(cosf(a), sinf(a), 0.f), side = v3(-sinf(a), cosf(a), 0.f), mid = add(v3(0.f, 0.f, .3f), mul(out, .2f));
            const uint32_t first = (uint32_t)p.at.n;
            for (int i = 0; i < 12; i++) { const float c = 6.2831853f * (float)i / 12.f; point(m, &p, add(mid, add(mul(side, .01f * cosf(c)), v3(0.f, 0.f, .01f * sinf(c)))), .1f, .1f); }
            point(m, &p, add(mid, mul(out, .02f)), .1f, .1f);
            for (uint32_t i = 0; i < 12; i++) face(m, &p, first + i, first + (i + 1) % 12, first + 12);
        }
        // Its clapper hangs lower: a rim that lies on the ground is told of nowhere.
        ball(m, &p, v3(0.f, 0.f, .1f), .05f);
        PUSH(m, l, p);
        const Bytes f = written(m, &l, NULL, false, NULL);
        Told t = {0};
        const char *no = told(m, &f, threads, &t);
        const ProbeFind *h = no ? NULL : found(&t, "hole");
        printf("a bell%s: %s\n", k ? "" : " with a hole", h ? h->message : "nothing");
        hold(h && h->quiet == (k == 1) && strstr(h->message, "3 small parts") == NULL ? !k : k == 1, "what is a bell's own is told as a hole of it");
        if (h && !k) hold(h->at.n == 1 && h->at.p[0].at.c[0] < .1f && h->at.p[0].at.c[1] > .1f, "the hole is not its place");
        if (h && k) hold(strstr(h->message, "own open end below") != NULL, "a bell's own open end is not said to be so");
    }
    // One hollow ball among thousands of rivets: its inner wall is right as it is.
    { Parts l = {0}; Part p = {.name = "a"};
      ball(m, &p, v3(0.f, 0.f, .3f), .3f);
      const size_t from = p.tris.n;
      ball(m, &p, v3(0.f, 0.f, .3f), .28f);
      for (size_t i = from; i < p.tris.n; i++) { uint32_t *v = p.tris.p[i].v, a = v[1]; v[1] = v[2]; v[2] = a; }
      for (int i = 0; i < 5200; i++) { const V3 at = v3(.4f + (float)(i % 80) * .02f, (float)(i / 80) * .02f, 0.f); box(m, &p, at, add(at, v3(.005f, .005f, .005f)), 1, false, .1f); }
      PUSH(m, l, p);
      const Bytes b = written(m, &l, NULL, false, NULL);
      told(m, &b, threads, &o);
      hold(o.s.pieces.n == 5202 && !found(&o, "inside_out"), "the inner wall of a hollow ball is told of as inside out when there are thousands of pieces"); }
    // The largest piece by itself, 1 cm from two that are more together.
    { Parts l = {0}; Part p = {.name = "a"};
      box(m, &p, v3(0.f, 0.f, .1f), v3(.3f, .3f, .4f), 4, false, .02f);
      box(m, &p, v3(.31f, 0.f, 0.f), v3(.59f, .28f, .28f), 4, false, .2f);
      box(m, &p, v3(.5901f, 0.f, 0.f), v3(.87f, .28f, .28f), 4, false, .4f);
      PUSH(m, l, p);
      const Bytes b = written(m, &l, NULL, false, NULL);
      told(m, &b, threads, &o);
      const ProbeFind *f = found(&o, "in_air");
      printf("the largest in the air: %s\n", f ? f->message : "nothing");
      hold(f && fabsf(AT(f->at, 0).much - .01f) < 1e-4f, "how far the largest piece hangs from the others is not so");
      hold(f && !strstr(f->fix, "crumb"), "a piece as large as the rest is no crumb to be taken out"); }
    // Laid again and again there are no pieces to be mirrored: green down is all that is wrong.
    { Parts l = sound(m);
      const Bytes green = bumps(m, 512, true, false);
      for (size_t i = 0; i < l.p[0].uv.n; i++) { V2 *u = &l.p[0].uv.p[i]; *u = (V2){{-3.f * u->c[0], 3.f * u->c[1]}}; }
      put(m, "green down, tiled, mirrored", &l, &green, "normal_green", none, 0.f, threads); }
    // A picture begins again past its edge: all of it one further is the same.
    { Parts l = sound(m);
      const Bytes right = bumps(m, 512, false, false);
      Bytes b = written(m, &l, &right, false, NULL);
      told(m, &b, threads, &o);
      const double used = AT(o.skins, 0).used;
      for (size_t i = 0; i < l.p[0].uv.n; i++) { l.p[0].uv.p[i].c[0] += 1.f; l.p[0].uv.p[i].c[1] -= 2.f; }
      b = written(m, &l, &right, false, NULL);
      told(m, &b, threads, &o);
      hold(!found(&o, "uv_outside") && fabs(AT(o.skins, 0).used - used) < .01, "UVs that all lie one picture further are told of as outside"); }
    // Bricks that each show all of one picture.
    { Parts l = {0}; Part p = {.name = "wall"};
      for (uint32_t i = 0; i < 4000; i++) {
          const float x = (float)(i % 80) * .1f, z = (float)(i / 80) * .1f;
          const uint32_t q = point(m, &p, v3(x, 0.f, z), 0.f, 1.f);
          point(m, &p, v3(x + .1f, 0.f, z), 1.f, 1.f); point(m, &p, v3(x + .1f, 0.f, z + .1f), 1.f, 0.f); point(m, &p, v3(x, 0.f, z + .1f), 0.f, 0.f);
          face(m, &p, q, q + 1, q + 2); face(m, &p, q, q + 2, q + 3);
      }
      PUSH(m, l, p);
      const Bytes b = written(m, &l, NULL, false, NULL);
      told(m, &b, threads, &o);
      hold(AT(o.skins, 0).used > .95 && found(&o, "uv_overlap"), "bricks on one picture are not seen to be so"); }
    // A small file whose nodes all hang on one skin of many bones.
    { const char *joints = "0", *t;
      Bytes nodes = {0}, all = {0}, out = {0};
      for (int i = 1; i < 3000; i++) bytes_put(m, &nodes, ",0", 2);
      joints = F("0%.*s", (int)nodes.n, (const char *)nodes.p);
      for (int i = 0; i < 3000; i++) { const char *n = i ? ",{\"mesh\":0,\"skin\":0}" : "{\"mesh\":0,\"skin\":0}"; bytes_put(m, &all, n, strlen(n)); }
      t = F("{\"asset\":{\"version\":\"2.0\"},\"nodes\":[%.*s],\"meshes\":[{\"primitives\":[]}],\"skins\":[{\"joints\":[%s]}]}", (int)all.n, (const char *)all.p, joints);
      const uint32_t head[] = {0x46546C67, 2, (uint32_t)(20 + strlen(t)), (uint32_t)strlen(t), 0x4E4F534A};
      bytes_put(m, &out, head, sizeof head); bytes_put(m, &out, t, strlen(t));
      ProbeFile f;
      const size_t before = mem_held(m);
      const char *why = probe_read(m, out.p, out.n, &f);
      printf("many bones: %s\n", why ? why : "read");
      hold(why && mem_held(m) - before < (size_t)700 << 20, "a file of 100 KB takes a gigabyte"); }
    mem_close(m);
}
// ---- made elsewhere
static const char *read_odd(Mem *m, Bytes *b, ProbeFile *f) {
    const char *why = probe_plain(m, b, false);
    if (!why) why = probe_gloss(m, b);
    return why ? why : probe_read(m, b->p, b->n, f);
}
/// The box with places on the picture and one material: `more` of its attributes, `mats` and what goes with them.
static const char *painted(Mem *m, Odd *o, const char *more, const char *rest, ProbeFile *f) {
    static const float UV[8][2] = {{0.f, 0.f}, {.25f, 0.f}, {0.f, .5f}, {.25f, .5f}, {.5f, 0.f}, {.75f, 0.f}, {.5f, .5f}, {.75f, .5f}}, TWO[8][2] = {{1.f, 1.f}, {.5f, 1.f}, {1.f, .5f}, {.5f, .5f}, {.25f, 1.f}, {0.f, 1.f}, {.25f, .5f}, {0.f, .5f}};
    odd_box(o);
    odd_put(o, UV, sizeof UV, 5126, "VEC2", 8);
    odd_put(o, TWO, sizeof TWO, 5126, "VEC2", 8);
    Bytes b = odd_done(o, F("\"scenes\":[{\"nodes\":[0]}],\"nodes\":[{\"mesh\":0}],\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0,\"TEXCOORD_0\":2,\"TEXCOORD_1\":3%s},\"indices\":1,\"material\":0}]}],%s", more, rest));
    return read_odd(m, &b, f);
}
static Odd bare_(Mem *m) { return (Odd){.m = m, .views = "", .acc = ""}; }
static Bytes one_color(Mem *m, uint32_t w, const uint8_t by[4]) {
    Bytes px = {0}, out = {0};
    Wrong no = {{0}};
    for (size_t i = 0; i < (size_t)w * w * 4; i++) PUSH(m, px, by[i % 4]);
    const PngAsk ask = {.wide = w, .high = w, .kind = PNG_RGBA, .bits = 8};
    if (!png_write(m, &ask, px.p, px.n, &out, &no)) give_up("a picture that cannot be written");
    return out;
}
#define COLOR "\"materials\":[{\"name\":\"skin\",\"pbrMetallicRoughness\":{\"baseColorTexture\":{\"index\":0%s}}%s}],\"textures\":[{%s}],\"images\":[%s]"
static void odd(void) {
    for (size_t i = 0; i < ODD_MANY; i++) {
        Mem own, *m = &own;
        mem_open(m);
        OddWant want;
        ProbeFile f;
        Bytes b = odd_file(m, i, &want);
        const char *why = read_odd(m, &b, &f);
        if (why) { printf("%s: refused, %s\n", want.name, why); hold(want.why && strstr(why, want.why), F("%s: refused, %s", want.name, why)); }
        else { const OddWant is = odd_seen(f.at.p, f.tris.p, f.tris.n); printf("%s: %s\n", want.name, odd_said(m, &is)); hold(!want.why && odd_same(&is, &want), F("%s: %s; not %s", want.name, odd_said(m, &is), want.why ? "refused" : odd_said(m, &want))); }
        mem_close(m);
    }
    Mem own, *m = &own;
    mem_open(m);
    static const uint8_t RED[4] = {200, 30, 20, 255};
    const Bytes red = one_color(m, 64, RED);
    ProbeFile f;
    Odd o;
    const char *why;
    // A picture that is named and is not there is told of, not taken as none.
    { o = bare_(m);
      why = painted(m, &o, "", F(COLOR, "", "", "\"source\":3", ""), &f);
      hold(!why && AT(f.mats, 0).tex[PROBE_COLOR].image != PROBE_NONE && AT(f.images, AT(f.mats, 0).tex[PROBE_COLOR].image).why, "a material that names a picture the file does not have is read as one without");
      Told t = {.f = f}; if (!why) { t.s = probe_form(m, &f, 2, &t.l); t.skins = probe_skin(m, &f, &t.s, 2, &t.l); }
      const ProbeFind *l = found(&t, "picture"); printf("a picture that is not there: %s\n", l ? l->message : "nothing"); hold(l != NULL, "nothing is said of a picture that is not there"); }
    { o = bare_(m);
      why = painted(m, &o, "", F(COLOR, "", "", "\"source\":0", "{\"uri\":\"skin.png\"}"), &f);
      const char *is = why ? why : AT(f.images, 0).why;
      printf("a picture that is not beside it: %s\n", is ? is : "nothing");
      hold(!why && is && strstr(is, "skin.png"), "nothing is said of a picture that is not beside its file"); }
    // Pictures packed for a graphics card are taken as they lie (c/small reads them), and a PNG beside one before it; DDS is read by nobody here.
    { static const uint8_t KTX[16] = "\253KTX 20\273\r\n\032\n\0\0\0"; o = bare_(m); const size_t v = odd_view(&o, KTX, sizeof KTX, "");
      why = painted(m, &o, "", F(COLOR, "", "", "\"extensions\":{\"KHR_texture_basisu\":{\"source\":0}}", F("{\"mimeType\":\"image/ktx2\",\"bufferView\":%zu}", v)), &f);
      printf("KTX2: %s\n", why ? why : "read"); hold(!why && AT(f.images, AT(f.mats, 0).tex[PROBE_COLOR].image).n == sizeof KTX, "a KTX2 picture is not taken");
      static const uint8_t DDS[16] = "DDS "; o = bare_(m); const size_t d = odd_view(&o, DDS, sizeof DDS, "");
      why = painted(m, &o, "", F(COLOR, "", "", "\"source\":0", F("{\"bufferView\":%zu}", d)), &f); hold(why && strstr(why, "DDS"), "DDS pictures are not refused");
      o = bare_(m); const size_t a = odd_view(&o, KTX, sizeof KTX, ""), b = odd_view(&o, red.p, red.n, "");
      why = painted(m, &o, "", F(COLOR, "", "", "\"source\":1,\"extensions\":{\"KHR_texture_basisu\":{\"source\":0}}", F("{\"mimeType\":\"image/ktx2\",\"bufferView\":%zu},{\"mimeType\":\"image/png\",\"bufferView\":%zu}", a, b)), &f);
      hold(!why && AT(f.images, AT(f.mats, 0).tex[PROBE_COLOR].image).n == red.n, "a PNG beside a KTX2 is not taken"); }
    // The second set of UVs, moved, made smaller and turned; and a picture on the other set, which is left out and told of.
    { o = bare_(m); const size_t v = odd_view(&o, red.p, red.n, "");
      why = painted(m, &o, "", F(COLOR, ",\"extensions\":{\"KHR_texture_transform\":{\"texCoord\":1,\"offset\":[0.5,0.25],\"scale\":[2,3],\"rotation\":0.5}}", ",\"occlusionTexture\":{\"index\":0}", "\"source\":0", F("{\"mimeType\":\"image/png\",\"bufferView\":%zu}", v)), &f);
      const ProbeTex *t = &AT(f.mats, 0).tex[PROBE_COLOR];
      hold(!why && !t->set && t->by[0] == .5 && t->by[1] == .25 && t->size[0] == 2. && t->size[1] == 3. && t->turn == .5, "how a picture is laid is lost");
      hold(!why && AT(f.uv, 0).c[0] == 1.f && AT(f.uv, 0).c[1] == 1.f, "the first set of UVs is taken for the second");
      hold(!why && AT(f.mats, 0).tex[PROBE_DARK].image == PROBE_NONE && f.left.n == 1, "a picture on another set of UVs is not told of");
      printf("on another set: %s\n", why ? why : f.left.n ? f.left.p[0] : "nothing"); }
    // A glow left out does not leave the whole of it aglow.
    { o = bare_(m); odd_box(&o); Bytes b = odd_done(&o, "\"scenes\":[{\"nodes\":[0]}],\"nodes\":[{\"mesh\":0}]," ODD_MESH ",\"materials\":[{\"emissiveFactor\":[1,1,1],\"emissiveTexture\":{\"index\":0,\"texCoord\":1},\"pbrMetallicRoughness\":{\"baseColorTexture\":{\"index\":0}}}],\"textures\":[{}]");
      why = probe_plain(m, &b, false); hold(!why && !memmem(b.p, b.n, "emissive", 8), "a glow that is left out leaves all of it aglow"); }
    // Colours of the points: whole numbers, sixteen bits of them, and none.
    { uint16_t by[8][4]; for (int i = 0; i < 8; i++) { by[i][0] = 65535; by[i][1] = 32896; by[i][2] = 0; by[i][3] = 65535; }
      o = bare_(m); const size_t a = odd_acc(&o, F("\"bufferView\":%zu,\"componentType\":5123,\"normalized\":true,\"type\":\"VEC4\",\"count\":8", odd_view(&o, by, sizeof by, "")));
      // Its places are now numbers 1.
      odd_box(&o);
      Bytes b = odd_done(&o, F("\"scenes\":[{\"nodes\":[0]}],\"nodes\":[{\"mesh\":0}],\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":1,\"COLOR_0\":%zu},\"indices\":2},{\"attributes\":{\"POSITION\":1},\"indices\":2}]}]", a));
      why = read_odd(m, &b, &f);
      hold(!why && f.color.n == f.at.n && AT(f.color, 0).c[0] == 255 && AT(f.color, 0).c[1] == 128 && !AT(f.color, 0).c[2] && AT(f.color, f.at.n - 1).c[2] == 255 && AT(f.parts, 0).has_color && !AT(f.parts, 1).has_color, "the colours of its points are lost"); }
    // The older kind of material: what shines like gold is metal, what shines a little is none.
    { static const char SHINES[] = "\"materials\":[{\"name\":\"gold\",\"extensions\":{\"KHR_materials_pbrSpecularGlossiness\":{\"diffuseFactor\":[0,0,0,1],\"specularFactor\":[1,0.77,0.34],\"glossinessFactor\":0.7}}},"
          "{\"name\":\"red\",\"extensions\":{\"KHR_materials_pbrSpecularGlossiness\":{\"diffuseFactor\":[0.8,0.1,0.1,1],\"specularFactor\":[0.04,0.04,0.04],\"glossinessFactor\":0.2}}}]";
      o = bare_(m); why = painted(m, &o, "", SHINES, &f);
      if (why) hold(false, why); else {
          const ProbeMat *a = &AT(f.mats, 0), *b = &AT(f.mats, 1);
          printf("gold: %.2f %.2f %.2f, metal %.2f, rough %.2f; red: %.2f %.2f %.2f, metal %.2f, rough %.2f\n", (double)a->color[0], (double)a->color[1], (double)a->color[2], (double)a->metal, (double)a->rough, (double)b->color[0], (double)b->color[1], (double)b->color[2], (double)b->metal, (double)b->rough);
          hold(a->metal > .95f && fabsf(a->color[1] - .77f) < .03f && fabsf(a->rough - .3f) < .01f && b->metal < .02f && fabsf(b->color[0] - .8f) < .05f && fabsf(b->rough - .8f) < .01f, "a material of the older kind is read as white"); } }
    // A .glb with its picture and more of its numbers beside it.
    { char dir[] = "/tmp/relay-odd-XXXXXX";
      if (!mkdtemp(dir)) give_up("no folder to write in");
      const char *glb = F("%s/a.glb", dir), *png = F("%s/a skin.png", dir), *bin = F("%s/more.bin", dir);
      o = bare_(m); odd_box(&o);
      Bytes b = odd_done(&o, "\"scenes\":[{\"nodes\":[0]}],\"nodes\":[{\"mesh\":0}],\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0},\"indices\":1,\"material\":0}]}],\"materials\":[{\"pbrMetallicRoughness\":{\"baseColorTexture\":{\"index\":0}}}],\"textures\":[{\"source\":0}],\"images\":[{\"uri\":\"a%20skin.png\"}]");
      // The corners in the other file: its view says the second buffer.
      uint8_t *view = memmem(b.p, b.n, "{\"buffer\":0,\"byteOffset\":96,", 28), *end = memmem(b.p, b.n, "\"buffers\":[{\"byteLength\":168}]", 30);
      hold(view && end, "the file to be parted is not as thought");
      if (view && end) view[10] = '1';
      Bytes parted_ = {0};
      if (end) {
          const size_t to = (size_t)(end - b.p) + 29;
          static const char MORE[] = ",{\"uri\":\"more.bin\",\"byteLength\":168}";
          bytes_put(m, &parted_, b.p, to); bytes_put(m, &parted_, MORE, sizeof MORE - 1); bytes_put(m, &parted_, b.p + to, b.n - to);
          size_t text = b.p[12] | (size_t)b.p[13] << 8;
          text += sizeof MORE - 1;
          while (text % 4) { bytes_put(m, &parted_, "", 1); memmove(parted_.p + 21 + text, parted_.p + 20 + text, parted_.n - 21 - text); parted_.p[20 + text++] = ' '; }
          parted_.p[12] = (uint8_t)text; parted_.p[13] = (uint8_t)(text >> 8);
      }
      Bytes numbers = {0};
      bytes_put(m, &numbers, b.p + b.n - 168, 168);
      const struct { const char *path; const Bytes *is; } ALL[3] = {{glb, &parted_}, {png, &red}, {bin, &numbers}};
      for (int k = 0; k < 3; k++) { FILE *to = fopen(ALL[k].path, "wb"); if (!to || fwrite(ALL[k].is->p, 1, ALL[k].is->n, to) != ALL[k].is->n || fclose(to)) give_up("no file could be written"); }
      why = probe_whole(m, glb, &parted_);
      if (!why) why = probe_read(m, parted_.p, parted_.n, &f);
      if (why) hold(false, why); else { const OddWant is = odd_seen(f.at.p, f.tris.p, f.tris.n); printf("with files beside it: %s\n", odd_said(m, &is)); hold(is.tris == 12 && AT(f.images, 0).n == red.n, "a .glb with files beside it is not read whole"); }
      for (int k = 0; k < 3; k++) unlink(ALL[k].path);
      rmdir(dir); }
    // As small as a ring, with a crumb in the air three quarters of a millimetre from it: near is a matter of how large it is.
    { Parts l = sound(m);
      box(m, &l.p[0], v3(.215f, 0.f, .2f), v3(.225f, .01f, .21f), 1, false, .3f);
      for (size_t i = 0; i < l.p[0].at.n; i++) l.p[0].at.p[i] = mul(l.p[0].at.p[i], .05f);
      put(m, "a crumb beside a ring", &l, NULL, "in_air", v3(.011f, .00025f, .01025f), .0005f, 2); }
    // Forty pictures of four megabytes: one after the other.
    { o = bare_(m); const Bytes large = one_color(m, 1024, RED); const size_t v = odd_view(&o, large.p, large.n, "");
      const char *mats = "", *pics = "", *tex = "", *prims = "";
      for (int i = 0; i < 40; i++) {
          mats = F("%s%s{\"pbrMetallicRoughness\":{\"baseColorTexture\":{\"index\":%d}}}", mats, i ? "," : "", i); tex = F("%s%s{\"source\":%d}", tex, i ? "," : "", i); pics = F("%s%s{\"bufferView\":%zu,\"mimeType\":\"image/png\"}", pics, i ? "," : "", v);
          prims = F("%s%s{\"attributes\":{\"POSITION\":0,\"TEXCOORD_0\":2},\"indices\":1,\"material\":%d}", prims, i ? "," : "", i);
      }
      odd_box(&o);
      const float uv[8][2] = {{0.f, 0.f}, {.25f, 0.f}, {0.f, .5f}, {.25f, .5f}, {.5f, 0.f}, {.75f, 0.f}, {.5f, .5f}, {.75f, .5f}};
      odd_put(&o, uv, sizeof uv, 5126, "VEC2", 8);
      Bytes b = odd_done(&o, F("\"scenes\":[{\"nodes\":[0]}],\"nodes\":[{\"mesh\":0}],\"meshes\":[{\"primitives\":[%s]}],\"materials\":[%s],\"textures\":[%s],\"images\":[%s]", prims, mats, tex, pics));
      Told t = {0}; struct rusage was, is;
      getrusage(RUSAGE_SELF, &was);
      why = told(m, &b, 2, &t);
      getrusage(RUSAGE_SELF, &is);
      hold(!why && t.skins.n == 40, why ? why : "forty materials are not forty");
#if !defined __SANITIZE_ADDRESS__ && !__has_feature(address_sanitizer)
      // That checker keeps what was given back.
      hold(is.ru_maxrss - was.ru_maxrss < 90000, "all pictures of a file are unpacked at once");
#endif
    }
    // Versions for far off are none of its parts: by MSFT_lod, whose nodes stand outside the scene, or by a name beside the one they stand for. `Box_LOD1`
    // with no other beside it is what there is to see.
    for (int k = 0; k < 4; k++) {
        static const char *const NODES[4] = {"\"scenes\":[{\"nodes\":[0]}],\"nodes\":[{\"mesh\":0,\"name\":\"Box\",\"extensions\":{\"MSFT_lod\":{\"ids\":[1]}}},{\"mesh\":0,\"name\":\"Box_LOD1\"}]",
            "\"scenes\":[{\"nodes\":[0,1,2]}],\"nodes\":[{\"mesh\":0,\"name\":\"Box\"},{\"mesh\":0,\"name\":\"Box_LOD1\"},{\"mesh\":0,\"name\":\"Box_LOD2\"}]",
            "\"scenes\":[{\"nodes\":[0]}],\"nodes\":[{\"mesh\":0,\"name\":\"Box_LOD1\"}]", "\"scenes\":[{\"nodes\":[0]}],\"nodes\":[{\"mesh\":0,\"name\":\"Box\",\"extensions\":{\"MSFT_lod\":{\"ids\":[7,\"a\",0]}}}]"};
        static const size_t FAR[4] = {1, 2, 0, 0};
        o = bare_(m);
        odd_box(&o);
        Bytes b = odd_done(&o, F("%s," ODD_MESH, SPOT(NODES, k)));
        why = read_odd(m, &b, &f);
        printf("far versions %d: %s, %zu parts, %zu for far off\n", k, why ? why : "read", why ? (size_t)0 : f.parts.n, why ? (size_t)0 : f.fars.n);
        hold(k == 3 ? !why || *why : !why && f.parts.n == 1 && f.fars.n == SPOT(FAR, k), "a version for far off is taken for a part, or a part for one");
    }
    // What this tool wrote, and what is plain, stays as it is.
    for (int k = 0; k < 2; k++) {
        OddWant w;
        Bytes b = odd_file(m, 0, &w), was = {0};
        if (k) { o = bare_(m); o.by = "relay-art 1"; odd_box(&o); b = odd_done(&o, "\"scenes\":[{\"nodes\":[0]},{\"nodes\":[1]}],\"nodes\":[{\"mesh\":0},{\"mesh\":0}],\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0},\"indices\":1,\"mode\":5}]}]"); }
        bytes_put(m, &was, b.p, b.n);
        why = probe_plain(m, &b, false);
        hold(!why && b.n == was.n && !memcmp(b.p, was.p, b.n), "a file that is plain, or of this tool, is written anew");
    }
    // A number past the end of its list names nothing, and none of what is put behind the list: not the strip's triangles, nor a node for what leans.
    for (int k = 0; k < 6; k++) {
        static const char *const ASTRAY[] = {"\"nodes\":[{\"mesh\":0}],\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0},\"indices\":1,\"mode\":5,\"targets\":[{\"POSITION\":2}]}]}]",
            "\"nodes\":[{\"mesh\":0}],\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0,\"NORMAL\":2},\"indices\":1,\"mode\":5}]}]",
            "\"nodes\":[{\"mesh\":0}],\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0},\"indices\":1,\"mode\":5}]}],\"skins\":[{\"joints\":[0],\"inverseBindMatrices\":2}]",
            "\"nodes\":[{\"mesh\":0}],\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0},\"indices\":1,\"mode\":5}]}],\"images\":[{\"mimeType\":\"image/png\",\"bufferView\":2}]",
            "\"nodes\":[{\"mesh\":0}],\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0},\"indices\":1,\"mode\":5}]}],\"animations\":[{\"channels\":[],\"samplers\":[{\"input\":2,\"output\":2}]}]",
            "\"nodes\":[{\"mesh\":0,\"matrix\":[1,0,0,0,1,1,0,0,0,0,1,0,0,0,0,1]},{\"children\":[2]}],\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0},\"indices\":1}]}]"};
        o = bare_(m);
        odd_box(&o);
        Bytes b = odd_done(&o, F("\"scene\":0,\"scenes\":[{\"nodes\":[0%s]}],%s", k == 5 ? ",1" : "", SPOT(ASTRAY, k))), was = {0};
        const size_t long_ = b.n;
        why = probe_plain(m, &b, false);
        JsonWrong w;
        uint32_t text;
        memcpy(&text, b.p + 12, 4);
        const Tree *doc = jot_read(m, (Text){(const char *)b.p + 20, text}, &w);
        const Text all = doc ? jot_text(m, doc, false) : (Text){0};
        hold(!why && b.n != long_ && memmem(all.p, all.n, "2147483647", 10), F("a number that names nothing, %d: %s", k, why ? why : "it names what was added"));
        bytes_put(m, &was, b.p, b.n);
        why = probe_plain(m, &b, false);
        hold(!why && b.n == was.n && !memcmp(b.p, was.p, b.n), F("a number that names nothing, %d: what was said plainly is said otherwise again", k));
    }
    mem_close(m);
}
static void broken(uint32_t many) {
    uint32_t s = 11, read_ = 0;
    for (uint32_t i = 0; i < many; i++) {
        Mem own, *m = &own;
        mem_open(m);
        OddWant want;
        size_t which = next(&s) % ODD_MANY;
        if (which == 31 && i > 60) which = 5;
        Bytes b = odd_file(m, which, &want);
        const size_t json = b.n < 4000 ? b.n : 4000;
        for (uint32_t k = 0; k <= next(&s) % 4; k++) { const size_t at = next(&s) % (k % 2 ? b.n : json); if (at >= 20) AT(b, at) = next(&s) % 3 ? (uint8_t)"0919-e.,\"]}"[next(&s) % 11] : (uint8_t)next(&s); }
        uint8_t *exact = malloc(b.n);
        if (!exact) give_up("no memory");
        memcpy(exact, b.p, b.n);
        b = (Bytes){exact, b.n, b.n};
        ProbeFile f;
        const char *why = read_odd(m, &b, &f);
        if (!why) read_++; else hold(*why, "refused without a reason");
        mem_close(m);
        free(exact);
    }
    // Packed numbers with bytes wrong, by themselves.
    for (uint32_t i = 0; i < many * 4; i++) {
        Mem own, *m = &own;
        mem_open(m);
        float at[8][3];
        odd_places(at);
        Bytes b = i % 2 ? odd_tris(m, ODD_CORNERS, 36) : odd_rows(m, (const uint8_t *)at, 8, 12), out = {0};
        for (uint32_t k = 0; k <= next(&s) % 5; k++) AT(b, next(&s) % (k ? b.n : 3)) = (uint8_t)next(&s);
        if (i % 16 == 0) b.n = next(&s) % b.n;
        uint8_t *exact = malloc(b.n + !b.n);
        if (!exact) give_up("no memory");
        memcpy(exact, b.p, b.n);
        static const char *const HOW[] = {"NONE", "OCTAHEDRAL", "QUATERNION", "EXPONENTIAL", "COLOR"};
        const uint32_t how = next(&s) % 5;
        const char *why = i % 2 ? probe_unpack(m, exact, b.n, next(&s) % 4 ? "TRIANGLES" : "INDICES", "NONE", 36, 4, &out) : probe_unpack(m, exact, b.n, "ATTRIBUTES", HOW[how], how == 0 || how == 3 ? 8 : 12, how == 0 || how == 3 ? 12 : 8, &out);
        if (why) hold(*why, "refused without a reason");
        free(exact);
        mem_close(m);
    }
    printf("%u of %u odd files with bytes wrong were read all the same\n", read_, many);
}
static void spoilt(uint32_t many, unsigned threads) {
    uint32_t s = 7, read_ = 0;
    for (uint32_t i = 0; i < many; i++) {
        Mem own, *m = &own;
        mem_open(m);
        Parts l = {0};
        Part p = {.name = "a"};
        box(m, &p, v3(-.2f, -.15f, 0.f), v3(.2f, .15f, .3f), 2, i % 3 == 0, .02f);
        PUSH(m, l, p);
        if (i % 4 == 1) PUSH(m, l, p);
        const Bytes picture = bumps(m, 32, false, false);
        Bytes b = written(m, &l, &picture, false, NULL), out;
        const size_t head = i % 2 ? b.n : 1400;
        for (uint32_t k = 0; k <= i % 5; k++) AT(b, next(&s) % (head < b.n ? head : b.n)) = i % 7 ? (uint8_t)next(&s) : (uint8_t)"0919-e.,\"]}"[next(&s) % 11];
        if (i % 11 == 0) b.n = next(&s) % b.n;
        Told o = {0};
        const char *why = told(m, &b, threads, &o);
        if (!why) { read_++; probe_beside(m, &o.s, &o.s, threads); } else hold(*why, "refused without a reason");
        if (b.n > 20) (void)probe_pack(m, b.p + 20, b.n - 20, (ProbeFrom){NULL, NULL}, &out);
        mem_close(m);
    }
    printf("%u of %u spoilt files were read all the same\n", read_, many);
}
/// Places apart and close by: each is in some group, however many there are.
static void places(uint32_t many) {
    Mem own, *m = &own;
    mem_open(m);
    ProbeSpots l = {0};
    // Two beside each other at each place of a grid, a metre from the next; the last ones in no order.
    for (uint32_t i = 0; i < many; i++) { const uint32_t k = i * 7919 % many; for (int two = 0; two < 2; two++) PUSH(m, l, ((ProbeSpot){v3((float)(k % 40) + (float)two * .02f, (float)(k / 40 % 40), (float)(k / 1600)), 1.f, 1, 0, NULL})); }
    for (int k = 0; k < 2; k++) {
        const ProbeSpots g = probe_grouped(m, &l, k ? .1f : 0.f);
        size_t all = 0;
        for (size_t i = 0; i < g.n; i++) { all += g.p[i].many; if (k) hold(g.p[i].many == 2, "a group is not of the two beside each other"); }
        hold(g.n == (size_t)many * (k ? 1 : 2), "there are more places, or fewer, than were put");
        hold(all == 2 * (size_t)many, "some of what was found is in no group");
        if (bad) { printf("%zu groups with %zu of %u in them\n", g.n, all, 2 * many); break; }
    }
    mem_close(m);
}
#if defined(__SANITIZE_ADDRESS__) || defined(__SANITIZE_THREAD__) || defined(MEM_STRICT)
enum { SOON = 200 };
#elif defined(__has_feature)
#if __has_feature(address_sanitizer) || __has_feature(memory_sanitizer) || __has_feature(thread_sanitizer)
enum { SOON = 200 };
#else
enum { SOON = 30 };
#endif
#else
enum { SOON = 30 };
#endif
/// `at`: where the third corner is. By that a ray that begins in one of them meets all, or none and has tried them all.
static void crowd(uint32_t n, V3 at) {
    Mem own, *m = &own;
    mem_open(m);
    Parts l = {0};
    Part o = {.name = "Crowd"};
    const uint32_t a = point(m, &o, v3(0.f, 0.f, 0.f), 0.f, 0.f), b = point(m, &o, v3(1.f, 0.f, 0.f), 1.f, 0.f), c = point(m, &o, at, 0.f, 1.f), d = point(m, &o, v3(1.f, 1.f, 0.f), 1.f, 1.f);
    for (uint32_t i = 0; i < n; i++) { face(m, &o, a, b, c); face(m, &o, b, d, c); }
    PUSH(m, l, o);
    const Bytes file = written(m, &l, NULL, false, NULL);
    const clock_t from = clock();
    Told t = {0};
    hold(!told(m, &file, 2, &t), "a crowd of triangles in one place is read");
    // 5 s for the program itself, and over two minutes without a bound on the looks (seen.c). The tools of check.sh take over ten times as long.
    hold(clock() - from < SOON * CLOCKS_PER_SEC, "a crowd of triangles in one place is told of soon");
    mem_close(m);
}
/// A door on a pin, before a wire so thin that a step goes past it: met at the degree the numbers say, and what turns with it as well.
static void swung(unsigned threads) {
    const float wire = .001f, far = .9f, wide = .04f, turn = (float)(M_PI / 180.);
    for (int with = 0; with < 2; with++) for (float at = 20.f; at < 150.f; at += 37.f) {
        Mem own, *m = &own;
        mem_open(m);
        Parts l = {0};
        Part post = {.name = "Wire"}, door = {.name = "Door"}, pin = {.name = "Pin"}, knob = {.name = "Knob"};
        const V3 mid = v3(far * cosf(at * turn), far * sinf(at * turn), 0.f);
        box(m, &post, v3(mid.c[0] - wire, mid.c[1] - wire, .2f), v3(mid.c[0] + wire, mid.c[1] + wire, 1.4f), 1, false, 0.f);
        // The second part stands .25 up: the door is from there to 1.25.
        box(m, &door, v3(-.02f, 0.f, 0.f), v3(1.f, wide, 1.f), 3, false, 0.f);
        box(m, &pin, v3(-.01f, .01f, .2f), v3(.01f, .03f, 1.3f), 1, false, 0.f);
        ball(m, &knob, v3(.9f, .1f, .7f), .05f);
        PUSH(m, l, post); PUSH(m, l, door); PUSH(m, l, pin); PUSH(m, l, knob);
        const Bytes file = written(m, &l, NULL, false, NULL);
        ProbeFile f;
        hold(!probe_read(m, file.p, file.n, &f), "a door is read");
        hold(f.stands.n == 4 && f.node.n == 4 && f.stands.p[1].up == PROBE_NONE && len(sub(f.stands.p[1].at, v3(0.f, 0.f, .25f))) < 1e-6f, "its nodes stand where they were put");
        // The knob hangs on the door, or on nothing.
        if (with) f.stands.p[3].up = 1; else f.stands.p[3].at = v3(0.f, 0.f, 0.f);
        ProbeForm s = probe_shape(m, &f, threads);
        probe_pieces(m, &f, &s);
        float want = 1e9f, most = 0.f;
        for (int k = 0; k < 4; k++) { const float x = mid.c[0] + (k & 1 ? wire : -wire), y = mid.c[1] + (k & 2 ? wire : -wire); want = leastf(want, atan2f(y, x) / turn - asinf(wide / hypotf(x, y)) / turn); }
        const ProbeTurned on = probe_turned(m, &f, &s, 1, f.stands.p[1].at, v3(0.f, 0.f, 1.f), 170.f, threads), off = probe_turned(m, &f, &s, 1, f.stands.p[1].at, v3(0.f, 0.f, 1.f), -100.f, threads);
        const ProbeMeets *wired = NULL;
        for (size_t i = 0; i < on.met.n; i++) {
            const ProbeMeets *x = &on.met.p[i];
            hold(x->other != 2, "its own pin is nothing it meets");
            if (!x->other && x->mine == 1) wired = x;
            if (!x->other && x->mine == 3) most = x->till;
        }
        hold(wired && wired->from <= want + .1f && wired->till >= want - .1f && wired->till - wired->from < .2f, "a door meets a wire at the degree it does");
        hold(!wired || len(sub(v3(wired->at.c[0], wired->at.c[1], 0.f), mid)) < .01f, "and there");
        if (with) hold(most > 0.f && most < want, "a knob on the door comes first");
        else { bool is = false; for (size_t i = 0; i < on.met.n; i++) is |= on.met.p[i].other == 3; hold(is, "a knob in the air is met"); }
        hold(!off.met.n && off.tris == (size_t)(with ? 108 + 2208 : 108), "the other way it is free");
        if (bad) printf("at %g with %d: wanted %g, got %g to %g, %zu met, %zu off, %zu turn\n", (double)at, with, (double)want, wired ? (double)wired->from : -1., wired ? (double)wired->till : -1., on.met.n, off.met.n, off.tris);
        mem_close(m);
    }
}
// ---- what is told at the first look
/// Strips that lie on a ball and lean `lean` up from it, each its normals from the skin under it: right, all of them backwards, or those of one side.
typedef enum { STRIPS, STRIPS_BACK, STRIPS_HALF, STRIPS_FEW, LEAVES, TWINS } Laid_;
static Part strips(Mem *m, Laid_ how, const char *more) {
    enum { MANY = 900 };
    Part o = {.name = "coat", .more = more};
    uint32_t seed = 11;
    const V3 mid = v3(0.f, 0.f, .3f);
    for (int i = 0; i < MANY; i++) {
        float d[4];
        for (int k = 0; k < 4; k++) d[k] = (float)(next(&seed) % 4096u) / 4096.f;
        const float up = 1.98f * d[0] - .99f, a = 6.2831853f * d[1], flat = sqrtf(1.f - up * up);
        const V3 n = v3(flat * cosf(a), flat * sinf(a), up), down = unit(sub(v3(0.f, .01f, -1.f), mul(n, dot(v3(0.f, .01f, -1.f), n)))), side = cross(down, n);
        V3 along = add(mul(down, .05f), mul(n, .015f)), across = mul(side, .006f);
        // A leaf stands any way at all, and has the ball's normal all the same.
        if (how == LEAVES) { const float b = 6.2831853f * d[2], c = 2.f * d[3] - 1.f, r = sqrtf(1.f - c * c); const V3 w = v3(r * cosf(b), r * sinf(b), c); along = mul(unit(cross(w, fabsf(c) < .9f ? v3(0.f, 0.f, 1.f) : v3(1.f, 0.f, 0.f))), .03f); across = mul(cross(w, along), .3f); }
        const V3 at = add(mid, mul(n, .2f));
        const float u = (float)(i % 30) / 30.f, v = (float)(i / 30) / 30.f;
        const uint32_t p = point(m, &o, sub(at, across), u, v), q = point(m, &o, add(at, across), u + .02f, v), r = point(m, &o, add(sub(at, across), along), u, v + .02f), s = point(m, &o, add(add(at, across), along), u + .02f, v + .02f);
        for (int k = 0; k < 4; k++) PUSH(m, o.way, n);
        const bool back = how == STRIPS_BACK || (how == STRIPS_HALF && n.c[0] < 0.f) || (how == STRIPS_FEW && i % 100 == 0);
        if (!back || how == TWINS) { face(m, &o, p, q, r); face(m, &o, q, s, r); }
        if (back || how == TWINS) { face(m, &o, p, r, q); face(m, &o, q, r, s); }
    }
    return o;
}
/// Metal over a picture of roughness all kinds: 0 none and bare metal, with a soft border; 1 all that shines at .46, borders too; 2 rust strewn over iron; 3 paint worn off along spots; 4 some at .3, as leather is given at times; 5 dust thin over it.
static Bytes metals(Mem *m, int how) {
    enum { W = 128 };
    Bytes px = {0}, out = {0};
    Wrong no = {{0}};
    for (size_t y = 0; y < W; y++) for (size_t x = 0; x < W; x++) {
        const double wave = .5 + .5 * sin((double)x * .13) * cos((double)y * .11), soft = within((wave - .4) * 12., 0., 1.), grain = (double)((x * 7919 + y * 104729) % 251) / 250.;
        const double is = how == 1 ? .46 * soft : how == 2 ? 1. - wave * grain : how == 3 ? (soft > .5 ? 1. : 0.) * (1. - .3 * grain) : how == 4 ? .3 * soft : how == 5 ? soft * (.8 + .2 * wave) : soft;
        PUSH(m, px, (uint8_t)0); PUSH(m, px, (uint8_t)(90. + 100. * grain)); PUSH(m, px, (uint8_t)(is * 255.));
    }
    const PngAsk ask = {.wide = W, .high = W, .kind = PNG_RGB, .bits = 8};
    if (!png_write(m, &ask, px.p, px.n, &out, &no)) give_up("a picture that cannot be written");
    return out;
}
static ProbeGreats greats(Mem *m, const Parts *l, const Bytes *picture, unsigned threads) {
    const Bytes b = written(m, l, picture, false, NULL);
    ProbeFile f;
    const char *why = probe_read(m, b.p, b.n, &f);
    LIST(const Picture *, Each);
    Each all = {0};
    if (why) { hold(false, why); return (ProbeGreats){0}; }
    for (size_t i = 0; i < f.images.n; i++) { size_t one = 0; Picture *p = mem_grow(m, NULL, &one, 1, sizeof *p); *p = (Picture){0}; const bool is = f.images.p[i].p && look_picture(m, f.images.p[i].p, f.images.p[i].n, p, &why); PUSH(m, all, is ? p : NULL); }
    return probe_great(m, &f, all.p, threads);
}
/// `check` NULL: not a word.
static void first(Mem *m, const char *name, const Parts *l, const Bytes *picture, const char *check, const char *says, unsigned threads) {
    const ProbeGreats g = greats(m, l, picture, threads);
    printf("%s: %s\n", name, g.n ? g.p[0].text : "nothing");
    hold(g.n == (check ? 1u : 0u), F("%s: %zu things are told, first %s", name, g.n, g.n ? g.p[0].check : "none"));
    if (check && g.n) { hold(!strcmp(g.p[0].check, check), F("%s: %s is told and not %s", name, g.p[0].check, check)); hold(strstr(g.p[0].text, says) != NULL, F("%s: it does not say %s", name, says)); }
}
static void turn(Part *p) { for (size_t i = 0; i < p->tris.n; i++) { uint32_t *v = p->tris.p[i].v; const uint32_t a = v[1]; v[1] = v[2]; v[2] = a; } }
static void firsts(unsigned threads) {
    static const char BOTH[] = ",\"doubleSided\":true,\"pbrMetallicRoughness\":{\"metallicFactor\":0}", ONE[] = ",\"pbrMetallicRoughness\":{\"metallicFactor\":0}";
    static const struct { Laid_ how; const char *name, *check, *says; bool one; } OF[] = {
        {STRIPS, "strips with the skin's normals", NULL, NULL, false}, {STRIPS_BACK, "strips wound backwards", "against", "They are wound backwards", false}, {STRIPS_HALF, "strips wound backwards on one side", "against", "They are wound backwards", false},
        {STRIPS_FEW, "one strip in a hundred wound backwards", NULL, NULL, false}, {LEAVES, "leaves any way round with a ball's normals", NULL, NULL, false}, {TWINS, "strips made with both their sides", NULL, NULL, true},
        {STRIPS_BACK, "strips wound backwards, drawn from one side", "against", "a game draws nothing there", true}};
    Mem own, *m = &own;
    mem_open(m);
    for (size_t i = 0; i < sizeof OF / sizeof *OF; i++) {
        Parts l = {0};
        PUSH(m, l, strips(m, OF[i].how, OF[i].one ? ONE : BOTH));
        first(m, OF[i].name, &l, NULL, OF[i].check, OF[i].says, threads);
    }
    Parts l = sound(m);
    l.p[0].more = ONE;
    first(m, "a sound box", &l, NULL, NULL, NULL, threads);
    turn(&l.p[0]);                                      // its normals are made from its faces, and go with them
    first(m, "a box inside out", &l, NULL, "inside_out", "Swap two corners", threads);
    // A plate on a body, turned over whole and right; and a hollow ball, whose inner wall looks inward and rightly.
    for (int k = 0; k < 3; k++) {
        l = (Parts){0};
        Part body = {.name = "body", .more = ONE};
        if (k < 2) box(m, &body, v3(-.2f, -.2f, 0.f), v3(.2f, .2f, .4f), 4, false, .5f); else ball(m, &body, v3(0.f, 0.f, .3f), .3f);
        Part on = {.name = "on"};
        if (k < 2) box(m, &on, v3(-.15f, -.21f, .05f), v3(.15f, -.195f, .35f), 4, false, .1f); else ball(m, &on, v3(0.f, 0.f, .3f), .28f);
        if (k) turn(&on);
        const uint32_t from = (uint32_t)body.at.n;
        for (size_t i = 0; i < on.at.n; i++) { PUSH(m, body.at, on.at.p[i]); PUSH(m, body.uv, on.uv.p[i]); }
        for (size_t i = 0; i < on.tris.n; i++) face(m, &body, on.tris.p[i].v[0] + from, on.tris.p[i].v[1] + from, on.tris.p[i].v[2] + from);
        PUSH(m, l, body);
        first(m, k == 1 ? "a plate inside out on a body" : k ? "a hollow ball" : "a plate on a body", &l, NULL, k == 1 ? "inside_out" : NULL, "Swap two corners", threads);
        const Bytes b = written(m, &l, NULL, false, NULL);
        Told o = {0};
        hold(!told(m, &b, threads, &o), "a plate on a body is not read");
        hold(loud(&o, "inside_out") == (k == 1) && !loud(&o, "through"), F("a piece on a body, %d: inside out is told wrongly", k));
    }
    // A neck that is open 32 cm round is told though one sees little of its inside; a plank as long round, open where it ends, is not.
    for (int k = 0; k < 2; k++) {
        l = (Parts){0};
        Part body = {.name = "body", .more = ONE}, neck = {.name = "neck", .more = ONE};
        box(m, &body, v3(-.25f, -.25f, 0.f), v3(.25f, .25f, 1.f), 4, false, .5f);
        if (k) box(m, &neck, v3(-.1f, -.005f, 1.02f), v3(.1f, .005f, 1.14f), 4, true, .5f);
        else box(m, &neck, v3(-.04f, -.04f, 1.02f), v3(.04f, .04f, 1.14f), 4, true, .5f);
        PUSH(m, l, body);
        PUSH(m, l, neck);
        first(m, k ? "a plank that is open where it ends" : "a neck that is open", &l, NULL, k ? NULL : "hole", "32 cm round, and one looks into it", threads);
    }
    // Of several that are inside out one is shown, and the others are named.
    l = sound(m);
    l.p[0].more = ONE;
    for (int k = 0; k < 2; k++) {
        Part on = {.name = "on", .more = ONE};
        ball(m, &on, v3(.5f + .3f * (float)k, 0.f, .1f), .1f);
        turn(&on);
        PUSH(m, l, on);
    }
    first(m, "two balls inside out", &l, NULL, "inside_out", "(others at (", threads);
    l = sound(m);
    l.p[0].more = ONE;
    // Its faces look outward, its normals inward.
    l = sound(m);
    l.p[0].more = ONE;
    for (size_t i = 0; i < l.p[0].at.n; i++) PUSH(m, l.p[0].way, mul(unit(sub(l.p[0].at.p[i], v3(0.f, 0.f, .15f))), -1.f));
    first(m, "a box whose normals look inward", &l, NULL, "against", "turn the normals over", threads);
    for (size_t i = 0; i < l.p[0].way.n; i++) l.p[0].way.p[i] = v3(0.f, i % 3 ? 0.f : NAN, 0.f);
    first(m, "a box whose normals are no number", &l, NULL, "nan", "are no number", threads);
    for (size_t i = 0; i < l.p[0].way.n; i++) l.p[0].way.p[i] = v3(0.f, 0.f, 0.f);
    first(m, "a box whose normals are nothing", &l, NULL, "normals", "100 % of the surface", threads);
    l = sound(m);
    first(m, "a box that says nothing of metal", &l, NULL, "metal_unsaid", "metallicFactor", threads);
    l.p[0].more = ONE;
    const Bytes right = bumps(m, 256, false, false), green = bumps(m, 256, true, false);
    first(m, "a box with bumps", &l, &right, NULL, NULL, threads);
    first(m, "a box with green turned over", &l, &green, "normal_green", "255 - green", threads);
    l.p[0].more = ",\"pbrMetallicRoughness\":{\"metallicRoughnessTexture\":{\"index\":0}}";
    for (int k = 0; k < 6; k++) {
        static const char *const NAME[] = {"metal beside none", "metal at one half", "rust on iron", "worn paint", "a little metal", "dusty metal"};
        const Bytes p = metals(m, k), b = written(m, &l, &p, false, NULL);
        Told o = {0};
        told(m, &b, threads, &o);
        const ProbeFind *f = found(&o, "metal_half");
        printf("%s: %s\n", NAME[k], f && !f->quiet ? f->message : "nothing");
        hold((f && !f->quiet) == (k == 1) && (k != 1 || strstr(f->message, "metal of about 0.46")), F("%s: metal at one half is told wrongly", NAME[k]));
    }
    l.p[0].more = ONE;
    l.p[0].no_uv = true;
    first(m, "a box with a picture and no UVs", &l, &right, "uv", "TEXCOORD_0", threads);
    l.p[0].no_uv = false;
    Bytes torn = {0};
    bytes_put(m, &torn, right.p, 40);
    first(m, "a picture that is torn", &l, &torn, "picture", "cannot be read", threads);
    for (size_t i = 0; i < l.p[0].at.n; i++) l.p[0].at.p[i] = mul(l.p[0].at.p[i], 1e4f);
    first(m, "a box of four kilometres", &l, NULL, "size", "metres", threads);
    mem_close(m);
}
int main(int argc, char **argv) {
    const char *how = argc > 1 ? argv[1] : "planted";
    const uint32_t n = argc > 2 ? (uint32_t)atoi(argv[2]) : 0;
    if (!strcmp(how, "planted")) planted(4);
    else if (!strcmp(how, "again")) again(4);
    else if (!strcmp(how, "meant")) meant(4);
    else if (!strcmp(how, "odd")) odd();
    else if (!strcmp(how, "broken")) broken(n);
    else if (!strcmp(how, "spoilt")) spoilt(n, 2);
    else if (!strcmp(how, "places")) places(n);
    else if (!strcmp(how, "crowd")) { crowd(n, v3(0.f, 1.f, 0.2f)); crowd(n, v3(0.f, -0.5f, 1.f)); }
    else if (!strcmp(how, "swung")) swung(3);
    else if (!strcmp(how, "first")) firsts(3);
    else if (!strcmp(how, "race")) { planted(n); swung(n); firsts(n); }
    else return 2;
    if (bad) printf("%u wrong\n", bad); else printf("all as it was put\n");
    return bad != 0;
}
