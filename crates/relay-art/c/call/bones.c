// `f.bones()`: a person's bones (rough/bones.c) hung on a person's skeleton, each stiff on its own. On a human() body they stand in place of its
// skin, and what is worn still fits that.
#include <stdlib.h>
#include "call/bones.h"
#include "rough/rough.h"

const char *const call_BONES[5] = {"mat", "jaw", "head", "without", "tris"};
/// What all of them have together where nothing is said, in triangles.
enum { USUAL = 36000, SKULL = 5200, LEAST = 6000 };
static const char *const FINGERS[] = {"thumb", "index", "middle", "ring", "pinky"};

typedef struct { RFigureRecipe *f; Bound *b; Text mat; RTexts without; RTexts names; double many; RSpan at; } Hung;
static bool there(const Hung *h, const char *bone) { for (size_t i = 0; i < h->f->bones.n; i++) if (recipe_is(AT(h->f->bones, i).name, bone)) return true; return false; }
static D3 joint(const Hung *h, const char *bone) { CallLine l = {0}; (void)call_line_at(h->b->s, &h->f->bones, recipe_words(bone), &l); return l.at; }
static double far(D3 a, D3 b) { return dlen(dsub(a, b)); }
/// From a form's own place, its joint at (0, 0, 0) and `was` the way it lies, to `at` along `is`, `long_` times along that and `wide` times across.
static Xf laid(D3 was, D3 at, D3 is, double long_, double wide_) {
    const double n = dlen(was), k = dlen(is);
    const D3 a = dmul(was, 1. / n), b = dmul(is, 1. / k), v = dcross(a, b);
    const double c = ddot(a, b), s = 1. / most(1. + c, 1e-6);
    // The least turn from one to the other.
    const double r[3][3] = {{c + v.c[0] * v.c[0] * s, v.c[0] * v.c[1] * s - v.c[2], v.c[0] * v.c[2] * s + v.c[1]}, {v.c[1] * v.c[0] * s + v.c[2], c + v.c[1] * v.c[1] * s, v.c[1] * v.c[2] * s - v.c[0]}, {v.c[2] * v.c[0] * s - v.c[1], v.c[2] * v.c[1] * s + v.c[0], c + v.c[2] * v.c[2] * s}};
    Xf o = xf_none();
    for (int i = 0; i < 3; i++) {
        double along = 0.;
        for (int j = 0; j < 3; j++) along += r[i][j] * a.c[j];
        for (int j = 0; j < 3; j++) o.m[i][j] = r[i][j] * wide_ + along * a.c[j] * (long_ - wide_);
        o.m[i][3] = at.c[i];
    }
    return o;
}
/// One of them on a bone, unless it was to be left out.
static void hang(Hung *h, const char *kind, const char *part, const char *called, const char *bone, Xf lies, double jaw, double tris) {
    Star *s = h->b->s;
    ADD(h->names, recipe_words(called));
    for (size_t i = 0; i < h->without.n; i++) if (recipe_is(AT(h->without, i), called)) return;
    // "bare": no words of a form's (call/form.c takes them for a "human" alone), but the sign that these stand for a body's flesh (fig/body.c).
    const RForm f = {.kind = recipe_words(kind), .part = recipe_words(part), .pose = recipe_words("stand"), .like = recipe_words("bare"), .jaw = jaw};
    const RShape one = solid_of(s, (RSolid){.is = SOLID_MODEL, .model = NEW(ROp, (ROp){.is = OP_FORM, .form = f})});
    RWorn w = {.bone = {true, recipe_words(bone)}};
    w.part = (RPart){.mat = h->mat, .xf = lies, .uv = UV_BOX, .uvscale = 1., .span = h->at};
    w.part.shape = solid_of(s, (RSolid){.is = SOLID_FEWER, .fewer = {one, (uint32_t)most(round(tris * h->many), 40.), 0., NULL}});
    ADD(h->f->parts, w);
}
bool call_is_bone(const RWorn *w) {
    const RShape *o = &w->part.shape;
    if (o->is == SHAPE_SOLID && o->solid->is == SOLID_FEWER) o = &o->solid->fewer.of;
    return o->is == SHAPE_SOLID && o->solid->is == SOLID_MODEL && o->solid->model->is == OP_FORM && recipe_is(o->solid->model->form.like, "bare");
}
void call_bones(RFigureRecipe *f, Bound *b, RSpan at) {
    Star *s = b->s; Hung h = {.f = f, .b = b, .mat = text(b, "mat", "Bone"), .without = call_names(b, "without"), .at = at};
    const double jaw = call_share(b, "jaw", 0.), head = call_over_none(s, real(b, "head", 1.), call_what(b, "head")), tris = real(b, "tris", USUAL);
    static const char *const ALL[] = {"pelvis", "spine_01", "spine_02", "spine_03", "spine_04", "spine_05", "neck_01", "neck_02", "head", "clavicle_l", "clavicle_r", "upperarm_l", "upperarm_r", "lowerarm_l", "lowerarm_r", "hand_l", "hand_r", "middle_01_l", "middle_01_r",
        "thigh_l", "thigh_r", "calf_l", "calf_r", "foot_l", "foot_r", "ball_l", "ball_r"};
    if (BAD) return;
    if (f->human) { RHumanRecipe *of = NEW(RHumanRecipe, *f->human); of->brows = of->bare_brow = of->bare_lid = false; f->human = of; }    // no brows and no lashes on a skull
    if (!f->bones.n) { star_fail(s, "bones() are hung on a skeleton: f.human() or f.skeleton(\"biped\") first"); return; }
    for (size_t i = 0; i < COUNT(ALL); i++) if (!there(&h, ALL[i])) { star_fail(s, "bones() are a person's, for f.human() or f.skeleton(\"biped\"): %t has no bone %q", f->name, recipe_words(ALL[i])); return; }
    if (!(tris >= (double)LEAST && tris <= 400000.)) { star_fail(s, "%s is of all of them together, %i to 400000, not %g", call_what(b, "tris"), (int64_t)LEAST, tris); return; }
    double all_ = (double)SKULL + 10. * (2. * 170. + 130.);
    for (size_t i = 0; rough_bone(i); i++) if (rough_bone(i)->bone[0]) all_ += rough_bone(i)->tris * (rough_bone(i)->sided ? 2. : 1.);
    h.many = tris / all_;
    // As wide as its shoulders, for what goes round and not along.
    const double wide_ = far(joint(&h, "upperarm_l"), joint(&h, "upperarm_r")) / 0.348, tall = far(joint(&h, "spine_03"), joint(&h, "neck_01")) / 0.287771;
    const RoughBone *p;
    for (size_t i = 0; (p = rough_bone(i)) != NULL; i++) {
        if (!p->bone[0]) continue;
        for (int side = 0; side <= p->sided; side++) {
            #define NAMED(n) (p->sided ? call_say(s, "%s_%s", n, side ? "r" : "l") : (n))
            const char *part = NAMED(p->part), *bone = NAMED(p->bone), *from = NAMED(p->from), *to = NAMED(p->to);
            const D3 was = dsub(wide(rough_joint(to)), wide(rough_joint(from))), is = dsub(joint(&h, to), joint(&h, from));
            const double k = dlen(is) / dlen(was);
            const bool back = !strncmp(p->part, "back_", 5) || !strncmp(p->part, "neck_", 5) || !strcmp(p->part, "ribs");
            if (!(k > 1e-6)) { star_fail(s, "bones(): %q and %q of %t are one place", recipe_words(from), recipe_words(to), f->name); return; }
            hang(&h, "skeleton", part, part, bone, laid(was, joint(&h, from), is, k, back ? sqrt(wide_ * tall) : k), 0., (double)p->tris);
        }
    }
    // Each finger's three, as thick as the hand is large.
    for (int side = 0; side < 2; side++) for (size_t i = 0; i < COUNT(FINGERS); i++) {
        const char *sd = side ? "r" : "l", *hand = side ? "hand_r" : "hand_l", *middle = side ? "middle_01_r" : "middle_01_l";
        const double large = far(joint(&h, hand), joint(&h, middle)) / far(wide(rough_joint(hand)), wide(rough_joint(middle)));
        if (!there(&h, call_say(s, "%s_03_%s", FINGERS[i], sd))) continue;
        for (int n = 1; n <= 3; n++) {
            const char *bone = call_say(s, "%s_0%d_%s", FINGERS[i], n, sd);
            const D3 a = joint(&h, bone), is = n < 3 ? dsub(joint(&h, call_say(s, "%s_0%d_%s", FINGERS[i], n + 1, sd)), a) : dmul(dsub(a, joint(&h, call_say(s, "%s_02_%s", FINGERS[i], sd))), 0.86);
            if (!(dlen(is) > 1e-6)) continue;
            hang(&h, "skeleton", n < 3 ? "rod" : "tip", bone, bone, laid(d3(0., 0., -1.), a, is, dlen(is) / (double)ROUGH_ROD, large * (i ? 1. : 1.18) * (1. - 0.09 * (n - 1))), 0., n < 3 ? 170. : 130.);
        }
    }
    // The skull, with its jaw as wide open as it is told.
    double k = joint(&h, "head").c[2] / 1.517;
    if (f->human) { const HumanRecipe who = call_human_made(s, f->human); k = who.height / 1.75 * who.head * (1. + 0.42 * (double)human_young(&who)); }
    k *= head;
    Xf on = xf_scale(d3(k, k, k));
    const D3 top = joint(&h, "head");
    for (int i = 0; i < 3; i++) on.m[i][3] = top.c[i];
    on.m[2][3] -= 0.0073 * k + 0.0420 * k * jaw;
    hang(&h, "skull", "", "skull", "head", on, jaw, (double)SKULL);
    for (size_t i = 0; i < h.without.n && !BAD; i++) {
        bool known = false;
        for (size_t j = 0; j < h.names.n; j++) known = known || recipe_is(AT(h.without, i), call_ended(s, AT(h.names, j)));
        if (known) continue;
        const char **all = star_room(s, h.names.n * sizeof *all);
        for (size_t j = 0; j < h.names.n; j++) all[j] = call_ended(s, AT(h.names, j));
        const char *near = star_nearest(s, AT(h.without, i), all, h.names.n);
        if (near) star_fail(s, "bones() `without`: there is no %q; did you mean %q? There are %t", AT(h.without, i), recipe_words(near), call_listed(s, all, h.names.n));
        else star_fail(s, "bones() `without`: there is no %q; there are %t", AT(h.without, i), call_listed(s, all, h.names.n));
    }
}
