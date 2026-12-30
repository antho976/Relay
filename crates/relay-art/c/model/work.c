// A step of a solid made: each kind handed the meshes it works on. `work` and what is asked of a shape, src/model/mod.rs in C.
#include "model/form.h"

Shape model_shape(const Op *op) { return (Shape){.is = SHAPE_MODEL, .other = op}; }
Why model_thinned(Mem *mem, const Shape *s, const Makers *by, size_t most_, Mesh *out) {
    Why why = shape_mesh(mem, s, by, out);
    if (!why && sculpt_is_fine(s, by)) *out = net_thin(mem, out, most_ ? most_ : 6000, false, by->threads);
    return why;
}
typedef struct { Mem *mem; const Shape *of; Makers by; size_t most; Mesh *to; Why *why; } Making;
static void make_some(void *of, size_t from, size_t to) { Making *m = of; for (size_t i = from; i < to; i++) m->why[i] = model_thinned(m->mem, &m->of[i], &m->by, m->most, &m->to[i]); }
static Why meshes(Mem *mem, const Shape *of, size_t n, const Makers *by, size_t most_, Mesh **out) {
    size_t cap = 0, cap2 = 0;
    Making m = {.mem = mem, .of = of, .by = *by, .most = most_};
    *out = m.to = mem_grow(mem, NULL, &cap, n + 1, sizeof *m.to);
    m.why = mem_grow(mem, NULL, &cap2, n + 1, sizeof *m.why);
    if (n > 1) m.by.threads = (unsigned)upper_n(by->threads / n, 1);
    share(n, 1, by->threads, make_some, &m);
    for (size_t i = 0; i < n; i++) if (m.why[i]) return m.why[i];
    return NULL;
}

Why model_work(Mem *mem, const Op *op, const ModelNeeds *needs, const Makers *by, Mesh *out) {
    static const Flatwork NO_FLAT;
    const Flatwork *flat = needs && needs->flat ? needs->flat : &NO_FLAT;
    unsigned threads = by->threads;
    Mesh of = {0}, on = {0}, *many = NULL;
    Why why = NULL;
    Shapes shapes = op->many;
    if ((op->is == OP_STUDS || op->is == OP_PANEL || op->is == OP_GROOVES || op->is == OP_GREEBLE) && !flat->clean) return "nothing here cuts flat outlines";
    if (op->is >= OP_KINDS) return "a step of no kind there is";
    bool wants_of = op->is == OP_STUDS || (op->is >= OP_LATTICE && op->is <= OP_GROOVES) || (op->is >= OP_HALVES && op->is <= OP_LEAN);
    bool wants_on = op->is == OP_SCATTER || op->is == OP_STUDS || op->is == OP_WRAP || op->is == OP_GREEBLE || (op->is == OP_PRESS && op->press.seats);
    if ((wants_of && !op->of) || (wants_on && !op->on)) return "a step with nothing to work on";
    if (op->is == OP_FUSE) { shapes = (Shapes){0}; for (size_t i = 0; i < op->many.n; i++) { Shape s = form_rounder(mem, &AT(op->many, i)); PUSH(mem, shapes, s); } }
    if (op->is == OP_COPIES || op->is == OP_SCATTER || op->is == OP_FUSE) why = meshes(mem, shapes.p, shapes.n, by, op->is == OP_SCATTER ? 1200 : 0, &many);
    if (!why && wants_of) why = model_thinned(mem, op->of, by, op->is == OP_STUDS ? 1200 : 0, &of);
    if (!why && wants_on) why = model_thinned(mem, op->on, by, op->is == OP_STUDS || op->is == OP_SCATTER ? 60000 : 0, &on);
    if (why) return why;
    switch (op->is) {
        case OP_COPIES: return place_copies(mem, many, shapes.n, op->copies, threads, out);
        case OP_SCATTER: return form_scatter(mem, &op->scatter, many, shapes.n, &on, by, out);
        case OP_STUDS: return form_studs(mem, &op->studs, &of, &on, flat, threads, out);
        case OP_SWEEP: return curve_sweep(mem, &op->sweep, out);
        case OP_ROPE: return curve_rope(mem, &op->rope, out);
        case OP_CHAIN: return curve_chain(mem, &op->chain, out);
        case OP_THREAD: return curve_thread(mem, &op->thread, out);
        case OP_LATTICE: return form_lattice(mem, &op->lattice, &of, threads, out);
        case OP_FOLLOW: return form_follow(mem, &op->follow, &of, threads, out);
        case OP_WRAP: return form_wrap(mem, &op->wrap, &of, &on, threads, out);
        case OP_PANEL: return form_panel(mem, &op->panel, &of, flat, by, out);
        case OP_GROOVES: return form_grooves(mem, &op->grooves, &of, flat, by, out);
        case OP_GREEBLE: return form_greeble(mem, &op->greeble, &on, flat, by, out);
        case OP_FUSE: why = form_fuse(mem, &op->fuse, many, shapes.n, threads, &of); if (!why) *out = skin_unslivered(mem, &of); return why;
        case OP_FLAT: *out = skin_unslivered(mem, &of); return NULL;
        case OP_HALVES: return order_halves(mem, &of, op->halves.axis, op->halves.above, threads, out);
        case OP_REMESH: return order_remesh(mem, &of, (float)op->remesh.edge, (float)op->remesh.sharp, threads, out);
        case OP_MEND: return order_mend(mem, &of, &op->mend, threads, out);
        case OP_FIT: why = order_fit(mem, &of, &op->fit); *out = of; return why;
        case OP_TRIM: return order_trim(mem, &of, &op->trim, threads, out);
        case OP_EDGES: return form_edges(mem, &op->edges, &of, threads, out);
        case OP_PRESS: return form_press(mem, &op->press, wants_on ? &on : &of, wants_on ? &of : NULL, threads, out);
        case OP_HOLLOW: return form_hollow(mem, &op->hollow, &of, threads, out);
        case OP_LEAN: return form_lean(mem, &op->lean, &of, threads, out);
        case OP_OTHER: return needs && needs->other ? needs->other(needs->of, mem, op, by, out) : "nothing here makes such a step";
        case OP_KINDS: break;
    }
    return "a step of no kind there is";
}
void model_each(const Op *op, void (*f)(void *of, const Shape *s), void *of) {
    for (size_t i = 0; i < op->many.n; i++) f(of, &AT(op->many, i));
    if (op->of) f(of, op->of);
    if (op->on) f(of, op->on);
    if (op->is == OP_OTHER) for (size_t i = 0; i < op->other.on.n; i++) f(of, &AT(op->other.on, i));
}

// ---- what is asked of a shape
static bool own_uv(const Shape *s) { return model_keeps_uv(s) || s->is == SHAPE_TUBE; }
static bool step_keeps(const Op *op) {
    switch (op->is) {
        case OP_SWEEP: case OP_ROPE: case OP_CHAIN: case OP_TRIM: return true;
        case OP_COPIES: case OP_SCATTER: for (size_t i = 0; i < op->many.n; i++) if (!own_uv(&AT(op->many, i))) return false; return true;
        case OP_STUDS: case OP_LATTICE: case OP_FOLLOW: case OP_WRAP: case OP_FIT: return op->of && own_uv(op->of);
        case OP_PRESS: return op->press.seats && op->of && own_uv(op->of);
        case OP_OTHER: return op->other.keeps_uv;
        default: return false;
    }
}
bool model_keeps_uv(const Shape *s) {
    while (s->is == SHAPE_MOVED || s->is == SHAPE_SMOOTH || s->is == SHAPE_FEWER) s = s->of;
    return s->is == SHAPE_MODEL ? step_keeps(s->other) : s->is == SHAPE_CLOTH;       // cloth keeps those of its flat pattern
}
static const OpOther *others(const Shape *s) { const Op *op = s->is == SHAPE_MODEL ? s->other : NULL; return op && op->is == OP_OTHER ? &op->other : NULL; }
bool model_is_fine(const Shape *s) { const OpOther *o = others(s); return o && o->fine; }
uint32_t model_usual(const Shape *s) { const OpOther *o = others(s); return o ? o->usual : 0; }
bool model_own_sides(const Shape *s) {
    while (s->is == SHAPE_MOVED) s = s->of;
    if (s->is != SHAPE_MODEL) return false;
    const Op *op = s->other;
    return op->is == OP_OTHER || (op->is == OP_ROPE && !op->rope.seg) || (op->is == OP_CHAIN && !op->chain.seg);
}
static const Shape *kept(Mem *mem, Shape s) { size_t cap = 0; Shape *to = mem_grow(mem, NULL, &cap, 1, sizeof *to); *to = s; return to; }
bool model_at_level(Mem *mem, const Shape *s, uint8_t level, Shape *out) {
    Shape of;
    *out = *s;
    if (s->is == SHAPE_MOVED) { if (!model_at_level(mem, s->of, level, &of)) return false; out->of = kept(mem, of); return true; }
    if (s->is != SHAPE_MODEL) return false;
    size_t cap = 0;
    Op *op = mem_grow(mem, NULL, &cap, 1, sizeof *op);
    *op = *(const Op *)s->other;
    out->other = op;
    if (op->is == OP_OTHER) { op->other.level = level; return op->other.levels; }
    if (op->is != OP_COPIES) return false;
    bool any = false;
    Shapes was = op->many;
    op->many = (Shapes){0};
    for (size_t i = 0; i < was.n; i++) { bool is = model_at_level(mem, &AT(was, i), level, &of); any |= is; PUSH(mem, op->many, is ? of : AT(was, i)); }
    return any;
}
