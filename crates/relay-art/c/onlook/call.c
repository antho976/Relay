// The call itself: what is asked, the cameras of last time, the sheet, and the few words that go with it.
#include <sys/stat.h>
#include <time.h>
#include "eye/eye.h"
#include "onlook/in.h"
#include "since/since.h"
#include "view/folder.h"
#include "view/view.h"

enum { WHOLE = 460, CLOSE = 700, LESS = 460, WIDE = 1560, HEAD = 9, KEPT = 64, WORST = 5, GREAT = 3, LEAST = 3000 };
typedef struct { size_t x, y, w, h; OnlookEye eye; } Shown;           // a panel of a sheet that can be clicked in
LIST(Shown, Showns);
typedef struct { const char *key; OnlookEye eye; } Stood;
LIST(Stood, Stoods);
/// What is known of the last looks at a file.
typedef struct { Showns sheet; Stoods eyes, photos; const char *glow, *file, *sheets; double big; OnlookReach reach; } Past;      // sheets: the file they were last drawn of; file: which it was, by its bytes; big: its longest side then, 0 where that is not known
typedef struct { const char *path; PlateOf is; bool has; OnlookEye eye; float piece[4]; bool cut; } Photo;

// ---- what is kept of a look
static const char *home(Mem *m, const char *rel, const char *end) {
    Bytes b = {0};
    for (const char *p = rel; *p; p++) PUSH(m, b, (uint8_t)((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') || (*p >= '0' && *p <= '9') || *p == '-' || *p & 0x80 ? *p : '_'));
    return SAY(".relay-art/look/%.*s%s", (int)b.n, (const char *)b.p, end);
}
static Doc *numbers(Mem *m, const float *x, size_t n) { Doc *l = stuff_doc_list(m); for (size_t i = 0; i < n; i++) stuff_doc_add(m, l, stuff_doc_real(m, (double)x[i])); return l; }
static Doc *eye_told(Mem *m, const OnlookEye *e) {
    const float all[14] = {e->from.c[0], e->from.c[1], e->from.c[2], e->to.c[0], e->to.c[1], e->to.c[2], e->roll, e->lens, (float)e->size[0], (float)e->size[1], e->part[0], e->part[1], e->part[2], e->part[3]};
    return numbers(m, all, 14);
}
static bool eye_read(const Json *j, OnlookEye *e) {
    float x[14];
    if (j->kind != JSON_LIST || j->n != 14) return false;
    for (size_t i = 0; i < 14; i++) { double q; if (!json_f64(json_at(j, i), &q) || !(fabs(q) < 1e7)) return false; SPOT(x, i) = (float)q; }
    *e = (OnlookEye){.from = v3(x[0], x[1], x[2]), .to = v3(x[3], x[4], x[5]), .roll = x[6], .lens = x[7], .size = {(uint32_t)withinf(x[8], 0.f, 1e6f), (uint32_t)withinf(x[9], 0.f, 1e6f)}, .part = {x[10], x[11], x[12], x[13]}};
    return e->lens > .5f && e->lens < 5000.f && e->size[0] && e->size[1] && len(sub(e->from, e->to)) > 1e-7f && e->part[0] >= 0.f && e->part[1] >= 0.f && e->part[2] <= 1.f && e->part[3] <= 1.f && e->part[2] - e->part[0] > 1e-4f && e->part[3] - e->part[1] > 1e-4f;
}
/// How far off it is first seen and how near one comes: [4, .5].
static bool reach_read(const Json *j, OnlookReach *r) {
    double x, y;
    char *end;
    // `sheets=4,.5` as a command line has it: a text, for no JSON begins with a point.
    if (j->kind == JSON_TEXT && j->n && j->n < 40) { char t[41] = {0}; copy(t, j->text, j->n); x = strtod(t, &end); if (end == t || *end != ',') return false; const char *at = end + 1; y = strtod(at, &end); if (end == at || *end) return false; }
    else if (j->kind != JSON_LIST || j->n != 2 || !json_f64(json_at(j, 0), &x) || !json_f64(json_at(j, 1), &y)) return false;
    if (!(x >= .05 && x < 1e4 && y >= .02 && y <= x)) return false;
    *r = (OnlookReach){(float)x, (float)y};
    return true;
}
static Past past_of(Mem *m, const char *root, const char *rel) {
    Past p = {.glow = "", .file = "", .sheets = ""};
    Json j;
    bool is;
    const char *why;
    // What cannot be read is none: only where a camera stood is lost.
    if (!folder_json(m, root, home(m, rel, ".json"), false, &j, &is, &why) || !is) return p;
    const Json *l = json_get(&j, "sheet"), *g = json_get(&j, "glow");
    if (!json_f64(json_get(&j, "big"), &p.big) || !(p.big > 0.)) p.big = 0.;
    if (g->kind == JSON_TEXT) p.glow = SAY("%.*s", (int)g->n, g->text);
    if (json_get(&j, "file")->kind == JSON_TEXT) p.file = SAY("%.*s", (int)json_get(&j, "file")->n, json_get(&j, "file")->text);
    if (json_get(&j, "sheets")->kind == JSON_TEXT) p.sheets = SAY("%.*s", (int)json_get(&j, "sheets")->n, json_get(&j, "sheets")->text);
    (void)reach_read(json_get(&j, "reach"), &p.reach);
    for (size_t i = 0; l->kind == JSON_LIST && i < l->n && i < KEPT; i++) {
        const Json *o = json_at(l, i), *at = json_get(o, "at");
        uint64_t x[4];
        Shown s = {0};
        bool ok = eye_read(json_get(o, "eye"), &s.eye);
        for (size_t k = 0; k < 4 && ok; k++) ok = json_u64(json_at(at, k), &x[k]) && x[k] < 100000;
        if (!ok || !x[2] || !x[3]) continue;
        s.x = x[0]; s.y = x[1]; s.w = x[2]; s.h = x[3];
        PUSH(m, p.sheet, s);
    }
    for (int k = 0; k < 2; k++) {
        const Json *o = json_get(&j, k ? "photos" : "eyes");
        for (size_t i = 0; o->kind == JSON_OBJECT && i < o->n && i < KEPT; i++) { Stood s = {.key = SAY("%.*s", (int)o->pairs[i].len, o->pairs[i].key)}; if (eye_read(&o->pairs[i].is, &s.eye)) { if (k) PUSH(m, p.photos, s); else PUSH(m, p.eyes, s); } }
    }
    return p;
}
static const OnlookEye *stood(const Stoods *l, const char *key) { for (size_t i = 0; i < l->n; i++) if (!strcmp(l->p[i].key, key)) return &l->p[i].eye; return NULL; }
/// The newest last; the oldest goes where there are many.
static void stands(Mem *m, Stoods *l, const char *key, const OnlookEye *e) {
    size_t n = 0;
    for (size_t i = 0; i < l->n; i++) if (strcmp(l->p[i].key, key) && !(l->n >= KEPT && i == 0)) l->p[n++] = l->p[i];
    l->n = n;
    PUSH(m, *l, ((Stood){key, *e}));
}
static bool past_put(Mem *m, const char *root, const char *rel, const Past *p, const char **why) {
    Doc *d = stuff_doc_object(m), *l = stuff_doc_list(m);
    for (size_t i = 0; i < p->sheet.n; i++) {
        const Shown *s = &p->sheet.p[i];
        Doc *o = stuff_doc_object(m), *at = stuff_doc_list(m);
        const size_t x[4] = {s->x, s->y, s->w, s->h};
        for (size_t k = 0; k < 4; k++) stuff_doc_add(m, at, stuff_doc_whole(m, x[k]));
        stuff_doc_set(m, o, "at", at);
        stuff_doc_set(m, o, "eye", eye_told(m, &s->eye));
        stuff_doc_add(m, l, o);
    }
    stuff_doc_set(m, d, "sheet", l);
    for (int k = 0; k < 2; k++) {
        const Stoods *q = k ? &p->photos : &p->eyes;
        Doc *o = stuff_doc_object(m);
        for (size_t i = 0; i < q->n; i++) stuff_doc_set(m, o, q->p[i].key, eye_told(m, &q->p[i].eye));
        stuff_doc_set(m, d, k ? "photos" : "eyes", o);
    }
    stuff_doc_set(m, d, "glow", stuff_doc_text(m, p->glow));
    stuff_doc_set(m, d, "file", stuff_doc_text(m, p->file));
    stuff_doc_set(m, d, "big", stuff_doc_real(m, p->big));
    stuff_doc_set(m, d, "sheets", stuff_doc_text(m, p->sheets));
    if (p->reach.seen > 0.f) stuff_doc_set(m, d, "reach", numbers(m, (float[2]){p->reach.seen, p->reach.near}, 2));
    const Bytes b = folder_text(m, d);
    return folder_write(m, root, home(m, rel, ".json"), b.p, b.n, why);
}
/// Whether a camera of before still shows all of it, and it is not much smaller there than it was.
static bool holds(const OnlookModel *a, const OnlookEye *e) {
    const SeeCam c = onlook_cam(e);
    float lo[2] = {9.f, 9.f}, hi[2] = {-9.f, -9.f};
    const Mesh *s = a->body.mesh;
    for (size_t i = 0; i < s->corners.n; i++) { const V2 q = see_at(&c, AT(s->at, s->corners.p[i])); for (int k = 0; k < 2; k++) { lo[k] = leastf(lo[k], q.c[k]); hi[k] = mostf(hi[k], q.c[k]); } }
    return lo[0] > -.002f && lo[1] > -.002f && hi[0] < 1.002f && hi[1] < 1.002f && mostf(hi[0] - lo[0], hi[1] - lo[1]) > .6f;
}

// ---- a pixel of the last sheet
static bool clicked_on(Onlook *o, const OnlookModel *a, const Past *past, const char *rel, float x, float y, V3 *at, const Shown **in) {
    Mem *m = o->m;
    const Shown *s = NULL;
    uint32_t tri;
    for (size_t k = 0; k < past->sheet.n; k++) { const Shown *q = &past->sheet.p[k]; if (x >= (float)q->x && y >= (float)q->y && x < (float)(q->x + q->w) && y < (float)(q->y + q->h)) s = q; }
    if (!s) { o->why = past->sheet.n ? SAY("pixel [%g, %g] is on no picture of the model in the last sheet of %s", (double)x, (double)y, rel) : SAY("there is no last sheet of %s to point into: look at it first, or say a place in metres [x, y, z]", rel); return false; }
    if (!onlook_hit(a, &s->eye, (x - (float)s->x + .5f) / (float)s->w, (y - (float)s->y + .5f) / (float)s->h, at, &tri)) { o->why = SAY("pixel [%g, %g] is beside the model", (double)x, (double)y); return false; }
    *in = s;
    return true;
}
static bool pinned(Onlook *o, const OnlookModel *a, const Past *past, const char *rel, const Json *l, OnlookPins *out) {
    enum { LEAST = 4, MOST = 40 };
    static const char SAYS[] = "points is four or more places seen on the photo and on the model, spread out and not all in one plane: [[px, py, sx, sy], ..], the photo's pixel and the last sheet's, or [px, py, x, y, z] with metres";
    Mem *m = o->m;
    if (l->kind != JSON_LIST || l->n < LEAST || l->n > MOST) { o->why = SAYS; return false; }
    for (size_t i = 0; i < l->n; i++) {
        double x[5];
        const Json *p = json_at(l, i);
        const Shown *in;
        V3 at;
        if (p->kind != JSON_LIST || p->n < 4 || p->n > 5) { o->why = SAYS; return false; }
        for (size_t k = 0; k < p->n; k++) if (!json_f64(json_at(p, k), &x[k]) || !(fabs(x[k]) < 1e6)) { o->why = SAYS; return false; }
        if (p->n == 5) at = v3((float)x[2], (float)x[3], (float)x[4]);
        else if (!clicked_on(o, a, past, rel, (float)x[2], (float)x[3], &at, &in)) { o->why = SAY("point %zu: %s", i + 1, o->why); return false; }
        PUSH(m, *out, ((OnlookPin){x[0], x[1], at}));
    }
    return true;
}

// ---- the photograph
static bool photo_of(Onlook *o, const Json *req, const OnlookModel *a, const char *rel, Past *past, Photo *p, const char **said) {
    Mem *m = o->m;
    const Json *j = json_get(req, "photo"), *piece = json_get(req, "piece"), *points = json_get(req, "points");
    Bytes b;
    if (j->kind == JSON_NULL) { if (piece->kind != JSON_NULL || points->kind != JSON_NULL) { o->why = "piece and points are of a photograph: say photo=\"refs/x.jpg\" too"; return false; } return true; }
    if (j->kind != JSON_TEXT || !j->n) { o->why = "photo is a picture's path, a PNG, JPEG or WebP"; return false; }
    p->path = SAY("%.*s", (int)j->n, j->text);
    if (!folder_read(m, o->with->root, p->path, &b, &o->why)) return false;
    if (!snap_read(m, b.p, b.n, 4096, o->with->threads, &p->is, &o->why)) { o->why = SAY("%s: %s", p->path, o->why); return false; }
    if (points->kind != JSON_NULL) {
        // Of the file's own pixels, whatever was read of it.
        const float by = p->is.by > 0.f ? p->is.by : 1.f;
        const size_t size[2] = {place((double)((float)p->is.w / by) + .5), place((double)((float)p->is.h / by) + .5)};
        OnlookPins pins = {0};
        if (!pinned(o, a, past, rel, points, &pins) || !onlook_photo(o, &pins, size, &p->eye, said)) return false;
        p->has = true;
        stands(m, &past->photos, p->path, &p->eye);
    } else { const OnlookEye *e = stood(&past->photos, p->path); if (e) { p->eye = *e; p->has = true; } }
    if (piece->kind == JSON_NULL) return true;
    double x[4];
    const char *t = piece->kind == JSON_TEXT ? SAY("%.*s", (int)piece->n, piece->text) : NULL;
    bool ok = true;
    for (size_t k = 0; k < 4 && ok; k++) {
        if (t) { char *end; x[k] = strtod(t, &end); ok = end != t && (k < 3 ? *end == ',' : !*end); t = end + (k < 3 && ok); }
        else ok = piece->kind == JSON_LIST && piece->n == 4 && json_f64(json_at(piece, k), &x[k]);
    }
    // In shares, or in the file's own pixels.
    if (ok && (x[2] > 1. || x[3] > 1.)) for (size_t k = 0; k < 4; k++) x[k] *= (double)p->is.by / (double)(k % 2 ? p->is.h : p->is.w);
    if (!ok || !(x[0] >= 0. && x[1] >= 0. && x[2] <= 1.001 && x[3] <= 1.001 && x[2] - x[0] > .002 && x[3] - x[1] > .002)) { o->why = "piece is the part of the photo to lay beside: [left, top, right, bottom], in shares of it (0 to 1) or in its pixels"; return false; }
    for (size_t k = 0; k < 4; k++) p->piece[k] = (float)leastf((float)x[k], 1.f);
    p->cut = true;
    return true;
}
/// A piece of it, as large as fits into `w` by `h`.
static SeePhoto piece_of(Mem *m, const Photo *p, const float part[4], size_t w, size_t h, unsigned threads) {
    const size_t x = place((double)(part[0] * (float)p->is.w)), y = place((double)(part[1] * (float)p->is.h));
    size_t wide_ = place((double)((part[2] - part[0]) * (float)p->is.w) + .5), high = place((double)((part[3] - part[1]) * (float)p->is.h) + .5);
    wide_ = wide_ ? wide_ : 1;
    high = high ? high : 1;
    if (x + wide_ > p->is.w) wide_ = p->is.w > x ? p->is.w - x : 1;
    if (y + high > p->is.h) high = p->is.h > y ? p->is.h - y : 1;
    SeePhoto o = {0};
    const double by = least((double)w / (double)wide_, (double)h / (double)high);
    o.w = place((double)wide_ * by + .5);
    o.h = place((double)high * by + .5);
    o.w = o.w ? o.w > w ? w : o.w : 1;
    o.h = o.h ? o.h > h ? h : o.h : 1;
    Rgbas cut = {0};
    SIZED(m, cut, wide_ * high);
    for (size_t j = 0; j < high; j++) for (size_t i = 0; i < wide_; i++) cut.p[j * wide_ + i] = AT(p->is.px, (y + j) * p->is.w + x + i);
    if (o.w <= wide_ && o.h <= high) { o.px = snap_shrink(m, wide_, high, cut.p, (size_t[2]){o.w, o.h}, threads); return o; }
    // Larger than it is: between its pixels.
    SIZED(m, o.px, o.w * o.h);
    for (size_t i = 0; i < o.px.n; i++) {
        const float u = withinf(((float)(i % o.w) + .5f) / (float)by - .5f, 0.f, (float)(wide_ - 1)), v = withinf(((float)(i / o.w) + .5f) / (float)by - .5f, 0.f, (float)(high - 1));
        const size_t a = place((double)u), b = place((double)v), a1 = a + 1 < wide_ ? a + 1 : a, b1 = b + 1 < high ? b + 1 : b;
        const float s = u - (float)a, t = v - (float)b;
        for (int c = 0; c < 4; c++) o.px.p[i].c[c] = (uint8_t)place((double)(((float)AT(cut, b * wide_ + a).c[c] * (1.f - s) + (float)AT(cut, b * wide_ + a1).c[c] * s) * (1.f - t) + ((float)AT(cut, b1 * wide_ + a).c[c] * (1.f - s) + (float)AT(cut, b1 * wide_ + a1).c[c] * s) * t + .5f));
    }
    return o;
}
/// The model's outline and the edges between its parts, over the photograph it is seen like.
static void outlined(Mem *m, const OnlookModel *a, const SeeCam *cam, SeePhoto *on, unsigned threads) {
    const SeeSeen g = see_seen(m, a->body.mesh, cam, (size_t[2]){on->w, on->h}, NULL, threads);
    for (size_t y = 0; y + 1 < g.h; y++) for (size_t x = 0; x + 1 < g.w; x++) {
        const uint32_t t = AT(g.tri, y * g.w + x), r = AT(g.tri, y * g.w + x + 1), d = AT(g.tri, (y + 1) * g.w + x);
        const bool edge = (t == SEE_NONE) != (r == SEE_NONE) || (t == SEE_NONE) != (d == SEE_NONE);
        const bool part = !edge && t != SEE_NONE && r != SEE_NONE && d != SEE_NONE && (AT(a->body.part, t) != AT(a->body.part, r) || AT(a->body.part, t) != AT(a->body.part, d));
        if (edge) { const Rgba c = {{255, 60, 40, 255}}; AT(on->px, y * g.w + x) = c; AT(on->px, y * g.w + x + 1) = c; AT(on->px, (y + 1) * g.w + x) = c; }
        else if (part) AT(on->px, y * g.w + x) = (Rgba){{255, 200, 60, 255}};
    }
}

// ---- the sheet
typedef struct { SightPanels all; Showns eyes; size_t x, y, high; } Laid;
static void lay(Mem *m, Laid *l, SeePhoto is, const char *head, const OnlookEye *eye) {
    if (l->x && l->x + is.w > WIDE) { l->x = 0; l->y += l->high + 3; l->high = 0; }
    PUSH(m, l->all, ((SightPanel){.is = is, .head = head, .x = l->x, .y = l->y}));
    if (eye) PUSH(m, l->eyes, ((Shown){l->x, l->y + HEAD, is.w, is.h, *eye}));
    l->x += is.w + 3;
    l->high = is.h + HEAD > l->high ? is.h + HEAD : l->high;
}
static void next(Laid *l) { if (l->x) { l->y += l->high + 3; l->x = l->high = 0; } }
/// How long something is there: a bar of a round length.
static void barred(Mem *m, SeePaper *p, const Shown *s, V3 at) {
    const SeeCam c = onlook_cam(&s->eye);
    const float px = see_pixel(&c, s->w, see_far(&c, at)), want = px * (float)s->w * .22f, ten = powf(10.f, floorf(log2f(mostf(want, 1e-9f)) * .30103f + 1e-5f));
    const float is = want / ten >= 5.f ? 5.f * ten : want / ten >= 2.f ? 2.f * ten : ten;
    const size_t n = place((double)(is / mostf(px, 1e-12f)) + .5);
    if (n < 8 || n + 20 > s->w || s->h < 40) return;
    see_fill(p, s->x + 8, s->y + s->h - 11, n + 2, 5, (Rgba){{20, 20, 22, 255}});
    see_fill(p, s->x + 9, s->y + s->h - 10, n, 3, (Rgba){{245, 245, 245, 255}});
    see_say(p, is >= 1.f ? SAY("%g m", (double)is) : is >= .00999f ? SAY("%g cm", round((double)is * 1e4) / 100.) : SAY("%g mm", round((double)is * 1e5) / 100.), (int64_t)(s->x + n + 14), (int64_t)(s->y + s->h) - 13, 1, (Rgba){{245, 245, 245, 255}});
}

// ---- what is wrong
/// Whether one length is another by a power of ten, as where centimetres were taken for metres; 0: it is not.
static double tens(double is, double was) {
    static const double BY[] = {10., 100., 1000.};
    for (size_t k = 0; k < 3; k++) { const double x = is / was; if (fabs(x / BY[k] - 1.) < .03) return BY[k]; if (fabs(x * BY[k] - 1.) < .03) return 1. / BY[k]; }
    return 0.;
}
static const char *tens_said(Mem *m, double by) { return by > 1. ? SAY("%g times too large: a .glb is in metres, so multiply its points by %g", by, 1. / by) : SAY("%g times too small: a .glb is in metres, so multiply its points by %g", 1. / by, 1. / by); }
/// The size of the brief against what there is, wide, deep and high.
static const char *sized(Onlook *o, const OnlookModel *a, const Json *j) {
    static const char *const WAYS[3] = {"x (wide)", "y (deep)", "z (high)"};
    Mem *m = o->m;
    const V3 p = a->lo, q = a->hi;
    const char *t = "";
    double by = 0.;
    size_t many = 0, same = 0;
    if (j->kind != JSON_LIST || j->n != 3) { o->why = "size is what the brief says: [wide, deep, high] in metres, null for one it does not say"; return NULL; }
    for (size_t k = 0; k < 3; k++) {
        double x;
        const Json *n = json_at(j, k);
        if (n->kind == JSON_NULL) continue;
        if (!json_f64(n, &x) || !(x > 0. && x < 1e6)) { o->why = "size is what the brief says: [wide, deep, high] in metres, null for one it does not say"; return NULL; }
        const double is = (double)fabsf(q.c[k] - p.c[k]);
        const double ten = tens(is, x);
        many++;
        if (ten > 0. && (same == 0 || fabs(ten / by - 1.) < 1e-6)) { by = ten; same++; }
        if (fabs(is / x - 1.) > .05) t = SAY("%s%s%s is %.3g m, the brief has %.3g", t, *t ? "; " : "", WAYS[k], is, x);
    }
    if (many && same == many) t = SAY("%s: it is %s", t, tens_said(m, by));
    return t;
}
static void judged(Onlook *o, OnlookModel *a) {
    if (a->judged) return;
    GlanceNumber n[GLANCE_KINDS];
    a->wrong = glance_look(&a->mem, &a->body, o->with->threads, n);
    onlook_lap(o, "judged");
    onlook_great(o, a);
    onlook_lap(o, "great");
    a->judged = true;
}

static bool shows_of(Onlook *o, const Json *j, bool out[ONLOOK_SHOWS]) {
    static const char *const NO = "show is lit, clay, color, normals, texels, or some of those: [\"clay\", \"color\"]";
    size_t any = 0;
    if (j->kind == JSON_NULL) return true;
    for (size_t i = 0; i < (j->kind == JSON_LIST ? j->n : 1); i++) {
        const Json *q = j->kind == JSON_LIST ? json_at(j, i) : j;
        if (q->kind != JSON_TEXT) { o->why = NO; return false; }
        for (size_t from = 0; from <= q->n; ) {
            size_t to = from;
            while (to < q->n && q->text[to] != ',' && q->text[to] != ' ') to++;
            bool is = to == from;
            for (int k = 0; k < ONLOOK_SHOWS; k++) if (to - from == strlen(onlook_shows[k]) && !memcmp(q->text + from, onlook_shows[k], to - from)) { out[k] = is = true; any++; }
            if (!is) { o->why = NO; return false; }
            from = to + 1;
        }
    }
    return any || (o->why = NO, false);
}
static bool flag(Onlook *o, const Json *req, const char *key, bool *out) {
    const Json *j = json_get(req, key);
    Mem *m = o->m;
    *out = j->kind == JSON_TRUE;
    if (j->kind == JSON_NULL || j->kind == JSON_TRUE || j->kind == JSON_FALSE) return true;
    o->why = SAY("%s is true or false", key);
    return false;
}
/// Without the colours that only `check`'s own pictures of a fault have.
static const char *uncoloured(Mem *m, const char *t) {
    static const char *const HAS[] = {"(orange) ", " (blue)"};
    Bytes o = {0};
    for (size_t i = 0, n = strlen(t); i < n;) {
        size_t skip = 0;
        for (int k = 0; k < 2; k++) if (!strncmp(t + i, HAS[k], strlen(HAS[k]))) skip = strlen(HAS[k]);
        if (!skip) PUSH(m, o, (uint8_t)t[i]);
        i += skip ? skip : 1;
    }
    PUSH(m, o, 0);
    return (const char *)o.p;
}
/// What goes under z = 0 of a thing some of whose stuffs stand on it, by stuff: how deep and where. Roots and posts are meant to and a coat is not, which nobody can tell from
/// the file: so it is told and not called wrong. "" where nothing does, or nothing stands there.
static const char *under(Mem *m, const OnlookModel *a) {
    const Mesh *s = a->body.mesh;
    const Layer *l = mesh_layer(s, "mat");
    const size_t n = a->body.looks.n;
    if (!l || l->data.kind != OF_U32 || !n) return "";
    V3s low = {0};
    SIZED(m, low, n);
    FILL(low, v3(0.f, 0.f, FLT_MAX));
    float top = 0.f, deep = 0.f;
    for (size_t i = 0; i < s->corners.n; i++) {
        const V3 p = AT(s->at, AT(s->corners, i));
        const uint32_t k = AT(l->data.u32, i / 3);
        top = mostf(top, p.c[2]);
        deep = mostf(deep, -p.c[2]);
        if (k < n && p.c[2] < AT(low, k).c[2]) AT(low, k) = p;
    }
    // Made round its own middle, or hung by its top, it stands nowhere. A sole is pressed in by some 3 mm, and a beast of 2 m had its claws in the ground to 13.
    const float least_ = mostf(.002f, .004f * top);
    bool stands = false;
    for (size_t k = 0; k < n; k++) stands |= fabsf(AT(low, k).c[2]) <= least_ / 2.f;
    if (!stands || deep * 4.f > top) return "";
    const char *all = "";
    for (size_t k = 0; k < n; k++) if (AT(low, k).c[2] < -least_) all = SAY("%s%s%s goes %.3g mm under z = 0, at %s", all, *all ? "; " : "", AT(a->body.looks, k).name, (double)-AT(low, k).c[2] * 1e3, onlook_place(m, a, AT(low, k)));
    return all;
}
/// How long ago it was written, where that is some minutes.
static const char *aged(Mem *m, const char *root, const char *rel) {
    struct stat is;
    if (stat(*rel == '/' ? rel : SAY("%s/%s", root, rel), &is)) return "";
    const double mins = (double)(time(NULL) - is.st_mtime) / 60.;
    return mins < 2. ? "" : mins < 100. ? SAY(", written %.0f minutes ago", mins) : SAY(", written %.0f hours ago", mins / 60.);
}
static void stages_said(const Onlook *o, Doc *v) {
    Mem *m = o->m;
    Doc *q = stuff_doc_object(m);
    for (size_t i = 0; i < o->laps.n; i++) stuff_doc_set(m, q, o->laps.p[i].what, stuff_doc_real(m, round(o->laps.p[i].secs * 1e4) / 1e4));
    stuff_doc_set(m, v, "stages", q);
}
static const char *key_said(Mem *m, const OnlookModel *a) { const char *t = ""; for (size_t i = 0; i < 12; i++) t = SAY("%s%02x", t, a->key[i]); return t; }
/// Both sheets into `v`: where they lie, what the near one is of, and that nothing here has judged it.
static bool sheets(Onlook *o, const OnlookModel *a, const char *rel, Past *past, Doc *v) {
    Mem *m = o->m;
    const char *root = o->with->root, *then = NULL, *why;
    const OnlookReach r = onlook_reach(a, past->reach);
    const OnlookModel *b = NULL;
    SinceAt at;
    bool is = false;
    // Without a version of before, or one that can be read, it is shown alone.
    if (since_then(m, o->star, root, rel, "before", &at, &then, &is, &why) && is) { b = onlook_model(o, at.root, at.rel); if (b == a) b = NULL; }
    Doc *near_ = stuff_doc_list(m);
    const SeePaper whole = onlook_stranger(o, a, b, r), near = onlook_closest(o, a, r, near_);
    const Bytes one = see_png(m, &whole), two = see_png(m, &near);
    const char *to[2] = {home(m, rel, "-whole.png"), home(m, rel, "-near.png")};
    if (!folder_write(m, root, to[0], one.p, one.n, &o->why) || !folder_write(m, root, to[1], two.p, two.n, &o->why)) return false;
    past->sheets = key_said(m, a);
    stuff_doc_set(m, v, "whole", stuff_doc_text(m, to[0]));
    stuff_doc_set(m, v, "nearest", stuff_doc_text(m, to[1]));
    stuff_doc_set(m, v, "patches", near_);
    stuff_doc_set(m, v, "unjudged", stuff_doc_text(m, SAY("form, proportion, what holds it, whether one believes it: look at both pictures%s%s", onlook_bare(a) ? "; it has no paint yet, now its form is cheap to change" : "", past->reach.seen > 0.f ? "" : SAY(" (seen from %.2g m, nearest %.2g: sheets=[%.2g, %.2g] says others)", (double)r.seen, (double)r.near, (double)r.seen, (double)r.near))));
    onlook_lap(o, "sheets written");
    return true;
}
// ---- one who has not made it
/// Who in this folder was told of a fresh eye, or had one, by how large the thing is: a mended model and its file under another name are the same one. Gone after a day.
typedef struct { double size[3], told, had; uint64_t times; const char *file; } Eyed;
LIST(Eyed, Eyeds);
static const char EYED[] = ".relay-art/look/stranger.json";
enum { DAY = 86400, AGAIN = 1500, TIMES = 2 };
static Eyed *eyed(Onlook *o, const OnlookModel *a, Eyeds *all) {
    Mem *m = o->m;
    Json j;
    bool is;
    const char *why;
    const double now = (double)time(NULL);
    Eyed *own = NULL, x = {.file = ""};
    if (folder_json(m, o->with->root, EYED, true, &j, &is, &why) && is) for (size_t i = 0; i < j.n && i < KEPT; i++) {
        const Json *q = json_at(&j, i), *f = json_get(q, "file");
        Eyed e = {.file = f->kind == JSON_TEXT ? SAY("%.*s", (int)f->n, f->text) : ""};
        bool ok = json_f64(json_get(q, "told"), &e.told) && json_f64(json_get(q, "had"), &e.had) && json_u64(json_get(q, "times"), &e.times);
        for (size_t k = 0; k < 3 && ok; k++) ok = json_f64(json_at(json_get(q, "size"), k), &e.size[k]);
        if (ok && now - most(e.told, e.had) < (double)DAY) PUSH(m, *all, e);
    }
    for (int k = 0; k < 3; k++) x.size[k] = (double)(a->hi.c[k] - a->lo.c[k]);
    for (size_t i = 0; i < all->n && !own; i++) {
        bool near = true;
        for (int k = 0; k < 3; k++) near &= fabs(all->p[i].size[k] - x.size[k]) <= .1 * most(all->p[i].size[k], x.size[k]) + 1e-4;
        if (near) own = &all->p[i];
    }
    if (!own) { PUSH(m, *all, x); own = &all->p[all->n - 1]; }
    return own;
}
static bool eyed_put(Onlook *o, const Eyeds *all) {
    Mem *m = o->m;
    Doc *l = stuff_doc_list(m);
    for (size_t i = all->n > KEPT ? all->n - KEPT : 0; i < all->n; i++) {
        const Eyed *e = &all->p[i];
        Doc *q = stuff_doc_object(m), *s = stuff_doc_list(m);
        for (int k = 0; k < 3; k++) stuff_doc_add(m, s, stuff_doc_real(m, e->size[k]));
        stuff_doc_set(m, q, "size", s);
        stuff_doc_set(m, q, "told", stuff_doc_real(m, e->told));
        stuff_doc_set(m, q, "had", stuff_doc_real(m, e->had));
        stuff_doc_set(m, q, "times", stuff_doc_whole(m, e->times));
        stuff_doc_set(m, q, "file", stuff_doc_text(m, e->file));
        stuff_doc_add(m, l, q);
    }
    const Bytes b = folder_text(m, l);
    return folder_write(m, o->with->root, EYED, b.p, b.n, &o->why);
}
/// Most of what is seen of it has a picture or colours of its own.
static bool painted(const OnlookModel *a) {
    const Mesh *s = a->body.mesh;
    const Layer *l = mesh_layer(s, "mat");
    double all = 0., has = 0.;
    if (mesh_layer(s, "color")) return true;
    for (size_t t = 0; t < s->corners.n / 3; t++) {
        const Tri3 q = review_tri(s, t);
        const double big = (double)len(cross(sub(q.p[1], q.p[0]), sub(q.p[2], q.p[0])));
        const uint32_t k = l && l->data.kind == OF_U32 ? AT(l->data.u32, t) : 0;
        all += big;
        if (k < a->lit.n && a->lit.p[k].color_map.of) has += big;
    }
    return has > .6 * all;
}
/// Once for a painted model whose check found no error, and once more when a later one comes by; never to who had it done.
static const char *stranger_said(Onlook *o, const OnlookModel *a) {
    Mem *m = o->m;
    Eyeds all = {0};
    if (a->body.mesh->corners.n < LEAST || !painted(a)) return NULL;
    Eyed *e = eyed(o, a, &all);
    const double now = (double)time(NULL);
    if (e->had > 0. || e->times >= TIMES || (e->times && now - e->told < (double)AGAIN) || !strcmp(e->file, key_said(m, a))) return NULL;
    e->told = now;
    e->times++;
    e->file = key_said(m, a);
    // What cannot be kept is not said, or it would be said every time.
    return eyed_put(o, &all) ? "who has not made it sees what you no longer see: look with words=\"what it is, how it is used\" makes a folder of pictures with the question for a fresh agent" : NULL;
}
/// The folder somebody gets who has not made it: its pictures, and what they are asked.
static Doc *handed(Onlook *o, OnlookModel *a, const char *rel, const Json *words) {
    static const char *const NAMES[HANDS] = {"sides.png", "turned.png", "near-1.png", "near-2.png"}, NO[] = "words is what it is and how it is used, as its maker was asked for it: words=\"a saddle for weeks in the desert: the pack is tied behind, the rider's knee lies in front\"";
    enum { MOST = 2000 };
    Mem *m = o->m;
    const char *root = o->with->root;
    if (words->kind != JSON_TEXT || words->n < 8 || words->n > MOST || !memchr(words->text, ' ', words->n)) return folder_fail(m, NO);
    const Past past = past_of(m, root, rel);
    const OnlookReach r = onlook_reach(a, past.reach);
    OnlookHand is;
    if (!onlook_hand(o, a, r, &is)) return folder_fail(m, o->why);
    const char *in = home(m, rel, "-stranger");
    for (size_t k = 0; k < HANDS; k++) {
        const Bytes b = see_png(m, &is.of[k]);
        if (!folder_write(m, root, SAY("%s/%s", in, SPOT(NAMES, k)), b.p, b.n, &o->why)) return folder_fail(m, o->why);
    }
    const char *ask = SAY("This is a model for a game: %.*s\n\n"
        "Look at the four pictures beside this text, and at nothing else: sides.png and turned.png (all of it; the letters are places), near-1.png and near-2.png (those places A to H, each %.2g m wide).\n"
        "Name its five worst faults, the worst first. Of each: in which picture and where you see it, what is wrong, and how it would be if it were real.\n"
        "Ask of every part: would it work, and for whom? What holds it? Does it hang, bend, press and wear as it would? What is in the way of its use? Is its stuff at once what it is? "
        "Is it as long, thick and large as it has to be?\n"
        "No praise, no marks, no guess at how it was made. Say only what you see; where you are not sure, say so.\n", (int)words->n, words->text, (double)(.37f * r.near));
    if (!folder_write(m, root, SAY("%s/ask.txt", in), ask, strlen(ask), &o->why)) return folder_fail(m, o->why);
    Eyeds all = {0};
    eyed(o, a, &all)->had = (double)time(NULL);
    if (!eyed_put(o, &all)) return folder_fail(m, o->why);
    Doc *v = stuff_doc_object(m);
    stuff_doc_set(m, v, "folder", stuff_doc_text(m, in));
    stuff_doc_set(m, v, "next", stuff_doc_text(m, "a fresh agent gets this folder and no word of yours: \"do what ask.txt says\". Then look at each fault it names, and mend the worst"));
    return v;
}
static Doc *look(Onlook *o, const Json *req) {
    static const float WAYS[3][2] = {{38.f, 16.f}, {-90.f, 6.f}, {-142.f, 16.f}};
    static const char *const NAMES[3] = {"3/4", "right", "3/4 back right"};
    Mem *m = o->m;
    const Json *path = json_get(req, "path"), *from = json_get(req, "from"), *with = json_get(req, "before"), *light = json_get(req, "light");
    const char *root = o->with->root, *rel, *then = NULL, *said = NULL, *size = "";
    bool shows[ONLOOK_SHOWS] = {0}, fresh, clean, stages, none = false;
    OnlookNears nears = {0};
    double wide_ = 0.;
    OnlookLight lit = ONLOOK_NEUTRAL;
    if (path->kind != JSON_TEXT || !path->n) return folder_fail(m, "look needs path: a .glb or an .fbx");
    rel = SAY("%.*s", (int)path->n, path->text);
    if (!shows_of(o, json_get(req, "show"), shows) || !flag(o, req, "fresh", &fresh) || !flag(o, req, "clean", &clean) || !flag(o, req, "stages", &stages) || !onlook_nears(o, json_get(req, "near"), &nears)) return folder_fail(m, o->why);
    if (light->kind != JSON_NULL) { int k = 0; while (k < ONLOOK_LIGHTS && !json_is(light, onlook_lights[k])) k++; if (k == ONLOOK_LIGHTS) return folder_fail(m, "light is neutral, day or night"); lit = (OnlookLight)k; }
    if (json_get(req, "across")->kind != JSON_NULL && (!json_f64(json_get(req, "across"), &wide_) || !(wide_ > 1e-5 && wide_ < 1e5))) return folder_fail(m, "across is how many metres of it a near picture shows, such as 0.1");
    const Json *hair = json_get(req, "hair");
    const bool strips = json_is(hair, "strips");
    if (hair->kind != JSON_NULL && !strips && !json_is(hair, "real")) return folder_fail(m, HAIRS_WHICH);
    OnlookModel *a = onlook_model(o, root, rel), *b = NULL;
    if (!a) return folder_fail(m, o->why);
    onlook_hairs(o, a, root, rel);
    // Its versions are c/since's: this one is kept, so that the next can be laid beside it.
    BodyNames files = {0};
    PUSH(m, files, rel);
    if (!a->noted) since_note(root, rel, &files);
    a->noted = true;
    onlook_lap(o, "version kept");
    const Json *both = json_get(req, "sheets");
    OnlookReach reach = {0};
    if (both->kind != JSON_NULL && both->kind != JSON_TRUE && both->kind != JSON_FALSE && !json_is(both, "new") && !reach_read(both, &reach)) return folder_fail(m, "sheets is true, or from how many metres it is first seen and how near one comes: [4, .5]");
    if (json_get(req, "words")->kind != JSON_NULL) return handed(o, a, rel, json_get(req, "words"));
    // `new`, as `check` asks: nothing of a file they were made of already, or of a trial of some few triangles.
    if (both->kind == JSON_TRUE || json_is(both, "new") || reach.seen > 0.f) {
        Past past = past_of(m, root, rel);
        Doc *v = stuff_doc_object(m);
        // A check that found no error asks as `clean`.
        const char *other = json_is(both, "new") && clean ? stranger_said(o, a) : NULL;
        if (other) stuff_doc_set(m, v, "stranger", stuff_doc_text(m, other));
        if (json_is(both, "new") && (a->body.mesh->corners.n < LEAST || !strcmp(past.sheets, key_said(m, a)))) return v;
        if (reach.seen > 0.f) past.reach = reach;
        if (!sheets(o, a, rel, &past, v) || !past_put(m, root, rel, &past, &o->why)) return folder_fail(m, o->why);
        if (stages) stages_said(o, v);
        return v;
    }
    if (with->kind != JSON_NULL && with->kind != JSON_FALSE) {
        SinceAt at;
        bool is;
        uint64_t n;
        const char *name = with->kind == JSON_TEXT ? SAY("%.*s", (int)with->n, with->text) : json_u64(with, &n) ? SAY("%llu", (unsigned long long)n) : with->kind == JSON_TRUE ? "before" : NULL;
        if (!name || !strcmp(name, "HEAD")) return folder_fail(m, "before is true, or a version's number or name as snap has it, or another file");
        if (!since_then(m, o->star, root, rel, name, &at, &then, &is, &o->why)) return folder_fail(m, o->why);
        if (!is) none = true;
        else {
            // Of the two that are kept this one is the last used, so it stays while the other is read.
            b = onlook_model(o, at.root, at.rel);
            if (!b) return folder_fail(m, o->why);
            if (b != a) onlook_hairs(o, b, at.root, at.rel);
            a->used = shoot_now();
            if (b == a) { b = NULL; none = true; }
        }
    }
    if (json_get(req, "size")->kind != JSON_NULL && !(size = sized(o, a, json_get(req, "size")))) return folder_fail(m, o->why);
    Past past = fresh ? (Past){.glow = "", .file = "", .sheets = ""} : past_of(m, root, rel);
    Photo photo = {0};
    if (!photo_of(o, req, a, rel, &past, &photo, &said)) return folder_fail(m, o->why);
    // ---- where from
    OnlookStands all = {0};
    float ways[8][2];
    const char *names[8];
    size_t n = 0;
    if (from->kind != JSON_NULL) {
        const bool many = from->kind == JSON_LIST && from->n && json_at(from, 0)->kind != JSON_NUMBER;
        if (many && from->n > 8) return folder_fail(m, "from takes eight sides at most");
        for (size_t i = 0; i < (many ? from->n : 1); i++, n++) if (!onlook_way(o, many ? json_at(from, i) : from, SPOT(ways, n), &SPOT(names, n))) return folder_fail(m, o->why);
    }
    // A photograph has a piece of its own beside each view only where its camera is known; else it is laid once, before all, and takes nothing from the others.
    const bool each = photo.path && photo.has && !photo.cut && (nears.n || !n);
    const uint32_t side = nears.n > 2 || (nears.n && each && shows[ONLOOK_LIT] && shows[ONLOOK_CLAY]) ? LESS : CLOSE;
    for (size_t i = 0; i < nears.n; i++) {
        OnlookNear *q = &nears.p[i];
        const OnlookEye *clicked = NULL;
        if (q->n == 2) {
            const Shown *s = NULL;
            V3 at;
            if (!clicked_on(o, a, &past, rel, q->v[0], q->v[1], &at, &s)) return folder_fail(m, o->why);
            const float far = see_pixel(&(SeeCam){onlook_cam(&s->eye).eye, {0.f, 0.f}}, s->w, see_far(&(SeeCam){onlook_cam(&s->eye).eye, {0.f, 0.f}}, at)) * (float)s->w;
            // A quarter of what was seen there.
            *q = (OnlookNear){.v = {at.c[0], at.c[1], at.c[2], wide_ > 0. ? (float)wide_ : far / 4.f}, .n = 4};
            clicked = &s->eye;
        }
        OnlookStand t;
        for (size_t k = 0; k < (n ? n : 1); k++) { if (!onlook_near(o, a, q, (float)wide_, n ? SPOT(ways, k) : NULL, clicked, side, &t)) return folder_fail(m, o->why); PUSH(m, all, t); }
    }
    const bool over = photo.path && photo.has && !n && !photo.cut;
    if (!nears.n) {
        if (over) PUSH(m, all, ((OnlookStand){.name = "as the photo", .key = "", .eye = photo.eye, .at = mul(add(a->lo, a->hi), .5f)}));
        else if (!n && photo.path) PUSH(m, all, onlook_whole(o, a, WAYS[0], NAMES[0], CLOSE));
        else if (n) for (size_t i = 0; i < n; i++) PUSH(m, all, onlook_whole(o, a, SPOT(ways, i), SPOT(names, i), n < 3 ? CLOSE : WHOLE));
        else for (size_t i = 0; i < 3; i++) PUSH(m, all, onlook_whole(o, a, SPOT(WAYS, i), SPOT(NAMES, i), WHOLE));
    }
    const char *moved = "";
    for (size_t i = 0; i < all.n; i++) {
        OnlookStand *t = &all.p[i];
        if (!*t->key) continue;
        const OnlookEye *was = stood(&past.eyes, t->key);
        if (was && was->size[0] == t->eye.size[0] && was->size[1] == t->eye.size[1]) { if (t->near || holds(a, was)) { t->eye = *was; t->at = t->near ? was->to : t->at; t->kept = true; } else moved = SAY("%s%s%s", moved, *moved ? ", " : "", t->name); }
        stands(m, &past.eyes, t->key, &t->eye);
    }
    if (json_get(req, "show")->kind == JSON_NULL) { shows[ONLOOK_LIT] = true; shows[ONLOOK_CLAY] = !b && (!photo.path || over); }
    onlook_lap(o, "cameras");
    // ---- drawn
    Laid l = {0};
    OnlookDrawn how = {0}, first = {0};
    const unsigned threads = o->with->threads;
    // Whole ones stand in rows of one kind, to be held against each other; a near one stands beside its photograph, its clay and how it was.
    const bool rows = !nears.n && !photo.path && !b;
    const size_t outer = rows ? ONLOOK_SHOWS : all.n, inner = rows ? all.n : ONLOOK_SHOWS;
    V3s ats = {0};
    size_t kinds = 0;
    bool beside = false;                    // the photograph lies there
    for (int k = 0; k < ONLOOK_SHOWS; k++) kinds += shows[k];
    for (size_t p = 0; p < outer; p++) {
        if (!photo.path || each || kinds > 1 || b) next(&l);
        if (!rows && photo.path) {
            const OnlookStand *t = &all.p[p];
            float part[4] = {0.f, 0.f, 1.f, 1.f};
            const float *is = photo.cut ? photo.piece : part;
            OnlookEye e = photo.eye;
            bool own = over;
            // Near, and its camera is known: the same place on it, as wide, and the model from there.
            if (t->near && !photo.cut && photo.has) {
                const SeeCam c = onlook_cam(&photo.eye);
                const V2 q = see_at(&c, t->at);
                const float px = see_pixel(&c, photo.is.w, see_far(&c, t->at)), half = t->across / mostf(px, 1e-12f) / (float)photo.is.w / 2.f, tall = half * (float)photo.is.w / (float)photo.is.h;
                if (q.c[0] - half < 1.f && q.c[0] + half > 0.f && q.c[1] - tall < 1.f && q.c[1] + tall > 0.f && half > 0.f) {
                    part[0] = withinf(q.c[0] - half, 0.f, .995f); part[1] = withinf(q.c[1] - tall, 0.f, .995f); part[2] = withinf(q.c[0] + half, part[0] + .004f, 1.f); part[3] = withinf(q.c[1] + tall, part[1] + .004f, 1.f);
                    copy(e.part, part, sizeof e.part);
                    all.p[p].eye = e;
                    own = true;
                }
            }
            if (own || !beside) {
                // No higher than what lies beside it. Of the small ones three make a row: as many of them beside it as fill the last one.
                const uint32_t tall_ = own ? CLOSE : nears.n ? side : n < 3 ? CLOSE : WHOLE;
                const size_t small = own || tall_ == CLOSE || kinds > 1 ? 1 : all.n % 3;
                SeePhoto q = piece_of(m, &photo, is, small == 2 ? WIDE - 2 * (tall_ + 3) : CLOSE, tall_, threads);
                beside = true;
                if (own) { copy(e.part, part, sizeof e.part); all.p[p].eye = e; const SeeCam c = onlook_cam(&e); if (over) outlined(m, a, &c, &q, threads); }
                lay(m, &l, q, over ? "photo, the model's outline on it" : "photo", over ? &e : NULL);
                if (over) PUSH(m, ats, t->at);
                if (own) { all.p[p].wide = q.w; all.p[p].high = q.h; }
                if (!small) next(&l);
            }
        }
        for (size_t k = 0; k < inner; k++) {
            const OnlookStand *t = &all.p[rows ? k : p];
            const OnlookShow show = (OnlookShow)(rows ? p : k);
            if (!SPOT(shows, show)) continue;
            const OnlookEye *e = &t->eye;
            size_t px[2] = {place((double)((float)e->size[0] * (e->part[2] - e->part[0])) + .5), place((double)((float)e->size[1] * (e->part[3] - e->part[1])) + .5)};
            if (t->wide) { px[0] = t->wide; px[1] = t->high; }
            for (int d = 0; d < 2; d++) px[d] = px[d] < 16 ? 16 : px[d] > 2048 ? 2048 : px[d];
            for (int q = 0; q < (b ? 2 : 1); q++) {
                SeePhoto is;
                if (o->with->stop.stop && o->with->stop.stop(o->with->stop.of)) return folder_fail(m, "it was stopped");
                if (!onlook_draw(o, q ? b : a, e, px, (OnlookHow){show, lit, clean, t->near, strips}, &is, &how)) return folder_fail(m, o->why);
                if (how.traced && !first.traced) first = how;
                const char *light_ = show == ONLOOK_LIT ? SAY(" %s", onlook_lights[lit]) : how.square ? SAY(", a square is %u", how.square) : "";
                const bool flat_ = a->hairs && (strips || show != ONLOOK_LIT || !(q ? b : a)->hairs);
                lay(m, &l, is, SAY("%s%s%s%s %s", q ? SAY("%s, ", then) : b ? "now, " : "", flat_ ? "strips, " : "", onlook_shows[show], light_, t->name), e);
                PUSH(m, ats, t->at);
                onlook_lap(o, show == ONLOOK_LIT ? "lit" : onlook_shows[show]);
            }
        }
    }
    SeePaper paper = sight_sheet(m, &l.all, true);
    for (size_t i = 0; i < l.eyes.n; i++) if (nears.n) barred(m, &paper, &l.eyes.p[i], AT(ats, i));
    const Bytes png = see_png(m, &paper);
    const char *mark = folder_mark(m, req, "path"), *out = home(m, rel, SAY("%s.png", mark));
    if (!folder_write(m, root, out, png.p, png.n, &o->why)) return folder_fail(m, o->why);
    folder_few(m, root, ".relay-art/look", home(m, rel, "") + strlen(".relay-art/look/"));
    past.sheet = l.eyes;
    // Said once, and again when it is another.
    const char *glows = shows[ONLOOK_LIT] ? onlook_glows(m, a) : past.glow;
    const bool anew = strcmp(glows, past.glow) != 0 && *glows;
    past.glow = glows;
    const double was = past.big;
    const char *file = key_said(m, a);
    const bool same = !strcmp(file, past.file);
    past.file = file;
    past.big = (double)a->big;
    if (!past_put(m, root, rel, &past, &o->why)) return folder_fail(m, o->why);
    onlook_lap(o, "written");
    judged(o, a);
    // ---- said
    Doc *v = stuff_doc_object(m), *bad = stuff_doc_list(m);
    stuff_doc_set(m, v, "path", stuff_doc_text(m, out));
    if (*size) stuff_doc_add(m, bad, stuff_doc_text(m, SAY("size: %s", size)));
    else if (was > 0. && tens((double)a->big, was) > 0.) stuff_doc_add(m, bad, stuff_doc_text(m, SAY("size: it is %.3g m long and was %.3g at the last look. If that was right it is %s", (double)a->big, was, tens_said(m, tens((double)a->big, was)))));
    for (size_t i = 0; i < all.n; i++) if (all.p[i].blocked) stuff_doc_add(m, bad, stuff_doc_text(m, SAY("near: %s", all.p[i].blocked)));
    // What spoils the picture itself, or will in an engine, before what a stranger would find wrong with the thing.
    bool backs = false;
    for (size_t i = 0; i < a->great.n && i < GREAT; i++) {
        const ProbeGreat *f = &a->great.p[i];
        backs |= f->placed;
        stuff_doc_add(m, bad, stuff_doc_text(m, SAY("%s: %s%s%s", f->check, f->placed ? onlook_place(m, a, f->at) : "", f->placed ? ": " : "", f->text)));
    }
    for (size_t i = 0; i < a->wrong.n && bad->of.n < WORST; i++) {
        const Fault *f = &a->wrong.p[i];
        if (backs && !strcmp(f->check, glance_words[GLANCE_OPEN])) continue;        // told, and with what mends it
        // Of the pictures of strips nothing is seen where the hairs themselves are.
        bool unseen = false;
        for (size_t k = 0; k < a->strips.n && !strips; k++) unseen |= !strcmp(f->part, a->strips.p[k]);
        if (unseen) continue;
        stuff_doc_add(m, bad, stuff_doc_text(m, SAY("%s: %s%s%s: %s", f->check, *f->part ? f->part : "", *f->part ? " " : "", onlook_place(m, a, f->at.at), uncoloured(m, f->text))));
    }
    if (bad->of.n) stuff_doc_set(m, v, "wrong", bad);
    // A maker whose program stopped before it wrote judges the picture of before.
    if (same && *aged(m, root, rel)) stuff_doc_set(m, v, "file", stuff_doc_text(m, SAY("the same as at the last look%s", aged(m, root, rel))));
    if (anew) stuff_doc_set(m, v, "glow", stuff_doc_text(m, glows));
    const char *sunk = under(m, a);
    if (*sunk) stuff_doc_set(m, v, "under", stuff_doc_text(m, sunk));
    if (nears.n) {
        Doc *q = stuff_doc_list(m);
        for (size_t i = 0; i < all.n; i++) stuff_doc_add(m, q, stuff_doc_text(m, SAY("%s %s, %.3g m wide", all.p[i].name, onlook_place(m, a, all.p[i].at), (double)all.p[i].across)));
        stuff_doc_set(m, v, "near", q);
    }
    if (a->combed) stuff_doc_set(m, v, "hair", stuff_doc_text(m, hairs_said(m, a->hairs, a->bald, strips, shows[ONLOOK_LIT])));
    if (said) stuff_doc_set(m, v, "camera", stuff_doc_text(m, said));
    if (*moved) stuff_doc_set(m, v, "cameras", stuff_doc_text(m, SAY("fitted anew, for it is larger or smaller now: %s", moved)));
    if (none) stuff_doc_set(m, v, "before", stuff_doc_text(m, "there is none yet: this is the first version seen"));
    if (first.traced) stuff_doc_set(m, v, "lit", stuff_doc_text(m, SAY("%s light: a rough grey of 128 comes out about %u, %u on its lit side%s", onlook_lights[lit], SPOT(onlook_greys, lit)[0], onlook_greys[lit][1], clean ? "" : a->glass || a->glassy ? "; quick and smoothed: fine grain is lost, and dots in glass are the picture's own (clean=true has fewer)" : "; quick and smoothed, fine grain is lost: clean=true")));
    // Unasked, once for every file that is another: to a maker who looks at all of it in the usual way.
    if (both->kind == JSON_NULL && !nears.n && !n && !photo.path && !b && json_get(req, "show")->kind == JSON_NULL && a->body.mesh->corners.n >= LEAST && strcmp(past.sheets, file)) { if (!sheets(o, a, rel, &past, v) || !past_put(m, root, rel, &past, &o->why)) return folder_fail(m, o->why); }
    if (stages) stages_said(o, v);
    stuff_doc_set(m, v, "tokens", stuff_doc_whole(m, see_tokens(&paper)));
    if (json_get(req, "inline")->kind == JSON_TRUE) stuff_doc_set(m, v, "png_base64", view_base64(m, &png));
    return v;
}
Doc *onlook_call(Mem *m, OnlookKept *k, const OnlookWith *with, const Json *req) {
    Onlook o = {.m = m, .with = with, .k = k, .star = star_open(m, NULL), .since = shoot_now()};
    pthread_mutex_lock(&k->lock);
    Doc *d = look(&o, req);
    pthread_mutex_unlock(&k->lock);
    return d;
}
