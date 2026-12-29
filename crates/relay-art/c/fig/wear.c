#include "fig/wear.h"
#include "fig/say.h"
#include "fig/lay.h"
#include "dress/wear.h"
#include "glove/glove.h"
#include "human/grow.h"
#include "call/figure.h"
#include "shoe/shoe.h"

static void zeroes(Mem *m, Mesh *mesh, const char *name) { Data d = {.kind = OF_F32}; d.f32 = (Floats){0}; SIZED(m, d.f32, faces_of(mesh)); FILL(d.f32, 0.f); if (!mesh_set(m, mesh, name, BY_FACE, &d)) give_up("a layer of another length"); }
static const char *joined(Mem *m, RTexts t) { const char *o = ""; for (size_t i = 0; i < t.n; i++) o = rig_words(m, "%s%s%s", o, i ? ", " : "", fig_word(m, t.p[i])); return o; }

bool fig_clothes(Mem *m, const RFigureRecipe *r, const FigNeeds *n, Figure *f, Pose g, const Figure *under, FigSlot slot, uint32_t first, Floats *hidden, Fits *out, RSpan *at, const char **why) {
    for (size_t i = 0; i < r->clothes.n; i++) {
        const RGarment *c = &r->clothes.p[i]; const char *mat = fig_word(m, c->mat); Words names = {0}; Floats on = {0}; uint32_t k = first + (uint32_t)i; Mesh mesh;
        *at = c->span;
        if (!under) { *why = "wear() needs a body: grown muscles or a base()"; return false; }
        for (size_t b = 0; b < c->bones.n; b++) PUSH(m, names, fig_word(m, c->bones.p[b]));
        if (!wear_clothed(m, f, names, n->near, &on, why)) return false;
        Floats s = wear_inside(m, f, g, &under->mesh, under->skin, on);
        Mesh *fine = NULL;
        if (c->creases) {
            const RCreases *w = c->creases; size_t cap = 0; Mesh *own = mem_grow(m, NULL, &cap, 1, sizeof *own); Ats beside = {0}; Mem creased;
            mem_open(&creased);
            wear_creased(&creased, &under->mesh, under->skin, s, (float)c->out, c->soft, f, &(CreaseAsk){(float)w->much, (float)w->wide, (float)c->out, r->plates.n > 8 && w->fine == 1 && r->texture && !(r->done && r->done->full) ? 0 : w->fine, w->seams, w->pulls}, n->threads, &mesh, own, &beside);
            MEM_KEEP(m, &creased, MEM_ROOT(mesh), MEM_ROOT(*own), MEM_ROOT(beside));
            fine = own;
            if (beside.n) { const char *all = ""; for (size_t b = 0; b < beside.n; b++) all = rig_words(m, "%s%sline %zu", all, b ? ", " : "", beside.p[b] + 1); PUSH(m, f->notes, rig_words(m, "%s: beside it, so they do nothing: pulls= %s", mat, all)); }
        } else mesh = wear_cut(m, &under->mesh, s, (float)c->out, c->soft);
        fig_ringed(m, c, r->plates.n, &mesh, fine);
        if (!faces_of(&mesh)) { *why = rig_words(m, "%s covers no skin: none hangs on %s", mat, joined(m, c->bones)); return false; }
        uint32_t own = slot.slot(slot.of, mat);
        fig_box_uv(m, &mesh);
        fig_all(m, &mesh, "mat", own);
        zeroes(m, &mesh, "wear");
        zeroes(m, &mesh, "rand");
        fig_all(m, &mesh, "part", k);
        PUSH(m, out->cut, mesh);
        if (fine) PUSH(m, out->fine, ((FinePart){k, own, fine}));
        if (c->hide) { size_t was = hidden->n; for (; was < s.n; was++) PUSH(m, *hidden, -0.5f); for (size_t v = 0; v < s.n; v++) hidden->p[v] = mostf(hidden->p[v], s.p[v]); }
    }
    return true;
}

// ---- shoes and gloves
bool fig_boot_top(Mem *m, const RFigureRecipe *r, const Figure *f, Pose g, float out[2]) {
    float high = 0.f, x; bool any = false; Words plain; size_t foot, knee, hip;
    for (size_t i = 0; i < r->shoes.n; i++) if (shoe_close(&r->shoes.p[i], &x)) { high = any ? mostf(high, x) : x; any = true; }
    if (!any) return false;
    plain = moved_plains(m, f);
    foot = moved_find(plain, "foot_l"); knee = moved_find(plain, "calf_l"); hip = moved_find(plain, "thigh_l");
    if (foot == NO_BONE || knee == NO_BONE || hip == NO_BONE) return false;
    V3 a = AT(g, foot).t, b = AT(g, knee).t, c = AT(g, hip).t;
    float top = high > 1.f ? b.c[2] + (c.c[2] - b.c[2]) * leastf(high - 1.f, 0.9f) : a.c[2] + (b.c[2] - a.c[2]) * high;
    // As long as the leg is along itself: by how high it stands, one that lies down has no length.
    float leg = len(sub(c, b)) + len(sub(b, a));
    out[0] = top + 0.06f * leg;
    out[1] = 0.03f * leg;
    return leg > 0.f;
}
void fig_boot_finer(Mem *m, Figure *f, const float near[2]) {
    Edges between = {0}; Mesh mesh = grow_finer(m, &f->mesh, near[0], near[1], &between); size_t first = f->mesh.at.n; Morphs morphs = {0};
    for (size_t i = 0; i < between.n; i++) {
        Shares w = {0}; Hang a = AT(f->skin, between.p[i].v[0]), b = AT(f->skin, between.p[i].v[1]);
        for (int k = 0; k < HANGS; k++) PUSH(m, w, ((Share){a.c[k].bone, a.c[k].by / 2.f}));
        for (int k = 0; k < HANGS; k++) { size_t j = 0; while (j < w.n && w.p[j].bone != b.c[k].bone) j++; if (j < w.n) w.p[j].by += b.c[k].by / 2.f; else PUSH(m, w, ((Share){b.c[k].bone, b.c[k].by / 2.f})); }
        PUSH(m, f->skin, rig_hang(w));
    }
    // And a smile or a fuller calf moves a new point as it does the two it is between.
    for (size_t i = 0; i < f->morphs.n; i++) {
        Morph x = {f->morphs.p[i].name, {0}}; V3s by = {0};
        SIZED(m, by, first + between.n);
        FILL(by, v3(0.f, 0.f, 0.f));
        for (size_t k = 0; k < f->morphs.p[i].moves.n; k++) { Move v = f->morphs.p[i].moves.p[k]; PUSH(m, x.moves, v); AT(by, v.v) = v.by; }
        for (size_t v = 0; v < between.n; v++) {
            V3 d = mul(add(AT(by, between.p[v].v[0]), AT(by, between.p[v].v[1])), 0.5f);
            if (d.c[0] != 0.f || d.c[1] != 0.f || d.c[2] != 0.f) { by.p[first + v] = d; PUSH(m, x.moves, ((Move){(uint32_t)(first + v), d})); }
        }
        PUSH(m, morphs, x);
    }
    f->morphs = morphs;
    f->mesh = mesh;
}
/// What kind of garment a shape is.
static Text kind_of(const RShape *s) { const RClothFall *f = call_garb_fall(s); return f && f->cut.is == CUT_WEAR ? f->cut.wear->kind : (Text){0}; }
bool fig_trousers(const RShape *s) { return recipe_is(kind_of(s), "trousers"); }
static bool ends_over(const RShape *s) { static const char *const OVER[] = {"shirt", "tshirt", "jacket", "vest", "cowl", "shawl", "shorts"}; const Text k = kind_of(s); for (size_t i = 0; i < sizeof OVER / sizeof *OVER; i++) if (recipe_is(k, OVER[i])) return true; return false; }
bool fig_fitted(Mem *m, const RFigureRecipe *r, const FigNeeds *n, Figure *f, Pose g, const Figure *under, FigSlot slot, Fits *out, RSpan *at, const char **why) {
    const FittedSlot names = {slot.of, slot.slot}; const char *bad = NULL;
    for (size_t i = 0; i < r->shoes.n; i++) {
        const RShoesRecipe *s = &r->shoes.p[i]; ShoesMade made; float turn = -0.f;
        *at = s->span;
        if (!under) { *why = "shoes(): they need a body: human(), grown muscles or a base()"; return false; }
        if (!shoe_make(m, s, f, g, (ShoeSkins){&under, 1}, names, n->threads, &made, &bad)) { *why = rig_words(m, "shoes(): %s", bad); return false; }
        if (f->pitch != 0.f) { *why = "shoes(): it stands in high heels already: put shoes on the body as it was before them"; return false; }
        f->lift = mostf(f->lift, made.lift);
        if (made.arches.n) f->high = made.lift;
        for (size_t k = 0; k < made.arches.n; k++) turn += to_degrees(made.arches.p[k].turn);
        f->pitch = turn / (float)(made.arches.n ? made.arches.n : 1);
        f->arches = made.arches;
        for (size_t k = 0; k < made.of.n; k++) {
            Fitted one = made.of.p[k]; size_t l = strlen(one.name), most_ = one.after; bool before = false, any = false;
            // What ends far over a boot may be put on between them, and what goes down to it may not: it would go in too.
            while (most_ < r->parts.n && !fig_trousers(&r->parts.p[most_].part.shape)) most_++;
            for (size_t i = one.after; i < most_ && most_ < r->parts.n; i++) if (call_garb_worn(&r->parts.p[i].part.shape) && !ends_over(&r->parts.p[i].part.shape)) most_ = r->parts.n;
            for (size_t i = 0; i < r->parts.n; i++) if (fig_trousers(&r->parts.p[i].part.shape)) { any = true; before |= i < one.after; }
            const bool is = most_ < r->parts.n;
            // Asked for in words and not done: said, not passed over.
            if (s->tuck.is && s->tuck.v && l > 1 && !strcmp(one.name + l - 2, "_l") && !(one.tucks && (is || before)))
                PUSH(m, f->notes, !one.tucks ? rig_words(m, "shoes(%s, tuck=True): these are too low to put trousers into; ask for a higher pair, as riding, or high=", rig_quoted(m, fig_word(m, s->kind)))
                    : any ? "shoes(tuck=True) did not take the trousers in: a coat or a dress was put on between the two; add the trousers before it" : "shoes(tuck=True) has nothing to take in: add cloth.wear(\"trousers\") to the figure");
            if (one.tucks && is) one.after = most_ + 1;
            PUSH(m, out->on, one);
        }
    }
    for (size_t i = 0; i < r->gloves.n; i++) {
        *at = r->gloves.p[i].span;
        if (!under) { *why = "gloves(): they need a body: human(), grown muscles or a base()"; return false; }
        if (!glove_make(m, &r->gloves.p[i], f, g, under, names, n->threads, &out->on, &bad)) { *why = rig_words(m, "gloves(): %s", bad); return false; }
    }
    return true;
}
SharesList fig_fit_held(Mem *m, const Fits *fits, size_t which, const Mesh *mesh, Ats own) {
    const Layer *of = mesh_layer(mesh, FITTED_MARK); const SharesList *hang = &AT(fits->on, which).hang; SharesList o = {0};
    for (size_t i = 0; i < own.n; i++) { size_t v = of && of->data.kind == OF_F32 ? place((double)AT(of->data.f32, own.p[i])) : 0; PUSH(m, o, v < hang->n ? hang->p[v] : (Shares){0}); }
    return o;
}
/// The skin of one mesh in a shoe gives way to it; of `own` points only, where there is a list.
static void gives_way(Mem *m, const FittedOver *on, V3s *points, Hangs *skin, const Flags *own) {
    V3s to = {0};
    for (size_t v = 0; v < points->n; v++) {
        V3 p = points->p[v]; Shares w = {0}; float much; bool is = !own || AT(*own, v);
        if (is && on->holds && on->holds(on->of, m, p, &w, &much)) {
            Shares all = {0}; Hang h = AT(*skin, v);
            for (int k = 0; k < HANGS; k++) PUSH(m, all, ((Share){h.c[k].bone, h.c[k].by * (1.f - much)}));
            for (size_t k = 0; k < w.n; k++) { size_t j = 0; while (j < all.n && all.p[j].bone != w.p[k].bone) j++; if (j < all.n) all.p[j].by += w.p[k].by * much; else PUSH(m, all, ((Share){w.p[k].bone, w.p[k].by * much})); }
            AT(*skin, v) = rig_hang_on(all, 4);
        }
        PUSH(m, to, is && on->pressed ? on->pressed(on->of, p) : p);
    }
    *points = to;
}
static bool all_in(const FittedOver *on, const Mesh *mesh, size_t t) { for (uint32_t c = mesh->from.p[t]; c < mesh->from.p[t + 1]; c++) if (!on->hides(on->of, AT(mesh->at, mesh->corners.p[c]))) return false; return true; }
typedef struct { const FittedOver *on; Floats of; float side; bool tucks, legs; } Into;
/// Where a point of a garment goes for a shoe of this side.
static V3 into(const void *of, size_t v, V3 p) {
    const Into *x = of; const float s = AT(x->of, v);
    if (s * x->side < 0.f) return p;
    const V3 own = s != 0.f && p.c[0] * s < 0.002f ? v3(0.002f * s, p.c[1], p.c[2]) : p, q = x->tucks ? x->on->tucked(x->on->of, own, x->legs && s != 0.f) : x->on->cleared(x->on->of, own);
    return q.c[0] == own.c[0] && q.c[1] == own.c[1] && q.c[2] == own.c[2] ? p : q;
}
void fig_shod(Mem *m, const Fits *fits, FigWorns worn, Figure *f, Mesh *mesh, Hangs *skin, Ids part, uint32_t shod, Ids *covered, unsigned threads) {
    size_t at = faces_of(&f->mesh);
    for (size_t i = 0; i < fits->on.n; i++) {
        const Fitted *one = &fits->on.p[i]; Flags own = {0};
        SIZED(m, own, mesh->at.n);
        FILL(own, 0);
        for (size_t t = 0; t < part.n; t++) if (part.p[t] < shod) for (uint32_t c = mesh->from.p[t]; c < mesh->from.p[t + 1]; c++) AT(own, mesh->corners.p[c]) = 1;
        gives_way(m, &one->on, &f->mesh.at, &f->skin, NULL);
        gives_way(m, &one->on, &mesh->at, skin, &own);
        for (size_t k = 0; k < worn.n; k++) {
            const FigWorn *w = &worn.p[k]; Into to = {.on = &one->on, .tucks = one->tucks, .legs = w->legs}; float high = -3.40282347e+38f; Tri3s tris = {0};
            if (w->nth >= one->after) continue;
            for (size_t t = 0; t < part.n; t++) if (part.p[t] == shod + i) for (uint32_t c = mesh->from.p[t]; c < mesh->from.p[t + 1]; c++) { const V3 p = AT(mesh->at, mesh->corners.p[c]); to.side = to.side + p.c[0]; high = mostf(high, p.c[2]); }
            to.of = fitted_sides(m, mesh, part, (uint32_t)w->mesh, high + 0.12f);
            fitted_moved(m, mesh, part, (uint32_t)w->mesh, w->thick, (FittedMove){&to, into});
            if (one->tucks || !w->hide) continue;
            for (size_t t = 0; t < part.n; t++) if (part.p[t] == w->mesh) { const uint32_t *v = &AT(mesh->corners, mesh->from.p[t]); PUSH(m, tris, ((Tri3){{AT(mesh->at, v[0]), AT(mesh->at, v[1]), AT(mesh->at, v[2])}})); }
            const Bvh over = bvh_new(m, tris, threads);
            for (size_t t = 0; t < part.n; t++) {
                bool all = part.p[t] == shod + i;
                for (uint32_t c = mesh->from.p[t]; all && c < mesh->from.p[t + 1]; c++) all = one->on.under && one->on.under(one->on.of, AT(mesh->at, mesh->corners.p[c]), &over);
                if (all) AT(*covered, at + t) = (uint32_t)w->mesh + 1;
            }
        }
        if (!one->hide) continue;
        for (size_t t = 0; t < at; t++) if (all_in(&one->on, &f->mesh, t)) AT(*covered, t) = shod + (uint32_t)i + 1;
        // The body's own, what is cut from its skin, and what goes into them.
        for (size_t t = 0; t < part.n; t++) {
            bool goes = part.p[t] < shod;
            for (size_t k = 0; !goes && one->tucks && k < worn.n; k++) goes = worn.p[k].mesh == part.p[t] && worn.p[k].nth < one->after;
            if (goes && all_in(&one->on, mesh, t)) AT(*covered, at + t) = shod + (uint32_t)i + 1;
        }
    }
}
