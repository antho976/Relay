// What kinds there are, and one built: its bones and its parts, no more finely than its triangles allow. src/mech/robot.rs and what of
// src/mech/mod.rs makes the meshes, in C.
#include "mech/kit.h"

Mesh form_joined(Mem *mem, const Mesh *of, size_t n);       // c/model's: one mesh of several

const MechKind mech_KINDS[4] = {
    {"drone", {"quad", "flier"}, 0.36, 49000}, {"spider", {"crawler"}, 0.90, 130000}, {"humanoid", {"android", "soldier"}, 1.9, 72000}, {"mech", {"walker"}, 8., 115000}};
const MechKind *mech_kind(const char *name) {
    for (int i = 0; i < 4; i++) { const MechKind *k = &mech_KINDS[i]; if (!strcmp(k->name, name) || (k->also[0] && !strcmp(k->also[0], name)) || (k->also[1] && !strcmp(k->also[1], name))) return k; }
    return NULL;
}
uint32_t mech_least(const char *kind) { return !strcmp(kind, "drone") ? 13000 : !strcmp(kind, "spider") ? 31000 : !strcmp(kind, "humanoid") ? 23000 : 27000; }

const MechStuff mech_STUFFS[MECH_STUFFS] = {MECH_GLASS, MECH_ARMOR, MECH_TRIM, MECH_FRAME, MECH_STEEL, MECH_RUBBER, MECH_DARK, MECH_MARK, MECH_LENS, MECH_GLOW};
const char *mech_stuff_name(MechStuff s) {
    switch (s) {
        case MECH_ARMOR: return "Armor"; case MECH_TRIM: return "Trim"; case MECH_FRAME: return "Frame"; case MECH_STEEL: return "Steel"; case MECH_RUBBER: return "Rubber";
        case MECH_DARK: return "Dark"; case MECH_MARK: return "Mark"; case MECH_LENS: return "Lens"; case MECH_GLASS: return "Glass"; case MECH_GLOW: return "Glow";
        case MECH_STUFFS: break;
    }
    give_up("a robot: no such stuff");
}

static Kit works(Mem *m, const RRobot *r, const ForgeNeeds *needs, float fine) {
    // Each is drawn at one height, and is as large as asked.
    bool drone = recipe_is(r->kind, "drone"), spider = recipe_is(r->kind, "spider"), person = recipe_is(r->kind, "humanoid"); float own = drone ? 0.36f : spider ? 0.90f : person ? 1.8f : 8.f;
    Kit k = chassis_new(m, needs, fine, (float)r->height / own); const char *number = rig_words(m, "%.*s", (int)r->number.n, r->number.p);
    k.tall = own;
    if (drone) chassis_drone(&k, number); else if (spider) chassis_spider(&k, number, r->legs); else if (person) chassis_android(&k, number); else chassis_walker(&k, number);
    return k;
}
/// By what holds it, a bone by its name before every hose, and then by its stuff.
static bool sooner(const KitPart *a, const KitPart *b) {
    if (!a->on.bone != !b->on.bone) return a->on.bone != NULL;
    int c = a->on.bone ? strcmp(a->on.bone, b->on.bone) : (a->on.free > b->on.free) - (a->on.free < b->on.free);
    return c ? c < 0 : a->stuff < b->stuff;
}
const MechBuilt *mech_built(Mem *m, const RRobot *r, const ForgeNeeds *needs) {
    static const float FINE[] = {1.5f, 1.25f, 1.f, 0.9f, 0.8f, 0.7f, 0.6f, 0.55f, 0.44f, 0.36f, 0.28f, 0.22f};
    size_t cap = 0; MechBuilt *out = mem_grow(m, NULL, &cap, 1, sizeof *out); Mem work; float fine = 0.22f;
    // What it is too fine at is made to one side and thrown away.
    for (size_t i = 0; i + 1 < COUNT(FINE); i++) {
        mem_open(&work); Kit k = works(&work, r, needs, FINE[i]); size_t faces = chassis_faces(&k); mem_close(&work);
        if (faces <= r->tris) { fine = FINE[i]; break; }
    }
    Kit k = works(m, r, needs, fine); *out = (MechBuilt){.bones = k.bones, .soot = k.soot};
    for (size_t i = 0; i < k.bones.n; i++) { MechBone *b = &out->bones.p[i]; b->at = mul(b->at, k.scale); b->sink = mul(b->sink, k.scale); }
    for (size_t i = 1; i < k.parts.n; i++) { KitPart x = k.parts.p[i]; size_t j = i; for (; j && sooner(&x, &k.parts.p[j - 1]); j--) k.parts.p[j] = k.parts.p[j - 1]; k.parts.p[j] = x; }
    for (size_t i = 0; i < k.parts.n; i++) { const KitPart *p = &k.parts.p[i]; PUSH(m, out->parts, ((MechPart){p->on.bone, p->stuff, p->skin.pts, p->skin.tris, p->skin.used})); }
    return out;
}

const char *mech_made_of(const RRobotPiece *p, const MechBuilt *b) {
    if (p->piece >= MECH_WHOLE) return p->piece - MECH_WHOLE < MECH_STUFFS ? mech_stuff_name((MechStuff)(p->piece - MECH_WHOLE)) : "Armor";
    return p->piece < b->parts.n ? mech_stuff_name(b->parts.p[p->piece].stuff) : "Armor";
}
static Mesh meshed(Mem *m, const MechPart *p, unsigned threads) {
    Mesh o = mesh_of_tris(m, p->pts, p->tris); bool any = false; Floats none = {0}; SIZED(m, none, p->tris.n);
    for (size_t i = 0; i < p->used.n; i++) any |= p->used.p[i] > 0.f;
    Data used = {.kind = OF_F32, .f32 = p->used}, wear = {.kind = OF_F32, .f32 = none};
    if (any) mesh_set(m, &o, "mark:use", BY_POINT, &used);
    mesh_set(m, &o, "wear", BY_FACE, &wear);
    return mesh_weld(m, &o, 1e-6f, threads);
}
bool mech_make(Mem *m, uint32_t piece, const MechBuilt *b, unsigned threads, Mesh *out, const char **why) {
    if (piece < MECH_WHOLE) {
        if (piece >= b->parts.n) { *why = "no such part"; return false; }
        *out = meshed(m, &b->parts.p[piece], threads); return true;
    }
    MechMeshes all = {0};
    for (size_t i = 0; i < b->parts.n; i++) if ((uint32_t)b->parts.p[i].stuff == piece - MECH_WHOLE) { Mesh one = meshed(m, &b->parts.p[i], threads); PUSH(m, all, one); }
    size_t faces = 0; for (size_t i = 0; i < all.n; i++) faces += faces_of(&all.p[i]);
    if (!faces) { *why = "there is nothing of it in that stuff"; return false; }
    *out = all.n == 1 ? all.p[0] : form_joined(m, all.p, all.n);
    return true;
}
const RRobot *mech_of(const RShape *s) {
    if (s->is != SHAPE_SOLID || s->solid->is != SOLID_MODEL || s->solid->model->is != OP_FORGED) return NULL;
    const RForgedThing *t = &s->solid->model->forged.what;
    return t->is == FORGED_THING_ROBOT ? &t->robot->robot : NULL;
}
