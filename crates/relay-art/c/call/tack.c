// `figure.saddle`: a saddle or a pack on the back of a beast (forge/tack.h), and the sockets of who rides it.
#include "call/worn.h"
#include "beast/back.h"

const char *const call_SADDLE[12] = {"kind", "mat", "blanket", "strap", "trim", "metal", "thread", "wood", "bag", "size", "stirrups", "bags"};

void call_saddle(RFigureRecipe *f, Bound *b, RSpan at) {
    Star *s = b->s; Mem *m = store(s)->m;
    RSaddle o = {.kind = forged_word(b, "kind", T("riding"), TACK_KIND, TACK_KINDS), .stirrups = flag(b, "stirrups", true), .bags = flag(b, "bags", true)};
    if (BAD) return;
    if (!f->beast) { star_fail(s, "%t has no back to lay a saddle on: f.beast(\"horse\") or another on four legs first", f->name); return; }
    const bool pack = recipe_is(o.kind, "pack");
    static const struct { const char *n; bool pack; } ONLY[] = {{"stirrups", false}, {"wood", true}, {"bag", true}, {"bags", true}};
    for (size_t i = 0; i < COUNT(ONLY); i++) if (has(b, ONLY[i].n) && ONLY[i].pack != pack) { star_fail(s, "%s: a %t saddle has none", call_what(b, ONLY[i].n), o.kind); return; }
    if (has(b, "size")) o.size = (RRealOpt){true, forged_within(b, "size", 1., 0.15, 2.5)};
    const Text mat = text(b, "mat", "Leather");
    Text strap = mat; bound_text(s, b, "strap", &strap);
    Text trim = strap; bound_text(s, b, "trim", &trim);
    const Text of[TACK_PARTS] = {mat, text(b, "blanket", "Blanket"), trim, strap, text(b, "metal", "Metal"), text(b, "thread", "Thread"), text(b, "wood", "Wood"), text(b, "bag", "Canvas"), strap};
    if (BAD) return;
    for (size_t i = 0; i < f->bones.n; i++) if (f->bones.p[i].socket && recipe_is(f->bones.p[i].name, "saddle")) { star_fail(s, "%t has a saddle already", f->name); return; }
    o.on = *f->beast;
    TackBack *back = NEW(TackBack, (TackBack){0}); TackSpots spots; const char *why = NULL;
    if (beast_back_of(m, &o.on, 1, back, &why)) why = tack_fits(m, &o, back, &spots);
    if (why) { star_fail(s, "%s", why); return; }
    // Stiff things go with the bone under their middle, what lies on the skin with the skin.
    const char *bone = beast_bone_under(m, &o.on, spots.at);
    for (uint8_t i = 0; i < TACK_PARTS; i++) {
        if (!tack_has(&o, i)) continue;
        RSaddle one = o; one.part = i;
        ADD(f->parts, (RWorn){.part = {.shape = solid_of(s, (RSolid){.is = SOLID_MODEL, .model = NEW(ROp, (ROp){.is = OP_SADDLE, .saddle = NEW(RSaddle, one)})}), .mat = of[i], .xf = xf_at(d3(0., 0., 0.), d3(0., 0., 0.)), .uv = UV_KEPT, .uvscale = 1., .span = at},
            .bone = {true, tack_soft(i) ? T("body") : recipe_words(bone)}, .with = i > 0});
    }
    const RTextOpt on = {true, recipe_words(bone)};
    ADD(f->bones, (RBoneRecipe){.name = T("saddle"), .parent = on, .at = {.is = SPOT_AT, .at = wide(spots.seat)}, .socket = true, .span = at});
    if (spots.has_feet) for (int i = 0; i < 2; i++) ADD(f->bones, (RBoneRecipe){.name = recipe_words(i ? "stirrup_r" : "stirrup_l"), .parent = on, .at = {.is = SPOT_AT, .at = wide(spots.foot[i])}, .socket = true, .span = at});
}
