// `view` with overlay="hulls": what a game bumps into, over the model in grey: each hull hatched and edged in a colour of its own, so that one sees through it what it
// stands for; and in words where a body would stop in the air, and what of the model it would go through. Four of twenty strangers could not look at their collision and
// two shipped a door that was shut and a gallery that was a wall.
#include "service/hulls.h"
#include "service/join.h"
#include "review/body.h"
#include "sight/sight.h"
#include <math.h>
#include <string.h>

bool duty_hulls_is(Duty *a) {
    const Tree *o = jot_get(a->req, "overlay");
    return jot_is(o, "hulls") || (o->kind == JSON_LIST && o->n == 1 && jot_is(jot_at(o, 0), "hulls"));
}
Tree *duty_do_hulls(Duty *a) {
    Mem *m = a->m;
    Made made;
    Words only = {0};
    const char *rel = duty_said(a, a->req, "path"), *name = duty_said(a, a->req, "asset");
    if (!rel) rel = duty_said(a, a->req, "recipe");
    if (!rel || duty_figure_file(rel)) return WRONG(a, "overlay=\"hulls\" is of a recipe's asset: art_view(\"art/x.star\", \"SM_X\", overlay=\"hulls\")");
    if (name) PUSH(m, only, name);
    if (!duty_made(a, rel, &only, &made)) return NULL;
    const Built *b = NULL;
    const char *listed = "";
    for (size_t i = 0; i < made.ones.n; i++) { const BuiltOne *o = &made.ones.p[i]; listed = jot_fmt(m, "%s%s%s", listed, i ? ", " : "", o->name); if (made.ones.n == 1 || (name && !strcmp(name, o->name))) b = o->built; }
    if (!b) return WRONG(a, "name one with asset: %s", listed);
    if (!b->collision.n) return WRONG(a, "%s has no collision: done(collide=\"convex\", hulls=8), or \"mesh\" for what one walks into", b->name);
    Words mats = {0};
    size_t corners = 0;
    PUSH(m, mats, "Model");
    for (size_t i = 0; i < b->collision.n; i++) { if (i < 250) PUSH(m, mats, jot_fmt(m, "UCX_%02zu", i)); corners += b->collision.p[i].at.n; }
    SightHull air, bare;
    Mesh *all = NEW(m, Mesh, sight_hulls(m, &b->mesh, b->collision.p, b->collision.n, a->tool->threads, &air, &bare));
    BodyOf body = review_asset(m, b->name, all, mats.p, mats.n, NULL, made.r.text);
    body.painted = true;
    body.looks = (Materials){0};
    for (size_t i = 0; i < mats.n; i++) {
        Material g = material_plain();
        g.name = mats.p[i];
        g.color = v3(.42f, .42f, .41f);
        // Round the wheel by the golden angle, bright whatever the light.
        const float h = (float)(i * 137u % 360u) / 60.f;
        for (int k = 0; i && k < 3; k++) g.emit.c[k] = withinf(fabsf(fmodf(h + (k == 0 ? 0.f : k == 1 ? 4.f : 2.f), 6.f) - 3.f) - 1.f, .05f, 1.f) * .9f;
        if (i) g.color = v3(0.f, 0.f, 0.f);
        PUSH(m, body.looks, g);
    }
    Tree *ask = jot_copy(m, a->req);
    jot_set(m, ask, "overlay", jot_words(m, jot_t("lit")));
    Tree *v = duty_answer(a, sight_call(m, star_open(m, NULL), a->root, duty_json(m, ask), &body, a->tool->threads));
    if (!v) return NULL;
    jot_set(m, v, "tris", jot_whole(m, (int64_t)b->report.tris));
    Box3 box;
    if (mesh_box(&b->mesh, &box)) { const V3 e = sub(box.hi, box.lo); jot_set(m, v, "metres", jot_say(m, "%.3g wide, %.3g deep, %.3g high", (double)e.c[0], (double)e.c[1], (double)e.c[2])); }
    jot_set(m, v, "hulls", jot_say(m, "%zu of %zu corners, each a colour, over the model in grey", b->collision.n, corners));
    jot_set(m, v, "air", jot_words(m, jot_t(air.share < .02 ? "nowhere does a body stop in the air" : jot_fmt(m, "%.0f%% of what a body touches stands off the model, up to %.3g m at [%.3g, %.3g, %.3g] (UCX_%02zu): it stops there in the air. More hulls=, or collide=\"mesh\" for what one goes into",
        air.share * 100., (double)air.most_, (double)air.at.c[0], (double)air.at.c[1], (double)air.at.c[2], air.hull))));
    jot_set(m, v, "through", jot_words(m, jot_t(bare.share < .02 ? "nothing of it is gone through" : jot_fmt(m, "%.0f%% of its surface no hull holds, up to %.3g m off one at [%.3g, %.3g, %.3g]: a body goes through that, as is right for leaves and cloth",
        bare.share * 100., (double)bare.most_, (double)bare.at.c[0], (double)bare.at.c[1], (double)bare.at.c[2]))));
    return v;
}
