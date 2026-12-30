// A beast to be painted: src/tex/hide.rs, `Beast`. The rows of numbers themselves are c/stuff/pelt.c's.
#include "beast/pelt.h"
#include "beast/work.h"
#include <math.h>

static void *room(Mem *m, size_t size) { size_t cap = 0; return mem_grow(m, NULL, &cap, 1, size); }

typedef struct { BeastHide hide; Pelt pelt; } BeastPelt;

static PeltLie lie_of(const void *of, V3 q, V3 n) { Whereabouts w = beast_lie(of, q, n).at; return (PeltLie){w.over, w.down, w.tail, w.along, w.head}; }
static V3 placed(const void *of, V3 q) { const BeastHide *h = of; return beast_of_place(&h->head, q); }
static void leather(const void *of, V3 q, float out[2]) { Row2 l = beast_leather(of, q); out[0] = l.c[0]; out[1] = l.c[1]; }
static float ear_deep(const void *of, V3 q) { const BeastHide *h = of; return beast_ear_deep(&h->head, q); }
static float in_ear(const void *of, V3 q) { const BeastHide *h = of; return beast_in_ear(&h->head, q); }
static V3 at_eye(const void *of, V3 q) { const BeastHide *h = of; return beast_at_eye(&h->head, q); }
static float in_eye(const void *of, V3 q) { const BeastHide *h = of; return beast_in_eye(&h->head, q); }
static float coat_at(const void *of, V3 q, V3 in_head) { const BeastHide *h = of; return beast_coat_at(&h->plan, q, in_head); }
static float between(const void *of, V3 q) { return beast_between(of, q); }
static void lock(const void *laid, V3 p, V3 n, float long_, float out[5]) { Row5 r = strewn_lock(laid, p, n, long_); copy(out, r.c, sizeof r.c); }
static void scale(const void *laid, V3 p, V3 n, float out[4]) { Row4 r = strewn_scale(laid, p, n); copy(out, r.c, sizeof r.c); }
static void nap(const void *laid, V3 p, V3 n, float out[4]) { Row4 r = nap_on(laid, p, n); copy(out, r.c, sizeof r.c); }

bool beast_painted(Mem *m, const RBeastRecipe *r, RBeast *out, const char **why) {
    BeastPelt *p = room(m, sizeof *p);
    if (!beast_hide(m, r, &p->hide, why)) return false;
    RBeastRecipe *own = room(m, sizeof *own);
    *own = *r;
    own->shapes = (RTexts){0};
    own->strands = false;
    const BeastHide *h = &p->hide;
    const BeastSkull *k = &h->head.of;
    BeastFoot foot = h->plan.foot;
    p->pelt = (Pelt){.of = h, .lie = lie_of, .of_place = placed, .leather = leather, .ear_deep = ear_deep, .in_ear = in_ear, .at_eye = at_eye, .in_eye = in_eye, .coat_at = coat_at, .between = between,
        .lock = lock, .scale = scale, .nap = nap, .size = h->size, .ear_out = beast_ear_axes(&h->head).c[2], .ball = beast_ball(&h->head), .fang = k->fang, .ear = k->ear_size[0], .eye = k->ball, .lids = k->lids.c[0],
        .toed = foot.is == FOOT_PAW || foot.is == FOOT_TALON, .toe = foot.toe, .kind = h->plan.kind->name};
    *out = (RBeast){.of = own, .made = p};
    return true;
}
const Pelt *beast_pelt(const void *bodies, const RBeast *of) {
    (void)bodies;
    const BeastPelt *p = of->made;
    return p ? &p->pelt : NULL;
}

static StrewnLike like_scales(const void *of, V3 p, V3 n) {
    const BeastHide *h = of;
    V3 q = {{p.c[0] / h->size, p.c[1] / h->size, p.c[2] / h->size}};
    return (StrewnLike){beast_scale(h, p), beast_lie(h, q, n).way};
}
static StrewnLike like_locks(const void *of, V3 p, V3 n) {
    const BeastHide *h = of;
    BeastHair x = beast_hair(h, p, n);
    return (StrewnLike){withinf(x.long_ * 0.30f, 0.0085f * h->size, 0.034f * h->size), x.way};
}
static NapLike like_nap(const void *of, V3 p, V3 n) {
    BeastHair x = beast_hair(of, p, n);
    return (NapLike){x.way, x.long_};
}
const void *beast_strew(const void *bodies, Mem *m, const RBeast *of, PeltRow row, V3s at, Tris tris, Floats px, unsigned threads) {
    (void)bodies;
    const BeastPelt *p = of->made;
    if (!p) return NULL;
    const BeastHide *h = &p->hide;
    uint32_t seed = of->of->seed;
    if (row == PELT_NAP) {
        // A larger beast's hair is no thicker, but is seen from further off.
        Nap *n = room(m, sizeof *n);
        *n = nap_over(m, at, tris, (NapAsk){like_nap, h}, px, 0.00055f * sqrtf(withinf(h->size, 0.25f, 2.5f)), seed, threads);
        return n;
    }
    bool scales = row == PELT_SCALES;
    Strewn *s = room(m, sizeof *s);
    *s = strewn_over(m, at, tris, (Flags){0}, (StrewnAsk){scales ? like_scales : like_locks, h}, scales ? 1.6f : PELT_LONG, seed, threads);
    if (!scales) strewn_as_locks(m, s, PELT_LONG, threads);
    return s;
}

bool beast_looks(const RBeast *of, LooksBeast *out) {
    const BeastPelt *p = of->made;
    if (!p) return false;
    const BeastPlan *n = &p->hide.plan;
    *out = (LooksBeast){.of = *of, .kind = of->of->kind, .height = of->of->height, .fur = of->of->fur, .ear = n->skull.ear_size[0], .old = n->old, .ball = beast_ball(&p->hide.head), .whisk = n->skull.whisk, .claws = n->foot.is == FOOT_WEB ? 0.f : n->claws,
        .horns = n->horns, .mane = n->mane, .foot = n->foot.is == FOOT_PAW ? LOOKS_PAW : n->foot.is == FOOT_TALON ? LOOKS_TALON : n->foot.is == FOOT_HOOF ? LOOKS_HOOF : n->foot.is == FOOT_CLOVEN ? LOOKS_CLOVEN : LOOKS_BARE,
        .horned = n->kind->horns.n > 0 || n->kind->has_crest, .winged = n->has_wing, .brush = n->brush.n > 0 || n->skull.beard > 0.f, .cover = (LooksCover)n->kind->cover, .eye = beast_globe(n, &p->hide.head, (float)of->of->height), .eye_at = beast_globe_at(&p->hide.head, (float)of->of->height)};
    return true;
}
