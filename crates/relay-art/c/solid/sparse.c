// A sparser version of a thing of many pieces. What thins a mesh knows only triangles: it takes them where one costs least, and of a pine, a cactus or a basket that is
// either all of the trunk, because a needle of one triangle cannot get simpler, or all of the needles. Asked first as always; where whole kinds of pieces went with it,
// each kind gets its own share and what is small and many is left out whole, the rest of it grown wider for what is gone.
#include <float.h>
#include <stdlib.h>
#include "solid/in.h"

static const float SMALL = .08f;                // of the whole's longest side: a piece no longer than this may go whole, when there are MANY like it; twice as long, when there are a CROWD
enum { MANY = 24, CROWD = 200, FEW = 8, BARE = 4 };          // so few of a kind always stay; so few triangles a piece cannot get simpler
static const char PIECE[] = "sparse piece";

typedef struct { size_t tris; double area; V3 lo, hi; uint32_t kind, kin; } Scrap;       // kin: which group it is of
LIST(Scrap, Scraps);
typedef struct { size_t pieces, tris, aim; double area; float large; bool many; } Kin;
LIST(Kin, Kins);

static uint32_t scrap_root(Ids up, uint32_t i) {
    while (AT(up, i) != i) { AT(up, i) = AT(up, AT(up, i)); i = AT(up, i); }
    return i;
}
/// The piece of each triangle: what hangs together by where its points are.
static Ids pieces_of(Mem *m, const Mesh *t, size_t *many) {
    Mem own;
    mem_open(&own);
    Words spots;
    Ids up = {0}, spot = {0}, name = {0}, out = {0};
    words_open(&spots, &own, 3, t->at.n);
    SIZED(&own, spot, t->at.n);
    for (size_t i = 0; i < t->at.n; i++) {
        const V3 p = add(t->at.p[i], v3(0.f, 0.f, 0.f));
        spot.p[i] = words_place(&spots, (uint32_t[3]){bits(p.c[0]), bits(p.c[1]), bits(p.c[2])});
        if (spot.p[i] == up.n) PUSH(&own, up, spot.p[i]);
    }
    const size_t n = faces_of(t);
    for (size_t f = 0; f < n; f++) {
        const Tri v = tri_at(t, f);
        for (int k = 1; k < 3; k++) { const uint32_t a = scrap_root(up, AT(spot, v.v[0])), b = scrap_root(up, AT(spot, v.v[k])); AT(up, b) = a; }
    }
    SIZED(&own, name, up.n);
    FILL(name, UINT32_MAX);
    *many = 0;
    SIZED(m, out, n);
    for (size_t f = 0; f < n; f++) {
        uint32_t *x = &AT(name, scrap_root(up, AT(spot, tri_at(t, f).v[0])));
        if (*x == UINT32_MAX) *x = (uint32_t)(*many)++;
        out.p[f] = *x;
    }
    mem_close(&own);
    return out;
}
static const Ids *numbered(const Mesh *t) { const Layer *l = mesh_layer(t, PIECE); return l && l->by == BY_FACE && l->data.kind == OF_U32 && l->data.u32.n == faces_of(t) ? &l->data.u32 : NULL; }
static Scraps scraps_of(Mem *m, const Mesh *t, size_t n) {
    Scraps o = {0};
    SIZED(m, o, n);
    for (size_t i = 0; i < n; i++) o.p[i] = (Scrap){.lo = v3(FLT_MAX, FLT_MAX, FLT_MAX), .hi = v3(-FLT_MAX, -FLT_MAX, -FLT_MAX)};
    const Ids *piece = numbered(t);
    for (size_t f = 0; piece && f < faces_of(t); f++) {
        Scrap *s = &AT(o, AT(*piece, f));
        const Tri3 v = tri3_at(t, f);
        s->tris++;
        s->area += (double)len(cross(sub(v.p[1], v.p[0]), sub(v.p[2], v.p[0]))) * .5;
        for (int k = 0; k < 3; k++) { s->lo = lower(s->lo, v.p[k]); s->hi = upper(s->hi, v.p[k]); }
    }
    return o;
}
static float long_of(const Scrap *s) { return s->tris ? len(sub(s->hi, s->lo)) : 0.f; }
static Mesh with_pieces(Mem *m, const Mesh *t, Ids piece) {
    Mesh o = *t;
    o.layers = (Layers){0};
    for (size_t i = 0; i < t->layers.n; i++) PUSH(m, o.layers, t->layers.p[i]);
    const Data d = {.kind = OF_U32, .u32 = piece};
    if (!mesh_set(m, &o, PIECE, BY_FACE, &d)) give_up("pieces that are not as many as the triangles");
    return o;
}
static void without_pieces(Mesh *t) {
    size_t k = 0;
    for (size_t i = 0; i < t->layers.n; i++) if (strcmp(t->layers.p[i].name, PIECE)) t->layers.p[k++] = t->layers.p[i];
    t->layers.n = k;
}
/// Those of one kind and about one size and make are kin, when they are small and many. All else of a kind is one shape together.
static Kins kins_of(Mem *m, Scraps *all, float large) {
    Mem own;
    mem_open(&own);
    Words seen;
    Kins found = {0}, o = {0};
    Ids to = {0}, of = {0}, alone = {0};
    words_open(&seen, &own, 3, all->n);
    for (size_t i = 0; i < all->n; i++) {
        Scrap *s = &all->p[i];
        const float l = long_of(s);
        const uint32_t key[3] = {s->kind, (uint32_t)(int32_t)roundf(log2f(mostf(l / large, 1e-9f)) * 1.5f), (uint32_t)(int32_t)roundf(log2f((float)s->tris))};
        s->kin = words_place(&seen, key);
        if (s->kin == found.n) { PUSH(&own, found, (Kin){0}); PUSH(&own, of, s->kind); }
        Kin *k = &AT(found, s->kin);
        k->pieces++; k->tris += s->tris; k->area += s->area; k->large = mostf(k->large, l);
    }
    for (size_t i = 0; i < found.n; i++) {
        Kin k = found.p[i];
        // Counted over all sizes of its kind, so that one just over a step is not alone.
        size_t small[2] = {0, 0};
        for (size_t q = 0; q < found.n; q++) for (int s = 0; s < 2; s++) if (AT(of, q) == of.p[i] && found.p[q].large < large * SMALL * (float)(s + 1)) small[s] += found.p[q].pieces;
        k.many = (k.large < large * SMALL && small[0] >= MANY) || (k.large < large * SMALL * 2.f && small[1] >= CROWD);
        if (k.many) { PUSH(&own, to, (uint32_t)o.n); PUSH(m, o, k); continue; }
        size_t at = 0;
        while (at < alone.n && AT(of, alone.p[at]) != of.p[i]) at++;
        if (at == alone.n) { PUSH(&own, alone, (uint32_t)i); PUSH(&own, to, (uint32_t)o.n); PUSH(m, o, k); continue; }
        const uint32_t with = AT(to, alone.p[at]);
        Kin *x = &AT(o, with);
        PUSH(&own, to, with);
        x->pieces += k.pieces; x->tris += k.tris; x->area += k.area;
    }
    for (size_t i = 0; i < all->n; i++) all->p[i].kin = AT(to, all->p[i].kin);
    mem_close(&own);
    return o;
}
/// So many triangles for each: by how many it had and how much of the skin is its. No more than it had.
static void kins_share(Kins *all, size_t tris) {
    Flags full = {0};
    Mem own;
    mem_open(&own);
    full = flags(&own, all->n);
    double left = (double)tris;
    for (bool again = true; again;) {
        double sum = 0.;
        again = false;
        for (size_t i = 0; i < all->n; i++) if (!full.p[i]) sum += sqrt((double)all->p[i].tris * all->p[i].area);
        if (!(sum > 0.)) break;
        const double each = left / sum;
        for (size_t i = 0; i < all->n; i++) {
            Kin *k = &all->p[i];
            if (full.p[i]) continue;
            k->aim = place(most(sqrt((double)k->tris * k->area) * each, 0.));
            if (k->aim < k->tris) continue;
            k->aim = k->tris;
            full.p[i] = 1;
            left = most(left - (double)k->tris, 0.);
            again = true;
        }
    }
    mem_close(&own);
}
/// Whether thinning took a kind of piece, or a piece one would miss, or the whole of a form for the sake of crumbs that cannot get simpler.
static bool amiss(const Kins *kins, const Scraps *was, const Scraps *is, float large, double share_) {
    Mem own;
    mem_open(&own);
    Reals left = {0}, tris = {0};
    bool bad = false;
    SIZED(&own, left, kins->n);
    SIZED(&own, tris, kins->n);
    FILL(left, 0.);
    FILL(tris, 0.);
    for (size_t i = 0; i < was->n; i++) {
        const Scrap *a = &was->p[i], *b = &AT(*is, i);
        AT(left, a->kin) += b->area;
        AT(tris, a->kin) += (double)b->tris;
        bad |= !AT(*kins, a->kin).many && long_of(a) > large * SMALL * .5f && b->area < a->area * .25;
    }
    double starved = 1., fed = 0., all = 0., skin = 0.;
    for (size_t i = 0; i < kins->n; i++) { all += (double)kins->p[i].tris; skin += kins->p[i].area; }
    for (size_t i = 0; i < kins->n; i++) {
        const Kin *k = &kins->p[i];
        const double got = tris.p[i] / (double)k->tris;
        bad |= k->many && left.p[i] < k->area * .4;
        if (!k->many && k->tris > 200 && ((double)k->tris > all * .1 || k->area > skin * .25)) starved = least(starved, got);
        if ((double)k->tris > all * .1) fed = most(fed, got);
    }
    bad |= starved < share_ * .34 && fed > share_ * 2.;
    mem_close(&own);
    return bad;
}

/// Its points moved out from its middle line, or from its middle when it has none, so that fewer cover what all did.
static void widened(Mesh *t, const Scraps *is, double kept) {
    Mem own;
    mem_open(&own);
    const Ids *piece = numbered(t);
    typedef struct { V3 a, way; float slim; } Line;
    LIST(Line, Lines);
    Lines lines = {0};
    Ids of = {0}, start = zeroes_u32(&own, is->n + 1), order = {0}, next = {0};
    SIZED(&own, of, t->at.n);
    FILL(of, UINT32_MAX);
    for (size_t f = 0; piece && f < faces_of(t); f++) for (int k = 0; k < 3; k++) AT(of, tri_at(t, f).v[k]) = AT(*piece, f);
    for (size_t i = 0; i < of.n; i++) if (of.p[i] != UINT32_MAX) AT(start, of.p[i] + 1)++;
    for (size_t i = 0; i < is->n; i++) AT(start, i + 1) += start.p[i];
    SIZED(&own, next, start.n);
    copy(next.p, start.p, start.n * sizeof *next.p);
    SIZED(&own, order, t->at.n);
    for (size_t i = 0; i < of.n; i++) if (of.p[i] != UINT32_MAX) AT(order, AT(next, of.p[i])++) = (uint32_t)i;
    SIZED(&own, lines, is->n);
    for (size_t s = 0; s < is->n; s++) {
        const size_t from = start.p[s], to = AT(start, s + 1);
        Line l = {0};
        if (from == to) { lines.p[s] = l; continue; }
        V3 mid = v3(0.f, 0.f, 0.f), ends[2] = {mid, mid};
        for (size_t i = from; i < to; i++) mid = add(mid, mul(AT(t->at, AT(order, i)), 1.f / (float)(to - from)));
        // Its longest way: from the point farthest from its middle to the one farthest from that.
        for (int k = 0; k < 2; k++) {
            float far = -1.f;
            const V3 o = k ? ends[0] : mid;
            for (size_t i = from; i < to; i++) { const V3 p = AT(t->at, AT(order, i)), d = sub(p, o); if (dot(d, d) > far) { far = dot(d, d); ends[k] = p; } }
        }
        const V3 way = unit(sub(ends[1], ends[0]));
        float wide_ = 0.f;
        for (size_t i = from; i < to; i++) { const V3 d = sub(AT(t->at, AT(order, i)), mid); wide_ = mostf(wide_, len(sub(d, mul(way, dot(d, way))))); }
        lines.p[s] = (Line){mid, way, len(sub(ends[1], ends[0])) / mostf(wide_ * 2.f, 1e-12f)};
    }
    const float across = (float)least(1. / kept, 3.), all = (float)least(sqrt(1. / kept), 1.8);
    for (size_t i = 0; i < t->at.n; i++) {
        if (of.p[i] == UINT32_MAX) continue;
        const Line *l = &AT(lines, of.p[i]);
        const V3 d = sub(t->at.p[i], l->a), on = mul(l->way, dot(d, l->way));
        t->at.p[i] = add(l->a, l->slim >= 3.f ? add(on, mul(sub(d, on), across)) : mul(d, all));
    }
    mem_close(&own);
}

typedef struct { uint64_t at; uint32_t s; } Spot;
LIST(Spot, Spots);
static int spot_first(const void *a, const void *b) { const Spot *x = a, *y = b; return x->at != y->at ? (x->at > y->at) - (x->at < y->at) : (x->s > y->s) - (x->s < y->s); }
static uint64_t apart3(uint32_t x) { uint64_t o = 0; for (int k = 0; k < 10; k++) o |= (uint64_t)(x >> k & 1) << (k * 3); return o; }
/// `keep` of those that are left of a kin, evenly from all over it.
static Flags chosen(Mem *m, const Scraps *is, const Scraps *was, uint32_t kin, size_t keep, V3 lo, float large) {
    Mem own;
    mem_open(&own);
    Spots all = {0};
    for (size_t i = 0; i < is->n; i++) {
        if (AT(*was, i).kin != kin || !is->p[i].tris) continue;
        const V3 q = mul(sub(mul(add(is->p[i].lo, is->p[i].hi), .5f), lo), 1023.f / large);
        uint64_t at = 0;
        for (int k = 0; k < 3; k++) at |= apart3((uint32_t)place((double)withinf(q.c[k], 0.f, 1023.f))) << k;
        PUSH(&own, all, (Spot){at, (uint32_t)i});
    }
    if (all.n) qsort(all.p, all.n, sizeof *all.p, spot_first);
    Flags o = flags(m, is->n);
    if (keep > all.n) keep = all.n;
    for (size_t i = 0; i < keep; i++) AT(o, AT(all, (i * 2 + 1) * all.n / (keep * 2)).s) = 1;
    mem_close(&own);
    return o;
}
static Mesh only(Mem *m, const Mesh *t, const Scraps *was, uint32_t kin) {
    Mem own;
    mem_open(&own);
    const Ids *piece = numbered(t);
    Flags keep = flags(&own, faces_of(t));
    for (size_t f = 0; piece && f < keep.n; f++) keep.p[f] = AT(*was, AT(*piece, f)).kin == kin;
    const Mesh o = mesh_keep(m, t, keep);
    mem_close(&own);
    return o;
}
static Mesh those(Mem *m, const Mesh *t, Flags which) {
    Mem own;
    mem_open(&own);
    const Ids *piece = numbered(t);
    Flags keep = flags(&own, faces_of(t));
    for (size_t f = 0; piece && f < keep.n; f++) keep.p[f] = AT(which, AT(*piece, f));
    const Mesh o = mesh_keep(m, t, keep);
    mem_close(&own);
    return o;
}
static double area_of(const Scraps *of) { double sum = 0.; for (size_t i = 0; i < of->n; i++) sum += of->p[i].area; return sum; }

/// `must`: by kinds whatever thinning it as one would leave.
static Why shared_out(Mem *mem, const Mesh *m, size_t tris, SolidThin thin, void *of, Ids kind, bool must, bool *fair, Mesh *out) {
    Mem own;
    mem_open(&own);
    *fair = false;
    const Mesh t = mesh_triangulate(&own, m);
    const size_t had = faces_of(&t);
    size_t many = 0;
    const Ids piece = pieces_of(&own, &t, &many);
    // One piece, or no way to tell of what each is: there is nothing to share out.
    if ((many < MANY && !must) || tris >= had || had != faces_of(m)) { mem_close(&own); return thin(of, mem, m, tris, out); }
    const Mesh all = with_pieces(&own, &t, piece);
    Scraps was = scraps_of(&own, &all, many);
    for (size_t f = 0; f < kind.n && f < had; f++) AT(was, piece.p[f]).kind = kind.p[f];
    V3 lo = v3(FLT_MAX, FLT_MAX, FLT_MAX), hi = v3(-FLT_MAX, -FLT_MAX, -FLT_MAX);
    for (size_t i = 0; i < many; i++) { lo = lower(lo, was.p[i].lo); hi = upper(hi, was.p[i].hi); }
    const V3 e = sub(hi, lo);
    const float large = mostf(mostf(e.c[0], e.c[1]), mostf(e.c[2], 1e-6f));
    Kins kins = kins_of(&own, &was, large);
    Mesh whole_ = {0};
    if (!must) {
        const Why bad = thin(of, mem, &all, tris, &whole_);
        if (bad) { mem_close(&own); return bad; }
        const Scraps left = scraps_of(&own, &whole_, many);
        if (!numbered(&whole_) || !amiss(&kins, &was, &left, large, (double)tris / (double)had)) { without_pieces(&whole_); *out = whole_; mem_close(&own); return NULL; }
    }
    *fair = true;
    kins_share(&kins, tris);
    Mesh made = {0};
    size_t spent = 0, wanted = 0;
    bool any = false;
    for (size_t i = 0; i < kins.n; i++) if (!kins.p[i].many) wanted += kins.p[i].aim;
    for (size_t turn = 0; turn < kins.n * 2; turn++) {
        // The large ones last: they get what the small ones left.
        const size_t g = turn % kins.n;
        const Kin *k = &AT(kins, g);
        if (k->many != (turn < kins.n)) continue;
        Mesh one = only(&own, &all, &was, (uint32_t)g), less = one;
        size_t aim = k->aim;
        if (!k->many) {
            const size_t left_ = tris > spent + wanted / 2 ? tris - spent : wanted / 2 + 1;
            aim = place((double)left_ * (double)k->aim / (double)(wanted ? wanted : 1));
            if (aim < 4) aim = 4;
        }
        if (faces_of(&one) > aim && k->tris > k->pieces * BARE) {
            // Simpler, as long as they stay what they were.
            for (size_t more = aim > 4 ? aim : 4, step = 0; step < 6; step++, more *= 2) {
                Mesh x;
                if (more >= faces_of(&one)) { less = one; break; }
                if (thin(of, &own, &one, more, &x)) continue;
                const Scraps s = scraps_of(&own, &x, many);
                less = x;
                if (!k->many || area_of(&s) > k->area * .7) break;
            }
        }
        if (k->many) {
            const Scraps s = scraps_of(&own, &less, many);
            size_t n = 0;
            for (size_t i = 0; i < many; i++) n += s.p[i].tris > 0;
            const size_t is = faces_of(&less);
            if (n > FEW && is > aim + aim / 7) {
                size_t keep = place((double)n * (double)aim / (double)is + .5);
                if (keep < FEW) keep = FEW;
                const Flags stay = chosen(&own, &s, &was, (uint32_t)g, keep, lo, large);
                less = those(&own, &less, stay);
                widened(&less, &s, (double)keep / (double)n);
            }
        } else {
            // A piece on its own that went altogether comes back, as simple as it can be told.
            const Scraps s = scraps_of(&own, &less, many);
            Flags gone = flags(&own, many);
            Spots lost = {0};
            for (size_t i = 0; i < many; i++) if (was.p[i].kin == g && long_of(&was.p[i]) > large * SMALL * .25f && s.p[i].area < was.p[i].area * .25) PUSH(&own, lost, (Spot){~(uint64_t)bits(long_of(&was.p[i])), (uint32_t)i});
            if (lost.n) qsort(lost.p, lost.n, sizeof *lost.p, spot_first);
            // The longest first, for a quarter of what there is.
            size_t n = aim / 48 > FEW ? aim / 48 : FEW;
            if (n > lost.n) n = lost.n;
            for (size_t i = 0; i < n; i++) gone.p[lost.p[i].s] = 1;
            for (size_t each = 12; n && each <= 192; each *= 4) {
                const Mesh back = those(&own, &one, gone);
                Mesh x = back;
                if (faces_of(&back) > n * each && thin(of, &own, &back, n * each, &x)) continue;
                const Scraps b = scraps_of(&own, &x, many);
                Flags now = flags(&own, many), stay = flags(&own, many);
                FILL(stay, 1);
                for (size_t i = 0; i < many; i++) if (gone.p[i] && (b.p[i].area >= was.p[i].area * .5 || each == 192)) { now.p[i] = 1; stay.p[i] = 0; gone.p[i] = 0; n--; }
                Mesh rest = those(&own, &less, stay);
                const Mesh these = those(&own, &x, now);
                mesh_add(&own, &rest, &these);
                less = rest;
            }
        }
        if (k->many) spent += faces_of(&less);
        if (!any) made = mesh_copy(&own, &less);
        else mesh_add(&own, &made, &less);
        any = true;
    }
    if (must && (!any || !faces_of(&made))) { mem_close(&own); return "nothing is left of it"; }
    if (!any || !faces_of(&made)) { without_pieces(&whole_); *out = whole_; *fair = false; mem_close(&own); return NULL; }
    without_pieces(&made);
    *out = mesh_copy(mem, &made);
    mem_close(&own);
    return NULL;
}
Why solid_sparser(Mem *mem, const Mesh *m, size_t tris, SolidThin thin, void *of, Ids kind, bool *fair, Mesh *out) { return shared_out(mem, m, tris, thin, of, kind, false, fair, out); }
Why solid_thin_far(void *of, Mem *mem, const Mesh *m, size_t tris, Mesh *out) { (void)of; return solid_fewer_far(mem, m, tris, out); }

// ---- what is gone
typedef struct { const Bvh *tree; const Mesh *was; const Ids *face; Flags *far; float off; } Missed;
static void missed_some(void *of, size_t from, size_t to) {
    Missed *w = of;
    for (size_t i = from; i < to; i++) {
        const uint32_t f = AT(*w->face, i);
        const Tri3 v = tri3_at(w->was, f);
        const float a = sqrtf((float)(mixed((uint32_t)i * 2 + 1) & 0xffffff) / 16777216.f), b = (float)(mixed((uint32_t)i * 2 + 2) & 0xffffff) / 16777216.f;
        const V3 p = add(add(mul(v.p[0], 1.f - a), mul(v.p[1], a * (1.f - b))), mul(v.p[2], a * b));
        Near n;
        AT(*w->far, i) = !bvh_nearest(w->tree, p, w->off, &n);
    }
}
SolidGones solid_gone(Mem *m, const Mesh *was, const Mesh *is, Ids kind, unsigned threads) {
    static const float OFF = .03f;              // of the longest side: some pixels of a thing that is a hundred large
    enum { EACH = 400 };
    SolidGones o = {0};
    Mem own;
    mem_open(&own);
    const Mesh t = mesh_triangulate(&own, was), u = mesh_triangulate(&own, is);
    const size_t n = faces_of(&t);
    Box3 box;
    if (!n || !faces_of(&u) || kind.n != n || !mesh_box(&t, &box)) { mem_close(&own); return o; }
    size_t kinds = 0;
    for (size_t f = 0; f < n; f++) if (kind.p[f] >= kinds) kinds = kind.p[f] + 1;
    Reals area = {0}, step = {0}, at = {0};
    SIZED(&own, area, kinds);
    SIZED(&own, step, kinds);
    SIZED(&own, at, kinds);
    FILL(area, 0.);
    #define FACE_AREA(f) ((double)len(cross(sub(tri3_at(&t, f).p[1], tri3_at(&t, f).p[0]), sub(tri3_at(&t, f).p[2], tri3_at(&t, f).p[0]))) * .5)
    double whole_ = 0.;
    for (size_t f = 0; f < n; f++) { const double a = FACE_AREA(f); area.p[kind.p[f]] += a; whole_ += a; }
    for (size_t k = 0; k < kinds; k++) { step.p[k] = area.p[k] / (double)EACH; at.p[k] = step.p[k] * .5; }
    Ids face = {0};
    for (size_t f = 0; f < n; f++) {
        const uint32_t k = kind.p[f];
        if (!(step.p[k] > 0.)) continue;
        for (at.p[k] -= FACE_AREA(f); at.p[k] < 0.; at.p[k] += step.p[k]) PUSH(&own, face, (uint32_t)f);
    }
    #undef FACE_AREA
    const V3 e = sub(box.hi, box.lo);
    const Bvh tree = solid_tree(&own, &u, threads);
    Flags far = flags(&own, face.n);
    Missed w = {&tree, &t, &face, &far, mostf(mostf(e.c[0], e.c[1]), e.c[2]) * OFF};
    share(face.n, 256, threads, missed_some, &w);
    for (uint32_t k = 0; k < kinds; k++) {
        size_t all = 0, gone = 0, first = SIZE_MAX;
        for (size_t i = 0; i < face.n; i++) if (kind.p[face.p[i]] == k) { all++; if (far.p[i]) { gone++; if (first == SIZE_MAX) first = i; } }
        // What is hardly seen of the whole is not missed.
        if (!gone || area.p[k] < whole_ * .004) continue;
        const Tri3 v = tri3_at(&t, face.p[first]);
        PUSH(m, o, ((SolidGone){k, (double)gone / (double)all, area.p[k] / whole_, mul(add(add(v.p[0], v.p[1]), v.p[2]), 1.f / 3.f)}));
    }
    mem_close(&own);
    return o;
}

/// The most that is gone of any kind, where half of one or more is; and whether that is so much that nobody would take it for the same thing.
static double worst_gone(const Mesh *was, const Mesh *is, Ids kind, unsigned threads, bool *broken) {
    Mem own;
    mem_open(&own);
    double worst = 0.;
    *broken = false;
    const SolidGones g = solid_gone(&own, was, is, kind, threads);
    for (size_t i = 0; i < g.n; i++) {
        if (g.p[i].share >= SOLID_LOST) worst = most(worst, g.p[i].share);
        *broken |= solid_broken(&g.p[i]);
    }
    mem_close(&own);
    return worst;
}
bool solid_sound(Mem *mem, const Mesh *m, size_t tris, size_t most_, SolidThin thin, void *of, Ids kind, unsigned threads, Mesh *io) {
    bool broken;
    double gone = worst_gone(m, io, kind, threads, &broken);
    // First as many as were meant, by kinds; then half as many more each time.
    for (size_t n = tris; gone > 0. && n <= most_; n += n / 2 + 1) {
        Mesh one;
        bool fair, bad;
        if (shared_out(mem, m, n, thin, of, kind, true, &fair, &one)) continue;
        const double now = worst_gone(m, &one, kind, threads, &bad);
        if (now < gone) { gone = now; broken = bad; *io = one; }
    }
    return !broken;
}

/// Places all over a skin, each for the same `much` of it.
static void strewn(Mem *m, const Mesh *t, double much, V3s *out) {
    double at = much * .5;
    uint32_t i = 0;
    for (size_t f = 0; f < faces_of(t); f++) {
        const Tri3 v = tri3_at(t, f);
        for (at -= (double)len(cross(sub(v.p[1], v.p[0]), sub(v.p[2], v.p[0]))) * .5; at < 0.; at += much, i++) {
            const float a = sqrtf((float)(mixed(i * 2 + 1) & 0xffffff) / 16777216.f), b = (float)(mixed(i * 2 + 2) & 0xffffff) / 16777216.f;
            PUSH(m, *out, add(add(mul(v.p[0], 1.f - a), mul(v.p[1], a * (1.f - b))), mul(v.p[2], a * b)));
        }
    }
}
double solid_bare(const Mesh *was, const Mesh *is, V3 *at) {
    enum { SIDE = 12, PLACES = 20000 };
    double gone = 0.;
    Mem own;
    mem_open(&own);
    const Mesh t = mesh_triangulate(&own, was), u = mesh_triangulate(&own, is);
    Box3 box;
    double skin = 0.;
    for (size_t f = 0; f < faces_of(&t); f++) { const Tri3 v = tri3_at(&t, f); skin += (double)len(cross(sub(v.p[1], v.p[0]), sub(v.p[2], v.p[0]))) * .5; }
    if (mesh_box(&t, &box) && skin > 0. && skin < 1e30) {
        const V3 e = sub(box.hi, box.lo);
        const float cell = mostf(mostf(e.c[0], e.c[1]), mostf(e.c[2], 1e-9f)) * 1.0001f / (float)SIDE;
        V3s p[2] = {{0}, {0}};
        strewn(&own, &t, skin / (double)PLACES, &p[0]);
        strewn(&own, &u, skin / (double)PLACES, &p[1]);
        Ids many[2];
        V3s mid = {0};
        for (int k = 0; k < 2; k++) {
            many[k] = zeroes_u32(&own, SIDE * SIDE * SIDE);
            for (size_t i = 0; i < p[k].n; i++) {
                size_t c = 0;
                for (int a = 2; a >= 0; a--) c = c * SIDE + place((double)withinf((p[k].p[i].c[a] - box.lo.c[a]) / cell, 0.f, (float)SIDE - .5f));
                AT(many[k], c)++;
                if (!k) { while (mid.n < SIDE * SIDE * SIDE) PUSH(&own, mid, v3(0.f, 0.f, 0.f)); AT(mid, c) = p[k].p[i]; }
            }
        }
        size_t worst = 0, there = 0, bare = 0;
        for (size_t c = 0; c < many[0].n; c++) {
            const uint32_t a = many[0].p[c], b = many[1].p[c];
            there += a >= 12;
            if (a < 12 || b * 5 >= a * 2) continue;
            bare++;
            if (a - b > worst) { worst = a - b; *at = AT(mid, c); }
        }
        if (there) gone = (double)bare / (double)there;
    }
    mem_close(&own);
    return gone;
}
