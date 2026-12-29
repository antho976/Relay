// Armour on a figure: src/rig/make.rs, "plates", in C. What hangs over clothes that fell waits for those (body.c, `later`).
#include "fig/plated.h"
#include "dress/strap.h"
#include "dress/swing.h"
#include "dress/wear.h"
#include "fig/say.h"
#include "human/grow.h"
#include "dress/press.h"
bool call_garb_cord(const RShape *of), call_garb_worn(const RShape *of);      // call/figure.h, which has other words for what a body is
#include "over/over.h"

LIST(const Figure *, Bodies);
LIST(PlateSlots, SlotsList);
LIST(StrapPlate, Before);
typedef struct { size_t plate; StrapOns on; } Lent;
LIST(Lent, Lents);
static bool named(RTexts of, Text name) { for (size_t i = 0; i < of.n; i++) if (recipe_alike(of.p[i], name)) return true; return false; }
static Tri3 corners(const Mesh *x, size_t t) { const uint32_t *v = &AT(x->corners, x->from.p[t]); return (Tri3){{AT(x->at, v[0]), AT(x->at, v[1]), AT(x->at, v[2])}}; }
/// The bone a point hangs on most; the last of those alike.
static bool mostly(const Hang *h, Floats on) {
    size_t b = 0;
    for (size_t i = 1; i < HANGS; i++) if (rank(h->c[i].by) >= rank(h->c[b].by)) b = i;
    return h->c[b].by > 0.f && AT(on, h->c[b].bone) != WEAR_NOT;
}
static const PlateMade *plate_of(const FigPlates *l, size_t i) { if (i >= l->n) give_up("a plate that is not there"); return (const PlateMade *)l->made + i; }
static Figure on_skin(Mem *m, const Mesh *mesh, const Figure *under, Ats every, unsigned threads) {
    Figure o = {.mesh = mesh_triangulate(m, mesh)}; const SharesList w = grow_copied(m, o.mesh.at, under, every, (Flags){0}, threads);
    for (size_t v = 0; v < w.n; v++) PUSH(m, o.skin, rig_hang_on(w.p[v], 4));
    return o;
}
bool fig_plated(Mem *m, const RFigureRecipe *r, const FigNeeds *n, const PlaceAsk *places, float size, Figure *f, Pose g, const Figure *under, FigSlot slot, FigMeshes *meshes, Flags on, FigWholes *whole, FigPlates *out, RSpan *at, const char **why) {
    *out = (FigPlates){.first = meshes->n, .size = size};
    if (!r->plates.n) return true;
    Bodies body = {0}; SlotsList slots = {0}; Ids straps = {0}; Before before = {0}; Lents lent = {0}; Ats every = {0}; size_t which = 0;
    for (size_t j = 0; j < f->joints.n; j++) PUSH(m, every, j);
    if (under) PUSH(m, body, under);
    // The whole skin, what is hidden of it too: a plate over a hidden chest is as far out as over a bare one.
    for (size_t i = 0; under && i < meshes->n; i++) if (AT(on, i)) {
        size_t cap = 0; Figure *b = mem_grow(m, NULL, &cap, 1, sizeof *b);
        *b = on_skin(m, &meshes->p[i], under, every, n->threads);
        PUSH(m, body, b);
    }
    Bodies worn = {0}, tight = {0}; bool dressed = false; size_t many = 0;
    SIZED(m, worn, r->parts.n);
    FILL(worn, NULL);
    for (size_t i = 0; i < r->plates.n; i++) {
        const RPlateRecipe *p = &r->plates.p[i];
        *at = p->span;
        if (!under) { *why = rig_words(m, "%s: a plate needs a body: human(), grown muscles or a base()", fig_word(m, p->name)); return false; }
        for (; many < p->after && many < r->parts.n; many++) {
            const RPart *w = &r->parts.p[many].part; Mesh made; size_t cap = 0;
            if (!call_garb_worn(&w->shape) || call_garb_cord(&w->shape)) continue;
            *at = w->span;
            if (!n->part(n->of, m, w, f->name, 0, 0, 0, &made, why)) { *why = rig_words(m, "%s: %s", fig_word(m, w->mat), *why); return false; }
            Figure *b = mem_grow(m, NULL, &cap, 1, sizeof *b);
            *b = on_skin(m, &made, under, every, n->threads);
            worn.p[many] = b;
            dressed = true;
        }
        PlateSlots s; s.mat = slot.slot(slot.of, fig_word(m, p->mat)); s.trim = s.mat;
        if (p->trim.is) s.trim = slot.slot(slot.of, fig_word(m, p->trim.v));
        PUSH(m, slots, s);
        PUSH(m, straps, p->straps ? slot.slot(slot.of, fig_word(m, p->straps->mat)) : UINT32_MAX);
    }
    const PlateAsk ask = {n->near, places}; const PlateSkins both[2] = {{worn.p, worn.n}, {NULL, 0}}; PlateSkins lies[2];
    if (dressed) {
        // Under what is strapped over them clothes lie flat; what hangs from a belt hangs over them as they fall.
        Tri3s all = {0};
        for (size_t i = 0; i < body.n; i++) for (size_t t = 0; t < faces_of(&body.p[i]->mesh); t++) PUSH(m, all, corners(&body.p[i]->mesh, t));
        const Bvh skin = bvh_new(m, all, n->threads);
        for (size_t i = 0; i < worn.n; i++) {
            size_t cap = 0; Figure *b = NULL;
            if (worn.p[i]) { b = mem_grow(m, NULL, &cap, 1, sizeof *b); *b = *worn.p[i]; b->mesh.at = press_drawn(m, b->mesh.at, &skin, 0.007f * size, n->threads); }
            PUSH(m, tight, b);
        }
    }
    lies[0] = both[0]; lies[1] = (PlateSkins){tight.p, tight.n};
    bool gorget = false; PlatesMade made_ = {0};
    for (size_t i = 0; i < r->plates.n; i++) gorget |= recipe_is(r->plates.p[i].name, "gorget");
    if (!plate_all(m, r->plates, f, g, (PlateSkins){body.p, body.n}, lies, slots.p, fig_spares(r), &ask, n->threads, &made_, &which, why)) { *at = r->plates.p[which].span; *why = rig_words(m, "%s: %s", fig_word(m, r->plates.p[which].name), *why); return false; }
    out->made = made_.p; out->n = made_.n;
    for (size_t i = 0; i < r->plates.n; i++) {
        const RPlateRecipe *p = &r->plates.p[i]; PlateMade *made = &AT(made_, i); const uint32_t k = (uint32_t)meshes->n; const char *name = fig_word(m, p->name);
        fig_all(m, &made->mesh, "part", k);
        if (made->through > 0.0005f) PUSH(m, f->notes, rig_words(m, "%s: what is under it comes %.1f mm through it at (%.2f, %.2f, %.2f): a larger out= or a higher stiff=", name, (double)(made->through * 1000.f), (double)made->through_at.c[0], (double)made->through_at.c[1], (double)made->through_at.c[2]));
        if (p->straps) {
            // Round what the lame it is on goes with: a pauldron's goes round the arm, and not over the back beside it.
            Words round = {0}; Floats of; Tri3s near = {0}; StrapsMade s;
            for (size_t o = 0; o < p->over.n; o++) { bool held = false; for (size_t h = 0; h < p->hold.c[1].n; h++) held |= recipe_alike(p->hold.c[1].p[h].a, p->over.p[o]); if (held) PUSH(m, round, fig_word(m, p->over.p[o])); }
            if (!round.n) for (size_t o = 0; o < p->over.n; o++) PUSH(m, round, fig_word(m, p->over.p[o]));
            if (!wear_bones(m, f, round, n->near, &of, why)) { *at = p->span; *why = rig_words(m, "%s: %s", name, *why); return false; }
            Bodies all = {0}; const Bodies *beside = p->hang ? &worn : &tight;
            for (size_t b = 0; b < body.n; b++) PUSH(m, all, body.p[b]);
            for (size_t b = 0; b < beside->n && b < p->after; b++) if (beside->p[b]) PUSH(m, all, beside->p[b]);
            for (size_t b = 0; b < all.n; b++) for (size_t t = 0; t < faces_of(&all.p[b]->mesh); t++) {
                const Figure *u = all.p[b]; const uint32_t *v = &AT(u->mesh.corners, u->mesh.from.p[t]);
                if (mostly(&AT(u->skin, v[0]), of) && mostly(&AT(u->skin, v[1]), of) && mostly(&AT(u->skin, v[2]), of)) PUSH(m, near, corners(&u->mesh, t));
            }
            if (strap_make(m, p, made, before.p, before.n, gorget, near, size, (uint32_t[2]){straps.p[i], slots.p[i].trim}, n->threads, &s)) {
                fig_all(m, &s.mesh, "part", k);
                mesh_add(m, &made->mesh, &s.mesh);
                if (made->has_light) {
                    const Mesh less = spare_fewer(m, &s.mesh, LIGHT_OFF), *a = &s.mesh, *b = &less; const bool may = true; Flags keep = {0};
                    // Its rivets are the plate's own part: its pictures find them there.
                    const LightGones gone = spare_laid(m, &a, &b, &may, NULL, 1, n->threads);
                    for (size_t t = 0; t < faces_of(&less); t++) PUSH(m, keep, !AT(AT(gone, 0).light, t));
                    const Mesh rest = mesh_keep(m, &less, keep);
                    mesh_add(m, &made->light, &rest);
                }
                PUSH(m, lent, ((Lent){i, s.other}));
            }
        }
        if (made->has_light) {
            fig_box_uv(m, &made->light);
            fig_all(m, &made->light, "part", k);
            PUSH(m, *whole, ((FigWhole){k, made->mesh}));
            PUSH(m, *meshes, made->light);
        } else PUSH(m, *meshes, made->mesh);
        PUSH(m, before, ((StrapPlate){name, made}));
    }
    // Then the bones that carry them; what hangs on the edge of another hangs from it.
    Ats last = {0};                                            // of each plate, the last bone of one that hangs
    for (size_t i = 0; i < r->plates.n; i++) {
        const RPlateRecipe *p = &r->plates.p[i]; PlateMade *made = &made_.p[i]; size_t from = NO_BONE;
        for (size_t o = i; p->hang && from == NO_BONE && o-- > 0;) if (last.p[o] != NO_BONE && named(p->above, r->plates.p[o].name)) from = last.p[o];
        made->lames = harness_add_to(m, f, before.p[i].name, made->lames, made->frames, p->hang, from);
        PUSH(m, last, p->hang ? f->joints.n - 1 : NO_BONE);
    }
    // What turns over the end of another plate stays over it.
    for (size_t i = 0; i < r->plates.n; i++) {
        const PlateMade *made = &made_.p[i];
        if (!made->lames.n || made->lames.n > made->frames.n || r->plates.p[i].hang) continue;
        for (size_t o = 0; o < i; o++) {
            const PlateMade *x = &made_.p[o];
            if (named(r->plates.p[i].above, r->plates.p[o].name) && x->lames.n == 1) harness_over_edge(m, f, AT(made->lames.p[made->lames.n - 1], 0).bone, &made->frames.p[made->lames.n - 1], AT(x->lames.p[0], 0).bone, x->outer);
        }
    }
    // A strap that begins on another plate goes with that one there.
    for (size_t i = 0; i < lent.n; i++) for (size_t k = 0; k < lent.p[i].on.n; k++) { const StrapOn *q = &lent.p[i].on.p[k]; Shares h = AT(AT(made_, q->plate).lames, q->lame); PUSH(m, made_.p[lent.p[i].plate].lames, h); }
    return true;
}
SharesList fig_plate_held(Mem *m, const FigPlates *l, size_t which, const Mesh *mesh, Ats own) {
    const Layer *on = mesh_layer(mesh, SHEET_HANG); Floats of = {0};
    for (size_t i = 0; i < own.n; i++) PUSH(m, of, on ? AT(on->data.f32, own.p[i]) : 0.f);
    return plate_held(m, of, plate_of(l, which)->lames);
}
Tri3s fig_plate_strapped(Mem *m, const RFigureRecipe *r, const FigPlates *l, size_t after) {
    Tri3s o = {0};
    for (size_t i = 0; i < l->n; i++) { const RPlateRecipe *p = &r->plates.p[i]; if (p->after > after && !p->hang && !p->helm.is) for (size_t t = 0; t < plate_of(l, i)->outer.n; t++) PUSH(m, o, plate_of(l, i)->outer.p[t]); }
    return o;
}
Tri3s fig_plate_outer(const FigPlates *l, size_t which) { return plate_of(l, which)->outer; }
size_t fig_plate_named(const RFigureRecipe *r, const char *name) { for (size_t i = 0; i < r->plates.n; i++) if (recipe_is(r->plates.p[i].name, name)) return i; return NO_BONE; }
Flags fig_plate_pressed(Mem *m, const RFigureRecipe *r, const FigPlates *l, const Figure *f, const Mesh *mesh, Hangs *skin, Ats after, unsigned threads) {
    OverStraps on = {0};
    for (size_t i = 0; i < l->n; i++) {
        const PlateMade *x = plate_of(l, i); const RPlateRecipe *p = &r->plates.p[i];
        if (!p->hang && !p->helm.is && AT(x->lames, 0).n == 1 && x->frames.n == 1 && x->outer.n && x->rim.n) PUSH(m, on, over_strap(m, x->lames.p[0].p[0].bone, p->after, x->outer, x->rim, threads));
    }
    return over_strapped(m, mesh->at, after, *skin, f, l->size, on, threads);
}
/// Whether the lames over a shoulder tip up with a raised arm: one looks in under them, and what they cover at rest is seen.
static bool tips(const PlateMade *x, Flags clavicle, Flags below) {
    bool any = false;
    if (x->frames.n < 2) return false;
    for (size_t i = 0; i < x->lames.n; i++) for (size_t k = 0; k < x->lames.p[i].n; k++) { any |= AT(clavicle, x->lames.p[i].p[k].bone); if (AT(below, x->lames.p[i].p[k].bone)) return false; }
    return any;
}
/// Of each bone: 1 of the left, 2 of the right; whether it is a collar bone or a hand or hangs from one.
static void ways(Mem *m, const Figure *f, Flags *left, Flags *clavicle, Flags *below) {
    *left = *clavicle = *below = (Flags){0};
    for (size_t j = 0; j < f->joints.n; j++) {
        const char *s = moved_plain(m, f->joints.p[j].name); const size_t n = strlen(s); bool c = false, h = false;
        PUSH(m, *left, n > 1 && !strcmp(s + n - 2, "_l") ? 1 : n > 1 && !strcmp(s + n - 2, "_r") ? 2 : 0);
        for (size_t k = j, i = 0; k != NO_BONE && i <= f->joints.n; k = AT(f->joints, k).parent, i++) { c |= !strncmp(f->joints.p[k].name, "clavicle", 8); h |= !strncmp(f->joints.p[k].name, "hand", 4); }
        PUSH(m, *clavicle, c);
        PUSH(m, *below, h);
    }
}
void fig_plate_hides(Mem *m, const RFigureRecipe *r, const FigPlates *l, const Figure *f, const Mesh *mesh, Hangs skin, Ids part, Ids side, Ats below_, Floats turned, Ids *covered, unsigned threads) {
    bool any = false;
    for (size_t i = 0; i < r->plates.n; i++) any |= r->plates.p[i].hide;
    if (!any) return;
    const OverFaced own = over_faced(m, &f->mesh), worn = over_faced(m, mesh); const size_t was = faces_of(&f->mesh); Flags left, clavicle, below;
    ways(m, f, &left, &clavicle, &below);
    for (size_t i = 0; i < l->n; i++) {
        const PlateMade *x = plate_of(l, i); Tri3s tris = {0}; uint8_t of = 0; bool one = true, begun = false; Floats a = {0}, b = {0};
        if (!r->plates.p[i].hide || tips(x, clavicle, below)) continue;
        Mem own_, *m = &own_;
        mem_open(&own_);
        for (size_t t = 0; t < part.n; t++) if (!AT(side, t) && part.p[t] == l->first + i) PUSH(m, tris, corners(mesh, t));
        // One of the right leg has nothing under it on the left one, however near that stands.
        for (size_t k = 0; k < x->lames.n; k++) for (size_t c = 0; c < x->lames.p[k].n; c++) { const uint8_t s = AT(left, x->lames.p[k].p[c].bone); if (!begun) of = s; else one &= s == of; begun = true; }
        const uint8_t not = one && of ? (uint8_t)(3 - of) : 0;
#define OTHER(me, sk, t) ({ bool o_ = false; for (uint32_t c_ = (me)->from.p[t]; not && c_ < (me)->from.p[(t) + 1]; c_++) o_ |= AT(left, AT(sk, AT((me)->corners, c_)).c[0].bone) == not; o_; })
        for (size_t t = 0; t < was; t++) PUSH(m, a, OTHER(&f->mesh, f->skin, t) ? 0.f : 1.f);
        for (size_t t = 0; t < part.n; t++) PUSH(m, b, AT(below_, part.p[t]) != NO_BONE && r->plates.p[i].after >= below_.p[part.p[t]] && !OTHER(mesh, skin, t) ? AT(turned, t) : 0.f);
        const Bvh tree = bvh_new(m, tris, threads);
        Ids gone = over_under(m, &own, &tree, x->rim, (Floats){0}, a, threads);
        for (size_t t = 0; t < gone.n; t++) AT(*covered, gone.p[t]) = (uint32_t)(l->first + i) + 1;
        gone = over_under(m, &worn, &tree, x->rim, (Floats){0}, b, threads);
        for (size_t t = 0; t < gone.n; t++) AT(*covered, was + gone.p[t]) = (uint32_t)(l->first + i) + 1;
        mem_close(&own_);
    }
}
void fig_plate_marks(Mem *m, const FigPlates *l, Mesh *mesh, Ids part) {
    const Layer *lame = mesh_layer(mesh, "strip"); Data d = {.kind = OF_U32};
    if (!l->n) return;
    for (size_t t = 0; t < part.n; t++) {
        const size_t p = (size_t)part.p[t] - l->first;
        if (part.p[t] < l->first || p >= l->n) { PUSH(m, d.u32, 0); continue; }
        const float z = lame ? AT(lame->data.v3, t * 3).c[2] : 0.f;
        PUSH(m, d.u32, z < -0.5f ? (uint32_t)p * 64 + (uint32_t)roundf(-z) : UINT32_MAX);
    }
    if (!mesh_set(m, mesh, "plate", BY_FACE, &d)) give_up("a layer of another length");
}
void fig_plate_stiff(Mem *m, const RFigureRecipe *r, Figure *f) {
    if (!r->plates.n) return;
    const Layer *plate = mesh_layer(&f->mesh, "plate"), *part = mesh_layer(&f->mesh, "part"), *mat = mesh_layer(&f->mesh, "mat"); Ids of = {0}; Data d = {.kind = OF_U32};
    for (size_t i = 0; i < f->parts.n; i++) {
        uint32_t is = UINT32_MAX;
        // Of two of one name the last counts.
        for (size_t p = 0; p < r->plates.n; p++) if (r->plates.p[p].straps && recipe_is(r->plates.p[p].name, f->parts.p[i])) for (size_t s = 0; s < f->mats.n; s++) if (recipe_is(r->plates.p[p].straps->mat, f->mats.p[s])) { is = (uint32_t)s; break; }
        PUSH(m, of, is);
    }
    if (plate && part && mat) {
        for (size_t t = 0; t < plate->data.u32.n; t++) { const uint32_t p = AT(part->data.u32, t), is = p < of.n ? of.p[p] : UINT32_MAX; PUSH(m, d.u32, plate->data.u32.p[t] > 0 && is != UINT32_MAX && is == AT(mat->data.u32, t)); }
        if (!mesh_set(m, &f->mesh, "leather", BY_FACE, &d)) give_up("a layer of another length");
    }
    harness_stiffen(m, f);
}
const char *fig_placed(Mem *m, const Figure *f, Pose g, const char *said, NearAsk near, const PlaceAsk *places, unsigned threads, V3 *out);
const char *fig_placed(Mem *m, const Figure *f, Pose g, const char *said, NearAsk near, const PlaceAsk *places, unsigned threads, V3 *out) {
    const PlateAsk ask = {near, places}; const char *why = NULL;
    return plate_place(m, f, g, said, &ask, threads, out, &why) ? NULL : why;
}
