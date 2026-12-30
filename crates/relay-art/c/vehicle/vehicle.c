#include "vehicle/coat.h"
#include "vehicle/fly.h"
#include "vehicle/parts.h"
#include "vehicle/roll.h"

static const VehicleKind KINDS[] = {
    {"car", {"hatchback"}},
    {"pickup", {"pickup truck"}},
    {"truck", {"lorry"}},
    {"motorbike", {"motorcycle", "bike"}},
    {"armoured", {"armored", "carrier", "apc"}},
    {"rowboat", {"rowing boat"}},
    {"ship", {"sailing ship"}},
    {"hovercraft", {NULL}},
    {"spaceship", {"starfighter"}},
    {"biplane", {NULL}},
    {"fighter", {"warplane"}},
    {"jet", {"jet fighter", "fighter jet"}},
    {"transport", {"transport plane", "cargo plane"}},
    {"helicopter", {"chopper"}},
    {"airship", {"blimp", "zeppelin"}},
    {"balloon", {"hot air balloon"}},
    {"drone", {"quadcopter"}},
    {"tank", {"battle tank"}},
    {"digger", {"excavator", "power shovel"}},
    {"tractor", {"farm tractor"}},
    {"bus", {"city bus", "omnibus"}},
    {"bicycle", {"push bike", "cycle"}},
    {"carriage", {"horse carriage", "horse-drawn carriage", "stagecoach"}},
    {"cart", {"horse cart", "farm cart"}},
    {"locomotive", {"steam engine", "steam locomotive", "steam train"}},
    {"coach", {"passenger coach", "passenger wagon"}},
    {"wagon", {"goods wagon", "freight car", "boxcar"}},
    {"train", {"modern train", "electric train"}},
    {"railcar", {"train car", "middle car"}},
    {"minecart", {"mine cart", "mine wagon"}},
};
enum { MANY = sizeof KINDS / sizeof *KINDS };
/// How many triangles each has as it is meant, and what draws it.
static const struct { uint32_t tris; void (*draw)(Craft *); } HOW[MANY] = {{149000, car_hatchback}, {140000, car_pickup}, {148000, truck_lorry}, {72000, bike_motorbike}, {118000, carrier_carrier}, {46000, boat_rowing}, {171000, ship_sailing}, {107000, hover_hovercraft}, {147000, starship_whole},
    {100000, plane_biplane}, {116000, plane_fighter}, {166000, jet_whole}, {201000, plane_transport}, {94000, copter_whole}, {124000, lighter_airship}, {109000, lighter_balloon}, {18000, drone_whole},
    {170000, tank_whole}, {110000, digger_whole}, {69000, tractor_whole}, {174000, bus_whole}, {34000, cycle_bicycle}, {54000, wain_carriage}, {16000, wain_cart}, {113000, steam_engine}, {117000, wagon_coach}, {71000, wagon_goods}, {176000, train_front},
    {165000, train_middle}, {18000, wagon_mine}};

static size_t find(Text kind) { for (size_t i = 0; i < MANY; i++) if (recipe_is(kind, KINDS[i].name)) return i; return MANY; }
/// Its kind as a word of this part's; one it does not know is no word.
static const char *rails_word(Text kind);
static const char *word(Text kind) { size_t i = find(kind); return i < MANY ? KINDS[i].name : rails_word(kind) ? rails_word(kind) : ""; }
/// Rails are drawn as vehicles are, but along a line, and are none that one can drive.
static const char *rails_word(Text kind) { static const char *const RAILS[] = {"rails", "rails_new", "rails_mine"}; int i; return rails_kind(kind, &i) ? RAILS[i] : NULL; }
static uint32_t meant(Text kind) { size_t i = find(kind); return i < MANY ? HOW[i].tris : 60000; }

const VehicleKind *vehicle_kinds(size_t *n) { *n = MANY; return KINDS; }
const char *vehicle_kind(Text name) {
    for (size_t i = 0; i < MANY; i++) {
        if (recipe_is(name, KINDS[i].name)) return KINDS[i].name;
        for (size_t k = 0; k < 3 && KINDS[i].other[k]; k++) if (recipe_is(name, KINDS[i].other[k])) return KINDS[i].name;
    }
    return NULL;
}
uint32_t vehicle_usual(Text kind) { uint32_t n = meant(kind); return n < 130000 ? n : 130000; }

Craft *vehicle_drawn(Mem *mem, Text kind, double coarse) {
    size_t cap = 0, i = find(kind);
    Craft *b = mem_grow(mem, NULL, &cap, 1, sizeof *b);
    *b = craft_new(mem, coarse);
    b->rolls = i < MANY && i >= find(recipe_words("tank"));      // from the tank on; what was there before is thinned as it always was
    HOW[i < MANY ? i : 0].draw(b);
    return b;
}

static Craft *drawn(Mem *mem, const RVehicleSpec *s, double coarse) {
    int rails;
    if (!rails_kind(s->kind, &rails)) return vehicle_drawn(mem, s->kind, coarse);
    size_t cap = 0;
    Craft *b = mem_grow(mem, NULL, &cap, 1, sizeof *b);
    *b = craft_new(mem, coarse);
    rails_whole(b, rails, s->way.p, s->way.n, s->wrecked, s->seed);
    return b;
}

const char *solid_fewer(Mem *mem, const Mesh *m, size_t tris, float error, Mesh *out);   // solid/solid.h and recipe/ both have a SHAPE_BOX
/// Frames and plates are thin: moved as far as a panel may be, their two sides would come through each other.
static float off_for(const Part *p, float off) { return p->of == TRIM || p->of == PLATE ? off / 2.f : off; }
/// How many triangles it has with no point of its skin moved further than `off`.
static size_t left_of(const Craft *b, float off) {
    size_t all = 0;
    EACH(PartAt, p, b->parts) {
        Mem own;
        mem_open(&own);
        Mesh m = shell_mesh(&own, &p->s), thin;
        all += faces_of(&m) && !solid_fewer(&own, &m, 12, off_for(p, off), &thin) ? faces_of(&thin) : faces_of(&m);
        mem_close(&own);
    }
    return all;
}
Craft *vehicle_built(Mem *mem, const RVehicleSpec *s) {
    bool rails = rails_word(s->kind) != NULL;
    double want = (double)(s->tris ? s->tris : 1), few = (double)(rails ? craft_tris(drawn(mem, s, 1.)) : meant(s->kind)) / want;
    // Up to a third can go by thinning what is not seen first; only past that is it drawn with fewer points. With too few its lamps and frames
    // come through its panels, so of what moves the rest goes by thinning again.
    const double coarsest = rails || s->wrecked || !s->whole ? 2.2 : 1.5;
    double coarse = few < 1. ? most(sqrt(few), 0.5) : within(sqrt(few / 1.5), 1., coarsest);
    Craft *b = drawn(mem, s, coarse);
    while ((double)craft_tris(b) > want * 1.55 && coarse < coarsest) { coarse = least(coarse * 1.4, coarsest); b = drawn(mem, s, coarse); }
    bool flies = s->wrecked && !rails && wreck_of(b, word(s->kind), s->seed);
    // A wreck of what flies is skin seen from both sides, which thins badly: with too much of it it is drawn again with fewer points.
    double over = (double)craft_tris(b) / (want * 1.15);
    if (flies && over > 1. && coarse < 2.2) { b = drawn(mem, s, least(coarse * sqrt(over), 2.2)); wreck_of(b, word(s->kind), s->seed); }
    b->fallen |= !s->whole && !s->wrecked && !rails;
    if (s->wrecked) EACH(PartAt, p, b->parts) p->kept.n = 0;       // what was torn has other triangles there
    size_t n = craft_tris(b);
    b->share = least(want * 1.05 / (double)(n ? n : 1), 1.);
    // With much to go a like share of each part makes wedges of its wheels while its panels have plenty. Each gives up what moves its skin least then, and
    // never so much that one sheet comes through the next: where that is not enough it has more triangles than were asked for.
    const float MOST = 0.002f;
    if (b->share < 0.65 && coarsest < 2.) for (b->off = 0.0005f; b->off < MOST && (double)left_of(b, b->off) > want * 1.05;) b->off = b->off * 1.42f < MOST ? b->off * 1.42f : MOST;
    return b;
}
VehicleBones vehicle_bones(const Craft *b) { return b->bones; }
VehiclePoints vehicle_points(const Craft *b) { return b->points; }
size_t vehicle_parts(const Craft *b) { return b->parts.n; }
VehiclePart vehicle_part(const Craft *b, size_t part, Text kind, RVehicleState state) {
    const Part *p = AT(b->parts, part);
    return (VehiclePart){p->bone, vehicle_called(word(kind), state, p->of), p->s.t.n, p->of == WOOD || p->of == DECK};
}
RClipRecipes vehicle_clips(Mem *mem, const Craft *b, Text kind, RSpan span) { return vehicle_moves(mem, b, word(kind), span); }

/// A bevel or a round end that thinning took leaves its points, which look out sideways, to the flat face beside it: shaded round to them that shines like
/// a sheet of metal. A face that turned from its own points is flat again.
static void still_round(Mem *mem, Mesh *m) {
    const Layer *soft = mesh_layer(m, "soft"), *n = mesh_layer(m, "normal");
    if (!soft || !n || soft->by != BY_FACE || n->by != BY_POINT) return;
    Data is = {.kind = OF_F32, .f32 = {0}};
    EACH(float, x, soft->data.f32) PUSH(mem, is.f32, x);
    for (size_t f = 0; f < faces_of(m); f++) {
        V3 p[3], look[3];
        if (AT(m->from, f + 1) - AT(m->from, f) != 3) continue;
        for (uint32_t k = 0; k < 3; k++) { uint32_t v = AT(m->corners, AT(m->from, f) + k); p[k] = AT(m->at, v); look[k] = AT(n->data.v3, v); }
        const V3 way = unit(cross(sub(p[1], p[0]), sub(p[2], p[0])));
        for (int k = 0; k < 3; k++) if (dot(way, look[k]) < 0.57f) AT(is.f32, f) = 0.f;
    }
    mesh_set(mem, m, "soft", BY_FACE, &is);
}

const char *vehicle_mesh(Mem *mem, const Craft *b, size_t part, Fewer fewer, void *of, Mesh *out) {
    if (part >= b->parts.n) return "no such part";
    const Part *p = AT(b->parts, part);
    size_t n = p->s.t.n, bone = 0;
    if (!n) return "there is nothing of it in that stuff";
    *out = shell_mesh(mem, &p->s);
    // Little things keep all they have: there is nothing in them to spare.
    double share = craft_share_of(b, p);
    bool thinned = false;
    if (b->off > 0.f && share < 1. && n >= 40) {
        Mesh thin;
        if (!solid_fewer(mem, out, 12, off_for(p, b->off), &thin)) { *out = thin; thinned = true; }
    } else if (share <= 0.97 && n >= 40) {
        size_t want = place((double)n * share), whole = 0;
        Mesh thin, plain = {0};
        // A plain box has nothing to spare either: with a face less it is a wedge, which one sees into.
        if (b->rolls) {
            Flags boxes = wreck_boxes(mem, out), rest = {0};
            EACH(uint8_t, is, boxes) { PUSH(mem, rest, !is); whole += is; }
            if (whole && (double)(want > whole ? want - whole : 0) > 0.3 * (double)(n - whole)) { plain = mesh_keep(mem, out, boxes); *out = mesh_keep(mem, out, rest); want -= whole; }
            else whole = 0;
        } else if (p->kept.n && p->kept.n < n) {
            Flags kept = {0}, rest = {0};
            SIZED(mem, kept, n);
            FILL(kept, 0);
            EACH(uint32_t, i, p->kept) AT(kept, i) = 1;
            EACH(uint8_t, is, kept) PUSH(mem, rest, !is);
            whole = p->kept.n;
            plain = mesh_keep(mem, out, kept);
            *out = mesh_keep(mem, out, rest);
            want = want > whole ? want - whole : 0;
        }
        if (fewer(of, mem, out, want > 24 ? want : 24, &thin)) { *out = thin; thinned = true; }
        if (whole) mesh_add(mem, out, &plain);
    }
    if (thinned) still_round(mem, out);
    if (b->torn || ((b->fallen || b->off > 0.f) && thinned)) *out = wreck_sound(mem, out, !b->torn);
    // Points at one place are joined when a model is finished, and what is joined cannot move apart: what hangs on each bone stands a
    // few thousandths of a millimetre from the rest.
    while (!craft_is(AT(b->parts, bone)->bone, p->bone)) bone++;
    for (size_t i = 0; i < out->at.n; i++) { V3 *at = &AT(out->at, i); at->c[0] += (float)bone * 4e-6f; at->c[1] += (float)bone * 3e-6f; }
    // And in what is torn, stuffs lie edge on edge any way round: each stands as far from the others.
    if (b->torn) for (size_t i = 0; i < out->at.n; i++) AT(out->at, i).c[2] += (float)p->of * 4e-6f;
    return NULL;
}

const RVehiclePiece *vehicle_of(const RShape *s) {
    while (s->is == SHAPE_SOLID && s->solid->is == SOLID_MOVED) s = &s->solid->moved.of;
    return s->is == SHAPE_SOLID && s->solid->is == SOLID_MODEL && s->solid->model->is == OP_VEHICLE ? &s->solid->model->vehicle : NULL;
}
