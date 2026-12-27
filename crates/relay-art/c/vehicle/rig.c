#include <stdarg.h>
#include <stdio.h>
#include "vehicle/rig.h"

const char *rig_stuff(Stuff m) {
    static const char *const NAMES[] = {"Paint", "Trim", "Second", "Metal", "Steel", "Rubber", "Cabin", "Seat", "Pane", "Lamp", "RedLamp", "AmberLamp", "Wood", "Deck", "Sail", "Rope", "Glow", "Plate"};
    return SPOT(NAMES, m);
}

Rig rig_new(Mem *mem, double coarse) { return (Rig){.mem = mem, .coarse = coarse, .share = 1.}; }
bool rig_is(const char *a, const char *b) { return !strcmp(a, b); }
const char *rig_name(Mem *mem, const char *how, ...) {
    va_list a, again;
    va_start(a, how);
    va_copy(again, a);
    int n = vsnprintf(NULL, 0, how, a);
    va_end(a);
    if (n < 0) give_up("a name that cannot be written");
    size_t cap = 0;
    char *out = mem_grow(mem, NULL, &cap, (size_t)n + 1, 1);
    vsnprintf(out, (size_t)n + 1, how, again);
    va_end(again);
    return out;
}
static const char *right(Mem *mem, const char *n) {
    size_t l = strlen(n);
    return l >= 2 && !strcmp(n + l - 2, "_l") ? rig_name(mem, "%.*s_r", (int)(l - 2), n) : n;
}

void rig_bone(Rig *k, const char *name, const char *parent, D3 at, D3 about) { PUSH(k->mem, k->bones, ((Bone){name, parent, at, about})); }
void rig_point(Rig *k, const char *name, const char *bone, D3 at, D3 rot) { PUSH(k->mem, k->points, ((Hold){name, bone, at, rot})); }
Shell *rig_on(Rig *k, const char *bone, Stuff m) {
    for (size_t i = 0; i < k->parts.n; i++) { Part *p = AT(k->parts, i); if (p->of == m && !strcmp(p->bone, bone)) return &p->s; }
    size_t cap = 0;
    Part *made = mem_grow(k->mem, NULL, &cap, 1, sizeof *made);
    *made = (Part){bone, m, {.mem = k->mem}};
    PUSH(k->mem, k->parts, made);
    return &made->s;
}
size_t rig_sides(const Rig *k, size_t n, size_t of) {
    size_t many = place(round((double)n / k->coarse / (double)of)), few = of > 1 ? 1 : 5;
    return (many > few ? many : few) * of;
}
double rig_step(const Rig *k, double s) { return s * k->coarse; }
Lay rig_lay(const Rig *k, double step) { Lay l = LAY; l.step = step * k->coarse; return l; }

static D3 sized(D3 p, D3 s) { return d3(p.c[0] * s.c[0], p.c[1] * s.c[1], p.c[2] * s.c[2]); }
void rig_put(Rig *k, const Rig *o, Frame f, D3 s) {
    EACH(Bone, b, o->bones) rig_bone(k, b.name, b.parent, frame_of(f, sized(b.at, s)), b.about);
    EACH(PartAt, p, o->parts) { Shell put = shell_put(&p->s, f, s); shell_add(rig_on(k, p->bone, p->of), &put); }
    EACH(Hold, p, o->points) rig_point(k, p.name, p.bone, frame_of(f, sized(p.at, s)), p.rot);
}

Rig *rig_half(const Rig *k) {
    size_t cap = 0;
    Rig *half = mem_grow(k->mem, NULL, &cap, 1, sizeof *half);
    *half = rig_new(k->mem, k->coarse);
    return half;
}
void rig_pair(Rig *k, const Rig *half) {
    EACH(Bone, b, half->bones) {
        PUSH(k->mem, k->bones, b);
        rig_bone(k, right(k->mem, b.name), right(k->mem, b.parent), d3(-b.at.c[0], b.at.c[1], b.at.c[2]), d3(b.about.c[0], -b.about.c[1], -b.about.c[2]));
    }
    EACH(PartAt, p, half->parts) {
        shell_add(rig_on(k, p->bone, p->of), &p->s);
        Shell other = shell_other_side(&p->s);
        shell_add(rig_on(k, right(k->mem, p->bone), p->of), &other);
    }
    EACH(Hold, p, half->points) {
        PUSH(k->mem, k->points, p);
        rig_point(k, right(k->mem, p.name), right(k->mem, p.bone), d3(-p.at.c[0], p.at.c[1], p.at.c[2]), d3(p.rot.c[0], -p.rot.c[1], -p.rot.c[2]));
    }
}

D3 rig_at(const Rig *k, const char *bone) {
    EACH(Bone, b, k->bones) if (!strcmp(b.name, bone)) return b.at;
    return d3(0., 0., 0.);
}
size_t rig_tris(const Rig *k) { size_t n = 0; EACH(PartAt, p, k->parts) n += p->s.t.n; return n; }
size_t rig_count(const Rig *k) {
    double n = -0.;
    EACH(PartAt, p, k->parts) n += (double)p->s.t.n * rig_share_of(k, p->of);
    return place(n);
}
static bool smooth(Stuff m) { return m == PAINT || m == SECOND || m == GLASS; }
/// Light runs over painted panels, where every triangle that goes shows, so they lose theirs last.
double rig_share_of(const Rig *k, Stuff m) {
    size_t of = 0;
    EACH(PartAt, p, k->parts) if (smooth(p->of)) of += p->s.t.n;
    double kept = (double)of, all = (double)rig_tris(k), rest = (all * k->share - kept) / most(all - kept, 1.);
    if (k->share > 0.97 || rest < 0.45) return k->share;
    return smooth(m) ? 1. : rest;
}
