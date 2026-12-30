// Which faces are meant by a name or a place, and the skin cut in two along where that ends.
#include "open/in.h"
#include <ctype.h>

const Ids *open_ids(const Mesh *mesh, const char *name, uint32_t by) { const Layer *l = mesh_layer(mesh, name); return l && l->by == by && l->data.kind == OF_U32 ? &l->data.u32 : NULL; }
void open_layer(Mem *m, Mesh *to, const char *name, uint32_t by, Data d) { if (!mesh_set(m, to, name, by, &d)) give_up("a layer of another length than its mesh"); }

// ---- layers between places
static float mix(float a, float b, float t) { return t <= 0.f ? a : t >= 1.f ? b : a + (b - a) * t; }
Data open_mixed(Mem *m, const Data *d, OpenMids at) {
    Data o = {.kind = d->kind};
    // One list of the five, whichever it is.
    switch (d->kind) {
        case OF_F32: o.f32 = (Floats){0}; SIZED(m, o.f32, at.n); for (size_t i = 0; i < at.n; i++) o.f32.p[i] = mix(AT(d->f32, at.p[i].a), AT(d->f32, at.p[i].b), at.p[i].t); break;
        case OF_V2: o.v2 = (V2s){0}; SIZED(m, o.v2, at.n); for (size_t i = 0; i < at.n; i++) for (int k = 0; k < 2; k++) o.v2.p[i].c[k] = mix(AT(d->v2, at.p[i].a).c[k], AT(d->v2, at.p[i].b).c[k], at.p[i].t); break;
        case OF_V3: o.v3 = (V3s){0}; SIZED(m, o.v3, at.n); for (size_t i = 0; i < at.n; i++) for (int k = 0; k < 3; k++) o.v3.p[i].c[k] = mix(AT(d->v3, at.p[i].a).c[k], AT(d->v3, at.p[i].b).c[k], at.p[i].t); break;
        case OF_RGBA8: o.rgba = (Rgbas){0}; SIZED(m, o.rgba, at.n); for (size_t i = 0; i < at.n; i++) for (int k = 0; k < 4; k++) o.rgba.p[i].c[k] = (uint8_t)withinf(roundf(mix((float)AT(d->rgba, at.p[i].a).c[k], (float)AT(d->rgba, at.p[i].b).c[k], at.p[i].t)), 0.f, 255.f); break;
        case OF_U32: o.u32 = (Ids){0}; SIZED(m, o.u32, at.n); for (size_t i = 0; i < at.n; i++) o.u32.p[i] = at.p[i].t < 0.5f ? AT(d->u32, at.p[i].a) : AT(d->u32, at.p[i].b); break;
        default: give_up("a layer of a kind there is not");
    }
    return o;
}
Hang open_hang_mixed(const Hang *a, const Hang *b, float t) {
    Share s[HANGS * 2]; size_t n = 0;
    if (t <= 0.f) return *a;
    if (t >= 1.f) return *b;
    for (int side = 0; side < 2; side++) for (int k = 0; k < HANGS; k++) {
        const Share x = (side ? b : a)->c[k]; const float by = x.by * (side ? t : 1.f - t); size_t i = 0;
        if (!(by > 0.f)) continue;
        while (i < n && s[i].bone != x.bone) i++;
        if (i == n) s[n++] = (Share){x.bone, 0.f};
        s[i].by += by;
    }
    return rig_hang((Shares){s, n, n});
}
Mesh open_made(Mem *m, const Mesh *of, OpenMids points, OpenMids corners, Ids corner_at, Ids face) {
    Mesh o = {0};
    const Data at = {.kind = OF_V3, .v3 = of->at};
    o.at = open_mixed(m, &at, points).v3;
    o.corners = corner_at;
    SIZED(m, o.from, face.n + 1);
    for (size_t t = 0; t <= face.n; t++) o.from.p[t] = (uint32_t)t * 3;
    for (size_t i = 0; i < of->layers.n; i++) {
        const Layer *l = &of->layers.p[i];
        PUSH(m, o.layers, ((Layer){l->name, l->by, l->by == BY_FACE ? data_pick(m, &l->data, face) : open_mixed(m, &l->data, l->by == BY_POINT ? points : corners)}));
    }
    return o;
}

// ---- one place, one point
typedef struct { V3 at; uint32_t v; } Placed;
static int by_place(const void *a, const void *b) {
    const Placed *x = a, *y = b;
    for (int k = 0; k < 3; k++) if (x->at.c[k] != y->at.c[k]) return x->at.c[k] < y->at.c[k] ? -1 : 1;
    return (x->v > y->v) - (x->v < y->v);
}
Ids open_same(Mem *m, V3s at) {
    Ids o = {0}; Mem own;
    LIST(Placed, Placeds);
    Placeds all = {0};
    SIZED(m, o, at.n);
    mem_open(&own);
    SIZED(&own, all, at.n);
    for (size_t i = 0; i < at.n; i++) { V3 p = at.p[i]; for (int k = 0; k < 3; k++) if (!(p.c[k] - p.c[k] == 0.f)) p.c[k] = 0.f; all.p[i] = (Placed){p, (uint32_t)i}; }
    if (all.n) qsort(all.p, all.n, sizeof *all.p, by_place);
    for (size_t i = 0, first = 0; i < all.n; i++) {
        const V3 a = all.p[first].at, b = all.p[i].at;
        if (a.c[0] != b.c[0] || a.c[1] != b.c[1] || a.c[2] != b.c[2]) first = i;
        AT(o, all.p[i].v) = all.p[first].v;
    }
    mem_close(&own);
    return o;
}
static int by_edge(const void *a, const void *b) {
    const OpenEdge *x = a, *y = b;
    return x->lo != y->lo ? (x->lo < y->lo ? -1 : 1) : x->hi != y->hi ? (x->hi < y->hi ? -1 : 1) : (x->face > y->face) - (x->face < y->face);
}
OpenEdges open_edges(Mem *m, const Mesh *g, Ids same, const Flags *some) {
    OpenEdges o = {0};
    for (size_t t = 0; t < faces_of(g); t++) {
        if (some && !AT(*some, t)) continue;
        for (size_t k = 0; k < 3; k++) {
            const uint32_t a = AT(same, AT(g->corners, t * 3 + k)), b = AT(same, AT(g->corners, t * 3 + (k + 1) % 3));
            if (a != b) PUSH(m, o, ((OpenEdge){a < b ? a : b, a < b ? b : a, (uint32_t)t, a > b}));
        }
    }
    if (o.n) qsort(o.p, o.n, sizeof *o.p, by_edge);
    return o;
}
static int by_from(const void *a, const void *b) { const Edge *x = a, *y = b; return x->v[0] != y->v[0] ? (x->v[0] < y->v[0] ? -1 : 1) : (x->v[1] > y->v[1]) - (x->v[1] < y->v[1]); }
static OpenRings rings_of(Mem *m, const Mesh *g, Ids same, Flags in, bool ends) {
    OpenRings rings = {0}; Mem own;
    mem_open(&own);
    const OpenEdges all = open_edges(&own, g, same, NULL); Edges cut = {0}; Flags gone = {0};
    for (size_t i = 0, to; i < all.n; i = to) {
        int inside = 0, outside = 0; bool turned = false;
        for (to = i; to < all.n && all.p[to].lo == all.p[i].lo && all.p[to].hi == all.p[i].hi; to++) if (AT(in, all.p[to].face)) { inside++; turned = all.p[to].turned; } else outside++;
        // An edge of one face that is meant and of one that is not. One of two sheets that lie on one another has more of each, and is no edge of the cut.
        if (inside != 1 || (ends ? outside > 0 : outside < 1)) continue;
        PUSH(&own, cut, turned ? ((Edge){{all.p[i].hi, all.p[i].lo}}) : ((Edge){{all.p[i].lo, all.p[i].hi}}));
    }
    if (cut.n) qsort(cut.p, cut.n, sizeof *cut.p, by_from);
    SIZED(&own, gone, cut.n);
    FILL(gone, 0);
    for (size_t first = 0; first < cut.n; first++) {
        Ids ring = {0}; uint32_t at = AT(cut, first).v[0]; bool closed = false;
        if (gone.p[first]) continue;
        const uint32_t from = at;
        PUSH(&own, ring, at);
        while (!closed) {
            size_t lo = 0, hi = cut.n;
            while (lo < hi) { const size_t mid = (lo + hi) / 2; if (AT(cut, mid).v[0] < at) lo = mid + 1; else hi = mid; }
            while (lo < cut.n && AT(cut, lo).v[0] == at && gone.p[lo]) lo++;
            if (lo >= cut.n || AT(cut, lo).v[0] != at) break;
            gone.p[lo] = 1;
            at = AT(cut, lo).v[1];
            closed = at == from;
            if (!closed) PUSH(&own, ring, at);
        }
        if (closed && ring.n > 2) PUSH(m, rings, COPY_OF(m, ring));
    }
    // The longest first; those as long stay as they were found.
    for (size_t i = 1; i < rings.n; i++) for (size_t k = i; k && AT(rings, k - 1).n < AT(rings, k).n; k--) { const Ids x = AT(rings, k); AT(rings, k) = AT(rings, k - 1); AT(rings, k - 1) = x; }
    mem_close(&own);
    return rings;
}
OpenRings open_rings(Mem *m, const Mesh *g, Ids same, Flags in) { return rings_of(m, g, same, in, false); }
OpenRings open_borders(Mem *m, const Mesh *g, Ids same) { Flags all = {0}; SIZED(m, all, faces_of(g)); FILL(all, 1); return rings_of(m, g, same, all, true); }

// ---- what is meant
Words open_mats(const Figure *f, Ids *of) {
    const Ids *was = open_ids(&f->mesh, "named", BY_FACE), *now = open_ids(&f->mesh, "mat", BY_FACE);
    *of = was && f->named.n ? *was : now ? *now : (Ids){0};
    return was && f->named.n ? f->named : f->mats;
}
static size_t of_name(Words all, const char *name) { size_t i = 0; while (i < all.n && strcmp(all.p[i], name)) i++; return i; }
Flags open_limb(Mem *m, const Figure *f, Words names) {
    Flags o = {0};
    SIZED(m, o, f->joints.n);
    FILL(o, 0);
    for (size_t i = 0; i < names.n; i++) { const size_t j = rig_joint(f, names.p[i]); if (j != NO_BONE) AT(o, j) = 1; }
    for (size_t j = 0; j < o.n; j++) { const size_t up = f->joints.p[j].parent; if (up != NO_BONE) AT(o, j) |= AT(o, up); }
    return o;
}
/// How near two names are: letters that differ, small and large ones the same.
static size_t apart(const char *a, const char *b) {
    enum { MOST = 64 };
    size_t row[MOST + 1], n = strlen(a), k = strlen(b);
    if (n > MOST || k > MOST) return MOST;
    for (size_t j = 0; j <= k; j++) row[j] = j;
    for (size_t i = 1; i <= n; i++) {
        size_t was = row[0];
        row[0] = i;
        for (size_t j = 1; j <= k; j++) {
            const size_t up = row[j], one = was + (tolower((unsigned char)a[i - 1]) != tolower((unsigned char)b[j - 1]));
            row[j] = one < up + 1 ? one : up + 1;
            if (row[j - 1] + 1 < row[j]) row[j] = row[j - 1] + 1;
            was = up;
        }
    }
    return row[k];
}
static OpenWhy unknown(Mem *m, const Figure *f, Words mats, const OpenWhat *w, const char *name) {
    const char *best = NULL, *said = ""; size_t far = strlen(name) / 2 + 1, told = 0;
    const Words lists[2] = {w->piece_names, mats};
    for (int l = 0; l < 2; l++) for (size_t i = 0; i < lists[l].n; i++) { const size_t d = apart(name, lists[l].p[i]); if (d < far) { far = d; best = lists[l].p[i]; } }
    for (size_t j = 0; j < f->joints.n; j++) { const size_t d = apart(name, f->joints.p[j].name); if (d < far) { far = d; best = f->joints.p[j].name; } }
    if (best) return rig_words(m, "there is no \"%s\" to take; did you mean \"%s\"?", name, best);
    const Words all = w->piece_names.n ? w->piece_names : mats; const size_t first = strcspn(name, "_"); Words bones = {0};
    for (size_t i = 0; i < all.n && told < 24; i++, told++) said = rig_words(m, "%s%s%s", said, told ? ", " : "", all.p[i]);
    // Bones that begin as it does before all others.
    for (int like = 1; like >= 0 && !bones.n; like--) for (size_t j = 0; j < f->joints.n; j++) if (!like || (!strncmp(f->joints.p[j].name, name, first) && f->joints.p[j].name[first] == '_')) PUSH(m, bones, f->joints.p[j].name);
    if (f->joints.n < 2) return rig_words(m, "there is no \"%s\" to take; it has %s%s", name, said, all.n > told ? " .." : "");
    const char *of = "";
    for (size_t i = 0; i < bones.n && i < 30; i++) of = rig_words(m, "%s%s%s", of, i ? ", " : "", bones.p[i]);
    return rig_words(m, "there is no \"%s\" to take; it is of %s%s, and has the bones %s%s", name, said, all.n > told ? " .." : "", of, bones.n > 30 ? " .." : "");
}
typedef struct { const Figure *f; const OpenWhat *w; const Flags *limb; Floats g; } Asked;
static void ask_some(void *of, size_t from, size_t to) {
    Asked *a = of; const OpenWhat *w = a->w;
    for (size_t v = from; v < to; v++) {
        const V3 p = AT(a->f->mesh.at, v); float g = FLT_MAX;
        if (a->limb) { const Hang *h = &AT(a->f->skin, v); float s = 0.f; for (int k = 0; k < HANGS; k++) if (h->c[k].by > 0.f && AT(*a->limb, h->c[k].bone)) s += h->c[k].by; g = s - 0.5f; }
        if (w->round) g = leastf(g, w->r - len(sub(p, w->at)));
        AT(a->g, v) = g;
    }
}
typedef struct { uint64_t key; uint32_t v; } Made;
static int by_key(const void *a, const void *b) { const Made *x = a, *y = b; return (x->key > y->key) - (x->key < y->key); }
/// A new point on an edge, the same for both faces that have it.
static uint32_t on_edge(const Made *all, size_t n, uint32_t a, uint32_t b) {
    const uint64_t key = (uint64_t)(a < b ? a : b) << 32 | (a < b ? b : a); size_t lo = 0, hi = n;
    while (lo < hi) { const size_t mid = (lo + hi) / 2; if (all[mid].key < key) lo = mid + 1; else hi = mid; }
    if (lo >= n || all[lo].key != key) give_up("an edge that was not cut");
    return all[lo].v;
}
/// Triangles that go over the line where `g` is 0, those in `may`, cut in two. `in`: by face then, whether it is above. `snap`: how far from 0 a point may be put there.
static void cut(Mem *m, Figure *f, Floats g, Flags may, float snap, Flags *in) {
    Mesh *mesh = &f->mesh; const size_t tris = faces_of(mesh); Mem own; Floats shorts = {0}; Flags crossed = {0}; size_t many = 0;
    mem_open(&own);
    // A point as good as on the line is put on it, or there would be slivers.
    // Points that a file has twice, along a seam of its pictures, are put there both or neither.
    const Ids same = open_same(&own, mesh->at);
    SIZED(&own, shorts, g.n);
    FILL(shorts, FLT_MAX);
    for (size_t c = 0; c < tris * 3; c++) {
        const uint32_t a = AT(mesh->corners, c), b = AT(mesh->corners, c - c % 3 + (c + 1) % 3); const float l = fabsf(AT(g, a) - AT(g, b));
        if (!AT(may, c / 3) || !(AT(g, a) * AT(g, b) < 0.f)) continue;
        AT(shorts, AT(same, a)) = leastf(AT(shorts, AT(same, a)), l);
        AT(shorts, AT(same, b)) = leastf(AT(shorts, AT(same, b)), l);
    }
    for (size_t v = 0; v < g.n; v++) { const float l = AT(shorts, AT(same, v)); if (l < FLT_MAX && fabsf(g.p[v]) < leastf(0.22f * l, snap)) g.p[v] = 0.f; }
    SIZED(&own, crossed, tris);
    LIST(Made, Mades);
    Mades made = {0};
    for (size_t t = 0; t < tris; t++) {
        const uint32_t *v = &mesh->corners.p[t * 3]; bool over = false, under = false;
        for (int k = 0; k < 3; k++) { over |= AT(g, v[k]) > 0.f; under |= AT(g, v[k]) < 0.f; }
        crossed.p[t] = AT(may, t) && over && under;
        many += crossed.p[t];
        for (int k = 0; crossed.p[t] && k < 3; k++) { const uint32_t a = v[k], b = v[(k + 1) % 3]; if (AT(g, a) * AT(g, b) < 0.f) PUSH(&own, made, ((Made){(uint64_t)(a < b ? a : b) << 32 | (a < b ? b : a), 0})); }
    }
    // A face beside it that is not meant gets the same point on the edge they share, or there would be a slit: by edge, 1, 2 and 4.
    Flags shared = {0}; Mades places = {0};
    SIZED(&own, shared, tris);
    FILL(shared, 0);
    for (size_t i = 0; i < made.n; i++) { const uint32_t a = AT(same, (uint32_t)(made.p[i].key >> 32)), b = AT(same, (uint32_t)made.p[i].key); PUSH(&own, places, ((Made){(uint64_t)(a < b ? a : b) << 32 | (a < b ? b : a), 0})); }
    if (places.n) qsort(places.p, places.n, sizeof *places.p, by_key);
    for (size_t t = 0; many && t < tris; t++) {
        const uint32_t *v = &mesh->corners.p[t * 3];
        for (int k = 0; !AT(may, t) && k < 3; k++) {
            const uint32_t a = v[k], b = v[(k + 1) % 3], p = AT(same, a), q = AT(same, b);
            if (!(AT(g, a) * AT(g, b) < 0.f) || !bsearch(&(Made){(uint64_t)(p < q ? p : q) << 32 | (p < q ? q : p), 0}, places.p, places.n, sizeof *places.p, by_key)) continue;
            shared.p[t] |= (uint8_t)(1 << k);
            PUSH(&own, made, ((Made){(uint64_t)(a < b ? a : b) << 32 | (a < b ? b : a), 0}));
        }
        if (shared.p[t] & (shared.p[t] - 1)) crossed.p[t] = 1;
    }
    if (!many) {
        *in = (Flags){0};
        SIZED(m, *in, tris);
        for (size_t t = 0; t < tris; t++) { float s = 0.f; for (int k = 0; k < 3; k++) s += withinf(AT(g, mesh->corners.p[t * 3 + (size_t)k]), -1.f, 1.f); in->p[t] = AT(may, t) && s > 0.f; }
        mem_close(&own);
        return;
    }
    OpenMids points = {0}, corners = {0}; Ids at = {0}, face = {0}; Flags is = {0};
    for (size_t v = 0; v < mesh->at.n; v++) PUSH(m, points, ((OpenMid){(uint32_t)v, (uint32_t)v, 0.f}));
    if (made.n) qsort(made.p, made.n, sizeof *made.p, by_key);
    size_t kept = 0;
    for (size_t i = 0; i < made.n; i++) {
        if (kept && made.p[kept - 1].key == made.p[i].key) continue;
        uint32_t a = (uint32_t)(made.p[i].key >> 32), b = (uint32_t)made.p[i].key;
        // From the same end for two edges that lie in one place, so that they are cut in one place.
        const Placed x = {AT(mesh->at, a), 0}, y = {AT(mesh->at, b), 0};
        if (by_place(&x, &y) > 0) { const uint32_t c = a; a = b; b = c; }
        made.p[kept++] = (Made){made.p[i].key, (uint32_t)points.n};
        PUSH(m, points, ((OpenMid){a, b, AT(g, a) / (AT(g, a) - AT(g, b))}));
    }
    #define CORNER(c, v) do { PUSH(m, corners, c); PUSH(m, at, v); } while (0)
    for (size_t t = 0; t < tris; t++) {
        const uint32_t *v = &mesh->corners.p[t * 3], c0 = (uint32_t)t * 3;
        if (shared.p[t] && !crossed.p[t]) {
            // One edge of it has a point more: from there to the corner across.
            const uint32_t k = shared.p[t] == 1 ? 0 : shared.p[t] == 2 ? 1 : 2, j = (k + 1) % 3, l = (k + 2) % 3, w = on_edge(made.p, kept, v[k], v[j]); const float a = AT(g, v[k]), b = AT(g, v[j]); const OpenMid mid = {c0 + k, c0 + j, a / (a - b)};
            CORNER(((OpenMid){c0 + k, c0 + k, 0.f}), v[k]); CORNER(mid, w); CORNER(((OpenMid){c0 + l, c0 + l, 0.f}), v[l]);
            CORNER(mid, w); CORNER(((OpenMid){c0 + j, c0 + j, 0.f}), v[j]); CORNER(((OpenMid){c0 + l, c0 + l, 0.f}), v[l]);
            for (int i = 0; i < 2; i++) { PUSH(m, face, (uint32_t)t); PUSH(m, is, 0); }
            continue;
        }
        if (!crossed.p[t]) {
            float s = 0.f;
            for (uint32_t k = 0; k < 3; k++) { CORNER(((OpenMid){c0 + k, c0 + k, 0.f}), v[k]); s += withinf(AT(g, v[k]), -1.f, 1.f); }
            PUSH(m, face, (uint32_t)t);
            PUSH(m, is, AT(may, t) && s > 0.f);
            continue;
        }
        // Either side of it, round in turn: three or four places.
        for (int side = 0; side < 2; side++) {
            OpenMid c[4]; uint32_t w[4]; size_t n = 0; const float s = side ? 1.f : -1.f;
            for (uint32_t k = 0; k < 3; k++) {
                const uint32_t j = (k + 1) % 3; const float a = AT(g, v[k]), b = AT(g, v[j]);
                if (a * s >= 0.f && n < 4) { c[n] = (OpenMid){c0 + k, c0 + k, 0.f}; w[n++] = v[k]; }
                if (a * b < 0.f && n < 4) { c[n] = (OpenMid){c0 + k, c0 + j, a / (a - b)}; w[n++] = on_edge(made.p, kept, v[k], v[j]); }
            }
            // The shorter way across.
            const bool other = n == 4 && ({ V3 p[4]; for (size_t k = 0; k < 4; k++) { const OpenMid *x = &AT(points, w[k]); p[k] = lerp(AT(mesh->at, x->a), AT(mesh->at, x->b), x->t); } len(sub(p[1], p[3])) < len(sub(p[0], p[2])); });
            for (size_t k = 1; k + 1 < n; k++) {
                const size_t q[3] = {other ? 1 : 0, other ? k + 1 : k, other ? (k + 2) % 4 : k + 1};
                for (int e = 0; e < 3; e++) CORNER(c[q[e]], w[q[e]]);
                PUSH(m, face, (uint32_t)t);
                PUSH(m, is, side && AT(may, t));
            }
        }
    }
    #undef CORNER
    const Hangs was = f->skin; const size_t old = mesh->at.n;
    const Mesh now = open_made(m, mesh, points, corners, at, face);
    f->skin = (Hangs){0};
    SIZED(m, f->skin, points.n);
    for (size_t v = 0; v < points.n; v++) f->skin.p[v] = open_hang_mixed(&AT(was, points.p[v].a), &AT(was, points.p[v].b), points.p[v].t);
    Morphs morphs = {0}; V3s by = {0};
    SIZED(&own, by, old);
    for (size_t i = 0; i < f->morphs.n; i++) {
        Morph x = {f->morphs.p[i].name, COPY_OF(m, f->morphs.p[i].moves)};
        FILL(by, v3(0.f, 0.f, 0.f));
        for (size_t k = 0; k < x.moves.n; k++) AT(by, x.moves.p[k].v) = x.moves.p[k].by;
        for (size_t v = old; v < points.n; v++) { const V3 d = lerp(AT(by, points.p[v].a), AT(by, points.p[v].b), points.p[v].t); if (len(d) > 1e-7f) PUSH(m, x.moves, ((Move){(uint32_t)v, d})); }
        PUSH(m, morphs, x);
    }
    f->mesh = now;
    f->morphs = morphs;
    *in = is;
    mem_close(&own);
}
void open_cut(Mem *m, Figure *f, Floats g, Flags may, float snap, Flags *in) { cut(m, f, g, may, snap, in); }
static const char GOES[] = "open goes";                       // by face: 1 it is meant, whole; 2 it may be cut
static const float SNAP = 0.003f;                            // metres
/// A box, by its middle; a face that lies on a side of the box is in it if what it is the skin of is.
static bool in_box(const Mesh *g, size_t t, Box3 b) {
    const Tri3 x = open_tri(g, t); const V3 c = mul(add(add(x.p[0], x.p[1]), x.p[2]), 1.f / 3.f), n = unit(open_face(g, t));
    for (int k = 0; k < 3; k++) {
        const float lo = c.c[k] - b.lo.c[k], hi = b.hi.c[k] - c.c[k];
        if (fabsf(n.c[k]) > 0.999f && (fabsf(lo) < 1e-5f || fabsf(hi) < 1e-5f)) { if (fabsf(lo) < 1e-5f ? n.c[k] > 0.f : n.c[k] < 0.f) return false; }
        else if (lo < 0.f || hi < 0.f) return false;
    }
    return true;
}
/// Cut along a plane, as far as the box goes.
static void sliced(Mem *m, Figure *f, int axis, float at, Box3 b) {
    const Mesh *g = &f->mesh; const Ids *goes = open_ids(g, GOES, BY_FACE); Flags may = {0}, in; Floats h = {0}; bool any = false;
    SIZED(m, may, faces_of(g));
    for (size_t t = 0; t < may.n; t++) {
        const Tri3 x = open_tri(g, t); bool in_ = (AT(*goes, t) & 2u) != 0;
        for (int k = 0; k < 3; k++) { const float lo = leastf(x.p[0].c[k], leastf(x.p[1].c[k], x.p[2].c[k])), hi = mostf(x.p[0].c[k], mostf(x.p[1].c[k], x.p[2].c[k])); in_ = in_ && lo <= b.hi.c[k] && hi >= b.lo.c[k] && (k != axis || (lo < at && hi > at)); }
        may.p[t] = in_;
        any |= in_;
    }
    if (!any) return;
    SIZED(m, h, g->at.n);
    for (size_t v = 0; v < h.n; v++) h.p[v] = g->at.p[v].c[axis] - at;
    cut(m, f, h, may, SNAP, &in);
}
/// A plank has points at its ends alone: near a ball it gets as many as it takes to be cut round.
static void finer(Mem *m, Figure *f, V3 at, float r) {
    enum { EACH = 7 };
    const Mesh *g = &f->mesh; const Ids *goes = open_ids(g, GOES, BY_FACE); const Box3 b = {sub(at, v3(r, r, r)), add(at, v3(r, r, r))}; bool coarse = false;
    for (size_t t = 0; t < faces_of(g) && !coarse; t++) {
        const Tri3 x = open_tri(g, t); bool in = (AT(*goes, t) & 2u) != 0; float l = 0.f;
        for (int k = 0; k < 3; k++) { in = in && leastf(x.p[0].c[k], leastf(x.p[1].c[k], x.p[2].c[k])) <= b.hi.c[k] && mostf(x.p[0].c[k], mostf(x.p[1].c[k], x.p[2].c[k])) >= b.lo.c[k]; l = mostf(l, len(sub(x.p[k], x.p[(k + 1) % 3]))); }
        coarse = in && l > r;
    }
    if (coarse) for (int k = 0; k < 3; k++) for (int i = 0; i < EACH; i++) sliced(m, f, k, at.c[k] + r * (2.f * (float)i / (float)(EACH - 1) - 1.f), b);
}
OpenWhy open_split(Mem *m, Figure *f, const OpenWhat *w, unsigned threads, Flags *in) {
    const size_t tris = faces_of(&f->mesh); Ids mat; const Words mats = open_mats(f, &mat); const Ids *part = open_ids(&f->mesh, "part", BY_FACE);
    if (f->mesh.corners.n != tris * 3 || f->skin.n != f->mesh.at.n) return "it is not of triangles that hang on bones";
    Flags whole = {0}, may = {0}, limb = {0}; bool boned = false;
    SIZED(m, whole, tris);
    FILL(whole, w->names.n ? 0 : 1);
    SIZED(m, may, tris);
    for (size_t i = 0; i < w->names.n; i++) {
        const char *name = w->names.p[i]; const size_t piece = of_name(w->piece_names, name), s = of_name(mats, name); bool is = false;
        if (rig_joint(f, name) != NO_BONE) { boned = is = true; }
        if (piece < w->piece_names.n && w->pieces.n == tris) { is = true; for (size_t t = 0; t < tris; t++) whole.p[t] |= AT(w->pieces, t) == piece; }
        else if (s < mats.n) { is = true; for (size_t t = 0; t < tris; t++) whole.p[t] |= t < mat.n && mat.p[t] == s; }
        if (!is) return unknown(m, f, mats, w, name);
    }
    for (size_t t = 0; t < tris; t++) may.p[t] = (!part || part->p[t] < w->parts) && (boned || whole.p[t]);
    // A face named by its stuff is not cut where a bone's hold ends: that is asked of the others alone.
    Asked a = {.f = f, .w = w};
    if (boned) { limb = open_limb(m, f, w->names); a.limb = &limb; }
    if (boned && w->names.n) for (size_t t = 0; t < tris; t++) if (whole.p[t] && !(w->boxed || w->round)) may.p[t] = 0;
    if (!boned && !w->boxed && !w->round) { *in = may; }
    else {
        // Which faces are whole ones, and which may be cut, has to go along with it.
        Mesh with = f->mesh; Data d = {.kind = OF_U32}; Ids all = {0};
        with.layers = COPY_OF(m, with.layers);
        d.u32 = (Ids){0};
        SIZED(m, d.u32, tris);
        for (size_t t = 0; t < tris; t++) d.u32.p[t] = (uint32_t)(boned && whole.p[t] && !may.p[t] && (!part || part->p[t] < w->parts)) | (may.p[t] ? 2u : 0u);
        open_layer(m, &with, GOES, BY_FACE, d);
        f->mesh = with;
        if (w->boxed) for (int k = 0; k < 3; k++) { sliced(m, f, k, w->box.lo.c[k], w->box); sliced(m, f, k, w->box.hi.c[k], w->box); }
        if (w->round) finer(m, f, w->at, w->r);
        all = *open_ids(&f->mesh, GOES, BY_FACE);
        may = (Flags){0};
        SIZED(m, may, all.n);
        for (size_t t = 0; t < all.n; t++) may.p[t] = (all.p[t] & 2u) && (!w->boxed || in_box(&f->mesh, t, w->box));
        if (boned || w->round) {
            SIZED(m, a.g, f->mesh.at.n);
            share(a.g.n, 4096, threads, ask_some, &a);
            cut(m, f, a.g, may, boned ? FLT_MAX : SNAP, in);
            all = *open_ids(&f->mesh, GOES, BY_FACE);
        } else *in = may;
        for (size_t t = 0; t < in->n; t++) in->p[t] |= AT(all, t) & 1u;
        size_t k = 0;
        for (size_t i = 0; i < f->mesh.layers.n; i++) if (strcmp(f->mesh.layers.p[i].name, GOES)) f->mesh.layers.p[k++] = f->mesh.layers.p[i];
        f->mesh.layers.n = k;
    }
    size_t n = 0;
    for (size_t t = 0; t < in->n; t++) n += in->p[t] != 0;
    if (!n) return w->names.n == 1 ? rig_words(m, "nothing hangs on \"%s\"%s", w->names.p[0], w->boxed || w->round ? " there" : "") : "there is nothing of it at that place";
    return NULL;
}
