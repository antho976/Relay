// src/forge/arms/mod.rs in C: a weapon as it was asked for, made, and the mesh of one of its stuffs.
#include "forge/arm.h"
#include "forge/forge.h"

/// Every stuff a weapon may be of, in the order its parts are numbered.
static const char *const STUFF[] = {"Blade", "Edge", "Steel", "Iron", "Wood", "Grip", "Brass", "Wire", "Thread", "String", "Feather", "Horn", "Gem", "Cloth", "Face", "Strap", "Back", "Block"};
static const ArmTable *const TABLES[] = {&arm_axe, &arm_mace, &arm_hammer, &arm_spear, &arm_halberd, &arm_dagger, &arm_bow, &arm_arrow, &arm_crossbow, &arm_staff, &arm_shield};
static const ArmTable *table(Text weapon) { for (size_t i = 0; i < COUNT(TABLES); i++) if (recipe_is(weapon, TABLES[i]->weapon)) return TABLES[i]; return NULL; }

ArmBody *arm_of(ArmMake *o, const char *mat) { return arm_of_joint(o, ROOT, mat); }
ArmBody *arm_of_joint(ArmMake *o, const char *joint, const char *mat) {
    Mem *m = o->m;
    for (size_t i = 0; i < o->parts.n; i++) if (like(o->parts.p[i].joint, joint) && like(o->parts.p[i].mat, mat)) return o->parts.p[i].b;
    PUSH(m, o->parts, (ArmPart){joint, mat, arm_body(m)});
    return LAST(o->parts).b;
}
void arm_joint(ArmMake *o, const char *name, const char *on, V3 at) { PUSH(o->m, o->joints, (ArmJoint){name, on, at}); }
void arm_point(ArmMake *o, const char *name, const char *on, V3 at, V3 rot) { PUSH(o->m, o->points, (ArmPoint){name, on, at, rot}); }
/// Every hand's place along a pole: one hand at the origin; if it takes two the other at `other` below, and `arm_made` brings the origin there.
void arm_hands(ArmMake *o, bool two, float other) { arm_point(o, "grip_r", ROOT, NO_AXIS, NO_AXIS); if (two) arm_point(o, "grip_l", ROOT, v3(0.f, 0.f, other), NO_AXIS); }

static const double *num_of(const RArm *a, const char *name) { for (size_t i = 0; i < a->nums.n; i++) if (recipe_is(a->nums.p[i].a, name)) return &a->nums.p[i].b; return NULL; }
static const Text *word_of(const RArm *a, const char *name) { for (size_t i = 0; i < a->words.n; i++) if (recipe_is(a->words.p[i].a, name)) return &a->words.p[i].b; return NULL; }
float arm_n(const RArm *a, const char *name) { const double *n = num_of(a, name); if (!n) give_up(name); return (float)*n; }
Text arm_w(const RArm *a, const char *name) { const Text *w = word_of(a, name); if (!w) give_up(name); return *w; }
int arm_fine(const RArm *a) { int i = WHICH(a->dress, "plain", "fine", "ornate"); return i < 0 ? 0 : i; }
size_t arm_many(const RArm *a, size_t n, size_t least) { return most_of(place(round((double)n * sqrt(a->detail))), least); }
float arm_d(const RArm *a) { return (float)sqrt(a->detail); }
/// What a maker would look for in vain.
static Why lacks(Mem *m, const RArm *a) {
    const ArmTable *t = table(a->weapon);
    if (!t) return "not in C yet";                             // no weapon of a recipe: TABLES has all eleven
    for (size_t i = 0; i < COUNT(t->nums) && t->nums[i].name; i++) if (!num_of(a, t->nums[i].name)) return solid_why(m, "%s has no %s", t->weapon, t->nums[i].name);
    for (size_t i = 0; i < COUNT(t->words) && t->words[i].name; i++) if (!word_of(a, t->words[i].name)) return solid_why(m, "%s has no %s", t->weapon, t->words[i].name);
    return NULL;
}

ArmMake arm_made(Mem *m, const RArm *a) {
    ArmMake o = {.m = m};
    const ArmTable *t = table(a->weapon);
    if (!t) give_up("a weapon of no kind: lacks() is asked first");
    t->make(a, &o);
    size_t n = o.parts.n, kept = 0;
    for (size_t i = 0; i < n; i++) { ArmPart p = o.parts.p[i]; if (p.b->keen) { PUSH(m, o.parts, (ArmPart){p.joint, "Edge", p.b->keen}); p.b->keen = NULL; } }
    for (size_t i = 0; i < o.parts.n; i++) if (o.parts.p[i].b->tris.n) o.parts.p[kept++] = o.parts.p[i];
    o.parts.n = kept;
    // The hand is the origin. Of two on a pole the strong one is behind and the other goes ahead of it, or the arms would cross.
    const ArmPoint *left = NULL; bool two = false;
    for (size_t i = 0; i < o.points.n; i++) { const ArmPoint *p = &o.points.p[i]; if (!left && like(p->name, "grip_l") && Z(p->at) < 0.f && X(p->at) == 0.f) left = p; two |= like(p->name, "grip_r"); }
    if (!left) return o;
    float low = Z(left->at);
    for (size_t i = 0; i < o.parts.n; i++) { V3s p = o.parts.p[i].b->pts; for (size_t k = 0; k < p.n; k++) p.p[k].c[2] -= low; }
    for (size_t i = 0; i < o.joints.n; i++) o.joints.p[i].at.c[2] -= low;
    for (size_t i = 0; i < o.lies.n; i++) o.lies.p[i].at.c[2] -= low;
    for (size_t i = 0; i < o.points.n; i++) {
        ArmPoint *p = &o.points.p[i]; bool r = two && like(p->name, "grip_r"), l = two && like(p->name, "grip_l");
        if (r) { p->at.c[2] = -low; p->name = "grip_l"; } else if (l) { p->at.c[2] = 0.f; p->name = "grip_r"; } else p->at.c[2] -= low;
    }
    return o;
}

static bool wants(const RArm *a, const char *joint) { return a->piece.is ? recipe_is(a->piece.v, joint) : !a->alone.is || recipe_is(a->alone.v, joint); }

Why arm_mats(Mem *m, const RArm *a, ForgeMats *out) {
    Why why = lacks(m, a); RArm light = *a;
    if (why) return why;
    light.detail = 0.1;                             // drawn as lightly as may be, to know what it has
    ArmMake o = arm_made(m, &light);
    for (size_t i = 0; i < COUNT(STUFF); i++) for (size_t k = 0; k < o.parts.n; k++) if (like(o.parts.p[k].mat, STUFF[i]) && wants(a, o.parts.p[k].joint)) { PUSH(m, *out, (ForgeMat){(uint8_t)i, STUFF[i]}); break; }
    return NULL;
}

/// How far a place on a stuff that is painted by its place may be from its middle, both ways together: a mark goes from 0 to 1.
static const float LIES = 8.f;
Why arm_mesh(Mem *m, const RArm *a, uint8_t part, unsigned threads, Mesh *out) {
    Why why = lacks(m, a);
    if (part >= COUNT(STUFF)) return "no such part";
    if (why) return why;
    const char *mat = STUFF[part]; ArmMake o = arm_made(m, a); V3 from = NO_AXIS; ArmBody *all = arm_body(m); const ArmLies *lies = NULL;
    for (size_t i = o.joints.n; i-- > 0;) if (a->piece.is && recipe_is(a->piece.v, o.joints.p[i].name)) from = o.joints.p[i].at;
    for (size_t i = 0; i < o.parts.n; i++) if (like(o.parts.p[i].mat, mat) && wants(a, o.parts.p[i].joint)) PUT_IN(all, o.parts.p[i].b, false, p, sub(p, from));
    if (!all->tris.n) return solid_why(m, "there is no %s in it", mat);
    *out = arm_skin(all, threads);
    for (size_t i = o.lies.n; i-- > 0;) if (like(o.lies.p[i].mat, mat)) lies = &o.lies.p[i];
    if (!lies) return NULL;
    // How far along, and across: a shield's own x, or how far a feather stands out.
    V3 at = sub(lies->at, from), way = lies->way; bool flat = IS(a->weapon, "shield");
    Floats up = FLOATS(out->at.n, i, dot(sub(out->at.p[i], at), way) / LIES + 0.5f), side = FLOATS(out->at.n, i, ({ V3 d = sub(out->at.p[i], at); (flat ? X(d) : len(sub(d, mul(way, dot(d, way))))) / LIES + 0.5f; }));
    mesh_set(m, out, "mark:lay.v", BY_POINT, &(Data){.kind = OF_F32, .f32 = up});
    mesh_set(m, out, "mark:lay.u", BY_POINT, &(Data){.kind = OF_F32, .f32 = side});
    return NULL;
}

const char *forge_weapon(Mem *m, const RArm *a, bool light, ForgeWeapon *out) {
    Why why = lacks(m, a); RArm as = *a;
    if (why) return why;
    if (light) as.detail = 0.1;
    ArmMake o = arm_made(m, &as);
    *out = (ForgeWeapon){o.joints, o.points, o.motions, o.bends, EACH_OF(ArmWords, p, o.parts, p.joint), o.lies};
    return NULL;
}

// ---- what a call asks of the tables
bool forge_arm(Mem *m, const char *weapon, Text kind, RArm *out) {
    const ArmTable *t = table(recipe_words(weapon)); const ArmSort *s = t ? t->sorts : NULL; bool is = false;
    for (; s && s->name; s++) { is = recipe_is(kind, s->name); for (size_t k = 0; !is && k < COUNT(s->also) && s->also[k]; k++) is = recipe_is(kind, s->also[k]); if (is) break; }
    if (!is) return false;
    RArm a = {.weapon = recipe_words(weapon), .kind = recipe_words(s->name), .dress = W("plain"), .detail = 1.};
    // By their names, as they are kept.
    #define SORTED_IN(list, one) do { size_t at_ = list.n; PUSH(m, list, one); for (; at_ > 0 && strcmp(list.p[at_].a.p, list.p[at_ - 1].a.p) < 0; at_--) { __auto_type was_ = list.p[at_]; list.p[at_] = list.p[at_ - 1]; list.p[at_ - 1] = was_; } } while (0)
    for (size_t i = 0; i < COUNT(t->nums) && t->nums[i].name; i++) SORTED_IN(a.nums, ((RTextReal){recipe_words(t->nums[i].name), s->nums[i]}));
    for (size_t i = 0; i < COUNT(t->words) && t->words[i].name; i++) SORTED_IN(a.words, ((RTextText){recipe_words(t->words[i].name), recipe_words(s->words[i])}));
    #undef SORTED_IN
    *out = a;
    return true;
}
ArmWords forge_arm_kinds(Mem *m, const char *weapon, bool also) {
    const ArmTable *t = table(recipe_words(weapon)); ArmWords out = {0};
    for (const ArmSort *s = t ? t->sorts : NULL; s && s->name; s++) { PUSH(m, out, s->name); for (size_t k = 0; also && k < COUNT(s->also) && s->also[k]; k++) PUSH(m, out, s->also[k]); }
    return out;
}
bool forge_arm_num(const char *weapon, size_t i, ForgeNum *out) {
    const ArmTable *t = table(recipe_words(weapon));
    if (!t || i >= COUNT(t->nums) || !t->nums[i].name) return false;
    *out = (ForgeNum){t->nums[i].name, t->nums[i].lo, t->nums[i].hi};
    return true;
}
const char *forge_arm_word(const char *weapon, size_t i, const char *const **all, size_t *n) {
    const ArmTable *t = table(recipe_words(weapon));
    if (!t || i >= COUNT(t->words) || !t->words[i].name) return NULL;
    *all = t->words[i].of; *n = 0;
    while ((*all)[*n]) ++*n;
    return t->words[i].name;
}
