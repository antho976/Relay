// See mimic.h. What it says is only written down here: the face is made when the figure is (fig/body.c).
#include "call/mimic.h"
#include "human/speak.h"
#include "mimic/mimic.h"

const char *const call_MIMIC[4] = {"at", "mat", "teeth", "much"};

static bool point(Star *s, Val v) { const Val *p; size_t n; return (v.kind == V_LIST || v.kind == V_TUPLE) && star_items(s, v, &p, &n) && n && numeric(p[0]); }
/// One of the shapes, or both sides of one said without a side.
static bool shape_is(Text t) {
    for (int i = 0; i < SPEAK_SHAPES; i++) {
        const char *name = speak_NAMES[i]; const size_t n = strlen(name);
        if (t.n && t.n <= n && !memcmp(name, t.p, t.n) && (t.n == n || !strcmp(name + t.n, "Left") || !strcmp(name + t.n, "Right"))) return true;
    }
    return false;
}
void call_mimic(RFigureRecipe *f, Bound *b, RSpan at) {
    Star *s = b->s; RMimicRecipe o = {.span = at}; const Val places = got(b, "at"), lots = got(b, "much"); const Val *p; size_t n = 0;
    if (f->human || f->beast || f->bird) { star_fail(s, "%t has a face of its own: %s. mimic() is for a head that you made or that a file brought", f->name, f->human ? "f.eyes(close=True) gives it the 52 shapes" : f->beast ? "f.eyes() gives it its shapes" : "a bird's beak is a bone"); return; }
    if (f->mimic) { star_fail(s, "%t has its mimic() already: say all of it in one", f->name); return; }
    if (given(places)) {
        if (places.kind != V_DICT) { star_fail(s, "mimic() `at` is {\"mouth\": [(x, y, z), (x, y, z)], \"chin\": (x, y, z)}, not %v", places); return; }
        if (!star_items(s, places, &p, &n)) return;
        for (size_t i = 0; i < n && !BAD; i++) {
            const Val v = star_get(s, places, p[i]); RRigSaid x = {0}; const Val *q; size_t k = 0; int which = -1; const char *what;
            for (int j = 0; j < 3; j++) if (is_text(p[i]) && recipe_is(said(p[i]), mimic_POINTS[j])) which = j;
            if (which < 0) { star_fail(s, "mimic() `at` knows \"mouth\" (its two corners), \"chin\" and \"hinge\" (what the jaw turns about), not %v. Eyes are found by their balls: `mat` says of what those are", p[i]); return; }
            x.name = said(p[i]); what = call_say(s, "mimic() `at`: %.*s", (int)x.name.n, x.name.p);
            if (point(s, v)) ADD(x.at, vec3(s, v, what));
            else if (star_a_list(s, v, what, &q, &k)) for (size_t j = 0; j < k && !BAD; j++) ADD(x.at, vec3(s, q[j], what));
            if (!BAD && x.at.n != (which ? 1 : 2)) star_fail(s, which ? "%s is one place, (x, y, z)" : "%s is its two corners, [(x, y, z), (x, y, z)]", what);
            ADD(o.said, x);
        }
    }
    if (given(lots)) {
        if (lots.kind != V_DICT) { star_fail(s, "mimic() `much` is how far a shape goes of what is usual: {\"jawOpen\": .7, \"mouthSmile\": 1.3}, not %v", lots); return; }
        if (!star_items(s, lots, &p, &n)) return;
        for (size_t i = 0; i < n && !BAD; i++) {
            const double x = num(s, star_get(s, lots, p[i]), "mimic() `much`"); if (BAD) return;
            if (!is_text(p[i]) || !shape_is(said(p[i]))) { star_fail(s, "mimic() `much`: %v is none of the 52 shapes (jawOpen, eyeBlinkLeft or eyeBlink for both, mouthSmile, browInnerUp ..)", p[i]); return; }
            if (!(x >= 0. && x <= 2.)) { star_fail(s, "mimic() `much`: 0 (leaves it out) to 2, 1 is usual, not %v", star_num(x)); return; }
            ADD(o.much, ((RMimicMuch){said(p[i]), x}));
        }
    }
    o.mat = text(b, "mat", "Eye"); o.bare = !flag(b, "teeth", true);
    if (!BAD) f->mimic = NEW(RMimicRecipe, o);
}
