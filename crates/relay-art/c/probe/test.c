// What is told of a model's file by itself, with no program round it (check.sh): models with one fault each, which has to be found where it was put, and
// nothing else; pictures of normals the right way round and not; two models a known way apart; a .gltf in pieces; and files with some bytes wrong.
//   test planted        each fault, and the sound one
//   test again          what a second reader found
//   test spoilt <n>     n files with bytes wrong: refused with a reason, or told of
//   test places <n>     n places apart, all of which are told of
//   test race <n>       the same on n threads
// run: planted
// run: again
// run: spoilt 60
// run: places 5000
// threads: race 4
#include <stdio.h>
#include <stdlib.h>
#include "file/png.h"
#include "probe/probe.h"
#include "probe/pack.h"

#define F(...) jot_fmt(m, __VA_ARGS__)
static unsigned bad;
static void hold(bool is, const char *what) { if (!is) { bad++; printf("BAD  %s\n", what); } }
static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }

/// A mesh being put together; places as this tool has them, Z up.
typedef struct { V3s at; V2s uv; Tris tris; const char *name, *more; } Part;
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
/// `pictures`: NULL or a normal picture; `split`: the text of a .gltf that names its numbers `a%20b.bin`, which lie in `bin`.
static Bytes written(Mem *m, const Parts *l, const Bytes *picture, bool split, Bytes *bin) {
    Out o = {.views = "", .acc = ""};
    const char *meshes = "", *nodes = "", *top = "", *mats = "";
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
        held(m, &o, at.p, at.n * 12, F("\"componentType\":5126,\"type\":\"VEC3\",\"count\":%zu", at.n));
        held(m, &o, way.p, way.n * 12, F("\"componentType\":5126,\"type\":\"VEC3\",\"count\":%zu", at.n));
        held(m, &o, p->uv.p, p->uv.n * 8, F("\"componentType\":5126,\"type\":\"VEC2\",\"count\":%zu", at.n));
        held(m, &o, p->tris.p, p->tris.n * 12, F("\"componentType\":5125,\"type\":\"SCALAR\",\"count\":%zu", p->tris.n * 3));
        meshes = F("%s%s{\"primitives\":[{\"attributes\":{\"POSITION\":%zu,\"NORMAL\":%zu,\"TEXCOORD_0\":%zu},\"indices\":%zu,\"material\":%zu}]}", meshes, i ? "," : "", i * 4, i * 4 + 1, i * 4 + 2, i * 4 + 3, i);
        // The second of them stands where its node puts it.
        nodes = F("%s%s{\"mesh\":%zu,\"name\":\"%s\"%s}", nodes, i ? "," : "", i, p->name, i == 1 ? ",\"translation\":[0,0.25,0],\"scale\":[1,1,1]" : "");
        top = F("%s%s%zu", top, i ? "," : "", i);
        mats = F("%s%s{\"name\":\"m%zu\"%s%s}", mats, i ? "," : "", i, picture ? ",\"normalTexture\":{\"index\":0}" : "", p->more ? p->more : "");
    }
    const char *pictures = "";
    if (picture) { const size_t v = held(m, &o, picture->p, picture->n, NULL); pictures = F(",\"images\":[{\"bufferView\":%zu,\"mimeType\":\"image/png\"}],\"textures\":[{\"source\":0}]", v); }
    const char *t = F("{\"asset\":{\"version\":\"2.0\",\"generator\":\"a test\"},\"scene\":0,\"scenes\":[{\"nodes\":[%s]}],\"nodes\":[%s],\"meshes\":[%s],\"materials\":[%s],\"accessors\":[%s],\"bufferViews\":[%s],\"buffers\":[{\"byteLength\":%zu%s}]%s}",
        top, nodes, meshes, mats, o.acc, o.views, o.bin.n, split ? ",\"uri\":\"a%20b.bin\"" : "", pictures);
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

    // A pane that stands on the box by its node, and a rod through its middle.
    l = sound(m);
    { Part p = {.name = "pane", .more = ",\"alphaMode\":\"BLEND\",\"pbrMetallicRoughness\":{\"baseColorFactor\":[1,1,1,0.2]}"};
      box(m, &p, v3(-.1f, -.002f, .049f), v3(.1f, .002f, .25f), 4, false, .3f);
      PUSH(m, l, p);
      put(m, "a pane", &l, NULL, NULL, none, 0.f, threads);
      Part r = {.name = "rod"};
      box(m, &r, v3(-.005f, -.1f, .395f), v3(.005f, .1f, .405f), 1, false, .5f);
      PUSH(m, l, r);
      put(m, "a rod through a pane", &l, NULL, "glass", v3(0.f, 0.f, .4f), .01f, threads); }

    l = sound(m);
    for (int i = 0; i < 3; i++) box(m, &l.p[0], v3(i ? -.5f : .5f, i == 2 ? .4f : -.4f, i ? 0.f : .005f), v3(i ? -.45f : .55f, i == 2 ? .45f : -.35f, .1f), 1, false, .3f + .17f * (float)i);
    { Told o = {0}; const Bytes b = written(m, &l, NULL, false, NULL); told(m, &b, threads, &o); const ProbeFind *f = found(&o, "foot"); hold(f && fabsf(AT(f->at, 0).much - .005f) < 1e-4f, "a short leg is not told of"); }

    const Bytes right = bumps(m, 512, false, false), green = bumps(m, 512, true, false), both = bumps(m, 512, false, true);
    l = sound(m);
    { Told o = {0}; const Bytes b = written(m, &l, &right, false, NULL); hold(!told(m, &b, threads, &o) && AT(o.skins, 0).bends[0] < -.5, "normals the right way round are not seen as such"); printf("normals: %.2f\n", o.skins.p[0].bends[0]); }
    put(m, "normals with green down", &l, &green, "normal_green", none, 0.f, threads);
    { Part *p = &l.p[0]; for (size_t i = 3 * 169; i < p->uv.n; i++) p->uv.p[i].c[0] = 1.5f - p->uv.p[i].c[0]; }
    put(m, "normals wrong on mirrored pieces", &l, &both, "normal_mirrored", v3(0.f, .15f, .15f), .3f, threads);
    { const Bytes b = written(m, &l, &right, false, NULL); Told o = {0}; told(m, &b, threads, &o); hold(!found(&o, "normal_mirrored") && !found(&o, "normal_green"), "sound normals on mirrored pieces are told of"); }
    l = sound(m);
    for (size_t i = 0; i < 169; i++) { l.p[0].uv.p[i].c[0] = l.p[0].uv.p[i].c[0] * .3f; l.p[0].uv.p[i + 169].c[0] -= 1.f / 6.f; }
    put(m, "a side pressed together", &l, &right, "uv_stretch", v3(-.2f, 0.f, .15f), .2f, threads);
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
      hold(f && fabsf(AT(f->at, 0).much - .01f) < 1e-4f, "how far the largest piece hangs from the others is not so"); }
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
int main(int argc, char **argv) {
    const char *how = argc > 1 ? argv[1] : "planted";
    const uint32_t n = argc > 2 ? (uint32_t)atoi(argv[2]) : 0;
    if (!strcmp(how, "planted")) planted(4);
    else if (!strcmp(how, "again")) again(4);
    else if (!strcmp(how, "spoilt")) spoilt(n, 2);
    else if (!strcmp(how, "places")) places(n);
    else if (!strcmp(how, "race")) planted(n);
    else return 2;
    if (bad) printf("%u wrong\n", bad); else printf("all as it was put\n");
    return bad != 0;
}
