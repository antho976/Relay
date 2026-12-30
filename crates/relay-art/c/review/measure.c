// See measure.h.
#include "review/measure.h"
#include "review/bones.h"
#include "review/cut.h"
#include "ask/look.h"
#include <float.h>

const char *measure_text(Mem *m, double x) {
    char to[REAL_ROOM];
    if (fabs(x) >= 1e15 || !isfinite(x)) return ask_say(m, "%.0f", x);
    size_t n = real_text(x, to);
    if (n > 2 && to[n - 1] == '0' && to[n - 2] == '.') n -= 2;
    return ask_say(m, "%.*s", (int)n, to);
}
Tri3s measure_tris(Mem *m, const Mesh *s, const Ids *some) {
    Tri3s out = {0};
    SIZED(m, out, some->n);
    for (size_t i = 0; i < some->n; i++) out.p[i] = review_tri(s, some->p[i]);
    return out;
}
Box3 measure_box(const Mesh *s, const Ids *tris) {
    Box3 b = {{{FLT_MAX, FLT_MAX, FLT_MAX}}, {{-FLT_MAX, -FLT_MAX, -FLT_MAX}}};
    for (size_t i = 0; i < tris->n; i++) { Tri3 t = review_tri(s, tris->p[i]); for (int k = 0; k < 3; k++) { b.lo = lower(b.lo, t.p[k]); b.hi = upper(b.hi, t.p[k]); } }
    return b;
}
MeasureSide measure_side(Mem *m, const Mesh *s, Ids tris, size_t points, unsigned threads) {
    Tri3s t = measure_tris(m, s, &tris);
    return (MeasureSide){.points = review_sprinkle(m, t.p, t.n, points), .round = winding_new(m, t, threads), .tree = bvh_new(m, t, threads), .tris = tris};
}
static Ids tris_of(Mem *m, const BodyOf *b, const Ids *parts) {
    Ids out = {0};
    for (size_t i = 0; i < parts->n; i++) { const Ids *t = &AT(b->parts, parts->p[i]).tris; for (size_t k = 0; k < t->n; k++) PUSH(m, out, t->p[k]); }
    return out;
}
MeasureSide measure_parts(Mem *m, const BodyOf *b, const Mesh *s, const Ids *parts, size_t points, unsigned threads) { return measure_side(m, s, tris_of(m, b, parts), points, threads); }

typedef struct { float d; V3 at; uint32_t a, b; bool in, is; } Lies1;
typedef struct { const MeasureSide *a, *b; Lies1 *out; } Gaps;
static void gaps(void *of, size_t from, size_t to) {
    const Gaps *g = of;
    for (size_t i = from; i < to; i++) {
        const BodySpot *p = &g->a->points.p[i];
        Near n;
        g->out[i] = (Lies1){0};
        if (!bvh_nearest(&g->b->tree, p->at, FLT_MAX, &n)) continue;
        bool in = winding_inside(&g->b->round, p->at);
        // A plate's outer side has its own thickness between it and what it lies on.
        if (!in && !(n.d < 1e-5f) && !(dot(sub(n.at, p->at), p->way) > 0.2f * n.d)) continue;
        g->out[i] = (Lies1){in ? -n.d : n.d, p->at, AT(g->a->tris, p->tri), AT(g->b->tris, n.tri), in, true};
    }
}
bool measure_gap(Mem *m, const MeasureSide *a, const MeasureSide *b, unsigned threads, MeasureGap *out) {
    LIST(Lies1, Lies1s);
    Lies1s all = {0};
    Floats by = {0};
    const Lies1 *worst = NULL;
    size_t sunk = 0;
    SIZED(m, all, a->points.n);
    share(all.n, 64, threads, gaps, &(Gaps){a, b, all.p});
    for (size_t i = 0; i < all.n; i++) {
        const Lies1 *x = &all.p[i];
        if (!x->is) continue;
        PUSH(m, by, x->d);
        sunk += x->in;
        if (!worst || rank(x->d) < rank(worst->d)) worst = x;
    }
    if (!worst) return false;
    subject_sort(m, &by);
    *out = (MeasureGap){worst->d, by.p[by.n / 2], by.p[by.n - 1], (float)sunk / (float)a->points.n, worst->at, {worst->a, worst->b}};
    return true;
}

// ---- the questions
typedef struct { Mem *m; Star *star; const BodyOf *b; const Json *q; unsigned threads; const char **why; } Asked;
static Doc *no(const Asked *a, const char *why) { *a->why = why; return NULL; }
static Doc *real(const Asked *a, double x) { return stuff_doc_real(a->m, x); }
static Doc *at3(const Asked *a, V3 p) { Doc *d = stuff_doc_list(a->m); for (int k = 0; k < 3; k++) stuff_doc_add(a->m, d, real(a, measure_near(p.c[k], 1e3))); return d; }
static Doc *text(const Asked *a, const char *s) { return stuff_doc_text(a->m, s); }
static const char *text_at(const Asked *a, const char *k) { const Json *j = json_get(a->q, k); return j && j->kind == JSON_TEXT ? ask_say(a->m, "%.*s", (int)j->n, j->text) : NULL; }
static bool num_at(const Asked *a, const char *k, double *out) { const Json *j = json_get(a->q, k); return j && json_f64(j, out); }
static float num(const Asked *a, const char *k, float or) { double x; return num_at(a, k, &x) ? (float)x : or; }
static MaybeV3 point(const Asked *a, const char *k) {
    const Json *j = json_get(a->q, k);
    MaybeV3 out = {0};
    if (!j || j->kind != JSON_LIST || j->n != 3) return out;
    out.is = true;
    for (size_t i = 0; i < 3; i++) { double x; out.at.c[i] = json_f64(&j->list[i], &x) ? (float)x : 0.f; }
    return out;
}
static bool has(const Asked *a, const char *k) { const Json *j = json_get(a->q, k); return j && j->kind != JSON_NULL && j->kind != JSON_FALSE; }
static bool holds(const Ids *a, uint32_t x) { for (size_t i = 0; i < a->n; i++) if (a->p[i] == x) return true; return false; }
static bool find(const Asked *a, const char *what, Ids *out) { *out = (Ids){0}; return review_find(a->m, a->star, a->b, what, out, a->why); }
/// Two parts, each by its name, that are not of one another.
static bool two(const Asked *a, const char *k, const char *name[2], Ids of[2]) {
    const Json *j = json_get(a->q, k);
    size_t n = 0;
    if (j && j->kind == JSON_LIST) for (size_t i = 0; i < j->n; i++) {
        const Json *x = json_at(j, i);
        if (x->kind == JSON_TEXT) { if (n < 2) name[n] = ask_say(a->m, "%.*s", (int)x->n, x->text); n++; }
    }
    if (n != 2) { no(a, ask_say(a->m, "%s is two parts, as {\"%s\": [\"plate_l\", \"body\"]}; {\"parts\": true} lists them", k, k)); return false; }
    if (!find(a, name[0], &of[0]) || !find(a, name[1], &of[1])) return false;
    for (size_t i = 0; i < of[0].n; i++) if (holds(&of[1], of[0].p[i])) { no(a, ask_say(a->m, "%s and %s are the same part, or one holds the other", name[0], name[1])); return false; }
    return true;
}
/// It as it stands when it is asked about.
static bool stands(const Asked *a, ReviewStand *s) { return review_stand(a->m, a->star, a->b, review_when(a->m, a->b, a->q), a->threads, s, a->why); }
static const char *part_at(const Asked *a, uint32_t t) { return AT(a->b->parts, AT(a->b->part, t)).name; }
/// Which part and place of the body a triangle is.
static const char *spot(const Asked *a, uint32_t t) { return a->b->figure ? ask_say(a->m, "%s at %s", part_at(a, t), AT(a->b->regions, AT(a->b->region, t))) : part_at(a, t); }

static Doc *fit(const Asked *a) {
    const char *name[2];
    Ids of[2];
    MeasureGap g, r;
    ReviewStand s;
    if (!two(a, "fit", name, of) || !stands(a, &s)) return NULL;
    MeasureSide x = measure_parts(a->m, a->b, s.mesh, &of[0], 3000, a->threads), y = measure_parts(a->m, a->b, s.mesh, &of[1], 6000, a->threads);
    if (!measure_gap(a->m, &x, &y, a->threads, &g)) return no(a, ask_say(a->m, "%s or %s has no surface", name[0], name[1]));
    Doc *out = stuff_doc_object(a->m), *v = stuff_doc_in(a->m, out, "fit");
    stuff_doc_set(a->m, v, "min_mm", real(a, measure_mm(g.least)));
    stuff_doc_set(a->m, v, "median_mm", real(a, measure_mm(g.median)));
    stuff_doc_set(a->m, v, "max_mm", real(a, measure_mm(g.most)));
    stuff_doc_set(a->m, v, "sunk", real(a, measure_near(g.sunk, 1e3)));
    stuff_doc_set(a->m, v, "at", at3(a, g.at));
    stuff_doc_set(a->m, v, "where", text(a, ask_say(a->m, "%s on %s", spot(a, g.tris[0]), spot(a, g.tris[1]))));
    // The other way round: skin that comes out through a plate is in the plate, not the plate in it.
    if (measure_gap(a->m, &y, &x, a->threads, &r) && r.sunk > 0.f && r.least < -2e-4f) {
        Doc *t = stuff_doc_in(a->m, v, "through");
        stuff_doc_set(a->m, t, "what", text(a, spot(a, r.tris[0])));
        stuff_doc_set(a->m, t, "deep_mm", real(a, measure_mm(-r.least)));
        stuff_doc_set(a->m, t, "at", at3(a, r.at));
    }
    return out;
}
typedef struct { float least; Doc *is; } Kept;
LIST(Kept, Kepts);
static Doc *sweep(const Asked *a) {
    const char *name[2], *clip = text_at(a, "clip");
    Ids of[2];
    ReviewStand s;
    Kepts rows = {0};
    if (!two(a, "sweep", name, of)) return NULL;
    const size_t n = review_clips(a->b);
    if (!a->b->figure) return no(a, ask_say(a->m, "%s has no bones: ask `fit`", a->b->name));
    if (!n) return no(a, ask_say(a->m, "%s has no clips: ask `fit`", a->b->name));
    if (clip && !stands(a, &s)) return NULL;
    // Every frame of one clip, or enough of each of many.
    size_t many = 0;
    for (size_t i = 0; i < n; i++) many += !clip || !strcmp(review_clip(a->b, i), clip);
    const size_t each = 240 / many, most_ = many == 1 ? 120 : each < 12 ? 12 : each > 60 ? 60 : each;
    for (size_t i = 0; i < n; i++) {
        ReviewSwept w;
        if ((clip && strcmp(review_clip(a->b, i), clip)) || !review_swept(a->m, a->b, i, &of[0], &of[1], most_, 1200, a->threads, &w)) continue;
        Doc *d = stuff_doc_object(a->m), *track = stuff_doc_list(a->m);
        stuff_doc_set(a->m, d, "clip", text(a, review_clip(a->b, i)));
        stuff_doc_set(a->m, d, "least_mm", real(a, measure_mm(w.gap.least)));
        stuff_doc_set(a->m, d, "time", real(a, measure_near(w.time, 100.)));
        stuff_doc_set(a->m, d, "at", at3(a, w.gap.at));
        stuff_doc_set(a->m, d, "where", text(a, ask_say(a->m, "%s on %s", spot(a, w.gap.tris[0]), spot(a, w.gap.tris[1]))));
        if (w.gap.sunk > 0.f) stuff_doc_set(a->m, d, "sunk", real(a, measure_near(w.gap.sunk, 1e3)));
        for (size_t k = 0; k < w.track.n; k += (w.track.n + 8) / 9) stuff_doc_add(a->m, track, real(a, measure_mm(w.track.p[k])));
        stuff_doc_set(a->m, d, "track_mm", track);
        PUSH(a->m, rows, ((Kept){w.gap.least, d}));
        for (size_t k = rows.n - 1; k && rank(rows.p[k - 1].least) > rank(rows.p[k].least); k--) { Kept t = rows.p[k]; rows.p[k] = rows.p[k - 1]; rows.p[k - 1] = t; }
    }
    Doc *out = stuff_doc_object(a->m), *l = stuff_doc_list(a->m);
    for (size_t i = 0; i < rows.n && i < 8; i++) stuff_doc_add(a->m, l, rows.p[i].is);
    stuff_doc_set(a->m, out, "sweep", l);
    if (rows.n > 8) stuff_doc_set(a->m, out, "more", text(a, ask_say(a->m, "%zu clips keep further off", rows.n - 8)));
    return out;
}
typedef struct { const char *what; uint32_t line, by; size_t parts, tris; } Sum;
LIST(Sum, Sums);
/// All of it, none left out: by material, or by the line of the recipe that put it there; what costs most first.
static Doc *sums(const Asked *a, const Ids *want, bool some, bool by_line) {
    Sums s = {0};
    for (size_t i = 0; i < a->b->parts.n; i++) {
        const BodyPiece *p = &a->b->parts.p[i];
        if (!p->tris.n || (some && !holds(want, (uint32_t)i))) continue;
        size_t k = 0;
        while (k < s.n && (by_line ? s.p[k].line != p->line || s.p[k].by != p->by : strcmp(s.p[k].what, p->mat) != 0)) k++;
        if (k == s.n) PUSH(a->m, s, ((Sum){p->mat, p->line, p->by, 0, 0}));
        s.p[k].parts++;
        s.p[k].tris += p->tris.n;
    }
    Doc *rows = stuff_doc_list(a->m);
    for (int n = 0; n < 40; n++) {
        size_t best = SIZE_MAX;
        for (size_t i = 0; i < s.n; i++) if (s.p[i].parts && (best == SIZE_MAX || s.p[i].tris > s.p[best].tris)) best = i;
        if (best == SIZE_MAX) break;
        const Sum *x = &s.p[best];
        Doc *row = stuff_doc_list(a->m);
        stuff_doc_add(a->m, row, !by_line ? text(a, x->what) : x->by && x->by != x->line ? text(a, ask_say(a->m, "%u from %u", x->line, x->by)) : x->line ? stuff_doc_whole(a->m, x->line) : stuff_doc_none(a->m));
        stuff_doc_add(a->m, row, stuff_doc_whole(a->m, x->parts));
        stuff_doc_add(a->m, row, stuff_doc_whole(a->m, x->tris));
        stuff_doc_add(a->m, rows, row);
        s.p[best].parts = 0;
    }
    return rows;
}
static Doc *parts(const Asked *a) {
    static const char *const COLUMNS[] = {"part", "material", "tris", "size_cm", "middle_m", "line", "held_by"};
    const char *said = text_at(a, "parts"), *was = *a->why;
    Ids want = {0};
    size_t many = 0;
    bool some = said && find(a, said, &want);
    *a->why = was;
    Doc *out = stuff_doc_object(a->m), *cols = stuff_doc_list(a->m), *rows = stuff_doc_list(a->m);
    const char *by = text_at(a, "by");
    double asked = 0.;
    const size_t rows_ = json_f64(json_get(a->q, "limit"), &asked) && asked >= 1. ? (size_t)least(asked, 2000.) : 80;
    if (by) {
        const bool line = !strcmp(by, "line");
        if (!line && strcmp(by, "material") != 0) return no(a, "`by` is \"material\" or \"line\": the parts and triangles of each together");
        for (size_t i = 0; i < 3; i++) stuff_doc_add(a->m, cols, text(a, i ? COLUMNS[i == 1 ? 0 : 2] : by));
        stuff_doc_set(a->m, out, "columns", cols);
        stuff_doc_set(a->m, out, "sums", sums(a, &want, some, line));
        return out;
    }
    for (size_t i = 0; i < 7; i++) stuff_doc_add(a->m, cols, text(a, COLUMNS[i]));
    for (size_t i = 0; i < a->b->parts.n; i++) {
        const BodyPiece *p = &a->b->parts.p[i];
        if (!p->tris.n || (some && !holds(&want, (uint32_t)i)) || many++ >= rows_) continue;
        Box3 b = measure_box(a->b->mesh, &p->tris);
        Doc *row = stuff_doc_list(a->m), *size = stuff_doc_list(a->m);
        for (int k = 0; k < 3; k++) stuff_doc_add(a->m, size, real(a, measure_cm(b.hi.c[k] - b.lo.c[k])));
        stuff_doc_add(a->m, row, text(a, p->name));
        stuff_doc_add(a->m, row, text(a, p->mat));
        stuff_doc_add(a->m, row, stuff_doc_whole(a->m, p->tris.n));
        stuff_doc_add(a->m, row, size);
        stuff_doc_add(a->m, row, at3(a, mul(add(b.lo, b.hi), 0.5f)));
        // What a def puts there has the def's line and the one that called it: the first is the same for all it puts there.
        stuff_doc_add(a->m, row, p->by && p->by != p->line ? text(a, ask_say(a->m, "%u from %u", p->line, p->by)) : p->line ? stuff_doc_whole(a->m, p->line) : stuff_doc_none(a->m));
        stuff_doc_add(a->m, row, text(a, !a->b->figure ? "" : p->bone < 0 ? "skin" : review_joint(a->b, (size_t)p->bone)));
        stuff_doc_add(a->m, rows, row);
    }
    stuff_doc_set(a->m, out, "columns", cols);
    stuff_doc_set(a->m, out, "parts", rows);
    if (many > rows_) {
        stuff_doc_set(a->m, out, "more", stuff_doc_whole(a->m, many - rows_));
        // What is cut can still be added up.
        stuff_doc_set(a->m, out, "all_by_material", sums(a, &want, some, false));
    }
    return out;
}
typedef struct { float worth; Doc *is; } Row;
LIST(Row, Rows);
static Doc *sym(const Asked *a) {
    const char *said = text_at(a, "sym");
    Ids want = {0}, all = {0};
    Box3 box;
    Rows rows = {0};
    double x;
    if (said && strcmp(said, "all") && strcmp(said, "true")) { if (!find(a, said, &want)) return NULL; }
    else for (size_t i = 0; i < a->b->parts.n; i++) PUSH(a->m, want, (uint32_t)i);
    if (!mesh_box(a->b->mesh, &box)) return no(a, "nothing to mirror");
    // A body is mirrored across x = 0; a thing across its own middle, unless it stands on 0.
    float mid = (box.lo.c[0] + box.hi.c[0]) / 2.f, axis = num_at(a, "x", &x) ? (float)x : a->b->figure || fabsf(mid) < 0.01f * (box.hi.c[0] - box.lo.c[0]) ? 0.f : mid;
    float tol = num_at(a, "near", &x) ? (float)x : (float)0.002;
    for (size_t i = 0; i < a->b->part.n; i++) PUSH(a->m, all, (uint32_t)i);
    Bvh tree = bvh_new(a->m, measure_tris(a->m, a->b->mesh, &all), a->threads);
    for (size_t i = 0; i < want.n; i++) {
        const BodyPiece *p = &AT(a->b->parts, want.p[i]);
        if (!p->tris.n) continue;
        Tri3s own = measure_tris(a->m, a->b->mesh, &p->tris);
        BodySpots pts = review_sprinkle(a->m, own.p, own.n, 1500);
        size_t n = 0, over = 0;
        Near worst = {0};
        for (size_t k = 0; k < pts.n; k++) {
            Near q;
            V3 at = pts.p[k].at;
            if (!bvh_nearest(&tree, v3(2.f * axis - at.c[0], at.c[1], at.c[2]), FLT_MAX, &q)) continue;
            if (!n++ || rank(q.d) >= rank(worst.d)) worst = (Near){q.d, at, 0};
            over += q.d > tol;
        }
        if (!n || !(worst.d > tol)) continue;
        float part = (float)over / (float)n;
        Doc *d = stuff_doc_object(a->m);
        stuff_doc_set(a->m, d, "part", text(a, p->name));
        stuff_doc_set(a->m, d, "most_mm", real(a, measure_mm(worst.d)));
        stuff_doc_set(a->m, d, "share", real(a, measure_near(part, 100.)));
        stuff_doc_set(a->m, d, "at", at3(a, worst.at));
        PUSH(a->m, rows, ((Row){worst.d * part, d}));
        for (size_t k = rows.n - 1; k && rank(rows.p[k - 1].worth) < rank(rows.p[k].worth); k--) { Row t = rows.p[k]; rows.p[k] = rows.p[k - 1]; rows.p[k - 1] = t; }
    }
    Doc *out = stuff_doc_object(a->m), *v = stuff_doc_in(a->m, out, "sym"), *differ = stuff_doc_list(a->m);
    JsonOut o = json_out(a->m, false);
    json_real32(&o, axis);
    Json j;
    JsonWrong w;
    if (!json_read(a->m, o.to.p, o.to.n, &j, &w)) give_up("a number that is not read back");
    stuff_doc_set(a->m, v, "across_x", stuff_doc(a->m, &j));
    stuff_doc_set(a->m, v, "same", stuff_doc_true(a->m, !rows.n));
    for (size_t i = 0; i < rows.n && i < 12; i++) stuff_doc_add(a->m, differ, rows.p[i].is);
    stuff_doc_set(a->m, v, "differ", differ);
    if (rows.n > 12) stuff_doc_set(a->m, v, "more", stuff_doc_whole(a->m, rows.n - 12));
    return out;
}
typedef struct { const BodyOf *b; const Ids *of; } Mine;
static bool mine(const void *of, uint32_t t) { const Mine *m = of; return holds(m->of, AT(m->b->part, t)); }
typedef struct { const char *name; size_t n; } Over;
LIST(Over, Overs);
static Doc *look(const Asked *a) {
    enum { N = 640 };
    static const size_t SIZE[2] = {N, N};
    ReviewStand st;
    if (!stands(a, &st)) return NULL;
    View v = eye_view();
    v.turn = num(a, "turn", 0.f);
    v.tilt = num(a, "tilt", 5.f);
    v.from = point(a, "from");
    v.to = point(a, "to");
    v.lens = withinf(num(a, "lens", 50.f), 5.f, 600.f);
    const Mesh *s = st.mesh;
    SeeCam eye = see_around(a->m, s->at.p, s->at.n, &v, SIZE);
    SeeSeen g = see_seen(a->m, s, &eye, SIZE, NULL, a->threads);
    Doc *out = stuff_doc_object(a->m), *see = stuff_doc_in(a->m, out, "see");
    MaybeV3 p = point(a, "see");
    if (p.is) {
        V2 c = see_at(&eye, p.at);
        float z = see_far(&eye, p.at);
        if (!(c.c[0] >= 0.f && c.c[0] < 1.f) || !(c.c[1] >= 0.f && c.c[1] < 1.f) || z <= 0.f) {
            stuff_doc_set(a->m, see, "seen", stuff_doc_true(a->m, false));
            stuff_doc_set(a->m, see, "why", text(a, "outside the picture"));
            return out;
        }
        size_t i = place((double)(c.c[1] * (float)N)) * N + place((double)(c.c[0] * (float)N));
        bool hid = AT(g.tri, i) != SEE_NONE && AT(g.z, i) < z - (0.002f + see_pixel(&eye, N, z) * 2.f);
        Doc *at = stuff_doc_list(a->m);
        stuff_doc_add(a->m, at, real(a, measure_near(c.c[0], 1e3)));
        stuff_doc_add(a->m, at, real(a, measure_near(c.c[1], 1e3)));
        stuff_doc_set(a->m, see, "seen", stuff_doc_true(a->m, !hid));
        stuff_doc_set(a->m, see, "picture", at);
        if (hid) stuff_doc_set(a->m, see, "behind", text(a, part_at(a, g.tri.p[i])));
        return out;
    }
    const char *what = text_at(a, "see");
    Ids of;
    if (!what) return no(a, "see is a part or a point [x, y, z]; turn and tilt, or from and to, put the camera");
    if (!find(a, what, &of)) return NULL;
    Mine own = {a->b, &of};
    SeeSeen alone = see_seen(a->m, s, &eye, SIZE, &(SeeAsk){.of = &own, .only = mine}, a->threads);
    size_t all = 0, seen = 0, body = 0;
    Overs over = {0};
    for (size_t i = 0; i < g.tri.n; i++) {
        uint32_t t = g.tri.p[i], m = alone.tri.p[i];
        bool is = t != SEE_NONE && mine(&own, t);
        all += m != SEE_NONE;
        body += t != SEE_NONE;
        seen += is;
        if (m == SEE_NONE || t == SEE_NONE || is) continue;
        const char *n = part_at(a, t);
        size_t k = 0;
        while (k < over.n && strcmp(over.p[k].name, n)) k++;
        if (k == over.n) PUSH(a->m, over, ((Over){n, 0}));
        over.p[k].n++;
    }
    // The most first, of as many by their names.
    for (size_t i = 1; i < over.n; i++) for (size_t k = i; k && (over.p[k].n > over.p[k - 1].n || (over.p[k].n == over.p[k - 1].n && strcmp(over.p[k].name, over.p[k - 1].name) < 0)); k--) { Over t = over.p[k]; over.p[k] = over.p[k - 1]; over.p[k - 1] = t; }
    stuff_doc_set(a->m, see, "part", text(a, what));
    stuff_doc_set(a->m, see, "seen", stuff_doc_true(a->m, seen > 0));
    stuff_doc_set(a->m, see, "pixels_at_640", stuff_doc_whole(a->m, seen));
    stuff_doc_set(a->m, see, "of_what_is_seen", real(a, measure_near((float)seen / (float)(body ? body : 1), 1e3)));
    stuff_doc_set(a->m, see, "of_itself", real(a, measure_near((float)seen / (float)(all ? all : 1), 1e3)));
    if (over.n) {
        Doc *b = stuff_doc_list(a->m);
        for (size_t i = 0; i < over.n && i < 3; i++) stuff_doc_add(a->m, b, text(a, ask_say(a->m, "%s %zu%%", over.p[i].name, over.p[i].n * 100 / (all ? all : 1))));
        stuff_doc_set(a->m, see, "behind", b);
    }
    return out;
}
/// `{"sizes": "SK_X", "round": place, "way": [x, y, z], "points": 24, "off": .005, "of": "body"}`: a line right round it, to lay things on.
static Doc *all_round(const Asked *a) {
    ReviewStand s;
    if (!stands(a, &s)) return NULL;
    const char *said = text_at(a, "round"), *of = text_at(a, "of");
    const MaybeV3 p = point(a, "round"), w = point(a, "way");
    const float many = num(a, "points", 24.f), off = num(a, "off", 0.f);
    V3 at = p.at, way = w.at;
    Ids parts = {0};
    if (!said && !p.is) return no(a, "round is a bone, \"neck_01\" or \"neck_01:.3\" for that share along it, or a place [x, y, z]");
    if (said) { V3 along; if (!review_place(a->m, a->b, &s, said, &at, &along, a->why)) return NULL; if (!w.is) way = along; }
    else if (!w.is) return no(a, "round a place [x, y, z] wants way=[x, y, z], what the line goes round: [0, 1, 0] for a girth, [0, 0, 1] for a belt");
    if (!(len(way) > 1e-6f) || !isfinite(len(way)) || !isfinite(len(at))) return no(a, "way is a direction, and this one has no length");
    if (!(many >= 4.f && many <= 200.f)) return no(a, "points is how many, 4 to 200");
    if (!(fabsf(off) <= 1.f)) return no(a, "off is in metres, how far outside the line lies: .005");
    if (of) { if (!find(a, of, &parts)) return NULL; }
    else for (size_t i = 0; i < a->b->parts.n; i++) if (!review_hair(&a->b->parts.p[i])) PUSH(a->m, parts, (uint32_t)i);
    V3s line = {0};
    float tape = 0.f;
    if (!review_round(a->m, a->b, &s, &parts, at, way, place((double)many), off, &line, &tape))
        return no(a, ask_say(a->m, "nothing%s goes round (%.3f, %.3f, %.3f) there: put the place inside the body, or turn way", of ? ask_say(a->m, " of %s", of) : "", (double)at.c[0], (double)at.c[1], (double)at.c[2]));
    Doc *out = stuff_doc_object(a->m), *d = stuff_doc_in(a->m, out, "round"), *l = stuff_doc_list(a->m);
    stuff_doc_set(a->m, d, "at", at3(a, at));
    stuff_doc_set(a->m, d, "way", at3(a, unit(way)));
    stuff_doc_set(a->m, d, "cm", real(a, measure_cm(tape)));
    for (size_t i = 0; i < line.n; i++) stuff_doc_add(a->m, l, at3(a, line.p[i]));
    stuff_doc_set(a->m, d, "points", l);
    return out;
}
Doc *measure_ask(Mem *m, Star *star, const BodyOf *b, const Json *q, unsigned threads, const char **why) {
    Asked a = {m, star, b, q, threads, why};
    *why = NULL;
    if (has(&a, "fit")) return fit(&a);
    if (has(&a, "sweep")) return sweep(&a);
    if (has(&a, "parts")) return parts(&a);
    if (has(&a, "sizes") && has(&a, "round")) return all_round(&a);
    if (has(&a, "sizes")) return b->figure ? review_sizes(m, star, b, threads) : no(&a, ask_say(m, "%s is no body: {\"bbox\": \"%s\"} or {\"parts\": true} say its sizes", b->name, b->name));
    if (has(&a, "sym")) return sym(&a);
    if (has(&a, "see")) return look(&a);
    return NULL;
}
