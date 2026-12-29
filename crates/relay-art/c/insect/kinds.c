// What kinds there are, and one built: its bones and its parts, no more finely than its triangles allow (insect.h).
#include "insect/kit.h"
#include <float.h>

Mesh form_joined(Mem *mem, const Mesh *of, size_t n);       // c/model's: one mesh of several

const InsectKind insect_KINDS[INSECT_KINDS] = {
    {IS_ANT, "ant", {NULL}, .60, 24000, 3, false, false, "#5a2413", "#2a100a", "#6b2f1a", "#0a0808", "plain", .55, .1},
    {IS_BEETLE, "beetle", {NULL}, .80, 26000, 3, true, false, "#1d3b2a", "#7a5a22", "#17120f", "#0b0a0a", "plain", .85, 0.},
    {IS_BEE, "bee", {"honeybee"}, .50, 26000, 3, true, false, "#c07a14", "#1a120c", "#1c130e", "#120b09", "bands", .45, 1.},
    {IS_WASP, "wasp", {"yellowjacket"}, .60, 26000, 3, true, false, "#d9a312", "#17110d", "#b06a18", "#160b08", "bands", .7, .1},
    {IS_FLY, "fly", {"housefly"}, .45, 24000, 3, true, false, "#2c3a34", "#8b8f86", "#171514", "#7a1710", "stripes", .6, .1},
    {IS_MOTH, "moth", {"silk moth"}, .50, 22000, 3, true, false, "#8a6a48", "#d9c4a0", "#5a4330", "#120d0a", "eyes", .2, 1.},
    {IS_BUTTERFLY, "butterfly", {"monarch"}, .40, 20000, 3, true, false, "#c85a12", "#16100d", "#1a1310", "#1a1210", "veins", .3, .7},
    {IS_DRAGONFLY, "dragonfly", {NULL}, .70, 24000, 3, true, false, "#1b5a6e", "#14100e", "#14110f", "#2c6b3a", "bands", .8, 0.},
    {IS_MANTIS, "mantis", {"praying mantis"}, 1.1, 24000, 2, true, true, "#6f8f35", "#b9b26a", "#7c9a42", "#8f9a58", "plain", .4, 0.},
    {IS_LOCUST, "locust", {"grasshopper"}, .60, 24000, 3, true, false, "#8a7a3a", "#4a3a1e", "#93803f", "#4a2a16", "saddle", .4, 0.},
    {IS_SPIDER, "spider", {"garden spider"}, .90, 28000, 4, false, false, "#33261c", "#8c7452", "#4a3626", "#070606", "leaf", .5, .6},
    {IS_TARANTULA, "tarantula", {"bird spider"}, 1.1, 30000, 4, false, false, "#2a1e18", "#6a4630", "#33241c", "#060505", "plain", .25, 1.},
    {IS_SCORPION, "scorpion", {NULL}, 1.0, 28000, 4, false, true, "#2c2018", "#6a4a24", "#5a3f22", "#060606", "plain", .7, .1},
    {IS_CRAB, "crab", {NULL}, .90, 28000, 4, false, true, "#8c2f18", "#d8a878", "#9a3b1e", "#0a0a0a", "spots", .5, 0.}};
const InsectKind *insect_kind(const char *name) {
    for (int i = 0; i < INSECT_KINDS; i++) { const InsectKind *k = &insect_KINDS[i]; if (!strcmp(k->name, name)) return k; for (int j = 0; j < 4; j++) if (k->also[j] && !strcmp(k->also[j], name)) return k; }
    return NULL;
}
/// Names that are a kind with some of it said otherwise.
const InsectLook insect_LOOKS[INSECT_LOOKS] = {
    {"soldier ant", IS_ANT, .jaws = 1.9, .head = 1.3}, {"stag beetle", IS_BEETLE, .color = "#3a170c", .jaws = 3.6, .head = 1.25}, {"rhino beetle", IS_BEETLE, .color = "#2c1710", .horn = 1.}, {"ladybird", IS_BEETLE, .color = "#b3180b", .second = "#0c0908", .limbs = "#120c0a", .pattern = "spots", .legs = .8, .shine = .92},
    {"scarab", IS_BEETLE, .color = "#1d7a4c", .second = "#7a5a22", .limbs = "#14251c", .metal = .85, .shine = .9}, {"bumblebee", IS_BEE, .color = "#d29a1c", .hair = 1.5, .thick = 1.15}, {"hornet", IS_WASP, .color = "#c27a14", .second = "#35130a", .long_ = .8, .jaws = 1.3},
    {"morpho", IS_BUTTERFLY, .color = "#1746b8", .metal = .7}, {"luna moth", IS_MOTH, .color = "#a6c98c", .second = "#e8dfc0"}, {"cricket", IS_LOCUST, .color = "#2a1a10", .second = "#5a3a1e", .limbs = "#33200f", .pattern = "plain", .shine = .6}, {"black widow", IS_SPIDER, .color = "#090706", .second = "#b3120a", .limbs = "#0b0908", .pattern = "hourglass", .shine = .95, .hair = -1.},
    {"emperor scorpion", IS_SCORPION, .color = "#0d0f12", .second = "#1c2026", .limbs = "#14161a", .claws = 1.35, .thick = 1.15}, {"king crab", IS_CRAB, .color = "#8a2416", .second = "#c98a6a", .limbs = "#8f2c1a", .legs = 1.35, .spikes = 2.2}};
const InsectLook *insect_look(const char *name) { for (int i = 0; i < INSECT_LOOKS; i++) if (!strcmp(insect_LOOKS[i].name, name)) return &insect_LOOKS[i]; return NULL; }
const InsectKind *insect_of_kind(const RInsect *r) { for (int i = 0; i < INSECT_KINDS; i++) if (recipe_is(r->kind, insect_KINDS[i].name)) return &insect_KINDS[i]; give_up("an insect of no kind"); }
RInsect insect_usual(const InsectKind *k) {
    return (RInsect){.kind = recipe_words(k->name), .long_ = k->long_, .legs = 1., .thick = 1., .head = 1., .jaws = 1., .feelers = 1., .abdomen = 1., .wings = k->flies ? 1. : 0., .claws = 1., .spikes = 1., .hair = k->hair, .tris = k->tris};
}

const char *insect_stuff_name(InsectStuff s) {
    static const char *const N[INSECT_STUFFS] = {"Shell", "Case", "Limb", "Under", "Fuzz", "Wing", "Claw", "Joint", "Eye", "Bristle"};
    if (s >= INSECT_STUFFS) give_up("an insect: no such stuff");
    return N[s];
}

static InsectBuilt *works(Mem *m, const RInsect *r, float fine) {
    size_t cap = 0; InsectBuilt *out = mem_grow(m, NULL, &cap, 1, sizeof *out); Bug b = {.m = m, .r = r, .out = out, .fine = fine, .size = 1.f};
    switch (insect_of_kind(r)->is) {
        case IS_ANT: insect_ant(&b); break; case IS_BEETLE: insect_beetle(&b); break; case IS_BEE: insect_bee(&b, false); break; case IS_WASP: insect_bee(&b, true); break; case IS_FLY: insect_fly(&b); break;
        case IS_MOTH: insect_scaled(&b, true); break; case IS_BUTTERFLY: insect_scaled(&b, false); break; case IS_DRAGONFLY: insect_dragonfly(&b); break; case IS_MANTIS: insect_mantis(&b); break; case IS_LOCUST: insect_locust(&b); break;
        case IS_SPIDER: insect_spider(&b, false); break; case IS_TARANTULA: insect_spider(&b, true); break; case IS_SCORPION: insect_scorpion(&b); break; case IS_CRAB: insect_crab(&b); break;
    }
    return out;
}
size_t insect_faces(const InsectBuilt *b) { size_t n = 0; for (size_t i = 0; i < b->parts.n; i++) n += b->parts.p[i].tris.n; return n; }
float insect_ground(const InsectBuilt *b) {
    float low = FLT_MAX;
    for (size_t i = 0; i < b->legs.n; i++) low = leastf(low, Z(b->legs.p[i].tip));
    for (size_t i = 0; i < b->parts.n; i++) if (!strncmp(b->parts.p[i].bone, "foot_", 5)) for (size_t j = 0; j < b->parts.p[i].pts.n; j++) low = leastf(low, Z(b->parts.p[i].pts.p[j]));
    return low;
}
const InsectBuilt *insect_built(Mem *m, const RInsect *r) {
    static const float FINE[] = {2.6f, 2.2f, 1.9f, 1.65f, 1.45f, 1.3f, 1.15f, 1.f, 0.9f, 0.8f, 0.7f, 0.6f, 0.5f, 0.44f, 0.36f, 0.3f, 0.24f};
    float fine = 0.24f;
    // What it is too fine at is made to one side and thrown away.
    for (size_t i = 0; i + 1 < COUNT(FINE); i++) { Mem work; mem_open(&work); size_t faces = insect_faces(works(&work, r, FINE[i])); mem_close(&work); if (faces <= r->tris) { fine = FINE[i]; break; } }
    InsectBuilt *o = works(m, r, fine); insect_haired(m, r, o); float k = s_of(r->long_), low = 0.f;
    // The ground is where its feet came to: under the legs that are longer it stands higher.
    if (o->legs.n) low = insect_ground(o);
    V3 by = v3(0.f, 0.f, -low); o->scale = k; o->high = -low * k;
#define SET_(p_) ((p_) = mul(add(p_, by), k))
    for (size_t i = 0; i < o->bones.n; i++) { if (!o->bones.p[i].parent) Z(o->bones.p[i].at) = low; SET_(o->bones.p[i].at); }
    for (size_t i = 0; i < o->parts.n; i++) for (size_t j = 0; j < o->parts.p[i].pts.n; j++) SET_(o->parts.p[i].pts.p[j]);
    for (size_t i = 0; i < o->legs.n; i++) { InsectLeg *l = &o->legs.p[i]; SET_(l->hip); SET_(l->knee); SET_(l->ankle); SET_(l->tip); for (size_t j = 0; j < l->n; j++) l->long_[j] *= k; }
    for (size_t i = 0; i < o->wings.n; i++) SET_(o->wings.p[i].at);
    for (size_t i = 0; i < o->spots.n; i++) { SET_(o->spots.p[i]); o->spot_r.p[i] *= k; }
#undef SET_
    return o;
}

static Mesh meshed(Mem *m, const InsectPart *p) {
    Mesh o = mesh_of_tris(m, p->pts, p->tris); Floats none = {0}; SIZED(m, none, p->tris.n);
    Data d[4] = {{.kind = OF_F32, .f32 = p->along}, {.kind = OF_F32, .f32 = p->across}, {.kind = OF_F32, .f32 = p->ring}, {.kind = OF_F32, .f32 = none}};
    mesh_set(m, &o, "mark:insect.along", BY_POINT, &d[0]); mesh_set(m, &o, "mark:insect.across", BY_POINT, &d[1]); mesh_set(m, &o, "mark:insect.ring", BY_POINT, &d[2]); mesh_set(m, &o, "wear", BY_FACE, &d[3]);
    if (p->ways.n) { Floats soft = {0}; SIZED(m, soft, p->tris.n); FILL(soft, 1.f); Data w = {.kind = OF_V3, .v3 = p->ways}, s = {.kind = OF_F32, .f32 = soft}; mesh_set(m, &o, "normal", BY_POINT, &w); mesh_set(m, &o, "soft", BY_FACE, &s); }
    return o;
}
LIST(Mesh, Meshes);
bool insect_make(Mem *m, uint32_t piece, const InsectBuilt *b, unsigned threads, Mesh *out, const char **why) {
    (void)threads;
    if (piece < INSECT_WHOLE) {
        if (piece >= b->parts.n) { *why = "no such part"; return false; }
        *out = meshed(m, &b->parts.p[piece]); return true;
    }
    Meshes all = {0};
    for (size_t i = 0; i < b->parts.n; i++) if ((uint32_t)b->parts.p[i].stuff == piece - INSECT_WHOLE) { Mesh one = meshed(m, &b->parts.p[i]); PUSH(m, all, one); }
    if (!all.n) { *why = "there is nothing of it in that stuff"; return false; }
    *out = all.n == 1 ? all.p[0] : form_joined(m, all.p, all.n);
    return true;
}
const RInsect *insect_of(const RShape *s) {
    if (s->is != SHAPE_SOLID || s->solid->is != SOLID_MODEL || s->solid->model->is != OP_FORGED) return NULL;
    const RForgedThing *t = &s->solid->model->forged.what;
    return t->is == FORGED_THING_INSECT ? &t->insect->insect : NULL;
}
