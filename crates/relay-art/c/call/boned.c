// See boned.h. What it says is only written down here: the shapes are there when the figure is made (fig/boned.c).
#include "call/boned.h"

const char *const call_BONED[6] = {"at", "bones", "hard", "drop", "root", "only"};

static bool point(Star *s, Val v) { const Val *p; size_t n; return (v.kind == V_LIST || v.kind == V_TUPLE) && star_items(s, v, &p, &n) && n && numeric(p[0]); }
void call_boned(RFigureRecipe *f, Bound *b, RSpan at) {
    Star *s = b->s; RRigRecipe o = {.span = at}; const Val places = got(b, "at"), many = got(b, "bones"), hard = got(b, "hard"); const Val *p; size_t n = 0;
    if (f->human || f->beast || f->bird) { star_fail(s, "%t has the bones of its body: rig() is for shapes of your own and files without bones", f->name); return; }
    if (f->rig) { star_fail(s, "%t has its rig() already: say all of it in one", f->name); return; }
    if (f->bones.n) { star_fail(s, "rig() comes before bone() and socket(): %t has %q already. Bones it does not find are given in rig(at={\"%t\": (x, y, z)})", f->name, f->bones.p[0].name, f->bones.p[0].name); return; }
    if (given(places)) {
        if (places.kind != V_DICT) { star_fail(s, "rig() `at` is {\"knee_l\": (x, y, z)}, a joint of a limb that is there, or {\"lid\": [(x, y, z), (x, y, z)]}, a limb from its first joint to its tip, not %v", places); return; }
        if (!star_items(s, places, &p, &n)) return;
        for (size_t i = 0; i < n && !BAD; i++) {
            const Val v = star_get(s, places, p[i]); RRigSaid x = {0}; const Val *q; size_t k = 0; const char *what;
            if (!is_text(p[i]) || !said(p[i]).n) { star_fail(s, "rig() `at` is names to places, not %v", p[i]); return; }
            x.name = said(p[i]); what = call_say(s, "rig() `at`: %.*s", (int)x.name.n, x.name.p);
            if (point(s, v)) ADD(x.at, vec3(s, v, what));
            else if (star_a_list(s, v, what, &q, &k)) { for (size_t j = 0; j < k && !BAD; j++) ADD(x.at, vec3(s, q[j], what)); if (!BAD && k < 2) star_fail(s, "%s: a limb is two places or more, the last its tip", what); }
            ADD(o.said, x);
        }
    }
    if (numeric(many)) o.each = count(b, "bones", 0, 1);
    else if (given(many)) {
        if (many.kind != V_DICT) { star_fail(s, "rig() `bones` is how many each limb gets, 3, or some of them: {\"tail\": 8, \"body\": 2}, not %v", many); return; }
        if (!star_items(s, many, &p, &n)) return;
        for (size_t i = 0; i < n && !BAD; i++) {
            const Val v = star_get(s, many, p[i]); const double x = numeric(v) ? num(s, v, "rig() `bones`") : 0.;
            if (!is_text(p[i]) || !(x >= 1. && x <= 64.) || x != floor(x)) { star_fail(s, "rig() `bones`: a limb's name to 1 to 64 bones, such as {\"tail\": 8}"); return; }
            ADD(o.many, ((RRigMany){said(p[i]), (uint32_t)x}));
        }
    }
    if (o.each > 64) { star_fail(s, "rig() `bones` is 1 to 64 a limb, not %i", (int64_t)o.each); return; }
    if (hard.kind == V_BOOL) o.pieces = hard.b; else o.hard = call_names(b, "hard");
    o.drop = call_names(b, "drop"); o.only = flag(b, "only", false);
    if (has(b, "root")) o.root = (RRigRoot){true, vec3(s, got(b, "root"), "rig() `root`")};
    if (!BAD && o.only && !o.said.n) star_fail(s, "rig(only=True) leaves out what is found: say the limbs in `at`");
    if (!BAD) f->rig = NEW(RRigRecipe, o);
}
