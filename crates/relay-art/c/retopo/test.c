// Clean meshes by themselves, for the tools that find memory errors and threads that clash (check.sh).
//   test shapes 1   bodies closed and alike on both sides, creased, thin and in two: as many triangles as asked within a hundredth, closed still, no edge of
//                   more than two faces, no part lost, as near the form as there are faces for it, and the same from one thread and from four
//   test edges 1    a block of fine faces: its twelve edges and eight corners stay to the hair
//   test loops 1    rows round a place are finer there, and "fine" by a list as well
//   test scan 1     a ball as a scanner has it, shaken and with holes, comes back whole and rounder than it was; a corner that is
//                   missing hides no middle
//   test quads 1    an .obj has as many faces of four as the mesh was told to have, and a triangle that only lies like half of one stays one
//   test low 1      for an asset: turned and moved it lies where the body does, and what was marked goes along
//   test fuzz <n>   n heaps of faces that are no body, with numbers that are none: refused with a reason, or a mesh
//   test race <n>   n threads at it at once
// run: shapes 1
// run: edges 1
// run: loops 1
// run: scan 1
// run: quads 1
// run: low 1
// run: crumbs 1
// run: fuzz 40
// threads: race 3
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include "retopo/in.h"
#include "solid/net.h"

static void bad(const char *what, double x) { printf("%s: %g\n", what, x); exit(1); }
static uint64_t hashed(uint64_t h, const void *p, size_t n) { const uint8_t *b = p; for (size_t i = 0; i < n; i++) h = (h ^ b[i]) * 1099511628211u; return h; }
static uint64_t meshed(const Mesh *m) { return hashed(hashed(14695981039346656037u, m->at.p, m->at.n * sizeof *m->at.p), m->corners.p, m->corners.n * 4); }
static float luck(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return (float)(*s >> 8) / 16777216.f; }

static Tri3s tri3s_of(Mem *mem, const Mesh *m) { Tri3s t = {0}; SIZED(mem, t, faces_of(m)); for (size_t i = 0; i < t.n; i++) AT(t, i) = tri3_at(m, i); return t; }
typedef enum { BALL, LUMPY, LEAF, RING, BLOCK, TWO, TRIALS } Trial;
static V3 on_ball(float u, float v) { const float a = u * 6.2831853f, b = v * 3.14159265f; return v3(sinf(b) * cosf(a), sinf(b) * sinf(a), cosf(b)); }
static void sheet(Mem *mem, Trial kind, size_t nu, size_t nv, V3s *p, Tris *t, V3 off) {
    const uint32_t first = (uint32_t)p->n;
    for (size_t j = 0; j <= nv; j++) for (size_t i = 0; i < nu; i++) {
        const float u = (float)i / (float)nu, v = (float)j / (float)nv;
        V3 q = on_ball(u, j == nv ? 1.f : v);
        if (j == 0 || j == nv) { q.c[0] = q.c[1] = 0.f; }
        if (kind == LUMPY) q = mul(q, 1.f + .18f * sinf(q.c[0] * q.c[0] * 7.f) + .12f * sinf(q.c[2] * 5.f + q.c[1] * 3.f));
        if (kind == LEAF) q = v3(q.c[0], q.c[1] * .5f, q.c[2] * .03f);
        if (kind == RING) { const float a = u * 6.2831853f, b = v * 6.2831853f; q = j == nv ? AT(*p, first + i) : v3((1.f + .3f * cosf(b)) * cosf(a), (1.f + .3f * cosf(b)) * sinf(a), .3f * sinf(b)); }
        PUSH(mem, *p, add(q, kind == RING && j == nv ? v3(0.f, 0.f, 0.f) : off));
    }
    for (uint32_t j = 0; j < nv; j++) for (uint32_t i = 0; i < nu; i++) {
        const uint32_t n = (uint32_t)nu, a = first + j * n + i, b = first + j * n + (i + 1) % n, c = b + n, d = a + n;
        const bool ring = kind == RING;
        if (ring || j) PUSH(mem, *t, ring ? ((Tri){{a, b, c}}) : ((Tri){{a, c, b}}));
        if (ring || j + 1 < nv) PUSH(mem, *t, ring ? ((Tri){{a, c, d}}) : ((Tri){{a, d, c}}));
    }
}
static Mesh body(Mem *mem, Trial kind, size_t fine) {
    V3s p = {0};
    Tris t = {0};
    if (kind == BLOCK) {
        for (int side = 0; side < 6; side++) {
            const uint32_t first = (uint32_t)p.n, n = (uint32_t)fine + 1;
            const int k = side / 2, a = (k + 1) % 3, b = (k + 2) % 3;
            static const float SIZE[3] = {.6f, .4f, .3f};
            for (uint32_t j = 0; j < n; j++) for (uint32_t i = 0; i < n; i++) {
                V3 q;
                q.c[k] = side & 1 ? SIZE[k] : 0.f;
                q.c[a] = SIZE[a] * (float)i / (float)fine;
                q.c[b] = SIZE[b] * (float)j / (float)fine;
                PUSH(mem, p, q);
            }
            for (uint32_t j = 0; j + 1 < n; j++) for (uint32_t i = 0; i + 1 < n; i++) {
                const uint32_t x = first + j * n + i;
                PUSH(mem, t, side & 1 ? ((Tri){{x, x + 1, x + n + 1}}) : ((Tri){{x, x + n + 1, x + 1}}));
                PUSH(mem, t, side & 1 ? ((Tri){{x, x + n + 1, x + n}}) : ((Tri){{x, x + n, x + n + 1}}));
            }
        }
    } else {
        sheet(mem, kind == TWO ? BALL : kind, fine * 2, fine, &p, &t, v3(0.f, 0.f, 0.f));
        if (kind == TWO) sheet(mem, BALL, fine * 2, fine, &p, &t, v3(2.5f, 0.f, 0.f));
    }
    const Mesh m = mesh_of_tris(mem, p, t);
    return mesh_weld(mem, &m, 1e-6f, 1);
}
static Mesh clean(Mem *mem, const Mesh *m, const RetopoAsk *ask, RetopoTold *told, const char *what) {
    Mesh o = {0};
    const char *why = retopo_mesh(mem, m, ask, &o, told);
    if (why) { printf("%s: refused: %s\n", what, why); exit(1); }
    const char *wrong = mesh_wrong(&o);
    if (wrong) { printf("%s: no mesh: %s\n", what, wrong); exit(1); }
    const size_t n = faces_of(&o), most_ = ask->tris;
    if (n > most_ || (double)n < (double)most_ * .99 - 4.) bad(what, (double)n);
    if (n != told->tris) bad("another number than was told", (double)n);
    return o;
}
static void closed(const Mesh *m, size_t shells, const char *what) {
    const Report r = mesh_report(m, 1);
    if (r.open || r.crowded || r.flipped || r.shells != shells) {
        printf("%s, %zu faces: %zu open edges, %zu of three faces, %zu turned over, %zu parts\n", what, faces_of(m), r.open, r.crowded, r.flipped, r.shells);
        exit(1);
    }
}
static int shapes(uint64_t *h) {
    static const char *const NAME[] = {"ball", "lumpy", "leaf", "ring", "block", "two"};
    static const size_t WANT[2] = {260, 900};
    static const float FAR[2] = {.035f, .012f};
    for (int k = 0; k < TRIALS; k++) for (int w = 0; w < 2; w++) {
        Mem mem;
        mem_open(&mem);
        const Mesh m = body(&mem, (Trial)k, k == BLOCK ? 14 : 28);
        RetopoAsk ask = {.tris = WANT[w], .halves = -1, .bend = 1.f, .threads = 1};
        RetopoTold told, again;
        const Mesh a = clean(&mem, &m, &ask, &told, NAME[k]);
        closed(&a, k == TWO ? 2 : 1, NAME[k]);
        ask.threads = 4;
        const Mesh b = clean(&mem, &m, &ask, &again, NAME[k]);
        if (meshed(&a) != meshed(&b)) bad("four threads make another mesh of kind", k);
        Box3 box;
        mesh_box(&m, &box);
        const float size = len(sub(box.hi, box.lo));
        if (told.off > size * FAR[w]) bad("too far off the form", (double)(told.off / size));
        if (told.quads * 2 < told.tris * 6 / 10) bad("too few faces of four", (double)told.quads);
        if (k != LUMPY && k != TWO && told.halves == 0) bad("no middle was found in kind", k);
        // Alike to the last bit where it was cut in halves.
        for (int x = 0; x < 3; x++) if (told.halves >> x & 1) {
            const Tri3s t = tri3s_of(&mem, &a);
            const Bvh tree = bvh_new(&mem, t, 1);
            for (size_t i = 0; i < a.at.n; i++) {
                V3 q = AT(a.at, i);
                q.c[x] = box.lo.c[x] + box.hi.c[x] - q.c[x];
                Near n;
                if (!bvh_nearest(&tree, q, size, &n) || len(sub(n.at, q)) > size * 2e-3f) { printf("axis %d, mid %g, off %g of %g: ", x, (double)(box.lo.c[x] + box.hi.c[x]) / 2., (double)len(sub(n.at, q)), (double)size); bad("its halves are not alike, kind", k); }
            }
        }
        *h = hashed(*h, &(uint64_t){meshed(&a)}, 8);
        mem_close(&mem);
    }
    return 0;
}
static int edges(uint64_t *h) {
    Mem mem;
    mem_open(&mem);
    const Mesh m = body(&mem, BLOCK, 20);
    const RetopoAsk ask = {.tris = 400, .halves = -1, .bend = 1.f, .threads = 2};
    RetopoTold told;
    const Mesh a = clean(&mem, &m, &ask, &told, "block");
    const Tri3s t = tri3s_of(&mem, &a);
    const Bvh tree = bvh_new(&mem, t, 1);
    for (size_t i = 0; i < m.at.n; i++) { Near n; const V3 q = AT(m.at, i); if (!bvh_nearest(&tree, q, 1.f, &n) || len(sub(n.at, q)) > 1e-4f) bad("a block is not where it was, off by", (double)len(sub(n.at, q))); }
    for (int c = 0; c < 8; c++) {
        const V3 q = v3(c & 1 ? .6f : 0.f, c & 2 ? .4f : 0.f, c & 4 ? .3f : 0.f);
        bool is = false;
        for (size_t i = 0; i < a.at.n; i++) is |= len(sub(AT(a.at, i), q)) < 1e-5f;
        if (!is) bad("a corner is gone", c);
    }
    *h = meshed(&a);
    mem_close(&mem);
    return 0;
}
static size_t faces_near(const Mesh *m, V3 at, float r) { size_t n = 0; for (size_t i = 0; i < faces_of(m); i++) { const Tri3 t = tri3_at(m, i); n += len(sub(mul(add(add(t.p[0], t.p[1]), t.p[2]), 1.f / 3.f), at)) < r; } return n; }
static int loops(uint64_t *h) {
    Mem mem;
    mem_open(&mem);
    const Mesh m = body(&mem, BALL, 36);
    RetopoAsk ask = {.tris = 1200, .halves = 0, .bend = 1.f, .threads = 2};
    RetopoTold told;
    const V3 at = v3(1.f, 0.f, 0.f);
    const size_t had = faces_near(&(Mesh){0}, at, 1.f) + ({ const Mesh a = clean(&mem, &m, &ask, &told, "ball"); faces_near(&a, at, .4f); });
    PUSH(&mem, ask.rings, ((RetopoRing){at, .4f}));
    const Mesh b = clean(&mem, &m, &ask, &told, "ball with a loop");
    closed(&b, 1, "ball with a loop");
    if (faces_near(&b, at, .4f) < had * 5 / 2) bad("a loop is no finer", (double)faces_near(&b, at, .4f) / (double)had);
    ask.rings.n = 0;
    SIZED(&mem, ask.much, m.at.n);
    for (size_t i = 0; i < m.at.n; i++) AT(ask.much, i) = len(sub(AT(m.at, i), at)) < .4f ? 4.f : 1.f;
    const Mesh c = clean(&mem, &m, &ask, &told, "ball with a fine part");
    if (faces_near(&c, at, .4f) < had * 2) bad("a fine part is no finer", (double)faces_near(&c, at, .4f) / (double)had);
    *h = meshed(&b) ^ meshed(&c);
    mem_close(&mem);
    return 0;
}
static int scan(uint64_t *h) {
    Mem mem;
    mem_open(&mem);
    Mesh m = body(&mem, BALL, 50);
    uint32_t s = 5;
    for (size_t i = 0; i < m.at.n; i++) for (int k = 0; k < 3; k++) AT(m.at, i).c[k] += (luck(&s) - .5f) * .024f;
    Tris t = {0};
    for (size_t i = 0; i < faces_of(&m); i++) if (i % 97) PUSH(&mem, t, tri_at(&m, i));
    m = mesh_of_tris(&mem, m.at, t);
    const RetopoAsk ask = {.tris = 800, .halves = -1, .bend = 1.f, .threads = 2};
    RetopoTold told;
    const Mesh a = clean(&mem, &m, &ask, &told, "a scan");
    closed(&a, 1, "a scan");
    double off = 0.;
    for (size_t i = 0; i < a.at.n; i++) off = most(off, fabs((double)len(AT(a.at, i)) - 1.));
    if (off > .025) bad("a shaken ball is no ball", off);
    // A block that lacks one corner has its middles still: what is not there says nothing against the other side.
    const Mesh whole = body(&mem, BLOCK, 20);
    Tris but = {0};
    for (size_t i = 0; i < faces_of(&whole); i++) {
        const Tri3 v = tri3_at(&whole, i);
        if (len(v.p[0]) > 0.f && len(v.p[1]) > 0.f && len(v.p[2]) > 0.f) PUSH(&mem, but, tri_at(&whole, i));
    }
    const Mesh less = mesh_of_tris(&mem, whole.at, but), b = clean(&mem, &less, &ask, &told, "a block without a corner");
    closed(&b, 1, "a block without a corner");
    if (told.halves != 7) bad("a hole hides a middle, found", told.halves);
    *h = meshed(&a) ^ meshed(&b);
    mem_close(&mem);
    return 0;
}
static size_t lines(const Bytes *b, int corners) {
    size_t n = 0;
    for (size_t i = 0; i < b->n; i++) if ((!i || b->p[i - 1] == '\n') && b->p[i] == 'f') { int c = 0; for (; i < b->n && b->p[i] != '\n'; i++) c += b->p[i] == ' '; n += c == corners; }
    return n;
}
static int quads(uint64_t *h) {
    Mem mem;
    mem_open(&mem);
    for (int k = 0; k < TRIALS; k++) {
        const Mesh m = body(&mem, (Trial)k, k == BLOCK ? 12 : 24);
        const RetopoAsk ask = {.tris = 600, .halves = -1, .bend = 1.f, .threads = 2};
        RetopoTold told;
        const Mesh a = clean(&mem, &m, &ask, &told, "quads");
        size_t fours, threes;
        const Bytes b = retopo_obj(&mem, &a, NULL, (Named){"a b", 3}, &fours, &threes);
        if (fours * 2 + threes != told.tris || lines(&b, 4) != fours || lines(&b, 3) != threes) bad("an .obj has not all faces, kind", k);
        // One that is bent past a right angle goes as two.
        if (fours > told.quads || fours + 3 < told.quads) bad("faces of four are lost on the way", (double)told.quads - (double)fours);
        *h = hashed(*h, b.p, b.n);
    }
    mem_close(&mem);
    return 0;
}
static int low(uint64_t *h) {
    Mem mem;
    mem_open(&mem);
    Mesh m = body(&mem, LUMPY, 30);
    Floats edge = {0};
    for (size_t i = 0; i < m.at.n; i++) PUSH(&mem, edge, AT(m.at, i).c[2] > 0.f ? 1.f : 0.f);
    set_f32(&mem, &m, MARK "edge", BY_POINT, edge);
    // Turned a quarter round z, twice as large, moved.
    const Xf lies = {{{0., -2., 0., 3.}, {2., 0., 0., 1.}, {0., 0., 2., -1.}}};
    mesh_move(&mem, &m, &lies);
    ShapeRows rows = {.halves = 0, .sharp = 40., .curve = 1.};
    PUSH(&mem, rows.at, ((D3){{1., 0., 0.}}));
    PUSH(&mem, rows.r, .3);
    Mesh a;
    const Why why = retopo_low(&mem, &m, &rows, &lies, 700, 2, &a);
    if (why) { printf("refused: %s\n", why); exit(1); }
    closed(&a, 1, "a moved body");
    Box3 x, y;
    mesh_box(&m, &x);
    mesh_box(&a, &y);
    if (len(sub(x.lo, y.lo)) > .15f || len(sub(x.hi, y.hi)) > .15f) bad("it lies elsewhere", (double)len(sub(x.lo, y.lo)));
    static const char *const HAS[] = {"uv", "inner", "wear", "soft", "four", MARK "edge"};
    for (size_t i = 0; i < sizeof HAS / sizeof *HAS; i++) if (!mesh_layer(&a, HAS[i])) { printf("it has no %s\n", HAS[i]); exit(1); }
    const Floats *wear = f32s(&a, "wear");
    for (size_t f = 0; f < faces_of(&a); f++) { const float z = tri3_at(&a, f).p[0].c[2] + 1.f; if (fabsf(z) > .6f && fabsf(AT(*wear, f) - (z > 0.f ? 1.f : 0.f)) > .5f) bad("a mark lies elsewhere", (double)z); }
    // Where rows go round: said in the body's own places, before it was moved.
    if (faces_near(&a, v3(3.f, 3.f, -1.f), .8f) < faces_near(&a, v3(1.f, 1.f, -1.f), .8f) * 3 / 2) bad("a loop went elsewhere", (double)faces_near(&a, v3(3.f, 3.f, -1.f), .8f));
    *h = meshed(&a);
    mem_close(&mem);
    return 0;
}
/// Many small balls and few triangles: each ball drew together into a point, and an asset of it was empty and called good.
static int crumbs(void) {
    static const struct { uint32_t seed; int halves; } ALL[] = {{21, 3}, {21, 7}, {22, 5}, {23, 6}, {24, 4}};
    for (size_t k = 0; k < sizeof ALL / sizeof *ALL; k++) {
        Mem mem;
        mem_open(&mem);
        V3s p = {0};
        Tris t = {0};
        uint32_t s = ALL[k].seed * 7919u + 7u;
        for (int i = 0; i < 40; i++) {
            const float x = luck(&s), y = luck(&s), z = luck(&s);
            const size_t from = p.n;
            sheet(&mem, BALL, 8, 6, &p, &t, v3(0.f, 0.f, 0.f));
            for (size_t v = from; v < p.n; v++) p.p[v] = add(mul(p.p[v], .05f), v3(x * 4.f, y * 4.f, z * 4.f));
        }
        const Mesh m = mesh_of_tris(&mem, p, t);
        const RetopoAsk ask = {.tris = 24, .halves = ALL[k].halves, .sharp = 40.f, .bend = 1.f, .threads = 2};
        RetopoTold told;
        Mesh a = {0};
        const char *why = retopo_mesh(&mem, &m, &ask, &a, &told);
        double area = 0.;
        for (size_t f = 0; !why && f < faces_of(&a); f++) area += (double)len(face_way(&a, f));
        if (why ? !strstr(why, "so few") : !(area > .01)) { printf("%u: %s: %zu triangles of %g square metres\n", ALL[k].seed, why ? why : "made", faces_of(&a), area); exit(1); }
        mem_close(&mem);
    }
    return puts("small pieces are refused where nothing is left of them"), 0;
}
static float odd(uint32_t *s) {
    static const float ODD[] = {0.f, -0.f, (float)NAN, (float)INFINITY, 1e30f, -1e30f, 1e-30f, 1e-38f, 3e38f};
    return luck(s) < .01f ? ODD[(size_t)(luck(s) * 9.f) % 9] : luck(s) * 2.f - 1.f;
}
static int fuzz(size_t many, uint64_t *h) {
    size_t made = 0;
    for (size_t k = 0; k < many; k++) {
        Mem mem;
        mem_open(&mem);
        uint32_t s = (uint32_t)k * 7919u + 1u;
        Mesh m;
        if (k % 3) {
            // A heap: few points, so that edges have many faces and faces no area.
            V3s p = {0};
            Tris t = {0};
            const size_t np = 3 + (size_t)(luck(&s) * 60.f), nt = 1 + (size_t)(luck(&s) * 200.f);
            for (size_t i = 0; i < np; i++) { V3 q; for (int c = 0; c < 3; c++) q.c[c] = k % 5 == 0 ? odd(&s) : luck(&s) * 2.f - 1.f; if (k % 7 == 0) q.c[2] = 0.f; PUSH(&mem, p, q); }
            for (size_t i = 0; i < nt; i++) { Tri x; for (int c = 0; c < 3; c++) x.v[c] = (uint32_t)(luck(&s) * (float)np) % (uint32_t)np; PUSH(&mem, t, x); }
            m = mesh_of_tris(&mem, p, t);
        } else {
            m = body(&mem, (Trial)(k / 3 % TRIALS), 4 + (size_t)(luck(&s) * 10.f));
            const size_t spoilt = (size_t)(luck(&s) * 6.f);
            for (size_t i = 0; i < spoilt; i++) { const size_t at = (size_t)(luck(&s) * (float)m.at.n) % m.at.n; AT(m.at, at).c[i % 3] = odd(&s); }
        }
        // One after another: in one list each compiler draws them in its own order.
        RetopoAsk ask = {.threads = 1};
        ask.tris = 1 + (size_t)(luck(&s) * 120.f);
        ask.halves = (int)(luck(&s) * 9.f) - 1;
        ask.sharp = luck(&s) * 180.f;
        ask.bend = luck(&s) * 2.f;
        const size_t rings = (size_t)(luck(&s) * 3.f);
        for (size_t i = 0; i < rings; i++) { RetopoRing r; for (int c = 0; c < 3; c++) r.at.c[c] = odd(&s); r.r = fabsf(odd(&s)); PUSH(&mem, ask.rings, r); }
        RetopoTold told;
        Mesh a = {0};
        const char *why = retopo_mesh(&mem, &m, &ask, &a, &told);
        if (why && !*why) bad("refused without a reason", (double)k);
        if (!why) {
            const char *wrong = mesh_wrong(&a);
            if (wrong) { printf("heap %zu: no mesh: %s\n", k, wrong); exit(1); }
            for (size_t i = 0; i < a.at.n; i++) if (!isfinite(dot(AT(a.at, i), v3(1.f, 1.f, 1.f)))) bad("a point that is no number in heap", (double)k);
            made++;
        }
        *h = hashed(*h, &(uint64_t){why ? 0 : meshed(&a)}, 8);
        mem_close(&mem);
    }
    printf("%zu of %zu made\n", made, many);
    return 0;
}
static void *racing(void *of) {
    Mem mem;
    mem_open(&mem);
    const Mesh m = body(&mem, *(const int *)of ? LUMPY : BLOCK, 14);
    const RetopoAsk ask = {.tris = 300, .halves = -1, .bend = 1.f, .threads = 3};
    RetopoTold told;
    (void)clean(&mem, &m, &ask, &told, "race");
    mem_close(&mem);
    return NULL;
}
int main(int argc, char **argv) {
    const char *what = argc > 1 ? argv[1] : "shapes";
    const size_t n = argc > 2 ? (size_t)strtoul(argv[2], NULL, 10) : 1;
    uint64_t h = 14695981039346656037u;
    if (!strcmp(what, "shapes")) shapes(&h);
    else if (!strcmp(what, "edges")) edges(&h);
    else if (!strcmp(what, "loops")) loops(&h);
    else if (!strcmp(what, "scan")) scan(&h);
    else if (!strcmp(what, "quads")) quads(&h);
    else if (!strcmp(what, "low")) low(&h);
    else if (!strcmp(what, "crumbs")) return crumbs();
    else if (!strcmp(what, "fuzz")) fuzz(n, &h);
    else {
        pthread_t t[8];
        int k[8];
        for (size_t i = 0; i < n && i < 8; i++) { SPOT(k, i) = (int)(i & 1); if (pthread_create(&SPOT(t, i), NULL, racing, &SPOT(k, i))) bad("no thread", (double)i); }
        for (size_t i = 0; i < n && i < 8; i++) pthread_join(SPOT(t, i), NULL);
        h = 0;
    }
    printf("%s: %016llx\n", what, (unsigned long long)h);
    return 0;
}
