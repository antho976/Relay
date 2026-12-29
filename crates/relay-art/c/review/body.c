// See body.h.
#include "review/body.h"
#include "ask/look.h"
#include "render/opts.h"
#include "stuff/stuff.h"
#include <float.h>

static bool is(Text a, const char *b) { return a.n == strlen(b) && !memcmp(a.p, b, a.n); }
static bool one_of(Text t, const char *const *all, size_t n) { for (size_t i = 0; i < n; i++) if (is(t, all[i])) return true; return false; }
static Text cut(Text t, size_t from) { from = from < t.n ? from : t.n; return (Text){t.p + from, t.n - from}; }
static bool space(char c) { return c == ' ' || (c >= '\t' && c <= '\r'); }
static bool letter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
static bool plain(char c) { return letter(c) || (c >= '0' && c <= '9') || c == '_'; }
static Text open_start(Text t) { while (t.n && space(*t.p)) t = cut(t, 1); return t; }
/// A name of more than one letter, or nothing.
static bool clean(Text t) {
    if (t.n < 2 || !letter(t.p[0])) return false;
    for (size_t i = 0; i < t.n; i++) if (!plain(t.p[i])) return false;
    return true;
}
/// The first piece of `t` up to a point; `t` goes on after it.
static Text piece(Text *t) {
    size_t n = 0;
    while (n < t->n && t->p[n] != '.') n++;
    Text o = {t->p, n};
    *t = cut(*t, n + 1);
    return o;
}
/// What the recipe calls the thing its line puts there: the first word given to `add(`, or the call itself (`box`, `lathe`).
static bool word(Text text, uint32_t line, uint32_t col, Text *out) {
    static const char *const KIT[] = {"solid", "cloth", "sculpt"};
    if (!line) return false;
    for (uint32_t i = 1; i < line && text.n; i++) { const char *e = memchr(text.p, '\n', text.n); text = e ? cut(text, (size_t)(e - text.p) + 1) : cut(text, text.n); }
    for (uint32_t i = 1; i < col && text.n; i++) { text = cut(text, 1); while (text.n && (*text.p & 0xc0) == 0x80) text = cut(text, 1); }
    const char *open = text.n ? memchr(text.p, '(', text.n) : NULL;
    if (!open) return false;
    Text call = {text.p, (size_t)(open - text.p)}, arg;
    for (size_t i = call.n; i-- > 0; ) if (call.p[i] == '.') { call = cut(call, i + 1); break; }
    call = open_start(call);
    while (call.n && space(call.p[call.n - 1])) call.n--;
    if (!is(call, "add") && !is(call, "wear")) { *out = call; return clean(call); }
    // Into the argument, past `shape =`.
    arg = open_start(cut(text, (size_t)(open - text.p) + 1));
    if (arg.n >= 5 && !memcmp(arg.p, "shape", 5)) { Text a = open_start(cut(arg, 5)); if (a.n && *a.p == '=') arg = open_start(cut(a, 1)); }
    size_t end = 0;
    while (end < arg.n && (plain(arg.p[end]) || arg.p[end] == '.')) end++;
    while (end && arg.p[end - 1] == '.') end--;
    arg.n = end;
    // `solid.box(..)` is a box; `plate.bend(..)` is still the plate.
    *out = piece(&arg);
    if (one_of(*out, KIT, 3)) *out = piece(&arg);
    return clean(*out);
}
static const char *text_of(Mem *m, Text t) { return ask_say(m, "%.*s", (int)t.n, t.p); }
static Text as_text(const char *s) { return (Text){s, strlen(s)}; }
/// A side a piece is wholly on: left is +X.
static const char *side_of(Box3 b) {
    float mid = (b.lo.c[0] + b.hi.c[0]) / 2.f;
    return fabsf(mid) < 0.15f * mostf(b.hi.c[0] - b.lo.c[0], 0.02f) ? "" : mid > 0.f ? "_l" : "_r";
}
static size_t same(const BodyOf *b, const BodyNames *names, size_t upto, const char *n) { size_t k = 0; for (size_t i = 0; i < upto; i++) k += AT(b->parts, i).tris.n && !strcmp(names->p[i], n); return k; }
void review_names(Mem *m, BodyOf *b, Text text) {
    static const char *const KIT[] = {"box", "span", "sheet", "ring", "band", "rod", "bar", "pipe", "disc", "curve", "path", "lathe", "tube", "cyl", "cylinder", "ball", "sphere", "wear", "shape", "part", "prism", "extrude", "union", "mesh",
        "join", "hull", "torus", "wedge", "cone", "loft", "sweep"};
    BodyNames plain_ = {0}, sided = {0};
    for (size_t i = 0; i < b->parts.n; i++) {
        const BodyPiece *p = &b->parts.p[i];
        Text mat = stuff_bare(as_text(p->mat)), said;
        bool has = word(text, p->line, p->col, &said);
        // One word of the kit says little: with what it is made of.
        PUSH(m, plain_, !has ? (mat.n ? text_of(m, mat) : "part") : mat.n && one_of(said, KIT, sizeof KIT / sizeof *KIT) ? ask_say(m, "%.*s_%.*s", (int)mat.n, mat.p, (int)said.n, said.p) : text_of(m, said));
    }
    // Of several of one name each says its side: `both=True` puts a `plate_l` on the right too.
    for (size_t i = 0; i < b->parts.n; i++) {
        const BodyPiece *p = &b->parts.p[i];
        const char *n = AT(plain_, i), *side = "";
        if (p->tris.n && same(b, &plain_, b->parts.n, n) > 1) {
            Box3 box = {v3(FLT_MAX, FLT_MAX, FLT_MAX), v3(-FLT_MAX, -FLT_MAX, -FLT_MAX)};
            for (size_t j = 0; j < p->tris.n; j++) { Tri3 t = review_tri(b->mesh, p->tris.p[j]); for (int k = 0; k < 3; k++) { box.lo = lower(box.lo, t.p[k]); box.hi = upper(box.hi, t.p[k]); } }
            side = side_of(box);
        }
        size_t len_ = strlen(n);
        if (*side && len_ > 1 && n[len_ - 2] == '_' && (n[len_ - 1] == 'l' || n[len_ - 1] == 'r')) len_ -= 2;
        PUSH(m, sided, *side ? ask_say(m, "%.*s%s", (int)len_, n, side) : n);
    }
    for (size_t i = 0; i < b->parts.n; i++) {
        const char *n = AT(sided, i);
        b->parts.p[i].name = b->parts.p[i].tris.n && same(b, &sided, b->parts.n, n) > 1 ? ask_say(m, "%s#%zu", n, same(b, &sided, i, n) + 1) : n;
    }
}
/// An asset's thirds, along its longest side.
static void thirds(Mem *m, BodyOf *b) {
    static const char *const NAMES[3][3] = {{"right", "middle", "left"}, {"front", "middle", "back"}, {"bottom", "middle", "top"}};
    Box3 box = {{{0}}, {{0}}};
    mesh_box(b->mesh, &box);
    V3 size = sub(box.hi, box.lo);
    int k = size.c[2] * 1.3f >= mostf(size.c[0], size.c[1]) ? 2 : size.c[0] >= size.c[1] ? 0 : 1;
    for (int i = 0; i < 3; i++) PUSH(m, b->regions, NAMES[k][i]);
    SIZED(m, b->region, b->part.n);
    for (size_t t = 0; t < b->part.n; t++) {
        Tri3 q = review_tri(b->mesh, t);
        float c = (-0.f + q.p[0].c[k] + q.p[1].c[k] + q.p[2].c[k]) / 3.f;
        size_t at = place((double)((c - box.lo.c[k]) / mostf(size.c[k], 1e-9f) * 3.f));
        b->region.p[t] = (uint8_t)(at < 2 ? at : 2);
    }
}
static const Ids *numbers(const Mesh *s, const char *name) { const Layer *l = mesh_layer(s, name); return l && l->data.kind == OF_U32 ? &l->data.u32 : NULL; }
BodyOf review_asset(Mem *m, const char *name, const Mesh *mesh, const char *const *mats, size_t many, const RAssetRecipe *r, Text text) {
    BodyOf b = {.name = name, .mesh = mesh};
    size_t faces = mesh->corners.n / 3, n = r ? r->parts.n : 0;
    const Ids *part = numbers(mesh, "part"), *slot = numbers(mesh, "mat");
    SIZED(m, b.part, faces);
    for (size_t i = 0; i < many; i++) PUSH(m, b.mats, mats[i]);
    if (part && part->n != faces) part = NULL;
    if (!r) {
        bool none = true;
        for (size_t t = 0; part && t < faces; t++) none &= !part->p[t];
        if (none && slot && slot->n == faces) part = slot;
    }
    for (size_t t = 0; t < faces; t++) { b.part.p[t] = part ? part->p[t] : 0; if (b.part.p[t] >= n) n = (size_t)b.part.p[t] + 1; }
    for (size_t i = 0; i < n; i++) {
        BodyPiece p = {.name = "", .mat = "", .kind = BODY_SOLID, .bone = -1};
        if (r && i < r->parts.n) { const RPart *q = &r->parts.p[i]; p.mat = text_of(m, q->mat); p.line = q->span.line; p.col = q->span.col; p.by = q->span.by; }
        PUSH(m, b.parts, p);
    }
    for (size_t t = 0; t < faces; t++) PUSH(m, AT(b.parts, b.part.p[t]).tris, (uint32_t)t);
    for (size_t i = 0; i < n; i++) {
        BodyPiece *p = &b.parts.p[i];
        if (!*p->mat && p->tris.n && slot && p->tris.p[0] < slot->n && slot->p[p->tris.p[0]] < many) p->mat = mats[slot->p[p->tris.p[0]]];
    }
    review_names(m, &b, text);
    thirds(m, &b);
    return b;
}
static float part_of_one(float x) { return x - truncf(x); }
BodySpots review_sprinkle(Mem *m, const Tri3 *tris, size_t n, size_t most_) {
    BodySpots out = {0};
    double all = 0., run = 0.;
    for (size_t i = 0; i < n; i++) all += (double)(len(cross(sub(tris[i].p[1], tris[i].p[0]), sub(tris[i].p[2], tris[i].p[0]))) / 2.f);
    if (all <= 0. || !isfinite(all) || !most_) return out;
    double step = all / (double)most_, next = step / 2.;
    for (size_t i = 0; i < n; i++) {
        V3 e1 = sub(tris[i].p[1], tris[i].p[0]), e2 = sub(tris[i].p[2], tris[i].p[0]), way = cross(e1, e2);
        run += (double)(len(way) / 2.f);
        while (next < run && out.n < most_) {
            // A place in the triangle, by the count: spread, and never by chance.
            float k = (float)out.n, a = part_of_one(k * 0.7548777f), b = part_of_one(k * 0.5698403f);
            if (a + b > 1.f) { a = 1.f - a; b = 1.f - b; }
            PUSH(m, out, (BodySpot){add(tris[i].p[0], add(mul(e1, a), mul(e2, b))), unit(way), (uint32_t)i});
            next += step;
        }
    }
    return out;
}
float review_size(const Mesh *s) {
    Box3 b;
    float o = 0.f;
    if (mesh_box(s, &b)) for (int k = 0; k < 3; k++) o = mostf(o, b.hi.c[k] - b.lo.c[k]);
    return o;
}
typedef enum { BY_NAME, BY_LINE, BY_MAT, BY_SKIN, BY_ALL, BY_START, BY_WAYS } Means;
static bool holds(Text t, const char *w) { size_t n = strlen(w); for (size_t i = 0; i + n <= t.n; i++) if (!memcmp(t.p + i, w, n)) return true; return false; }
static bool same_text(Text a, Text b) { return a.n == b.n && !memcmp(a.p, b.p, a.n); }
static bool no_skin(Text mat) {
    static const char *const OTHER[] = {"eye", "hair", "teeth", "lash", "brow", "tongue"};
    for (int i = 0; i < 6; i++) if (holds(mat, OTHER[i])) return true;
    return false;
}
/// `line 12`, `line: 12`; 0: it is no line.
static bool line_of(Text low, uint32_t *out) {
    if (low.n < 5 || memcmp(low.p, "line", 4)) return false;
    low = cut(low, 4);
    while (low.n && (*low.p == ' ' || *low.p == ':')) low = cut(low, 1);
    if (low.n > 1 && *low.p == '+') low = cut(low, 1);
    uint64_t x = 0;
    for (size_t i = 0; i < low.n; i++) { if (low.p[i] < '0' || low.p[i] > '9' || (x = x * 10 + (uint64_t)(low.p[i] - '0')) > UINT32_MAX) return false; }
    *out = (uint32_t)x;
    return low.n > 0;
}
bool review_find(Mem *m, Star *s, const BodyOf *b, const char *what, Ids *out, const char **why) {
    Text low = open_start(as_text(what));
    uint32_t line = 0;
    while (low.n && space(low.p[low.n - 1])) low.n--;
    low = star_lower(s, low);
    bool by_line = line_of(low, &line);
    *out = (Ids){0};
    for (Means way = BY_NAME; way < BY_WAYS && !out->n; way++) {
        for (size_t i = 0; i < b->parts.n; i++) {
            const BodyPiece *p = &b->parts.p[i];
            if (!p->tris.n) continue;
            Text name = star_lower(s, as_text(p->name)), mat = star_lower(s, as_text(p->mat));
            bool is_it = way == BY_NAME ? same_text(name, low) : way == BY_LINE ? by_line && p->line && (p->line == line || p->by == line) : way == BY_MAT ? same_text(mat, low)
                : way == BY_SKIN ? (is(low, "body") || is(low, "skin")) && p->kind == BODY_OWN && !no_skin(mat) : way == BY_ALL ? is(low, "all")
                : name.n > low.n && !memcmp(name.p, low.p, low.n) && (name.p[low.n] == '_' || name.p[low.n] == '#');
            if (is_it) PUSH(m, *out, (uint32_t)i);
        }
        // A body all of eyes and hair is those.
        if (way == BY_SKIN && !out->n && (is(low, "body") || is(low, "skin"))) for (size_t i = 0; i < b->parts.n; i++) if (b->parts.p[i].tris.n && b->parts.p[i].kind == BODY_OWN) PUSH(m, *out, (uint32_t)i);
    }
    if (out->n) return true;
    BodyNames all = {0};
    const char *has = "";
    for (size_t i = 0; i < b->parts.n; i++) if (b->parts.p[i].tris.n && !(all.n && !strcmp(all.p[all.n - 1], b->parts.p[i].name))) PUSH(m, all, b->parts.p[i].name);
    const char *near = star_nearest(s, as_text(what), all.p, all.n);
    for (size_t i = 0; i < all.n && i < 24; i++) has = ask_say(m, "%s%s%s", has, i ? ", " : "", all.p[i]);
    *why = ask_say(m, "%s has no part %s%s; it has %s%s", b->name, text_of(m, opts_quoted(s, as_text(what))), near ? ask_say(m, "; did you mean %s?", text_of(m, opts_quoted(s, as_text(near)))) : "", has,
        all.n > 24 ? ask_say(m, " and %zu more", all.n - 24) : "");
    return false;
}
