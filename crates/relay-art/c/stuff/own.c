#include "stuff/own.h"
#include "file/png.h"
#include "mesh/bvh.h"
#include "model/npz.h"
#include "paint/again.h"
#include "paint/bake.h"
#include "stuff/asks.h"
#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>

enum { KINDS = OWN_KINDS };
static const char *const NAMES[KINDS] = {"color", "rough", "metal", "height", "mask", "clear"};
static const char *const ALIKE[][2] = {{"colour", "color"}, {"albedo", "color"}, {"basecolor", "color"}, {"base_color", "color"}, {"rgb", "color"}, {"roughness", "rough"}, {"metallic", "metal"}, {"metalness", "metal"}, {"alpha", "mask"}, {"transmission", "clear"}, {"glass", "clear"}};
/// `there`: which of its pixels lie on the model; those of one size share it.
typedef struct { size_t wide, high, each; ImportArray a; Png png; bool is, file; Flags there; } OwnPic;
struct OwnFile { Bvh tree; V2s uv; Floats across; OwnPic pics[KINDS]; double deep; float size; };

static Why said(Mem *m, const char *how, ...) __attribute__((format(printf, 2, 3)));
static Why said(Mem *m, const char *how, ...) {
    va_list a;
    va_start(a, how);
    char line[512];
    vsnprintf(line, sizeof line, how, a);
    va_end(a);
    size_t cap = 0, n = strlen(line) + 1;
    char *o = mem_grow(m, NULL, &cap, n, 1);
    copy(o, line, n);
    return o;
}
static const char *const ASKED = "art_query(recipe, {\"texels\": \"SM_X\", \"to\": \"w/texels.npz\"}) writes it, and np.savez(\"w/paint.npz\", tri=t[\"tri\"], uv=t[\"uv\"], color=..) goes with your pictures";
static const ImportArray *named(const ImportArrays *l, const char *name) { for (size_t i = 0; i < l->n; i++) if (!strcmp(l->p[i].name, name)) return &l->p[i]; return NULL; }
bool own_is(const void *p, size_t n) {
    if (!import_is_npz(p, n)) return false;
    Mem own;
    mem_open(&own);
    ImportArrays all = {0};
    bool is = !import_arrays(&own, p, n, NULL, 0, &all) && named(&all, "tri") && named(&all, "uv");
    // Pictures alone, with no place said for them, are pictures too: whoever reads them says what is missing.
    if (!is && !named(&all, "v") && !named(&all, "f") && !named(&all, "vertices") && !named(&all, "faces")) for (size_t i = 0; i < all.n; i++) {
        const char *name = all.p[i].name;
        for (size_t k = 0; k < sizeof ALIKE / sizeof *ALIKE; k++) if (!strcmp(name, ALIKE[k][0])) name = ALIKE[k][1];
        for (size_t k = 0; k < KINDS; k++) is |= all.p[i].deep > 1 && !strcmp(name, NAMES[k]);
    }
    mem_close(&own);
    return is;
}

// ---- read
/// Floats that are none a picture has: NaN, colours that go to 255, heights in millimetres. Each was painted as if it had been asked for: black, white, a cliff.
static Why numbers_in(Mem *m, const ImportArray *a, size_t kind) {
    if (a->kind != 'f') return NULL;
    double top = 0.;
    size_t none_ = 0, first = 0;
    for (size_t i = 0; i < a->rows * a->deep * a->each; i++) {
        // Turned or not, all of them are looked at.
        const double v = import_at(a, a->turned ? i % a->rows : i / (a->deep * a->each), a->turned ? i / a->rows % a->deep : i / a->each % a->deep, a->turned ? i / a->rows / a->deep : i % a->each);
        if (!isfinite(v)) { if (!none_++) first = i; continue; }
        top = most(top, fabs(v));
    }
    if (none_) return said(m, "its %s has %zu pixels that are no number (NaN or endless), the first at row %zu, column %zu", a->name, none_, a->turned ? first % a->rows : first / (a->deep * a->each), a->turned ? first / a->rows % a->deep : first / a->each % a->deep);
    if (kind == OWN_IS_HEIGHT) return top > .5 ? said(m, "its %s goes to %g: it is in metres, .002 for two millimetres", a->name, top) : NULL;
    return top > 1.5 ? said(m, "its %s goes to %g: floats go from 0 to 1, or .astype(np.uint8) for 0 to 255", a->name, top) : NULL;
}
static Why arrays_in(Mem *m, OwnFile *f, const ImportArrays *all) {
    for (size_t i = 0; i < all->n; i++) {
        const ImportArray *a = &all->p[i];
        const char *name = a->name;
        for (size_t k = 0; k < sizeof ALIKE / sizeof *ALIKE; k++) if (!strcmp(name, ALIKE[k][0])) name = ALIKE[k][1];
        for (size_t k = 0; k < KINDS; k++) {
            if (strcmp(name, NAMES[k])) continue;
            if (f->pics[k].is) return said(m, "it has two pictures for %s", name);
            if (a->rows == 3 || (a->rows == 4 && a->deep > 4)) return said(m, "its %s is (%zu, %zu, %zu), the colours first: np.moveaxis(%s, 0, -1) makes it (%zu, %zu, %zu)", a->name, a->rows, a->deep, a->each, a->name, a->deep, a->each, a->rows);
            if (a->rows != a->deep) return said(m, "its %s is (%zu, %zu, %zu): a picture is as high as it is wide, (2048, 2048%s)", a->name, a->rows, a->deep, a->each, k ? "" : ", 3");
            if (k ? a->each != 1 : a->each != 3 && a->each != 4) return said(m, "its %s has %zu numbers a pixel: %s", a->name, a->each, k ? "one" : "three, red, green and blue as a screen has them");
            const Why odd = numbers_in(m, a, k);
            if (odd) return odd;
            f->pics[k] = (OwnPic){.is = true, .a = *a, .wide = a->deep, .high = a->rows, .each = a->each};
        }
    }
    return NULL;
}
static Why files_in(Mem *m, OwnFile *f, const OwnBytes files[OWN_KINDS]) {
    for (size_t k = 0; k < KINDS; k++) {
        if (!files[k].n) continue;
        Wrong w;
        OwnPic p = {.is = true, .file = true};
        // A picture of eight bits is as it is on a screen; one of sixteen keeps them.
        const uint8_t *b = files[k].p;
        if (!png_read(m, files[k].p, files[k].n, files[k].n < 26 || b[24] != 16, &p.png, &w)) return said(m, "%s=: %s", NAMES[k], w.why);
        p.wide = p.png.wide; p.high = p.png.high; p.each = png_channels(p.png.kind);
        if (p.wide != p.high) return said(m, "%s= is %zu by %zu pixels: a picture on UVs is as high as it is wide", NAMES[k], p.wide, p.high);
        if (!k && p.each < 3) return said(m, "color= is a grey picture: one of red, green and blue");
        f->pics[k] = p;
    }
    return NULL;
}
static bool same_size(const OwnPic *a, const OwnPic *b) { return a->is && b->is && a->wide == b->wide; }
const OwnFile *own_read(Mem *m, OwnBytes on, const OwnBytes files[OWN_KINDS], double deep, unsigned threads, Why *why) {
    static const char *const NEED[] = {"tri", "uv", "color", "rough", "metal", "height", "mask", "clear"};
    size_t cap = 0;
    OwnFile *f = mem_grow(m, NULL, &cap, 1, sizeof *f);
    *f = (OwnFile){.deep = deep};
    ImportArrays all = {0};
    *why = import_is_npz(on.p, on.n) ? import_arrays(m, on.p, on.n, NEED, sizeof NEED / sizeof *NEED, &all) : "is no .npz";
    if (*why) { *why = said(m, "it %s", *why); return NULL; }
    const ImportArray *tri = named(&all, "tri"), *uv = named(&all, "uv");
    if (!tri || !uv) { *why = said(m, "it has no `tri` and `uv`, which say where its pictures lie on the model: %s", ASKED); return NULL; }
    if (tri->deep != 3 || tri->each != 3 || uv->deep != 3 || uv->each != 2 || tri->rows != uv->rows || !tri->rows || tri->rows > UINT32_MAX / 32) { *why = said(m, "its `tri` is (%zu, %zu, %zu) and its `uv` (%zu, %zu, %zu): they are (n, 3, 3) and (n, 3, 2), as they were written", tri->rows, tri->deep, tri->each, uv->rows, uv->deep, uv->each); return NULL; }
    if ((*why = arrays_in(m, f, &all)) || (*why = files_in(m, f, files))) return NULL;
    bool any = false;
    for (size_t k = 0; k < KINDS; k++) any |= f->pics[k].is;
    if (!any) {
        const char *l = "";
        for (size_t i = 0; i < all.n && i < 12; i++) l = said(m, "%s%s%s", l, i ? ", " : "", all.p[i].name);
        *why = said(m, "it has no picture, only %s: arrays named color (h, w, 3), rough, metal, height (metres), mask or clear (h, w), or files, color=\"w/color.png\"", l);
        return NULL;
    }
    Layout l = {0};
    Tri3s at = {0};
    V3 lo = v3(INFINITY, INFINITY, INFINITY), hi = v3(-INFINITY, -INFINITY, -INFINITY);
    for (size_t t = 0; t < tri->rows; t++) {
        Tri3 one;
        float far = 0.f;
        for (size_t c = 0; c < 3; c++) {
            for (size_t k = 0; k < 3; k++) { one.p[c].c[k] = (float)import_at(tri, t, c, k); if (!isfinite(one.p[c].c[k]) || fabsf(one.p[c].c[k]) > 1e6f) { *why = said(m, "its `tri` has at %zu what is no place", t); return NULL; } }
            const V2 q = {{(float)import_at(uv, t, c, 0), 1.f - (float)import_at(uv, t, c, 1)}};
            if (!(fabsf(q.c[0]) < 16.f && fabsf(q.c[1]) < 16.f)) { *why = said(m, "its `uv` has at %zu what is no place in a picture", t); return NULL; }
            PUSH(m, f->uv, q);
            PUSH(m, l.uv, q);
            lo = lower(lo, one.p[c]); hi = upper(hi, one.p[c]);
        }
        const V2 *q = SPAN(l.uv, t * 3, 3);
        const float flat = fabsf((q[1].c[0] - q[0].c[0]) * (q[2].c[1] - q[0].c[1]) - (q[2].c[0] - q[0].c[0]) * (q[1].c[1] - q[0].c[1]));
        if (flat > 0.f) far = sqrtf(len(cross(sub(one.p[1], one.p[0]), sub(one.p[2], one.p[0]))) / flat);
        PUSH(m, at, one);
        PUSH(m, f->across, far);
        PUSH(m, l.piece, 0);
    }
    f->size = len(sub(hi, lo));
    if (!(f->size > 1e-9f)) { *why = said(m, "its `tri` all lie in one point"); return NULL; }
    f->tree = bvh_new(m, at, threads);
    for (size_t k = 0; k < KINDS; k++) {
        OwnPic *p = &f->pics[k];
        for (size_t j = 0; j < k && !p->there.n; j++) if (same_size(p, &f->pics[j])) p->there = f->pics[j].there;
        if (!p->is || p->there.n) continue;
        if (p->wide > 32768) { *why = said(m, "its %s is %zu pixels wide: 32768 is the most", NAMES[k], p->wide); return NULL; }
        Mem own;
        mem_open(&own);
        size_t twice;
        const Ids faces = bake_raster(&own, &l, p->wide, 0, threads, &twice);
        SIZED(m, p->there, faces.n);
        for (size_t i = 0; i < faces.n; i++) p->there.p[i] = faces.p[i] != NONE;
        mem_close(&own);
    }
    return f;
}

// ---- at a place
static float screen(float c) { c = withinf(c, 0.f, 1.f); return c <= .04045f ? c / 12.92f : powf((c + .055f) / 1.055f, 2.4f); }
static float number_at(const OwnFile *f, const OwnPic *p, ROwnIs is, size_t x, size_t y, size_t k) {
    double v;
    bool whole_ = true;
    if (p->file) {
        const size_t two = p->png.bits == 16;
        const uint8_t *q = SPAN(p->png.px, y * p->png.row + (x * p->each + k) * (1 + two), 1 + two);
        v = two ? (double)((uint32_t)q[0] << 8 | q[1]) / 65535. : (double)q[0] / 255.;
    } else {
        v = import_at(&p->a, y, x, k);
        whole_ = p->a.kind != 'f';
        if (whole_) v /= p->a.size == 1 ? 255. : 65535.;
        if (!isfinite(v)) v = 0.;
    }
    // A height of whole numbers has its middle where nothing stands out.
    if (is == OWN_IS_HEIGHT) return (float)(whole_ ? (v - .5) * f->deep : within(v, -1., 1.));
    return is == OWN_IS_COLOR ? screen((float)v) : withinf((float)v, 0.f, 1.f);
}
/// Between the four pixels round a place, of those that lie on the model.
static bool between(const OwnFile *f, const OwnPic *p, ROwnIs is, float u, float v, float *out) {
    const size_t many = is == OWN_IS_COLOR ? 3 : 1;
    const float x = withinf(u, 0.f, 1.f) * (float)p->wide - .5f, y = withinf(v, 0.f, 1.f) * (float)p->high - .5f, fx = floorf(x), fy = floorf(y);
    float all = 0.f, sum[3] = {0.f};
    for (int j = 0; j < 2; j++) for (int i = 0; i < 2; i++) {
        const float w = (i ? x - fx : 1.f - x + fx) * (j ? y - fy : 1.f - y + fy), cx = withinf(fx + (float)i, 0.f, (float)(p->wide - 1)), cy = withinf(fy + (float)j, 0.f, (float)(p->high - 1));
        const size_t a = place((double)cx), b = place((double)cy);
        if (!(w > 0.f) || !AT(p->there, b * p->wide + a)) continue;
        for (size_t k = 0; k < many; k++) sum[k] += w * number_at(f, p, is, a, b, k);
        all += w;
    }
    for (size_t k = 0; k < many && all > 1e-6f; k++) out[k] = sum[k] / all;
    return all > 1e-6f;
}
static void picture_at(const OwnFile *f, const OwnPic *p, ROwnIs is, V2 at, float wide_, float *out) {
    const size_t many = is == OWN_IS_COLOR ? 3 : 1;
    // A pixel broader than the picture's own has the mean of those under it.
    const int n = wide_ > 1.5f ? (int)leastf(ceilf(wide_), 8.f) : 1;
    float sum[3] = {0.f}, one[3], got = 0.f;
    for (int j = 0; j < n; j++) for (int i = 0; i < n; i++) {
        const float dx = (((float)i + .5f) / (float)n - .5f) * wide_ / (float)p->wide, dy = (((float)j + .5f) / (float)n - .5f) * wide_ / (float)p->high;
        if (!between(f, p, is, at.c[0] + (n > 1 ? dx : 0.f), at.c[1] + (n > 1 ? dy : 0.f), one)) continue;
        for (size_t k = 0; k < many; k++) sum[k] += one[k];
        got += 1.f;
    }
    // A sliver between two pixels has none of its own: the nearest that is on the model.
    for (int r = 1; r < 4 && !(got > 0.f); r++) for (int j = -r; j <= r; j++) for (int i = -r; i <= r; i++) {
        if (got > 0.f || !between(f, p, is, at.c[0] + (float)i / (float)p->wide, at.c[1] + (float)j / (float)p->high, one)) continue;
        for (size_t k = 0; k < many; k++) sum[k] = one[k];
        got = 1.f;
    }
    if (got > 0.f) for (size_t k = 0; k < many; k++) out[k] = sum[k] / got;
}
typedef struct { V2 uv; float across; bool is; } OwnSpot;
static OwnSpot *spots(const OwnFile *f, const Batch *b) {
    bool fresh;
    OwnSpot *o = batch_kept((Batch *)(uintptr_t)b, f, sizeof *o, &fresh);
    if (!fresh) return o;
    for (size_t i = 0; i < b->p.n; i++) {
        Near at;
        const V3 p = b->p.p[i];
        o[i] = (OwnSpot){0};
        if (!bvh_nearest(&f->tree, p, f->size, &at)) continue;
        Tri3 t = AT(f->tree.tris, at.tri);
        V3 w = cross(sub(t.p[1], t.p[0]), sub(t.p[2], t.p[0]));
        // The other side of a thin wall: looked for a little farther out.
        if (b->n.n && dot(w, b->n.p[i]) < 0.f) {
            Near out;
            if (bvh_nearest(&f->tree, add(p, mul(b->n.p[i], f->size * .003f)), f->size, &out)) {
                const Tri3 q = AT(f->tree.tris, out.tri);
                const V3 g = cross(sub(q.p[1], q.p[0]), sub(q.p[2], q.p[0]));
                if (dot(g, b->n.p[i]) > 0.f && bvh_nearest(&f->tree, add(out.at, mul(b->n.p[i], f->size * 1e-5f)), f->size, &out)) { at = out; t = AT(f->tree.tris, at.tri); w = cross(sub(t.p[1], t.p[0]), sub(t.p[2], t.p[0])); }
            }
        }
        const float l = dot(w, w);
        float s[3] = {1.f, 0.f, 0.f};
        if (l > 1e-30f) {
            s[1] = withinf(dot(cross(sub(at.at, t.p[0]), sub(t.p[2], t.p[0])), w) / l, 0.f, 1.f);
            s[2] = withinf(dot(cross(sub(t.p[1], t.p[0]), sub(at.at, t.p[0])), w) / l, 0.f, 1.f - s[1]);
            s[0] = 1.f - s[1] - s[2];
        }
        const V2 *q = SPAN(f->uv, (size_t)at.tri * 3, 3);
        for (int k = 0; k < 3; k++) { o[i].uv.c[0] += q[k].c[0] * s[k]; o[i].uv.c[1] += (1.f - q[k].c[1]) * s[k]; }
        o[i].across = AT(f->across, at.tri);
        o[i].is = true;
    }
    return o;
}
void own_run(const OwnFile *f, ROwnIs is, const Batch *b, float *out, size_t n) {
    const size_t many = is == OWN_IS_COLOR ? 3 : 1;
    const float none = is == OWN_IS_COLOR ? .5f : is == OWN_IS_ROUGH ? .6f : is == OWN_IS_CLEAR ? 1.f : 0.f;
    for (size_t i = 0; i < n; i++) out[i] = none;
    if (!f || !f->pics[is].is || b->p.n * many != n) return;
    const OwnPic *p = &f->pics[is];
    const OwnSpot *at = spots(f, b);
    for (size_t i = 0; i < b->p.n; i++) if (at[i].is) picture_at(f, p, is, at[i].uv, at[i].across > 0.f ? b->px * (float)p->wide / at[i].across : 1.f, out + i * many);
}

// ---- whether it is of this model
typedef struct { const OwnFile *f; const Mesh *light; Flags uses; Floats far; } Apart;
static void apart_some(void *of, size_t from, size_t to) {
    const Apart *w = of;
    for (size_t t = from; t < to; t++) {
        if (w->uses.n && !AT(w->uses, t)) continue;
        for (size_t k = 0; k < 3; k++) { Near at; const V3 p = AT(w->light->at, AT(w->light->corners, t * 3 + k)); w->far.p[t] = mostf(w->far.p[t], bvh_nearest(&w->f->tree, p, w->f->size * 2.f + len(p), &at) ? len(sub(at.at, p)) : w->f->size); }
    }
}
const char *own_apart(Mem *m, const OwnFile *f, const Mesh *light, Flags uses, unsigned threads) {
    Mem own;
    mem_open(&own);
    Apart w = {f, light, uses, {0}};
    SIZED(&own, w.far, faces_of(light));
    FILL(w.far, 0.f);
    share(w.far.n, 512, threads, apart_some, &w);
    size_t worst = 0, many = 0, all = 0;
    // As much as thinning it anew for a quick look may do.
    const float most_ = f->size * .003f;
    for (size_t t = 0; t < w.far.n; t++) { if (uses.n && !uses.p[t]) continue; all++; many += w.far.p[t] > most_; if (w.far.p[t] > w.far.p[worst]) worst = t; }
    const char *why = NULL;
    if (many) {
        const V3 p = AT(light->at, AT(light->corners, worst * 3));
        why = said(m, "was painted on another shape: %.0f %% of the model is not where it was, up to %.1f mm at [%.3f, %.3f, %.3f]. Write the texels anew, art_query(recipe, {\"texels\": \"SM_X\", \"to\": \"w/texels.npz\"}), and run your painter on them", mostf(1.f, 100.f * (float)many / (float)all), (double)w.far.p[worst] * 1e3, (double)p.c[0], (double)p.c[1], (double)p.c[2]);
    }
    mem_close(&own);
    return why;
}
LIST(const OwnAsk *, Asks);
typedef struct { Mem *m; Asks all; } Gathering;
static void gather(void *of, Field *f) {
    Gathering *w = of;
    if (f->is == F_ABOVE && ((const What *)f->what)->is == STUFF_OWN) PUSH(w->m, w->all, (const OwnAsk *)f->what);
}
static void gather_coat(Gathering *w, const Coat *c) {
    EACH_FIELD(c, f) field_each((Field *)(uintptr_t)f, gather, w);
    const Paint *two[2] = {&c->color, &c->glow};
    for (int k = 0; k < 2; k++) if (two[k]->is == PAINT_SCAN && ((const What *)two[k]->scan)->is == STUFF_OWN) PUSH(w->m, w->all, (const OwnAsk *)two[k]->scan);
}
const char *own_refused(Mem *m, const Sheet *s, Words mats, const Mesh *light, unsigned threads) {
    Mem own;
    mem_open(&own);
    const char *why = NULL;
    const Layer *slot = mesh_layer(light, "mat");
    for (size_t i = 0; i <= s->mats.n && !why; i++) {
        const Coats *of = i < s->mats.n ? &s->mats.p[i].coats : &s->over;
        Gathering w = {.m = &own};
        for (size_t k = 0; k < of->n; k++) gather_coat(&w, &of->p[k]);
        for (size_t k = 0; k < w.all.n && !why; k++) {
            const OwnAsk *a = w.all.p[k];
            bool had = false;
            for (size_t j = 0; j < k; j++) had |= w.all.p[j]->file == a->file && a->file;
            if (had) continue;
            const char *path = said(&own, "%.*s", (int)(a->of->on.n < 200 ? a->of->on.n : 200), a->of->on.p);
            if (!a->file) { why = said(m, "%s: %s", path, a->why ? a->why : "it was not read"); break; }
            Flags uses = {0};
            for (size_t f = 0; i < s->mats.n && slot && slot->data.kind == OF_U32 && f < slot->data.u32.n; f++) { const uint32_t at = slot->data.u32.p[f]; PUSH(&own, uses, at < mats.n && !strcmp(mats.p[at], s->mats.p[i].name)); }
            const char *no = own_apart(&own, a->file, light, uses, threads);
            if (no) why = said(m, "%s %s", path, no);
        }
    }
    mem_close(&own);
    return why;
}

// ---- several
typedef struct { ROwnPaint of; const OwnFile *is; Why why; char key[17]; } Held;
LIST(Held, Helds);
struct Owns { Mem *m; AdoptBytes bytes; void *of; unsigned threads; pthread_mutex_t lock; Helds all; };
Owns *own_open(Mem *m, AdoptBytes bytes, void *of, unsigned threads) {
    size_t cap = 0;
    Owns *o = mem_grow(m, NULL, &cap, 1, sizeof *o);
    *o = (Owns){.m = m, .bytes = bytes, .of = of, .threads = threads};
    if (pthread_mutex_init(&o->lock, NULL)) give_up("no lock to be had");
    return o;
}
void own_close(Owns *o) { if (o) pthread_mutex_destroy(&o->lock); }
static bool same(const ROwnPaint *a, const ROwnPaint *b) {
    bool is = recipe_alike(a->on, b->on) && a->files.n == b->files.n && a->deep == b->deep;
    for (size_t i = 0; is && i < a->files.n; i++) is = recipe_alike(a->files.p[i], b->files.p[i]);
    return is;
}
static bool bytes_of(Owns *o, Mem *own, Text path, OwnBytes *out, Bytes *sums) {
    uint8_t key[32];
    if (!o->bytes(o->of, said(own, "%.*s", (int)(path.n < 500 ? path.n : 500), path.p), &out->p, &out->n, key)) return false;
    bytes_put(own, sums, key, sizeof key);
    return true;
}
const OwnFile *own_find(Owns *o, const ROwnPaint *of, char hex[17], Why *why) {
    *why = NULL;
    memset(hex, 0, 17);
    if (!o) return NULL;
    pthread_mutex_lock(&o->lock);
    const Held *h = NULL;
    for (size_t i = 0; i < o->all.n && !h; i++) if (same(&o->all.p[i].of, of)) h = &o->all.p[i];
    if (!h) {
        Mem own;
        mem_open(&own);
        OwnBytes on = {0}, files[KINDS] = {{0}};
        Bytes sums = {0};
        // The words are the recipe's, which may go before the files do.
        Held one = {.of = {.on = recipe_words(said(o->m, "%.*s", (int)(of->on.n < 500 ? of->on.n : 500), of->on.p)), .deep = of->deep}};
        for (size_t k = 0; k < of->files.n; k++) PUSH(o->m, one.of.files, recipe_words(said(o->m, "%.*s", (int)(of->files.p[k].n < 500 ? of->files.p[k].n : 500), of->files.p[k].p ? of->files.p[k].p : "")));
        bool is = bytes_of(o, &own, of->on, &on, &sums);
        for (size_t k = 0; k < KINDS && k < of->files.n && is; k++) if (of->files.p[k].n) is = bytes_of(o, &own, of->files.p[k], &files[k], &sums);
        if (is) one.is = own_read(o->m, on, files, of->deep, o->threads, &one.why); else one.why = "it was not read";
        uint64_t sum = 14695981039346656037u;
        for (size_t i = 0; i < sums.n; i++) sum = (sum ^ sums.p[i]) * 1099511628211u;
        snprintf(one.key, sizeof one.key, "%016llx", (unsigned long long)sum);
        PUSH(o->m, o->all, one);
        h = &o->all.p[o->all.n - 1];
        mem_close(&own);
    }
    *why = h->why;
    memcpy(hex, h->key, 17);
    const OwnFile *f = h->is;
    pthread_mutex_unlock(&o->lock);
    return f;
}
bool own_lacks(Owns *o, const ROwnPaint *of, ROwnIs is) {
    char key[17];
    Why why;
    const OwnFile *f = own_find(o, of, key, &why);
    return o ? f && !f->pics[is].is : true;
}
