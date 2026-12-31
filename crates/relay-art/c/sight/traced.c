// A model on the photograph it is made after. See sight.h.
#include "sight/in.h"
#include "photo/photo.h"
#include "review/apart.h"
#include "review/bones.h"
#include "review/match_in.h"
#include "view/folder.h"
#include "view/view.h"

#define SAY(...) ask_say(m, __VA_ARGS__)
enum { READ = 2400, PAIRS = 12, GAP = 3 };
bool sight_on_photo(const Json *req) { return json_get(req, "photo")->kind != JSON_NULL; }

// ---- places by name
bool sight_named(Mem *m, const char *root, const Mesh *s, const char *name, V3 *at, V3s *of, const char **why) {
    const Layer *l = mesh_layer(s, SAY("mark:%s", name));
    *of = (V3s){0};
    if (l && l->data.kind == OF_F32 && l->data.f32.n == s->at.n) {
        // What is small on a coarse skin is nowhere marked in full.
        float half = 0.1f;
        for (size_t i = 0; i < l->data.f32.n; i++) half = mostf(half, 0.5f * l->data.f32.p[i]);
        // Of an ear and its mirror image the one that is larger: what hangs together, by one triangle after another.
        Ids up = {0};
        Floats size = {0};
        SIZED(m, up, s->at.n);
        SIZED(m, size, s->at.n);
        for (size_t i = 0; i < up.n; i++) { up.p[i] = (uint32_t)i; size.p[i] = 0.f; }
        #define ROOT(x) ({ uint32_t r_ = (x); while (AT(up, r_) != r_) { up.p[r_] = AT(up, up.p[r_]); r_ = up.p[r_]; } r_; })
        for (size_t t = 0; t < s->corners.n / 3; t++) {
            const uint32_t *v = &s->corners.p[t * 3];
            if (!(AT(l->data.f32, v[0]) > half && AT(l->data.f32, v[1]) > half && AT(l->data.f32, v[2]) > half)) continue;
            for (int k = 1; k < 3; k++) { const uint32_t a = ROOT(v[0]), b = ROOT(v[k]); if (a != b) up.p[a > b ? a : b] = a < b ? a : b; }
        }
        size_t best = SIZE_MAX;
        for (size_t t = 0; t < s->corners.n / 3; t++) {
            const uint32_t v = s->corners.p[t * 3];
            if (!(l->data.f32.p[v] > half)) continue;
            const Tri3 q = review_tri(s, t);
            const uint32_t r = ROOT(v);
            size.p[r] += len(cross(sub(q.p[1], q.p[0]), sub(q.p[2], q.p[0])));
            if (best == SIZE_MAX || size.p[r] > size.p[best]) best = r;
        }
        if (best != SIZE_MAX) {
            V3 lo = v3(FLT_MAX, FLT_MAX, FLT_MAX), hi = mul(lo, -1.f);
            for (size_t i = 0; i < up.n; i++) if (l->data.f32.p[i] > half && ROOT((uint32_t)i) == best) { PUSH(m, *of, s->at.p[i]); lo = lower(lo, s->at.p[i]); hi = upper(hi, s->at.p[i]); }
            *at = mul(add(lo, hi), 0.5f);
            return true;
        }
        #undef ROOT
    }
    Json all;
    bool is;
    const char *no, *there = "";
    size_t n = 0;
    if (folder_json(m, root, PHOTO_POINTS, false, &all, &is, &no) && is) for (size_t i = 0; i < all.n; i++) {
        const Json *points = json_get(&all.pairs[i].is, "points");
        for (size_t k = 0; points->kind == JSON_OBJECT && k < points->n; k++) {
            const JsonPair *p = &points->pairs[k];
            double x[3];
            if (p->len != strlen(name) || memcmp(p->key, name, p->len)) { if (!i && n++ < 16) there = SAY("%s%s%.*s", there, *there ? ", " : "", (int)p->len, p->key); continue; }
            if (p->is.kind != JSON_LIST || p->is.n != 3 || !json_f64(json_at(&p->is, 0), &x[0]) || !json_f64(json_at(&p->is, 1), &x[1]) || !json_f64(json_at(&p->is, 2), &x[2])) continue;
            for (int d = 0; d < 3; d++) at->c[d] = (float)x[d];
            return true;
        }
    }
    const char *marks = "";
    for (size_t i = 0; i < s->layers.n; i++) if (!strncmp(s->layers.p[i].name, "mark:", 5)) marks = SAY("%s%s%s", marks, *marks ? ", " : "", s->layers.p[i].name + 5);
    *why = SAY("%s%s%s%s%s", *why ? *why : SAY("no place %s", name), *marks ? "; marks " : "", marks, *there ? "; points of the photographs " : "", there);
    return false;
}

// ---- the photograph, a part of it at a size
typedef struct { const PlateOf *p; const float *box; size_t w, h; Rgba *out; } Taking;
static void take_rows(void *of, size_t from, size_t to) {
    const Taking *t = of;
    const PlateOf *p = t->p;
    const float kx = (t->box[2] - t->box[0]) / (float)t->w, ky = (t->box[3] - t->box[1]) / (float)t->h;
    const size_t nx = place((double)ceilf(withinf(kx, 1.f, 16.f))), ny = place((double)ceilf(withinf(ky, 1.f, 16.f))), many = nx * ny;
    for (size_t y = from; y < to; y++) for (size_t x = 0; x < t->w; x++) {
        float sum[3] = {0.f};
        for (size_t j = 0; j < many; j++) {
            const float u = withinf(t->box[0] + ((float)x + ((float)(j % nx) + 0.5f) / (float)nx) * kx - 0.5f, 0.f, (float)p->w - 1.f), v = withinf(t->box[1] + ((float)y + ((float)(j / nx) + 0.5f) / (float)ny) * ky - 0.5f, 0.f, (float)p->h - 1.f);
            const size_t x0 = place((double)u), y0 = place((double)v), x1 = x0 + 1 < p->w ? x0 + 1 : x0, y1 = y0 + 1 < p->h ? y0 + 1 : y0;
            const float fx = u - (float)x0, fy = v - (float)y0;
            const Rgba *a = &AT(p->px, y0 * p->w + x0), *b = &AT(p->px, y0 * p->w + x1), *c = &AT(p->px, y1 * p->w + x0), *d = &AT(p->px, y1 * p->w + x1);
            for (int i = 0; i < 3; i++) sum[i] += ((float)a->c[i] * (1.f - fx) + (float)b->c[i] * fx) * (1.f - fy) + ((float)c->c[i] * (1.f - fx) + (float)d->c[i] * fx) * fy;
        }
        t->out[y * t->w + x] = (Rgba){{(uint8_t)place((double)(sum[0] / (float)many + 0.5f)), (uint8_t)place((double)(sum[1] / (float)many + 0.5f)), (uint8_t)place((double)(sum[2] / (float)many + 0.5f)), 255}};
    }
}
static void laid_on(Rgba *to, Rgba c, float a) { for (int k = 0; k < 3; k++) to->c[k] = (uint8_t)place((double)((float)to->c[k] * (1.f - a) + (float)c.c[k] * a + 0.5f)); to->c[3] = 255; }
/// The model's outline in red, two pixels wide, and thin and yellow where one form ends before another, or two meet in a deep fold.
static void lines(Mem *m, SeePhoto *on, const SeeCam *cam, const SeeSeen *g, const V3s *face) {
    const size_t w = on->w, h = on->h;
    const float jump = 0.012f * (float)(w > h ? w : h);
    #define IS(i) (AT(g->tri, i) != SEE_NONE)
    Flags mark = {0};
    SIZED(m, mark, w * h);
    FILL(mark, 0);
    for (size_t y = 0; y < h; y++) for (size_t x = 0; x < w; x++) {
        const size_t i = y * w + x;
        for (int way = 0; way < 2; way++) {
            if (way ? y + 1 >= h : x + 1 >= w) continue;
            const size_t o = way ? i + w : i + 1, far = way ? (y + 2 < h ? i + 2 * w : o) : x + 2 < w ? i + 2 : o, back = way ? (y ? i - w : i) : x ? i - 1 : i;
            if (IS(i) != IS(o)) { mark.p[i] = mark.p[o] = 2; continue; }
            if (!IS(i)) continue;
            // How much farther off the next pixel is than the surface goes on to, in pixels.
            const V3 a = face->p[i], b = face->p[o];
            const float one = see_pixel(cam, w, g->z.p[i]), step = (g->z.p[o] - g->z.p[i]) / one, k = way ? -1.f : 1.f;
            const float goes = withinf(k * a.c[way] / mostf(a.c[2], 0.08f), -9.f, 9.f), comes = withinf(k * b.c[way] / mostf(b.c[2], 0.08f), -9.f, 9.f);
            const bool ends = leastf(fabsf(step - goes), fabsf(step - comes)) > jump;
            // A fold: the two sides look towards each other.
            const bool inner = IS(back) && IS(far) && dot(face->p[back], face->p[far]) < 0.55f && k * (face->p[back].c[way] - face->p[far].c[way]) > 0.6f;
            if ((ends || inner) && !mark.p[i]) mark.p[step > 0.f ? i : o] |= 1;
        }
    }
    for (size_t i = 0; i < mark.n; i++) if (mark.p[i]) laid_on(&on->px.p[i], mark.p[i] > 1 ? (Rgba){{255, 40, 40, 255}} : (Rgba){{255, 225, 60, 255}}, mark.p[i] > 1 ? 0.9f : 0.75f);
    #undef IS
}

/// One pair: `box` is the part of the plate it shows, in the plate's pixels; `of`: the model made for it, NULL: as it is.
typedef struct { const char *says; float box[4]; size_t to[2]; bool tall; const Mesh *of; } Pair;
LIST(Pair, Pairs);
static double nice(double x) { const double p = pow(10., floor(log10(x))), k = x / p; return (k <= 1. ? 1. : k <= 2. ? 2. : k <= 5. ? 5. : 10.) * p; }
/// Along its left and upper side the photograph's own pixels, as the places of a clay are written in them.
static void ruled(Mem *m, SeePaper *p, const Pair *of, size_t left, size_t top, float by) {
    const Rgba pale = {{235, 240, 245, 255}};
    for (int way = 0; way < 2; way++) {
        const double from = (double)(of->box[way] * by), k = (double)((of->box[way + 2] - of->box[way]) * by) / (double)of->to[way], step = nice(most(k * 62., 1.));
        for (double at = ceil(from / step) * step; (at - from) / k < (double)of->to[way] - 14.; at += step) {
            const int64_t q = whole((at - from) / k), x = (int64_t)left + (way ? 0 : q), y = (int64_t)top + (way ? q : 0);
            if (q < (way ? 16 : 4)) continue;
            for (int64_t d = 0; d < 6; d++) see_dot(p, way ? x + d : x, way ? y : y + d, pale);
            see_say(p, SAY("%.0f", at), way ? x + 8 : x + 3, way ? y - 3 : y + 2, 1, pale);
        }
    }
}

/// What is at each pixel, and nothing where its material has a hole: the edge of a feather is not that of its card.
static SeeSeen seen_through(Mem *m, const BodyOf *b, const Mesh *s, const SeeCam *cam, const size_t size[2], unsigned threads) {
    bool holes = false;
    for (size_t i = 0; i < b->looks.n; i++) holes |= b->looks.p[i].holes != HOLES_NONE;
    if (!holes) return see_seen(m, s, cam, size, NULL, threads);
    SeeSeen g = {0};
    const SeePhoto p = see_lit(m, b, s, cam, size, SEE_LIGHT, NULL, threads, &g);
    for (size_t i = 0; i < g.tri.n; i++) if (AT(p.px, i).c[3] < 40) g.tri.p[i] = SEE_NONE;
    return g;
}
typedef struct { const BodyOf *b; const Ids *tri; } Named;
static const char *part_named(void *of, size_t i) {
    const Named *n = of;
    const uint32_t t = AT(*n->tri, i);
    if (t == SEE_NONE || t >= n->b->part.n || n->b->parts.n < 2) return NULL;
    const uint32_t p = n->b->part.p[t];
    return p < n->b->parts.n ? n->b->parts.p[p].name : NULL;
}
/// How far its outline leaves the photograph's, in words.
static SightWords outlined(Mem *m, const PlateOf *plate, const SeeCam *cam, const BodyOf *b, const Mesh *s, unsigned threads) {
    enum { FINE = 1000 };
    const size_t large = plate->w > plate->h ? plate->w : plate->h, size[2] = {plate->w * (large > FINE ? FINE : large) / large, plate->h * (large > FINE ? FINE : large) / large};
    SightWords out = {0};
    if (size[0] < 32 || size[1] < 32) return out;
    Mem own;
    mem_open(&own);
    const SeeSeen g = seen_through(&own, b, s, cam, size, threads);
    SightShape is = {.w = size[0], .h = size[1], .by = {(float)plate->w * plate->by / (float)size[0], (float)plate->h * plate->by / (float)size[1]}, .turn = {1.f, 0.f, 0.f, 0.f}, .name = part_named, .of = &(Named){b, &g.tri}};
    SIZED(&own, is.on, g.tri.n); SIZED(&own, is.metre, g.tri.n); SIZED(&own, is.at, g.tri.n);
    for (size_t i = 0; i < g.tri.n; i++) {
        is.on.p[i] = g.tri.p[i] != SEE_NONE;
        is.metre.p[i] = 0.f; is.at.p[i] = v3(0.f, 0.f, 0.f);
        if (!is.on.p[i]) continue;
        V3 o, d;
        see_ray(cam, ((float)(i % is.w) + .5f) / (float)is.w, ((float)(i / is.w) + .5f) / (float)is.h, &o, &d);
        const float along = -dot(d, cam->eye.back);
        is.metre.p[i] = see_pixel(cam, is.w, g.z.p[i]);
        is.at.p[i] = add(o, mul(d, g.z.p[i] / (fabsf(along) > 1e-9f ? along : 1.f)));
    }
    out = sight_outline(m, plate, &is, threads);
    mem_close(&own);
    return out;
}
/// Whether it is too clean beside the photograph, of what lies in `box` (the plate's pixels); NULL: no, or not to be told.
static const char *marked(Mem *to, const PlateOf *plate, const SeeCam *cam, const BodyOf *b, const Mesh *s, const float box[4], SeeLight light, unsigned threads) {
    enum { FINE = 1400, OFF = 2 };
    const size_t large = plate->w > plate->h ? plate->w : plate->h, w = plate->w * (large > FINE ? FINE : large) / large, h = plate->h * (large > FINE ? FINE : large) / large, size[2] = {w, h};
    const Layer *slot = mesh_layer(s, "mat");
    if (w < 64 || h < 64 || !b->looks.n) return NULL;
    Mem own, *m = &own;
    mem_open(m);
    const char *out = NULL;
    // What has no picture yet is not painted yet; and how a recipe's hair shines is more light than marks.
    struct { const char **p; size_t n, cap; } names = {0};
    bool any = false;
    SIZED(m, names, b->looks.n);
    for (size_t i = 0; i < names.n; i++) {
        const Material *l = &b->looks.p[i];
        const bool looked = (l->color_map.of || l->orm_map.of || l->normal_map.of) && !l->hair && !(l->glass > 0.f);
        names.p[i] = looked ? l->name && *l->name ? l->name : "it" : NULL;
        any |= looked;
    }
    Flags there = {0}, unsure = {0};
    if (any && subject_plain(m, plate, threads, &there, &unsure)) {
        SightMarks is = {.w = w, .h = h, .names = names.p, .names_n = names.n};
        Rgbas photo = {0};
        SIZED(m, photo, w * h);
        share(h, 16, threads, take_rows, &(Taking){plate, (float[4]){0.f, 0.f, (float)plate->w, (float)plate->h}, w, h, photo.p});
        is.model = see_bare(m, b, s, cam, size, 2, light, threads);
        const SeeSeen g = see_seen(m, s, cam, size, NULL, threads);
        const V3s face = see_facing(m, s, cam, &g, threads);
        Floats rim = {0};
        Ids near = {0};
        Flags edge = {0};
        SIZED(m, is.photo, w * h); SIZED(m, is.metre, w * h); SIZED(m, is.stuff, w * h); SIZED(m, edge, w * h);
        #define STUFF(i) (AT(g.tri, i) == SEE_NONE ? UINT32_MAX : slot && slot->data.kind == OF_U32 && slot->by == BY_FACE ? AT(slot->data.u32, AT(g.tri, i)) : 0)
        for (size_t i = 0; i < w * h; i++) {
            const size_t x = i % w, y = i / w, at = y * plate->h / h * plate->w + x * plate->w / w;
            const Rgba c = AT(photo, i);
            const float px = (float)x * (float)plate->w / (float)w, py = (float)y * (float)plate->h / (float)h;
            is.photo.p[i] = .2126f * material_to_linear((float)c.c[0] / 255.f) + .7152f * material_to_linear((float)c.c[1] / 255.f) + .0722f * material_to_linear((float)c.c[2] / 255.f);
            is.stuff.p[i] = STUFF(i);
            is.metre.p[i] = is.stuff.p[i] == UINT32_MAX ? 0.f : see_pixel(cam, w, g.z.p[i]);
            edge.p[i] = is.stuff.p[i] == UINT32_MAX || !AT(there, at) || AT(unsure, at) || px < box[0] || py < box[1] || px > box[2] || py > box[3];
            for (int k = 0; k < 2 && !edge.p[i]; k++) {
                if (k ? y + 1 >= h : x + 1 >= w) continue;
                const size_t o = k ? i + w : i + 1;
                edge.p[i] = STUFF(o) != is.stuff.p[i] || dot(face.p[i], face.p[o]) < .8f;
            }
        }
        #undef STUFF
        subject_far(m, edge.p, w, h, threads, &rim, &near);
        for (size_t i = 0; i < w * h; i++) if (rim.p[i] <= (float)OFF) is.stuff.p[i] = UINT32_MAX;
        out = sight_marks(to, &is);
    }
    mem_close(m);
    return out;
}

Doc *sight_traced(Mem *m, Star *s, const char *root, const Json *req, const BodyOf *b, const struct RAssetRecipe *a, const SightFiner *finer, const SightHairs *hairs, unsigned threads) {
    const Json *said = json_get(req, "photo"), *near = json_get(req, "near"), *look = json_get(req, "overlay");
    const char *why = NULL, *by;
    ReviewStand rest = {.mesh = b->mesh};
    if (review_joints(b) > 1 && !review_stand(m, s, b, (ReviewWhen){0}, threads, &rest, &why)) rest = (ReviewStand){.mesh = b->mesh};
    const Mesh *mesh = b->mesh;
    if (!mesh->corners.n) return folder_fail(m, SAY("%s has no triangles that can be drawn", b->name));
    if (said->kind != JSON_TEXT) return folder_fail(m, "photo is one photograph: photo=\"photo/1.jpg\", or \"photo:<name>\" of a camera that art_match keeps");
    const bool lit_ = json_is(look, "lit") || (look->kind == JSON_LIST && look->n == 1 && json_is(json_at(look, 0), "lit"));
    if (!lit_ && look->kind != JSON_NULL && !sight_only_form(req)) return folder_fail(m, "beside a photograph overlay is clay or lit");
    // ---- the photograph and its camera
    const char *path = SAY("%.*s", (int)said->n, said->text);
    PhotoKept kept = {0};
    const bool named = !strncmp(path, "photo:", 6) || (!strchr(path, '/') && !strchr(path, '.'));
    if (named) { if (!photo_named(m, root, strncmp(path, "photo:", 6) ? path : path + 6, &kept, &why)) return folder_fail(m, why); path = kept.photo; }
    Bytes file;
    PlateOf plate;
    if (!folder_read(m, root, path, &file, &why)) return folder_fail(m, why);
    if (!snap_read(m, file.p, file.n, READ, threads, &plate, &why)) return folder_fail(m, SAY("%s: %s", path, why));
    const float W = (float)plate.w, H = (float)plate.h;
    V3 toward;
    const Json *from = json_get(req, "from");
    if (from->kind != JSON_NULL && !sight_way(m, root, from, &toward, &why)) return folder_fail(m, why);
    PhotoClay clay = {0};
    Eye eye;
    if (json_get(req, "camera")->kind != JSON_NULL) {
        if (from->kind != JSON_NULL) return folder_fail(m, "camera says where it is seen from already: leave out from");
        if (!sight_camera(m, root, req, W / H, &eye, &why)) return folder_fail(m, why);
        by = "the camera that is said";
    } else if (!named && a && photo_by_clay(a, !strncmp(path, "./", 2) ? path + 2 : path, (double)(W * plate.by), (double)(H * plate.by), from->kind != JSON_NULL ? &toward : NULL, &clay)) {
        eye = clay.eye;
        by = clay.made ? SAY("the camera solid.pictures() has it with, %.4g mm a pixel", clay.unit * 1e3) : SAY("the clay's own places on this photo, %.4g mm a pixel%s", clay.unit * 1e3, clay.on < clay.all ? SAY("; %zu of %zu lie beside it", clay.all - clay.on, clay.all) : "");
    } else {
        // The one kept of this picture, whatever its name.
        Json all;
        bool is;
        if (!named && !folder_json(m, root, PHOTO_CAMERAS, false, &all, &is, &why)) return folder_fail(m, why);
        for (size_t i = 0; !named && is && i < all.n && !kept.name; i++) {
            const Json *of = json_get(&all.pairs[i].is, "photo");
            const char *rel = !strncmp(path, "./", 2) ? path + 2 : path;
            if (json_is(of, rel) && !photo_named(m, root, SAY("%.*s", (int)all.pairs[i].len, all.pairs[i].key), &kept, &why)) return folder_fail(m, why);
        }
        if (!kept.name) return folder_fail(m, SAY("no camera of %s is known: art_match(path, reference=[\"%s\"]) finds one, or write the clay in the photo's pixels: solid.clay(seen=\"right\", unit=.001, at=(x, y)), or say it: camera={\"from\", \"to\", \"lens\", \"roll\"}", path, path));
        eye = kept.eye;
        by = SAY("art_match's, kept as %s", kept.name);
    }
    const SeeCam all_ = {eye, {0.f, 0.f}};
    // ---- where the model is on it, in the plate's pixels
    float lies[4] = {FLT_MAX, FLT_MAX, -FLT_MAX, -FLT_MAX};
    for (size_t i = 0; i < mesh->at.n; i++) { const V2 q = see_at(&all_, mesh->at.p[i]); if ((eye.flat || dot(sub(mesh->at.p[i], eye.at), eye.back) < 0.f) && isfinite(q.c[0]) && isfinite(q.c[1])) for (int d = 0; d < 2; d++) { const float x = q.c[d] * (d ? H : W); lies[d] = leastf(lies[d], x); lies[d + 2] = mostf(lies[d + 2], x); } }
    const float wide_ = lies[2] - lies[0], high_ = lies[3] - lies[1], much = mostf(wide_, high_);
    if (!(much > 0.f) || lies[0] >= W || lies[1] >= H || lies[2] <= 0.f || lies[3] <= 0.f) return folder_fail(m, SAY("the model is not on %s by %s: it lies at x %.0f to %.0f, y %.0f to %.0f of its pixels", path, by, (double)(lies[0] * plate.by), (double)(lies[2] * plate.by), (double)(lies[1] * plate.by), (double)(lies[3] * plate.by)));
    // ---- what is shown
    Pairs all = {0};
    double x;
    uint64_t u;
    float across = json_f64(json_get(req, "across"), &x) && x > 0. ? (float)x / plate.by : 0.f;
    const bool one = near->kind != JSON_LIST || ((near->n == 2 || near->n == 3) && json_at(near, 0)->kind == JSON_NUMBER);
    const Json *piece = json_get(req, "piece");
    if (piece->kind != JSON_NULL && near->kind != JSON_NULL) return folder_fail(m, "piece and near both say which part of the photograph is shown: one of them");
    const size_t n = near->kind == JSON_NULL ? 0 : one ? 1 : near->n;
    if (n > PAIRS) return folder_fail(m, SAY("near names %zu places; %d at most in one sheet", n, (int)PAIRS));
    size_t side = piece->kind != JSON_NULL ? 900 : n ? place((double)withinf(sqrtf(300000.f / (float)n), 200.f, 480.f)) : 620;
    if (json_u64(json_get(req, "size"), &u)) side = u < 64 ? 64 : u > 1400 ? 1400 : (size_t)u;
    for (size_t i = 0; i < n; i++) {
        const Json *j = one ? near : json_at(near, i);
        double q[3] = {0.};
        V2 mid;
        float r = across > 0.f ? across : 0.2f * much;
        const bool places = j->kind == JSON_LIST && (j->n == 2 || j->n == 3);
        for (size_t k = 0; places && k < j->n; k++) if (!json_f64(json_at(j, k), &q[k]) || fabs(q[k]) > 1e9) return folder_fail(m, "near on a photograph is [x, y] of its pixels, [x, y, z] in metres, a name, or a list of those");
        Pair p = {0};
        if (places && j->n == 2) { mid = (V2){{(float)q[0] / plate.by, (float)q[1] / plate.by}}; p.says = SAY("%.0f, %.0f", q[0], q[1]); }
        else {
            V3 at = v3((float)q[0], (float)q[1], (float)q[2]);
            V3s of = {0};
            if (!places) {
                Ids parts = {0};
                if (j->kind != JSON_TEXT) return folder_fail(m, "near on a photograph is [x, y] of its pixels, [x, y, z] in metres, a name, or a list of those");
                p.says = SAY("%.*s", (int)j->n, j->text);
                size_t bone = 0;
                while (bone < review_joints(b) && strcmp(review_joint(b, bone), p.says)) bone++;
                if (bone < rest.bones.n) at = rest.bones.p[bone];
                else if (review_find(m, s, b, p.says, &parts, &why)) for (size_t k = 0; k < parts.n; k++) { const Ids *l = &AT(b->parts, parts.p[k]).tris; for (size_t t = 0; t < l->n; t++) { const Tri3 z = review_tri(mesh, l->p[t]); PUSH(m, of, z.p[0]); } }
                else if (!sight_named(m, root, mesh, p.says, &at, &of, &why)) return folder_fail(m, why);
            } else p.says = SAY("[%.3g, %.3g, %.3g]", q[0], q[1], q[2]);
            mid = see_at(&all_, at);
            mid = (V2){{mid.c[0] * W, mid.c[1] * H}};
            if (of.n) {
                float lo[2] = {FLT_MAX, FLT_MAX}, hi[2] = {-FLT_MAX, -FLT_MAX};
                for (size_t k = 0; k < of.n; k++) { const V2 z = see_at(&all_, of.p[k]); for (int d = 0; d < 2; d++) { const float v = z.c[d] * (d ? H : W); lo[d] = leastf(lo[d], v); hi[d] = mostf(hi[d], v); } }
                mid = (V2){{(lo[0] + hi[0]) / 2.f, (lo[1] + hi[1]) / 2.f}};
                if (!(across > 0.f)) r = mostf(1.5f * mostf(hi[0] - lo[0], hi[1] - lo[1]), 0.06f * much);
            }
        }
        r = withinf(r, 8.f, mostf(W, H));
        if (!(mid.c[0] >= 0.f && mid.c[1] >= 0.f && mid.c[0] <= W && mid.c[1] <= H)) return folder_fail(m, SAY("near %s is not on the photograph, which is %.0f x %.0f pixels", p.says, (double)(W * plate.by), (double)(H * plate.by)));
        const float w = leastf(r, W), h = leastf(r, H);
        p.box[0] = withinf(mid.c[0] - w / 2.f, 0.f, W - w); p.box[1] = withinf(mid.c[1] - h / 2.f, 0.f, H - h);
        p.box[2] = p.box[0] + w; p.box[3] = p.box[1] + h;
        PUSH(m, all, p);
    }
    if (piece->kind != JSON_NULL) {
        double q[4] = {0.};
        bool good = piece->kind == JSON_LIST && piece->n == 4;
        for (size_t k = 0; good && k < 4; k++) good = json_f64(json_at(piece, k), &q[k]) && q[k] >= 0. && q[k] < 1e6;
        const bool shares = good && most(q[2], q[3]) <= 1.001;
        Pair p = {.says = "piece"};
        for (int k = 0; good && k < 4; k++) p.box[k] = leastf((float)(shares ? q[k] * (double)(k % 2 ? H : W) : q[k] / (double)plate.by), k % 2 ? H : W);
        if (!good || !(p.box[2] - p.box[0] >= 4.f && p.box[3] - p.box[1] >= 4.f)) return folder_fail(m, SAY("piece is a part of the photograph, seen large with the model's edges on it: [left, top, right, bottom] of its %.0f x %.0f pixels, or in shares of it (0 to 1)", (double)(W * plate.by), (double)(H * plate.by)));
        PUSH(m, all, p);
    } else if (!n) {
        // With a good margin: what the photograph has there and the model has not is to be seen.
        Pair p = {.says = "whole", .box = {mostf(lies[0] - 0.16f * much, 0.f), mostf(lies[1] - 0.16f * much, 0.f), leastf(lies[2] + 0.16f * much, W), leastf(lies[3] + 0.16f * much, H)}};
        PUSH(m, all, p);
    }
    // ---- close up it is made once more, as fine as that shows; those of about one size together
    if (n && finer) {
        struct { SolidFrame *p; size_t n, cap; } frames = {0};
        SIZED(m, frames, n);
        Floats fine = {0};
        SIZED(m, fine, n);
        V3 mid = v3(0.f, 0.f, 0.f);
        for (size_t i = 0; i < mesh->at.n; i++) mid = add(mid, mul(mesh->at.p[i], 1.f / (float)mesh->at.n));
        const float off = eye.flat ? 1.f : fabsf(dot(sub(mid, eye.at), eye.back));
        for (size_t i = 0; i < n; i++) {
            const float *x = all.p[i].box, share_[4] = {x[0] / W, x[2] / W, x[1] / H, x[3] / H};
            const float wide = 2.f * eye.half[0] * off * (x[2] - x[0]) / W;
            fine.p[i] = wide / (float)side * 2.f;
            for (int k = 0; k < 4; k++) {
                // The plane through the eye, or along a flat one's way, and that side of the frame.
                const int up = k / 2;
                const float s = k % 2 ? -1.f : 1.f, at = up ? eye.off[1] + eye.half[1] * (1.f - 2.f * share_[k]) : eye.off[0] + eye.half[0] * (2.f * share_[k] - 1.f);
                const V3 way = up ? eye.up : eye.right;
                V3 q = mul(way, up ? -s : s);
                float d = (up ? -s : s) * at;
                if (!eye.flat) { q = mul(add(way, mul(eye.back, at)), up ? -s : s); d = 0.f; const float l = len(q); q = mul(q, 1.f / l); }
                frames.p[i].n[k] = q;
                frames.p[i].d[k] = d + dot(q, eye.at) - wide * 0.06f;
            }
        }
        for (size_t left = n; left;) {
            float least_ = FLT_MAX;
            for (size_t i = 0; i < n; i++) if (!all.p[i].of) least_ = leastf(least_, fine.p[i]);
            struct { SolidFrame *p; size_t n, cap; } some = {0};
            for (size_t i = 0; i < n; i++) if (!all.p[i].of && fine.p[i] <= least_ * 1.6f) PUSH(m, some, frames.p[i]);
            if (!some.n) break;
            const Mesh *more = mesh;
            if (!finer->make(finer->of, &(SolidClose){.p = some.p, .n = some.n, .fine = least_}, &more)) more = mesh;
            for (size_t i = 0; i < n; i++) if (!all.p[i].of && fine.p[i] <= least_ * 1.6f) { all.p[i].of = more; left--; }
        }
    }
    // ---- lit about as the photograph is
    SeeLight light = SEE_LIGHT;
    light.clean = true;
    const Json *lamp = json_get(req, "light");
    if (lamp->kind != JSON_NULL && !sight_light(lamp, &light)) return folder_fail(m, "light is studio, day, grazing or flat; without it as the photograph seems to be lit");
    bool lit_is = lamp->kind != JSON_NULL;
    SightPanels sheet = {0};
    Doc *shows = stuff_doc_list(m);
    BodyOf grey = *b;
    if (!grey.looks.n) for (size_t i = 0; i < (b->mats.n ? b->mats.n : 1); i++) { Material g = material_plain(); g.name = b->mats.n ? b->mats.p[i] : ""; PUSH(m, grey.looks, g); }
    const SightFacts none = {0};
    for (size_t i = 0; i < all.n; i++) {
        Pair *p = &all.p[i];
        const float w = p->box[2] - p->box[0], h = p->box[3] - p->box[1], k = (float)side / mostf(w, h);
        p->to[0] = place((double)mostf(roundf(w * k), 16.f));
        p->to[1] = place((double)mostf(roundf(h * k), 16.f));
        p->tall = w > 1.5f * h;
        const SeeCam cam = see_crop(&all_, (float[4]){p->box[0] / W, p->box[1] / H, p->box[2] / W, p->box[3] / H});
        SeePhoto shot = {.w = p->to[0], .h = p->to[1]};
        SIZED(m, shot.px, shot.w * shot.h);
        share(shot.h, 16, threads, take_rows, &(Taking){&plate, p->box, shot.w, shot.h, shot.px.p});
        const Mesh *shown = p->of ? p->of : mesh;
        Sight kit = {.b = &grey, .s = shown, .f = &none, .threads = threads};
        const SeeSeen seen = seen_through(m, &grey, shown, &cam, p->to, threads);
        const V3s face = see_facing(m, shown, &cam, &seen, threads);
        if (!lit_is) {
            Flags on = {0};
            Floats l = {0};
            float is[3];
            SIZED(m, on, seen.tri.n);
            SIZED(m, l, seen.tri.n);
            for (size_t q = 0; q < on.n; q++) { on.p[q] = seen.tri.p[q] != SEE_NONE; l.p[q] = subject_lab(shot.px.p[q]).c[0]; }
            l = sides_blur(m, &l, &on, shot.w, shot.h, (float)shot.h / 90.f, threads);
            if (sides_lit(&l, &face, &on, is) && is[2] > 0.1f) { light.turn = withinf(is[0], -80.f, 80.f); light.tilt = withinf(is[1], -10.f, 75.f); }
            lit_is = true;
        }
        SeeSeen fine = {0};
        SeePhoto mine;
        if (!lit_ || !hairs || !hairs->draw) mine = sight_draw(m, &kit, lit_ ? LOOK_LIT : LOOK_CLAY, &cam, p->to, light, &fine);
        else if (!hairs->draw(hairs->of, m, &cam, p->to, light, &mine, &why)) return folder_fail(m, why);
        lines(m, &shot, &cam, &seen, &face);
        SeePhoto two = {.w = p->tall ? shot.w : shot.w * 2 + GAP, .h = p->tall ? shot.h * 2 + GAP : shot.h};
        SIZED(m, two.px, two.w * two.h);
        FILL(two.px, ((Rgba){{0, 0, 0, 0}}));
        for (size_t y = 0; y < shot.h; y++) for (size_t q = 0; q < shot.w; q++) {
            two.px.p[y * two.w + q] = shot.px.p[y * shot.w + q];
            two.px.p[p->tall ? (y + shot.h + GAP) * two.w + q : y * two.w + shot.w + GAP + q] = mine.px.p[y * mine.w + q];
        }
        const SightPanel panel = {.is = two, .head = p->says};
        PUSH(m, sheet, panel);
        stuff_doc_add(m, shows, stuff_doc_text(m, SAY("%s: x %.0f to %.0f, y %.0f to %.0f", p->says, (double)(p->box[0] * plate.by), (double)(p->box[2] * plate.by), (double)(p->box[1] * plate.by), (double)(p->box[3] * plate.by))));
    }
    SeePaper paper = sight_sheet(m, &sheet, false);
    for (size_t i = 0; i < all.n; i++) ruled(m, &paper, &all.p[i], sheet.p[i].x, sheet.p[i].y + SIGHT_HEAD, plate.by);
    const Bytes png = see_png(m, &paper);
    const char *to = SAY(".relay-art/views/%s.photo%s.png", match_file(m, b->name), folder_mark(m, req, NULL));
    const char *before;
    if (!folder_picture(m, root, to, png.p, png.n, &before, &why)) return folder_fail(m, why);
    folder_few(m, root, ".relay-art/views", SAY("%s.photo", match_file(m, b->name)));
    Doc *v = stuff_doc_object(m);
    stuff_doc_set(m, v, "asset", stuff_doc_text(m, b->name));
    stuff_doc_set(m, v, "path", stuff_doc_text(m, to));
    if (before) stuff_doc_set(m, v, "before", stuff_doc_text(m, before));
    stuff_doc_set(m, v, "tokens", stuff_doc_whole(m, see_tokens(&paper)));
    stuff_doc_set(m, v, "camera", stuff_doc_text(m, by));
    if (hairs) stuff_doc_set(m, v, "hair", stuff_doc_text(m, lit_ || !hairs->both ? hairs->said : "strips; overlay=\"lit\": its real hairs"));
    stuff_doc_set(m, v, "outline", stuff_doc_text(m, SAY("x %.0f to %.0f, y %.0f to %.0f of the photo's pixels", (double)(lies[0] * plate.by), (double)(lies[2] * plate.by), (double)(lies[1] * plate.by), (double)(lies[3] * plate.by))));
    if (!n && piece->kind == JSON_NULL) {
        const SightWords off = outlined(m, &plate, &all_, &grey, mesh, threads);
        Doc *l = stuff_doc_list(m);
        for (size_t i = 0; i < off.n; i++) stuff_doc_add(m, l, stuff_doc_text(m, off.p[i]));
        if (off.n) stuff_doc_set(m, v, "off", l);
    }
    if (!n) {
        const char *clean = marked(m, &plate, &all_, b, mesh, all.p[0].box, light, threads);
        if (clean) stuff_doc_set(m, v, "marks", stuff_doc_text(m, clean));
    }
    stuff_doc_set(m, v, "shows", shows);
    if (!n) stuff_doc_set(m, v, "closer", stuff_doc_text(m, "near=[[x, y], \"ear\"] in those pixels or by name, across= how many; piece=[left, top, right, bottom]"));
    if (json_get(req, "inline")->kind == JSON_TRUE) stuff_doc_set(m, v, "png_base64", view_base64(m, &png));
    return v;
}
