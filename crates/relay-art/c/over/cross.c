// What a cloth hung from a line of places goes through: a sleeve that comes down beside the body in a clip comes through it, and nothing else
// asks after that. src/rig/cross.rs in C.
#include <ctype.h>
#include "over/in.h"

enum { TIMES = 6 };                                          // poses of a clip that are looked at
/// As long as this, metres, a line where two things meet is seen; and so long it is a fault in a shawl. A cape's side may brush an arm.
static const float SEEN[2] = {0.03f, 0.10f};

/// The worst of them: how long the line is where the two meet, which face of the other it is, the clip (NULL: at rest) and its second.
typedef struct { bool is; float long_; uint32_t face; const char *clip; float at; } Cut;
typedef struct { const Tris *tris; const Bvh *tree; const Ids *own, *others; V3s at; Ids met; Floats long_; } Meeting;
static void meet_some(void *of, size_t from, size_t to) {
    Meeting *w = of;
    for (size_t i = from; i < to; i++) {
        Tri3 t = tri_at(w->at, AT(*w->tris, AT(*w->own, i)));
        Hit h;
        AT(w->met, i) = NO_POINT;
        if (!bvh_between(w->tree, t.p[0], t.p[1], &h) && !bvh_between(w->tree, t.p[1], t.p[2], &h) && !bvh_between(w->tree, t.p[2], t.p[0], &h)) continue;
        // About as much of the line as is in a face; and the cloth has two sides.
        w->met.p[i] = AT(*w->others, h.tri);
        AT(w->long_, i) = sqrtf(len(side_out(&t))) / 2.f;
    }
}
typedef struct { uint32_t part; float long_; uint32_t face; } Through;
LIST(Through, Throughs);
/// What it goes through most, by part.
static bool looked(const Tris *tris, const Ids *own, const Ids *others, const Ids *part, V3s at, unsigned threads, Cut *out) {
    Mem m;
    mem_open(&m);
    Tris over = {0};
    SIZED(&m, over, others->n);
    for (size_t i = 0; i < over.n; i++) over.p[i] = AT(*tris, others->p[i]);
    Bvh tree = tree_of(&m, at, over, threads);
    Meeting w = {.tris = tris, .tree = &tree, .own = own, .others = others, .at = at};
    SIZED(&m, w.met, own->n);
    SIZED(&m, w.long_, own->n);
    share(own->n, 128, threads, meet_some, &w);
    Throughs by = {0};
    for (size_t i = 0; i < own->n; i++) {
        uint32_t t = w.met.p[i];
        if (t == NO_POINT) continue;
        size_t e = 0;
        while (e < by.n && by.p[e].part != AT(*part, t)) e++;
        if (e == by.n) PUSH(&m, by, (Through){AT(*part, t), 0.f, t});
        by.p[e].long_ += w.long_.p[i];
    }
    const Through *b = NULL;
    // The last part of those alike.
    for (size_t e = 0; e < by.n; e++) { const Through *a = &by.p[e]; if (!b || rank(a->long_) > rank(b->long_) || (rank(a->long_) == rank(b->long_) && a->part > b->part)) b = a; }
    if (b) *out = (Cut){.is = true, .long_ = b->long_, .face = b->face};
    bool is = b != NULL;
    mem_close(&m);
    return is;
}
static Cut worst_of(Mem *m, const Figure *f, const Ids *part, uint32_t k, unsigned threads) {
    Ids worn = dress_layer(&f->mesh, "worn"), own = {0}, others = {0};
    Tris tris = dress_tris(m, &f->mesh);
    for (size_t t = 0; t < tris.n; t++) {
        uint32_t p = AT(*part, t);
        if (p == k) PUSH(m, own, (uint32_t)t);
        else if (!worn.n ? p == 0 : AT(worn, t) > 0 ? worn.p[t] % 2 == 0 : p == 0) PUSH(m, others, (uint32_t)t);
    }
    Cut o = {0}, c;
    if (!own.n || !others.n) return o;
    if (looked(&tris, &own, &others, part, f->mesh.at, threads, &c)) o = c;
    for (size_t q = 0; q < f->clips.n; q++) {
        const Clip *l = &f->clips.p[q];
        size_t step = every_of(l->frames.n, TIMES);
        for (size_t i = 0; i < l->frames.n; i += step) {
            Mem own_;
            mem_open(&own_);
            if (looked(&tris, &own, &others, part, rig_posed(&own_, f, l->frames.p[i], morphs_at(l, i), threads), threads, &c) && (!o.is || c.long_ > o.long_)) { o = c; o.clip = l->name; o.at = (float)i / l->fps; }
            mem_close(&own_);
        }
    }
    return o;
}

static bool of_any(Text s, const char *const *all, size_t n) {
    for (size_t i = 0; i < n; i++) {
        size_t l = strlen(all[i]), k = 0;
        while (k < l && k < s.n && tolower((unsigned char)s.p[k]) == all[i][k]) k++;
        if (k == l) return true;
    }
    return false;
}
/// Whether a line of places is that of a shawl: round behind the neck, from the one arm to the other.
bool cross_shawl(RTexts along, double long_) {
    static const char *const ARM[4] = {"upperarm", "lowerarm", "hand", "clavicle"}, *const BACK[3] = {"neck", "spine", "head"};
    if (along.n < 3 || !(long_ < 0.8) || !of_any(along.p[0], ARM, 4) || !of_any(along.p[along.n - 1], ARM, 4)) return false;
    for (size_t i = 1; i + 1 < along.n; i++) if (of_any(along.p[i], BACK, 3)) return true;
    return false;
}

bool cross_hung(Mem *m, const Figure *f, const CrossHung *hung, size_t many, ClothSaid *out, unsigned threads) {
    Ids part = dress_layer(&f->mesh, "part"), mats = dress_layer(&f->mesh, "mat");
    *out = (ClothSaid){.settled = true};
    if (!part.n) return false;
    for (size_t i = 0; i < many; i++) {
        size_t k = hung[i].part;
        const char *name = k < f->parts.n && f->parts.p[k][0] ? f->parts.p[k] : "a hung cloth";
        bool round_ = cross_shawl(hung[i].hang->along, hung[i].hang->h);
        float size = dress_size(m, f);
        const char *instead = round_ ? "cloth.wear(\"shawl\", on=f): it lies round the shoulders, crosses in front and goes with the arms"
            : "hang it clear of the arms: along= places further in or with an offset out; for what is worn there are cloth.wear(\"shawl\") and cloth.wear(\"apron\")";
        Cut c = worst_of(m, f, &part, (uint32_t)k, threads);
        if (c.is && c.long_ > SEEN[0] * size) {
            uint32_t v = AT(f->mesh.corners, AT(f->mesh.from, c.face)), p = AT(part, c.face);
            const char *what = p < f->parts.n && f->parts.p[p][0] ? f->parts.p[p] : mats.n && AT(mats, c.face) < f->mats.n ? f->mats.p[mats.p[c.face]] : "the body";
            const char *when = c.clip ? rig_words(m, "in %s at %.2f s", c.clip, (double)c.at) : "at rest";
            PUSH(m, out->findings, (ClothFinding){rig_words(m, "%s, a cloth.hang(), goes through %s along %.0f cm %s, near %s", name, what, (double)(c.long_ * 100.f), when, AT(f->joints, AT(f->skin, v).c[0].bone).name), instead, round_ && c.long_ > SEEN[1] * size});
        } else if (round_) PUSH(m, out->findings, (ClothFinding){rig_words(m, "%s, a cloth.hang() from one arm behind the neck to the other, ends behind the back: nothing of it closes in front", name), instead, false});
    }
    return out->findings.n > 0;
}
