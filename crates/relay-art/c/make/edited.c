// A recipe's edits (`s.edit()`) made: a solid opened as faces, edges and points, and the steps of it one after another, as c/edit has them.
#include "make/in.h"

static EditWords words(Mem *m, const RTexts *l) { EditWords out = {0}; for (size_t i = 0; i < l->n; i++) PUSH(m, out, make_word(m, l->p[i])); return out; }
EditChoice make_choice(Mem *m, const REditChoice *c) {
    return (EditChoice){.of = words(m, &c->of), .but = words(m, &c->but), .ids = c->ids, .boxed = c->boxed, .lo = c->lo, .hi = c->hi, .faces = c->faces, .facing = c->facing, .lean = c->lean,
        .runs = c->runs, .along = c->along, .near = c->near, .loop = c->loop, .ring = c->ring, .grow = c->grow};
}
static bool kind(EditStep *o, Text is) {
    static const char *const WARPS[] = {"bend", "twist", "taper"};
    for (uint32_t i = 0; i < 3; i++) if (recipe_is(is, WARPS[i])) { o->is = EDIT_WARP; o->warp = i == 0 ? WARP_BEND : i == 1 ? WARP_TWIST : WARP_TAPER; return true; }
    for (uint32_t i = 0; i < EDIT_KINDS; i++) if (recipe_is(is, EDIT_NAMES[i])) { o->is = (EditIs)i; return true; }
    return false;
}
Why make_edited(MakeNeeds *n, Mem *m, const RShape *s, const Makers *by, EditMesh *out) {
    const REdit *o = s->is == R_SHAPE_SOLID && s->solid->is == SOLID_MODEL && s->solid->model->is == OP_EDIT ? &s->solid->model->edit : NULL;
    if (!o) {
        const Shape shape = make_shape(m, s, &n->kit);
        Mesh mesh;
        Why why = model_thinned(m, &shape, by, 0, &mesh);
        return why ? why : edit_open(m, &mesh, out);
    }
    // One edited twice has its first names still.
    Why why = make_edited(n, m, &o->of, by, out);
    for (size_t i = 0; !why && i < o->steps.n; i++) {
        const REditStep *r = &o->steps.p[i];
        EditStep k = {.line = r->line, .what = make_choice(m, &r->what), .to = make_choice(m, &r->to), .name = r->name.n ? make_word(m, r->name) : NULL, .by = r->by, .deep = r->deep, .size = r->size, .turn = r->turn, .round = r->round,
            .soft = r->soft, .path = r->path, .has_way = r->way.is, .has_about = r->about.is, .xf = r->xf.is ? r->xf.v : xf_none(), .at = r->at, .n = r->n, .axis = r->axis, .twist = r->twist, .each = r->each, .above = r->above,
            .has_from = r->from.is, .has_to = r->until.is};
        if (k.has_way) k.way = r->way.v;
        if (k.has_about) k.about = r->about.v;
        if (k.has_from) k.from = r->from.v;
        if (k.has_to) k.until = r->until.v;
        if (!kind(&k, r->is)) return "an edit of no known kind";
        EditMesh with = {0};
        if (r->with.n) {
            why = make_edited(n, m, &r->with.p[0], by, &with);
            if (why) return why;
            for (size_t v = 0; v < with.at.n; v++) {
                const D3 p = with.at.p[v];
                for (int c = 0; c < 3; c++) with.at.p[v].c[c] = k.xf.m[c][0] * p.c[0] + k.xf.m[c][1] * p.c[1] + k.xf.m[c][2] * p.c[2] + k.xf.m[c][3];
            }
            k.with = &with;
        }
        why = edit_step(m, out, &k);
    }
    return why;
}
Why make_edit(MakeNeeds *n, Mem *m, const REdit *o, const Makers *by, Mesh *out) {
    ROp op = {.is = OP_EDIT, .edit = *o};
    RSolid one = {.is = SOLID_MODEL, .model = &op};
    const RShape me = {.is = R_SHAPE_SOLID, .solid = &one};
    EditMesh e;
    Why why = make_edited(n, m, &me, by, &e);
    if (!why) *out = edit_closed(m, &e);
    return why;
}
