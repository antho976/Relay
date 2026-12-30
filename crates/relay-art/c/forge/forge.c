// src/forge/mod.rs in C: a thing's stuffs, and the mesh of the part that is of one of them.
#include "forge/in.h"
#include "file/json.h"
#include "forge/forge.h"
#include "forge/belay.h"
#include "star/star.h"

static const char *const SWORD[] = {"Blade", "Steel", "Grip", "Wire", "Brass"}, *const FITTING[] = {"Iron", "Brass"},
    *const SCABBARD[] = {"Scabbard", "Brass", "Strap", "Thread", "Blade", "Steel", "Grip", "Wire"},
    *const HIDE[] = {"Strap", "Brass", "Thread"}, *const WEB[] = {"Webbing", "Steel", "Thread"}, *const CARVED[] = {"Wood"}, *const ROLLED[] = {"Roll"}, *const MOULDED[] = {"Plastic"}, *const CAST[] = {"Steel"};
static bool moulded(const RLatch *l) { Latch o; return latch_of(l->kind, (float)l->wide, (float)l->thick, &o) && o.plastic; }

/// Its stuffs by name, whether there is anything of them or not.
static size_t names(const RForgedThing *t, const char *const **out) {
    switch (t->is) {
    case FORGED_THING_SWORD: *out = SWORD; return COUNT(SWORD);
    case FORGED_THING_SCABBARD: *out = SCABBARD; return t->scabbard->holds ? COUNT(SCABBARD) : 4;
    case FORGED_THING_FITTING: *out = FITTING; return COUNT(FITTING);
    case FORGED_THING_CHIMNEY: *out = WICK_MATS; return 2;
    case FORGED_THING_GAUGE: return gauge_mats(&t->gauge, out);
    case FORGED_THING_CARRY: return carry_mats(&t->carry, out);
    case FORGED_THING_STRAP: *out = t->strap->web ? WEB : HIDE; return 3;
    case FORGED_THING_BLADE: case FORGED_THING_WING: *out = THORN_MATS; return 1;
    case FORGED_THING_CLUSTER: *out = THORN_MATS; return IS(t->cluster.gem, "none") || IS(t->cluster.kind, "crescent") ? 1 : 2;
    case FORGED_THING_CHARM: return charm_mats(&t->charm, out);
    case FORGED_THING_CARVING: *out = CARVED; return 1;
    case FORGED_THING_WORKS: return works_mats(&t->works, out);
    case FORGED_THING_ROLLED: *out = ROLLED; return 1;
    case FORGED_THING_LATCH: *out = moulded(&t->latch) ? MOULDED : CAST; return 1;
    default: return 0;
    }
}

static bool there(const RForgedThing *t, const char *n) {
    if (t->is == FORGED_THING_SWORD) return strcmp(n, "Wire") || IS(t->sword->wrap, "wire");
    if (t->is == FORGED_THING_SCABBARD) {
        const RScabbard *c = t->scabbard;
        switch (WHICH(((Text){n, strlen(n)}), "Strap", "Thread", "Blade", "Steel", "Grip", "Wire")) {
        case 0: return !IS(c->hang, "none");
        case 1: return IS(c->hang, "hanger");
        case 2: case 3: case 4: return c->holds;
        case 5: return c->holds && IS(c->sword.wrap, "wire");
        default: return true;
        }
    }
    if (t->is == FORGED_THING_WORKS) return strcmp(n, "Flame") || !(t->works.is == WORKS_BURNER && t->works.burner.flame <= 0.);
    if (t->is == FORGED_THING_STRAP) {
        const RLash *s = t->strap;
        return !strcmp(n, "Brass") || !strcmp(n, "Steel") ? IS(s->ends, "rivets") || s->buckle.is : strcmp(n, "Thread") || s->sewn || IS(s->ends, "loops");
    }
    return true;
}

static char *words_of(Mem *m, Text t) { size_t cap = 0; char *p = mem_grow(m, NULL, &cap, t.n + 1, 1); copy(p, t.p, t.n); return p; }
/// What a recipe says of a gun, as the files that know nothing of recipes take it.
Gun gun_said(Mem *m, const RGun *g) {
    #define SAID(t) ({ Text t_ = (t); char *p_ = words_of(m, t_); (const char *)p_; })
    Gun o = {.kind = SAID(g->kind), .length = g->length, .barrel = SAID(g->barrel), .stock = SAID(g->stock), .grip = SAID(g->grip), .detail = SAID(g->detail), .only = g->only.is ? SAID(g->only.v) : NULL,
        .finish = SAID(g->finish), .wear = g->wear, .seed = g->seed};
    for (size_t i = 0; i < g->fit.n && o.fits < COUNT(o.fit); i++) o.fit[o.fits++] = SAID(g->fit.p[i]);
    #undef SAID
    return o;
}

ForgeMats forge_mats(Mem *m, const RForgedThing *t) {
    ForgeMats out = {0};
    if (t->is == FORGED_THING_WOOD) {
        bool has[2]; size_t n = wood_boards(t->wood, has);
        for (size_t i = 0; i < n; i++) PUSH(m, out, (ForgeMat){(uint8_t)i, "Wood"});
        for (size_t i = 0; i < 2; i++) if (has[i]) PUSH(m, out, (ForgeMat){(uint8_t)(n + i), FITTING[i]});
        return out;
    }
    if (t->is == FORGED_THING_GUN) {
        Gun g = gun_said(m, t->gun); GunStuffs all = gun_stuffs(m, &g);
        for (size_t i = 0; i < COUNT(GUN_MATS); i++) for (size_t k = 0; k < all.n; k++) if (!strcmp(all.p[k].mat, GUN_MATS[i])) { PUSH(m, out, (ForgeMat){(uint8_t)i, GUN_MATS[i]}); break; }
        return out;
    }
    if (t->is == FORGED_THING_ARM) { (void)arm_mats(m, t->arm, &out); return out; }
    if (t->is == FORGED_THING_BELAY) { const char *all[4]; belay_names(t->belay, all); for (size_t i = 0; i < COUNT(all); i++) if (all[i]) PUSH(m, out, (ForgeMat){(uint8_t)i, all[i]}); return out; }
    const char *const *all = NULL; size_t n = names(t, &all);
    for (size_t i = 0; i < n; i++) if (there(t, all[i])) PUSH(m, out, (ForgeMat){(uint8_t)i, all[i]});
    return out;
}

const char *forge_hangs(const RForgedThing *t) {
    if (t->is == FORGED_THING_CARRY) return t->carry.is == CARRY_POUCH ? "pouch" : t->carry.is == CARRY_FLASK ? "flask" : "quiver";
    if (t->is == FORGED_THING_CHARM) return IS(t->charm.kind, "tassel") ? "tassel" : "medallion";
    return t->is == FORGED_THING_SCABBARD && !IS(t->scabbard->hang, "none") ? "scabbard" : NULL;
}

static Why made(Mem *m, const RForged *f, const ForgeNeeds *by, Mesh *out) {
    const RForgedThing *t = &f->what;
    Loft o[9]; for (size_t i = 0; i < COUNT(o); i++) o[i] = loft_new(m);
    const char *const *all = NULL; size_t n = names(t, &all), part = f->part;
    switch (t->is) {
    case FORGED_THING_WOOD: {
        Loft k = wood_part(m, t->wood, part);
        if (loft_none(&k)) return "there is no such board in it";
        *out = loft_mesh(&k, by->threads);
        return NULL;
    }
    case FORGED_THING_ARM: return arm_mesh(m, t->arm, f->part, by->threads, out);
    case FORGED_THING_GUN: {
        Gun g = gun_said(m, t->gun); GunWriter w = {by->of, by->written};
        return f->part < COUNT(GUN_MATS) ? gun_make(m, &g, GUN_MATS[f->part], &w, by->threads, out) : "no such part";
    }
    case FORGED_THING_SWORD: blade_parts(t->sword, o); break;
    case FORGED_THING_SCABBARD: blade_scabbard(t->scabbard, o); loft_add(&o[1], &o[8], loft_places(&o[8])); break;        // one stuff, one part: its brass and the sword's
    case FORGED_THING_FITTING: fit_parts(&t->fitting, o); break;
    case FORGED_THING_CHIMNEY: wick_parts(&t->chimney, o); break;
    case FORGED_THING_GAUGE: gauge_parts(&t->gauge, by, o); break;
    case FORGED_THING_CARRY: carry_parts(&t->carry, o); break;
    case FORGED_THING_STRAP: girth_parts(t->strap, o); break;
    case FORGED_THING_WORKS: works_parts(&t->works, by, o); break;
    case FORGED_THING_BLADE: thorn_onto(t->blade, o); break;
    case FORGED_THING_WING: thorn_wing(&t->wing, o); break;
    case FORGED_THING_CLUSTER: n = 2; thorn_cluster(&t->cluster, o); break;      // its stone is asked for even when it has none
    case FORGED_THING_CHARM: charm_parts(&t->charm, o); break;
    case FORGED_THING_BELAY: {
        // Between places in the air.
        Why why = t->belay->cord ? hitch_cord(o, t->belay, NULL) : belay_strap(o, t->belay, NULL);
        if (why) return why;
        if (part >= 4 || loft_none(&o[part])) return "there is nothing of it in that stuff";
        *out = loft_mesh(&o[part], by->threads);
        return NULL;
    }
    case FORGED_THING_ROLLED: swathe_roll(o, &t->rolled); break;
    case FORGED_THING_LATCH: { const Lie flat = {NO_AXIS, AXIS_X, AXIS_Y}; latch_make(o, t->latch.kind, &flat, (float)t->latch.wide, (float)t->latch.thick); break; }
    case FORGED_THING_CARVING: carve_skin(&t->carving, by->threads, o); break;
    default: return "not in C yet";                            // a robot, which make/forged.c makes before it asks here
    }
    if (part >= n) return "no such part";
    if (loft_none(&o[part])) return "there is nothing of it in that stuff";
    *out = loft_mesh(&o[part], by->threads);
    const char *stuff = part < names(t, &all) && there(t, all[part]) ? all[part] : "", *mark = !strcmp(stuff, "Blade") ? "mark:ground" : t->is == FORGED_THING_GAUGE && (!strcmp(stuff, "Ink") || !strcmp(stuff, "White")) ? "mark:print" : NULL;
    if (mark) mesh_set(m, out, mark, BY_POINT, &(Data){.kind = OF_F32, .f32 = FLOATS(out->at.n, i, 1.f)});
    return NULL;
}

/// Every other part of it is made on the way, and each nail by itself: all of that goes at once, or a chest leaves 90 MB for each part.
const char *forge_make(Mem *m, const RForged *f, const ForgeNeeds *by, Mesh *out) {
    Mem own; mem_open(&own);
    Mesh o = {0}; Why why = made(&own, f, by, &o);
    if (why) why = solid_why(m, "%s", why); else *out = mesh_copy(m, &o);
    mem_close(&own);
    return why;
}

const char *forge_tied(Mem *m, const RTie *t, const Mesh *on, const ForgeNeeds *by, Mesh *out) { return tie_make(m, t, on, by->threads, out); }
const char *forge_fastened(Mem *m, const RFasten *f, const Mesh *a, const Mesh *b, const ForgeNeeds *by, Mesh *out) { return fasten_make(m, f, a, b, by->threads, out); }

// ---- a gun that moves
/// A number as a person writes it, never with a power of ten: `{}`.
static Text shown(Mem *m, double x) {
    char t[REAL_ROOM]; size_t n = real_text(x, t);
    char digits[REAL_ROOM]; int many = 0, point = -1, power = 0; bool under = n && t[0] == '-';
    for (size_t i = under; i < n; i++) {
        if (t[i] == '.') point = many;
        else if (t[i] == 'e') { bool less = i + 1 < n && t[i + 1] == '-'; for (i += less || t[i + 1] == '+' ? 2 : 1; i < n; i++) power = power * 10 + (t[i] - '0'); if (less) power = -power; }
        else digits[many++] = t[i];
    }
    if (point < 0) point = many;
    int first = 0;                                                          // no noughts before the first digit nor after the last
    while (first < many && digits[first] == '0') first++;
    point += power - first;
    while (many > first && digits[many - 1] == '0') many--;
    if (many && star_tie_below(x, many - first - point)) digits[many - 1]++;         // halfway between two the Rust's own printing takes the upper and serde the even
    struct { char *p; size_t n, cap; } o = {0};
    if (under) PUSH(m, o, '-');
    if (point <= 0) PUSH(m, o, '0');
    for (int k = 0; k < point; k++) PUSH(m, o, first + k < many ? digits[first + k] : '0');
    if (first + most(point, 0) < many) {
        PUSH(m, o, '.');
        for (int k = point; k < 0; k++) PUSH(m, o, '0');
        for (int k = first + (point > 0 ? point : 0); k < many; k++) PUSH(m, o, digits[k]);
    }
    return (Text){o.p, o.n};
}
Text forge_real(Mem *m, double x) { return shown(m, x); }
RBoneRecipes forge_gun_bones(Mem *m, const RGun *of, RSpan span) {
    Gun g = gun_said(m, of); GunFrame f = gun_frame(m, &g); RBoneRecipes out = {0};
    for (size_t i = 0; i < f.joints.n; i++) {
        const GunJoint *j = &f.joints.p[i];
        RBoneRecipe b = {.name = recipe_words(j->name), .at = {.is = SPOT_AT, .at = gun_place(j->at, f.hold)}, .span = span};
        if (*j->parent) b.parent = (RTextOpt){true, recipe_words(j->parent)};
        PUSH(m, out, b);
    }
    for (size_t i = 0; i < f.points.n; i++) {
        const GunPoint *p = &f.points.p[i];
        D3 on = {0};
        for (size_t k = 0; k < f.joints.n; k++) if (like(f.joints.p[k].name, p->bone)) { on = f.joints.p[k].at; break; }
        D3 at = gun_place(p->at, on);
        Text x = shown(m, at.c[0]), y = shown(m, at.c[1]), z = shown(m, at.c[2]);
        const char *said = solid_why(m, "%s+%.*s,%.*s,%.*s", p->bone, (int)x.n, x.p, (int)y.n, y.p, (int)z.n, z.p);
        PUSH(m, out, (RBoneRecipe){.name = recipe_words(p->name), .parent = {true, recipe_words(p->bone)}, .at = {.is = SPOT_ON, .on = recipe_words(said)}, .rot = p->rot, .socket = true, .span = span});
    }
    return out;
}
ForgeStuffs forge_gun_stuffs(Mem *m, const RGun *of) {
    Gun g = gun_said(m, of); GunStuffs all = gun_stuffs(m, &g); ForgeStuffs out = {0};
    for (size_t k = 0; k < all.n; k++) for (size_t i = 0; i < COUNT(GUN_MATS); i++) if (like(all.p[k].mat, GUN_MATS[i])) { PUSH(m, out, (ForgeStuff){all.p[k].bone, all.p[k].mat, (uint8_t)i}); break; }
    return out;
}
RClipRecipe forge_gun_clip(Mem *m, const RGun *of, const char *which, RSpan span) { Gun g = gun_said(m, of); GunFrame f = gun_frame(m, &g); return gun_clip(m, &g, &f, which, span); }
RHullBoxs forge_gun_hulls(Mem *m, const RGun *of) {
    Gun g = gun_said(m, of); GunFrame f = gun_frame(m, &g);
    return EACH_OF(RHullBoxs, b, f.boxes, (RHullBox){.size = d3(b.size.c[1] * 0.001, b.size.c[0] * 0.001, b.size.c[2] * 0.001), .xf = xf_at(gun_place(b.at, f.hold), d3(b.lean, 0., 0.))});
}
bool forge_gun_spot(Mem *m, const RGun *of, const char *name, D3 *out, const char **bone) {
    Gun g = gun_said(m, of); GunFrame f = gun_frame(m, &g);
    for (size_t i = 0; i < f.points.n; i++) if (like(f.points.p[i].name, name)) { *out = gun_place(f.points.p[i].at, f.hold); if (bone) *bone = f.points.p[i].bone; return true; }
    if (!like(name, "butt") || like(g.stock, "none")) return false;
    // The box that reaches furthest back, at its end.
    double far = 0.;
    for (size_t i = 0; i < f.boxes.n; i++) { const GunBox *b = &f.boxes.p[i]; D3 at = gun_place(b->at, f.hold); double end = at.c[1] + b->size.c[0] * 0.0005; if (end > far) { far = end; *out = d3(0., end, at.c[2]); } }
    return far > 0.12;
}
/// Its stuffs, those there is anything of, in the order they are numbered.
static size_t has(Mem *m, const RGun *of, const char *out[COUNT(GUN_MATS)]) {
    RForgedThing t = {.is = FORGED_THING_GUN, .gun = (void *)of};
    ForgeMats all = forge_mats(m, &t);
    for (size_t i = 0; i < all.n; i++) out[i] = all.p[i].name;
    return all.n;
}
RTextMats forge_gun_paint(Mem *m, const RGun *of) {
    const char *of_[COUNT(GUN_MATS)]; size_t n = has(m, of, of_);
    Gun g = gun_said(m, of); GunFrame f = gun_frame(m, &g);
    return gun_paint(m, &g, &f, of_, n);
}
RTexture forge_gun_texture(Mem *m, const RGun *of, uint32_t size, RSpan span) {
    const char *of_[COUNT(GUN_MATS)]; size_t n = has(m, of, of_);
    Gun g = gun_said(m, of); GunFrame f = gun_frame(m, &g);
    return gun_texture(m, &g, &f, of_, n, size, span);
}
/// For the test: one of the above as the Rust prints it.
Text forge_gun_told(Mem *m, const RForgedThing *t, int which) {
    const RGun *g = t->gun; RSpan none = {0};
    if (which < 3) { RClipRecipe c = forge_gun_clip(m, g, GUN_CLIPS[which], none); return recipe_debug(m, recipe_way_RClipRecipe(), &c); }
    if (which == 3) { RTexture c = forge_gun_texture(m, g, 0, none); return recipe_debug(m, recipe_way_RTexture(), &c); }
    struct { char *p; size_t n, cap; } o = {0};
    RBoneRecipes b = forge_gun_bones(m, g, none); RHullBoxs h = forge_gun_hulls(m, g); ForgeStuffs s = forge_gun_stuffs(m, g);
    #define SAY(t_) do { Text x_ = t_; for (size_t i_ = 0; i_ < x_.n; i_++) PUSH(m, o, x_.p[i_]); PUSH(m, o, '\n'); } while (0)
    for (size_t i = 0; i < b.n; i++) SAY(recipe_debug(m, recipe_way_RBoneRecipe(), &b.p[i]));
    for (size_t i = 0; i < h.n; i++) SAY(recipe_debug(m, recipe_way_RHullBox(), &h.p[i]));
    for (size_t i = 0; i < s.n; i++) SAY(recipe_words(solid_why(m, "%s %s", s.p[i].joint, s.p[i].mat)));
    #undef SAY
    return (Text){o.p, o.n};
}
