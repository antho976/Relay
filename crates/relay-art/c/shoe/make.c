// What a recipe says of a pair, as a shoe's measures; the upper with all that is sewn on it; what each of its points hangs on; and how it lies with
// what else is worn. The C of src/rig/shoe/mod.rs.
#include "human/grow.h"
#include "shoe/in.h"

#define THROAT 0.615f                /* where laces begin, as a share of a shoe's length */
#define SHARED 0.08f                 /* the most of a thigh boot that goes with the other thigh: what keeps its edge on the skin */

static const char *zero_ended(Mem *m, Text t) {
    size_t cap = 0;
    char *o = mem_grow(m, NULL, &cap, t.n + 1, 1);
    copy(o, t.p, t.n);
    return o;
}
static bool is_text(Text t, const char *w) { return t.n == strlen(w) && !memcmp(t.p, w, t.n); }
static const ShoeKind *kind_of(Text t) {
    for (int i = 0; i < SHOE_KINDS; i++) {
        const ShoeKind *k = &shoe_KINDS[i];
        if (is_text(t, k->name)) return k;
        for (int a = 0; a < 3; a++) if (k->also[a] && is_text(t, k->also[a])) return k;
    }
    return NULL;
}
static float real(RRealOpt x, float usual) { return x.is ? (float)x.v : usual; }
/// A material that was said, or what its kind has; NULL for that of the whole.
static const char *said(Mem *m, RTextOpt x, const char *usual) { return x.is ? zero_ended(m, x.v) : usual; }

bool shoe_close(const RShoesRecipe *r, float *high) {
    const ShoeKind *w = kind_of(r->kind);
    if (!w) return false;
    const float post = real(r->heel, w->heel) - real(r->sole, w->sole) - real(r->platform, 0.f);
    *high = mostf(real(r->high, w->high), 0.f);
    return w->slim > 0.f || post > SHOE_HIGH;
}

// ---- its measures
static Design design(const RShoesRecipe *r, const ShoeKind *w, float k) {
    const bool lugs = r->lugs.is ? r->lugs.v : w->lugs;
    const float sole = real(r->sole, w->sole * k), slouch = real(r->slouch, w->slouch);
    Design d = {
        // Elastic is for what ends over the ankle: higher up it is a boot with a leg.
        .cut = w->cut == SHOE_GUSSET && r->high.is && r->high.v > 0.34 ? SHOE_TALL : w->cut, .sole = sole,
        // A bare foot is flat, and so is what it stands on, but for a high heel.
        .heel = w->cut == SHOE_OPEN && !shoe_tall(w) ? sole : mostf(real(r->heel, w->heel * k), sole),
        .spring = (w->cut == SHOE_OPEN ? 0.f : w->cut == SHOE_TURNED ? 0.003f : 0.0075f) * k, .room = {w->room[0] * k, w->room[1] * k},
        .loose = real(r->loose, w->loose * k) + 0.006f * k * slouch, .slouch = slouch, .welt = w->welt * k, .stitch = r->stitch, .lugs = lugs ? leastf(0.0052f * k, sole * 0.5f) : 0.f, .draw = 1.f, .slim = w->slim,
        .laces = r->laces.is ? r->laces.v : w->laces, .straps = r->straps.is ? r->straps.v : w->straps, .cap = r->cap.is ? r->cap.v : w->cap, .cuff = real(r->cuff, 0.f),
        .fine = 0.0088f * k / sqrtf(withinf((float)r->fine, 0.3f, 3.f)), .thick = (w->cut == SHOE_TURNED ? 0.0024f : 0.0030f - 0.0014f * w->slim) * k};
    d.block = d.heel > sole + 0.0045f * k;
    static const struct { const char *name; float ahead, toe[3], taper[2], lean; } TOES[3] = {
        {"pointed", 0.026f, {0.02f, 1.55f, 0.20f}, {0.42f, 0.34f}, 0.14f}, {"almond", 0.017f, {0.10f, 1.85f, 0.36f}, {0.34f, 0.22f}, 0.17f}, {"square", 0.011f, {0.62f, 3.4f, 1.15f}, {0.20f, 0.10f}, 0.14f}};
    float ahead = 0.0105f;
    d.toe[0] = 0.18f; d.toe[1] = 2.3f; d.toe[2] = 0.62f; d.taper[0] = 0.22f; d.taper[1] = 0.10f; d.lean = 0.20f;
    for (int i = 0; i < 3; i++) if (r->toe.is ? is_text(r->toe.v, TOES[i].name) : !strcmp(w->toe, TOES[i].name)) {
        ahead = i == 0 && w->cut == SHOE_TURNED ? 0.020f : TOES[i].ahead;
        memcpy(d.toe, TOES[i].toe, sizeof d.toe);
        memcpy(d.taper, TOES[i].taper, sizeof d.taper);
        d.lean = TOES[i].lean;
    }
    d.ahead = ahead * k + real(r->ahead, 0.f);
    return d;
}
/// It on a high heel, when it is one on this foot, flat on its floor.
static bool stood(Mem *m, Design *d, const RShoesRecipe *r, const ShoeKind *w, const Foot *foot, const char **why) {
    const float k = foot->k;
    ShoeShape shape = w->shape;
    if (r->shape.is) for (int i = 0; i < SHOE_SHAPES; i++) if (is_text(r->shape.v, shoe_SHAPES[i])) { shape = (ShoeShape)i; break; }
    const float platform = real(r->platform, w->platform * k), drop = d->heel - d->sole - platform;
    if ((w->cut == SHOE_OPEN && !shoe_tall(w)) || drop <= SHOE_HIGH * k) {
        // What only a high heel has does not go unsaid.
        const char *word = r->shape.is ? "shape" : r->platform.is ? "platform" : shoe_tall(w) ? "heel" : NULL;
        if (!word) return true;
        *why = shoe_say(m, "`%s` is of a high heel, which is one that is %.3f m or more over what is under the ball of this foot: say heel=%.3f or more, or %s", word, (double)(SHOE_HIGH * k),
            (double)(ceilf((d->sole + platform + SHOE_HIGH * k) * 1000.f) / 1000.f + 0.001f), !shoe_tall(w) ? "leave it out" : shoe_open(w) ? "take the flat one: sandal" : "take a flat kind: shoe, ankle, riding");
        return false;
    }
    if (r->lift.is) { *why = "a high heel says by itself how much higher the body stands: leave `lift` out, or say heel= and platform="; return false; }
    Arch arch;
    float most_;
    if (!shoe_arch(m, foot, drop, 0.13f, &arch, &most_)) {
        most_ = floorf((most_ + d->sole + platform) * 1000.f) / 1000.f;
        *why = shoe_say(m, "this foot, %.3f m long, cannot stand in a heel of %.3f m: at most heel=%.3f, or a platform=%.3f under the ball", (double)foot->long_, (double)d->heel, (double)most_,
            (double)(ceilf((d->heel - most_ + platform) * 1000.f) / 1000.f));
        return false;
    }
    d->stands = true;
    d->stand = (Stand){.shape = shape, .arch = arch, .floor = platform - shoe_arch_lowest(&arch, d->sole), .platform = platform, .covered = d->welt < 0.002f * k && shape != SHOE_STACKED};
    d->heel = d->sole;
    d->block = false;
    d->spring = 0.f;
    return true;
}
static Top top_new(const Last *l, const Design *d, float high) {
    const Foot *f = &l->foot;
    const float k = f->k, z = shoe_foot_height(f, high), low = 1.f - ease((high - 0.02f) / 0.10f);
    // A low one is higher over the instep than at the sides, under the ankle's bones; a tall one higher in front.
    const float tall = ease((high - 0.45f) / 0.3f), back = z + (0.002f * low - 0.012f * tall) * k;
    float front = z + (0.016f * low + 0.014f * tall) * k;
    // Laces need some way up the instep, which on a long foot under a short leg is above that.
    if (d->laces) front = mostf(front, shoe_up(l, THROAT, 0.046f * k));
    // Over the roots of the toes in front; behind as high as holds it on.
    if (d->cut == SHOE_COURT) return (Top){shoe_up(l, 0.765f, 0.f) + high * k * 0.2f, shoe_seat(l, l->y0) + (0.056f + high * 0.2f) * k, 0.0085f * k};
    return (Top){front, back, (0.011f * low + 0.003f) * k};
}

// ---- a closed shoe: its upper with what is sewn on it, on its sole
typedef struct { const Last *l; Top top; float k, ll, lo, hi; } Lines;
#define LINE(name) static float name(const void *of, V3 p)
#define THIS const Lines *w = of; const Last *l = w->l; const float k = w->k
static float share_y(const Lines *w, float s) { return w->l->y0 + w->ll * s; }
static float axis(const Last *l, float z) { return shoe_foot_axis(&l->foot, z).c[1]; }
static float over(const Last *l, V3 p) { return p.c[2] - shoe_seat(l, p.c[1]); }
LINE(below) { const Lines *w = of; const float c = (p.c[1] - w->lo) / mostf(w->hi - w->lo, 1e-4f); return shoe_top_at(&w->top, c) - p.c[2]; }
/// A cap over the toes, a strip or a counter behind.
LINE(cap) { const Lines *w = of; return p.c[1] - share_y(w, 0.795f) + 2.6f * p.c[0] * p.c[0] / w->k; }
LINE(counter) { THIS; return fitted_least(share_y(w, 0.245f) - 0.32f * (over(l, p) - 0.02f * k) - p.c[1], 0.056f * k - over(l, p) - 0.25f * (p.c[1] - l->y0), 0.018f * k); }
LINE(quarter) {
    THIS;
    // How far to a side of the middle of its front a place is; far behind it, where there is no front. Its front edge goes from the sole up and forwards to
    // the throat.
    const float aside = fabsf(p.c[0] - shoe_middle(l, p.c[1], p.c[2])) + mostf(axis(l, p.c[2]) - 0.004f * k - p.c[1], 0.f) * 6.f;
    return fitted_least(share_y(w, 0.44f) + w->ll * 0.175f * ease(over(l, p) / (0.060f * k)) - p.c[1], aside - shoe_gap(l, p), 0.006f * k);
}
LINE(vamp) { THIS; return p.c[1] - (axis(l, p.c[2]) + 0.012f * k) - 1.15f * (over(l, p) - 0.050f * k) + 0.012f * k; }
LINE(strip) { THIS; return 0.0105f * k - (fabsf(p.c[0] - shoe_middle(l, p.c[1], p.c[2])) + mostf(p.c[1] - axis(l, p.c[2]) + 0.020f * k, 0.f) * 6.f); }
LINE(band) { const Lines *w = of; const float d = below(of, p); return d > 0.09f * w->k ? -0.05f * w->k : 0.042f * w->k - d; }
/// All but the elastic at the sides, from the top down to over the sole, wider above.
LINE(beside_gusset) {
    THIS;
    const float c = p.c[1] - axis(l, p.c[2]) - 0.004f * k, wide = 0.012f * k + 0.10f * mostf(over(l, p) - 0.052f * k, 0.f);
    return -fitted_least(wide - fabsf(c), over(l, p) - 0.052f * k, 0.012f * k);
}
/// A soft shoe's leg goes over its instep from the inner side, and shuts on the outer one.
LINE(flap) {
    THIS;
    const V3 c = shoe_foot_axis(&l->foot, p.c[2]);
    const float a = atan2f(p.c[0] - c.c[0], p.c[1] - c.c[1]), e = share_y(w, 0.46f) + w->ll * 0.15f * ease(over(l, p) / (0.060f * k)) - p.c[1];
    return fitted_least(e, leastf(0.75f - a, a + 1.9f) * 0.045f * k, 0.006f * k);
}
/// A zip up the inner side, from the waist of the foot to under the top.
LINE(beside) {
    THIS;
    const V3 c = shoe_foot_axis(&l->foot, p.c[2]);
    const float across = fabsf(p.c[1] - c.c[1] + 0.004f * k) + mostf(p.c[0] - c.c[0], 0.f) * 6.f;
    return fitted_least(0.0052f * k - across, fitted_least(p.c[2] - l->foot.ankle.c[2] + 0.004f * k, below(of, p) - 0.0042f * k, 0.002f * k), 0.002f * k);
}
LINE(zip) { const Lines *w = of; return beside(of, p) - 0.0026f * w->k; }
LINE(halves) { THIS; return p.c[1] - axis(l, p.c[2]) + 0.004f * k; }

static void sew(Mem *m, FittedBits *o, const Sheet *s, Side g, float at, float k) {
    Mem own;
    mem_open(&own);
    const SpotsList lines = shoe_sheet_line(&own, s, g, at);
    for (size_t i = 0; i < lines.n; i++) fitted_stitches(m, o, AT(lines, i), 0.0031f * k, 0.0015f * k, 0.00048f * k, 0.f);
    mem_close(&own);
}
/// Its straps: the first round the ankle, the last near the top, the others between.
static void straps(Mem *m, FittedBits *o, const Last *l, const Design *d, Top top) {
    if (!d->straps) return;
    const Foot *f = &l->foot;
    const float k = f->k, wide = 0.0165f * k;
    Mem own;
    mem_open(&own);
    const FittedWay w = shoe_front(&own, l, top.front);
    const V3 ax = shoe_foot_axis(f, top.back);
    const float last = mostf(leastf(top.front, top.back) - 0.024f * k - d->cuff, f->ankle.c[2]);
    for (uint32_t i = 0; i < d->straps; i++) {
        const float t = d->straps == 1 ? 0.f : (float)i / (float)(d->straps - 1), low = f->ankle.c[2] + 0.014f * k;
        if (last > low + 0.012f * k) {
            const float z = low + (last - low) * t;
            const V3 a = shoe_meet(l, shoe_foot_axis(f, z + 0.010f * k * (1.f - t)), v3(0.f, 1.f, 0.f), NULL, 0.16f * k), b = shoe_meet(l, shoe_foot_axis(f, z - 0.006f * k * (1.f - t)), v3(0.f, -1.f, 0.f), NULL, 0.16f * k);
            shoe_strapped(m, o, l, a, b, NULL, wide, 0.0044f * k, d->stitch);
            continue;
        }
        // Over the instep, from the sole on one side to the sole on the other, beside each other all the way.
        const float ahead = 0.030f * (float)i * k, s = fitted_way_long(&w) - 0.018f * k - ahead;
        if (i > 0 && s < 0.03f * k) break;
        shoe_strapped(m, o, l, fitted_way_at(&w, s).at, v3(ax.c[0], ax.c[1] - 0.012f * k + ahead, shoe_seat(l, ax.c[1] + ahead) + 0.004f * k), (const float[2]){-1.75f, 1.75f}, wide, 0.0044f * k, d->stitch);
    }
    mem_close(&own);
}
static void closed(Mem *m, FittedBits *o, const Last *l, const Design *d, Top top, float ends[2], unsigned threads) {
    static const FittedOf TRIM = FIT_TRIM, UPPER = FIT_UPPER, METAL = FIT_METAL;
    Mem own;
    mem_open(&own);
    const float k = l->foot.k, near = 0.0024f * k;
    Sheet s = shoe_sheet(&own, l, top, d->fine, threads);
    V3s line = {0};
    for (size_t i = 0; i < s.foot.n; i++) PUSH(&own, line, AT(s.pts, AT(s.foot, i)).p);
    Lines w = {.l = l, .top = top, .k = k, .ll = l->y1 - l->y0, .lo = FLT_MAX, .hi = -FLT_MAX};
    for (size_t i = 0; i < s.top.n; i++) { const float y = AT(s.pts, AT(s.top, i)).p.c[1]; w.hi = mostf(w.hi, y); w.lo = leastf(w.lo, y); }
    struct { Side g; int rows; } seams[8];
    size_t n = 0;
#define G(f) ((Side){&w, f})
#define PIECE(f, thick, of, rows_) do { shoe_sheet_piece(&own, &s, l, G(f), thick, of); SPOT(seams, n).g = G(f); SPOT(seams, n).rows = rows_; n++; } while (0)
    switch (d->cut) {
    case SHOE_LACED:
        if (d->cap) PIECE(cap, 0.0013f * k, &TRIM, 2);
        PIECE(quarter, 0.0015f * k, NULL, 2);
        PIECE(counter, 0.0012f * k, &TRIM, 1);
        break;
    case SHOE_GUSSET:
        FILL(s.of, FIT_ELASTIC);
        shoe_sheet_piece(&own, &s, l, G(beside_gusset), 0.0014f * k, &UPPER);
        if (d->stitch) sew(m, o, &s, G(beside_gusset), near, k);
        if (d->cap) PIECE(cap, 0.0013f * k, &TRIM, 2);
        PIECE(counter, 0.0012f * k, &TRIM, 1);
        break;
    case SHOE_TALL:
        PIECE(vamp, 0.0013f * k, NULL, 2);
        if (d->cap) PIECE(cap, 0.0013f * k, &TRIM, 2);
        PIECE(strip, 0.0012f * k, &TRIM, 1);
        if (d->cuff <= 0.f) PIECE(band, 0.0012f * k, &TRIM, 1);
        break;
    case SHOE_TURNED: PIECE(flap, 0.0016f * k, NULL, 1); break;
    case SHOE_COURT: if (d->cap) PIECE(cap, 0.0011f * k, &TRIM, 1); break;
    case SHOE_SLEEK:
        shoe_sheet_hold(&own, &s, l, G(halves));
        PIECE(zip, 0.0007f * k, &METAL, 1);
        SPOT(seams, n - 1).g = G(beside);
        if (d->cap) PIECE(cap, 0.0011f * k, &TRIM, 1);
        break;
    case SHOE_OPEN: break;
    }
    if (d->stitch && (d->cut == SHOE_COURT || d->cut == SHOE_SLEEK)) sew(m, o, &s, G(below), 0.0030f * k, k);
    if (d->stitch) for (size_t j = 0; j < n; j++) for (int i = 0; i < SPOT(seams, j).rows; i++) sew(m, o, &s, SPOT(seams, j).g, near * (1.f + (float)i * 1.1f), k);
    shoe_sheet_onto(m, &s, l, o, d->thick, leastf(0.055f * k, (top.back - shoe_seat(l, l->y0)) * 0.6f), FIT_UPPER, FIT_LINING);
    if (!d->stands || d->welt > 0.0015f * k) shoe_sole(m, o, l, d, line); else shoe_thin(m, o, l, d, line);
    if (d->stands) shoe_post(m, o, l, d, line);
    ends[0] = w.lo;
    ends[1] = w.hi;
    if (d->laces) shoe_laces(m, o, l, top, share_y(&w, THROAT), d->cut == SHOE_LACED ? 0.0015f * k : 0.0003f * k);
    if (d->cuff > 0.f) shoe_cuff(m, o, l, top, ends, leastf(d->cuff, mostf(top.back - l->foot.ankle.c[2], 0.02f * k)), 0.0030f * k, d->stitch);
    if (d->cut == SHOE_GUSSET && d->cuff <= 0.f) { shoe_tab(m, o, l, top, false, 0.0014f * k); shoe_tab(m, o, l, top, true, 0.0014f * k); }
    straps(m, o, l, d, top);
    mem_close(&own);
}

// ---- what each point hangs on
/// How much of a place on a shoe hangs on the calf, the foot and its toes.
static void parts_of(const Foot *f, V3 p, bool toes, bool low, float out[3]) {
    const float k = f->k, b = toes ? ease((p.c[1] - f->ball.c[1]) / (0.052f * k) + 0.5f) : 0.f;
    const float c = low ? 0.f : ease((p.c[2] - f->ankle.c[2] - 0.30f * (p.c[1] - f->ankle.c[1]) + 0.014f * k) / (0.085f * k));
    out[0] = c;
    out[1] = (1.f - c) * (1.f - b);
    out[2] = (1.f - c) * b;
}
/// How much of a place on a closed one goes as the skin beside it does: near its top edge, and over the knee all of it.
static float edged(const Foot *f, const Top *top, const float edge[2], bool high, V3 p) {
    const float k = f->k;
    if (high && p.c[2] > f->knee.c[2] - 0.14f * k) return ease((p.c[2] - f->knee.c[2]) / (0.10f * k) + 1.4f);
    return edge[0] * ease(1.f - (shoe_top_at(top, 0.5f + 0.5f * withinf((p.c[1] - shoe_foot_axis(f, p.c[2]).c[1]) / (0.05f * k), -1.f, 1.f)) - p.c[2]) / (edge[1] * k));
}
static size_t trimmed(const char *name) { size_t n = strlen(name); while (n && strchr("lrLR", name[n - 1])) n--; return n; }
typedef struct { const Foot *f; const Top *top; bool open, court, slim, high; } Hung;
/// How much of it goes as the skin does.
static float as_skin(const Hung *h, V3 p, float low) {
    static const float SLIM[2] = {1.f, 0.150f}, ROOMY[2] = {0.85f, 0.040f};
    // A low one goes with the foot, and the skin in it does too (`holds`). One that lies on the leg goes all as that does at its edge.
    return low > 0.5f ? 0.f : h->open ? 1.f : h->court ? 0.f : edged(h->f, h->top, h->slim ? SLIM : ROOMY, h->high, p);
}
static void more(Mem *m, Shares *w, uint16_t b, float x) {
    for (size_t i = 0; i < w->n; i++) if (AT(*w, i).bone == b) { AT(*w, i).by += x; return; }
    PUSH(m, *w, ((Share){b, x}));
}
/// The toes bend at the ball over a few centimetres and the leg over the ankle; near its top edge it goes with the skin beside it, so that the leg
/// stays in it.
static SharesList weights(Mem *m, const FittedBits *o, const Hung *h, const Figure *f, const size_t bones[3], ShoeSkins skins, unsigned threads) {
    const uint16_t calf = bones[0] == NO_BONE ? 0 : (uint16_t)bones[0], ankle = bones[1] == NO_BONE ? 0 : (uint16_t)bones[1];
    const bool ball = bones[2] != NO_BONE;
    Mem own;
    mem_open(&own);
    V3s at = {0};
    Ids some = {0};
    for (size_t i = 0; i < o->at.n; i++) if (as_skin(h, AT(o->by, i), AT(o->low, i)) > 0.f) { PUSH(&own, some, (uint32_t)i); PUSH(&own, at, foot_world(h->f, AT(o->by, i))); }
    SharesList skin = {0}, out = {0};
    if (skins.n) {
        // Of this leg only: the other foot may be nearer than this one's side is, and over the knee a hand.
        const size_t n = f->joints.n, thigh = calf < n ? AT(f->joints, calf).parent : NO_BONE, hip = thigh != NO_BONE ? AT(f->joints, thigh).parent : NO_BONE;
        Ats all = {0};
        Flags on = {0};
        for (size_t j = 0; j < n; j++) { PUSH(&own, all, j); PUSH(&own, on, thigh == NO_BONE || rig_under(f, j, thigh) || (h->high && hip == j)); }
        skin = grow_copied(&own, at, skins.p[0], all, on, threads);
        // Short thighs share their skin with each other a long way down, and a long arm's hand hangs by: of the other leg a boot takes no more than keeps its
        // edge on the skin, and of a hand nothing. The rest is its own thigh's.
        if (thigh != NO_BONE) for (size_t i = 0; i < skin.n; i++) {
            Shares *w = &AT(skin, i), to = {0};
            float left = 0.f;
            for (size_t c = 0; c < w->n; c++) {
                Share x = AT(*w, c);
                const size_t j = x.bone;
                const char *a = AT(f->joints, j).name, *b = AT(f->joints, thigh).name;
                const bool other = AT(f->joints, j).parent == hip && trimmed(a) == trimmed(b) && !memcmp(a, b, trimmed(a));
                const bool trunk = (hip != NO_BONE && rig_under(f, hip, j)) || (AT(f->joints, j).parent == hip && !other);
                const float most_ = rig_under(f, j, thigh) || trunk ? 1.f : other ? SHARED : 0.f;
                left += mostf(x.by - most_, 0.f);
                x.by = leastf(x.by, most_);
                if (x.by > 0.f) PUSH(&own, to, x);
            }
            if (left > 0.f) more(&own, &to, (uint16_t)thigh, left);
            *w = to;
        }
    }
    SIZED(m, out, o->at.n);
    for (size_t i = 0, s = 0; i < o->at.n; i++) {
        float w[3];
        parts_of(h->f, AT(o->by, i), ball, AT(o->low, i) > 0.5f || h->court, w);
        Shares to = {0};
        PUSH(&own, to, ((Share){calf, w[0]}));
        PUSH(&own, to, ((Share){ankle, w[1]}));
        if (ball) PUSH(&own, to, ((Share){(uint16_t)bones[2], w[2]}));
        if (s < some.n && AT(some, s) == i) {
            if (skins.n) {
                const float t = as_skin(h, AT(o->by, i), AT(o->low, i));
                const Shares x = AT(skin, s);
                for (size_t c = 0; c < to.n; c++) AT(to, c).by *= 1.f - t;
                for (size_t c = 0; c < x.n; c++) more(&own, &to, AT(x, c).bone, AT(x, c).by * t);
            }
            s++;
        }
        for (size_t c = 0; c < to.n; c++) if (AT(to, c).by > 1e-4f) PUSH(m, AT(out, i), AT(to, c));
    }
    mem_close(&own);
    return out;
}

// ---- one shoe on one foot, for what goes over it and into it
typedef struct {
    const Last *last;
    Foot foot, other;                                        // the other one: what is nearer to it is none of this one's
    bool has_other;
    Top top;
    float ends[2], thick;
    bool open, slim, court;                                  // slim: it is drawn over the foot like a glove
    size_t bones[3];
} Shoe;
static float beside_leg(const Foot *f, V3 q) { const V3 c = shoe_foot_axis(f, mostf(q.c[2], f->ankle.c[2])); return hypotf(q.c[0] - c.c[0], (q.c[1] - c.c[1]) * 0.5f); }
static float along_top(const Shoe *s, float y) { return shoe_top_at(&s->top, (y - s->ends[0]) / mostf(s->ends[1] - s->ends[0], 1e-4f)); }
/// How far below its top edge a place on the body is, if it is this leg's; `own`: known to be. Baggy trousers stand out further than a hand hangs.
static bool under_edge(const Shoe *s, V3 p, bool own, float *out) {
    const Foot *f = &s->foot;
    const V3 q = foot_local(f, p);
    if (!own && s->has_other && beside_leg(&s->other, foot_local(&s->other, p)) < beside_leg(f, q)) return false;
    // Beside a high one a long arm's hand may hang as low.
    const V3 c = shoe_foot_axis(f, q.c[2]);
    if (!own && q.c[2] > f->ankle.c[2] + 0.16f * f->k && hypotf(q.c[0] - c.c[0], q.c[1] - c.c[1]) > shoe_foot_reach(f, q.c[2], 0.19f)) return false;
    *out = along_top(s, q.c[1]) - q.c[2];
    return true;
}
static bool under_top(const Shoe *s, V3 p, float *out) { return under_edge(s, p, false, out); }
static bool hides(const void *of, V3 p) {
    const Shoe *s = of;
    const float k = s->foot.k, deep = s->slim ? 0.012f : 0.026f;
    float d;
    if (s->open || !under_top(s, p, &d)) return false;
    if (d > deep * k) return true;
    // Ahead of its opening all of a foot is in a low one.
    if (!s->court) return false;
    const V3 q = foot_local(&s->foot, p);
    return q.c[1] > s->ends[1] + 0.012f * k && shoe_f(s->last, q) < 0.004f * k;
}
/// In to the leather's inner side, from a little over its edge on: all of it in one drawn over the foot, in a roomy one what stands out further than it
/// does, a bone or a ball.
static V3 pressed(const void *of, V3 p) {
    const Shoe *w = of;
    // Leather is as thick on a giant, whose skin has larger faces: they need more room beside it, and from farther over its edge.
    const float k = w->foot.k, great = mostf(k - 1.3f, 0.f), edge = 0.008f * k + 0.07f * great;
    float d;
    if (!under_top(w, p, &d) || w->open || !(d > -edge)) return p;
    const V3 q = foot_local(&w->foot, p);
    const float s = ease((d + edge) / (edge + 0.001f * k)), out = shoe_f(w->last, q) + (w->thick + 0.0008f * k + 0.0016f * great) * s;
    if (out <= 0.f) return p;
    return foot_world(&w->foot, sub(q, mul(shoe_on(w->last, q).out, out * s)));
}
static bool holds(const void *of, Mem *m, V3 p, Shares *on, float *much) {
    const Shoe *s = of;
    const Foot *f = &s->foot;
    const float k = f->k;
    float d, w[3];
    if (!under_top(s, p, &d) || s->open || !(d > -0.045f * k)) return false;
    const V3 q = foot_local(f, p);
    const bool toes = s->bones[2] != NO_BONE;
    // In a closed one it hangs on what the leather there does.
    if (!s->court) {
        if (s->slim || leastf(s->top.front, s->top.back) > f->knee.c[2] - 0.14f * k) return false;
        *much = (1.f - edged(f, &s->top, (const float[2]){0.85f, 0.040f}, false, q)) * ease(d / (0.012f * k) + 1.f);
        parts_of(f, q, toes, false, w);
    } else {
        // The instep over its opening is the foot's own.
        *much = ease((d + 0.045f * k) / (0.046f * k)) * (1.f - ease((shoe_f(s->last, q) - 0.004f * k) / (0.010f * k)));
        parts_of(f, q, toes, true, w);
    }
    if (!(*much > 0.f)) return false;
    *on = (Shares){0};
    for (int i = 0; i < 3; i++) if (w[i] > 0.f && s->bones[i] != NO_BONE) PUSH(m, *on, ((Share){(uint16_t)s->bones[i], w[i]}));
    return true;
}
/// Into the shaft, and a little full above it.
static V3 tucked(const void *of, V3 p, bool leg) {
    const Shoe *w = of;
    const Foot *f = &w->foot;
    const float k = f->k, long_ = 0.12f * k;
    float d;
    if (!under_edge(w, p, leg, &d) || !(d > -long_)) return p;
    const V3 q = foot_local(f, p), c = shoe_foot_axis(f, q.c[2]), way = v3(q.c[0] - c.c[0], q.c[1] - c.c[1], 0.f);
    const float r = hypotf(way.c[0], way.c[1]);
    if (r < 1e-4f) return p;
    const V3 rim = v3(c.c[0], c.c[1], leastf(q.c[2], along_top(w, q.c[1]))), u = mul(way, 1.f / r), inn = shoe_meet(w->last, rim, u, NULL, shoe_foot_reach(f, rim.c[2], 0.16f));
    const float room = mostf(dot(sub(inn, rim), u) - w->thick - 0.0035f * k, 0.012f * k), up = withinf(-d / long_, 0.f, 1.f), s = 1.f - ease((up - 0.06f) / 0.94f);
    // What was further out than the shaft is wide is drawn in to it, thick cloth in its layers.
    const float want = room - 0.004f * k * (1.f - expf(-mostf(r - room, 0.f) / (0.02f * k))), full = 0.010f * k * mostf(sinf(up * PI_), 0.f) * (1.f - up);
    const float to = (r > want ? r + (want + withinf(r - room, 0.f, 0.0012f * k) - r) * s : r) + full * ease((r - want) / (0.01f * k));
    return foot_world(f, v3(c.c[0] + u.c[0] * to, c.c[1] + u.c[1] * to, q.c[2]));
}
/// Out from the leg, and in front up along the instep, where a hem lies on a shoe.
static V3 cleared(const void *of, V3 p) {
    const Shoe *w = of;
    const Foot *foot = &w->foot;
    const float k = foot->k;
    float d;
    if (!under_top(w, p, &d) || !(d > -0.08f * k)) return p;
    const V3 q = foot_local(foot, p), c = shoe_foot_axis(foot, q.c[2]), r = unit(v3(q.c[0] - c.c[0], q.c[1] - c.c[1], 0.f));
    // In front the tongue stands up under it, and comes nearer as the shin goes forward over the foot.
    const float front = sq(mostf(r.c[1], 0.f)), reach = (0.03f + 0.05f * front) * k;
    if (d < -reach) return p;
    const float clear = (0.0068f + 0.005f * front) * k, f = shoe_f(w->last, q);
    if (f > clear + 0.004f * k) return p;
    const V3 way = unit(v3(r.c[0], r.c[1], 0.9f * mostf(r.c[1], 0.f)));
    float a = 0.f, b = 0.08f * k;
    for (int i = 0; i < 12; i++) { const float mid = (a + b) / 2.f; if (shoe_f(w->last, add(q, mul(way, mid))) > clear) b = mid; else a = mid; }
    // It comes in from nothing where the cloth is nearly clear by itself.
    const float soft = f > clear ? 0.25f * k * sq(1.f - (f - clear) / (0.004f * k)) * 0.004f : 0.001f * k;
    return foot_world(foot, add(q, mul(way, (b + soft) * ease((d + reach) / ((0.03f + 0.03f * front) * k)))));
}
/// Where there is cloth as high on the leg, and further down too. What stands off the shoe, a strap or a bow, goes as soon as it is under the hem.
static bool under(const void *of, V3 p, const Bvh *cloth) {
    const Shoe *w = of;
    const Foot *f = &w->foot;
    const float k = f->k;
    const V3 q = foot_local(f, p), c = shoe_foot_axis(f, q.c[2]), out = foot_way(f, unit(v3(q.c[0] - c.c[0], q.c[1] - c.c[1], 0.f)));
    const float more_ = shoe_f(w->last, q) > 0.0040f * k ? 0.002f * k : 0.016f * k;
    Hit h;
    return bvh_ray(cloth, foot_world(f, v3(c.c[0], c.c[1], q.c[2] - 0.f)), out, 0.2f * k, &h) && bvh_ray(cloth, foot_world(f, v3(c.c[0], c.c[1], q.c[2] - more_)), out, 0.2f * k, &h);
}

// ---- a pair
static size_t bone(const Words *plain, const char *name, bool right) {
    const size_t n = strlen(name);
    for (size_t j = 0; j < plain->n; j++) { const char *w = AT(*plain, j); if (!strncmp(w, name, n) && !strcmp(w + n, right ? "_r" : "_l")) return j; }
    return NO_BONE;
}
static float hung_on(const Figure *f, const Hang *h, size_t t) { float s = -0.f; for (int i = 0; i < HANGS; i++) if (rig_under(f, h->c[i].bone, t)) s += h->c[i].by; return s; }
/// How high up a leg its skin is its own, 1 at the knee and 2 at the hip: over that the other thigh has some of it.
static float parted(const Figure *f, Pose g, const Figure *body, const Words *plain, bool right) {
    const size_t own = bone(plain, "thigh", right), other = bone(plain, "thigh", !right), knee = bone(plain, "calf", right);
    if (own == NO_BONE || other == NO_BONE || knee == NO_BONE) return FLT_MAX;
    // From the lowest corner of a face that has any of it: all of that face goes along.
    float low = FLT_MAX;
    for (size_t t = 0; t + 2 < body->mesh.corners.n; t += 3) {
        const uint32_t *v = SPAN(body->mesh.corners, t, 3);
        bool shared = false, mine = true;
        for (int c = 0; c < 3; c++) { const Hang *h = &AT(body->skin, v[c]); const float a = hung_on(f, h, own), b = hung_on(f, h, other); mine &= a >= b; shared |= b > SHARED && a >= b; }
        if (shared && mine) for (int c = 0; c < 3; c++) low = leastf(low, AT(body->mesh.at, v[c]).c[2]);
    }
    if (low == FLT_MAX) return low;
    const float a = AT(g, own).t.c[2], b = AT(g, knee).t.c[2];
    return 1.f + (low - 0.01f * a - b) / mostf(a - b, 1e-3f);
}
typedef struct { size_t bones[3]; } Leg;

bool shoe_make(Mem *m, const RShoesRecipe *r, const Figure *f, Pose g, ShoeSkins skins, FittedSlot slot, unsigned threads, ShoesMade *out, const char **why) {
    *out = (ShoesMade){0};
    const ShoeKind *w = kind_of(r->kind);
    if (!w) { *why = shoe_say(m, "no kind of shoe named %.*s", (int)r->kind.n, r->kind.p); return false; }
    Mem own;
    mem_open(&own);
    const Words plain = moved_plains(&own, f);
    Foot feet[2];
    Leg legs[2];
    // Of itself a boot ends under where two short thighs are one skin: higher up it would have to go with both of them.
    float high = real(r->high, w->high);
    if (!r->high.is) for (int s = 0; s < 2; s++) high = leastf(high, mostf(skins.n ? parted(f, g, skins.p[0], &plain, s) : FLT_MAX, 1.12f));
#define FAIL do { mem_close(&own); return false; } while (0)
    for (int s = 0; s < 2; s++) {
        const char side = s ? 'r' : 'l';
        size_t *b = legs[s].bones;
        b[0] = bone(&plain, "calf", s);
        b[1] = bone(&plain, "foot", s);
        b[2] = bone(&plain, "ball", s);
        const size_t thigh = bone(&plain, "thigh", s);
        if (b[0] == NO_BONE || b[1] == NO_BONE) { *why = shoe_say(m, "it goes by the bones calf_%c, foot_%c and ball_%c, and there is no %s", side, side, side, b[0] == NO_BONE ? "calf" : "foot"); FAIL; }
        // The right leg of a body that is the same on both sides is the left one turned over.
        bool same = s == 1;
        for (int i = 0; same && i < 3; i++) {
            const size_t x = legs[0].bones[i];
            if (x == NO_BONE || b[i] == NO_BONE) same = x == b[i];
            else { const V3 p = AT(g, x).t; same = len(sub(v3(-p.c[0], p.c[1], p.c[2]), AT(g, b[i]).t)) < 0.0015f; }
        }
        if (same) { feet[1] = shoe_foot_other(&feet[0]); continue; }
        Flags on = {0};
        for (size_t j = 0; j < f->joints.n; j++) PUSH(&own, on, rig_under(f, j, b[0]) || (thigh != NO_BONE && rig_under(f, j, thigh)));
        if (!shoe_foot(m, f, g, b, on, skins, threads, &feet[s], why)) FAIL;
        if (high > 1.f) {
            if (thigh == NO_BONE) {
                char said_[REAL_ROOM + 1] = {0};
                const size_t n = real32_text(high, said_);
                if (n > 2 && !memcmp(said_ + n - 2, ".0", 2)) said_[n - 2] = 0;      // as `{}` writes it: 2 and not 2.0
                *why = shoe_say(m, "high=%s goes over the knee, by the bone thigh_%c, which there is not: say high=1 or less", said_, side);
                FAIL;
            }
            shoe_foot_up(m, &feet[s], AT(g, thigh).t, high - 1.f, on, skins, threads);
        }
    }
    const float k = (-0.f + feet[0].k + feet[1].k) / 2.f;
    const Design d = design(r, w, k);
    Design ds[2] = {d, d};
    for (int s = 0; s < 2; s++) if (!stood(m, &ds[s], r, w, &feet[s], why)) FAIL;
    for (int s = 0; s < 2; s++) if (ds[s].stands) PUSH(m, out->arches, ds[s].stand.arch);
    // The foot is let a little into a boot's heel and stands a little over a thin sole; in a high one it lies on it.
    const float on = !out->arches.n ? real(r->lift, d.sole * 0.55f + d.heel * 0.45f) : d.sole;
    // Two feet that are not quite alike stand on one floor.
    float lift = on;
    if (ds[0].stands && ds[1].stands) lift = mostf(ds[0].stand.floor, ds[1].stand.floor);
    else if (ds[0].stands) lift = ds[0].stand.floor;
    else if (ds[1].stands) lift = ds[1].stand.floor;
    // A body that was grown by hand may stand a little over the floor, or in it: in its shoes it stands on it.
    float floor_ = FLT_MAX;
    for (int s = 0; s < 2; s++) floor_ = leastf(floor_, foot_world(&feet[s], v3(0.f, 0.f, 0.f)).c[2]);
    out->lift = fabsf(floor_) > 0.0002f * k ? lift - floor_ : lift;
    for (int s = 0; s < 2; s++) {
        V2s top = {0};
        SIZED(m, top, feet[s].top.n);
        copy(top.p, feet[s].top.p, top.n * sizeof(V2));
        feet[s].top = top;
        shoe_foot_raise(&feet[s], on);
    }
    FittedBits o = {0};
    Last *last = NULL;
    Top top = {0};
    float ends[2] = {0.f, 0.f};
    for (int s = 0; s < 2; s++) {
        Design *e = &ds[s];
        const Foot *foot = &feet[s];
        if (e->stands) e->stand.floor = lift;
        if (!last || !shoe_foot_twin(&last->foot, foot)) {
            size_t cap = 0;
            last = mem_grow(m, NULL, &cap, 1, sizeof(Last));
            *last = shoe_last(m, foot, e);
            top = top_new(last, e, high);
            o = (FittedBits){0};
            if (e->cut == SHOE_OPEN) {
                if (!shoe_sandal(&own, &o, last, e, high, (Feet){feet, 2, 2}, skins, threads, why)) FAIL;
                ends[0] = last->y0;
                ends[1] = last->y1;
            } else closed(&own, &o, last, e, top, ends, threads);
        }
        const char *sole = said(&own, r->under, w->of[0]);
        const FittedMats mats = {.own = zero_ended(&own, r->mat), .trim = said(&own, r->trim, NULL), .lining = said(&own, r->lining, NULL), .sole = sole, .heel = r->post.is ? zero_ended(&own, r->post.v) : e->stands && e->stand.covered ? NULL : sole,
            .lace = said(&own, r->lace, w->of[1]), .metal = said(&own, r->metal, w->of[2]), .thread = said(&own, r->thread, "CreamThread")};
        V3s at = {0};
        SIZED(&own, at, o.at.n);
        for (size_t i = 0; i < at.n; i++) AT(at, i) = foot_world(foot, AT(o.at, i));
        const Hung h = {.f = foot, .top = &top, .open = e->cut == SHOE_OPEN, .court = e->cut == SHOE_COURT, .slim = e->slim > 0.f, .high = leastf(top.front, top.back) > foot->knee.c[2]};
        Fitted fit = {.name = shoe_say(m, "%.*s_%c", (int)r->kind.n, r->kind.p, s ? 'r' : 'l'), .after = r->after, .hide = r->hide};
        fit.mesh = fitted_mesh(m, &o, at, foot_flipped(foot), &mats, slot);
        fit.hang = weights(m, &o, &h, f, legs[s].bones, skins, threads);
        fit.tucks = !h.open && !h.court && (r->tuck.is ? r->tuck.v : top.front > foot->ankle.c[2] + 0.30f * (foot->knee.c[2] - foot->ankle.c[2]));
        size_t cap = 0;
        Shoe *shoe = mem_grow(m, NULL, &cap, 1, sizeof(Shoe));
        *shoe = (Shoe){.last = last, .foot = *foot, .other = feet[1 - s], .has_other = true, .top = top, .ends = {ends[0], ends[1]}, .thick = e->thick, .open = h.open, .slim = h.slim && !h.open, .court = h.court};
        memcpy(shoe->bones, legs[s].bones, sizeof shoe->bones);
        fit.on = (FittedOver){shoe, hides, pressed, holds, tucked, cleared, under};
        PUSH(m, out->of, fit);
    }
    mem_close(&own);
    return true;
}
