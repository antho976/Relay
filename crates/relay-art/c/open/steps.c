// What a recipe takes out of a finished figure and puts to it, one step after another.
//
// It is painted by then, so what comes back has its pictures as it had them, and it has no clips yet, so all of them are made for the bones it has
// now. A second set of bones goes as the first does. New skin is written down as such until the last step is done (`FRESH`): then it is of what was
// said it should be of, or of what the skin beside it is.
#include "open/steps.h"
#include "open/in.h"
#include "fig/fallen.h"
#include "fig/say.h"

static const char FRESH[] = "open fresh", STEP[] = "open step", MOVED[] = "open moved";         // by face: 0, or 1 and what new skin it is of, `insides`; which step it came with; 0, or 1 and which of `shifts`
/// Where it was cut and is open since: the line, and skin that would close it.
typedef struct { V3s line; OpenSkin lid; } Hole;
LIST(Hole, Holes);
typedef struct { Mem *m; const RFigureRecipe *r; const FigNeeds *n; Figure f; FigMaps *maps; Holes holes; OpenShifts shifts; RTextOpt *insides; size_t many, cap; const char *why; } Doing;

static Words words_of(Mem *m, const RTexts *t) { Words o = {0}; for (size_t i = 0; i < t->n; i++) PUSH(m, o, fig_word(m, t->p[i])); return o; }
static V3 near3(D3 v) { return v3((float)v.c[0], (float)v.c[1], (float)v.c[2]); }
/// What is meant, for a figure that `r` said. Of what was hung on it, only what was there when it was said.
static OpenWhat what_of(Mem *m, const ROpenWhat *w, const RFigureRecipe *r, const Figure *f) {
    OpenWhat o = {.names = words_of(m, &w->names), .parts = UINT32_MAX};
    if (w->within.n == 2) {
        const V3 a = near3(w->within.p[0]), b = near3(w->within.p[1]);
        o.boxed = true;
        for (int k = 0; k < 3; k++) { o.box.lo.c[k] = leastf(a.c[k], b.c[k]); o.box.hi.c[k] = mostf(a.c[k], b.c[k]); }
    }
    if (w->at.is) { o.round = true; o.at = near3(w->at.v); o.r = (float)w->r; }
    if (r->parts.n > w->parts && f->parts.n >= r->parts.n) o.parts = (uint32_t)(f->parts.n - r->parts.n + w->parts);
    return o;
}

// ---- skins, put together and picked from
static void drop_layer(Mem *m, Mesh *g, const char *name) { Layers o = {0}; for (size_t i = 0; i < g->layers.n; i++) if (strcmp(g->layers.p[i].name, name)) PUSH(m, o, g->layers.p[i]); g->layers = o; }
static Data backwards(Mem *m, const Data *d, bool ways) {
    Ids c = {0}; const size_t n = data_len(d);
    for (size_t t = 0; t + 2 < n; t += 3) { PUSH(m, c, (uint32_t)t); PUSH(m, c, (uint32_t)t + 2); PUSH(m, c, (uint32_t)t + 1); }
    Data o = data_pick(m, d, c);
    if (ways && o.kind == OF_V3) for (size_t i = 0; i < o.v3.n; i++) o.v3.p[i] = mul(o.v3.p[i], -1.f);
    return o;
}
/// These faces alone, with the points they use; `over`: looking the other way.
static OpenSkin picked(Mem *m, const OpenSkin *s, Flags keep, bool over) {
    OpenSkin o = {0}; Ids to = {0}, points = {0}, faces = {0}, corners = {0};
    SIZED(m, to, s->mesh.at.n);
    FILL(to, UINT32_MAX);
    for (size_t t = 0; t < keep.n; t++) {
        if (!keep.p[t]) continue;
        PUSH(m, faces, (uint32_t)t); PUSH(m, o.fresh, AT(s->fresh, t));
        for (uint32_t c = (uint32_t)t * 3; c < (uint32_t)t * 3 + 3; c++) {
            uint32_t *is = &AT(to, AT(s->mesh.corners, c));
            if (*is == UINT32_MAX) { *is = (uint32_t)points.n; PUSH(m, points, AT(s->mesh.corners, c)); }
            PUSH(m, corners, c); PUSH(m, o.mesh.corners, *is);
        }
        PUSH(m, o.mesh.from, (uint32_t)(faces.n - 1) * 3);
    }
    PUSH(m, o.mesh.from, (uint32_t)faces.n * 3);
    for (size_t i = 0; i < points.n; i++) { const uint32_t v = points.p[i]; PUSH(m, o.mesh.at, AT(s->mesh.at, v)); PUSH(m, o.skin, AT(s->skin, v)); PUSH(m, o.was, AT(s->was, v)); PUSH(m, o.own, AT(s->own, v)); }
    for (size_t i = 0; i < s->mesh.layers.n; i++) { const Layer *l = &s->mesh.layers.p[i]; PUSH(m, o.mesh.layers, ((Layer){l->name, l->by, data_pick(m, &l->data, l->by == BY_POINT ? points : l->by == BY_FACE ? faces : corners)})); }
    for (size_t i = 0; i < s->morphs.n; i++) {
        Morph x = {s->morphs.p[i].name, {0}}; const MoveList *l = &s->morphs.p[i].moves;
        for (size_t k = 0; k < l->n; k++) if (AT(to, l->p[k].v) != UINT32_MAX) PUSH(m, x.moves, ((Move){to.p[l->p[k].v], l->p[k].by}));
        PUSH(m, o.morphs, x);
    }
    if (over) {
        for (size_t c = 0; c + 2 < o.mesh.corners.n; c += 3) { const uint32_t v = o.mesh.corners.p[c + 1]; o.mesh.corners.p[c + 1] = o.mesh.corners.p[c + 2]; o.mesh.corners.p[c + 2] = v; }
        for (size_t i = 0; i < o.mesh.layers.n; i++) { Layer *l = &o.mesh.layers.p[i]; if (l->by == BY_CORNER) l->data = backwards(m, &l->data, !strcmp(l->name, "normal")); }
    }
    return o;
}
/// `b` after `a`; both have the layers of one body.
static void joined(Mem *m, OpenSkin *a, const OpenSkin *b) {
    const uint32_t first = (uint32_t)a->mesh.at.n; Morphs morphs = {0};
    mesh_add(m, &a->mesh, &b->mesh);
    for (size_t v = 0; v < b->skin.n; v++) { PUSH(m, a->skin, b->skin.p[v]); PUSH(m, a->was, AT(b->was, v)); PUSH(m, a->own, AT(b->own, v)); }
    for (size_t t = 0; t < b->fresh.n; t++) PUSH(m, a->fresh, b->fresh.p[t]);
    for (size_t i = 0; i < a->morphs.n; i++) {
        Morph x = {a->morphs.p[i].name, COPY_OF(m, a->morphs.p[i].moves)};
        for (size_t k = 0; i < b->morphs.n && k < b->morphs.p[i].moves.n; k++) PUSH(m, x.moves, ((Move){b->morphs.p[i].moves.p[k].v + first, b->morphs.p[i].moves.p[k].by}));
        PUSH(m, morphs, x);
    }
    a->morphs = morphs;
}
/// Which new skin the new faces of it are, and with which step all of it came.
static void marked(Mem *m, OpenSkin *s, uint32_t inside, uint32_t step) {
    Ids *mat[3] = {NULL, NULL, NULL}; static const char *const NAME[3] = {"mat", "named", FRESH}; Data d = {.kind = OF_U32};
    for (int k = 0; k < 3; k++) { Layer *l = (Layer *)(uintptr_t)mesh_layer(&s->mesh, NAME[k]); if (l && l->by == BY_FACE && l->data.kind == OF_U32) mat[k] = &l->data.u32; }
    d.u32 = (Ids){0};
    SIZED(m, d.u32, s->fresh.n);
    FILL(d.u32, step);
    // What it is of comes last of all; until then it only has to be of something.
    for (size_t t = 0; t < s->fresh.n; t++) if (s->fresh.p[t]) { if (mat[0]) AT(*mat[0], t) = 0; if (mat[1]) AT(*mat[1], t) = 0; if (mat[2]) AT(*mat[2], t) = inside; }
    open_layer(m, &s->mesh, STEP, BY_FACE, d);
}
/// 1 and which of all insides said it is.
static uint32_t inside_of(Doing *s, const RTextOpt *t) {
    s->insides = mem_grow(s->m, s->insides, &s->cap, s->many + 1, sizeof *s->insides);
    s->insides[s->many++] = *t;
    return (uint32_t)s->many;
}
/// Where each face of it was, on the body as it grew.
static void shifted(Doing *s, OpenSkin *p) {
    Layer *l = (Layer *)(uintptr_t)mesh_layer(&p->mesh, MOVED); Ids had = {0};
    if (!l || l->data.kind != OF_U32) return;
    const uint32_t sets = s->shifts.n ? AT(s->shifts, s->shifts.n - 1).most : 0;
    for (size_t t = 0; t < p->fresh.n; t++) {
        const uint32_t *v = &AT(p->mesh.corners, t * 3 + 2) - 2; OpenThere at; uint32_t *of = &AT(l->data.u32, t);
        OpenShift x = {open_tri(&p->mesh, t), {{AT(p->was, v[0]), AT(p->was, v[1]), AT(p->was, v[2])}}, 0, 0}; const uint32_t old = *of ? AT(s->shifts, *of - 1).set : 0; size_t is = 0;
        if (p->fresh.p[t]) { *of = 0; continue; }
        // What was moved before goes by where it was first.
        if (*of && open_shift(&AT(s->shifts, *of - 1), x.was.p[0], &at)) for (int k = 0; k < 3; k++) { (void)open_shift(&s->shifts.p[*of - 1], x.was.p[k], &at); x.was.p[k] = at.at; }
        else if (!memcmp(&x.now, &x.was, sizeof x.now)) { *of = 0; continue; }
        // What went together before and does now is one.
        while (is < had.n && had.p[is] != old) is++;
        if (is == had.n) PUSH(s->m, had, old);
        x.set = sets + (uint32_t)is + 1; x.most = sets + (uint32_t)had.n;
        PUSH(s->m, s->shifts, x);
        *of = (uint32_t)s->shifts.n;
    }
}
static V3s line_of(Mem *m, const Mesh *g, const Ids *ring) { V3s o = {0}; for (size_t i = 0; i < ring->n; i++) PUSH(m, o, AT(g->at, ring->p[i])); return o; }
static V3 mean(const V3s *l) { V3 c = v3(0.f, 0.f, 0.f); for (size_t i = 0; i < l->n; i++) c = add(c, mul(l->p[i], 1.f / (float)l->n)); return c; }
/// Whether two lines are the same cut: one goes nowhere far from the other.
static bool same_cut(const V3s *a, const V3s *b) {
    const float wide_ = open_ring_wide(b), near = 0.05f * wide_ + 1e-4f; V3 at;
    if (len(sub(mean(a), mean(b))) > near) return false;
    for (size_t i = 0; i < a->n; i++) if (open_ring_far(b, a->p[i], &at) > near) return false;
    return true;
}

// ---- out
static bool take(Doing *s, const ROpenStep *k) {
    Mem *m = s->m; const OpenWhat w = what_of(m, &k->taken.what, s->r, &s->f); Flags in, keep = {0}; Mesh solid; OpenSkin whole; const OpenMarks marks = open_marks("lid", 0); const char *why;
    if ((why = open_split(m, &s->f, &w, s->n->threads, &in))) { s->why = rig_words(m, "take(): %s", why); return false; }
    const Ids same = open_same(m, s->f.mesh.at); const OpenRings rings = open_rings(m, &s->f.mesh, same, in); size_t left = 0;
    for (size_t t = 0; t < in.n; t++) { PUSH(m, keep, !in.p[t]); left += !in.p[t]; }
    if (!left) { s->why = "take(): that is all there is of it, and nothing would be left"; return false; }
    if (rings.n) {
        // What closes the part, looked at from the other side, closes the body.
        solid = open_part(m, &s->f, in, &marks);
        if ((why = open_back(m, &solid, &s->f, &marks, NULL, NULL, 0, 0.f, s->n->threads, &whole))) { s->why = rig_words(m, "take(): %s", why); return false; }
        marked(m, &whole, inside_of(s, &k->inside), 0);
        const Ids places = open_same(m, whole.mesh.at); Ids of = {0};
        // Each lid by the points it shares.
        for (size_t v = 0; v < places.n; v++) PUSH(m, of, (uint32_t)v);
        #define ROOT(v) ({ uint32_t r_ = AT(places, v); while (AT(of, r_) != r_) r_ = of.p[r_]; r_; })
        for (size_t t = 0; t < whole.fresh.n; t++) if (whole.fresh.p[t]) { const uint32_t a = ROOT(whole.mesh.corners.p[t * 3]); for (size_t c = 1; c < 3; c++) { const uint32_t b = ROOT(whole.mesh.corners.p[t * 3 + c]); of.p[b] = a; } }
        for (size_t i = 0; i < rings.n; i++) {
            Hole h = {.line = line_of(m, &s->f.mesh, &rings.p[i])}; Flags is = {0}; uint32_t root = UINT32_MAX;
            const V3 p = AT(h.line, 0); float far = FLT_MAX;
            for (size_t t = 0; t < whole.fresh.n; t++) for (size_t c = 0; whole.fresh.p[t] && c < 3; c++) { const uint32_t v = whole.mesh.corners.p[t * 3 + c]; const float d = len(sub(AT(whole.mesh.at, v), p)); if (d < far) { far = d; root = ROOT(v); } }
            for (size_t t = 0; t < whole.fresh.n; t++) PUSH(m, is, whole.fresh.p[t] && ROOT(whole.mesh.corners.p[t * 3]) == root);
            h.lid = picked(m, &whole, is, true);
            PUSH(m, s->holes, h);
        }
        #undef ROOT
    }
    s->f = fig_with(m, &s->f, keep);
    return true;
}

// ---- and in
/// The place of a name among a figure's materials (`w` 0) or what was that before it was painted (1), put behind them if it is new; `like`: what is said of it.
static uint32_t slot_named(Mem *m, Figure *f, int w, const char *is, const Json *like) {
    Words *all = w ? &f->named : &f->mats;
    for (size_t i = 0; i < all->n; i++) if (!strcmp(all->p[i], is)) return (uint32_t)i;
    if (!w && f->look.materials.n == all->n && all->n) { f->look.materials = COPY_OF(m, f->look.materials); PUSH(m, f->look.materials, like ? *like : fig_plain(m, is)); }
    *all = COPY_OF(m, *all);
    PUSH(m, *all, is);
    return (uint32_t)all->n - 1;
}
/// The body a part from another figure was taken from, as that figure is made: painted with its own pictures, which come along.
typedef struct { Figure f; FigMaps maps; } Another;
static bool another(Doing *s, const ROpenStep *k, Another *out, RSpan *at) {
    const RFigureRecipe *r = k->taken.of.made; Mem *m = s->m; FigNeeds needs; uint32_t px;
    if (!r) { s->why = "put(): the figure this was taken from is not in this recipe"; return false; }
    if (!s->n->ask || !fig_needs(m, r, s->n->ask, &needs, &s->why)) return false;
    RFigureRecipe whole = *r;
    whole.opens = (ROpenSteps){0};
    if (!fig_body_once(m, &whole, &needs, &out->f, at, &s->why)) return false;
    if (s->maps) {
        if (!r->texture && s->r->texture) { s->why = rig_words(m, "put(): %s has no paint yet: say %s.texture(..) before its take(), and the part brings its pictures", fig_word(m, r->name), "that figure's"); return false; }
        if (r->texture && !fig_painted(m, &whole, &needs, &out->f, &out->maps, &px, at, &s->why)) return false;
    }
    if (r->base) { s->why = "put(): a part of a bought body goes only on that body: its pictures are in its file. Take it there, and put on it what is yours"; return false; }
    return open_steps(m, r, &needs, &out->f, NULL, at, &s->why);
}
/// Its materials put behind those there are, with the pictures they have: `mat` and `named` of the part are of the figure it goes to then.
static void moved_in(Doing *s, OpenSkin *part, const Another *g) {
    Mem *m = s->m; Words *names[2] = {&s->f.mats, &s->f.named}; const Words *theirs[2] = {&g->f.mats, &g->f.named}; static const char *const IS[2] = {"mat", "named"};
    for (int w = 0; w < 2; w++) {
        Ids *of = (Ids *)(uintptr_t)open_ids(&part->mesh, IS[w], BY_FACE); Ids to = {0};
        // One of them was painted and the other was not: what it is of is told by its material then.
        const Words *is = theirs[w]->n ? theirs[w] : theirs[0]; const Ids *from = theirs[w]->n ? of : open_ids(&part->mesh, IS[0], BY_FACE);
        if (!names[w]->n || !from) continue;
        if (!of) { fig_all(m, &part->mesh, IS[w], 0); of = (Ids *)(uintptr_t)open_ids(&part->mesh, IS[w], BY_FACE); from = open_ids(&part->mesh, IS[0], BY_FACE); }
        SIZED(m, to, is->n);
        FILL(to, UINT32_MAX);
        for (size_t t = 0; t < of->n; t++) {
            const uint32_t slot = AT(*from, t);
            if (slot >= is->n) { of->p[t] = 0; continue; }
            if (to.p[slot] == UINT32_MAX) to.p[slot] = slot_named(m, &s->f, w, is->p[slot], !w && slot < g->f.look.materials.n ? &g->f.look.materials.p[slot] : NULL);
            of->p[t] = to.p[slot];
        }
    }
    if (open_ids(&part->mesh, "part", BY_FACE)) fig_all(m, &part->mesh, "part", 0);
    if (!s->maps) return;
    FigMaps all = COPY_OF(m, *s->maps);
    for (size_t i = 0; i < g->maps.n; i++) {
        bool used = false, had = false; const Ids *mat = open_ids(&part->mesh, "mat", BY_FACE);
        for (size_t t = 0; mat && t < mat->n && !used; t++) used = !strcmp(AT(s->f.mats, mat->p[t]), g->maps.p[i].material);
        for (size_t j = 0; j < all.n; j++) had |= !strcmp(all.p[j].material, g->maps.p[i].material);
        if (used && !had) PUSH(m, all, g->maps.p[i]);
    }
    *s->maps = all;
}
/// The open end nearest to a place, within twice as far as it is wide; SIZE_MAX: none.
static size_t end_at(const Doing *s, V3 at) {
    size_t best = SIZE_MAX; float far = FLT_MAX;
    for (size_t h = 0; h < s->holes.n; h++) { const float d = len(sub(mean(&s->holes.p[h].line), at)); if (d < far && d < 2.f * open_ring_wide(&s->holes.p[h].line)) { far = d; best = h; } }
    return best;
}
static V3 facing(const V3s *l) { const V3 c = mean(l); V3 n = v3(0.f, 0.f, 0.f); for (size_t i = 0; i < l->n; i++) n = add(n, cross(sub(l->p[i], c), sub(AT(*l, (i + 1) % l->n), c))); return unit(n); }
/// Skin of the body it was cut out of, as far as `deep` past the line, drawn together and down into what it is put on: so an end that is turned or
/// stands off still has skin of its own to be sewn by.
static OpenSkin skirt(Mem *m, const Figure *from, Flags in, const Ids *ring, const V3s *now, float deep) {
    const Mesh *g = &from->mesh; const size_t tris = faces_of(g); OpenSkin all = {.mesh = *g, .skin = from->skin, .morphs = from->morphs, .was = g->at}; Flags keep = {0}, near = {0}, on = {0}; const Ids same = open_same(m, g->at);
    const V3s then = line_of(m, g, ring); Floats far = {0}; const V3 c = mean(now); V3 up = v3(0.f, 0.f, 0.f);
    for (size_t i = 0; i < now->n; i++) up = add(up, cross(sub(now->p[i], c), sub(AT(*now, (i + 1) % now->n), c)));
    up = unit(up);
    SIZED(m, near, g->at.n); SIZED(m, on, g->at.n); SIZED(m, far, g->at.n); SIZED(m, keep, tris);
    FILL(on, 0); FILL(keep, 0);
    for (size_t v = 0; v < g->at.n; v++) { V3 at; far.p[v] = open_ring_far(&then, g->at.p[v], &at); near.p[v] = far.p[v] < deep; }
    for (size_t i = 0; i < ring->n; i++) AT(on, ring->p[i]) = 1;
    // Only what hangs together with the line.
    for (bool more = true; more;) {
        more = false;
        for (size_t t = 0; t < tris; t++) {
            if (AT(in, t) || keep.p[t]) continue;
            bool is = false, all_ = true;
            for (size_t k = 0; k < 3; k++) { const uint32_t v = AT(same, AT(g->corners, t * 3 + k)); is |= on.p[v]; all_ &= near.p[v]; }
            if (!is || !all_) continue;
            keep.p[t] = 1; more = true;
            for (size_t k = 0; k < 3; k++) on.p[AT(same, g->corners.p[t * 3 + k])] = 1;
        }
    }
    all.own = (Flags){0}; all.fresh = (Flags){0};
    SIZED(m, all.own, g->at.n); SIZED(m, all.fresh, tris);
    FILL(all.own, 0); FILL(all.fresh, 0);
    OpenSkin o = picked(m, &all, keep, false);
    const float large = open_ring_wide(now) / mostf(open_ring_wide(&then), 1e-6f);
    for (size_t v = 0; v < o.mesh.at.n; v++) {
        // From the place on the line that it was nearest to, now.
        const V3 p = o.was.p[v]; float best = FLT_MAX, along = 0.f; size_t at = 0;
        for (size_t i = 0; i < then.n; i++) { const ToLine l = to_segment(p, then.p[i], AT(then, (i + 1) % then.n)); if (l.far < best) { best = l.far; at = i; along = l.along; } }
        V3 q = lerp(AT(*now, at), AT(*now, (at + 1) % now->n), along);
        if (best < 3e-5f) { o.mesh.at.p[v] = along < 0.5f && len(sub(p, then.p[at])) < 1e-4f ? now->p[at] : len(sub(p, AT(then, (at + 1) % then.n))) < 1e-4f ? AT(*now, (at + 1) % now->n) : q; continue; }
        const float s = leastf(best / deep, 1.f);
        o.mesh.at.p[v] = sub(add(q, mul(sub(c, q), 0.45f * s)), mul(up, best * large));
    }
    // Closed at its end: only a closed thing has an inside.
    const Ids there = open_same(m, o.mesh.at); const OpenRings ends = open_borders(m, &o.mesh, there); OpenRings far_ends = {0}; Ids like = {0}; const size_t before = faces_of(&o.mesh);
    for (size_t i = 0; i < ends.n; i++) {
        bool on_line = true; V3 at;
        for (size_t k = 0; k < ends.p[i].n && on_line; k++) on_line = open_ring_far(now, AT(o.mesh.at, ends.p[i].p[k]), &at) < 1e-6f;
        if (!on_line) PUSH(m, far_ends, ends.p[i]);
    }
    if (!far_ends.n) return o;
    const bool cut = mesh_layer(&o.mesh, "inner") != NULL;
    o.mesh = open_lidded(m, &o.mesh, &far_ends, &like);
    if (!cut) drop_layer(m, &o.mesh, "inner");
    for (size_t i = 0; i < like.n; i++) { PUSH(m, o.skin, AT(o.skin, like.p[i])); PUSH(m, o.was, AT(o.was, like.p[i])); PUSH(m, o.own, 0); }
    for (size_t t = before; t < faces_of(&o.mesh); t++) PUSH(m, o.fresh, 0);
    return o;
}
/// Where the part's cut end is now, `ring` as the points of `from`: one place for each of the ring's; none where it was worked away.
static V3s end_now(Mem *m, const OpenSkin *s, const V3s *then) {
    V3s o = {0};
    for (size_t i = 0; i < then->n; i++) {
        float far = 1e-4f; size_t at = SIZE_MAX;
        for (size_t v = 0; v < s->was.n; v++) if (s->own.p[v]) { const float d = len(sub(s->was.p[v], then->p[i])); if (d < far) { far = d; at = v; } }
        if (at == SIZE_MAX) return (V3s){0};
        PUSH(m, o, AT(s->mesh.at, at));
    }
    return o;
}
/// Its end opened where it was cut, and a skirt put to it.
static void skirted(Doing *s, OpenSkin *part, const Figure *from, Flags in, const OpenRings *rings) {
    Mem *m = s->m; const Ids same = open_same(m, part->mesh.at); Flags gone = {0};
    SIZED(m, gone, part->fresh.n);
    FILL(gone, 0);
    OpenSkin more[8]; size_t many = 0;
    for (size_t i = 0; i < rings->n && many < sizeof more / sizeof *more; i++) {
        const V3s then = line_of(m, &from->mesh, &rings->p[i]), now = end_now(m, part, &then); Flags on = {0};
        if (!now.n) continue;
        SIZED(m, on, same.n);
        FILL(on, 0);
        for (size_t v = 0; v < part->mesh.at.n; v++) for (size_t k = 0; k < now.n; k++) if (!memcmp(&part->mesh.at.p[v], &now.p[k], sizeof(V3))) { AT(on, AT(same, v)) = 1; break; }
        // The lid: new skin that hangs together with the line.
        for (bool again = true; again;) {
            again = false;
            for (size_t t = 0; t < gone.n; t++) {
                if (!part->fresh.p[t] || gone.p[t]) continue;
                bool is = false;
                for (size_t k = 0; k < 3; k++) is |= on.p[AT(same, part->mesh.corners.p[t * 3 + k])];
                if (!is) continue;
                gone.p[t] = 1; again = true;
                for (size_t k = 0; k < 3; k++) on.p[AT(same, part->mesh.corners.p[t * 3 + k])] = 1;
            }
        }
        more[many++] = skirt(m, from, in, &rings->p[i], &now, 1.1f * open_ring_wide(&then));
    }
    if (!many) return;
    Flags keep = {0};
    for (size_t t = 0; t < gone.n; t++) PUSH(m, keep, !gone.p[t]);
    *part = picked(m, part, keep, false);
    for (size_t i = 0; i < many; i++) joined(m, part, &more[i]);
}
/// An end that stands out of the body, as that of a head turned aside does, is drawn onto it, and what is near the end goes along: or it would end in a ledge.
static void leant(Doing *s, OpenSkin *part, const OpenRings *rings, const Figure *from, float deep) {
    Mem *m = s->m; const Mesh *g = &s->f.mesh; const Tri3s skin = mesh_tri3s(m, g->at, g->corners); const Bvh tree = bvh_new(m, skin, s->n->threads); const Winding in = winding_new(m, skin, s->n->threads);
    for (size_t r = 0; r < rings->n; r++) {
        const V3s then = line_of(m, &from->mesh, &rings->p[r]), now = end_now(m, part, &then); V3s by = {0}; const float wide_ = open_ring_wide(&then), wide_now = open_ring_wide(&now), far = 0.9f * wide_, soft = 0.1f * wide_; bool any = false;
        if (!now.n) continue;
        for (size_t i = 0; i < now.n; i++) {
            Near n; V3 d = v3(0.f, 0.f, 0.f);
            if (!winding_inside(&in, now.p[i]) && bvh_nearest(&tree, now.p[i], 0.8f * wide_now, &n)) { d = sub(n.at, now.p[i]); d = add(d, mul(unit(d), deep)); any = true; }
            PUSH(m, by, d);
        }
        if (!any) continue;
        for (int round = 0; round < 6; round++) { const V3s was = COPY_OF(m, by); for (size_t i = 0; i < by.n; i++) by.p[i] = mul(add(add(was.p[i], was.p[i]), add(was.p[(i + 1) % was.n], was.p[(i + was.n - 1) % was.n])), 0.25f); }
        for (size_t v = 0; v < part->mesh.at.n; v++) {
            const V3 p = part->was.p[v]; float near = FLT_MAX, all = 0.f; V3 d = v3(0.f, 0.f, 0.f);
            for (size_t i = 0; i < then.n; i++) {
                const V3 o = sub(then.p[i], p); const float l = dot(o, o), w = 1.f / ((l + soft * soft) * (l + soft * soft));
                near = leastf(near, l); all += w; d = add(d, mul(by.p[i], w));
            }
            near = sqrtf(near) / far;
            if (near < 1.f) part->mesh.at.p[v] = add(part->mesh.at.p[v], mul(d, (1.f - near * near * (3.f - 2.f * near)) / all));
        }
    }
}
static void closed(Doing *s) {
    for (size_t i = 0; i < s->holes.n; i++) open_added(s->m, &s->f, &s->holes.p[i].lid);
    s->holes = (Holes){0};
}
/// By joint, whether it or one it hangs on is meant, for a part named by its bones; the first of them.
static size_t root_of(const Figure *f, Flags limb) { for (size_t j = 0; j < limb.n; j++) if (limb.p[j] && (f->joints.p[j].parent == NO_BONE || !AT(limb, f->joints.p[j].parent))) return j; return NO_BONE; }
/// The body a part is put back to, while that part is made: what was taken is cut out of the very skin it goes back to, however that was painted (a
/// body whose bevels are in its pictures has other points than the one a cloth falls on). By thread, for another may want the same part for itself.
static _Thread_local struct { const Figure *is; const uint8_t *key; } IN_HAND;
/// The bone that holds most of the skin about a line.
static size_t held_most(const Doing *s, const V3s *line) {
    Floats by = {0}; size_t best = 0; V3 at;
    SIZED(s->m, by, s->f.joints.n);
    FILL(by, 0.f);
    for (size_t v = 0; v < s->f.skin.n; v++) if (open_ring_far(line, AT(s->f.mesh.at, v), &at) < 1e-4f) for (int c = 0; c < HANGS; c++) { const Share h = s->f.skin.p[v].c[c]; if (h.by > 0.f) AT(by, h.bone) += h.by; }
    for (size_t j = 0; j < by.n; j++) if (by.p[j] > by.p[best]) best = j;
    return best;
}
/// Without what closed it where it was cut, however many faces that is of by now.
static void uncovered(Mem *m, OpenSkin *p, const V3s *line) {
    Flags keep = {0}, on = {0}, lid = {0}; V3 at; const V3 mid = mean(line), up = facing(line); const float wide_ = open_ring_wide(line); const Ids same = open_same(m, p->mesh.at);
    SIZED(m, on, same.n);
    FILL(on, 0);
    for (size_t v = 0; v < p->was.n; v++) if (open_ring_far(line, p->was.p[v], &at) < 1e-4f) AT(on, AT(same, v)) = 1;
    for (size_t t = 0; t < p->fresh.n; t++) {
        bool is = p->fresh.p[t] != 0;
        for (size_t c = 0; is && c < 3; c++) { const V3 d = sub(AT(p->was, p->mesh.corners.p[t * 3 + c]), mid); is = open_ring_far(line, add(d, mid), &at) < 1e-4f || (len(d) < 1.1f * wide_ && fabsf(dot(d, up)) < 0.35f * wide_); }
        PUSH(m, lid, is);
        PUSH(m, keep, 1);
    }
    // Only what hangs together with the line.
    for (bool more = true; more;) {
        more = false;
        for (size_t t = 0; t < lid.n; t++) {
            if (!lid.p[t] || !keep.p[t]) continue;
            const uint32_t *v = &AT(p->mesh.corners, t * 3 + 2) - 2;
            if (!on.p[AT(same, v[0])] && !on.p[AT(same, v[1])] && !on.p[AT(same, v[2])]) continue;
            for (int c = 0; c < 3; c++) on.p[same.p[v[c]]] = 1;
            keep.p[t] = 0; more = true;
        }
    }
    *p = picked(m, p, keep, false);
}
static bool put(Doing *s, const ROpenStep *k, const Figure *was, uint32_t step, const Another *guest) {
    Mem *m = s->m; Mesh solid; Flags in, limb; OpenSkin part; const char *why; char hex[2 * sizeof k->taken.of.key + 1];
    const RFigureRecipe *r = k->own ? s->r : k->taken.of.made;
    for (size_t i = 0; i < sizeof k->taken.of.key; i++) snprintf(hex + 2 * i, 3, "%02x", k->taken.of.key[i]);
    const OpenMarks marks = open_marks(hex, 0); Figure from = *was;
    const OpenWhat w = what_of(m, &k->taken.what, r, was);
    const __typeof__(IN_HAND) before = IN_HAND;
    IN_HAND.is = was; IN_HAND.key = k->taken.of.key;
    const bool made = s->n->shape(s->n->of, m, k->put, &solid, &s->why);
    IN_HAND = before;
    if (!made) return false;
    #define NOT(x) do { if ((why = (x))) { s->why = rig_words(m, "put(): %s", why); return false; } } while (0)
    NOT(open_split(m, &from, &w, s->n->threads, &in));
    NOT(open_thinned(m, &from.mesh, in, &solid));
    const Ids same = open_same(m, from.mesh.at); const OpenRings rings = open_rings(m, &from.mesh, same, in); LIST(V3s, Lines); Lines lines = {0};
    for (size_t i = 0; i < rings.n; i++) PUSH(m, lines, line_of(m, &from.mesh, &rings.p[i]));
    limb = open_limb(m, &from, w.names);
    // ---- where it goes: turned about the joint it hangs by, or the middle of where it was cut
    const size_t root = root_of(&from, limb); const Pose g = rig_stands(m, &from); size_t on = NO_BONE; Xf by = xf_none(); Box3 box;
    // As itself, with the bones it had, or a second one with its own.
    const bool here = !k->end.n, placed = k->at || k->scale.is || k->bone.is || k->rot.c[0] != 0. || k->rot.c[1] != 0. || k->rot.c[2] != 0.;
    V3 pivot = root != NO_BONE ? AT(g, root).t : lines.n ? mean(&lines.p[0]) : mesh_box(&solid, &box) ? mul(add(box.lo, box.hi), 0.5f) : v3(0.f, 0.f, 0.f);
    size_t end = SIZE_MAX;                                   // an open end it closes: a hand where a head was
    if (placed || !k->own) {
        V3 to = pivot; const Pose now = rig_stands(m, &s->f); D3 size = k->scale.is ? k->scale.v : d3(1., 1., 1.);
        if (k->at && !fig_spot(m, &s->f, now, s->n->near, k->at, &to, &s->why)) return false;
        RTextOpt bone = k->bone;
        if (!bone.is && k->at && k->at->is == SPOT_ON) { Text t = k->at->on; size_t n = 0; while (n < t.n && t.p[n] != '+' && t.p[n] != '@' && t.p[n] != ':') n++; bone = (RTextOpt){true, {t.p, n}}; }
        if (bone.is && (on = fig_bone(m, &s->f, s->n->near, fig_word(m, bone.v), &s->why)) == NO_BONE) return false;
        // From another body it goes where that bone is here.
        const size_t same_bone = !k->own && root != NO_BONE ? rig_joint(&s->f, from.joints.p[root].name) : NO_BONE;
        if (!k->at && on != NO_BONE) to = AT(now, on).t; else if (!k->at && same_bone != NO_BONE) to = AT(now, same_bone).t;
        Quat turn = {{0.f, 0.f, 0.f, 1.f}}; const V3 of = lines.n ? mean(&lines.p[0]) : pivot;
        if (!here && lines.n == 1) end = end_at(s, k->at || !k->own ? to : of);
        if (end != SIZE_MAX) {
            // As wide as the end is, its own middle on it, and out of it if it would else lie across.
            const V3s *line = &s->holes.p[end].line; const V3 out = facing(line), is = facing(&lines.p[0]); const float wide_ = open_ring_wide(line) / mostf(open_ring_wide(&lines.p[0]), 1e-6f);
            if (!k->scale.is) size = d3((double)wide_, (double)wide_, (double)wide_);
            if (dot(out, is) < 0.7f) turn = quat_between(is, out);
            pivot = of; to = mean(line);
            if (on == NO_BONE && !k->own && same_bone == NO_BONE) on = held_most(s, line);
        }
        Xf stands = xf_none();
        for (int c = 0; c < 3; c++) { V3 e = v3(0.f, 0.f, 0.f); e.c[c] = 1.f; const V3 d = quat_turn(turn, e); for (int r_ = 0; r_ < 3; r_++) stands.m[r_][c] = (double)d.c[r_]; }
        const Xf back = xf_move(dmul(wide(pivot), -1.)), large = xf_scale(size), there = xf_at(wide(to), k->rot), a = xf_after(&large, &back), b = xf_after(&stands, &a);
        by = xf_after(&there, &b);
    }
    // ---- whether it goes back to where it was cut
    Ats at_hole = {0};
    for (size_t i = 0; here && i < lines.n; i++) for (size_t h = 0; h < s->holes.n; h++) if (same_cut(&lines.p[i], &s->holes.p[h].line)) { PUSH(m, at_hole, h); break; }
    const bool back = lines.n && at_hole.n == lines.n, ends = end != SIZE_MAX;
    if (ends) PUSH(m, at_hole, end);
    V3s *cuts = NULL; size_t cap = 0;
    cuts = mem_grow(m, NULL, &cap, lines.n + 1, sizeof *cuts);
    for (size_t i = 0; back && i < lines.n; i++) cuts[i] = s->holes.p[at_hole.p[i]].line;
    NOT(open_back(m, &solid, &from, &marks, placed || !k->own ? &by : NULL, back ? cuts : NULL, back ? lines.n : 0, 0.f, s->n->threads, &part));
    if (guest) moved_in(s, &part, guest);
    marked(m, &part, inside_of(s, &k->inside), step);
    if (ends) { cuts[0] = s->holes.p[end].line; uncovered(m, &part, &lines.p[0]); }
    for (size_t i = 0; back && i < lines.n; i++) uncovered(m, &part, &lines.p[i]);
    // ---- its bones: those there are where nothing was said, else a set of its own
    if (root != NO_BONE) {
        const Pose went = open_went(m, &from, &part, limb);
        if (here) open_rest(m, &s->f, limb, went);
        else {
            Ats to;
            NOT(open_twice(m, &s->f, &from, limb, went, on, fig_word(m, k->end), &to));
            for (size_t v = 0; v < part.skin.n; v++) for (int c = 0; c < HANGS; c++) {
                Share *h = &part.skin.p[v].c[c]; if (!(h->by > 0.f)) continue;
                const size_t is = AT(to, h->bone), up = on != NO_BONE ? on : 0;
                h->bone = (uint16_t)(AT(limb, h->bone) || on == NO_BONE ? (is != NO_BONE ? is : up) : up);
            }
        }
    } else if (on != NO_BONE) for (size_t v = 0; v < part.skin.n; v++) part.skin.p[v] = rig_whole(on);
    // ---- and one skin
    const float reach = k->join.is ? (float)k->join.v : lines.n ? 0.25f * open_ring_wide(&lines.p[0]) : 0.f;
    if (!back && !ends && reach > 0.f) closed(s);
    if (!back && !ends && reach > 0.f && lines.n) { leant(s, &part, &rings, &from, 0.3f * reach); skirted(s, &part, &from, in, &rings); marked(m, &part, (uint32_t)s->many, step); }
    shifted(s, &part);
    if (back || ends) {
        open_added(m, &s->f, &part);
        NOT(open_bridged(m, &s->f, STEP, cuts, lines.n, s->n->threads));
        Holes left = {0};
        for (size_t h = 0; h < s->holes.n; h++) { bool is = false; for (size_t i = 0; i < at_hole.n; i++) is |= at_hole.p[i] == h; if (!is) PUSH(m, left, s->holes.p[h]); }
        s->holes = left;
    } else if (reach > 0.f) {
        open_added(m, &s->f, &part);
        NOT(open_sewn(m, &s->f, STEP, reach, s->n->threads));
    } else open_added(m, &s->f, &part);
    drop_layer(m, &s->f.mesh, STEP);
    fig_all(m, &s->f.mesh, STEP, 0);
    #undef NOT
    return true;
}

// ---- what new skin is of
static void coloured(Doing *s) {
    Mem *m = s->m; Mesh *g = &s->f.mesh; const size_t tris = faces_of(g); const Ids fresh = *open_ids(g, FRESH, BY_FACE), same = open_same(m, g->at); Ids beside = {0}; Layers own = {0}; bool any = false;
    for (size_t t = 0; t < tris; t++) any |= AT(fresh, t) != 0;
    for (size_t i = 0; any && i < g->layers.n; i++) { Layer l = g->layers.p[i]; Ids all = {0}; for (size_t k = 0; k < data_len(&l.data); k++) PUSH(m, all, (uint32_t)k); l.data = data_pick(m, &l.data, all); PUSH(m, own, l); }
    if (!any) return;
    g->layers = own;
    Ids *mat[2] = {(Ids *)(uintptr_t)open_ids(g, "mat", BY_FACE), (Ids *)(uintptr_t)open_ids(g, "named", BY_FACE)}; Words *names[2] = {&s->f.mats, &s->f.named};
    Layer *uv = (Layer *)(uintptr_t)mesh_layer(g, "uv"); const bool laid = uv && uv->by == BY_CORNER && uv->data.kind == OF_V2;
    // Skin that was not said to be of anything is of what is beside it, and looks as one place there does.
    SIZED(m, beside, g->at.n);
    FILL(beside, UINT32_MAX);
    for (size_t t = 0; t < tris; t++) if (!fresh.p[t]) for (size_t k = 0; k < 3; k++) { uint32_t *b = &AT(beside, AT(same, g->corners.p[t * 3 + k])); if (*b == UINT32_MAX) *b = (uint32_t)t; }
    Ids of = {0};
    SIZED(m, of, tris);
    FILL(of, UINT32_MAX);
    for (bool more = true; more;) {
        more = false;
        for (size_t t = 0; t < tris; t++) {
            if (!fresh.p[t] || of.p[t] != UINT32_MAX) continue;
            for (size_t k = 0; k < 3 && of.p[t] == UINT32_MAX; k++) of.p[t] = AT(beside, AT(same, g->corners.p[t * 3 + k]));
            if (of.p[t] == UINT32_MAX) continue;
            more = true;
            for (size_t k = 0; k < 3; k++) { uint32_t *b = &beside.p[AT(same, g->corners.p[t * 3 + k])]; if (*b == UINT32_MAX) *b = of.p[t]; }
        }
    }
    for (size_t t = 0; t < tris; t++) {
        if (!fresh.p[t]) continue;
        const RTextOpt *is = &s->insides[fresh.p[t] - 1]; const uint32_t b = of.p[t];
        for (int k = 0; k < 2; k++) if (mat[k] && names[k]->n) mat[k]->p[t] = is->is ? slot_named(m, &s->f, k, fig_word(m, is->v), NULL) : b != UINT32_MAX ? mat[k]->p[b] : 0;
        if (is->is || b == UINT32_MAX || !laid) continue;
        const V2 u[3] = {uv->data.v2.p[(size_t)b * 3], uv->data.v2.p[(size_t)b * 3 + 1], uv->data.v2.p[(size_t)b * 3 + 2]};
        for (size_t k = 0; k < 3; k++) for (int c = 0; c < 2; c++) uv->data.v2.p[t * 3 + k].c[c] = (u[0].c[c] + u[1].c[c] + u[2].c[c]) / 3.f * 0.7f + u[k].c[c] * 0.3f;
    }
}
static bool done(Mem *m, const RFigureRecipe *r, const FigNeeds *n, Figure *f, FigMaps *maps, RSpan *at, const char **why) {
    bool ok = true; Figure *states = NULL; size_t cap = 0; Doing s = {.m = m, .r = r, .n = n, .f = *f, .maps = maps};
    if (s.f.mesh.corners.n != faces_of(&s.f.mesh) * 3) s.f.mesh = mesh_triangulate(m, &s.f.mesh);
    s.f.mesh = fig_lent(m, &s.f.mesh);
    fig_all(m, &s.f.mesh, FRESH, 0);
    fig_all(m, &s.f.mesh, STEP, 0);
    fig_all(m, &s.f.mesh, MOVED, 0);
    states = mem_grow(m, NULL, &cap, r->opens.n + 1, sizeof *states);
    for (size_t i = 0; i < r->opens.n && ok; i++) {
        const ROpenStep *k = &r->opens.p[i];
        // Nothing of a list is written to after this, only of lists made since: what was taken here is found again as it was.
        states[i] = s.f;
        *at = k->span;
        Another guest = {0};
        if (!k->put) ok = take(&s, k);
        else if (k->own) ok = put(&s, k, &states[k->from < i ? k->from : i], (uint32_t)i + 1, NULL);
        else ok = another(&s, k, &guest, at) && put(&s, k, &guest.f, (uint32_t)i + 1, &guest);
    }
    if (!ok) { *why = s.why; return false; }
    closed(&s);
    coloured(&s);
    if (s.shifts.n) s.f.moved = open_moved(m, mesh_tri3s(m, s.f.mesh.at, s.f.mesh.corners), *open_ids(&s.f.mesh, MOVED, BY_FACE), s.shifts, n->threads);
    drop_layer(m, &s.f.mesh, FRESH); drop_layer(m, &s.f.mesh, STEP); drop_layer(m, &s.f.mesh, MOVED);
    *f = s.f;
    *at = r->span;
    return true;
}
/// The skin without what it wears, which hair grows on, went the same way.
static const Figure *bared(Mem *m, const RFigureRecipe *r, const FigNeeds *n, const Figure *was, const Figure *now) {
    size_t cap = 0; Figure *o = mem_grow(m, NULL, &cap, 1, sizeof *o); RSpan at; const char *why;
    *o = *was->bare;
    if (faces_of(&o->mesh) != faces_of(&was->mesh)) {
        o->joints = was->joints; o->morphs = (Morphs){0};
        if (done(m, r, n, o, NULL, &at, &why)) return o;
        *o = *was->bare;
    }
    o->mesh = now->mesh; o->skin = now->skin; o->mats = now->named.n ? now->named : now->mats;
    const Ids *named = open_ids(&now->mesh, "named", BY_FACE);
    if (named && now->named.n) { o->mesh.layers = COPY_OF(m, now->mesh.layers); open_layer(m, &o->mesh, "mat", BY_FACE, (Data){.kind = OF_U32, .u32 = *named}); }
    return o;
}
bool open_steps(Mem *to, const RFigureRecipe *r, const FigNeeds *n, Figure *f, FigMaps *maps, RSpan *at, const char **why) {
    Mem own; const Figure was = *f;
    if (!r->opens.n) return true;
    mem_open(&own);
    const bool ok = done(&own, r, n, f, maps, at, why);
    if (ok && was.bare) f->bare = bared(&own, r, n, &was, f);
    FigMaps none = {0}, *all = maps ? maps : &none;
    MEM_KEEP(to, &own, MEM_ROOT(*f), MEM_ROOT(*why), MEM_ROOT(*all));
    return ok;
}
const char *open_taken(Mem *m, FigCloths *c, const ROpenTaken *t, unsigned threads, Mesh *out) {
    const Figure *is; const RFigureRecipe *r = t->of.made; char hex[2 * sizeof t->of.key + 1]; Flags in;
    if (!r) return "the figure it is of is not in this recipe";
    const char *why = NULL;
    if (IN_HAND.is && !memcmp(IN_HAND.key, t->of.key, sizeof t->of.key)) is = IN_HAND.is; else why = fig_body_stood(c, r, &is);
    if (why) return why;
    for (size_t i = 0; i < sizeof t->of.key; i++) snprintf(hex + 2 * i, 3, "%02x", t->of.key[i]);
    const OpenMarks marks = open_marks(hex, 0); Figure f = *is; const OpenWhat w = what_of(m, &t->what, r, is);
    if (f.mesh.corners.n != faces_of(&f.mesh) * 3) f.mesh = mesh_triangulate(m, &f.mesh);
    if ((why = open_split(m, &f, &w, threads, &in))) return rig_words(m, "take(): %s", why);
    *out = open_part(m, &f, in, &marks);
    return NULL;
}
