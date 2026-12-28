// The hair of a figure in a picture: Figure::in_strands and groom::kept, and Given::guides of src/render/draw.rs. By itself, as the words of
// c/groom go with nothing that moves.
#define Hangs RigHangs
#define Lap RigLap
#define Lies RigLies
#define Balls RigBalls
#define to_radians rig_to_radians
#define to_degrees rig_to_degrees
#define each_mul rig_each_mul
#include "groom/cards.h"
#undef Hangs
#undef Lap
#undef Lies
#undef Balls
#undef to_radians
#undef to_degrees
#undef each_mul
#include "groom/tress.h"
#include "shown/in.h"

static const Groom *groom(const ShownBody *b, size_t i) { return AT(b->f->grooms, i); }
const Figure *shown_plain(Mem *m, const Figure *f) {
    if (!f->grooms.n) return f;
    size_t cap = 0;
    Figure *o = mem_grow(m, NULL, &cap, 1, sizeof *o);
    *o = *f;
    o->grooms = (Grooms){0};
    return o;
}
const Figure *shown_combed(Mem *m, const Figure *whole, const Figure *made) {
    if (!made->grooms.n) return NULL;
    size_t cap = 0;
    Figure *o = mem_grow(m, NULL, &cap, 1, sizeof *o);
    *o = groom_in_strands(m, whole);
    o->grooms = made->grooms;                    // its bones and face shapes stand in the order they had
    return o;
}
size_t shown_grooms(const Figure *f) { return f->grooms.n; }
DrawGroom shown_groom(const void *of, size_t i) { const Groom *g = groom(of, i); return (DrawGroom){g->varied, g->cm, g->style.wide, g->roots.n}; }
V3s shown_guides(const void *of, Mem *m, DrawPose at, size_t i) {
    const ShownBody *b = of;
    const Groom *g = groom(b, i);
    Xfs moves;
    Floats amounts;
    shown_moves(m, b, at, &moves, &amounts);
    return groom_posed(m, g, moves, amounts, groom_points(g), b->threads).at;
}
void shown_strands(const void *of, Mem *m, DrawPose at, size_t i, size_t fewer, Tress *out) {
    const ShownBody *b = of;
    Xfs moves;
    Floats amounts;
    shown_moves(m, b, at, &moves, &amounts);
    const GroomLines l = groom_lines(m, groom(b, i), moves, amounts, fewer, b->threads);
    *out = groom_tress(&l);
}
