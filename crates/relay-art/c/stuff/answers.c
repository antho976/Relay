#include "stuff/asks.h"
#include "stuff/orb.h"
#include "stuff/adopted.h"
#include "stuff/printed.h"
#include "stuff/course.h"
#include "stuff/face.h"
#include "stuff/own.h"
#include "stuff/plank.h"
#include "stuff/punch.h"
#include "stuff/visage.h"
#include "fish/scales.h"
#include "brush/brush.h"
#include "paint/again.h"
#include <float.h>

// ------------------------------------------------------------------ what is found on a model, once

/// An ornament: its pictures by the sheets' numbers, or the one it has; and where that lies.
typedef struct { const char *set; GildPics panels; const GildPic *one; bool stands; V3 at, ways[3]; } OrnSet;
LIST(OrnSet, OrnSets);
typedef struct { const char *beast; PeltRow row; const void *laid; } Laid1;
LIST(Laid1, Laid1s);
typedef struct { const char *said; const VisageStrokes *of; } Drawn1;
LIST(Drawn1, Drawn1s);
typedef struct { const char *set; const PunchLaid *of; } Punched;
LIST(Punched, Puncheds);
typedef struct { const char *set; const BrushLaid *of; } Stroked;
LIST(Stroked, Strokeds);
typedef struct { const char *bird; const void *laid; } Plumes1;
LIST(Plumes1, Plumes1s);
typedef struct {
    const StuffKit *kit;
    const Painting *p;
    Puncheds punched;
    Strokeds stroked;
    BrushParts parts;              // each part by itself, where it is asked how near the next is
    const Bvh *tree;               // of what a photograph is asked of
    Plumes1s plumes;               // on birds
    OrnSets sets;
    GildSheets sheets;
    bool sheeted;                  // whether there are any: some design is wanted on every panel
    const Seams *seams;
    Planks planks;
    Courses courses;
    Laid1s laid;                   // on beasts
    Drawn1s drawn;                 // on faces
    AdoptCards cards;              // pictures of one's own
    Paper paper;                   // where each point of the body is on its label, where anything is printed
} StuffFound;

/// A word that outlives the painting that said it.
static const char *lasting(Mem *m, const char *s) { size_t n = strlen(s) + 1; Bytes b = {0}; SIZED(m, b, n); copy(b.p, s, n); return (const char *)b.p; }
static uint32_t kind_of(const Field *f) { return f->is == F_ABOVE ? ((const What *)f->what)->is : 0; }
static const uint32_t *by_face(const Mesh *m, const char *name) {
    const Layer *l = mesh_layer(m, name);
    if (!l || l->data.kind != OF_U32) return NULL;
    if (l->data.u32.n < faces_of(m)) give_up("a mesh with fewer numbers than faces");
    return l->data.u32.p;
}
/// Which slots' coats have a field that `is` says yes to; `over`: those over all too, and then every slot that is painted.
static Flags uses_of(Mem *m, const PaintAsk *ask, Is is, const void *of, bool over) {
    Flags out = {0};
    bool all = false;
    for (size_t i = 0; i < ask->over.n && over && !all; i++) all = again_coat(ask->over.p[i], is, of);
    for (size_t i = 0; i < ask->layers.n; i++) {
        const Slot *s = &ask->layers.p[i];
        bool any = all;
        for (size_t k = 0; k < s->coats.n && s->is && !any; k++) any = again_coat(s->coats.p[k], is, of);
        PUSH(m, out, s->is && any);
    }
    return out;
}

// ---- wood and bricks
static bool of_boards(const void *of, const Field *f) { (void)of; return f->is == F_NOISE && f->noise.boards > 0.; }
static void find_wood(Mem *own, StuffFound *o) {
    const PaintAsk *ask = o->p->ask;
    const Mesh *mesh = ask->model->mesh;
    const uint32_t *slot = by_face(mesh, "mat");
    Flags uses = uses_of(own, ask, of_boards, NULL, true), wood = {0};
    bool any = false;
    for (size_t i = 0; i < uses.n; i++) any |= uses.p[i];
    if (!any) return;
    SIZED(own, wood, faces_of(mesh));
    for (size_t f = 0; f < wood.n; f++) { uint32_t s = slot ? slot[f] : 0; wood.p[f] = s < uses.n && uses.p[s]; }
    o->planks = planks_of(o->p->m, mesh, wood);
}

// ---- ornament
static bool of_set(const void *of, const Field *f) { return kind_of(f) == STUFF_ORNAMENT && !strcmp(((const OrnAsk *)f->what)->set, of); }
static const OrnSet *set_of(const StuffFound *o, const char *set) { for (size_t i = 0; i < o->sets.n; i++) if (!strcmp(o->sets.p[i].set, set)) return &o->sets.p[i]; return NULL; }
/// The ones with a place of their own.
static void find_placed(StuffFound *o) {
    const Painting *p = o->p;
    for (size_t i = 0; i < p->named.n; i++) {
        if (kind_of(p->named.p[i]) != STUFF_ORNAMENT) continue;
        const OrnAsk *a = p->named.p[i]->what;
        const ROrnPlace *place_ = &a->of->place;
        if (place_->is == ORN_PLACE_PANELS || set_of(o, a->set)) continue;
        OrnSet s = {.set = lasting(p->m, a->set)};
        if (place_->is == ORN_PLACE_AT) {
            const ROrnPlaceAt *at = &place_->at;
            s.stands = way_stands(paint_tree(p), at->at, at->up, at->dir.is ? &at->dir.v : NULL, &s.at, s.ways);
            s.one = gild_one(p->m, &a->of->design, (float)at->size.c[0], (float)at->size.c[1], at->round, p->px, p->threads);
        } else {
            const Laid *l = paint_line(p, a->along);
            if (l) s.one = gild_strip(p->m, &a->of->design, way_long(l), p->px, p->threads);
        }
        PUSH(p->m, o->sets, s);
    }
}
/// Where the pictures of one's own lie. Each has a mask that names it, whatever else is made of it.
static void find_cards(StuffFound *o) {
    const Painting *p = o->p;
    for (size_t i = 0; i < p->named.n; i++) {
        if (kind_of(p->named.p[i]) != STUFF_ADOPT) continue;
        const RAdoptLaidOpt *l = &((const AdoptedAsk *)p->named.p[i]->what)->laid;
        bool had = !l->is;
        for (size_t k = 0; k < o->cards.n && !had; k++) had = adopted_same(&o->cards.p[k].of, &l->v);
        AdoptCard c = {.of = l->v};
        if (!had && way_stands(paint_tree(p), l->v.at, l->v.up, l->v.dir.is ? &l->v.dir.v : NULL, &c.at, c.ways)) PUSH(p->m, o->cards, c);
    }
}
static void find_panels(Mem *own, StuffFound *o, Words *notes) {
    const Painting *p = o->p;
    const PaintAsk *ask = p->ask;
    const Mesh *mesh = ask->model->mesh;
    bool inside = false, sheets = false;
    for (size_t i = 0; i < p->named.n; i++) {
        if (kind_of(p->named.p[i]) != STUFF_ORNAMENT) continue;
        const OrnAsk *a = p->named.p[i]->what;
        const Laid *l = a->along ? paint_line(p, a->along) : NULL;
        inside |= l && l->inside;
        sheets |= a->of->place.is == ORN_PLACE_PANELS;
    }
    if (inside) paint_say(p->m, notes, "an ornament's along= runs through the inside of what it is on, so that it lies now on one side of it and now on the other: put its points a little outside the side that is meant");
    if (sheets) { o->sheets = gild_sheets(p->m, mesh, ask->model->layout->piece, ask->model->layout->flat, uv_twins, p->threads); o->sheeted = true; }
    for (size_t i = 0; i < p->named.n; i++) {
        if (kind_of(p->named.p[i]) != STUFF_ORNAMENT) continue;
        const OrnAsk *a = p->named.p[i]->what;
        if (a->of->place.is == ORN_PLACE_PANELS && !set_of(o, a->set)) {
            Flags uses = uses_of(own, ask, of_set, a->set, true);
            OrnSet s = {.set = lasting(p->m, a->set)};
            bool any;
            s.panels = gild_panels(p->m, &a->of->design, mesh, &o->sheets, uses, p->px, &any, p->threads);
            if (!any) {
                Bytes on = {0};
                for (size_t k = 0; k < uses.n && k < ask->names.n; k++) if (uses.p[k]) { if (on.n) bytes_put(own, &on, ", ", 2); bytes_put(own, &on, ask->names.p[k], strlen(ask->names.p[k])); }
                PUSH(own, on, 0);
                paint_say(p->m, notes, "an ornament on %s found no piece wide enough for it: along=[points] is a band down it, at= and across= one medallion, or a finer line=", on.n > 1 ? (const char *)on.p : "all of it");
            }
            PUSH(p->m, o->sets, s);
        }
        double line = a->of->design.line;
        if (line < 2. * (double)p->px) paint_say(p->m, notes, "an ornament's lines are %.1f mm and a pixel is %.2f mm: too fine to be seen; a larger size= or line=", line * 1e3, (double)(p->px * 1e3f));
    }
}

// ---- small marks, thousands of them
static bool of_punches(const void *of, const Field *f) { return kind_of(f) == STUFF_PUNCH && !strcmp(((const PunchAsk *)f->what)->set, of); }
static void run_any(void *of, const void *what, Batch *b, const Scene *s, Floats out);
static size_t line_of(void *of, const void *line) {
    const Laids *l = &((const StuffFound *)of)->p->lines;
    for (size_t i = 0; i < l->n; i++) if (l->p[i].way == line || way_same(l->p[i].way, line)) return i;
    return SIZE_MAX;
}
static void off_of(void *of, size_t line, const Batch *b, Offs out) { way_at(&AT(((const StuffFound *)of)->p->lines, line), b, out); }
typedef struct { StuffFound *o; const Field *on; Scene scene; } Asking;
/// What a field is at places of the body that are no pixels.
static void much_of(void *of, const PunchSpot *at, size_t n, float *out) {
    const Asking *w = of;
    const Mesh *body = w->o->p->body;
    const uint32_t *part = by_face(body, "part");
    Batch b;
    batch_open(&b);
    b.px = w->o->p->px;
    for (size_t i = 0; i < n; i++) {
        const uint32_t *v = SPAN(body->corners, (size_t)at[i].tri * 3, 3);
        PUSH(&b.mem, b.p, at[i].p);
        PUSH(&b.mem, b.n, at[i].n);
        // Laid flat by the side it faces, as where a mesh is shaped (paint_numbers).
        const V3 p = at[i].p, f = at[i].n;
        const int a = fabsf(f.c[0]) >= fabsf(f.c[1]) && fabsf(f.c[0]) >= fabsf(f.c[2]) ? 0 : fabsf(f.c[1]) >= fabsf(f.c[2]) ? 1 : 2;
        PUSH(&b.mem, b.flat, a == 0 ? (V2){{p.c[1], p.c[2]}} : a == 1 ? (V2){{p.c[0], p.c[2]}} : (V2){{p.c[0], p.c[1]}});
        PUSH(&b.mem, b.uv, (V2){{0.f, 0.f}});
        PUSH(&b.mem, b.part, part ? part[at[i].tri] : 0);
        PUSH(&b.mem, b.of, ((Round){{v[0], v[1], v[2]}, {at[i].w[0], at[i].w[1], at[i].w[2]}}));
    }
    field_run(w->on, &b, &w->scene, (Floats){out, n, n});
    batch_close(&b);
}
static void find_punched(Mem *own, StuffFound *o, Words *notes) {
    const Painting *p = o->p;
    for (size_t i = 0; i < p->named.n; i++) if (kind_of(p->named.p[i]) == STUFF_SEEN || kind_of(p->named.p[i]) == STUFF_PUNCH) o->tree = paint_tree(p);
    for (size_t i = 0; i < p->named.n; i++) {
        if (kind_of(p->named.p[i]) != STUFF_PUNCH) continue;
        const PunchAsk *a = p->named.p[i]->what;
        bool had = false;
        for (size_t k = 0; k < o->punched.n && !had; k++) had = !strcmp(o->punched.p[k].set, a->set);
        if (had) continue;
        Asking w = {o, a->on, *p->scene};
        w.scene.above = (Above){.of = o, .run = run_any, .line = line_of, .off = off_of};
        PunchOn on = {.p = p, .line = a->along ? paint_line(p, a->along) : NULL, .of = &w, .much = a->on ? much_of : NULL};
        const uint32_t *slot = by_face(p->body, "mat");
        if (!p->bare && slot) {
            Flags uses = uses_of(own, p->ask, of_punches, a->set, true);
            SIZED(own, on.uses, faces_of(p->body));
            for (size_t f = 0; f < on.uses.n; f++) on.uses.p[f] = slot[f] < uses.n && uses.p[slot[f]];
        }
        PUSH(p->m, o->punched, ((Punched){lasting(p->m, a->set), punch_laid(p->m, a->of, &on, notes)}));
    }
}
// ---- strokes of a brush
static bool of_strokes(const void *of, const Field *f) { return kind_of(f) == STUFF_STROKES && !strcmp(((const StrokesAsk *)f->what)->set, of); }
typedef struct { Asking on, tone; } Asking2;
static void on_of(void *of, const PunchSpot *at, size_t n, float *out) { much_of(&((Asking2 *)of)->on, at, n, out); }
static void tone_of(void *of, const PunchSpot *at, size_t n, float *out) { much_of(&((Asking2 *)of)->tone, at, n, out); }
static void find_stroked(Mem *own, StuffFound *o, Words *notes) {
    const Painting *p = o->p;
    const uint32_t *slot = by_face(p->body, "mat");
    for (size_t i = 0; i < p->named.n; i++) {
        if (kind_of(p->named.p[i]) == STUFF_JOINT && !o->parts.n) o->parts = brush_parts(p->m, p->body, p->threads);
        if (kind_of(p->named.p[i]) != STUFF_STROKES) continue;
        const StrokesAsk *a = p->named.p[i]->what;
        bool had = false;
        for (size_t k = 0; k < o->stroked.n && !had; k++) had = !strcmp(o->stroked.p[k].set, a->set);
        if (had) continue;
        Asking2 w = {{o, a->on, *p->scene}, {o, a->tone, *p->scene}};
        w.on.scene.above = w.tone.scene.above = (Above){.of = o, .run = run_any, .line = line_of, .off = off_of};
        BrushOn on = {.on = {.p = p, .line = a->along ? paint_line(p, a->along) : NULL, .of = &w, .much = a->on ? on_of : NULL}, .tone = a->tone ? tone_of : NULL, .part = by_face(p->body, "part"), .frames = p->frames.p, .many = p->frames.n};
        if (!p->bare && slot) {
            Flags uses = uses_of(own, p->ask, of_strokes, a->set, true);
            SIZED(own, on.on.uses, faces_of(p->body));
            for (size_t f = 0; f < on.on.uses.n; f++) on.on.uses.p[f] = slot[f] < uses.n && uses.p[slot[f]];
        }
        PUSH(p->m, o->stroked, ((Stroked){lasting(p->m, a->set), brush_laid(p->m, a->of, &on, notes)}));
    }
}
static const BrushLaid *laid_of(const StuffFound *o, const StrokesAsk *a) { for (size_t i = 0; o && i < o->stroked.n; i++) if (!strcmp(o->stroked.p[i].set, a->set)) return o->stroked.p[i].of; return NULL; }
/// All that a place has of them, worked out once for what is asked of the same ones: how much, which colour, how thick.
static const BrushHas *stroked_at(const StuffFound *o, const StrokesAsk *a, Batch *b) {
    const BrushLaid *l = laid_of(o, a);
    if (!l) return NULL;
    bool fresh;
    BrushHas *had = batch_kept(b, l, sizeof *had, &fresh);
    if (fresh) brush_has(l, b, had);
    return had;
}
static void run_strokes(const StuffFound *o, const StrokesAsk *a, Batch *b, Floats out) {
    const BrushHas *had = stroked_at(o, a, b);
    if (a->paint) {
        const BrushLaid *l = laid_of(o, a);
        for (size_t i = 0; i < out.n / 3; i++) { const V3 c = had && had[i].paint > 0.f ? brush_colour(l, &had[i], &a->paint->colours, &a->paint->at, a->paint->sharp) : brush_tone(&a->paint->colours, .5f); for (size_t k = 0; k < 3; k++) out.p[i * 3 + k] = c.c[k]; }
        return;
    }
    if (!had) { FILL(out, 0.f); return; }
    for (size_t i = 0; i < out.n; i++) { const BrushHas *h = &had[i]; out.p[i] = a->is == STROKES_IS_PAINT ? h->paint : a->is == STROKES_IS_EACH ? h->each : a->is == STROKES_IS_THICK ? h->thick : h->along; }
}

static void run_punched(const StuffFound *o, const PunchAsk *a, const Batch *b, Floats out) {
    for (size_t i = 0; o && i < o->punched.n; i++) if (!strcmp(o->punched.p[i].set, a->set)) { punch_run(o->punched.p[i].of, a->is, b, out); return; }
    FILL(out, 0.f);
}

// ---- a beast's locks, scales and short hair, strewn over the materials that show them
typedef struct { const char *beast; PeltRow row; } Shows;
static bool shows(const void *of, const Field *f) {
    const Shows *s = of;
    uint32_t k;
    return kind_of(f) == STUFF_PELT && pelt_row(((const PeltAsk *)f->what)->is, &k) == s->row && !strcmp(((const PeltAsk *)f->what)->beast, s->beast);
}
/// How wide a pixel is on a face of what the pictures are made from: as on the face of the model that lies there.
typedef struct { const Bvh *near; const Ids *laid; const Painting *p; V3s at; Tris tris; Floats out; } Wides;
static void wides(void *of, size_t from, size_t to) {
    const Wides *w = of;
    for (size_t i = from; i < to; i++) {
        V3 mid = v3(0.f, 0.f, 0.f);
        for (int k = 0; k < 3; k++) mid = add(mid, AT(w->at, AT(w->tris, i).v[k]));
        Near on;
        float px = w->p->px;
        w->out.p[i] = bvh_nearest(w->near, mul(mid, 1.f / 3.f), 0.1f, &on) ? fwithin(AT(w->p->metres, AT(*w->laid, on.tri)), 0.2f * px, 5.f * px) : px;
    }
}
static Floats pixels_on(Mem *own, const Painting *p, Tris tris) {
    const Mesh *mesh = p->ask->model->mesh;
    const Ids *piece = &p->ask->model->layout->piece;
    Ids laid = {0};
    Tri3s of = {0};
    for (size_t f = 0; f < faces_of(mesh); f++) {
        if (AT(*piece, f) == NONE) continue;
        PUSH(own, laid, (uint32_t)f);
        size_t c = AT(mesh->from, f);
        PUSH(own, of, (Tri3){{AT(mesh->at, AT(mesh->corners, c)), AT(mesh->at, AT(mesh->corners, c + 1)), AT(mesh->at, AT(mesh->corners, c + 2))}});
    }
    Bvh near = bvh_new(own, of, p->threads);
    Wides w = {.near = &near, .laid = &laid, .p = p, .at = p->body->at, .tris = tris};
    SIZED(own, w.out, tris.n);
    share(tris.n, 1024, p->threads, wides, &w);
    return w.out;
}
static void find_strewn(Mem *own, StuffFound *o) {
    const Painting *p = o->p;
    const Mesh *body = p->body;
    const uint32_t *slot = by_face(body, "mat");
    if (!o->kit->strew) return;
    for (size_t i = 0; i < p->named.n; i++) {
        if (kind_of(p->named.p[i]) != STUFF_PELT) continue;
        const PeltAsk *a = p->named.p[i]->what;
        uint32_t k;
        Shows s = {.beast = a->beast, .row = pelt_row(a->is, &k)};
        bool had = !pelt_strewn(s.row);
        for (size_t j = 0; j < o->laid.n && !had; j++) had = o->laid.p[j].row == s.row && !strcmp(o->laid.p[j].beast, a->beast);
        if (had) continue;
        Flags uses = uses_of(own, p->ask, shows, &s, false);
        Tris tris = {0};
        for (size_t f = 0; f < faces_of(body); f++) {
            if (slot && !(slot[f] < uses.n && uses.p[slot[f]])) continue;
            for (size_t c = AT(body->from, f), end = AT(body->from, f + 1), j = c + 1; j + 1 < end; j++) PUSH(own, tris, (Tri){{AT(body->corners, c), AT(body->corners, j), AT(body->corners, j + 1)}});
        }
        Floats px = {0};
        if (s.row == PELT_NAP) px = pixels_on(own, p, tris);
        PUSH(p->m, o->laid, (Laid1){lasting(p->m, a->beast), s.row, o->kit->strew(o->kit->bodies, p->m, a->of, s.row, body->at, tris, px, p->threads)});
    }
}

/// A bird's, over the skin they are drawn on.
static bool shows_plumes(const void *of, const Field *f) { return kind_of(f) == STUFF_PLUME && !strcmp(((const PlumeAsk *)f->what)->bird, of); }
static void find_plumes(Mem *own, StuffFound *o) {
    const Painting *p = o->p;
    const uint32_t *slot = by_face(p->body, "mat");
    for (size_t i = 0; i < p->named.n && o->kit->plumes; i++) {
        if (kind_of(p->named.p[i]) != STUFF_PLUME) continue;
        const PlumeAsk *a = p->named.p[i]->what;
        bool had = !a->of->skin;
        for (size_t j = 0; j < o->plumes.n && !had; j++) had = !strcmp(o->plumes.p[j].bird, a->bird);
        if (had) continue;
        const Flags uses = uses_of(own, p->ask, shows_plumes, a->bird, false);
        Tris tris = {0};
        for (size_t f = 0; f < faces_of(p->body); f++) {
            if (slot && !(slot[f] < uses.n && uses.p[slot[f]])) continue;
            for (size_t c = AT(p->body->from, f), end = AT(p->body->from, f + 1), j = c + 1; j + 1 < end; j++) PUSH(own, tris, (Tri){{AT(p->body->corners, c), AT(p->body->corners, j), AT(p->body->corners, j + 1)}});
        }
        PUSH(p->m, o->plumes, (Plumes1){lasting(p->m, a->bird), o->kit->plumes(p->m, &a->of->of, p->body->at, tris, p->threads)});
    }
}

/// Every scan that is asked for is unpacked before the first pixel, by all threads together: later one would and the others wait for it.
static void ready_scan(const StuffFound *o, const ScanAsk *a) {
    ScanLaid l;
    if (a->number >= 0 && scan_lay(o->kit->scans, a->number, a->scale, 0.f, o->p->px, o->p->threads, &l)) scan_let_go(&l);
}
static void ready_paint(const StuffFound *o, const Paint *p) {
    if (p->is != PAINT_SCAN) return;
    if (((const What *)p->scan)->is == STUFF_PRINT) return;
    if (((const What *)p->scan)->is == STUFF_ADOPT) adopted_ready(p->scan, o->p->threads); else if (((const What *)p->scan)->is == STUFF_SCAN) ready_scan(o, p->scan);
}
static void ready_scans(const StuffFound *o) {
    for (size_t i = 0; i < o->p->named.n; i++) if (kind_of(o->p->named.p[i]) == STUFF_SCAN) ready_scan(o, o->p->named.p[i]->what);
    for (size_t i = 0; i < o->p->coats.n; i++) { const Coat *c = o->p->coats.p[i]; ready_paint(o, &c->color); ready_paint(o, &c->glow); }
}

static void *find_all(void *of, const Painting *p, Words *notes) {
    size_t cap = 0;
    StuffFound *o = mem_grow(p->m, NULL, &cap, 1, sizeof *o);
    o->kit = of;
    o->p = p;
    find_cards(o);
    Mem own;
    mem_open(&own);
    if (p->bare || !p->ask->tiled) { find_punched(&own, o, notes); find_stroked(&own, o, notes); }
    if (p->bare) { find_placed(o); mem_close(&own); return o; }
    ready_scans(o);
    if (!p->ask->tiled) find_wood(&own, o);
    find_strewn(&own, o);
    find_plumes(&own, o);
    find_placed(o);
    find_panels(&own, o, notes);
    printed_ready(p, &o->paper);
    bool bricks = false, sews = false;
    for (size_t i = 0; i < p->named.n; i++) {
        const Field *f = p->named.p[i];
        bricks |= f->is == F_NOISE && (f->noise.kind == P_BRICKS || f->noise.kind == P_BRICK || f->noise.kind == P_HEADS);
        sews |= kind_of(f) == STUFF_SEWN;
        if (kind_of(f) != STUFF_VISAGE) continue;
        const VisageAsk *a = f->what;
        if (a->of->is != VISAGE_DRAWN || !o->kit->ground) continue;
        bool had = false;
        for (size_t k = 0; k < o->drawn.n; k++) had |= !strcmp(o->drawn.p[k].said, a->what.said);
        if (had) continue;
        PUSH(p->m, o->drawn, (Drawn1){lasting(p->m, a->what.said), visage_strokes(p->m, &a->of->drawn, o->kit->ground)});
    }
    if (bricks && !p->ask->tiled) o->courses = courses_of(p->m, p->body, p->frames.n);
    if (sews) o->seams = sewn_seams(p->m, p->ask->model->mesh);
    mem_close(&own);
    return o;
}

// ------------------------------------------------------------------ what each is at the places of a batch

/// The face of the light model each place is on.
static uint32_t face_at(const StuffFound *o, const Batch *b, size_t i) { return AT(o->p->ask->faces, AT(b->at, i)); }
static Round place_at(const StuffFound *o, const Batch *b, size_t i) {
    const PaintAsk *a = o->p->ask;
    uint32_t at = AT(b->at, i);
    return bake_points(a->model, AT(a->faces, at), a->side, (float)(at % a->side) + 0.5f, (float)(at / a->side) + 0.5f);
}

typedef struct { uint32_t id; V2 at; } Lay;
static const char KEPT_LAY, KEPT_SEWN;
static void run_ornament(const StuffFound *o, const OrnAsk *a, Batch *b, const Scene *s, Floats out) {
    for (size_t i = 0; i < out.n; i++) out.p[i] = gild_none(a->is);
    const OrnSet *set = o ? set_of(o, a->set) : NULL;
    if (!set) return;
    if (a->of->place.is == ORN_PLACE_PANELS) {
        if (!b->at.n) return;
        bool fresh;
        Lay *lay = batch_kept(b, &KEPT_LAY, sizeof *lay, &fresh);
        if (fresh) for (size_t i = 0; i < b->p.n; i++) {
            Round r = place_at(o, b, i);
            size_t c = (size_t)face_at(o, b, i) * 3;
            lay[i].id = AT(o->sheets.id, c / 3);
            for (int k = 0; k < 2; k++) { float sum = -0.f; for (size_t j = 0; j < 3; j++) sum += AT(o->sheets.at, c + j).c[k] * r.w[j]; lay[i].at.c[k] = sum; }
        }
        for (size_t i = 0; i < out.n; i++) { const GildPic *d = lay[i].id < set->panels.n ? set->panels.p[lay[i].id] : NULL; if (d) out.p[i] = gild_at(d, a->is, lay[i].at, b->px); }
        return;
    }
    if (!set->one) return;
    if (a->of->place.is == ORN_PLACE_AT) {
        if (!set->stands) return;
        float deep = (float)most(a->of->place.at.size.c[0], a->of->place.at.size.c[1]) * 0.6f;
        for (size_t i = 0; i < out.n; i++) {
            V3 e = sub(b->p.p[i], set->at);
            if (fabsf(dot(e, set->ways[2])) < deep && dot(AT(b->n, i), set->ways[2]) > 0.1f) out.p[i] = gild_at(set->one, a->is, (V2){{dot(e, set->ways[0]), dot(e, set->ways[1])}}, b->px);
        }
        return;
    }
    Offs offs;
    if (!batch_line(b, s, a->along, &offs)) return;
    for (size_t i = 0; i < out.n; i++) { const Off *f = &AT(offs, i); out.p[i] = gild_at(set->one, a->is, (V2){{f->along, f->off * f->side}}, b->px); }
}

typedef struct { SewnPlace at; SewnNear near; } SewnAt;
static void run_sewn(const StuffFound *o, const SewnAsk *a, Batch *b, Floats out) {
    if (!o || !o->seams || !b->at.n) { sewn_none(a, out); return; }
    bool fresh;
    const size_t n = b->p.n;
    SewnPlace *at = batch_kept(b, &KEPT_SEWN, sizeof(SewnPlace) + sizeof(SewnNear), &fresh);
    SewnNear *near = (SewnNear *)(void *)(at + n);
    if (fresh) for (size_t i = 0; i < n; i++) { Round r = place_at(o, b, i); at[i] = sewn_place(o->seams, face_at(o, b, i), r.w); near[i] = sewn_near(o->seams, at[i]); }
    sewn_run(a, b->px, at, near, out);
}

static void run_visage(const StuffFound *o, const VisageAsk *a, const Batch *b, const Scene *s, Floats out) {
    FILL(out, 0.f);
    if (!a->kit->ground) return;
    Floats marks[VISAGE_MARKS] = {{0}};
    for (int k = 0; k < VISAGE_MARKS; k++) for (size_t i = 0; i < s->marks.n; i++) if (!strcmp(s->marks.p[i].name, visage_marks[k])) marks[k] = s->marks.p[i].v;
    const VisageStrokes *of = NULL;
    for (size_t k = 0; o && a->of->is == VISAGE_DRAWN && k < o->drawn.n && !of; k++) if (!strcmp(o->drawn.p[k].said, a->what.said)) of = o->drawn.p[k].of;
    if (a->of->is == VISAGE_DRAWN && !of) return;
    visage_run(a->of, a->kit->ground, of, marks, b->of, b->px, out);
}

static void run_pelt(const StuffFound *o, const PeltAsk *a, Batch *b, Floats out) {
    // By the row and the beast: with two beasts in one stuff the second had the first one's hide. (More than four in one are asked each time anew.)
    enum { BEASTS = 4 };
    static const char ROWS[8][BEASTS + 1];
    const Pelt *h = a->kit->pelt ? a->kit->pelt(a->kit->bodies, a->of) : NULL;
    if (!h) { FILL(out, 0.f); return; }
    uint32_t which;
    PeltRow row = pelt_row(a->is, &which);
    bool fresh = false;
    PeltSaid *had = NULL;
    for (size_t k = 0; k < BEASTS && !had; k++) {
        const char **whose = batch_kept(b, &ROWS[row][k], sizeof(PeltSaid) + sizeof *whose, &fresh);
        if (fresh) *whose = a->beast;
        if (!strcmp(*whose, a->beast)) had = (PeltSaid *)(void *)(whose + 1);
    }
    if (!had) { had = batch_kept(b, &ROWS[row][BEASTS], sizeof *had, &fresh); fresh = true; }
    if (fresh) {
        const void *laid = NULL;
        for (size_t i = 0; o && i < o->laid.n && !laid; i++) if (o->laid.p[i].row == row && !strcmp(o->laid.p[i].beast, a->beast)) laid = o->laid.p[i].laid;
        pelt_rows(h, row, laid, b->p, b->n, b->px, had);
    }
    for (size_t i = 0; i < out.n; i++) out.p[i] = had[i].v[which];
}

static void run_serpent(const SerpentAsk *a, Batch *b, Floats out) {
    // All about a place at once, for all that is asked of it in this batch.
    enum { LOTS = 2 };
    static const char OF[LOTS + 1]; bool fresh = false; SerpentSeen *had = NULL;
    for (size_t k = 0; k < LOTS && !had; k++) {
        const char **whose = batch_kept(b, &OF[k], sizeof(SerpentSeen) + sizeof *whose, &fresh);
        if (fresh) *whose = a->whose;
        if (!strcmp(*whose, a->whose)) had = (SerpentSeen *)(void *)(whose + 1);
    }
    if (!had) { had = batch_kept(b, &OF[LOTS], sizeof *had, &fresh); fresh = true; }
    if (fresh) for (size_t i = 0; i < b->p.n; i++) serpent_see(a->lore, b->p.p[i], b->px, &had[i]);
    for (size_t i = 0; i < out.n; i++) out.p[i] = serpent_tell(&had[i], a->is, a->drawn);
}

static void run_plume(const StuffFound *o, const PlumeAsk *a, Batch *b, const Scene *s, Floats out) {
    static const char KEPT[2];
    if (!a->kit->plume) { FILL(out, 0.f); return; }
    // All eight are worked out once; with two birds in one stuff each asks anew what the other had.
    bool fresh;
    const char **whose = batch_kept(b, &KEPT[a->of->skin], sizeof(PlumeSaid) + sizeof *whose, &fresh);
    PlumeSaid *had = (PlumeSaid *)(void *)(whose + 1);
    if (fresh || strcmp(*whose, a->bird) != 0) {
        const void *laid = NULL;
        float (*still)[VISAGE_MARKS] = NULL;
        Mem own;
        mem_open(&own);
        for (int k = 0; k < VISAGE_MARKS; k++) for (size_t i = 0; i < s->marks.n; i++) if (!strcmp(s->marks.p[i].name, visage_marks[k]) && s->marks.p[i].v.n) {
            size_t cap = 0;
            if (!still) { still = mem_grow(&own, NULL, &cap, b->p.n + 1, sizeof *still); for (size_t j = 0; j < b->p.n; j++) for (int c = 0; c < VISAGE_MARKS; c++) still[j][c] = -20.f; }
            for (size_t j = 0; j < b->of.n; j++) { const Round *r = &AT(b->of, j); float sum = 0.f; for (int c = 0; c < 3; c++) sum += AT(s->marks.p[i].v, r->v[c]) * r->w[c]; still[j][k] = sum; }
        }
        for (size_t i = 0; o && i < o->plumes.n && !laid; i++) if (!strcmp(o->plumes.p[i].bird, a->bird)) laid = o->plumes.p[i].laid;
        a->kit->plume(&a->of->of, a->of->marks, laid, b->p, b->n, (const float (*)[6])still, b->px, had);
        mem_close(&own);
        *whose = a->bird;
    }
    for (size_t i = 0; i < out.n; i++) out.p[i] = had[i].v[a->of->is_];
}

static void run_scan(const StuffFound *o, const ScanAsk *a, const Batch *b, const Scene *s, Floats out) {
    ScanLaid l;
    if (a->number < 0 || !scan_lay(a->kit->scans, a->number, a->scale, s->tiled ? s->tile : 0.f, b->px, o ? o->p->threads : 1, &l)) { FILL(out, a->is == SCAN_ROUGH ? 0.85f : 0.f); return; }
    scan_read(&l, a->is, b->p, b->n, out);
    scan_let_go(&l);
}
/// Eyes: each place is the nearest one's. Of one that stands nobody knows where (f.eye()) the ball's own marks say how far round from its front a place is.
typedef struct { GlobeEye e; const RGlobeStands *at; const Batch *b; const Mark *across, *up; } GlobesSeen;
static GlobesSeen globes_seen(const GlobeAsk *a, const Batch *b, const Scene *s) {
    GlobesSeen o = {.e = stuff_globe(a->of), .at = &a->of->stands, .b = b};
    for (size_t i = 0; i < s->marks.n && !o.at->n; i++) { if (!strcmp(s->marks.p[i].name, globe_MARKS[0])) o.across = &s->marks.p[i]; if (!strcmp(s->marks.p[i].name, globe_MARKS[1])) o.up = &s->marks.p[i]; }
    return o;
}
static float mark_at(const Mark *m, const Round *r) { return m->v.p[r->v[0]] * r->w[0] + m->v.p[r->v[1]] * r->w[1] + m->v.p[r->v[2]] * r->w[2]; }
static GlobeLook globe_at(const GlobesSeen *g, size_t i) {
    if (!g->at->n) {
        const Round *r = i < g->b->of.n ? &g->b->of.p[i] : NULL;
        return globe_look(&g->e, g->across && g->up && r ? globe_marked(mark_at(g->across, r), mark_at(g->up, r)) : v3(0.f, 0.f, -1.f));
    }
    const V3 p = g->b->p.p[i];
    GlobeStand s = {0}; float best = FLT_MAX;
    for (size_t k = 0; k < g->at->n; k++) { const RGlobeStand *o = &g->at->p[k]; const float d = len(sub(p, narrow(o->at))); if (d < best) { best = d; s = (GlobeStand){narrow(o->at), {narrow(o->x), narrow(o->y), narrow(o->z)}}; } }
    return globe_seen(&g->e, &s, p);
}
static void run_globe(const GlobeAsk *a, const Batch *b, const Scene *s, Floats out) {
    const GlobesSeen g = globes_seen(a, b, s);
    for (size_t i = 0; i < out.n; i++) { const GlobeLook l = globe_at(&g, i); out.p[i] = a->is == GLOBE_IS_ROUGH ? l.rough : a->is == GLOBE_IS_PUPIL ? l.pupil : l.rise * g.e.r; }
}

static bool color_scan(void *of, const void *scan, Batch *b, const Scene *s, V3s out) {
    (void)of;
    if (((const What *)scan)->is == STUFF_OWN) { const OwnAsk *a = scan; own_run(a->file, OWN_IS_COLOR, b, out.p->c, out.n * 3); return true; }
    if (((const What *)scan)->is == STUFF_GLOBE) {
        const GlobesSeen g = globes_seen(scan, b, s);
        for (size_t i = 0; i < out.n; i++) out.p[i] = globe_at(&g, i).color;
        return true;
    }
    if (((const What *)scan)->is == STUFF_BETWEEN) { const BetweenAsk *a = scan; brush_between(a->at, a->of, a->many, a->each, a->sharp, b->p, out.p->c); return true; }
    if (((const What *)scan)->is == STUFF_STROKES) {
        if (s->above.run) s->above.run(s->above.of, scan, b, s, (Floats){out.p->c, out.n * 3, 0}); else run_strokes(NULL, scan, b, (Floats){out.p->c, out.n * 3, 0});
        return true;
    }
    if (((const What *)scan)->is == STUFF_PRINT) {
        if (s->above.run) s->above.run(s->above.of, scan, b, s, (Floats){out.p->c, out.n * 3, 0}); else printed_color(NULL, scan, b, out);
        return true;
    }
    if (((const What *)scan)->is == STUFF_ADOPT) {
        // Only what a field asks reaches what was found on the model: three numbers a place.
        if (s->above.run) s->above.run(s->above.of, scan, b, s, (Floats){out.p->c, out.n * 3, 0}); else adopted_color(NULL, scan, b, s, NULL, out);
        return true;
    }
    const ScanAsk *a = scan;
    ScanLaid l;
    if (a->number < 0 || !scan_lay(a->kit->scans, a->number, a->scale, s->tiled ? s->tile : 0.f, b->px, 1, &l)) return false;
    scan_color(&l, &a->tint, b->p, b->n, out);
    scan_let_go(&l);
    return true;
}

/// Read off the two marks as any mark is; none on a shape that is no fish.
static void run_scales(const ScalesAsk *a, const Batch *b, const Scene *s, Floats out) {
    const Mark *on[2] = {NULL, NULL}; const RFieldScales *f = &a->of;
    for (int k = 0; k < 2; k++) for (size_t i = 0; i < s->marks.n && !on[k]; i++) if (!strcmp(AT(s->marks, i).name, k ? "sea.round" : "sea.along")) on[k] = &AT(s->marks, i);
    FILL(out, 0.f);
    if (!on[0] || !on[1]) return;
    for (size_t i = 0; i < out.n && i < b->of.n; i++) {
        const Round r = AT(b->of, i); float at[2];
        for (int k = 0; k < 2; k++) at[k] = AT(on[k]->v, r.v[0]) * r.w[0] + AT(on[k]->v, r.v[1]) * r.w[1] + AT(on[k]->v, r.v[2]) * r.w[2];
        const FishScale c = fish_scale(at[0] * (float)f->along, at[1] * (float)f->round_, b->px * (float)(f->along / most(f->long_, 1e-6)));
        out.p[i] = f->is_ == SCALE_IS_RISE ? c.rise : f->is_ == SCALE_IS_EACH ? c.each : c.edge;
    }
}

static void ready_any(void *of, const void *what, unsigned threads) {
    (void)of; (void)threads;
    if (((const What *)what)->is != STUFF_HIDE) return;
    const HideAsk *a = what;
    const Marked *h = a->of && a->kit->marked ? a->kit->marked(a->kit->bodies, a->of) : NULL;
    if (h && h->ready) h->ready(h->of);
}
static void run_any(void *of, const void *what, Batch *b, const Scene *s, Floats out) {
    const StuffFound *o = of;
    switch (((const What *)what)->is) {
        case STUFF_SCAN: run_scan(o, what, b, s, out); return;
        case STUFF_ORNAMENT: run_ornament(o, what, b, s, out); return;
        case STUFF_SEWN: run_sewn(o, what, b, out); return;
        case STUFF_FACE: { const FaceAsk *a = what; facial_run(a->of, a->is, b->p, out); return; }
        case STUFF_HAIRS: { const HairsAsk *a = what; facial_hairs(a->of, a->much, a->length, a->seed, b->p, b->n, b->px, out); return; }
        case STUFF_UNDER: facial_under(((const UnderAsk *)what)->of, b->p, out); return;
        case STUFF_VISAGE: run_visage(o, what, b, s, out); return;
        case STUFF_HIDE: { const HideAsk *a = what; marked_run(a->of && a->kit->marked ? a->kit->marked(a->kit->bodies, a->of) : NULL, a->is, b, out); return; }
        case STUFF_PELT: run_pelt(o, what, b, out); return;
        case STUFF_PUNCH: run_punched(o, what, b, out); return;
        case STUFF_STROKES: run_strokes(o, what, b, out); return;
        case STUFF_BETWEEN: { const BetweenAsk *a = what; brush_between(a->at, a->of, a->many, a->each, a->sharp, b->p, out.p); return; }
        case STUFF_JOINT: if (o) brush_joint(&o->parts, (float)((const JointAsk *)what)->r, b, out); else FILL(out, 0.f); return;
        case STUFF_OWN: own_run(((const OwnAsk *)what)->file, ((const OwnAsk *)what)->is, b, out.p, out.n); return;
        case STUFF_SEEN: punch_seen(((const SeenAsk *)what)->of, o ? o->tree : NULL, b, out); return;
        case STUFF_SERPENT: run_serpent(what, b, out); return;
        case STUFF_SCALES: run_scales(what, b, s, out); return;
        case STUFF_PLUME: run_plume(o, what, b, s, out); return;
        case STUFF_ADOPT: {
            const Mesh *body = o ? o->p->body : NULL;
            const AdoptCards *cards = o ? &o->cards : NULL;
            if (((const AdoptedAsk *)what)->color) adopted_color(body, what, b, s, cards, (V3s){(V3 *)(void *)out.p, out.n / 3, 0}); else adopted_run(body, what, b, s, cards, out);
            return;
        }
        case STUFF_PRINT: {
            const Paper *uv = o && o->paper.uv.n ? &o->paper : NULL;
            if (((const PrintAsk *)what)->color) printed_color(uv, what, b, (V3s){(V3 *)(void *)out.p, out.n / 3, 0}); else printed_run(uv, what, b, out);
            return;
        }
        case STUFF_GLOBE: run_globe(what, b, s, out); return;
        default: give_up("a surface nobody here knows");
    }
}

// ---- how a carpenter and a mason would have laid it
static const Plank *wood_at(const StuffFound *o, const Batch *b, size_t i) { return plank_get(&o->planks, face_at(o, b, i)); }
static bool boards_at(void *of, const Batch *b, double wide_, Boards out) {
    const StuffFound *o = of;
    if (!o || !o->planks.all.n) return false;
    for (size_t i = 0; i < out.n; i++) { const Plank *w = wood_at(o, b, i); out.p[i] = w ? plank_at(w, b->p.p[i], AT(b->n, i), wide_) : (Board){.off = FLT_MAX}; }
    return true;
}
static bool ends_at(void *of, const Batch *b, Floats out) {
    const StuffFound *o = of;
    if (!o || !o->planks.all.n) return false;
    for (size_t i = 0; i < out.n; i++) { const Plank *w = wood_at(o, b, i); out.p[i] = w ? plank_end(w, b->p.p[i], AT(b->n, i)) : 0.f; }
    return true;
}
static bool course_of(void *of, const Batch *b, float length, float high, V2s out) {
    const StuffFound *o = of;
    if (!o || !o->courses.n) return false;
    for (size_t i = 0; i < out.n; i++) { uint32_t part = AT(b->part, i); if (part < o->courses.n) out.p[i] = course_at(&o->courses.p[part], b->p.p[i], AT(b->n, i), length, high); }
    return true;
}
static bool grain_of(const void *found, uint32_t face, V3 at, V3 n, Grain *out) {
    const StuffFound *o = found;
    const Plank *w = o ? plank_get(&o->planks, face) : NULL;
    if (!w) return false;
    V3 x[3];
    plank_axes(w, at, x);
    bool second = plank_along(w, n) == 1;
    for (int k = 0; k < 3; k++) out->axes[k] = x[second ? (k + 1) % 3 : k];
    out->cut = w->cut;
    return true;
}

// ------------------------------------------------------------------ what is told of it, and the fine tiles

static const PaintWay *along_of(void *of, const What *what) { (void)of; return what->is == STUFF_ORNAMENT ? ((const OrnAsk *)(const void *)what)->along : what->is == STUFF_PUNCH ? ((const PunchAsk *)(const void *)what)->along : what->is == STUFF_STROKES ? ((const StrokesAsk *)(const void *)what)->along : NULL; }
static bool marks_of(void *of, Mem *m, const What *what, Words *add_) {
    (void)of;
    if (what->is == STUFF_SCALES) { PUSH(m, *add_, "sea.along"); PUSH(m, *add_, "sea.round"); return true; }
    if (what->is == STUFF_VISAGE || what->is == STUFF_PLUME) for (int k = 0; k < VISAGE_MARKS; k++) PUSH(m, *add_, visage_marks[k]);
    if (what->is == STUFF_GLOBE && !((const GlobeAsk *)(const void *)what)->of->stands.n) for (int k = 0; k < 2; k++) PUSH(m, *add_, globe_MARKS[k]);
    if (what->is == STUFF_ADOPT && !((const AdoptedAsk *)(const void *)what)->laid.is) {
        const AdoptMarks names = adopt_marks(((const AdoptedAsk *)(const void *)what)->path);
        for (int k = 0; k < 4; k++) PUSH(m, *add_, lasting(m, names.is[k]));
        return true;
    }
    if (what->is == STUFF_PRINT) return true;
    return what->is == STUFF_HIDE && ((const HideAsk *)(const void *)what)->of;
}
static FineMark mark_of(const FineOf *all, size_t n) {
    GrainOf two[64];
    size_t k = 0;
    // No pixel has more tiles over each other than there are numbers for one.
    for (size_t i = 0; i < n; i++) { if (k == 64) give_up("more fine tiles over one another than there are"); two[k++] = (GrainOf){all[i].tile, all[i].much}; }
    GrainMark g = grain_mark(two, k);
    return (FineMark){{g.tile[0], g.tile[1]}, g.much};
}
static bool fine_of(void *of, Mem *m, const FineAsk *f, Bytes *png) {
    (void)of;
    const PaintAsk *a = f->ask;
    const Mesh *mesh = a->model->mesh;
    const uint32_t *slot = by_face(mesh, "mat");
    Mem own;
    mem_open(&own);
    GrainRuns runs = grain_runs(&own, mesh, a->model->layout, f->frames, (GrainWood){f->found, grain_of}, a->grain, f->metres);
    GrainMarks marks = {0};
    SIZED(&own, marks, f->marks.n);
    for (size_t i = 0; i < marks.n; i++) marks.p[i] = (GrainMark){{f->marks.p[i].tile[0], f->marks.p[i].tile[1]}, f->marks.p[i].much};
    Ids slots = {0};
    SIZED(&own, slots, faces_of(mesh));
    for (size_t i = 0; i < slots.n; i++) slots.p[i] = slot ? slot[i] : 0;
    Wrong w;
    bool ok = grain_compose(m, marks, a->faces, a->side, &runs, a->model->layout->piece, slots, f->large, a->margin, a->tiled, f->threads, png, &w);
    mem_close(&own);
    return ok;
}

Stuffs stuff_ways(const StuffKit *kit) {
    return (Stuffs){.of = (void *)(uintptr_t)kit, .along = along_of, .marks = marks_of, .find = find_all, .above = {.run = run_any, .boards = boards_at, .ends = ends_at, .course = course_of, .ready = ready_any}, .grain = grain_of,
        .scans = {.color = color_scan}, .mark = mark_of, .fine = fine_of};
}
