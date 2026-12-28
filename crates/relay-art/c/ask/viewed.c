// See viewed.h. `op_view` of src/service.rs.
#include "ask/viewed.h"
#include "make/make.h"
#include "service/figure.h"
#include "view/folder.h"

/// What a model's materials are beyond their pictures, one for each.
static ShotStuffs stuffs_of(Mem *m, const RStuffs *of, const Words *mats) {
    ShotStuffs o = {0};
    for (size_t i = 0; of->n && i < mats->n; i++) {
        const RStuff *s = NULL;
        for (size_t k = 0; k < of->n && !s; k++) if (recipe_is(of->p[k].name, mats->p[i])) s = &of->p[k];
        if (!s) { PUSH(m, o, (ShotStuff){0}); continue; }
        StuffPlain g = stuff_guess(s, &make_stuffs);
        PUSH(m, o, ((ShotStuff){.is = true, .color = g.color, .glow = s->glow.is ? s->glow.v : (D3){{0., 0., 0.}}, .rough = g.rough, .metal = g.metal, .power = s->power.is ? s->power.v : 1., .sheer = s->sheer, .glass = s->glass, .cut = s->cut.is ? s->cut.v : 0.5}));
    }
    return o;
}
Doc *ask_view_built(Mem *m, const char *root, unsigned threads, const ViewAsk *a, const char *name, const Built *b) {
    const ShotOf of = {.mesh = &b->mesh, .mats = b->mats, .maps = b->painted ? &b->maps : NULL, .stuffs = stuffs_of(m, &b->stuffs, &b->mats)};
    return view_model(m, root, threads, a, name, &of, b->report.tris);
}
Doc *ask_view_body(Mem *m, const char *root, unsigned threads, const ViewAsk *a, const char *rel, const char *name, const FigAll *b, const Maps *maps, const FigNotes *unmade) {
    const FigureMesh is = service_mesh(b->is);
    Words mats = {0};
    for (size_t i = 0; i < is.many; i++) PUSH(m, mats, is.mats[i]);
    if (!maps || (a->said && a->show == SHOT_KINDS)) return folder_fail(m, make_say(m, "%s has bones: film shows it (path=%s, figure=%s)", name, jot_quoted(m, jot_t(rel)), jot_quoted(m, jot_t(name))));
    const ShotOf of = {.mesh = is.mesh, .mats = mats, .maps = maps, .stuffs = stuffs_of(m, &b->worn, &mats)};
    Doc *v = view_model(m, root, threads, a, name, &of, 0);
    const char *left = "";
    for (size_t i = 0; i < unmade->n; i++) left = make_say(m, "%s%s%s", left, i ? ", " : "", unmade->p[i]);
    if (*left && !stuff_doc_get(v, "error")) stuff_doc_set(m, v, "not_looked_at", stuff_doc_text(m, make_say(m, "clips %s: not made for this, so not judged; build makes them all", left)));
    return v;
}
