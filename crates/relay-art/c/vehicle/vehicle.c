#include "vehicle/parts.h"
#include "vehicle/vehicle.h"

static const struct { const char *name, *other[3]; uint32_t tris; void (*draw)(Rig *); } KINDS[] = {
    {"car", {"hatchback"}, 149000, car_hatchback},
    {"pickup", {"pickup truck"}, 140000, car_pickup},
    {"truck", {"lorry"}, 148000, truck_lorry},
    {"motorbike", {"motorcycle", "bike"}, 72000, bike_motorbike},
    {"armoured", {"armored", "carrier", "apc"}, 118000, armour_carrier},
    {"rowboat", {"rowing boat"}, 46000, boat_rowing},
    {"ship", {"sailing ship"}, 171000, ship_sailing},
    {"hovercraft", {NULL}, 107000, hover_hovercraft},
    {"spaceship", {"starfighter"}, 147000, space_spaceship},
};
enum { MANY = sizeof KINDS / sizeof *KINDS };

static size_t find(const char *kind) { for (size_t i = 0; i < MANY; i++) if (rig_is(KINDS[i].name, kind)) return i; return MANY; }
static uint32_t meant(const char *kind) { size_t i = find(kind); return i < MANY ? KINDS[i].tris : 60000; }

const char *vehicle_kind(const char *name) {
    for (size_t i = 0; i < MANY; i++) {
        if (rig_is(KINDS[i].name, name)) return KINDS[i].name;
        for (size_t k = 0; k < 3 && KINDS[i].other[k]; k++) if (rig_is(KINDS[i].other[k], name)) return KINDS[i].name;
    }
    return NULL;
}
uint32_t vehicle_usual(const char *kind) { uint32_t n = meant(kind); return n < 130000 ? n : 130000; }

Rig vehicle_drawn(Mem *mem, const char *kind, double coarse) {
    Rig b = rig_new(mem, coarse);
    size_t i = find(kind);
    KINDS[i < MANY ? i : 0].draw(&b);
    return b;
}

Rig vehicle_built(Mem *mem, const VehicleSpec *s) {
    double want = (double)(s->tris ? s->tris : 1), few = (double)meant(s->kind) / want;
    // Up to a third can go by thinning what is not seen first; only past that is it drawn with fewer points.
    double coarse = few < 1. ? most(sqrt(few), 0.5) : within(sqrt(few / 1.5), 1., 2.2);
    Rig b = vehicle_drawn(mem, s->kind, coarse);
    while ((double)rig_tris(&b) > want * 1.55 && coarse < 2.2) { coarse = least(coarse * 1.4, 2.2); b = vehicle_drawn(mem, s->kind, coarse); }
    if (s->wrecked) wreck_of(&b, s->kind, s->seed);
    size_t n = rig_tris(&b);
    b.share = least(want * 1.05 / (double)(n ? n : 1), 1.);
    return b;
}

const char *vehicle_mesh(Mem *mem, const Rig *b, size_t part, Fewer fewer, void *of, Mesh *out) {
    if (part >= b->parts.n) return "no such part";
    const Part *p = AT(b->parts, part);
    size_t n = p->s.t.n, bone = 0;
    if (!n) return "there is nothing of it in that stuff";
    *out = shell_mesh(mem, &p->s);
    // Little things keep all they have: there is nothing in them to spare.
    double share = rig_share_of(b, p->of);
    if (share <= 0.97 && n >= 40) {
        size_t want = place((double)n * share);
        Mesh thin;
        if (fewer(of, mem, out, want > 24 ? want : 24, &thin)) *out = thin;
    }
    // Points at one place are joined when a model is finished, and what is joined cannot move apart: what hangs on each bone stands a
    // few thousandths of a millimetre from the rest.
    while (!rig_is(AT(b->parts, bone)->bone, p->bone)) bone++;
    for (size_t i = 0; i < out->at.n; i++) { V3 *at = &AT(out->at, i); at->c[0] += (float)bone * 4e-6f; at->c[1] += (float)bone * 3e-6f; }
    return NULL;
}
