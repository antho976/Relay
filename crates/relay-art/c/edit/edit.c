// A step sent to what makes it, and what goes wrong told with its line and its name.
#include "edit/in.h"

const char *const EDIT_NAMES[EDIT_KINDS] = {"pick", "extrude", "inset", "bevel", "loop", "slice", "bridge", "slide", "move", "flatten", "round", "bend", "dissolve", "delete", "take", "fill", "merge", "weld", "crease", "smooth", "split", "mirror",
    "array", "add", "inside", "mark"};

static Why named(Edit *w) {
    const EditNet n = edit_net(w->own, w->e);
    EditPick p;
    Why why = edit_pick(w->m, w->own, w->e, &n, &w->s->what, ANY_KIND, &p);
    if (why) return why;
    edit_forget(w);
    const EditTitle t = edit_title(w, "");
    for (uint32_t i = 0; i < p.on.n; i++) {
        if (!p.on.p[i]) continue;
        if (p.kind == FACES) edit_call_face(w, i, t);
        else if (p.kind == EDGES) edit_call_edge(w, AT(n.e, i).a, AT(n.e, i).b, t);
        else AT(w->e->label, i) = edit_titled(w, AT(w->e->label, i), t);
    }
    return NULL;
}
/// A name that paint can ask for too: it stays with what a later step makes of its faces.
static Why shown(Edit *w) {
    enum { MOST = 12 };                                     // as many as a body of clay has
    if (!w->s->name) return "it needs a name, which paint asks for: mark(\"top\", \"lid\"), then tex.mark(\"lid\")";
    Why why = named(w);
    if (why) return why;
    const uint32_t k = edit_named(w->m, w->e, w->s->name);
    for (size_t i = 0; i < w->e->shown.n; i++) if (w->e->shown.p[i] == k) return NULL;
    if (w->e->shown.n >= MOST) return edit_why(w->m, "one body has at most %d marks: \"%s\" is one more", MOST, w->s->name);
    PUSH(w->m, w->e->shown, k);
    return NULL;
}
static Why creased(Edit *w) {
    const EditNet n = edit_net(w->own, w->e);
    EditPick p;
    Why why = edit_pick(w->m, w->own, w->e, &n, &w->s->what, EDGES, &p);
    if (why) return why;
    const float by = (float)w->s->by;
    for (uint32_t i = 0; i < p.on.n; i++) {
        if (!p.on.p[i]) continue;
        const uint32_t k = AT(n.e, i).mark;
        if (k != NONE) AT(w->e->e, k).crease = by; else edit_mark(w, AT(n.e, i).a, AT(n.e, i).b, 0, by);
    }
    return NULL;
}
static Why lined(Edit *w) {
    const EditNet n = edit_net(w->own, w->e);
    EditPick p;
    Why why = edit_pick(w->m, w->own, w->e, &n, &w->s->what, FACES, &p);
    if (why) return why;
    for (uint32_t f = 0; f < p.on.n; f++) if (p.on.p[f]) AT(w->e->f, f).inner = w->s->by > 0. ? 1.f : 0.f;
    return NULL;
}
Why edit_step(Mem *mem, EditMesh *e, const EditStep *s) {
    static Why (*const MAKE[EDIT_KINDS])(Edit *) = {[EDIT_PICK] = named, [EDIT_EXTRUDE] = edit_extrude, [EDIT_INSET] = edit_inset, [EDIT_BEVEL] = edit_bevel, [EDIT_LOOP] = edit_loop, [EDIT_CUT] = edit_cut, [EDIT_BRIDGE] = edit_bridge,
        [EDIT_SLIDE] = edit_slide, [EDIT_MOVE] = edit_move, [EDIT_FLATTEN] = edit_flatten, [EDIT_ROUND] = edit_rounded, [EDIT_WARP] = edit_warp, [EDIT_DISSOLVE] = edit_dissolve, [EDIT_DELETE] = edit_delete, [EDIT_KEEP] = edit_delete,
        [EDIT_FILL] = edit_fill, [EDIT_MERGE] = edit_merge, [EDIT_WELD] = edit_weld, [EDIT_CREASE] = creased, [EDIT_SMOOTH] = edit_smooth, [EDIT_SPLIT] = edit_split, [EDIT_MIRROR] = edit_mirror, [EDIT_ARRAY] = edit_array, [EDIT_ADD] = edit_add,
        [EDIT_INSIDE] = lined, [EDIT_MARK] = shown};
    if (s->is >= EDIT_KINDS) return "a step of no known kind";
    Mem own;
    mem_open(&own);
    Edit w = {.m = mem, .own = &own, .e = e, .s = s};
    Why why = MAKE[s->is](&w);
    if (!why) edit_settle(&w);
    if (!why && !e->f.n) why = "nothing of it is left";
    for (size_t i = 0; !why && i < e->at.n; i++) if (!isfinite(e->at.p[i].c[0]) || !isfinite(e->at.p[i].c[1]) || !isfinite(e->at.p[i].c[2]) || dlen(e->at.p[i]) > 1e7) why = "a point of it is no place any more: a number is far too large";
    const char *name = s->is == EDIT_WARP ? s->warp == WARP_BEND ? "bend" : s->warp == WARP_TWIST ? "twist" : "taper" : EDIT_NAMES[s->is];
    if (why) why = s->line ? edit_why(mem, "line %u, %s(): %s", s->line, name, why) : edit_why(mem, "%s(): %s", name, why);
    mem_close(&own);
    return why;
}
