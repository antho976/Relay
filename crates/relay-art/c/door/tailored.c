// A form cut into flat pieces of cloth along lines of its edges: each piece laid flat as near as it goes, its threads along a way that is said, all side
// by side in metres. What a form that is round both ways cannot be cut from without a dart is told, and where.
#include "door/door.h"
#include "paint/uv.h"
#include "cloth/in.h"
#include <stdlib.h>

static uint32_t top(Ids *up, uint32_t i) { while (AT(*up, i) != i) { AT(*up, i) = AT(*up, AT(*up, i)); i = AT(*up, i); } return i; }
static void one(Ids *up, uint32_t a, uint32_t b) { a = top(up, a); b = top(up, b); if (a < b) AT(*up, b) = a; else AT(*up, a) = b; }
/// Each corner's point of its piece: the corners at one point that hang together without a cut between them. `piece`: of each triangle, the lowest in it.
static Ids corners_of(Mem *m, const Mesh *of, const ImportArray *cut, Ids *piece) {
    const size_t faces = faces_of(of);
    Book cuts = book_of(m, cut ? cut->rows : 0);
    for (size_t i = 0; cut && i < cut->rows; i++) *book_at(&cuts, side_key((uint32_t)import_at(cut, i, 0, 0), (uint32_t)import_at(cut, i, 0, 1))) = 1;
    Ids up = {0};
    SIZED(m, up, faces * 3); SIZED(m, *piece, faces);
    for (size_t i = 0; i < up.n; i++) AT(up, i) = (uint32_t)i;
    for (size_t i = 0; i < faces; i++) AT(*piece, i) = (uint32_t)i;
    // Of an edge that three or more have, the first two go together: cloth has no more.
    Book sides = book_of(m, faces * 3);
    for (size_t c = 0; c < faces * 3; c++) {
        const uint32_t next = (uint32_t)(c / 3 * 3 + (c + 1) % 3), a = AT(of->corners, c), b = AT(of->corners, next);
        if (a == b || book_has(&cuts, side_key(a, b)) != NONE) continue;
        uint32_t *had = book_at(&sides, side_key(a, b));
        if (*had == NONE) { *had = (uint32_t)c; continue; }
        const uint32_t d = *had, after = d / 3 * 3 + (d + 1) % 3;
        const bool same = AT(of->corners, d) == a;
        one(&up, (uint32_t)c, same ? d : after);
        one(&up, next, same ? after : d);
        one(piece, (uint32_t)c / 3, d / 3);
    }
    for (size_t i = 0; i < up.n; i++) AT(up, i) = top(&up, (uint32_t)i);
    for (size_t i = 0; i < faces; i++) AT(*piece, i) = top(piece, (uint32_t)i);
    return up;
}
/// How much longest and least a metre of the flat piece is on the form.
static void drawn(const V3 p[3], const V2 q[3], float out[2]) {
    const double ax = (double)(q[1].c[0] - q[0].c[0]), ay = (double)(q[1].c[1] - q[0].c[1]), bx = (double)(q[2].c[0] - q[0].c[0]), by = (double)(q[2].c[1] - q[0].c[1]), turn = ax * by - ay * bx;
    double xx = 0., xy = 0., yy = 0.;
    out[0] = out[1] = 1.f;
    if (!(fabs(turn) > 1e-18)) return;
    for (int k = 0; k < 3; k++) {
        const double e = (double)(p[1].c[k] - p[0].c[k]), f = (double)(p[2].c[k] - p[0].c[k]), u = (e * by - f * ay) / turn, v = (f * ax - e * bx) / turn;
        xx += u * u; xy += u * v; yy += v * v;
    }
    const double mid = (xx + yy) / 2., far = sqrt((xx - yy) * (xx - yy) / 4. + xy * xy);
    out[0] = (float)sqrt(mid + far);
    out[1] = (float)sqrt(most(mid - far, 0.));
}
static const char *spot(Mem *m, V3 p) { return jot_fmt(m, "(%.3f, %.3f, %.3f)", (double)p.c[0], (double)p.c[1], (double)p.c[2]); }
typedef struct { float by, area; uint32_t face; } Pull;
LIST(Pull, Pulls);
static int by_pull(const void *a, const void *b) { const Pull *x = a, *y = b; return x->by != y->by ? x->by < y->by ? -1 : 1 : x->face < y->face ? -1 : x->face > y->face; }

const char *door_tailored(Door *d) {
    static const double MUCH = .06;                // cloth gives that much on the slant without a pucker
    Mem *m = d->m;
    const Mesh *of = &d->in.p[0].mesh;
    const size_t faces = faces_of(of);
    const char *why = NULL;
    const ImportArray *cut = NULL, *way = door_array(m, &d->in.p[0], "along", faces, 1, 3, &why);
    if (why) return why;
    for (size_t i = 0; i < d->in.p[0].all.n; i++) if (!strcmp(d->in.p[0].all.p[i].name, "cut")) cut = &d->in.p[0].all.p[i];
    if (cut && (cut->each != 2 || cut->deep != 1)) return "cut is edges, (k, 2) numbers of points";
    for (size_t i = 0; cut && i < cut->rows; i++) for (size_t k = 0; k < 2; k++) { const double x = import_at(cut, i, 0, k); if (!(x >= 0. && x < (double)of->at.n)) return jot_fmt(m, "cut[%zu] has point %g, and there are %zu", i, x, of->at.n); }
    Ids piece = {0}, point = corners_of(m, of, cut, &piece), number = {0};
    V2s flat = {0};
    Floats pull = {0};
    SIZED(m, number, faces); FILL(number, NONE);
    SIZED(m, flat, faces * 3); FILL(flat, ((V2){{0.f, 0.f}}));
    SIZED(m, pull, faces); FILL(pull, 0.f);
    LIST(Ids, Lists);
    Lists all = {0};
    for (size_t f = 0; f < faces; f++) {
        uint32_t *is = &AT(number, AT(piece, f));
        if (*is == NONE) { *is = (uint32_t)all.n; PUSH(m, all, (Ids){0}); }
        PUSH(m, AT(all, *is), (uint32_t)f);
    }
    float right_ = 0.f;
    for (size_t i = 0; i < all.n; i++) {
        const Ids own = AT(all, i);
        Book had = book_of(m, own.n * 2);
        V3s at = {0};
        Tris tris = {0};
        V3 mid = v3(0.f, 0.f, 0.f);
        double area = 0.;
        for (size_t k = 0; k < own.n; k++) {
            Tri t;
            for (size_t c = 0; c < 3; c++) {
                const size_t corner = (size_t)AT(own, k) * 3 + c;
                uint32_t *is = book_at(&had, AT(point, corner));
                if (*is == NONE) { *is = (uint32_t)at.n; PUSH(m, at, AT(of->at, AT(of->corners, corner))); }
                t.v[c] = *is;
            }
            PUSH(m, tris, t);
            area += (double)len(face_way(of, AT(own, k))) / 2.;
        }
        for (size_t k = 0; k < at.n; k++) mid = add(mid, mul(at.p[k], 1.f / (float)at.n));
        V2s laid = {0};
        if (!uv_laid(m, at, tris, &laid)) {
            return jot_fmt(m, "the piece of %zu triangles round %s does not lie flat: it goes all the way round, as a sleeve does before its long seam is open, or it is round like a ball. Fix: a seam that opens it, from edge to edge", own.n, spot(m, mid));
        }
        // Turned till its threads run along v.
        double c = 0., s = 0.;
        for (size_t k = 0; k < tris.n; k++) {
            const Tri t = AT(tris, k);
            const V3 a = AT(at, t.v[0]), e = sub(AT(at, t.v[1]), a), f = sub(AT(at, t.v[2]), a), g = way ? v3((float)import_at(way, AT(own, k), 0, 0), (float)import_at(way, AT(own, k), 0, 1), (float)import_at(way, AT(own, k), 0, 2)) : v3(0.f, 0.f, 1.f);
            const double ee = (double)dot(e, e), ff = (double)dot(f, f), ef = (double)dot(e, f), under = ee * ff - ef * ef, ge = (double)dot(g, e), gf = (double)dot(g, f);
            if (!(under > 1e-20)) continue;
            const double j = (ge * ff - gf * ef) / under, l = (gf * ee - ge * ef) / under;
            const V2 q0 = AT(laid, t.v[0]), q1 = AT(laid, t.v[1]), q2 = AT(laid, t.v[2]);
            c += sqrt(under) * (j * (double)(q1.c[0] - q0.c[0]) + l * (double)(q2.c[0] - q0.c[0]));
            s += sqrt(under) * (j * (double)(q1.c[1] - q0.c[1]) + l * (double)(q2.c[1] - q0.c[1]));
        }
        const double by = hypot(c, s);
        if (!(by > 1e-3 * area)) door_note(d, "wrong", jot_fmt(m, "the piece round %s lies square to the way its threads are to run: along= for it, a way for each triangle", spot(m, mid)));
        else { c /= by; s /= by; for (size_t k = 0; k < laid.n; k++) { const V2 q = laid.p[k]; laid.p[k] = (V2){{(float)(s * (double)q.c[0] - c * (double)q.c[1]), (float)(c * (double)q.c[0] + s * (double)q.c[1])}}; } }
        V2 lo = {{INFINITY, INFINITY}}, hi = {{-INFINITY, -INFINITY}};
        for (size_t k = 0; k < laid.n; k++) for (int e = 0; e < 2; e++) { lo.c[e] = leastf(lo.c[e], laid.p[k].c[e]); hi.c[e] = mostf(hi.c[e], laid.p[k].c[e]); }
        Pulls worst = {0};
        for (size_t k = 0; k < tris.n; k++) {
            V3 p[3];
            V2 q[3];
            float two[2];
            for (size_t e = 0; e < 3; e++) { p[e] = AT(at, AT(tris, k).v[e]); q[e] = AT(laid, AT(tris, k).v[e]); AT(flat, (size_t)AT(own, k) * 3 + e) = (V2){{q[e].c[0] - lo.c[0] + right_, q[e].c[1]}}; }
            drawn(p, q, two);
            const float much = mostf(two[0] - 1.f, 1.f - two[1]);
            AT(pull, AT(own, k)) = much == two[0] - 1.f ? much : -much;
            PUSH(m, worst, ((Pull){much, len(face_way(of, AT(own, k))), AT(own, k)}));
        }
        right_ += hi.c[0] - lo.c[0] + .02f;
        qsort(worst.p, worst.n, sizeof *worst.p, by_pull);
        double left = 0.;
        size_t k = worst.n;
        while (k > 1 && left + (double)worst.p[k - 1].area < area * 2. * .03) left += (double)worst.p[--k].area;
        const Pull w = worst.p[k - 1];
        if ((double)w.by > MUCH) door_note(d, "wrong", jot_fmt(m, "the piece round %s is too round for flat cloth: 3%% of it is %s by over %.0f%%, as at %s. Fix: a seam or a dart through there, or let the cloth hang free of it", spot(m, mid), AT(pull, w.face) > 0.f ? "drawn out" : "pushed together", floor((double)w.by * 100.), spot(m, mul(add(add(AT(of->at, AT(of->corners, (size_t)w.face * 3)), AT(of->at, AT(of->corners, (size_t)w.face * 3 + 1))), AT(of->at, AT(of->corners, (size_t)w.face * 3 + 2))), 1.f / 3.f))));
    }
    Ids is = {0};
    SIZED(m, is, faces);
    for (size_t f = 0; f < faces; f++) AT(is, f) = AT(number, AT(piece, f));
    door_give(d, "uv", flat.p, faces, 3, 2, 'f', 4);
    door_give(d, "piece", is.p, faces, 1, 1, 'u', 4);
    door_give(d, "pull", pull.p, faces, 1, 1, 'f', 4);
    return NULL;
}
