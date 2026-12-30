// A pattern at every place of a batch: `Pattern::work` of src/tex/field.rs in C, where it is told why each is done so.
#include <string.h>
#include "tex/field.h"

static const Frame NO_FRAME = {.axes = {{{1.f, 0.f, 0.f}}, {{0.f, 1.f, 0.f}}, {{0.f, 0.f, 1.f}}}, .ends = {0.f, 1.f}, .axle = {{0.f, 0.f, 1.f}}};
static const Frame *frame_of(const Scene *s, uint32_t part) { return part < s->frames.n ? &AT(s->frames, part) : &NO_FRAME; }

Pattern pattern_new(PatternKind kind, double size) { return (Pattern){.kind = kind, .size = size, .stretch = {1., 1., 1.}, .octaves = 5, .rough = 0.5, .seed = 1, .share = 0.5}; }
double pattern_finest(const Pattern *p) {
    switch (p->kind) {
        case P_SCRATCHES: return p->wide;
        case P_STROKES: return p->size / (double)NOISE_STREAKS;
        // Those a third as large are what one sees of them; the crumbs may fade. A crack too fine is drawn fainter, no narrower.
        case P_PLATES: return p->size / 3.;
        case P_FRACTURES: case P_END: case P_JOINT: case P_BOARD: return 1.7976931348623157e308;
        default: return p->size;
    }
}
bool pattern_same(const Pattern *a, const Pattern *b) {
    return a->kind == b->kind && a->size == b->size && a->stretch[0] == b->stretch[0] && a->stretch[1] == b->stretch[1] && a->stretch[2] == b->stretch[2] && a->octaves == b->octaves
        && a->rough == b->rough && a->warp == b->warp && a->seed == b->seed && a->share == b->share && a->wide == b->wide && a->shift == b->shift && a->fine == b->fine && a->boards == b->boards && a->laid == b->laid
        && a->way.c[0] == b->way.c[0] && a->way.c[1] == b->way.c[1] && a->way.c[2] == b->way.c[2];
}

bool pattern_led(PatternKind kind) {
    switch (kind) {
        case P_SMOOTH: case P_FBM: case P_RIDGE: case P_CELLS: case P_CRACKS: case P_SPOTS: case P_GRIT: case P_CRYSTALS: case P_FACETS: case P_STROKES: case P_VEINS: case P_FIBRES: case P_PLATES: case P_FRACTURES: case P_PITS: return true;
        default: return false;
    }
}

/// The board of a sheet that repeats every `tile` metres (`planks::on_sheet`).
static Board on_sheet(V3 p, float tile, float w, uint32_t seed) {
    if (tile <= 2.1f * w) return (Board){p, seed, 3.40282347e38f};
    int32_t n = to_i32(at_least(roundf(tile / w), 1.f));
    float one = tile / (float)n;
#define LINE(k) (((float)(k) + 0.34f * (noise_unit(noise_hash(rest(k, n), 5, 1, seed)) - 0.5f)) * one)
    int32_t k = to_i32(floorf(p.c[1] / one));
    if (p.c[1] < LINE(k)) k = plus(k, -1); else if (p.c[1] >= LINE(plus(k, 1))) k = plus(k, 1);
    float a = LINE(k), b = LINE(plus(k, 1));
#undef LINE
    return (Board){v3(p.c[0], p.c[1] - (a + b) / 2.f, 0.f), noise_hash(rest(k, n), 9, 2, seed), fleast(fabsf(p.c[1] - a), fabsf(b - p.c[1]))};
}

/// A pattern at work: what all its kinds want to know.
typedef struct {
    const Pattern *p;
    const Batch *b;
    const Scene *s;
    float size, by[3];
    Wrap wrap;
    bool joined, turn;             // wood joined of `boards`; along the grain of its piece
    Boards boards;
    float t[4];
} Ask;
typedef struct { V3 p; uint32_t seed; } Own;

/// On a tile the size gives way a little, so that a whole number fit: how many to a metre, and to the tile.
static float fit(const Ask *a, float size, float stretch, int32_t *many) {
    *many = 0;
    if (!a->s->tiled) return 1.f / (size * stretch);
    float n = at_least(roundf(a->s->tile / (size * stretch)), 1.f);
    *many = to_i32(n);
    return n / a->s->tile;
}
/// A pattern finer than the picture can show is its own middle: anything else would shimmer.
static float shown(const Ask *a, float size) { return smoothstep((size / at_least(a->b->px, 1e-9f) - 2.f) / 2.f); }
/// Half lies over .5, a sixth over .66, one in forty over .82.
static void even(Floats x) { row_even(x, 0.5f, 0.16f, false); }

/// Along the grain of its piece and across it, each piece from another place of the noise.
static V3 lies(const Ask *a, size_t i) {
    V2 f = AT(a->b->flat, i);
    return v3(f.c[0] * a->t[0] + f.c[1] * a->t[1] + a->t[2], f.c[1] * a->t[0] - f.c[0] * a->t[1] + a->t[3], 0.f);
}
/// In the part's own ways, its long one first, and each part from another place of the noise.
static Own own(const Ask *a, size_t i) {
    if (a->joined) { Board w = AT(a->boards, i); return (Own){w.p, w.seed}; }
    if (a->turn) return (Own){lies(a, i), 0};
    const Frame *f = frame_of(a->s, AT(a->b->part, i));
    V3 d = v_sub(AT(a->b->p, i), f->at);
    return (Own){v3(v_dot(d, f->axes[0]), v_dot(d, f->axes[1]), v_dot(d, f->axes[2])), f->seed};
}
/// Where each place is in the pattern, `k` times as far.
static void places(const Ask *a, float k, V3s out) {
    V3 *o = SPAN(out, 0, a->b->p.n);
    const V3 *p = SPAN(a->b->p, 0, a->b->p.n);
    const float x = a->by[0], y = a->by[1], z = a->by[2];
    if (a->joined && !a->s->tiled) for (size_t i = 0; i < out.n; i++) { V3 q = AT(a->boards, i).p; o[i] = v3(q.c[0] * x * k, q.c[1] * y * k, q.c[2] * z * k); }
    else if (a->turn) for (size_t i = 0; i < out.n; i++) { V3 q = lies(a, i); o[i] = v3(q.c[0] * x * k, q.c[1] * y * k, q.c[2] * z * k); }
    else for (size_t i = 0; i < out.n; i++) o[i] = v3(p[i].c[0] * x * k, p[i].c[1] * y * k, p[i].c[2] * z * k);
}
static V2s flats(const Ask *a, V2s room) {
    V2 *o = SPAN(room, 0, a->b->p.n);
    const V2 *f = SPAN(a->b->flat, 0, a->b->p.n);
    for (size_t i = 0; i < a->b->p.n; i++) o[i] = (V2){{f[i].c[0] * a->by[0], f[i].c[1] * a->by[1]}};
    return room;
}

/// Strokes along the part's long way, and on an end or a pole, which that way comes out of, along its next one: there the first
/// would leave dots. Each is a noise in the solid, so nothing is pulled wide and no seam of the layout is seen.
static void combed(const Ask *a, Batch *b, Rich rich, Floats out) {
    size_t n = b->p.n, many = 0, had = batch_rows(b);
    float size = a->size, stretch = (float)a->p->stretch[0];
    Floats ends = batch_row(b, 1), got = batch_row(b, 2);
    V3s at = batch_places(b, 2);
    for (size_t i = 0; i < n; i++) {
        const Frame *f = frame_of(a->s, AT(b->part, i));
        V3 d = v_sub(AT(b->p, i), f->at), p;
        for (int k = 0; k < 3; k++) p.c[k] = v_dot(d, f->axes[k]) / size;
        float end = smoothstep((fabsf(v_dot(AT(b->n, i), f->axes[0])) - 0.72f) / 0.22f), from[7];
        AT(ends, i) = end;
        for (int k = 1; k < 7; k++) from[k] = noise_unit(noise_hash((int32_t)f->seed, k, 17, a->p->seed)) * 61.f;
        if (end < 0.98f) AT(at, many++) = v3(p.c[0] / stretch + from[1], p.c[1] + from[2], p.c[2] + from[3]);
        if (end > 0.02f) AT(at, many++) = v3(p.c[1] / stretch + from[4], p.c[0] + from[5], p.c[2] + from[6]);
    }
    at.n = got.n = many;
    noise_rich(at, rich, (Wrap){{0, 0, 0}}, got);
    many = 0;
    for (size_t i = 0; i < n; i++) {
        float end = AT(ends, i), all = hypotf(end, 1.f - end), sum = 0.f;
        if (end < 0.98f) sum += (1.f - end) / all * AT(got, many++);
        if (end > 0.02f) sum += end / all * AT(got, many++);
        AT(out, i) = sum;
    }
    even(out);
    batch_give(b, had);
}

/// Streaks along each part. The parts lie in runs, and each has a noise of its own.
static void fibres(const Ask *a, uint32_t octaves, bool much, Rich rich, V3s at, Floats out) {
    float size = a->size, length = (float)(a->p->stretch[0] > 1. ? a->p->stretch[0] : 1.);
    int32_t turns, rows;
    float along = fit(a, size, length, &turns), across = fit(a, size, 1.f, &rows);
    Wrap wrap = {{turns, rows, 0}};
    size_t n = out.n;
    for (size_t from = 0, to; from < n; from = to) {
        for (to = from + 1; to < n; to++) if (a->joined ? AT(a->boards, to).seed != AT(a->boards, from).seed : AT(a->b->part, to) != AT(a->b->part, from)) break;
        // On a sheet every board begins at another place of the one noise, which comes round.
        uint32_t first = own(a, from).seed, seed = a->p->seed;
        float shift = a->joined && a->s->tiled ? noise_unit(noise_hash((int32_t)first, 3, 1, 9)) * 31.f : 0.f;
        if (!(shift > 0.f)) seed ^= first;
        V3s here = {SPAN(at, from, to - from), to - from, 0};
        Floats there = {SPAN(out, from, to - from), to - from, 0};
        for (size_t i = 0; i < here.n; i++) {
            if (shift > 0.f) { V3 p = own(a, from + i).p; here.p[i] = v3(p.c[0] * along + shift, p.c[1] * across + shift * 3.f, 0.f); }
            else if (a->s->tiled) { V3 p = AT(a->b->p, from + i); here.p[i] = v3(p.c[0] * along, p.c[1] * across, 0.f); }
            else { V3 p = own(a, from + i).p; here.p[i] = v3(p.c[0] / (size * length), p.c[1] / size, p.c[2] / size); }
        }
        rich.seed = seed;
        if (much) noise_rich(here, rich, wrap, there); else noise_fbm(here, octaves, seed, wrap, there);
    }
    if (much) even(out); else row_even(out, 0.5f, 0.5f, false);
}

/// Which way it runs told (LIE_WAY and on): each place is looked up where that way is x. On a face that way comes out of, along and round a part have
/// another to run: across it, or round its middle. The two are mixed where one goes over into the other, as strong there as either.
static void led(const Pattern *p, Batch *b, const Scene *s, Floats out) {
    const size_t n = b->p.n, had = batch_rows(b);
    const Lie laid = p->laid;
    Pattern q = *p;
    q.laid = LIE_MODEL;
    q.way = (D3){{0., 0., 0.}};
    Scene plain = *s;
    plain.frames = (Frames){0};             // what goes by the part's frame finds the model's own ways, and those are led
    if (s->tiled) {
        // On a sheet up and down is y, and along is x; round is across that.
        const bool up = laid == LIE_WAY ? fabs(p->way.c[2]) + fabs(p->way.c[1]) > fabs(p->way.c[0]) : laid == LIE_ROUND;
        if (up) { q.stretch[0] = p->stretch[1]; q.stretch[1] = p->stretch[0]; }
        if (up && p->kind == P_FIBRES) {
            V3s was = b->p, turned = batch_places(b, 1);
            q.stretch[0] = p->stretch[0]; q.stretch[1] = p->stretch[1];
            for (size_t i = 0; i < n; i++) turned.p[i] = v3(AT(was, i).c[1], AT(was, i).c[0], AT(was, i).c[2]);
            b->p = turned;
            pattern_run(&q, b, &plain, out);
            b->p = was;
        } else pattern_run(&q, b, &plain, out);
        batch_give(b, had);
        return;
    }
    V3 way = {{0.f, 0.f, 1.f}}, side_ = {{1.f, 0.f, 0.f}}, third;
    if (laid == LIE_WAY) {
        const float x = (float)p->way.c[0], y = (float)p->way.c[1], z = (float)p->way.c[2], l = at_least(sqrtf(x * x + y * y + z * z), 1e-12f);
        way = v3(x / l, y / l, z / l);
        if (way.c[2] < 0.f) way = v3(-way.c[0], -way.c[1], -way.c[2]);      // up is as good as down, and one of them is one noise
    }
    if (fabsf(way.c[0]) > .9f) side_ = v3(0.f, 1.f, 0.f);
    third = unit(cross(way, side_));
    side_ = cross(third, way);
    V3s first = batch_places(b, 1), last = batch_places(b, 1);
    Floats end = batch_row(b, 1), two = batch_row(b, 1);
    bool any = false, all = true;
    // Round a thing one step is as long either way across its axle, so x and y are both the pattern's long ways.
    if (laid == LIE_ROUND) { q.stretch[1] = p->stretch[0]; q.stretch[2] = p->stretch[1]; }
    const V3 *at = SPAN(b->p, 0, n);
    for (size_t i = 0; i < n; i++) {
        end.p[i] = 0.f;
        if (laid == LIE_WAY) { first.p[i] = v3(v_dot(at[i], way), v_dot(at[i], side_), v_dot(at[i], third)); all = false; continue; }
        const Frame *f = frame_of(s, AT(b->part, i));
        const V3 d = v_sub(at[i], f->at);
        const float e = fabsf(v_dot(AT(b->n, i), f->turned || laid == LIE_ROUND ? f->axle : f->axes[0]));
        // Each part from another place of the noise.
        float from[3];
        for (int k = 0; k < 3; k++) from[k] = noise_unit(noise_hash((int32_t)f->seed, k, 23, p->seed)) * 61.f * (float)p->size;
        if (laid == LIE_LONG) {
            V3 a = f->axes[0], c = f->axes[1], o = f->axes[2];
            if (f->turned) { a = f->axle; c = unit(cross(a, fabsf(a.c[0]) > .9f ? v3(0.f, 1.f, 0.f) : v3(1.f, 0.f, 0.f))); o = cross(a, c); }
            const float x = v_dot(d, a), y = v_dot(d, c), z = v_dot(d, o);
            first.p[i] = v3(x + from[0], y + from[1], z + from[2]);
            last.p[i] = v3(y + from[1], x + from[2], z + from[0]);
        } else {
            const float up = v_dot(d, f->axle);
            const V3 off = v3(d.c[0] - f->axle.c[0] * up, d.c[1] - f->axle.c[1] * up, d.c[2] - f->axle.c[2] * up);
            const V3 c = unit(cross(f->axle, fabsf(f->axle.c[0]) > .9f ? v3(0.f, 1.f, 0.f) : v3(1.f, 0.f, 0.f))), o = cross(f->axle, c);
            const float x = v_dot(off, c), y = v_dot(off, o);
            first.p[i] = v3(x + from[0], y + from[1], up + from[2]);
            last.p[i] = v3(x + from[1], y + from[2], sqrtf(x * x + y * y) + from[0]);
        }
        end.p[i] = smoothstep((e - .72f) / .22f);
        any |= end.p[i] > 0.f; all &= end.p[i] >= 1.f;
    }
    V3s was = b->p;
    if (!all) { b->p = first; pattern_run(&q, b, &plain, out); }
    if (any) {
        b->p = last;
        pattern_run(&q, b, &plain, two);
        const bool cloud = p->kind == P_SMOOTH || p->kind == P_FBM || p->kind == P_FIBRES || p->kind == P_STROKES;
        for (size_t i = 0; i < n; i++) {
            const float e = end.p[i];
            if (all || e >= 1.f) { out.p[i] = two.p[i]; continue; }
            if (e <= 0.f) continue;
            // What lies about a half keeps its spread; what has edges changes over at once.
            if (cloud) out.p[i] = .5f + ((out.p[i] - .5f) * (1.f - e) + (two.p[i] - .5f) * e) / hypotf(e, 1.f - e);
            else if (e >= .5f) out.p[i] = two.p[i];
        }
    }
    b->p = was;
    batch_give(b, had);
}

void pattern_run(const Pattern *p, Batch *b, const Scene *s, Floats out) {
    size_t n = b->p.n, had = batch_rows(b);
    if (out.n != n) out_of_list(__FILE__, __LINE__, n, out.n);
    if (p->laid >= LIE_WAY && !p->fine) { led(p, b, s, out); return; }
    if (p->fine) {
        float over = (float)(p->octaves > 1 ? p->octaves : 1), mean = 0.5f;
        if (p->kind == P_WEAVE) mean = 0.6f;
        if (p->kind == P_WARP) mean = over / (over + 1.f);
        if (p->kind == P_KNIT || p->kind == P_CELLS) mean = 0.55f;
        if (p->kind == P_CRACKS) mean = 0.25f;
        row_fill(out, mean);
        return;
    }
    Ask a = {.p = p, .b = b, .s = s, .size = (float)p->size};
    const float size = a.size, px = b->px, share = (float)p->share, wide = (float)p->wide, shift = (float)p->shift;
    const uint32_t seed = p->seed;
    const bool tile = s->tiled;
    int32_t none;
    for (int k = 0; k < 3; k++) a.by[k] = fit(&a, size, (float)p->stretch[k], k < 2 ? &a.wrap.n[k] : &none);
    uint32_t octaves = 0, most = p->octaves > 1 ? p->octaves : 1;
    while (octaves < most && size / (float)(int32_t)(1u << (octaves & 31)) > 2.f * px) octaves++;
    // Wood is joined of boards, and each has its own; bark goes along the piece it is on.
    if (p->boards > 0.) a.joined = batch_boards(b, s, p->boards, &a.boards);
    a.turn = p->laid == LIE_PIECE && !tile && !a.joined;
    a.t[0] = 1.f;
    if (b->turned) memcpy(a.t, b->turn, sizeof a.t);
    // Every layer the pixels can show, rougher, or warped.
    const bool much = p->octaves == 0 || p->rough != 0.5 || p->warp > 0.;
    Rich rich = {.octaves = p->octaves ? p->octaves : NOISE_MOST, .gain = (float)p->rough, .warp = (float)p->warp, .seed = seed, .px = px / size};
    V3s at = {0};
    PatternKind kind = p->kind;
    switch (kind) {
        case P_SMOOTH: case P_FBM: case P_RIDGE: case P_CELLS: case P_CRACKS: case P_SPOTS: case P_GRIT: case P_CRYSTALS: case P_FACETS: case P_STROKES: case P_VEINS:
        case P_PLATES: case P_FRACTURES: case P_PITS:
            at = batch_places(b, 1);
            places(&a, 1.f, at);
            break;
        default: break;
    }
    // Any other pattern is warped by where it is looked up.
    if (p->warp > 0. && (kind == P_CELLS || kind == P_CRACKS || kind == P_SPOTS || kind == P_GRIT || kind == P_CRYSTALS || kind == P_FACETS || kind == P_PLATES || kind == P_FRACTURES || kind == P_PITS)) noise_places(at, rich, a.wrap, at);
    switch (kind) {
        case P_SMOOTH: case P_FBM: case P_RIDGE:
            if (kind == P_FBM && p->laid == LIE_COMBED && !tile && !a.joined) { combed(&a, b, rich, out); break; }
            if (much) {
                if (kind == P_SMOOTH) rich.octaves = 1;
                noise_rich(at, rich, a.wrap, out);
                if (kind == P_RIDGE) for (size_t i = 0; i < n; i++) out.p[i] = at_least(1.f - 0.5f * fabsf(out.p[i]), 0.f); else even(out);
            } else if (!octaves) row_fill(out, 0.5f);
            else if (kind == P_SMOOTH) {
                noise_smooth_all(at, seed, a.wrap, out);
                for (size_t i = 0; i < n; i++) out.p[i] = 0.5f + 0.62f * out.p[i];
            } else {
                noise_fbm(at, octaves, seed, a.wrap, out);
                row_even(out, kind == P_RIDGE ? 1.f : 0.5f, kind == P_RIDGE ? -2.f : 0.5f, kind == P_RIDGE);
            }
            break;
        case P_GRIT: noise_grit(at, share, px / size, seed, a.wrap, out); break;
        case P_CRYSTALS: noise_crystals(at, px / size, seed, a.wrap, out); row_fade(out, 0.5f, shown(&a, size)); break;
        case P_FACETS: noise_facets(at, seed, a.wrap, out); row_fade(out, 0.5f, shown(&a, size)); break;
        case P_CELLS: noise_cells(at, seed, a.wrap, out, (Floats){0}, (Numbers){0}); row_fade(out, 0.55f, shown(&a, size)); break;
        case P_CRACKS: {
            Floats two = batch_row(b, 1);
            noise_cells(at, seed, a.wrap, out, two, (Numbers){0});
            for (size_t i = 0; i < n; i++) out.p[i] = at_most(AT(two, i) - out.p[i], 1.f);
            row_fade(out, 0.25f, shown(&a, size));
            break;
        }
        case P_SPOTS: noise_spots(at, share, seed, a.wrap, out); row_fade(out, 0.12f * share, shown(&a, size)); break;
        case P_FIBRES:
            if (!octaves && !much) row_fill(out, 0.5f); else fibres(&a, octaves, much, rich, batch_places(b, 1), out);
            break;
        case P_WOOD:
            for (size_t i = 0; i < n; i++) { Own o = own(&a, i); out.p[i] = noise_wood(o.p, size, share * 2.f, seed ^ o.seed); }
            row_fade(out, 0.2f, shown(&a, size));
            break;
        case P_RINGS: case P_KNOTS:
            for (size_t i = 0; i < n; i++) {
                Log l;
                if (tile && a.joined && AT(a.boards, i).off < 3.40282347e38f) { Board w = AT(a.boards, i); l = (Log){noise_sheet(w.p, size, share * 2.f, seed ^ w.seed, s->tile), 0.f}; }
                else if (tile) l = noise_log(AT(b->p, i), size, share * 2.f, wide, seed, s->tile);
                else { Own o = own(&a, i); l = noise_log(o.p, size, share * 2.f, wide, seed ^ o.seed, 0.f); }
                out.p[i] = kind == P_KNOTS ? l.knot : l.dark;
            }
            if (kind == P_RINGS) row_fade(out, 0.22f, shown(&a, size));
            break;
        case P_JOINT: {
            if (!a.joined) { row_fill(out, 0.f); break; }
            float r = fmost(0.004f, px * 2.5f), k = at_most(0.004f / at_least(px * 2.5f, 1e-9f), 1.f);
            for (size_t i = 0; i < n; i++) out.p[i] = at_least(1.f - AT(a.boards, i).off / r, 0.f) * k;
            break;
        }
        case P_BOARD:
            if (!a.joined) { field_part(b, s, out); break; }
            for (size_t i = 0; i < n; i++) out.p[i] = noise_unit(noise_hash((int32_t)AT(a.boards, i).seed, 3, 7, 0x51));
            break;
        case P_END:
            if (s->above.ends && s->above.ends(s->above.of, b, out)) break;
            for (size_t i = 0; i < n; i++) out.p[i] = tile || AT(b->part, i) >= s->frames.n ? 0.f : smoothstep((fabsf(v_dot(AT(b->n, i), frame_of(s, AT(b->part, i))->axes[0])) - 0.6f) / 0.25f);
            break;
        case P_SCRATCHES: noise_scratches(flats(&a, batch_flats(b)), wide * a.by[0], px * a.by[0], share, seed, a.wrap, out); break;
        case P_STROKES: {
            // Each finer lot fades out as the pixels get too large for it.
            float layers[6] = {0}, by = 1.f, fine = size / NOISE_STREAKS, whole = -0.f;
            for (uint32_t l = 0; l < (p->octaves && p->octaves < 6 ? p->octaves : 6); l++) { layers[l] = by * shown(&a, fine); by *= (float)p->rough; fine /= 2.1f; }
            size_t used = 0;
            while (used < 6 && layers[used] > 0.f) used++;
            for (int l = 0; l < 6; l++) whole += layers[l] * layers[l];
            whole = at_least(sqrtf(whole), 1e-6f);
            noise_strokes(at, b->n, (Floats){layers, used, 0}, seed, a.wrap, out);
            const float first = layers[0];
            for (size_t i = 0; i < n; i++) out.p[i] = out.p[i] / whole * 3.2f * first;
            even(out);
            break;
        }
        case P_LEAVES: case P_LEAF:
            for (size_t i = 0; i < n; i++) {
                V2 f = AT(b->flat, i);
                Fallen l = noise_fallen((V2){{f.c[0] * a.by[0], f.c[1] * a.by[1]}}, wide, share, seed, a.wrap);
                out.p[i] = kind == P_LEAF ? l.own : l.high;
            }
            break;
        case P_WEAVE: case P_WARP: {
            // Of few pixels a thread it beats with them, as lines across the cloth: its fine tile has those threads.
            int32_t over = (int32_t)most;
            noise_weave(flats(&a, batch_flats(b)), over, kind == P_WARP, out);
            row_fade(out, kind == P_WEAVE ? 0.6f : (float)over / (float)plus(over, 1), smoothstep((size / at_least(px, 1e-9f) - 5.f) / 4.f));
            break;
        }
        case P_KNIT: noise_knit(flats(&a, batch_flats(b)), out); row_fade(out, 0.55f, shown(&a, size)); break;
        case P_VEINS: {
            // On a tile all of it repeats with the cells, so there the slower noises go as fast as they.
            const float slow = tile ? 1.f : 0.6f, slower = tile ? 1.f : 0.38f;
            // Where it is among the sheets, how far off them it was pushed, and how thick they are there.
            V3s q = batch_places(b, 1);
            Floats thick = batch_row(b, 1);
            Rich r = rich;
            r.warp = 0.25f; r.px = rich.px * slower;
            places(&a, slower, q);
            noise_rich(q, r, a.wrap, out);
            r = (Rich){.octaves = 3, .gain = 0.5f, .seed = seed ^ 0x51, .px = rich.px * slow};
            places(&a, slow, q);
            noise_rich(q, r, a.wrap, thick);
            float wild = at_least((float)p->warp, 0.15f);
            for (size_t i = 0; i < n; i++) out.p[i] = noise_veins(AT(at, i), out.p[i] * wild, AT(thick, i), seed, tile);
            break;
        }
        case P_BRICKS: case P_BRICK: case P_HEADS: {
            // `size` is a row's height; `stretch` x how many of those a brick is long.
            int32_t rows, cols;
            float down = fit(&a, size, 1.f, &rows), along = fit(&a, size, (float)p->stretch[0], &cols), length = down / along;
            V2s flat = batch_flats(b);
            memcpy(SPAN(flat, 0, n), SPAN(b->flat, 0, n), n * sizeof(V2));
            if (!tile && s->above.course) s->above.course(s->above.of, b, 1.f / along, 1.f / down, flat);
            for (size_t i = 0; i < n; i++) {
                V2 f = AT(flat, i), q = {{f.c[0] * down, f.c[1] * down}};
                if (kind == P_HEADS) { out.p[i] = noise_head(q, length, shift, seed, rows); continue; }
                Brick w = noise_bricks(q, length, shift, seed, (Wrap){{cols, rows, 0}});
                out.p[i] = kind == P_BRICKS ? w.in / down : noise_unit(w.own);
            }
            break;
        }
        case P_PLATES: case P_FRACTURES: {
            // Broken, not drawn: no edge runs straight for more than a fraction of a plate.
            enum { RAG = 7 };
            const Rich rag = {.octaves = 2, .warp = .30f, .seed = seed ^ 0x3d};
            for (size_t i = 0; i < n; i++) at.p[i] = v_mul(AT(at, i), (float)RAG);
            noise_places(at, rag, (Wrap){{times(a.wrap.n[0], RAG), times(a.wrap.n[1], RAG), 0}}, at);
            for (size_t i = 0; i < n; i++) at.p[i] = v_mul(at.p[i], 1.f / (float)RAG);
            const Brittle r = {.levels = p->octaves && p->octaves < PLATES_MOST ? p->octaves : PLATES_MOST, .seed = seed, .salt = kind == P_PLATES ? to_u32(shift * 1024.f) : 0, .by = {a.by[0], a.by[1], a.by[2]},
                .size = size, .wide = wide, .share = share, .px = px};
            noise_plates(at, r, a.wrap, kind == P_PLATES ? out : (Floats){0}, kind == P_PLATES ? (Floats){0} : out);
            break;
        }
        case P_PITS: {
            // Eaten out, not drilled: none is round.
            Floats one = batch_row(b, 1);
            row_fill(out, 0.f);
            const Rich eaten = {.octaves = 2, .warp = .42f, .seed = seed ^ 0x3d};
            for (size_t i = 0; i < n; i++) at.p[i] = v_mul(AT(at, i), 3.f);
            noise_places(at, eaten, (Wrap){{times(a.wrap.n[0], 3), times(a.wrap.n[1], 3), 0}}, at);
            for (size_t i = 0; i < n; i++) at.p[i] = v_mul(at.p[i], 1.f / 3.f);
            const uint32_t layers = p->octaves && p->octaves < 5 ? p->octaves : 5;
            float loud = 1.f;
            for (uint32_t k = 0; k < layers; k++, loud *= .66f) {
                const int32_t finer = (int32_t)(1u << k);
                const float much = shown(&a, size / (float)finer);
                if (much <= 0.f) break;
                if (k) for (size_t i = 0; i < n; i++) at.p[i] = v_mul(AT(at, i), 2.f);
                noise_spots(at, share * (.35f + .16f * (float)k), seed + k * 131, (Wrap){{times(a.wrap.n[0], finer), times(a.wrap.n[1], finer), 0}}, one);
                for (size_t i = 0; i < n; i++) out.p[i] = fmost(out.p[i], one.p[i] * loud * much);
            }
            break;
        }
        case P_KINDS: break;
    }
    batch_give(b, had);
}

// ------------------------------------------------------------------ what a batch keeps

typedef struct { Pattern p; Floats v; } Done;
LIST(Done, Dones);
LIST(Floats, Rows);
LIST(V3s, Spots);
LIST(V2s, FlatRows);
typedef struct { double wide; bool is; Boards v; } Planed;
LIST(Planed, Planeds);
typedef struct { bool is; Offs v; } Lined;
LIST(Lined, Lineds);
/// Lists are kept from one lot of places to the next with their room; the numbers say how many of each are of this lot.
/// What a part above keeps for a lot.
typedef struct { const void *who; void *p; size_t cap; bool is; } Keeping;
LIST(Keeping, Keepings);
struct Had { Keepings keepings; Dones done; Rows rows; Spots spots; FlatRows flats; Planeds planed; Lineds lines; size_t n_done, n_rows, n_spots, n_flats, n_planed; };

void batch_open(Batch *b) {
    memset(b, 0, sizeof *b);
    mem_open(&b->mem);
    size_t cap = 0;
    b->had = mem_grow(&b->mem, NULL, &cap, 1, sizeof *b->had);
}
void batch_close(Batch *b) { mem_close(&b->mem); memset(b, 0, sizeof *b); }
void batch_clear(Batch *b) {
    b->p.n = b->n.n = b->flat.n = b->uv.n = b->part.n = b->at.n = b->of.n = b->face.n = 0;
    struct Had *h = b->had;
    h->n_done = h->n_rows = h->n_spots = h->n_flats = h->n_planed = 0;
    for (size_t i = 0; i < h->lines.n; i++) AT(h->lines, i).is = false;
    for (size_t i = 0; i < h->keepings.n; i++) AT(h->keepings, i).is = false;
}

/// The next of a kind of row that is free, as long as the batch.
#define NEXT(list, used, T, times) ({ \
        if (used == (list).n) PUSH(&b->mem, list, (T){0}); \
        SIZED(&b->mem, AT(list, used), b->p.n * (times)); \
        AT(list, used++); })
size_t batch_rows(const Batch *b) { const struct Had *h = b->had; return h->n_rows | h->n_spots << 20 | h->n_flats << 40; }
void batch_give(Batch *b, size_t rows) { struct Had *h = b->had; h->n_rows = rows & 0xfffff; h->n_spots = rows >> 20 & 0xfffff; h->n_flats = rows >> 40; }
Floats batch_row(Batch *b, size_t wide) { struct Had *h = b->had; return NEXT(h->rows, h->n_rows, Floats, wide); }
V3s batch_places(Batch *b, size_t wide) { struct Had *h = b->had; return NEXT(h->spots, h->n_spots, V3s, wide); }
V2s batch_flats(Batch *b) { struct Had *h = b->had; return NEXT(h->flats, h->n_flats, V2s, 1); }

void *batch_kept(Batch *b, const void *who, size_t each, bool *fresh) {
    struct Had *h = b->had;
    size_t i = 0;
    while (i < h->keepings.n && AT(h->keepings, i).who != who) i++;
    if (i == h->keepings.n) PUSH(&b->mem, h->keepings, (Keeping){.who = who});
    Keeping *k = &AT(h->keepings, i);
    // Counted in eights, so that a list asked for with things of another size is still long enough.
    size_t want = (b->p.n * each + 7) / 8;
    if (want > k->cap || !k->p) k->p = mem_grow(&b->mem, k->p, &k->cap, want + 1, 8);
    *fresh = !k->is;
    k->is = true;
    return k->p;
}

bool batch_boards(Batch *b, const Scene *s, double wide, Boards *out) {
    if (!s->tiled && !s->above.boards) return false;
    struct Had *h = b->had;
    for (size_t i = 0; i < h->n_planed; i++) if (AT(h->planed, i).wide == wide) { *out = AT(h->planed, i).v; return AT(h->planed, i).is; }
    if (h->n_planed == h->planed.n) PUSH(&b->mem, h->planed, (Planed){0});
    Planed *w = &AT(h->planed, h->n_planed++);
    w->wide = wide;
    w->is = true;
    SIZED(&b->mem, w->v, b->p.n);
    if (s->tiled) for (size_t i = 0; i < b->p.n; i++) AT(w->v, i) = on_sheet(AT(b->p, i), s->tile, (float)wide, 0x0b0a);
    else w->is = s->above.boards(s->above.of, b, wide, w->v);
    *out = w->v;
    return w->is;
}
bool batch_line(Batch *b, const Scene *s, const void *line, Offs *out) {
    size_t k = s->above.line && s->above.off ? s->above.line(s->above.of, line) : SIZE_MAX;
    if (k == SIZE_MAX) return false;
    struct Had *h = b->had;
    while (h->lines.n <= k) PUSH(&b->mem, h->lines, (Lined){0});
    Lined *l = &AT(h->lines, k);
    if (!l->is) {
        SIZED(&b->mem, l->v, b->p.n);
        s->above.off(s->above.of, k, b, l->v);
        l->is = true;
    }
    *out = l->v;
    return true;
}
void batch_pattern(Batch *b, const Scene *s, const Pattern *p, Floats out) {
    struct Had *h = b->had;
    size_t n = b->p.n, bytes = n * sizeof(float);
    if (!n) return;
    // Coats of one stuff share their patterns: worked out once for these places.
    for (size_t i = 0; i < h->n_done; i++) if (pattern_same(&AT(h->done, i).p, p)) { memcpy(SPAN(out, 0, n), SPAN(AT(h->done, i).v, 0, n), bytes); return; }
    // And kept from the last painting of this layout.
    Worked *kept = NULL;
    for (size_t i = 0; i < s->worked.n && !kept; i++) if (pattern_same(&AT(s->worked, i).p, p)) kept = AT(s->worked, i).w;
    if (!kept || !b->at.n || !worked_get(kept, b->at.p[0], out)) {
        pattern_run(p, b, s, out);
        if (kept && b->at.n) worked_put(kept, b->at.p[0], out);
    }
    if (h->n_done == h->done.n) PUSH(&b->mem, h->done, (Done){0});
    Done *d = &AT(h->done, h->n_done++);
    d->p = *p;
    SIZED(&b->mem, d->v, n);
    memcpy(SPAN(d->v, 0, n), SPAN(out, 0, n), bytes);
}
