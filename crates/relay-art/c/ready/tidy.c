// Materials and pictures as few and as small as they can be with nothing changed to be seen: those that are told twice are one, those that say one thing all over are a number, the
// shade that lies by itself goes into the red of the picture of roughness, and each is a PNG or JPEG of sides that halve, for an engine has no smaller copies of another. Pictures are looked
// at one after another and let go: a file may hold more of them than there is memory.
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <strings.h>
#include "ask/look.h"
#include "file/png.h"
#include "ready/ready.h"

enum { MOST_SIDE = 8192, ROLES = 6 };
typedef enum { BASE = 1, WAYS = 2, ORM = 4, SHADE = 8, GLOW = 16, OTHER = 32 } Role;
static const char *const END[ROLES] = {"BC", "N", "ORM", "AO", "E", "X"};
/// `is`: which it is the same as, itself where it is the first.
typedef struct {
    const uint8_t *p; size_t n;
    const char *name, *why;
    uint32_t wide, high, is, role;
    bool used, there, even, flat_red, clear, tiles, plain, loose;           // there: it was read; even: one colour all over; plain: PNG or JPEG; loose: worn by what blends or is cut out
    Rgba dot;
    uint64_t key[2];
} Pic;
LIST(Pic, Pics);
typedef struct { uint32_t pic, shade, wide, high; Bytes out; } Work;        // shade: whose red goes into its red, or READY_BARE
LIST(Work, Works);

static float light_of(float x) { return x <= .04045f ? x / 12.92f : powf((x + .055f) / 1.055f, 2.4f); }
static float seen_of(float x) { return x <= .0031308f ? x * 12.92f : 1.055f * powf(x, 1.f / 2.4f) - .055f; }
static uint8_t byte_of(float x) { return (uint8_t)withinf(x * 255.f + .5f, 0.f, 255.f); }
static size_t many(const Tree *l) { return l->kind == JSON_LIST ? l->n : 0; }
static uint64_t whole_or(const Tree *t, uint64_t other) { uint64_t x; return jot_u64(t, &x) ? x : other; }
static double num(const Tree *t, double other) { double x; return jot_f64(t, &x) ? x : other; }

void ready_find(Mem *m, ReadyFinds *to, const char *check, double worth, const char *does, const char *how, ...) {
    va_list a;
    char *p;
    va_start(a, how);
    const int n = vsnprintf(NULL, 0, how, a);
    va_end(a);
    Bytes b = {0};
    SIZED(m, b, (size_t)(n < 0 ? 0 : n) + 1);
    p = (char *)b.p;
    va_start(a, how);
    (void)vsnprintf(p, b.n, how, a);
    va_end(a);
    PUSH(m, *to, ((ReadyFind){check, p, does ? jot_fmt(m, "%s", does) : NULL, worth}));
}

// ---- names
bool ready_plain_name(const char *name) {
    static const char *const PLAIN[] = {"material", "mat", "default", "defaultmaterial", "default material", "lambert", "phong", "blinn", "initialshadinggroup", "aistandardsurface", "standardsurface", "none", "no name", "noname",
        "untitled", "unnamed", "mesh", "object", "node", "scene", "root", "rootnode", "rootjoint", "root node", "sketchfab_model", "sketchfab_scene", "gltf", "gltf_scenerootnode", "auxscene", "collada_visual_scene", "group", "empty", "null", "locator", "axis",
        "armature", "image", "img", "texture", "tex", "picture", "basecolor", "base_color", "basecolortexture", "normal", "metallicroughness", "cube", "plane", "sphere", "cylinder", "cone", "torus", "circle", "box", "geometry", "polysurface", "pcube", "psphere", "pcylinder", "pplane",
        "default_obj", "defaultobject", "model", "scenenode", "transform", "parent", "child", "pivot", "center", "centre", "origin", "light", "lamp", "camera", "sun", "point", "area", "sm", "uv", "map"};
    if (!name) return true;
    size_t n = strlen(name);
    if (!strncmp(name, "SM_", 3) && name[3]) return false;               // somebody has thought of an engine
    while (n && ((name[n - 1] >= '0' && name[n - 1] <= '9') || strchr("._- #()", name[n - 1]))) n--;
    if (!n) return true;                                             // nothing but a number
    for (size_t i = 0; i < sizeof PLAIN / sizeof *PLAIN; i++) if (strlen(PLAIN[i]) == n && !strncasecmp(PLAIN[i], name, n)) return true;
    // Long and of nothing but the sixteen signs: a number made up by a program.
    size_t hex = 0, digits = 0;
    for (size_t i = 0; name[i]; i++) { const char c = name[i]; hex += (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || c == '-'; digits += c >= '0' && c <= '9'; }
    return strlen(name) >= 16 && hex == strlen(name) && digits >= 4;
}
/// Letters, digits, _ and what is not of the Latin letters; the rest as _, one for several.
static const char *clean(Mem *m, const char *s, size_t most_) {
    Bytes b = {0};
    for (; *s && b.n < most_; s++) {
        const uint8_t c = (uint8_t)*s;
        const bool good = (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c >= 0x80;
        if (good) PUSH(m, b, c); else if (b.n && b.p[b.n - 1] != '_') PUSH(m, b, '_');
    }
    while (b.n && (b.p[b.n - 1] == '_' || (b.n == most_ && b.p[b.n - 1] >= 0x80))) b.n--;
    PUSH(m, b, 0);
    return (const char *)b.p;
}
const char *ready_name(Mem *m, const char *front, const char *stem) {
    const char *s = clean(m, stem ? stem : "", 48);
    if (!strncmp(s, front, strlen(front))) return s;
    return jot_fmt(m, "%s%c%s", front, *s >= 'a' && *s <= 'z' ? *s - 'a' + 'A' : *s ? *s : 'X', *s ? s + 1 : "");
}

// ---- pictures looked at
static uint64_t mixed(uint64_t x) { x ^= x >> 31; x *= 0x7fb5d329728ea185u; x ^= x >> 27; x *= 0x81dadef4bc2dd44du; return x ^ x >> 33; }
static void looked(void *of, size_t from, size_t to) {
    Pics *all = of;
    for (size_t i = from; i < to; i++) {
        Pic *x = &AT(*all, i);
        if (!x->used || !x->p || x->is != i) continue;
        Mem own;
        Picture p;
        mem_open(&own);
        const char *why = NULL;
        if (!look_picture(&own, x->p, x->n, &p, &why)) { static const char *const NO = "cannot be read"; x->why = NO; mem_close(&own); continue; }
        const Rgba *px = picture_whole(&own, &p);
        const size_t n = p.wide * p.high;
        int lo[4] = {255, 255, 255, 255}, hi[4] = {0};
        uint64_t a = n * 31 + p.wide, b = p.high;
        for (size_t k = 0; k < n; k++) {
            uint32_t v;
            memcpy(&v, &px[k], 4);
            a = (a ^ v) * 0x9e3779b97f4a7c15u;
            a ^= a >> 29;
            b = (b + v) * 0xd6e8feb86659fd93u ^ a >> 32;
            for (int c = 0; c < 4; c++) { const int q = px[k].c[c]; if (q < lo[c]) lo[c] = q; if (q > hi[c]) hi[c] = q; }
        }
        x->there = true;
        x->wide = (uint32_t)p.wide; x->high = (uint32_t)p.high;
        x->key[0] = mixed(a); x->key[1] = mixed(b);
        x->clear = lo[3] < 255;
        x->even = true;
        for (int c = 0; c < 4; c++) { x->even &= hi[c] - lo[c] <= 1; x->dot.c[c] = (uint8_t)((lo[c] + hi[c] + 1) / 2); }
        x->flat_red = hi[0] - lo[0] <= 1;
        mem_close(&own);
    }
}
/// As large as is asked, each new pixel the mean of what lies under it, a soft one. `around`: it goes on at its other side.
static void sized(Mem *m, const Rgba *px, size_t wide_, size_t high, uint32_t w, uint32_t h, uint32_t role, bool clear, bool around, Rgba **out) {
    typedef struct { float c[4]; } Four;
    LIST(Four, Fours);
    LIST(Rgba, Dots);
    Fours in = {0}, half = {0};
    Dots o = {0};
    const bool color = role & (BASE | GLOW), ways = role == WAYS;
    float light[256];
    for (int i = 0; i < 256; i++) light[i] = color ? light_of((float)i / 255.f) : (float)i / 255.f;
    SIZED(m, in, wide_ * high);
    for (size_t i = 0; i < in.n; i++) { const float a = (float)px[i].c[3] / 255.f, by = clear ? mostf(a, 1e-4f) : 1.f; in.p[i] = (Four){{light[px[i].c[0]] * by, light[px[i].c[1]] * by, light[px[i].c[2]] * by, clear ? by : a}}; }
    SIZED(m, half, (size_t)w * high);
    SIZED(m, o, (size_t)w * h);
    for (int pass = 0; pass < 2; pass++) {
        const size_t was = pass ? high : wide_, is = pass ? h : w, lines = pass ? w : high;
        const double scale = (double)was / (double)is, reach = most(scale, 1.);
        for (size_t x = 0; x < is; x++) {
            const double mid = ((double)x + .5) * scale - .5;
            float by[2 * 260];
            const long first = (long)ceil(mid - reach), last = (long)floor(mid + reach);
            const long n = last - first + 1 > 520 ? 520 : last - first + 1;
            float all = 0.f;
            for (long k = 0; k < n; k++) { by[k] = (float)most(0., 1. - fabs((double)(first + k) - mid) / reach); all += by[k]; }
            for (size_t y = 0; y < lines; y++) {
                Four s = {{0.f}};
                for (long k = 0; k < n; k++) {
                    long at = first + k;
                    const long long_ = (long)was;
                    at = around ? ((at % long_) + long_) % long_ : at < 0 ? 0 : at >= long_ ? long_ - 1 : at;
                    const Four *q = pass ? &AT(half, (size_t)at * w + y) : &AT(in, y * wide_ + (size_t)at);
                    for (int c = 0; c < 4; c++) s.c[c] += q->c[c] * by[k] / all;
                }
                if (!pass) { AT(half, y * w + x) = s; continue; }
                Rgba *to = &AT(o, x * w + y);
                if (clear && s.c[3] > 0.f) for (int c = 0; c < 3; c++) s.c[c] /= s.c[3];
                if (ways) { const V3 v = unit(v3(s.c[0] * 2.f - 1.f, s.c[1] * 2.f - 1.f, s.c[2] * 2.f - 1.f)); for (int c = 0; c < 3; c++) s.c[c] = v.c[c] * .5f + .5f; }
                for (int c = 0; c < 4; c++) to->c[c] = byte_of(c < 3 && color ? seen_of(s.c[c]) : s.c[c]);
            }
        }
    }
    *out = o.p;
}
typedef struct { const Pics *all; Works *work; struct { Mem *p; size_t n, cap; } own; } Working;
static void worked(void *of, size_t from, size_t to) {
    Working *k = of;
    for (size_t i = from; i < to; i++) {
        Work *w = &AT(*k->work, i);
        Mem *m = &AT(k->own, i), tmp;
        const char *why;
        Picture p, q;
        mem_open(&tmp);
        const Pic *x = &AT(*k->all, w->pic), *s = w->shade != READY_BARE ? &AT(*k->all, w->shade) : NULL;
        if (!look_picture(&tmp, x->p, x->n, &p, &why) || (s && !look_picture(&tmp, s->p, s->n, &q, &why))) give_up("a picture that was read once");
        const Rgba *px = picture_whole(&tmp, &p), *red = s ? picture_whole(&tmp, &q) : NULL;
        Rgba *to_ = NULL, *shade = NULL;
        if (p.wide != w->wide || p.high != w->high) { sized(&tmp, px, p.wide, p.high, w->wide, w->high, x->role, x->clear && (x->role & BASE), x->tiles, &to_); px = to_; }
        if (s && (q.wide != w->wide || q.high != w->high)) { sized(&tmp, red, q.wide, q.high, w->wide, w->high, SHADE, false, s->tiles, &shade); red = shade; }
        // Without the fourth channel where it says nothing: half as much on the card.
        const bool clear = x->clear && (x->role & (BASE | OTHER));
        const size_t each = clear ? 4 : 3, n = (size_t)w->wide * w->high;
        Bytes b = {0};
        Wrong no = {{0}};
        SIZED(&tmp, b, n * each);
        for (size_t d = 0; d < n; d++) { copy(b.p + d * each, px[d].c, each); if (red) b.p[d * each] = red[d].c[0]; }
        if (!png_write(m, &(PngAsk){.wide = w->wide, .high = w->high, .kind = clear ? PNG_RGBA : PNG_RGB, .bits = 8, .how = PNG_SMALL}, b.p, b.n, &w->out, &no)) give_up("a picture that is no PNG");
        mem_close(&tmp);
    }
}
static uint32_t two(uint32_t x) { uint32_t p = 1; while (p * 2 <= x && p < MOST_SIDE) p *= 2; return (double)x > 1.62 * p && p < MOST_SIDE ? p * 2 : p; }
/// On the card, packed as an engine packs it, with its smaller copies.
static double card(const Pic *x, uint32_t w, uint32_t h) { return (double)w * h * (x->role == WAYS || (x->clear && (x->role & (BASE | OTHER))) ? 1. : .5) * 4. / 3. / 1048576.; }

// ---- who wears what
typedef struct { Tree *hung; Tree *in; const char *key; uint32_t role; } Slot;       // hung: {"index": ..}, `in` its `key`
LIST(Slot, Slots);
static void slots_of(Mem *m, Tree *of, int deep, Slots *out) {
    for (size_t i = 0; of->kind == JSON_OBJECT && deep < 6 && i < of->n; i++) {
        Tree *is = of->p[i].is;
        const Text key = of->p[i].key;
        if (is->kind != JSON_OBJECT) continue;
        if (jot_ends(key, "Texture") && !jot_none(jot_get(is, "index"))) {
            const uint32_t role = jot_alike(key, jot_t("baseColorTexture")) ? BASE : jot_alike(key, jot_t("metallicRoughnessTexture")) ? ORM : jot_alike(key, jot_t("normalTexture")) ? WAYS : jot_alike(key, jot_t("occlusionTexture")) ? SHADE : jot_alike(key, jot_t("emissiveTexture")) ? GLOW : OTHER;
            PUSH(m, *out, ((Slot){is, of, jot_word_of(m, key), role}));
        } else if (!jot_alike(key, jot_t("extras"))) slots_of(m, is, deep + 1, out);
    }
}
static uint32_t image_of(const Tree *textures, const Tree *hung, size_t n) {
    const Tree *t = jot_at(textures, (size_t)least((double)whole_or(jot_get(hung, "index"), UINT32_MAX), 4e9));
    uint64_t i;
    if (!jot_u64(jot_get(jot_get(jot_get(t, "extensions"), "EXT_texture_webp"), "source"), &i) && !jot_u64(jot_get(t, "source"), &i)) return READY_BARE;
    return i < n ? (uint32_t)i : READY_BARE;
}
static void times(Mem *m, Tree *of, const char *key, size_t at, size_t n, double by) {
    const Tree *was = jot_get(of, key);
    Tree *l = jot_list(m);
    for (size_t i = 0; i < n; i++) jot_push(m, l, jot_real(m, num(jot_at(was, i), 1.) * (i == at ? by : 1.)));
    jot_set(m, of, key, l);
}
/// Its shade lies as its roughness does, so that both may be one picture.
static bool laid_alike(const Tree *a, const Tree *b) {
    return whole_or(jot_get(a, "texCoord"), 0) == whole_or(jot_get(b, "texCoord"), 0) && jot_same(jot_get(jot_get(a, "extensions"), "KHR_texture_transform"), jot_get(jot_get(b, "extensions"), "KHR_texture_transform"));
}
static Tree *own_of(Mem *m, Tree *of, const char *key) { Tree *t = jot_there(of, key); if (!t || t->kind != JSON_OBJECT) { t = jot_object(m); jot_set(m, of, key, t); } return t; }
static Tree *list_of(Mem *m, Tree *of, const char *key) { Tree *t = jot_there(of, key); if (!t || t->kind != JSON_LIST) { t = jot_list(m); jot_set(m, of, key, t); } return t; }
static void worn_by(const Mesh *b, Flags *on) { const Layer *l = mesh_layer(b, "mat"); for (size_t i = 0; l && i < l->data.u32.n; i++) if (l->data.u32.p[i] < on->n) on->p[l->data.u32.p[i]] = 1; }
static void worn_as(Mesh *b, const Ids *is) { Layer *l = mesh_layer(b, "mat"); for (size_t i = 0; l && i < l->data.u32.n; i++) if (l->data.u32.p[i] < is->n) l->data.u32.p[i] = is->p[l->data.u32.p[i]]; }
static Tree *without(Mem *m, const Tree *t) { Tree *o = jot_copy(m, t); jot_drop(o, "name"); jot_drop(o, "extras"); return o; }
static const char *called(Mem *m, const Tree *t) { Text w; return jot_word(jot_get(t, "name"), &w) && w.n ? jot_word_of(m, w) : NULL; }
/// Both named by one name, but for a number a program puts behind a copy.
static bool one_name(const char *a, const char *b) {
    if (!a || !b) return true;
    size_t n = strlen(a), k = strlen(b);
    for (int i = 0; i < 2; i++) { const char *s = i ? b : a; size_t *l = i ? &k : &n; if (*l > 4 && s[*l - 4] == '.' && s[*l - 3] >= '0' && s[*l - 3] <= '9' && s[*l - 2] >= '0' && s[*l - 2] <= '9' && s[*l - 1] >= '0' && s[*l - 1] <= '9') *l -= 4; }
    return n == k && !memcmp(a, b, n);
}
static const char *more_than_one(size_t n) { return n == 1 ? "" : "s"; }

const char *ready_tidy(Mem *to, ReadyModel *t, const ReadyAsk *ask, const char *name, ReadyPics *out, ReadyWorn *worn, ReadyFinds *told) {
    Mem own;
    mem_open(&own);
    Mem *m = &own;
    Tree *doc = t->doc, *mats = list_of(to, doc, "materials"), *textures = list_of(to, doc, "textures");
    const Tree *images = jot_get(doc, "images"), *views = jot_get(doc, "bufferViews");
    const ReadyBudget *kind = &ready_BUDGETS[ask->kind];
    *out = (ReadyPics){0};
    *worn = (ReadyWorn){0};
    Pics pics = {0};
    Flags on = {0};
    Ids is = {0};
    SIZED(m, on, mats->n); FILL(on, 0);
    // The body has each face that is seen, also of what moves.
    worn_by(&t->body, &on);
    for (size_t i = 0; i < t->far.n; i++) worn_by(&t->far.p[i].body, &on);
    for (size_t i = 0; i < many(images); i++) {
        const Tree *x = images->p[i].is, *v = jot_at(views, (size_t)least((double)whole_or(jot_get(x, "bufferView"), UINT32_MAX), 4e9));
        const uint64_t from = whole_or(jot_get(v, "byteOffset"), 0), n = whole_or(jot_get(v, "byteLength"), 0);
        Pic p = {.is = (uint32_t)i, .name = called(m, x)};
        if (v->kind == JSON_OBJECT && n && from <= t->bin_n && n <= t->bin_n - from) { p.p = t->bin + from; p.n = (size_t)n; } else p.why = "is not in the file";
        p.plain = p.n > 8 && (!memcmp(p.p, "\x89PNG", 4) || !memcmp(p.p, "\xff\xd8\xff", 3));
        for (size_t k = 0; k < i && p.p; k++) if (pics.p[k].is == k && pics.p[k].n == p.n && (pics.p[k].p == p.p || !memcmp(pics.p[k].p, p.p, p.n))) { p.is = (uint32_t)k; break; }
        PUSH(m, pics, p);
    }
    // Which of its UVs leave the square, for a picture that goes on at its other side.
    Flags wide_ = {0};
    SIZED(m, wide_, mats->n); FILL(wide_, 0);
    const Layer *uv = mesh_layer(&t->body, "uv"), *mat = mesh_layer(&t->body, "mat");
    for (size_t c = 0; uv && mat && c < uv->data.v2.n; c++) { const uint32_t w = mat->data.u32.p[c / 3]; const V2 q = uv->data.v2.p[c]; if (w < mats->n && (q.c[0] < -.01f || q.c[0] > 1.01f || q.c[1] < -.01f || q.c[1] > 1.01f)) wide_.p[w] = 1; }
    struct { Slots *p; size_t n, cap; } slots = {0};
    size_t gone_mats = 0;
    for (size_t i = 0; i < mats->n; i++) {
        PUSH(m, slots, ((Slots){0}));
        if (!on.p[i]) { gone_mats++; continue; }
        slots_of(m, mats->p[i].is, 0, &slots.p[i]);
        for (size_t k = 0; k < slots.p[i].n; k++) {
            const uint32_t p = image_of(textures, slots.p[i].p[k].hung, pics.n);
            if (p == READY_BARE) continue;
            Pic *x = &AT(pics, AT(pics, p).is);
            x->used = true;
            x->role |= slots.p[i].p[k].role;
            x->tiles |= wide_.p[i];
            if (!x->name) x->name = pics.p[p].name;
        }
    }
    share(pics.n, 1, ask->threads, looked, &pics);
    size_t twice = 0, unread = 0, unworn = 0, even = 0;
    double spared = 0., before = 0.;
    const char *of_unread = NULL;
    for (size_t i = 0; i < pics.n; i++) {
        Pic *x = &pics.p[i];
        if (x->is != i) { twice++; continue; }
        if (!x->used) { unworn++; continue; }
        if (!x->there) { unread++; if (!of_unread) of_unread = x->name ? x->name : jot_fmt(m, "number %zu", i); continue; }
        before += card(x, x->wide, x->high);
        for (size_t k = 0; k < i; k++) if (pics.p[k].is == k && pics.p[k].there && pics.p[k].key[0] == x->key[0] && pics.p[k].key[1] == x->key[1] && pics.p[k].wide == x->wide && pics.p[k].high == x->high) {
            x->is = (uint32_t)k; pics.p[k].role |= x->role; pics.p[k].tiles |= x->tiles; spared += card(x, x->wide, x->high); twice++; break;
        }
    }
    for (size_t i = 0; i < pics.n; i++) pics.p[i].is = AT(pics, pics.p[i].is).is;
#define PIC(hung) ({ const uint32_t p_ = image_of(textures, hung, pics.n); p_ == READY_BARE ? NULL : &AT(pics, AT(pics, p_).is); })
    // ---- what says one thing all over is a number of its material
    for (size_t i = 0; ask->pictures && i < mats->n; i++) for (size_t k = 0; k < slots.p[i].n; k++) {
        Slot *s = &slots.p[i].p[k];
        const Pic *x = PIC(s->hung);
        Tree *of = mats->p[i].is;
        if (!x || !x->there || s->role == OTHER) continue;
        const uint8_t *c = x->dot.c;
        bool goes = false;
        if (s->role == BASE && x->even) { for (size_t q = 0; q < 3; q++) times(to, own_of(to, of, "pbrMetallicRoughness"), "baseColorFactor", q, 4, (double)light_of((float)c[q] / 255.f)); times(to, own_of(to, of, "pbrMetallicRoughness"), "baseColorFactor", 3, 4, c[3] / 255.); goes = true; }
        if (s->role == ORM && x->even) { Tree *p = own_of(to, of, "pbrMetallicRoughness"); jot_set(to, p, "roughnessFactor", jot_real(to, num(jot_get(p, "roughnessFactor"), 1.) * c[1] / 255.)); jot_set(to, p, "metallicFactor", jot_real(to, num(jot_get(p, "metallicFactor"), 1.) * c[2] / 255.)); goes = true; }
        if (s->role == WAYS && x->even) goes = abs(c[0] - 128) <= 2 && abs(c[1] - 128) <= 2 && c[2] >= 252;
        if (s->role == SHADE) goes = x->flat_red;
        if (s->role == GLOW) {
            const Tree *f = jot_get(of, "emissiveFactor");
            const bool dark = num(jot_at(f, 0), 0.) <= 0. && num(jot_at(f, 1), 0.) <= 0. && num(jot_at(f, 2), 0.) <= 0.;
            goes = dark || x->even;
            if (!dark && goes) for (size_t q = 0; q < 3; q++) times(to, of, "emissiveFactor", q, 3, (double)light_of((float)c[q] / 255.f));
        }
        if (goes) { jot_drop(s->in, s->key); s->hung = NULL; }
    }
    // ---- which are still worn; shade that lies apart goes with the roughness
    Works work = {0};
    Ids became = {0}, shade_of = {0};                                       // of each picture: its place in `out`; whose shade it takes
    SIZED(m, became, pics.n); FILL(became, READY_BARE);
    SIZED(m, shade_of, pics.n); FILL(shade_of, READY_BARE);
    for (size_t i = 0; i < pics.n; i++) { if (pics.p[i].is == i && pics.p[i].used && pics.p[i].there) pics.p[i].used = false; pics.p[i].role = pics.p[i].there ? 0 : pics.p[i].role; }
    size_t apart = 0;
    for (int pass = 0; pass < 2; pass++) {
        // Which goes with which must hold for all that wear it.
        Flags no = {0};
        SIZED(m, no, pics.n); FILL(no, 0);
        for (size_t i = 0; i < mats->n; i++) {
            Slot *orm = NULL, *shade = NULL;
            for (size_t k = 0; k < slots.p[i].n; k++) { Slot *s = &slots.p[i].p[k]; if (!s->hung) continue; if (s->role == ORM) orm = s; if (s->role == SHADE) shade = s; }
            const Pic *a = orm ? PIC(orm->hung) : NULL, *b = shade ? PIC(shade->hung) : NULL;
            if (!a || !a->there) continue;
            if (!pass) {
                const uint32_t want = b && b->there && b != a && laid_alike(orm->hung, shade->hung) ? b->is : READY_BARE;
                if (!ask->pictures || want == READY_BARE || (shade_of.p[a->is] != READY_BARE && shade_of.p[a->is] != want)) no.p[a->is] = 1; else shade_of.p[a->is] = want;
            } else if (shade_of.p[a->is] != READY_BARE) {
                jot_set(to, shade->hung, "index", jot_copy(to, jot_get(orm->hung, "index")));
                apart++;
            }
        }
        if (!pass) for (size_t i = 0; i < pics.n; i++) if (no.p[i]) shade_of.p[i] = READY_BARE;
    }
    for (size_t i = 0; i < mats->n; i++) for (size_t k = 0; k < slots.p[i].n; k++) {
        const Slot *s = &slots.p[i].p[k];
        Pic *x = s->hung ? PIC(s->hung) : NULL;
        if (!x) continue;
        x->used = true;
        if (s->role == SHADE && x->role & ORM) continue;
        x->role |= s->role;
        x->tiles |= wide_.p[i];
        if (s->role == SHADE && shade_of.p[x->is] != READY_BARE) x->role = ORM;
        if (!jot_none(jot_get(mats->p[i].is, "alphaMode")) && !jot_is(jot_get(mats->p[i].is, "alphaMode"), "OPAQUE")) x->loose = true;
    }
    size_t odd = 0, other = 0, large = 0;
    const char *of_odd = NULL;
    double after = 0.;
    for (size_t i = 0; i < pics.n; i++) {
        Pic *x = &pics.p[i];
        if (x->is != i || !x->there) continue;
        if (!x->used) { bool part = false; for (size_t k = 0; k < pics.n; k++) part |= shade_of.p[k] == i && pics.p[k].used; if (!part) even++; continue; }
        if (x->role & ORM) x->role = ORM; else if (x->role & BASE) x->role = BASE;
        // The fourth channel of what is not seen through says nothing.
        const bool clear = x->clear && x->loose && x->role == BASE;
        x->clear = clear || (x->clear && x->role == OTHER);
        // A few pixels need no smaller copies.
        const bool few = x->wide < 64 && x->high < 64;
        uint32_t w = few ? x->wide : two(x->wide), h = few ? x->high : two(x->high);
        const uint32_t most_side = kind->side && ask->kind != READY_ANY ? (x->role == BASE || x->role == WAYS || kind->side <= 256 ? kind->side : kind->side / 2) : MOST_SIDE;
        const bool halves = w == x->wide && h == x->high;
        if (!halves) { odd++; if (!of_odd) of_odd = jot_fmt(m, "%s%u x %u", x->name && !ready_plain_name(x->name) ? jot_fmt(m, "%s ", x->name) : "", x->wide, x->high); }
        if (x->wide > most_side || x->high > most_side) { large++; while (w > most_side || h > most_side) { w = w > 1 ? w / 2 : 1; h = h > 1 ? h / 2 : 1; } }
        if (!x->plain) other++;
        if (ask->pictures && (w != x->wide || h != x->high || !x->plain || shade_of.p[i] != READY_BARE)) {
            const uint32_t s = shade_of.p[i];
            // The shade may be the finer one.
            if (s != READY_BARE) while ((w < two(pics.p[s].wide) || h < two(pics.p[s].high)) && w * 2 <= most_side && h * 2 <= most_side && w * 2 <= two(pics.p[s].wide) && h * 2 <= two(pics.p[s].high)) { w *= 2; h *= 2; }
            became.p[i] = (uint32_t)work.n;                                 // for now: which work
            PUSH(m, work, ((Work){.pic = (uint32_t)i, .shade = s, .wide = w, .high = h}));
            after += card(x, w, h);
        } else after += card(x, x->wide, x->high);
    }
    Working how = {.all = &pics, .work = &work};
    SIZED(m, how.own, work.n);
    for (size_t i = 0; i < work.n; i++) mem_open(&how.own.p[i]);
    share(work.n, 1, ask->threads, worked, &how);
    for (size_t i = 0; i < pics.n; i++) {
        const Pic *x = &pics.p[i];
        if (x->is != i || !x->used) continue;
        const Work *w = became.p[i] != READY_BARE ? &AT(work, became.p[i]) : NULL;
        const uint32_t wide_now = w ? w->wide : x->wide, high_now = w ? w->high : x->high;
        ReadyPic p = {x->p, x->n, x->n > 2 && !memcmp(x->p, "\xff\xd8", 2) ? "image/jpeg" : x->n > 12 && !memcmp(x->p + 8, "WEBP", 4) ? "image/webp" : "image/png", x->name ? jot_fmt(to, "%s", x->name) : NULL};
        if (w) { Bytes b = {0}; bytes_put(to, &b, w->out.p, w->out.n); p.p = b.p; p.n = b.n; p.mime = "image/png"; }
        if (!p.p) { p.p = (const uint8_t *)""; }
        became.p[i] = (uint32_t)out->n;
        PUSH(to, *out, p);
        worn->pics++;
        if (wide_now > worn->wide) worn->wide = wide_now;
        if (high_now > worn->wide) worn->wide = high_now;
        if (x->role & BASE) worn->px += (double)wide_now * high_now;
        worn->mb += x->there ? card(x, wide_now, high_now) : 0.;
    }
    for (size_t i = 0; i < work.n; i++) mem_close(&how.own.p[i]);
    // ---- the lists of textures and samplers anew, each once
    Tree *now = jot_list(to);
    const Tree *samplers = jot_get(doc, "samplers");
    for (size_t i = 0; i < mats->n; i++) for (size_t k = 0; k < slots.p[i].n; k++) {
        const Slot *s = &slots.p[i].p[k];
        if (!s->hung) continue;
        const Tree *was = jot_at(textures, (size_t)least((double)whole_or(jot_get(s->hung, "index"), UINT32_MAX), 4e9)), *how_ = jot_at(samplers, (size_t)least((double)whole_or(jot_get(was, "sampler"), UINT32_MAX), 4e9));
        const Pic *x = PIC(s->hung);
        if (!x) { jot_drop(s->in, s->key); continue; }
        const bool webp = AT(*out, became.p[x->is]).mime[6] == 'w';
        Tree *one = jot_object(to), *where = one;
        if (webp) { Tree *e = jot_object(to); where = jot_object(to); jot_set(to, e, "EXT_texture_webp", where); jot_set(to, one, "extensions", e); }
        jot_set(to, where, "source", jot_whole(to, became.p[x->is]));
        if (how_->kind == JSON_OBJECT) {
            uint64_t at = whole_or(jot_get(was, "sampler"), 0);
            for (size_t q = 0; q < at; q++) if (jot_same(samplers->p[q].is, how_)) at = q;
            jot_set(to, one, "sampler", jot_whole(to, (int64_t)at));
        }
        size_t at = 0;
        while (at < now->n && !jot_same(now->p[at].is, one)) at++;
        if (at == now->n) jot_push(to, now, one);
        jot_set(to, s->hung, "index", jot_whole(to, (int64_t)at));
    }
    jot_set(to, doc, "textures", now);
#undef PIC
    // ---- materials: each once, and none that nothing wears
    Tree *kept = jot_list(to);
    size_t same_mats = 0;
    const char *of_same = NULL;
    SIZED(m, is, mats->n); FILL(is, READY_BARE);
    for (size_t i = 0; i < mats->n; i++) {
        if (!on.p[i]) continue;
        const Tree *x = without(m, mats->p[i].is);
        bool pictured = false;
        for (size_t k = 0; k < slots.p[i].n; k++) pictured |= slots.p[i].p[k].hung != NULL;
        const char *its = called(m, mats->p[i].is);
        // Two plain colours that are alike by chance may be meant to be two things.
        for (size_t k = 0; k < i && is.p[i] == READY_BARE; k++) if (is.p[k] != READY_BARE && jot_same(without(m, mats->p[k].is), x) && (pictured || one_name(its, called(m, mats->p[k].is)))) { is.p[i] = is.p[k]; same_mats++; if (!of_same) of_same = its; }
        if (is.p[i] == READY_BARE) { is.p[i] = (uint32_t)kept->n; jot_push(to, kept, jot_copy(to, mats->p[i].is)); }
    }
    worn->mats = kept->n;
    if (ask->pictures) {
        jot_set(to, doc, "materials", kept);
        worn_as(&t->body, &is);
        for (size_t i = 0; i < t->far.n; i++) worn_as(&t->far.p[i].body, &is);
        Tree *meshes = jot_there(doc, "meshes");
        for (size_t i = 0; t->moves && meshes && i < many(meshes); i++) {
            Tree *prims = jot_there(meshes->p[i].is, "primitives");
            for (size_t k = 0; prims && k < many(prims); k++) { const uint64_t w = whole_or(jot_get(prims->p[k].is, "material"), UINT64_MAX); if (w >= is.n) continue; if (is.p[w] == READY_BARE) jot_drop(prims->p[k].is, "material"); else jot_set(to, prims->p[k].is, "material", jot_whole(to, is.p[w])); }
        }
        mats = kept;
    }
    // ---- names
    const char *stem = !strncmp(name, "SM_", 3) || !strncmp(name, "SK_", 3) ? name + 3 : name;
    size_t bare = 0, clash = 0;
    for (size_t i = 0; i < mats->n; i++) {
        const char *was = called(m, mats->p[i].is);
        bool had = false;
        for (size_t k = 0; k < i && was; k++) { const char *o = called(m, mats->p[k].is); had |= o && !strcasecmp(clean(m, o, 60), clean(m, was, 60)); }
        const bool none = ready_plain_name(was);
        bare += none; clash += had && !none;
        if ((none || had) && ask->names) jot_set(to, mats->p[i].is, "name", jot_words(to, jot_t(mats->n == 1 ? jot_fmt(m, "M_%s", stem) : had && !none ? jot_fmt(m, "%s_%zu", was, i + 1) : jot_fmt(m, "M_%s_%zu", stem, i + 1))));
    }
    size_t bare_pics = 0;
    if (ask->names) for (size_t i = 0; i < pics.n; i++) {
        const Pic *x = &pics.p[i];
        if (x->is != i || !x->used) continue;
        ReadyPic *p = &AT(*out, became.p[i]);
        bool had = false;
        for (size_t k = 0; k < became.p[i] && p->name; k++) had |= out->p[k].name && !strcasecmp(out->p[k].name, p->name);
        if (!ready_plain_name(p->name) && !had) continue;
        bare_pics++;
        // By the first material that wears it.
        const char *by = NULL;
        for (size_t q = 0; q < mats->n && !by; q++) { Slots l = {0}; slots_of(m, mats->p[q].is, 0, &l); for (size_t k = 0; k < l.n; k++) if (image_of(now, l.p[k].hung, out->n) == became.p[i]) by = called(m, mats->p[q].is); }
        int end = 0;
        while (end < ROLES - 1 && !(x->role >> end & 1)) end++;
        if (by && !strncmp(by, "M_", 2)) by += 2;
        const char *whole = jot_fmt(m, "T_%s_%s", by && mats->n > 1 ? clean(m, by, 48) : stem, END[end]), *is_ = whole;
        for (size_t n = 2, k = 0; k < out->n; k++) if (k != became.p[i] && out->p[k].name && !strcasecmp(out->p[k].name, is_)) { is_ = jot_fmt(m, "%s_%zu", whole, n++); k = SIZE_MAX; }
        p->name = jot_fmt(to, "%s", is_);
    }
    // ---- told
    if (unread) ready_find(to, told, "pictures", .85, NULL, "%zu picture%s cannot be read (%s): that surface comes in white", unread, more_than_one(unread), of_unread);
    if (other) ready_find(to, told, "pictures", .8, "written as PNG", "%zu picture%s %s neither PNG nor JPEG: Unreal's glTF import leaves %s out", other, more_than_one(other), other == 1 ? "is" : "are", other == 1 ? "it" : "them");
    if (odd) ready_find(to, told, "pictures", .5, "brought to the nearest of those", "%zu picture%s %s no sides of 256, 512, 1024 ..: no smaller copies, so it flickers far away and never leaves the memory (%s)", odd, more_than_one(odd), odd == 1 ? "has" : "have", of_odd);
    if (large) ready_find(to, told, "pictures", .45, "halved to that", "%zu picture%s %s larger than %s wants, %u: %.0f MB on the graphics card", large, more_than_one(large), large == 1 ? "is" : "are", ask->kind == READY_ANY ? "Unreal" : jot_fmt(m, "a %s", kind->name), ask->kind == READY_ANY ? MOST_SIDE : kind->side, before);
    if (even) ready_find(to, told, "pictures", .3, "a number of the material instead", "%zu picture%s %s one thing all over, or %s seen nowhere", even, more_than_one(even), even == 1 ? "says" : "say", even == 1 ? "is" : "are");
    if (apart) ready_find(to, told, "pictures", .25, "packed as occlusion, roughness, metal (ORM)", "the shade of %zu material%s lies in a picture of its own, beside roughness and metal", apart, more_than_one(apart));
    if (twice) ready_find(to, told, "pictures", .35, "each once", "%zu picture%s %s in it twice%s", twice, more_than_one(twice), twice == 1 ? "is" : "are", spared > .5 ? jot_fmt(m, ", %.0f MB on the graphics card for nothing", spared) : "");
    if (unworn) ready_find(to, told, "pictures", .15, "left out", "%zu picture%s %s worn by nothing", unworn, more_than_one(unworn), unworn == 1 ? "is" : "are");
    if (same_mats) ready_find(to, told, "materials", .35, "one of each", "%zu material%s %s the same as another%s: each is drawn by itself", same_mats, more_than_one(same_mats), same_mats == 1 ? "is" : "are", of_same ? jot_fmt(m, " (%s)", of_same) : "");
    if (gone_mats) ready_find(to, told, "materials", .1, "left out", "%zu material%s %s worn by nothing", gone_mats, more_than_one(gone_mats), gone_mats == 1 ? "is" : "are");
    if (bare) ready_find(to, told, "names", .3, "named after the model", "%zu of %zu material%s %s no name that says anything: in the next model they are taken for the same", bare, mats->n, more_than_one(mats->n), bare == 1 ? "has" : "have");
    if (clash) ready_find(to, told, "names", .3, "a number behind it", "%zu material%s %s a name another has: Unreal makes one of them", clash, more_than_one(clash), clash == 1 ? "has" : "have");
    if (bare_pics) ready_find(to, told, "names", .15, "named after what they show", "%zu picture%s %s no name of %s own", bare_pics, more_than_one(bare_pics), bare_pics == 1 ? "has" : "have", bare_pics == 1 ? "its" : "their");
    (void)after;
    // ---- how fine its pictures lie on it: pixels a metre, by surface
    if (uv && mat) {
        typedef struct { double texel, area; } Fine;
        LIST(Fine, Fines);
        Fines l = {0};
        double all = 0.;
        Floats side = {0};
        SIZED(m, side, mats->n); FILL(side, 0.f);
        for (size_t i = 0; i < pics.n; i++) for (size_t q = 0; q < mats->n; q++) if (pics.p[i].is == i && pics.p[i].used && pics.p[i].role & (BASE | WAYS)) {
            Slots s = {0};
            slots_of(m, mats->p[q].is, 0, &s);
            for (size_t k = 0; k < s.n; k++) if (s.p[k].role & (BASE | WAYS) && image_of(now, s.p[k].hung, out->n) == became.p[i]) { const Work *w = NULL; for (size_t j = 0; j < work.n; j++) if (work.p[j].pic == i) w = &work.p[j]; side.p[q] = mostf(side.p[q], sqrtf((float)(w ? w->wide : pics.p[i].wide) * (float)(w ? w->high : pics.p[i].high))); }
        }
        for (size_t f = 0; f < mat->data.u32.n; f++) {
            const uint32_t w = mat->data.u32.p[f];
            if (w >= side.n || !(side.p[w] > 0.f)) continue;
            const V2 *q = &AT(uv->data.v2, f * 3);
            const double flat = fabs((double)(q[1].c[0] - q[0].c[0]) * (double)(q[2].c[1] - q[0].c[1]) - (double)(q[1].c[1] - q[0].c[1]) * (double)(q[2].c[0] - q[0].c[0])) / 2., area = (double)len(face_way(&t->body, f)) / 2.;
            if (area > 0.) { PUSH(m, l, ((Fine){sqrt(flat / area) * (double)side.p[w], area})); all += area; }
        }
        // The middle one by surface.
        double lo = 0., hi = 1e7;
        for (int step = 0; step < 60 && l.n; step++) { const double mid = (lo + hi) / 2.; double under = 0.; for (size_t i = 0; i < l.n; i++) if (l.p[i].texel < mid) under += l.p[i].area; if (under * 2. < all) lo = mid; else hi = mid; }
        worn->texel = l.n ? lo : 0.;
    }
    mem_close(&own);
    return NULL;
}
