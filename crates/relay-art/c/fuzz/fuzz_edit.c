// A mesh from outside opened by its faces and edited (c/edit): points of a small grid, faces between any of them, open, crossed, doubled or of no width, and
// steps of any kind on whatever is chosen. A step may refuse; what comes of one that does not is a mesh, and all its points are places.
#include "fuzz/fuzz.h"
#include "edit/edit.h"
typedef struct { const uint8_t *p; size_t n; } From;
static uint8_t byte(From *in) { if (!in->n) return 0; in->n--; return *in->p++; }
static double number(From *in, double most_) { return (double)(int8_t)byte(in) / 127. * most_; }
static D3 spot3(From *in, double most_) { const double x = number(in, most_), y = number(in, most_), z = number(in, most_); return d3(x, y, z); }
static const char *const W[16] = {"all", "top", "bottom", "x", "sides", "sharp", "open", "edges", "points", "last", "last.side", "last.rim", "a", "a.side", "b", "b.ring"};
static void choose(Mem *m, From *in, EditChoice *c) {
    const uint8_t how = byte(in), word = byte(in);
    PUSH(m, c->of, W[word & 15]);
    if (how & 1) PUSH(m, c->of, W[word >> 4]);
    if (how & 2) { const D3 p = spot3(in, 2.); PUSH(m, c->near, p); }
    if (how & 4) { c->boxed = true; c->lo = d3(-9., -9., number(in, 2.)); c->hi = d3(9., 9., 9.); }
    if (how & 8) { c->faces = true; c->facing = spot3(in, 1.); c->lean = 20. + (double)byte(in) / 2.; if (!(dlen(c->facing) > 1e-9)) c->facing = d3(0., 0., 1.); }
    c->loop = how & 16; c->ring = how & 32;
    c->grow = how >> 6 & 1;
    if (how & 128) { c->of.n = 0; PUSH(m, c->ids, word % 9u); }
}
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    if (n < 8) return 0;
    Mem m;
    mem_open(&m);
    From in = {p, n};
    const uint32_t points = 3u + byte(&in) % 22u, faces = 1u + byte(&in) % 40u;
    V3s at = {0};
    Ids from = {0}, c = {0};
    // Half steps of one, so that they often lie on a line, in a plane or on each other.
    for (uint32_t i = 0; i < points; i++) { const uint8_t b = byte(&in); PUSH(&m, at, v3((float)(b % 5u) * .5f, (float)(b / 5u % 5u) * .5f, (float)(b / 25u % 5u) * .5f)); }
    PUSH(&m, from, 0);
    for (uint32_t f = 0; f < faces && in.n > 3; f++) {
        const uint32_t sides = 3u + byte(&in) % 3u;
        for (uint32_t k = 0; k < sides; k++) PUSH(&m, c, byte(&in) % points);
        PUSH(&m, from, (uint32_t)c.n);
    }
    const Mesh mesh = mesh_of_faces(&m, at, from, c);
    EditMesh e = {0};
    Why why = edit_open(&m, &mesh, &e);
    for (uint32_t k = 0; !why && in.n > 4 && k < 8 && e.f.n < 1500; k++) {
        EditStep s = {.is = (EditIs)(byte(&in) % EDIT_KINDS), .line = k, .size = 1.};
        const uint8_t how = byte(&in);
        choose(&m, &in, &s.what);
        if (s.is == EDIT_BRIDGE) choose(&m, &in, &s.to);
        s.name = how & 1 ? how & 2 ? "a" : "b" : NULL;
        s.by = number(&in, .5); s.n = 1u + byte(&in) % 4u; s.axis = how % 3u; s.each = how & 4; s.above = how & 8; s.twist = (int32_t)(how % 5u) - 2; s.round = (double)how / 255.;
        const D3 way = spot3(&in, 1.);
        s.way = dlen(way) > 1e-9 ? dmul(way, 1. / dlen(way)) : d3(0., 0., 1.);
        s.has_way = how & 16 || s.is == EDIT_CUT || s.is == EDIT_SLIDE;
        const double one = s.is == EDIT_LOOP ? .1 + (double)byte(&in) / 330. : number(&in, 2.);
        PUSH(&m, s.at, one);
        if (s.is == EDIT_EXTRUDE) { s.size = (double)byte(&in) / 128.; s.turn = number(&in, 90.); if (how & 32) for (int i = 0; i < 2; i++) { const D3 q = spot3(&in, 3.); PUSH(&m, s.path, q); } }
        if (s.is == EDIT_INSET) s.deep = how & 32 ? number(&in, .3) : 0.;
        if (s.is == EDIT_INSET || s.is == EDIT_BEVEL || s.is == EDIT_SLIDE || s.is == EDIT_WELD || s.is == EDIT_CREASE) s.by = fabs(s.by) + 1e-3;
        s.xf = xf_at(spot3(&in, 1.), d3(number(&in, 90.), 0., 0.));
        if (s.is == EDIT_MOVE) s.soft = how & 32 ? .5 : 0.;
        if (s.is == EDIT_WARP) { s.warp = (WarpHow)(how % 3u); s.by = s.warp == WARP_TAPER ? .5 : s.by * 100.; }
        if (s.is == EDIT_SMOOTH) s.n = 1;
        const EditMesh with = edit_copy(&m, &e);
        if (s.is == EDIT_ADD) s.with = &with;
        EditMesh now = edit_copy(&m, &e);
        if (edit_step(&m, &now, &s)) continue;
        e = now;
        const Mesh out = edit_closed(&m, &e);
        if (mesh_wrong(&out)) give_up(mesh_wrong(&out));
        for (size_t i = 0; i < out.at.n; i++) if (!isfinite(out.at.p[i].c[0]) || !isfinite(out.at.p[i].c[1]) || !isfinite(out.at.p[i].c[2])) give_up("a point that is no place");
        EditChoice c2 = {0};
        choose(&m, &in, &c2);
        uint32_t kind;
        EditSeens seen = {0};
        EditXfs places = {0};
        if (!edit_list(&m, &e, &c2, &kind, &seen)) { LOOK(seen); (void)edit_places(&m, &e, &c2, how & 64, &places); LOOK(places); }
    }
    mem_close(&m);
    return 0;
}
