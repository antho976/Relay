// One asset made: its parts, each on its own thread, joined and finished, painted, its sparser versions and its pieces. src/engine.rs, `asset`,
// with src/build.rs and `placed` of src/shapes.rs.
#include "make/in.h"
#include "make/wetted.h"
#include "stuff/own.h"
#include "crack/crack.h"
#include "stuff/sewn.h"

LIST(const Mesh *, MeshRefs);
LIST(SparePart, SpareParts);
typedef struct {
    MakeTool *t;
    Mem *m;                                 // of this asset alone
    Mem *raw, *parts;                       // of its parts' meshes: sculpted ones as they were made, and all as the game gets them
    const RAssetRecipe *a;
    const Makers *by;
    MakeNeeds *needs;
    Words mats;                             // the slots, by first use
    const char *name;
    const char *dress;                      // by what it is laid out and painted: its name, but for a state of another
    Shapes shapes;                          // of its parts, as they are made
    unsigned threads;
    MakeBuilt *built;                       // where it goes when it is no files that are wanted
    const MakeReads *reads;                 // the files it was read from
    Words *spent;                           // where done(tris=) left its triangles, if anybody asks
} Making;
/// What went wrong with each of several things done side by side: the first by its place is told.
typedef struct { Why why; RSpan at; } Fault;
LIST(Fault, Faults);
static const Fault *first(const Faults *l) { for (size_t i = 0; i < l->n; i++) if (l->p[i].why) return &l->p[i]; return NULL; }

static uint32_t slot_of(const Words *mats, Text name) { for (size_t i = 0; i < mats->n; i++) if (recipe_is(name, mats->p[i])) return (uint32_t)i; return 0; }
static void slot_for(Mem *m, Words *mats, Text name) { for (size_t i = 0; i < mats->n; i++) if (recipe_is(name, mats->p[i])) return; PUSH(m, *mats, make_word(m, name)); }
static Words words(Mem *m, const Words *of) { Words o = {0}; for (size_t i = 0; i < of->n; i++) PUSH(m, o, of->p[i]); return o; }
static void placed(const Making *w, Mem *m, Mesh *mesh, const RPart *p, size_t index, const Words *mats) {
    Placing at = {.xf = p->xf, .grain = p->grain, .box_uv = p->uv == UV_BOX, .uvscale = p->uvscale, .wear_all = p->wear_all, .offset = p->offset, .sharp = p->sharp.is ? p->sharp.v : 0.};
    solid_placed(m, mesh, &at, w->dress, (uint32_t)index, slot_of(mats, p->mat), slot_of(mats, p->inside.is ? p->inside.v : p->mat));
}
static Why part_mesh(const Making *w, const Shape *s, const RPart *p, size_t index, const Words *mats, Mesh **out) {
    Mesh one;
    Mem own;                                // what only led to it goes at once: of a weathered stone that is twice as much as the stone
    mem_open(&own);
    Why why = shape_mesh(&own, s, w->by, &one);
    if (why) why = make_say(w->m, "%s", why);
    else {
        placed(w, &own, &one, p, index, mats);
        *out = NEW(w->m, Mesh, one);
        MEM_KEEP(w->parts, &own, MEM_ROOT(one));
        return NULL;
    }
    mem_close(&own);
    return why;
}
static Mesh join(Mem *m, const MeshRefs *l) { return solid_joined(m, l->p, l->n); }
static void bare_of(Mesh *m, const char *const *names, size_t n) {
    size_t kept = 0;
    for (size_t i = 0; i < m->layers.n; i++) { bool out = false; for (size_t k = 0; k < n; k++) out |= !strcmp(m->layers.p[i].name, names[k]); if (!out) m->layers.p[kept++] = m->layers.p[i]; }
    m->layers.n = kept;
}

// ---- how it is done
typedef struct { Done as; bool has_tris; uint32_t tris; Reals lods; const RShatter *shatter; } Finish;
static Finish finish_of(const RDone *d) {
    Finish f = {.as = {.collide = COLLIDE_HULL, .ao = 0.10, .sharp = 50.}};
    if (!d) return f;
    static const Collide IS[] = {[R_COLLIDE_HULL] = COLLIDE_HULL, [R_COLLIDE_BOXES] = COLLIDE_BOXES, [R_COLLIDE_MESH] = COLLIDE_MESH, [R_COLLIDE_BOX] = COLLIDE_BOX, [R_COLLIDE_BALL] = COLLIDE_BALL, [R_COLLIDE_CAPSULE] = COLLIDE_CAPSULE,
        [R_COLLIDE_CONVEX] = COLLIDE_CONVEX, [R_COLLIDE_NO] = COLLIDE_NO};
    f.as = (Done){.collide = SPOT(IS, d->collide.is), .pieces = d->collide.is == R_COLLIDE_CONVEX ? d->collide.convex : 0, .ao = d->ao, .sharp = d->sharp};
    f.has_tris = d->tris.is;
    f.tris = d->tris.is ? d->tris.v : 0;
    f.lods = d->lods;
    f.shatter = d->shatter;
    return f;
}

// ---- the parts
typedef struct { bool is, asked, named; uint32_t tris; Shape of; ShelfKey key; const ShapeRows *rows; Xf since; } Fine;      // named: `key` is what it lies on the shelf by
LIST(Fine, Fines);
/// A part that is nowhere: what comes after would look for its points among one another for hours, for a place that is no number is not even
/// like itself.
static bool nowhere(const Mesh *of, const Xf *to) {
    double all = 0.;                             // no number, once any of them is endless or none
    for (size_t i = 0; i < of->at.n; i++) for (int k = 0; k < 3; k++) all += (double)of->at.p[i].c[k] * 0.;
    for (int k = 0; k < 12; k++) all += to->m[k / 4][k % 4] * 0.;
    return all != 0.;
}
typedef struct { const Making *w; const Fines *fine; const Ids *which; const RParts *parts; const Shapes *shapes; const Words *mats; size_t from; Mesh **out; Faults *wrong; } Parts;
static void make_some(void *of, size_t from, size_t to) {
    Parts *p = of;
    for (size_t k = from; k < to; k++) {
        size_t i = p->which ? AT(*p->which, k) : k;
        const RPart *part = &AT(p->parts[0], i);
        Why why = NULL;
        // A sculpted one is made whole here; what the game gets of it is thinned below.
        if (p->fine && AT(*p->fine, i).is) {
            const Fine *f = &p->fine->p[i];
            Shelf *shelf = &p->w->t->shelf;
            Mesh own;
            Mem led;
            mem_open(&led);
            double from_ = make_now();
            if (!f->named || !make_fine_had(&led, shelf, &f->key, &own)) {
                why = shape_mesh(&led, &f->of, p->w->by, &own);
                if (!why && f->named && (make_now() - from_) * 1e3 >= shelf->worth) make_fine_keep(shelf, &f->key, &own);
            }
            if (why) why = make_say(p->w->m, "%s", why); else { p->out[i] = NEW(p->w->m, Mesh, own); MEM_KEEP(p->w->raw, &led, MEM_ROOT(own)); mem_open(&led); }
            mem_close(&led);
        } else why = part_mesh(p->w, &AT(*p->shapes, i), part, p->from + i, p->mats, &p->out[i]);
        if (!why && nowhere(p->out[i], &part->xf)) why = "a point of it is at no place: a number it is made from is endless, as float(\"inf\") is, or no number, as inf - inf is";
        AT(*p->wrong, i) = (Fault){why, part->span};
    }
}
/// The sculpted ones one after another, each on all threads; then the rest side by side.
static const Fault *make_parts(const Making *w, const RParts *parts, const Shapes *shapes, const Fines *fine, const Words *mats, size_t from, MeshRefs *out) {
    Ids big = {0}, small = {0};
    Faults *wrong = NEW(w->m, Faults, {0});
    LIST(Mesh *, Made);
    Made made = {0};
    SIZED(w->m, made, parts->n);
    SIZED(w->m, *wrong, parts->n);
    FILL(*wrong, ((Fault){0}));
    for (uint32_t i = 0; i < parts->n; i++) { made.p[i] = NULL; if (fine && AT(*fine, i).is) PUSH(w->m, big, i); else PUSH(w->m, small, i); }
    Parts job = {w, fine, &big, parts, shapes, mats, from, made.p, wrong};
    // A grid to sculpt on takes up to 700 MB.
    if (big.n < 2 * (size_t)w->threads) make_some(&job, 0, big.n); else share(big.n, 1, make_at_once(w->threads, (size_t)1 << 30), make_some, &job);
    job.which = &small;
    if (small.n < 2) make_some(&job, 0, small.n); else share(small.n, 1, w->threads, make_some, &job);
    for (size_t i = 0; i < made.n; i++) PUSH(w->m, *out, made.p[i]);
    return first(wrong);
}

/// What each sculpted part gets of the triangles there are.
static double at_wide(const size_t n[6], double wide) { size_t k = place(wide) < 4 ? place(wide) : 4; return (double)n[k] + ((double)n[k + 1] - (double)n[k]) * (wide - (double)k); }
static float size_of(const Mesh *m) { Box3 b; return mesh_box(m, &b) ? len(sub(b.hi, b.lo)) : 0.f; }
typedef struct { size_t n[6]; } Needs;
LIST(Needs, NeedsList);
typedef struct { const Making *w; const MeshRefs *parts; const Fines *fine; float whole; NeedsList out; } Needing;
static void need_some(void *of, size_t from, size_t to) {
    Needing *q = of;
    for (size_t i = from; i < to; i++) if (AT(*q->fine, i).is) net_needs(q->w->m, q->parts->p[i], sqrtf(q->whole * size_of(q->parts->p[i])) * 1.5e-4f, q->w->threads, AT(q->out, i).n);
}
static Ids shares(const Making *w, const MeshRefs *parts, const Fines *fine, bool has_most, uint32_t most_) {
    Mem own;
    mem_open(&own);
    Reals areas = {0};
    NeedsList needs = {0};
    double all = 0., sum = 0., need = 0.;
    float whole = 0.f;
    for (size_t i = 0; i < parts->n; i++) {
        double a = 0.;
        if (AT(*fine, i).is) { Net n = net_bare(&own, parts->p[i]); a = (double)net_area(&n, w->threads); }
        if (!isfinite(a)) a = 0.;               // of one whose points are further out than a number tells: it has the least there is
        PUSH(&own, areas, a);
        all += a;
        sum += pow(a, 0.6);
        whole = mostf(whole, size_of(parts->p[i]));
    }
    sum = most(sum, 1e-12);
    // Forty thousand hold a prop's outline close up; what is larger than a man gets more.
    double much = has_most ? (double)most_ : 40000. * within(pow(all / 2.2, 0.4), 1., 3.);
    SIZED(&own, needs, parts->n);
    FILL(needs, (Needs){{0}});
    // One mesh is thinned by one thread: some side by side.
    if (parts->n > 1) { Needing q = {w, parts, fine, whole, needs}; share(parts->n, 1, w->threads, need_some, &q); }
    double lo = 0., hi = 5.;
    for (int k = 0; k < 12; k++) {
        double mid = (lo + hi) / 2., of = 0.;
        for (size_t i = 0; i < needs.n; i++) of += at_wide(needs.p[i].n, mid);
        if (of > much * 0.65) lo = mid; else hi = mid;
    }
    for (size_t i = 0; i < needs.n; i++) need += at_wide(needs.p[i].n, hi);
    Ids out = {0};
    for (size_t i = 0; i < parts->n; i++) {
        double a = pow(areas.p[i], 0.6), part = need > 0. ? 0.35 * a / sum + 0.65 * at_wide(needs.p[i].n, hi) / need : a / sum;
        uint32_t n = fine->p[i].asked ? fine->p[i].tris : 0;
        if (!fine->p[i].asked) { double x = part > 0. ? much * part : 0., least_ = within(much / 200., 60., 400.); n = x > 4294967295. ? UINT32_MAX : (uint32_t)place(x); if (n < (uint32_t)least_) n = (uint32_t)least_; }
        PUSH(w->m, out, n);
    }
    mem_close(&own);
    return out;
}

/// Whether a texture prints anything, on the UVs of what it is baked from: as far as its words tell, which say so too often sooner than never.
static bool prints(const RTexture *t) {
    Mem own;
    mem_open(&own);
    const Text said = call_json_text(&own, recipe_way_RTexture(), t);
    bool is = false;
    for (size_t i = 0; i + 4 <= said.n && !is; i++) is = !memcmp(said.p + i, "rint", 4);
    mem_close(&own);
    return is;
}
/// All of it has more triangles than done(tris=) says: they go where that shows least, whatever part it is of (solid/spare.c). What grew is counted and left alone,
/// and so is a part that is to be kept, and files where done(full=True) says so.
static bool may_thin(const Making *w, size_t i) { const RPart *p = &AT(w->a->parts, i); return !(p->keep.is && !(p->keep.v > 0.)) && !recipe_grown(&p->shape) && !(w->a->done->full && recipe_filed(&p->shape)); }
typedef struct { const Making *w; const MeshRefs *parts; double sharp; SpareParts in; Mesh *out; } Evening;
static void even_from(void *of, size_t from, size_t to) {
    Evening *q = of;
    for (size_t i = from; i < to; i++) if (!AT(q->in, i).held) { Mesh form = finish_form(q->w->m, AT(*q->parts, i), q->sharp, 1); AT(q->in, i).mesh = NEW(q->w->m, Mesh, form); }
}
/// Its picture from the sides as solid_placed lays it, in the part's own space, now that its faces are others.
static void even_uv(void *of, size_t from, size_t to) {
    Evening *q = of;
    for (size_t i = from; i < to; i++) {
        Mesh *o = &q->out[i];
        const RPart *p = &AT(q->w->a->parts, i);
        if (!faces_of(o) || !AT(q->in, i).loose_uv) continue;
        const double (*a)[4] = p->xf.m, d = xf_size(&p->xf);
        Xf back = {0};
        for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) back.m[r][c] = (a[(c + 1) % 3][(r + 1) % 3] * a[(c + 2) % 3][(r + 2) % 3] - a[(c + 1) % 3][(r + 2) % 3] * a[(c + 2) % 3][(r + 1) % 3]) / d;
        for (int r = 0; r < 3; r++) back.m[r][3] = -(back.m[r][0] * a[0][3] + back.m[r][1] * a[1][3] + back.m[r][2] * a[2][3]);
        Mesh own = {.at = o->at, .from = o->from, .corners = o->corners};
        own = mesh_copy(q->w->m, &own);
        for (size_t v = 0; v < own.at.n; v++) own.at.p[v] = xf_point(&back, own.at.p[v]);
        D2 off = {{0., 0.}};
        if (p->offset) off = (D2){{solid_random(q->w->dress, (uint32_t)i, 1) * 3., solid_random(q->w->dress, (uint32_t)i, 2) * 3.}};
        solid_box_uv(q->w->m, &own, p->grain, p->uvscale, off);
        const Data uv = mesh_layer(&own, "uv")->data;
        if (!mesh_set(q->w->m, o, "uv", BY_CORNER, &uv)) give_up("a picture for each corner that is not");
    }
}
typedef struct { uint32_t line; const char *what; size_t had, has, parts; } Line1;
LIST(Line1, Line1s);
static void evened(const Making *w, Mem *m, uint32_t most_, double sharp, MeshRefs *parts) {
    const size_t n = parts->n;
    size_t had = 0;
    for (size_t i = 0; i < n; i++) had += mesh_tris(parts->p[i]);
    if (had <= most_) return;
    Evening q = {.w = w, .parts = parts, .sharp = sharp};
    for (size_t i = 0; i < n; i++) {
        const RPart *p = &AT(w->a->parts, i);
        PUSH(w->m, q.in, (SparePart){.mesh = parts->p[i], .much = p->keep.is && p->keep.v > 0. ? (float)p->keep.v : 1.f, .held = !may_thin(w, i), .loose_uv = p->uv == UV_BOX && fabs(xf_size(&p->xf)) > 1e-12});
    }
    size_t cap = 0;
    q.out = mem_grow(w->m, NULL, &cap, n ? n : 1, sizeof *q.out);
    share(n, 1, w->threads, even_from, &q);
    SpareTold told;
    const size_t left = solid_spare(w->m, q.in.p, n, most_, w->threads, q.out, &told);
    share(n, 1, w->threads, even_uv, &q);
    // What it costs now, by the lines that made it: beads set in a loop are one.
    Line1s lines = {0};
    MeshRefs is = {0};
    for (size_t i = 0; i < n; i++) {
        const RPart *p = &AT(w->a->parts, i);
        PUSH(w->m, is, faces_of(&q.out[i]) ? &q.out[i] : parts->p[i]);
        size_t k = 0;
        while (k < lines.n && lines.p[k].line != p->span.line) k++;
        if (k == lines.n) PUSH(w->m, lines, (Line1){p->span.line, make_word(w->m, p->mat), 0, 0, 0});
        lines.p[k].had += mesh_tris(parts->p[i]); lines.p[k].has += mesh_tris(is.p[i]); lines.p[k].parts++;
    }
    *parts = is;
    if (!w->spent) return;
    const char *all = "";
    for (int k = 0; k < 4; k++) {
        size_t best = SIZE_MAX;
        for (size_t i = 0; i < lines.n; i++) if (lines.p[i].has && (best == SIZE_MAX || lines.p[i].has > lines.p[best].has)) best = i;
        if (best == SIZE_MAX) break;
        Line1 *l = &lines.p[best];
        all = make_say(w->m, "%s%sline %u %s%s %zu of %zu", all, *all ? ", " : "", l->line, l->what, l->parts > 1 ? make_say(w->m, " x%zu", l->parts) : "", l->has, l->had);
        l->has = 0;
    }
    // A pixel of a picture a thousand high, taken with the usual lens, is a fourteen hundredth of how far it is.
    PUSH(m, *w->spent, make_say(m, "%zu triangles to %zu, off by %.2g mm at most: not seen from %.2g m on. Most are in: %s%s%s", had, left, (double)told.off * 1e3, (double)told.off * 1400., all,
        left > most_ ? "; no more can go: fewer parts, or no keep=" : "", told.tight ? "; skins that lie close may cross now: a larger tris=, or keep=3 for that part" : ""));
}

/// What the pictures are baked from: every part as fine as it is, and more that is laid over them. In `fine`. `ways`: where the ways its corners
/// face go, which are then no layer of it: a point's own where it is one smooth skin, a sixth of what three for each triangle take. NULL: a layer.
static const Fault *detailed(const Making *w, Mem *fine, const MeshRefs *parts, const RTexture *t, double sharp, Mesh *out, Words *mats, HighWays *ways) {
    MeshRefs all = {0}, more = {0}, smooth = {0}, rest = {0};
    Shapes shapes = {0};
    *mats = words(w->m, &w->mats);
    for (size_t i = 0; i < parts->n; i++) PUSH(w->m, all, parts->p[i]);
    RParts over = {0};
    for (size_t i = 0; i < t->high.n; i++) {
        RPart p = t->high.p[i];
        slot_for(w->m, mats, p.mat);
        p.inside = (RTextOpt){0};                       // it has one slot
        PUSH(w->m, over, p);
        PUSH(w->m, shapes, make_shape(w->m, &p.shape, &w->needs->kit));
    }
    const Fault *bad = make_parts(w, &over, &shapes, NULL, mats, all.n, &more);
    if (bad) return bad;
    for (size_t i = 0; i < more.n; i++) PUSH(w->m, all, more.p[i]);
    // What is sculpted is one smooth skin, and too many points to look for anything else on.
    for (size_t i = 0; i < all.n; i++) if (net_marked(all.p[i]) && faces_of(all.p[i]) > 60000) PUSH(w->m, smooth, all.p[i]); else PUSH(w->m, rest, all.p[i]);
    *out = (Mesh){0};
    if (rest.n) {
        Mem once;
        mem_open(&once);
        const Mesh one = join(&once, &rest);
        *out = finish_last(fine, w->name, &one, &once, &(Done){.collide = COLLIDE_NO, .sharp = sharp}, NULL, 0, w->t->hollows, w->threads).mesh;
    }
    if (!smooth.n) ways = NULL;
    if (ways) {
        // No paint asks for these of what it is baked from, and every triangle of the skins would have them too, as nothing.
        static const char *const UNASKED[] = {"normal", "wear", "rand", "color", "strip", "uv"};
        const Layer *n = mesh_layer(out, "normal");
        if (n) ways->corner = n->data.v3;
        bare_of(out, UNASKED, mesh_layer(out, SEWN_LAYER) || prints(t) ? 5 : 6);
    }
    for (size_t i = 0; i < smooth.n; i++) {
        Mem own;
        mem_open(&own);
        Net n = net_bare(&own, smooth.p[i]);
        Around a = net_round(&own, &n);
        const V3s skin = net_normals(&own, &n, &a, w->threads);
        Mesh one = *smooth.p[i];
        one.layers = (Layers){0};                       // the values stay the part's, the list is its own
        for (size_t k = 0; k < smooth.p[i]->layers.n; k++) PUSH(&own, one.layers, smooth.p[i]->layers.p[k]);
        if (ways) for (size_t v = 0; v < skin.n; v++) PUSH(fine, ways->point, skin.p[v]);
        else {
            Data d = {.kind = OF_V3};
            d.v3 = (V3s){0};
            SIZED(&own, d.v3, one.corners.n);
            for (size_t c = 0; c < d.v3.n; c++) d.v3.p[c] = AT(skin, one.corners.p[c]);
            if (!mesh_set(&own, &one, "normal", BY_CORNER, &d)) give_up("a way for each corner that is not");
        }
        mesh_add(fine, out, &one);
        mem_close(&own);
    }
    return NULL;
}

Why make_high(MakeTool *t, Mem *m, MakeNeeds *needs, const char *name, const RTexture *tex, const Words *mats, double sharp, Mesh *out, Words *names, RSpan *at) {
    const Making w = {.t = t, .m = m, .raw = m, .parts = m, .by = &needs->by, .needs = needs, .threads = needs->by.threads, .name = name, .dress = name, .mats = *mats}; const MeshRefs none = {0};
    const Fault *bad = detailed(&w, m, &none, tex, sharp, out, names, NULL);
    if (bad) *at = bad->at;
    return bad ? bad->why : NULL;
}

// ---- files
static void file(Mem *m, MakeFiles *out, const char *name, Bytes b) { MakeFile f = {name, b}; PUSH(m, *out, f); }
/// Pictures beside a model go by the name of its material; two models may share them, if they are the same.
static Why pictures(const Making *w, Mem *m, const Maps *of, MakeFiles *out) {
    for (size_t i = 0; i < 1 + of->others.n; i++) {
        const Maps *x = i ? &of->others.p[i - 1] : of;
        if (x->out == OUT_GLB) continue;
        SheetFiles l = sheet_beside(m, x, false, grain_file, w->threads);
        for (size_t k = 0; k < l.n; k++) file(m, out, make_say(m, "T_%s_%s", sheet_bare(x->material), l.p[k].end), l.p[k].b);
    }
    return NULL;
}
static RStuffs leafless(Mem *m, const RStuffs *of) { RStuffs o = {0}; for (size_t i = 0; i < of->n; i++) { RStuff s = of->p[i]; s.leaf = (RLeafageOpt){0}; s.combed = NULL; PUSH(m, o, s); } return o; }

// ---- farther away
typedef struct { const Making *w; const MeshRefs *parts; const Flags *grown; uint8_t level; double share; Mesh **out; Faults *wrong; } Fars;
static void far_some(void *of, size_t from, size_t to) {
    Fars *f = of;
    for (size_t i = from; i < to; i++) {
        const RPart *p = &AT(f->w->a->parts, i);
        const Mesh *near = AT(*f->parts, i);
        Shape far;
        Why why;
        if (AT(*f->grown, i) && model_at_level(f->w->m, &AT(f->w->shapes, i), f->level, &far)) why = part_mesh(f->w, &far, p, i, &f->w->mats, &f->out[i]);
        else {
            Mesh one;
            size_t n = place((double)faces_of(near) * f->share);
            bool fair;
            why = solid_sparser(f->w->m, near, n > 4 ? n : 4, solid_thin_far, NULL, (Ids){0}, &fair, &one);
            if (!why) f->out[i] = NEW(f->w->m, Mesh, one);
        }
        AT(*f->wrong, i) = (Fault){why, f->w->a->span};
    }
}
/// A painted asset with combed hair on it: the rest is thinned and keeps its pictures, the hair is combed anew with less of it, on its own.
static Why far_combed(const Making *w, const Finished *f, const Done *as, const Words *mats, uint8_t level, double much, Mesh *out) {
    const Layer *l = mesh_layer(&f->mesh, "part");
    const Ids *of = l && l->data.kind == OF_U32 && l->by == BY_FACE ? &l->data.u32 : NULL;
    Flags keep = {0};
    MeshRefs hair = {0};
    SIZED(w->m, keep, faces_of(&f->mesh));
    for (size_t i = 0; i < keep.n; i++) keep.p[i] = !of || AT(*of, i) >= w->a->parts.n || !recipe_combed(&AT(w->a->parts, AT(*of, i)).shape);
    Mesh rest = mesh_keep(w->m, &f->mesh, keep), low = {0};
    const size_t n = place((double)faces_of(&rest) * much);
    Why why = faces_of(&rest) ? solid_fewer_far(w->m, &rest, n > 4 ? n : 4, &low) : NULL;
    for (size_t i = 0; i < w->a->parts.n && !why; i++) {
        const RPart *p = &AT(w->a->parts, i);
        Shape far;
        Mesh *one;
        if (!recipe_combed(&p->shape) || !model_at_level(w->m, &AT(w->shapes, i), level, &far)) continue;
        why = part_mesh(w, &far, p, i, &w->mats, &one);
        if (!why) PUSH(w->m, hair, one);
    }
    if (why || !hair.n) { *out = low; return why; }
    Mesh one = join(w->m, &hair);
    Done d = *as;
    d.collide = COLLIDE_NO;
    one = finish_asset(w->m, w->name, &one, &d, NULL, 0, w->t->hollows, w->threads).mesh;
    // Its material by name: painting may have put the asset's in another order.
    Layer *slots = mesh_layer(&one, "mat");
    for (size_t i = 0; slots && slots->data.kind == OF_U32 && i < slots->data.u32.n; i++) {
        uint32_t *s = &AT(slots->data.u32, i);
        for (size_t k = 0; k < mats->n; k++) if (!strcmp(AT(*mats, k), AT(w->mats, *s))) { *s = (uint32_t)k; break; }
    }
    if (faces_of(&low)) { mesh_add(w->m, &low, &one); *out = low; } else *out = one;
    return NULL;
}
static Why lods(const Making *w, Mem *m, const MeshRefs *parts, const Finish *done, const Finished *f, const Words *mats, bool painted, const RStuffs *worn, MakeFiles *out) {
    static const double LEVEL[3] = {0.4, 0.15, 0.045};
    size_t faces = faces_of(&f->mesh), last = faces, made_ = 0;
    bool is_auto = done->lods.n == 1 && done->lods.p[0] == 0., any = false;
    Flags grown = {0};
    Reals levels = {0};
    Shape far;
    // What its material moves has its pictures by the piece: each version of it is made anew and wears them, marks and all.
    bool moved = false;
    for (size_t i = 0; i < worn->n; i++) moved |= worn->p[i].swims != NULL;
    for (size_t i = 0; i < w->shapes.n; i++) { bool g = (!painted || moved) && !w->a->stage && model_at_level(w->m, &w->shapes.p[i], 1, &far); any |= g; PUSH(w->m, grown, g); }
    if (!is_auto) levels = done->lods;
    else if (any) { for (int k = 0; k < 3; k++) if (LEVEL[k] * (double)faces >= 40.) PUSH(w->m, levels, LEVEL[k]); }
    else { double s[4]; size_t n = order_chain(faces, s); for (size_t k = 0; k < n; k++) PUSH(w->m, levels, SPOT(s, k)); }
    RStuffs plain = leafless(w->m, worn);
    bool combs = false;
    for (size_t i = 0; i < w->a->parts.n && painted && !moved && !w->a->stage; i++) combs |= recipe_combed(&w->a->parts.p[i].shape) != NULL;
    for (size_t i = 0; i < levels.n; i++) {
        double much = levels.p[i];
        Mesh mesh;
        // Each is made in a room of its own: of a tree that is as much as the tree.
        Mem step;
        mem_open(&step);
        Making in = *w;
        in.m = in.raw = in.parts = &step;
        if (any) {
            size_t level = i;
            if (!is_auto) for (level = 0; level < 2 && !(much >= LEVEL[level] * 0.7);) level++;
            MeshRefs l = {0};
            LIST(Mesh *, Made);
            Made made = {0};
            Faults wrong = {0};
            SIZED(&step, made, w->shapes.n);
            FILL(made, NULL);
            SIZED(&step, wrong, w->shapes.n);
            Fars job = {&in, parts, &grown, (uint8_t)(level + 1), much, made.p, &wrong};
            share(made.n, 1, w->threads, far_some, &job);
            if (first(&wrong)) { const Why bad = make_say(w->m, "%s", first(&wrong)->why); mem_close(&step); return bad; }
            for (size_t k = 0; k < made.n; k++) PUSH(&step, l, made.p[k]);
            Mesh one = join(&step, &l);
            Done d = done->as;
            d.collide = COLLIDE_NO;
            mesh = finish_asset(&step, w->name, &one, &d, NULL, 0, w->t->hollows, w->threads).mesh;
        } else if (combs) {
            Why why = far_combed(w, f, &done->as, mats, (uint8_t)(i < 3 ? i + 1 : 3), much, &mesh);
            if (why) { mem_close(&step); return why; }
        } else {
            size_t n = place((double)faces * much);
            bool fair;
            const Ids kind = make_kinds(w->m, w->a, &f->mesh);
            Why why = solid_sparser(&step, &f->mesh, n > 4 ? n : 4, solid_thin_far, NULL, kind, &fair, &mesh);
            if (why) { why = make_say(w->m, "%s", why); mem_close(&step); return why; }
            // Its number is the tool's own: one that cannot be had without breaking it is none.
            if (is_auto && !solid_sound(&step, &f->mesh, n > 4 ? n : 4, last * 4 / 5, solid_thin_far, NULL, kind, w->threads, &mesh)) { mem_close(&step); continue; }
        }
        // The same of what was grown or combed anew, which `solid_sound` has not seen: a tuft whose farthest one is a single flower is thinned
        // by its triangles instead, and what cannot be had so few has one version less.
        if (is_auto && (any || combs) && make_lost_much(&step, w->a, &f->mesh, &mesh, w->threads)) {
            bool fair;
            const size_t n = place((double)faces * much);
            const Why why = any ? solid_sparser(&step, &f->mesh, n > 4 ? n : 4, solid_thin_far, NULL, make_kinds(w->m, w->a, &f->mesh), &fair, &mesh) : NULL;
            if (!any || why || make_lost_much(&step, w->a, &f->mesh, &mesh, w->threads)) { mem_close(&step); continue; }
        }
        if (painted && !moved) make_untinted(&step, &mesh, mats, worn);
        // One that saves next to nothing is one more file to load.
        if (is_auto && last * 4 < faces_of(&mesh) * 5) { mem_close(&step); continue; }
        last = faces_of(&mesh);
        // The nearest one's pictures serve them all: only their material's name is here.
        Why why = NULL;
        Bytes b = make_glb(m, w->name, &mesh, *mats, NULL, NULL, &plain, NULL, &why);
        mem_close(&step);
        if (why) return why;
        file(m, out, make_say(m, "%s_LOD%zu.glb", w->name, ++made_), b);
    }
    return NULL;
}

/// Those of a look were made with it.
static Why looked_far(const Making *w, Mem *m, const MakeLooked *l, const Finish *done, MakeFiles *out) {
    if (!done->lods.n) return NULL;
    for (size_t i = 0; i < l->far.n; i++) {
        const MakeFar *f = &l->far.p[i];
        const RStuffs plain = leafless(w->m, &f->worn);
        Why why = NULL;
        const Bytes b = make_glb(m, w->name, &f->mesh, f->mats, NULL, NULL, &plain, NULL, &why);
        if (why) return why;
        file(m, out, make_say(m, "%s_LOD%zu.glb", w->name, i + 1), b);
    }
    return NULL;
}

// ---- broken
typedef struct { const Making *w; Mem *m; const Meshes *pieces; const V3s *middles; const Words *mats; Done done; bool painted; const Maps *maps; const RStuffs *worn; MakeFile *out; Faults *wrong; } Pieces;
/// Whether the one hull round it is solid where it is open and as large as a body: what an export refuses (check/check.c, "collision").
static bool filled(const Finished *f, unsigned threads) {
    if (f->collision.n != 1) return false;
    const Report h = mesh_report(&f->collision.p[0], threads);
    const V3 e = sub(h.hi, h.lo);
    if (!(e.c[0] >= .7f && e.c[1] >= .7f && e.c[2] >= 1.8f)) return false;
    const Report r = mesh_report(&f->mesh, threads);
    return r.closed && h.volume > 0. && r.volume < .3 * h.volume;
}
static void piece_some(void *of, size_t from, size_t to) {
    Pieces *p = of;
    for (size_t i = from; i < to; i++) {
        const char *name = make_say(p->m, "%s_S%02zu", p->w->name, i);
        Finished f = finish_asset(p->w->m, name, &AT(*p->pieces, i), &p->done, NULL, 0, p->w->t->hollows, p->w->threads);
        // Nobody can say another collision for a piece: half a room gets some hulls, not one that shuts it.
        if (filled(&f, p->w->threads)) { Done d = p->done; d.collide = COLLIDE_CONVEX; d.pieces = 8; f = finish_asset(p->w->m, name, &AT(*p->pieces, i), &d, NULL, 0, p->w->t->hollows, p->w->threads); }
        if (p->painted) make_untinted(p->w->m, &f.mesh, p->mats, p->worn);
        if (p->w->built) { AT(p->w->built->pieces, i) = (MakePiece){f.mesh, *p->mats, AT(*p->middles, i)}; continue; }
        Why why = NULL;
        p->out[i] = (MakeFile){make_say(p->m, "%s.glb", name), {0}};
        p->out[i].b = make_glb(p->m, name, &f.mesh, *p->mats, &f.collision, p->maps, p->worn, NULL, &why);
        AT(*p->wrong, i) = (Fault){why, p->w->a->span};
    }
}
/// A part with holes, its holes closed: what a hand does not see of a plank, its back or its foot, is often left open, and only a body that
/// is closed can be broken. As it was where that does not close it, for crack_pieces to say why.
static const Mesh *shut(Mem *m, const Mesh *part, unsigned threads) {
    const Report was = mesh_report(part, threads);
    if (!was.leaks || !was.open) return part;
    static const char *const OF[] = {"mat", "part"};
    const Layer *l[2]; uint32_t one[2] = {0};
    for (int k = 0; k < 2; k++) {
        l[k] = mesh_layer(part, OF[k]);
        if (!l[k]) continue;
        if (l[k]->data.kind != OF_U32 || !l[k]->data.u32.n) return part;
        one[k] = AT(l[k]->data.u32, 0);
        if (l[k]->data.u32.n != faces_of(part)) return part;
        for (size_t f = 0; f < l[k]->data.u32.n; f++) if (AT(l[k]->data.u32, f) != one[k]) return part;
    }
    Mesh out;
    if (order_mend(m, part, &(Mend){1e-5, 0., true}, threads, &out)) return part;
    const Report now = mesh_report(&out, threads);
    if (now.leaks && now.open) return part;
    for (int k = 0; k < 2; k++) if (l[k]) {
        Data d = {.kind = OF_U32};
        for (size_t f = 0; f < faces_of(&out); f++) PUSH(m, d.u32, one[k]);
        if (!mesh_set(m, &out, OF[k], BY_FACE, &d)) give_up("a layer of another length");
    }
    return NEW(m, Mesh, out);
}
static Why shattered(const Making *w, Mem *m, const MeshRefs *was, const Finish *done, const Finished *f, const Words *finished, bool painted, const Maps *maps, const RStuffs *worn, MakeFiles *out) {
    const RShatter *s = done->shatter;
    MeshRefs parts = {0};
    Words mats = words(w->m, painted ? finished : &w->mats);
    if (painted) {
        // A painted asset is broken as it was laid out, so its pieces wear the same pictures.
        const Layer *l = mesh_layer(&f->mesh, "part");
        const Ids *of = l && l->data.kind == OF_U32 ? &l->data.u32 : NULL;
        uint32_t last = 0;
        for (size_t i = 0; of && i < of->n; i++) if (of->p[i] > last) last = of->p[i];
        for (uint32_t p = 0; p <= last; p++) {
            Flags keep = {0};
            SIZED(w->m, keep, faces_of(&f->mesh));
            for (size_t i = 0; i < keep.n; i++) keep.p[i] = (of ? AT(*of, i) : 0) == p;
            Mesh one = mesh_keep(w->m, &f->mesh, keep);
            if (faces_of(&one)) PUSH(w->m, parts, NEW(w->m, Mesh, one));
        }
    } else for (size_t i = 0; i < was->n; i++) PUSH(w->m, parts, was->p[i]);
    for (size_t i = 0; i < parts.n; i++) AT(parts, i) = shut(w->m, AT(parts, i), w->threads);
    slot_for(w->m, &mats, s->mat);
    Meshes pieces = {0};
    V3s middles = {0};
    Crack how = {.of = CRACK_ANY, .n = s->n, .seed = s->seed, .along = s->along, .hit = s->at.is ? &s->at.v : NULL, .size = s->size};
    if (s->of.is && !crack_stuff(s->of.v.p, s->of.v.n, &how.of)) return "shatter(of=) knows no such stuff";
    Why why = crack_pieces(w->m, parts.p, parts.n, &how, slot_of(&mats, s->mat), w->threads, &pieces, &middles);
    if (why) return why;
    MakeFiles all = {0};
    Faults wrong = {0};
    SIZED(m, all, pieces.n);
    SIZED(w->m, wrong, pieces.n);
    FILL(wrong, ((Fault){0}));
    Done d = done->as;
    d.collide = COLLIDE_HULL;
    if (w->a->look && (recipe_is(w->a->look->kind, "lowpoly") || recipe_is(w->a->look->kind, "voxel") || recipe_is(w->a->look->kind, "paper"))) d.sharp = 1.;
    if (w->built) SIZED(w->m, w->built->pieces, pieces.n);
    Pieces job = {w, m, &pieces, &middles, &mats, d, painted, painted && w->t->alone ? maps : NULL, worn, all.p, &wrong};
    share(pieces.n, 1, w->threads, piece_some, &job);
    if (first(&wrong)) return first(&wrong)->why;
    for (size_t i = 0; i < all.n && !w->built; i++) PUSH(m, *out, all.p[i]);
    return NULL;
}

// ---- all of it
/// The parts as one, finished; what they were joined to on the way does not outlast it.
static Finished joined(const Making *w, const MeshRefs *parts, const Done *done, const HullBox *hulls, size_t n) {
    Mem once;
    mem_open(&once);
    const Mesh one = join(&once, parts);
    return finish_last(w->m, w->name, &one, &once, done, hulls, n, w->t->hollows, w->threads);
}
/// `gone`: nothing is made of the parts once they are painted from, so they go before the paint, which takes much room itself.
static bool painted_mesh(const Making *w, Mem *m, bool gone, const MeshRefs *parts, const MeshRefs *whole, bool baked, const Finish *done, const HullBox *hulls, size_t n, Finished *f, Words *mats, Maps *maps, Fault *bad) {
    const RTexture *t = w->a->texture;
    MeshRefs low = *parts;
    // What the game gets, and what its pictures are baked from when that is more.
    if (t->light) {
        RAssetRecipe light;
        Shapes shapes = {0};
        MeshRefs made = {0};
        mats_lighter(w->m, w->a, &light);
        static const RShape BOX = {.is = R_SHAPE_BOX, .box = {.size = {{1., 1., 1.}}, .seg = 1}};
        for (size_t i = 0; i < light.parts.n; i++) { if (whole->p[i]) light.parts.p[i].shape = BOX; PUSH(w->m, shapes, make_shape(w->m, &light.parts.p[i].shape, &w->needs->kit)); }
        const Fault *wrong = make_parts(w, &light.parts, &shapes, NULL, &w->mats, 0, &made);
        if (wrong) { *bad = (Fault){wrong->why, w->a->span}; return false; }
        for (size_t i = 0; i < made.n; i++) if (whole->p[i]) made.p[i] = parts->p[i];
        low = made;
    }
    *f = joined(w, &low, &done->as, hulls, n);
    SheetHigh high = {.own = (uint32_t)parts->n};
    Mesh fine_;
    Mem fine;                               // of that alone
    mem_open(&fine);
    bool is_high = t->light || t->high.n || baked;
    if (is_high) {
        MeshRefs all = {0};
        for (size_t i = 0; i < parts->n; i++) PUSH(w->m, all, whole->p[i] ? whole->p[i] : parts->p[i]);
        const Fault *wrong = detailed(w, &fine, &all, t, done->as.sharp, &fine_, &high.names, &high.ways);
        if (wrong) { *bad = *wrong; mem_close(&fine); return false; }
        high.mesh = &fine_;
    }
    mem_close(w->raw);
    mem_open(w->raw);
    if (gone) { mem_close(w->parts); mem_open(w->parts); }
    Sheet s = make_sheet(w->m, t, &w->needs->kit);
    if (s.is_auto && baked) s = sheet_sized(&s, &f->mesh);
    SheetWith with = {.stuffs = &w->needs->stuffs, .kept = w->t->kept, .threads = w->threads, .texels = w->needs->texels};
    // What painting takes: its sets one at a time where all at once would be too much, and after another call's where both would.
    size_t all = (size_t)s.size * s.size, one_ = all;
    for (size_t i = 0; i < t->sets.n; i++) { size_t px = (size_t)t->sets.p[i].size * t->sets.p[i].size; all += px; if (px > one_) one_ = px; }
    enum { PIXEL = 80, LARGE = 1 << 30 };
    size_t takes = (is_high || all * PIXEL > LARGE ? one_ : all) * PIXEL;
    make_turn(&w->t->turns, w->by, takes, make_left, 90.);
    // Paint puts layers of its own on, in its own memory: so the list of them is that memory's too.
    Layers own = {0};
    for (size_t i = 0; i < f->mesh.layers.n; i++) PUSH(m, own, f->mesh.layers.p[i]);
    f->mesh.layers = own;
    const char *no = w->needs->texels ? NULL : own_refused(m, &s, *mats, &f->mesh, w->threads);
    if (no) { *bad = (Fault){no, t->span}; mem_close(&fine); return false; }
    const char *why = sheet_apply(m, w->dress, &f->mesh, mats, is_high ? &high : NULL, (SheetPaint){.t = &s}, done->as.ao > 0. ? done->as.ao : 0.1, &with, maps);
    make_turn_over(&w->t->turns, w->by, takes);
    mem_close(&fine);
    if (why) { *bad = (Fault){why, t->span}; return false; }
    return true;
}

/// Sculpted parts thinned for the game, and as they were made; a thread each.
typedef struct { const Making *w; const Fines *fine; Ids counts; bool has_tris; MeshRefs parts, whole; Faults *wrong; } Thinning;
static void thin_some(void *of, size_t from, size_t to) {
    static const char *const INNER[] = {"inner"}, *const LAID[] = {"uv", "wear", "rand"};
    Thinning *q = of;
    const Making *w = q->w;
    for (size_t i = from; i < to; i++) {
        if (!AT(*q->fine, i).is) continue;
        const RPart *p = &AT(w->a->parts, i);
        const Fine *one = &AT(*q->fine, i);
        // As it was made, in its own place and nobody else's: it is moved to where it lies in the asset, and not copied for it.
        Mesh own = *AT(q->parts, i);
        Mem led;
        mem_open(&led);
        // A model from outside may have few faces, or many small ones with a box's few beside them: what is within its number stays as it is, and
        // the rest is thinned and painted well only when all of them are small. One of flat sides (few faces, and long ones) keeps its edges.
        RTexts files = {0};
        recipe_adopted(&led, &p->shape, &files);
        Box3 box;
        Mesh flat = {0};
        const size_t had = faces_of(&own);
        const bool few = files.n && !one->rows && !p->inside.is && faces_of(&own) <= AT(q->counts, i);
        if (files.n && !few && !p->inside.is && mesh_box(&own, &box)) {
            Net even = net_of(&led, &own, w->threads);
            net_split(&led, &even, net_split_fits(&even, len(sub(box.hi, box.lo)) / 150.f), w->threads);
            if (!one->rows && had <= 5000 && even.tris.n > had * 3 && solid_fewer(&led, &own, AT(q->counts, i), 0.f, &flat)) flat = (Mesh){0};
            own = net_mesh(&led, &even);
            Floats inner = {0};
            SIZED(&led, inner, faces_of(&own));
            FILL(inner, 0.f);
            const Data laid = {.kind = OF_F32, .f32 = inner};
            (void)mesh_set(&led, &own, "inner", BY_FACE, &laid);
        }
        Layers list = {0};                  // grown by what grows it here
        for (size_t k = 0; k < own.layers.n; k++) PUSH(&led, list, own.layers.p[k]);
        own.layers = list;
        // Which faces a cut made matters only where they are of another stuff.
        if (!p->inside.is) bare_of(&own, INNER, 1);
        Mesh low;
        const uint32_t want[3] = {AT(q->counts, i), one->asked || q->has_tris, p->inside.is};
        const ShelfKey key = shelf_key_with(&one->key, want, sizeof want);
        double began = make_now();
        if (few) low = mesh_copy(&led, &own);
        else if (faces_of(&flat)) low = flat;
        else if (!one->named || !make_fine_had(&led, &w->t->shelf, &key, &low)) {
            if (one->rows) {
                // Of this step's own memory, as all it gets put on is: in the asset's its layers would point at what goes with the step.
                const Why why = w->by->rows(&led, &own, one->rows, &one->since, want[0], w->threads, &low);
                if (why) { AT(*q->wrong, i) = (Fault){make_say(w->m, "%s", why), p->span}; mem_close(&led); continue; }
            } else low = net_thin(&led, &own, want[0], want[1], w->threads);
            if (one->named && (make_now() - began) * 1e3 >= w->t->shelf.worth) make_fine_keep(&w->t->shelf, &key, &low);
        }
        if (files.n && !few) (void)adopt_hollows(&led, &low, w->threads);
        placed(w, &led, &low, p, i, &w->mats);
        placed(w, &led, &own, p, i, &w->mats);
        bare_of(&own, LAID, 3);
        AT(q->parts, i) = NEW(w->m, Mesh, low);
        AT(q->whole, i) = NEW(w->m, Mesh, own);
        const MemRoot whole_[] = {MEM_ROOT(own)};
        mem_part(w->raw, &led, whole_, 1);
        MEM_KEEP(w->parts, &led, MEM_ROOT(low));
    }
}
static Fault made_of(const Making *w, Mem *m, MakeFiles *out) {
    const RAssetRecipe *a = w->a;
    Finish done = finish_of(a->done);
    RStuffs worn = stuff_worn(w->m, make_dressed_as(a), a->texture, &a->stuffs);
    if (a->stand) {
        // It has no parts: what it is comes of the others it stands for, laid out and painted (c/far).
        Finished f = {0};
        Maps maps = {0};
        Words mats = {0};
        Why why = w->t->stand ? w->t->stand(w->needs, m, a, &f.mesh, &mats, &maps, &worn) : "what stands for others far away is not made here";
        if (why) return (Fault){why, a->span};
        if (a->stand->within) maps.out = OUT_GLB;
        if (w->t->seen) w->t->seen(w->t->seen_of, &f.mesh, a);
        if (w->built) { *w->built = (MakeBuilt){.mesh = f.mesh, .mats = mats, .painted = true, .maps = maps, .worn = worn}; return (Fault){NULL, a->span}; }
        const Bytes b = make_glb(m, w->name, &f.mesh, mats, &f.collision, &maps, &worn, &a->sockets, &why);
        if (!why) { file(m, out, make_say(m, "%s.glb", w->name), b); why = pictures(w, m, &maps, out); }
        return (Fault){why, a->span};
    }
    Fines fine = {0};
    bool sculpted = false;
    for (size_t i = 0; i < a->parts.n; i++) {
        Fine one = {0};
        one.is = sculpt_fine(w->m, &w->shapes.p[i], w->by, &one.of, &one.tris);
        // What a stone has by itself gives way to what done() says.
        one.asked = one.is && one.tris && (!done.has_tris || sculpt_said(&w->shapes.p[i]));
        one.rows = sculpt_rows(&w->shapes.p[i], &one.since);
        one.named = one.is && w->t->shelf.dir && make_fine_key(w->m, &a->parts.p[i].shape, w->reads, &one.key);
        sculpted |= one.is;
        PUSH(w->m, fine, one);
    }
    MeshRefs parts = {0}, whole = {0};
    const Fault *bad = make_parts(w, &a->parts, &w->shapes, &fine, &w->mats, 0, &parts);
    if (bad) return *bad;
    for (size_t i = 0; i < parts.n; i++) PUSH(w->m, whole, NULL);
    // A file that was thickened, bevelled or cut has faces of four sides and more; all that is thinned and counted from here on is triangles.
    for (size_t i = 0; i < parts.n; i++) if (AT(fine, i).is && mesh_tris(parts.p[i]) != faces_of(parts.p[i])) parts.p[i] = NEW(w->m, Mesh, mesh_triangulate(w->m, parts.p[i]));
    // Sculpted parts as they were made, and thinned: the one is painted from, the other the game gets.
    if (sculpted) {
        Faults wrong = {0};
        SIZED(w->m, wrong, parts.n);
        FILL(wrong, ((Fault){0}));
        Thinning q = {w, &fine, shares(w, &parts, &fine, done.has_tris, done.tris), done.has_tris, parts, whole, &wrong};
        share(parts.n, 1, w->threads, thin_some, &q);
        const Fault *none = first(&wrong);
        if (none) return *none;
    }
    if (done.has_tris) evened(w, m, done.tris, done.as.sharp, &parts);
    make_wetted(w->m, a, parts.p, parts.n);
    LIST(HullBox, HullBoxes);
    HullBoxes hulls = {0};
    for (size_t i = 0; i < a->hulls.n; i++) PUSH(w->m, hulls, (HullBox){a->hulls.p[i].size, a->hulls.p[i].xf});
    Finished f;
    Maps maps = {0};
    Words mats = words(w->m, &w->mats);
    // Sparser versions of what sways, and pieces, are made of the parts themselves.
    bool gone = !done.shatter;
    for (size_t i = 0; i < worn.n; i++) gone &= !worn.p[i].swims;
    if (a->texture) { Fault wrong; if (!painted_mesh(w, m, gone, &parts, &whole, sculpted, &done, hulls.p, hulls.n, &f, &mats, &maps, &wrong)) return wrong; }
    else {
        mem_close(w->raw);
        mem_open(w->raw);
        f = joined(w, &parts, &done.as, hulls.p, hulls.n);
    }
    if (a->stage) {
        Mesh one;
        const Why bad_ = make_staged(w->m, a, &f.mesh, &mats, w->threads, &done.as.sharp, &one);
        if (bad_) return (Fault){bad_, a->span};
        f = finish_asset(w->m, w->name, &one, &done.as, NULL, 0, w->t->hollows, w->threads);
        if (a->texture) make_untinted(w->m, &f.mesh, &mats, &worn);
    }
    if (a->texture) make_sized_put(&w->t->shelf, a, w->reads);
    if (w->t->seen) w->t->seen(w->t->seen_of, &f.mesh, a);
    Why why = NULL;
    bool painted = a->texture != NULL;
    MakeLooked look = {0};
    if (a->look) {
        why = make_guised(m, a, w->name, &f.mesh, &mats, painted ? &maps : NULL, &worn, w->threads, &look);
        if (why) return (Fault){why, a->span};
        f.mesh = look.mesh; mats = look.mats; worn = look.worn; maps = look.maps; painted = look.painted;
    }
    if (w->built) {
        *w->built = (MakeBuilt){.mesh = f.mesh, .mats = mats, .painted = painted, .maps = maps, .worn = worn};
        if (a->look) f.mesh = look.bare;
        if (done.shatter) why = shattered(w, m, &parts, &done, &f, &mats, painted, &maps, &worn, out);
        return (Fault){why, a->span};
    }
    Bytes b = make_glb(m, w->name, &f.mesh, mats, &f.collision, painted ? &maps : NULL, &worn, &a->sockets, &why);
    if (!why) { file(m, out, make_say(m, "%s.glb", w->name), b); why = a->look ? looked_far(w, m, &look, &done, out) : lods(w, m, &parts, &done, &f, &mats, painted, &worn, out); }
    if (!why && painted) why = pictures(w, m, &maps, out);
    if (a->look) f.mesh = look.bare;
    if (!why && done.shatter) why = shattered(w, m, &parts, &done, &f, &mats, painted, &maps, &worn, out);
    return (Fault){why, a->span};
}
static Fault made(const Making *w, Mem *m, MakeFiles *out) {
    Mem raw, parts;
    mem_open(&raw);
    mem_open(&parts);
    Making own = *w;
    own.raw = &raw;
    own.parts = &parts;
    const Fault f = made_of(&own, m, out);
    mem_close(&raw);
    mem_close(&parts);
    return f;
}
static Making making(MakeTool *t, Mem *own, const RAssetRecipe *a, MakeNeeds *needs) {
    Making w = {.t = t, .m = own, .a = a, .reads = &needs->files, .by = &needs->by, .needs = needs, .threads = needs->by.threads};
    w.name = make_word(own, a->name);
    w.dress = make_word(own, make_dressed_as(a));
    for (size_t i = 0; i < a->parts.n; i++) {
        slot_for(own, &w.mats, a->parts.p[i].mat);
        if (a->parts.p[i].inside.is) slot_for(own, &w.mats, a->parts.p[i].inside.v);
        PUSH(own, w.shapes, make_shape(own, &a->parts.p[i].shape, &w.needs->kit));
    }
    return w;
}
Why make_asset(MakeTool *t, Mem *m, const RAssetRecipe *a, MakeNeeds *needs, MakeFiles *out, RSpan *at) {
    Mem own;
    mem_open(&own);
    Making w = making(t, &own, a, needs);
    MakeFiles files = {0};
    Fault f = made(&w, &own, &files);
    if (f.why) *at = f.at;
    MEM_KEEP(m, &own, MEM_ROOT(files), MEM_ROOT(f.why));
    for (size_t i = 0; i < files.n; i++) PUSH(m, *out, files.p[i]);
    return f.why;
}
Why make_built(MakeTool *t, Mem *m, const RAssetRecipe *a, MakeNeeds *needs, MakeBuilt *out, RSpan *at) {
    Mem own;
    mem_open(&own);
    Making w = making(t, &own, a, needs);
    MakeFiles none = {0};
    *out = (MakeBuilt){0};
    w.built = out;
    Fault f = made(&w, &own, &none);
    if (f.why) *at = f.at;
    MEM_KEEP(m, &own, MEM_ROOT(*out), MEM_ROOT(f.why));
    return f.why;
}
