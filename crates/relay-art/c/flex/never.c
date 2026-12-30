// What lies under clothes and is never seen, but for the moments it comes through them: cut away, as a wardrobe artist does. Skin well inside a
// garment is left out as it is put on; this looks at what was kept nearer its edges, and at one garment under another, in every clip and in the
// poses a body takes. What shows of its own right in any of them stays with a hand's width round it, and dress/mend.c holds the cloth off that.
#include "over/in.h"
#include "flex/flex.h"

Figure fig_with(Mem *m, const Figure *f, Flags keep);        // fig/body.h, whose words are too many here

enum { FREE = 4, AT_ONCE = 32, LOOKS_UP = 4 };               // of the 26 ways one looks out from a face at rest no more than FREE may be free
#define DEEP 0.04f                                           // what is further than this from all that ever shows of its layer goes
#define GLIMPSE 1.5e-4f                                      // what showed by less than this in all poses, square metres, was not seen
#define BURIED 0.10f                                         // further in than this from every end of what covers it a face is never to be seen
#define SPOT_ 0.0045f                                        // less of trousers than this, with cloth all round it, did not show under a coat
#define ASIDE 0.07f
#define UNDER 0.008f                                         // skin that came out of a shirt by less than this is in it all the same
#define STAYS 0.08f                                          // so far round what would be a scrap in the cloth nothing goes
#define HELD 0.11f                                           // what swings is held this far over the hips' joints, and hangs free below
#define ISLE 6e-4f                                           // a piece that stays with all round it gone, no larger than this, goes with the rest
static const float IN[2] = {0.07f, 0.12f};                   // the inside of a garment stays so far in from where one looks into it, further where it swings

typedef struct { bool own; size_t clip, frame; } PoseAt;     // own: one of the body's own bends, `frame` its number
LIST(PoseAt, PoseAts);
typedef struct { Bvh tree; bool is; } Tree;
LIST(Tree, Trees);
typedef struct { Floats came, shown; } Told;                 // by face, square metres
LIST(HoardKey, Keys);
typedef struct { uint32_t layer; V3 at; } Scrap;
LIST(Scrap, Scraps);
LIST(Scraps, ScrapsList);
typedef struct {
    const Figure *f; Clips clips; Poses bends; PoseAts poses; LookWorn w; Ids worn, over; float k, held; bool person;
    size_t n; Tris beside; Floats area; Flags under, shown, came, hand, gloved, out; LookSide from[LOOK_SIDES], low[LOOKS_UP];
    Trees edge, bare, seen, ends; Bvh cloth; Ids outer;
    Told *told; size_t first;
    const Figure *left; const LookWorn *less; Ids of; ScrapsList scraps;
    Hoard *hoard; HoardAsk ground, cut; Keys shapes, keys; Floats through;     // what the keys of a pose begin with, of all of it and of what is left; each morph's; each pose's, and how much came through in it
} Hiding;

static bool inner(const Hiding *h, size_t t) { uint32_t w = AT(h->worn, t); return w > 1 && w % 2 == 1; }
static bool keeps(const Hiding *h, uint32_t g) { for (size_t i = 0; i < h->f->keeps.n; i++) if (h->f->keeps.p[i] == g) return true; return false; }
static Tri3 resting(const Hiding *h, size_t t) { return tri_at(h->f->mesh.at, AT(h->w.tris, t)); }
static bool near_to(const Tree *t, V3 p, float far) { Near q; return t->is && bvh_nearest(&t->tree, p, far, &q); }
static bool shut(const Hiding *h, V3 p, V3 way) { return __builtin_popcount(over_free(&h->cloth, p, way, h->k)) <= FREE; }
static bool of_hand(const Hiding *h, size_t t) {
    for (int i = 0; i < 3; i++) {
        const Hang *g = &AT(h->f->skin, AT(h->w.tris, t).v[i]);
        float s = -0.f;
        for (int q = 0; q < HANGS; q++) if (AT(h->hand, g->c[q].bone)) s += g->c[q].by;
        if (!(s > 0.5f)) return false;
    }
    return true;
}
/// The ends of a cloth as lines to be near to.
static Tree ends_tree(Mem *m, V3s at, Tris own, float k) {
    Edges e = seem_ends(m, at, own, k, 1);
    Tri3s t = {0};
    SIZED(m, t, e.n);
    for (size_t i = 0; i < e.n; i++) t.p[i] = (Tri3){{AT(at, e.p[i].v[0]), AT(at, e.p[i].v[1]), AT(at, e.p[i].v[1])}};
    return (Tree){bvh_new(m, t, 1), e.n > 0};
}

/// What of `shown` is but spots goes over to what came through.
static void spots(Mem *m, const Hiding *h, Floats came, Floats shown) {
    Flags had = {0};
    Ids piece = {0};
    ZEROES(m, had, h->n);
    for (size_t t = 0; t < h->n; t++) {
        if (had.p[t] || shown.p[t] <= 0.f || !h->under.p[t]) continue;
        had.p[t] = 1;
        piece.n = 0;
        PUSH(m, piece, (uint32_t)t);
        bool open = false;
        float much = 0.f;
        for (size_t i = 0; i < piece.n; i++) {
            much += h->area.p[piece.p[i]];
            for (int e = 0; e < 3; e++) {
                uint32_t b = h->beside.p[piece.p[i]].v[e];
                if (b >= h->n || !(shown.p[b] > 0.f) || h->worn.p[b] != h->worn.p[t]) continue;
                if (!h->under.p[b]) open = true; else if (!had.p[b]) { had.p[b] = 1; PUSH(m, piece, b); }
            }
        }
        if (!open && much < SPOT_ * h->k * h->k) for (size_t i = 0; i < piece.n; i++) { came.p[piece.p[i]] += shown.p[piece.p[i]]; shown.p[piece.p[i]] = 0.f; }
    }
}
static bool faces(const Hiding *h, V3s at, size_t t, V3 way) { Tri3 p = tri_at(at, h->w.tris.p[t]); return dot(side_out(&p), way) < 0.f; }
static V3s posed_at(Mem *m, const Hiding *h, const Figure *f, PoseAt p) {
    if (p.own) return rig_posed(m, f, AT(h->bends, p.frame), (Floats){0}, 1);
    const Clip *c = &AT(h->clips, p.clip);
    return rig_posed(m, f, AT(c->frames, p.frame), morphs_at(c, p.frame), 1);
}
/// Where every point is in a pose hangs on this, on the points at rest and on their skin.
static HoardKey known_by(Mem *m, const Hiding *h, const HoardAsk *from, PoseAt p) {
    HoardAsk a = *from;
    const uint8_t own = p.own;
    HOARD_ONE(&a, own);
    flex_say_pose(m, &a, h->f, p.own ? AT(h->bends, p.frame) : AT(AT(h->clips, p.clip).frames, p.frame));
    const Floats much = p.own ? (Floats){0} : morphs_at(&h->clips.p[p.clip], p.frame);
    for (size_t i = 0; i < much.n && i < h->shapes.n; i++) if (much.p[i] != 0.f) { HOARD_ONE(&a, much.p[i]); HOARD_ONE(&a, h->shapes.p[i]); }
    return hoard_key(&a);
}
// What is seen of a pose: few different numbers, each so many points of a picture. So these are told once, those that most faces have first;
// then which faces have one, and which, in a byte but for the rare ones.
static int most_first(const void *a, const void *b) { const Keyed *x = a, *y = b; return x->key != y->key ? (x->key < y->key ? 1 : -1) : x->v < y->v ? -1 : x->v > y->v; }
static void told_put(Mem *m, Bytes *to, float through, const Told *t) {
    const Floats *all[2] = {&t->came, &t->shown};
    Book is = book_of(m, 1024);
    Floats some = {0}, first = {0};
    Keyeds many = {0};                                       // how many faces have each of `some`
    Ids which[2] = {{0}, {0}}, rank_ = {0};
    Bytes on[2] = {{0}, {0}};
    for (int k = 0; k < 2; k++) {
        ZEROES(m, on[k], all[k]->n / 8 + 1);
        for (size_t i = 0; i < all[k]->n; i++) {
            const float x = all[k]->p[i];
            if (x == 0.f) continue;
            uint32_t *at = book_at(&is, (uint32_t)rank(x));
            if (*at == NO_POINT) { *at = (uint32_t)some.n; PUSH(m, some, x); PUSH(m, many, ((Keyed){0, *at})); }
            AT(many, *at).key++;
            on[k].p[i / 8] |= (uint8_t)(1u << i % 8);
            PUSH(m, which[k], *at);
        }
    }
    // More than a short number has room for: this one is looked at each time.
    if (some.n > UINT16_MAX) return;
    if (many.n) qsort(many.p, many.n, sizeof *many.p, most_first);
    SIZED(m, rank_, some.n);
    for (size_t i = 0; i < many.n; i++) { AT(rank_, many.p[i].v) = (uint32_t)i; PUSH(m, first, AT(some, many.p[i].v)); }
    SHELF_ONE(m, to, through);
    SHELF_LIST(m, to, first);
    for (int k = 0; k < 2; k++) {
        Bytes b = {0};
        for (size_t i = 0; i < which[k].n; i++) {
            const uint32_t r = AT(rank_, which[k].p[i]);
            if (r < 255) { PUSH(m, b, (uint8_t)r); continue; }
            PUSH(m, b, 255);
            PUSH(m, b, (uint8_t)r);
            PUSH(m, b, (uint8_t)(r >> 8));
        }
        SHELF_LIST(m, to, on[k]);
        SHELF_LIST(m, to, b);
    }
}
/// `came`, `shown`: lists as long as there are faces. false: it is not that, and what they hold is nothing.
bool flex_told_kept(Mem *m, ShelfRead r, float *through, Floats came, Floats shown) {
    const Floats all[2] = {came, shown};
    Floats some = {0};
    if (!SHELF_THAT(&r, *through) || !SHELF_NEXT(m, &r, some)) return false;
    for (int k = 0; k < 2; k++) {
        Bytes on = {0}, which = {0};
        if (!SHELF_NEXT(m, &r, on) || !SHELF_NEXT(m, &r, which) || on.n != all[k].n / 8 + 1) return false;
        size_t next = 0;
        for (size_t i = 0; i < all[k].n; i++) {
            all[k].p[i] = 0.f;
            if (!(on.p[i / 8] >> i % 8 & 1)) continue;
            if (next == which.n) return false;
            uint32_t x = which.p[next++];
            if (x == 255) {
                if (which.n - next < 2) return false;
                x = which.p[next] | (uint32_t)which.p[next + 1] << 8;
                next += 2;
            }
            if (x >= some.n) return false;
            all[k].p[i] = some.p[x];
        }
        if (next != which.n) return false;
    }
    return !r.n;
}
static void see_some(void *of, size_t from, size_t to) {
    Hiding *h = of;
    for (size_t i = from; i < to; i++) {
        Mem mem, *m = &mem;
        mem_open(m);
        Floats came = h->told[i].came, shown = h->told[i].shown, own = {0};
        float *through = &AT(h->through, h->first + i);
        HoardKey *key = NULL;
        if (h->hoard) {
            ShelfRead there;
            key = &AT(h->keys, h->first + i);
            *key = known_by(m, h, &h->ground, AT(h->poses, h->first + i));
            if (hoard_had(h->hoard, key, &there) && flex_told_kept(m, there, through, came, shown)) { mem_close(m); continue; }
        }
        PokeBare bare = poke_begun(m, h->f, &h->w);
        FILL(came, 0.f);
        FILL(shown, 0.f);
        SIZED(m, own, h->n);
        V3s at = posed_at(m, h, h->f, AT(h->poses, h->first + i));
        for (size_t s = 0; s < LOOK_SIDES; s++) {
            LookSight got = seem_from(m, &h->w, at, &h->from[s], true);
            poke_side(&bare, &got);
            for (size_t q = 0; q < got.behind.n; q++) AT(came, got.behind.p[q].face) += got.behind.p[q].area;
            for (size_t p = 0; p < got.through.n; p++) { SeenFaces l = got.through.p[p].faces; for (size_t q = 0; q < l.n; q++) AT(came, l.p[q].face) += l.p[q].area; }
            // Of an inner side only what one looks at from within: its back is seen where it came through its own cloth.
            for (size_t q = 0; q < got.shown.n; q++) { SeenFace x = got.shown.p[q]; if (!inner(h, x.face) || faces(h, at, x.face, h->from[s].way)) AT(shown, x.face) += x.area; }
        }
        spots(m, h, came, shown);
        // Each look from below by itself: up a skirt one sees most of a leg, and what came out of it is no part of that.
        for (size_t s = 0; s < LOOKS_UP; s++) {
            FILL(own, 0.f);
            LookSight got = seem_from(m, &h->w, at, &h->low[s], false);
            for (size_t q = 0; q < got.shown.n; q++) {
                SeenFace x = got.shown.p[q];
                if ((inner(h, x.face) || seem_swings(&h->w, AT(h->over, x.face))) && faces(h, at, x.face, h->low[s].way)) AT(own, x.face) += x.area;
            }
            spots(m, h, came, own);
            for (size_t t = 0; t < h->n; t++) shown.p[t] += own.p[t];
        }
        *through = poke_much(&bare);
        if (key) { Bytes b = {0}; told_put(m, &b, *through, &h->told[i]); if (b.n) hoard_keep(h->hoard, key, &b); }
        mem_close(m);
    }
}

static void under_some(void *of, size_t from, size_t to) {
    Hiding *h = of;
    for (size_t t = from; t < to; t++) {
        const uint32_t g = h->over.p[t];
        const Tree *e = g < h->edge.n && h->edge.p[g].is ? &h->edge.p[g] : NULL;
        h->under.p[t] = 0;
        if (!h->person || !h->worn.p[t] || !g || inner(h, t) || !e) continue;
        const Tri3 p = resting(h, t);
        Near q;
        h->under.p[t] = !bvh_nearest(&e->tree, middle3(&p), ASIDE * h->k, &q);
    }
}
static bool goes(const Hiding *h, size_t t) {
    const float k = h->k;
    const uint32_t g = h->over.p[t], own_ = h->worn.p[t] / 2;
    const Tri3 p = resting(h, t);
    const V3 mid = middle3(&p), way = unit(side_out(&p));
    if (!g && inner(h, t)) {
        if (h->shown.p[t] || !h->person || keeps(h, own_)) return false;
        return !near_to(&AT(h->seen, own_), mid, DEEP * k) && !near_to(&AT(h->ends, own_), mid, IN[seem_swings(&h->w, own_)] * k) && shut(h, mid, way);
    }
    const bool hand = of_hand(h, t);
    if (g > 0 && h->person && !hand && !keeps(h, g)) {
        const Tree *e = &AT(h->ends, g);
        if ((!seem_swings(&h->w, g) || mid.c[2] > h->held) && e->is && !near_to(e, mid, BURIED * k) && shut(h, mid, inner(h, t) ? mul(way, -1.f) : way)) return true;
    }
    // Skin in a shirt under a vest is as deep in the shirt as ever where the vest ends: in an armpit it was kept by the vest's armhole, and
    // stood out through the sleeve beside it.
    if (g > 0 && h->worn.p[t] == 0 && h->person && !hand) {
        const V3 from = add(mid, mul(way, -UNDER * k));
        Hit hit;
        const uint32_t in = bvh_ray(&h->cloth, from, way, DEEP * k, &hit) ? AT(h->worn, AT(h->outer, hit.tri)) / 2 : 0;
        if (in > 0 && in != g && !seem_swings(&h->w, in) && !keeps(h, in) && AT(h->ends, in).is && !near_to(&h->ends.p[in], from, BURIED * k) && shut(h, from, way)) return true;
    }
    if (h->shown.p[t] || !g || (hand && !AT(h->gloved, g)) || keeps(h, g)) return false;
    if (!h->came.p[t] && near_to(&AT(h->bare, own_), mid, DEEP * k)) return false;
    return shut(h, mid, way);
}
static void goes_some(void *of, size_t from, size_t to) { Hiding *h = of; for (size_t t = from; t < to; t++) h->out.p[t] = goes(h, t); }

static V3 mid_of(const Figure *f, const Tris *tris, size_t t) {
    V3 s = v3(0.f, 0.f, 0.f);
    for (int k = 0; k < 3; k++) s = add(s, AT(f->mesh.at, AT(*tris, t).v[k]));
    return mul(s, 1.f / 3.f);
}
typedef struct { Hiding *h; Mem *m; } Scrapping;
/// Scraps as they lay in a hoard; false: they are not that.
bool flex_scraps_kept(Mem *m, ShelfRead r, Ids *layers, V3s *at) { return SHELF_NEXT(m, &r, *layers) && SHELF_NEXT(m, &r, *at) && !r.n && layers->n == at->n; }
static void scrap_some(void *of, size_t from, size_t to) {
    Scrapping *s = of;
    const Hiding *h = s->h;
    for (size_t i = from; i < to; i++) {
        const PoseAt p = h->poses.p[i];
        if (p.own) continue;
        Mem mem, *m = &mem;
        mem_open(m);
        // The very pose, by how all of it was seen in it, and what is left of it now.
        HoardKey key;
        if (h->hoard) {
            ShelfRead there;
            Ids layers;
            V3s places;
            HoardAsk a = h->cut;
            HOARD_ONE(&a, AT(h->keys, i));
            key = hoard_key(&a);
            if (hoard_had(h->hoard, &key, &there) && flex_scraps_kept(m, there, &layers, &places)) {
                for (size_t q = 0; q < layers.n; q++) PUSH(s->m, h->scraps.p[i], (Scrap){layers.p[q], places.p[q]});
                mem_close(m);
                continue;
            }
        }
        V3s at = posed_at(m, h, h->left, p);
        float now = poke_bare(m, h->left, h->less, h->from, LOOK_SIDES, at);
        if (!(now <= 0.f) && !(now <= AT(h->through, i))) {
            for (size_t q = 0; q < LOOK_SIDES; q++) {
                LookPatches l = seem_from(m, h->less, at, &h->from[q], false).through;
                for (size_t a = 0; a < l.n; a++) for (size_t b = 0; b < l.p[a].faces.n; b++) {
                    const uint32_t t = l.p[a].faces.p[b].face;
                    PUSH(s->m, h->scraps.p[i], (Scrap){AT(h->of, t) / 2, mid_of(h->left, &h->less->tris, t)});
                }
            }
        }
        if (h->hoard) {
            Ids layers = {0};
            V3s places = {0};
            Bytes b = {0};
            for (size_t q = 0; q < h->scraps.p[i].n; q++) { PUSH(m, layers, h->scraps.p[i].p[q].layer); PUSH(m, places, h->scraps.p[i].p[q].at); }
            SHELF_LIST(m, &b, layers);
            SHELF_LIST(m, &b, places);
            hoard_keep(h->hoard, &key, &b);
        }
        mem_close(m);
    }
}

/// The faces of one garment that are so, as a tree.
static Tree tree_where(Mem *m, const Hiding *h, uint32_t layer, bool inside) {
    Tri3s own = {0};
    for (size_t t = 0; t < h->n; t++) if (h->shown.p[t] && h->worn.p[t] / 2 == layer && (!inside || inner(h, t))) PUSH(m, own, resting(h, t));
    return (Tree){bvh_new(m, own, 1), own.n > 0};
}

Ids flex_never(Mem *keep, const Figure *f, Clips clips, unsigned threads, Hoard *hoard) {
    Ids none = {0};
    Mem mem, *m = &mem;
    mem_open(m);
    Hiding h = {.f = f, .clips = clips, .k = dress_size(m, f), .worn = dress_layer(&f->mesh, "worn"), .hoard = hoard};
    if (!seem_worn(m, f, &h.w, threads)) { mem_close(m); return none; }
    const float k = h.k;
    const size_t n = h.n = h.w.tris.n;
    h.over = h.w.under;
    Words named = moved_plains(m, f);
    h.person = moved_find(named, "upperarm_l") != NO_BONE && moved_find(named, "calf_l") != NO_BONE;
    for (size_t s = 0; s < LOOK_SIDES; s++) h.from[s] = seem_side(s);
    // The very ones that are asked for what comes through: what covers a crease in one of them alone stays.
    for (size_t c = 0; c < clips.n; c++) { Ats l = poke_stops(m, clips.p[c].frames.n); for (size_t i = 0; i < l.n; i++) PUSH(m, h.poses, (PoseAt){false, c, l.p[i]}); }
    // A body's own bends, for clips it is given later. What swings has no place of its own in them.
    if (h.person && !f->sways.n) h.bends = rig_poses(m, f, false);
    for (size_t i = 0; i < h.bends.n; i++) PUSH(m, h.poses, (PoseAt){true, 0, i});
    // One looks up into it as well, and up a skirt.
    for (size_t i = 0; i < LOOKS_UP; i++) {
        const float a = to_radians((float)i * 90.f + 45.f), b = to_radians(-42.f), s = sinf(a), c = cosf(a), u = sinf(b), v = cosf(b);
        const V3 way = v3(s * v, c * v, -u), right = unit(cross(way, v3(0.f, 0.f, 1.f)));
        h.low[i] = (LookSide){right, cross(right, way), way};
    }
    h.beside = seem_beside(m, &h.w);
    SIZED(m, h.area, n);
    for (size_t t = 0; t < n; t++) h.area.p[t] = len(face_way(&f->mesh, t));
    // By the edge of a coat its skirt need go aside but a little, and one sees there.
    uint32_t most_ = 0;
    for (size_t t = 0; t < n; t++) if (AT(h.worn, t) / 2 > most_) most_ = h.worn.p[t] / 2;
    const size_t layers = (size_t)most_ + 1;
    Tris *own = NULL;
    LIST(Tris, TrisList);
    TrisList outer = {0};                                    // the outer side of each garment
    ZEROES(m, outer, layers);
    own = outer.p;
    for (size_t t = 0; t < n; t++) if (h.worn.p[t] > 1 && h.worn.p[t] % 2 == 0) PUSH(m, own[h.worn.p[t] / 2], h.w.tris.p[t]);
    ZEROES(m, h.ends, layers);
    ZEROES(m, h.edge, layers);
    for (uint32_t g = 1; g < layers; g++) {
        h.ends.p[g] = ends_tree(m, f->mesh.at, own[g], k);
        if (h.person && seem_swings(&h.w, g)) h.edge.p[g] = (Tree){h.ends.p[g].tree, true};
    }
    SIZED(m, h.under, n);
    share(n, 256, threads, under_some, &h);

    SIZED(m, h.through, h.poses.n);
    SIZED(m, h.keys, h.poses.n);
    if (hoard) {
        HoardAsk a = hoard_ask("seen");
        HOARD_ONE(&a, h.person);
        HOARD_LIST(&a, f->mesh.at);
        hoard_skin(&a, f->skin, (Ids){0});
        flex_say_eye(&a, &h.w, f);
        HOARD_LIST(&a, h.under);
        HOARD_LIST(&a, h.area);
        HOARD_LIST(&a, h.beside);
        h.ground = a;
        for (size_t i = 0; i < f->morphs.n; i++) { a = hoard_ask("morph"); HOARD_LIST(&a, f->morphs.p[i].moves); PUSH(m, h.shapes, hoard_key(&a)); }
    }
    Told told[AT_ONCE] = {0}, all = {0};
    h.told = told;
    ZEROES(m, all.came, n);
    ZEROES(m, all.shown, n);
    for (size_t i = 0; i < AT_ONCE && i < h.poses.n; i++) { SIZED(m, told[i].came, n); SIZED(m, told[i].shown, n); }
    // In the order of the poses: sums do not depend on which of them was ready first.
    for (h.first = 0; h.first < h.poses.n; h.first += AT_ONCE) {
        const size_t many = h.poses.n - h.first < AT_ONCE ? h.poses.n - h.first : AT_ONCE;
        share(many, 1, threads, see_some, &h);
        for (size_t i = 0; i < many; i++) for (size_t t = 0; t < n; t++) { all.came.p[t] += told[i].came.p[t]; all.shown.p[t] += told[i].shown.p[t]; }
    }
    // What came through far more than it ever showed of its own right goes too: the inside of a sleeve seen down a collar for a moment.
    SIZED(m, h.came, n);
    SIZED(m, h.shown, n);
    for (size_t t = 0; t < n; t++) {
        const float came = all.came.p[t], shown = all.shown.p[t];
        h.came.p[t] = came > 0.f;
        h.shown.p[t] = shown > came * 0.25f && (came == 0.f || shown > GLIMPSE * k * k);
    }
    // With those round them: between two of the poses that were looked at a little more comes through.
    for (int i = 0; i < 2; i++) {
        Flags was = SAME_OF(m, h.came);
        for (size_t t = 0; t < n; t++) for (int e = 0; e < 3; e++) { uint32_t b = h.beside.p[t].v[e]; if (b < n && was.p[b]) h.came.p[t] = 1; }
    }
    Tri3s cloth = {0};
    for (size_t t = 0; t < n; t++) if (h.worn.p[t] > 0 && h.worn.p[t] % 2 == 0) { PUSH(m, h.outer, (uint32_t)t); PUSH(m, cloth, resting(&h, t)); }
    h.cloth = bvh_new(m, cloth, threads);
    SIZED(m, h.bare, layers);
    ZEROES(m, h.seen, layers);
    for (uint32_t l = 0; l < layers; l++) { h.bare.p[l] = tree_where(m, &h, l, false); if (l) h.seen.p[l] = tree_where(m, &h, l, true); }
    Pose g = rig_stands(m, f);
    float hips = -FLT_MAX;
    for (size_t j = 0; j < named.n; j++) if (begins(named.p[j], "thigh_") && !strstr(f->joints.p[j].name, "twist")) hips = mostf(hips, g.p[j].t.c[2]);
    h.held = hips + HELD * k;
    // A hand that hangs under a coat's skirt is not dressed in it: it comes out in the next clip, or in a game's own pose.
    SIZED(m, h.hand, named.n);
    for (size_t j = 0; j < named.n; j++) { size_t p = f->joints.p[j].parent; h.hand.p[j] = begins(named.p[j], "hand_") || (p != NO_BONE && AT(h.hand, p)); }
    // A glove is mostly on the hand; a long sleeve's cuff lies on it too, with a few of its faces.
    Ats much[2] = {{0}, {0}};
    ZEROES(m, much[0], layers);
    ZEROES(m, much[1], layers);
    for (size_t t = 0; t < n; t++) if (h.worn.p[t] > 1) { much[0].p[h.worn.p[t] / 2]++; much[1].p[h.worn.p[t] / 2] += of_hand(&h, t); }
    SIZED(m, h.gloved, layers);
    for (size_t l = 0; l < layers; l++) h.gloved.p[l] = much[1].p[l] * 4 > much[0].p[l];
    SIZED(m, h.out, n);
    share(n, 256, threads, goes_some, &h);
    // A hood shows the neck and the tops of the shoulders down past the chin, from steeper than was looked from: as when it was put on.
    const size_t neck = moved_find(named, "neck_01"), head = moved_find(named, "head");
    if (neck != NO_BONE && head != NO_BONE) {
        bool hood = false;
        for (size_t t = 0; t < cloth.n; t++) hood = hood || cloth.p[t].p[0].c[2] > g.p[head].t.c[2] + 0.12f * k;
        const float low = g.p[neck].t.c[2] - 0.06f * k;
        if (hood) for (size_t t = 0; t < n; t++) if (h.out.p[t] && !h.worn.p[t]) { const Tri3 x = resting(&h, t); if (x.p[0].c[2] > low || x.p[1].c[2] > low || x.p[2].c[2] > low) h.out.p[t] = 0; }
    }
    size_t gone = 0;
    for (size_t t = 0; t < n; t++) gone += h.out.p[t];
    if (!gone) { mem_close(m); return none; }

    Flags had = SAME_OF(m, h.out);
    Ids piece = {0};
    for (size_t t = 0; t < n; t++) {
        if (had.p[t]) continue;
        had.p[t] = 1;
        piece.n = 0;
        PUSH(m, piece, (uint32_t)t);
        float wide_ = 0.f;
        bool alone = true;
        for (size_t i = 0; i < piece.n; i++) {
            const uint32_t q = piece.p[i], over = h.over.p[q];
            wide_ += h.area.p[q];
            alone = alone && h.person && over > 0 && !of_hand(&h, q) && !keeps(&h, over);
            for (int e = 0; e < 3; e++) {
                const uint32_t b = h.beside.p[q].v[e];
                if (b >= n) alone = false; else if (!h.out.p[b] && !had.p[b]) { had.p[b] = 1; PUSH(m, piece, b); }
            }
        }
        if (alone && wide_ < ISLE * k * k) for (size_t i = 0; i < piece.n; i++) h.out.p[piece.p[i]] = 1;
    }
    // In a deep crease the far side of a leg is what tells that the near side is before the cloth and not through it. Where a pose has
    // something through that had nothing with all of it there, what went from round it stays.
    Flags stay = {0};
    SIZED(m, stay, n);
    for (size_t t = 0; t < n; t++) stay.p[t] = !h.out.p[t];
    Figure left = fig_with(m, f, stay);
    LookWorn less;
    Scraps scraps = {0};
    if (seem_worn(m, &left, &less, threads)) {
        h.left = &left;
        h.less = &less;
        h.of = dress_layer(&left.mesh, "worn");
        ZEROES(m, h.scraps, h.poses.n);
        // Where its points are follows from where those of the whole one are, whose faces it has but for these.
        if (hoard) { h.cut = hoard_ask("scraps"); HOARD_LIST(&h.cut, stay); flex_say_eye(&h.cut, &less, &left); }
        Scrapping s = {&h, m};
        share(h.poses.n, 1, threads, scrap_some, &s);
        for (size_t i = 0; i < h.scraps.n; i++) for (size_t q = 0; q < h.scraps.p[i].n; q++) PUSH(m, scraps, h.scraps.p[i].p[q]);
    }
    Ids o = {0};
    const float round_ = (STAYS * k) * (STAYS * k);
    for (size_t t = 0; t < n; t++) {
        if (!h.out.p[t]) continue;
        const V3 at = mid_of(f, &h.w.tris, t);
        bool stays = false;
        for (size_t i = 0; i < scraps.n && !stays; i++) { V3 v = sub(at, scraps.p[i].at); stays = scraps.p[i].layer == h.worn.p[t] / 2 && dot(v, v) < round_; }
        if (!stays) PUSH(keep, o, (uint32_t)t);
    }
    mem_close(m);
    return o;
}
