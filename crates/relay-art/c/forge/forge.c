// src/forge/mod.rs in C: a thing's stuffs, and the mesh of the part that is of one of them.
#include "forge/in.h"
#include "forge/forge.h"

static const char *const SWORD[] = {"Blade", "Steel", "Grip", "Wire", "Brass"}, *const FITTING[] = {"Iron", "Brass"},
    *const SCABBARD[] = {"Scabbard", "Brass", "Strap", "Thread", "Blade", "Steel", "Grip", "Wire"},
    *const HIDE[] = {"Strap", "Brass", "Thread"}, *const WEB[] = {"Webbing", "Steel", "Thread"}, *const CARVED[] = {"Wood"};

/// Its stuffs by name, whether there is anything of them or not.
static size_t names(const RForgedThing *t, const char *const **out) {
    switch (t->is) {
    case FORGED_THING_SWORD: *out = SWORD; return COUNT(SWORD);
    case FORGED_THING_SCABBARD: *out = SCABBARD; return t->scabbard->holds ? COUNT(SCABBARD) : 4;
    case FORGED_THING_FITTING: *out = FITTING; return COUNT(FITTING);
    case FORGED_THING_CHIMNEY: *out = LAMP_MATS; return 2;
    case FORGED_THING_GAUGE: return gauge_mats(&t->gauge, out);
    case FORGED_THING_CARRY: return carry_mats(&t->carry, out);
    case FORGED_THING_STRAP: *out = t->strap->web ? WEB : HIDE; return 3;
    case FORGED_THING_BLADE: case FORGED_THING_WING: *out = HORN_MATS; return 1;
    case FORGED_THING_CLUSTER: *out = HORN_MATS; return IS(t->cluster.gem, "none") || IS(t->cluster.kind, "crescent") ? 1 : 2;
    case FORGED_THING_CHARM: return charm_mats(&t->charm, out);
    case FORGED_THING_CARVING: *out = CARVED; return 1;
    case FORGED_THING_WORKS: return works_mats(&t->works, out);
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
static Gun gun_said(Mem *m, const RGun *g) {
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
        bool has[2]; size_t n = wood_boards(m, t->wood, has);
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
    const char *const *all = NULL; size_t n = names(t, &all);
    for (size_t i = 0; i < n; i++) if (there(t, all[i])) PUSH(m, out, (ForgeMat){(uint8_t)i, all[i]});
    return out;
}

const char *forge_hangs(const RForgedThing *t) {
    if (t->is == FORGED_THING_CARRY) return t->carry.is == CARRY_POUCH ? "pouch" : t->carry.is == CARRY_FLASK ? "flask" : "quiver";
    if (t->is == FORGED_THING_CHARM) return IS(t->charm.kind, "tassel") ? "tassel" : "medallion";
    return t->is == FORGED_THING_SCABBARD && !IS(t->scabbard->hang, "none") ? "scabbard" : NULL;
}

const char *forge_make(Mem *m, const RForged *f, const ForgeNeeds *by, Mesh *out) {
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
    case FORGED_THING_CHIMNEY: lamp_parts(&t->chimney, o); break;
    case FORGED_THING_GAUGE: gauge_parts(&t->gauge, by, o); break;
    case FORGED_THING_CARRY: carry_parts(&t->carry, o); break;
    case FORGED_THING_STRAP: lash_parts(t->strap, o); break;
    case FORGED_THING_WORKS: works_parts(&t->works, by, o); break;
    case FORGED_THING_BLADE: horn_onto(t->blade, o); break;
    case FORGED_THING_WING: horn_wing(&t->wing, o); break;
    case FORGED_THING_CLUSTER: n = 2; horn_cluster(&t->cluster, o); break;      // its stone is asked for even when it has none
    case FORGED_THING_CHARM: charm_parts(&t->charm, o); break;
    case FORGED_THING_CARVING: carve_skin(&t->carving, by->threads, o); break;
    default: return "not in C yet";
    }
    if (part >= n) return "no such part";
    if (loft_none(&o[part])) return "there is nothing of it in that stuff";
    *out = loft_mesh(&o[part], by->threads);
    const char *stuff = part < names(t, &all) && there(t, all[part]) ? all[part] : "", *mark = !strcmp(stuff, "Blade") ? "mark:ground" : t->is == FORGED_THING_GAUGE && (!strcmp(stuff, "Ink") || !strcmp(stuff, "White")) ? "mark:print" : NULL;
    if (mark) mesh_set(m, out, mark, BY_POINT, &(Data){.kind = OF_F32, .f32 = FLOATS(out->at.n, i, 1.f)});
    return NULL;
}

const char *forge_tied(Mem *m, const RTie *t, const Mesh *on, const ForgeNeeds *by, Mesh *out) { return tie_make(m, t, on, by->threads, out); }
const char *forge_fastened(Mem *m, const RFasten *f, const Mesh *a, const Mesh *b, const ForgeNeeds *by, Mesh *out) { return fasten_make(m, f, a, b, by->threads, out); }
