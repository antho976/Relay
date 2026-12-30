// What is chosen: words and names first, then what narrows them down. A choice that comes to nothing says what was nearest.
#include "edit/in.h"
#include <ctype.h>

static const char *const KIND[3] = {"faces", "edges", "points"};
static const struct { const char *name; float way[3]; } SIDES[] = {{"top", {0.f, 0.f, 1.f}}, {"bottom", {0.f, 0.f, -1.f}}, {"front", {0.f, -1.f, 0.f}}, {"back", {0.f, 1.f, 0.f}}, {"x", {1.f, 0.f, 0.f}}, {"-x", {-1.f, 0.f, 0.f}},
    {"y", {0.f, 1.f, 0.f}}, {"-y", {0.f, -1.f, 0.f}}, {"z", {0.f, 0.f, 1.f}}, {"-z", {0.f, 0.f, -1.f}}};

static size_t counted(const Flags *f) { size_t n = 0; for (size_t i = 0; i < f->n; i++) n += f->p[i] != 0; return n; }
static Flags none(Mem *own, size_t n) { Flags f = {0}; SIZED(own, f, n); if (n) memset(f.p, 0, n); return f; }
static size_t many_of(const EditMesh *e, const EditNet *n, uint32_t kind) { return kind == FACES ? e->f.n : kind == EDGES ? n->e.n : e->at.n; }

// ---- names that are nearly right
static size_t unlike(const char *a, const char *b) {
    size_t row[48], n = strlen(a), m = strlen(b);
    if (n > 40 || m > 40) return 99;
    for (size_t j = 0; j <= m; j++) SPOT(row, j) = j;
    for (size_t i = 1; i <= n; i++) {
        size_t was = SPOT(row, 0);
        SPOT(row, 0) = i;
        for (size_t j = 1; j <= m; j++) {
            const size_t up = SPOT(row, j), change = was + (tolower((unsigned char)a[i - 1]) != tolower((unsigned char)b[j - 1]));
            SPOT(row, j) = lower_n(change, lower_n(up, SPOT(row, j - 1)) + 1);
            was = up;
        }
    }
    return SPOT(row, m);
}
static bool in_use(const EditMesh *e, uint32_t name) {
    for (size_t i = 0; i < e->f.n; i++) if (edit_has(e, e->f.p[i].label, name)) return true;
    for (size_t i = 0; i < e->e.n; i++) if (edit_has(e, e->e.p[i].label, name)) return true;
    for (size_t i = 0; i < e->label.n; i++) if (edit_has(e, e->label.p[i], name)) return true;
    return false;
}
static Why unnamed(Mem *m, Mem *own, const EditMesh *e, const char *word) {
    const char *all = "", *best = NULL;
    size_t least_ = 3, many = 0;
    static const char *const WORDS[] = {"all", "faces", "edges", "points", "sides", "sharp", "open", "last"};
    for (size_t i = 0; i < sizeof WORDS / sizeof *WORDS; i++) { const size_t d = unlike(word, WORDS[i]); if (d < least_) { least_ = d; best = WORDS[i]; } }
    for (size_t i = 0; i < sizeof SIDES / sizeof *SIDES; i++) { const size_t d = unlike(word, SIDES[i].name); if (d < least_ && strlen(SIDES[i].name) > 2) { least_ = d; best = SIDES[i].name; } }
    for (uint32_t i = 0; i < e->names.n; i++) {
        const char *x = e->names.p[i];
        if (!strncmp(x, "last", 4) || !in_use(e, i)) continue;
        const size_t d = unlike(word, x);
        if (d <= least_) { least_ = d; best = x; }
        if (many++ < 24) all = edit_why(own, "%s%s\"%s\"", all, *all ? ", " : "", x);
    }
    if (!strncmp(word, "last", 4) && (!word[4] || word[4] == '.')) return edit_why(m, "\"%s\" is what the step before made or moved, and there is none of that yet: say it of the thing, \"top\", or \"edges\" with near=", word);
    return edit_why(m, "nothing is named \"%s\"%s%s%s %s%s%s. Words: \"top\" \"bottom\" \"front\" \"back\" \"x\" \"-x\" \"sides\" \"sharp\" \"open\" \"edges\" \"points\" \"all\" \"last\"", word,
        best ? ", did you mean \"" : "", best ? best : "", best ? "\"?" : ";", many ? "named so far: " : "no step has given a name yet, name=\"..\" does", all, many > 24 ? " .." : "");
}

// ---- words
static bool bends(const EditMesh *e, const EditNet *n, const EditEdge *x, double degrees) {
    const uint32_t f = edit_face_at(n, x, 0), g = edit_face_at(n, x, 1);
    return x->many == 2 && f != NONE && g != NONE && ddot(edit_normal(e, f), edit_normal(e, g)) < cos(degrees * PI64 / 180.);
}
/// The outline of some faces: the edges only one of the two sides of which is of them.
static Flags outline_of(Mem *own, const EditMesh *e, const EditNet *n, const Flags *faces) {
    Flags out = none(own, n->e.n);
    Ids in = {0};
    SIZED(own, in, n->e.n);
    FILL(in, 0);
    for (size_t f = 0; f < e->f.n; f++) if (AT(*faces, f)) for (uint32_t k = 0; k < e->f.p[f].n; k++) AT(in, AT(n->edge, e->f.p[f].from + k))++;
    for (size_t i = 0; i < in.n; i++) out.p[i] = in.p[i] == 1 || (in.p[i] && in.p[i] < n->e.p[i].many);
    return out;
}
static bool word(Mem *own, const EditMesh *e, const EditNet *n, const char *w, EditPick *out) {
    const bool faces = !strcmp(w, "all") || !strcmp(w, "faces"), edges = !strcmp(w, "edges"), points = !strcmp(w, "points");
    if (faces || edges || points) {
        out->kind = faces ? FACES : edges ? EDGES : POINTS;
        out->on = none(own, many_of(e, n, out->kind));
        FILL(out->on, 1);
        return true;
    }
    if (!strcmp(w, "sharp") || !strcmp(w, "open")) {
        out->kind = EDGES;
        out->on = none(own, n->e.n);
        for (size_t i = 0; i < n->e.n; i++) out->on.p[i] = *w == 's' ? bends(e, n, &n->e.p[i], 30.) : n->e.p[i].many == 1;
        return true;
    }
    const bool sides = !strcmp(w, "sides");
    const float *way = NULL;
    for (size_t i = 0; i < sizeof SIDES / sizeof *SIDES; i++) if (!strcmp(w, SIDES[i].name)) way = SIDES[i].way;
    if (!sides && !way) return false;
    out->kind = FACES;
    out->on = none(own, e->f.n);
    // As the `side` of a solid's inset() and extrude() has it.
    for (uint32_t f = 0; f < e->f.n; f++) { const D3 x = edit_normal(e, f); AT(out->on, f) = sides ? fabs(x.c[2]) < .5 && dlen(x) > .5 : x.c[0] * (double)way[0] + x.c[1] * (double)way[1] + x.c[2] * (double)way[2] > .9; }
    return true;
}
/// What has the name: faces, else edges, else points.
static bool by_name(Mem *own, const EditMesh *e, const EditNet *n, const char *w, EditPick *out) {
    uint32_t name = 0;
    while (name < e->names.n && strcmp(e->names.p[name], w)) name++;
    if (name == e->names.n) return false;
    for (uint32_t kind = FACES; kind <= POINTS; kind++) {
        out->kind = kind;
        out->on = none(own, many_of(e, n, kind));
        for (size_t i = 0; i < out->on.n; i++) {
            float crease;
            out->on.p[i] = edit_has(e, kind == FACES ? e->f.p[i].label : kind == EDGES ? edit_marked(e, n, (uint32_t)i, &crease) : e->label.p[i], name);
        }
        if (counted(&out->on)) return true;
    }
    return false;
}
/// All edges of some faces, or all points of either.
static Flags edges_of_faces(Mem *own, const EditMesh *e, const EditNet *n, const Flags *faces) {
    Flags out = none(own, n->e.n);
    for (size_t f = 0; f < e->f.n; f++) if (AT(*faces, f)) for (uint32_t k = 0; k < e->f.p[f].n; k++) AT(out, AT(n->edge, e->f.p[f].from + k)) = 1;
    return out;
}
Flags edit_points_of(Mem *own, const EditMesh *e, const EditNet *n, const EditPick *p) {
    if (p->kind == POINTS) return p->on;
    Flags out = none(own, e->at.n);
    if (p->kind == EDGES) for (size_t i = 0; i < n->e.n; i++) { if (AT(p->on, i)) AT(out, n->e.p[i].a) = AT(out, n->e.p[i].b) = 1; }
    if (p->kind == FACES) for (size_t f = 0; f < e->f.n; f++) if (AT(p->on, f)) for (uint32_t k = 0; k < e->f.p[f].n; k++) AT(out, AT(e->c, e->f.p[f].from + k)) = 1;
    return out;
}
static bool ends_in(const char *w, const char *with, size_t *n) { const size_t a = strlen(w), b = strlen(with); *n = a - b; return a > b && !strcmp(w + a - b, with); }
static Why meant(Mem *m, Mem *own, const EditMesh *e, const EditNet *n, const char *w, EditPick *out) {
    if (by_name(own, e, n, w, out) || word(own, e, n, w, out)) return NULL;
    // The outline, the edges, the points of whatever stands before the dot.
    static const char *const OF[3] = {".rim", ".edges", ".points"};
    for (int i = 0; i < 3; i++) {
        size_t k;
        if (!ends_in(w, OF[i], &k)) continue;
        char head[80];
        if (k >= sizeof head) break;
        memcpy(head, w, k);
        head[k] = 0;
        EditPick of;
        if (!by_name(own, e, n, head, &of) && !word(own, e, n, head, &of)) return unnamed(m, own, e, head);
        if (i == 2) *out = (EditPick){.kind = POINTS, .on = edit_points_of(own, e, n, &of)};
        else if (of.kind != FACES) return edit_why(m, "\"%s\" is %s, only faces have \"%s\"", head, KIND[of.kind], OF[i]);
        else *out = (EditPick){.kind = EDGES, .on = i ? edges_of_faces(own, e, n, &of.on) : outline_of(own, e, n, &of.on)};
        return NULL;
    }
    return unnamed(m, own, e, w);
}

// ---- what narrows it down
typedef struct { D3 at, way; double size; } Look;
static Look look(const EditMesh *e, const EditNet *n, const D3s *normals, uint32_t kind, uint32_t i) {
    Look o = {0};
    if (kind == FACES) { const D3 a = edit_area(e, i); o.at = edit_middle(e, i); o.way = dway(a); o.size = dlen(a); }
    else if (kind == POINTS) { o.at = AT(e->at, i); o.way = AT(*normals, i); }
    else {
        const EditEdge *x = &AT(n->e, i);
        o.at = dbetween(AT(e->at, x->a), AT(e->at, x->b), .5);
        for (int k = 0; k < 2; k++) { const uint32_t f = edit_face_at(n, x, k); if (f != NONE) o.way = dadd(o.way, edit_normal(e, f)); }
        o.way = dway(o.way);
        o.size = dlen(dsub(AT(e->at, x->a), AT(e->at, x->b)));
    }
    return o;
}
/// How far a point is outside the box, 0 within it.
static double outside(const EditChoice *c, D3 p) {
    D3 by;
    for (int k = 0; k < 3; k++) by.c[k] = most(most(c->lo.c[k] - p.c[k], p.c[k] - c->hi.c[k]), 0.);
    const double d = dlen(by);
    return d < 1e-6 ? 0. : d;
}
static double farthest(const EditMesh *e, const EditNet *n, const EditChoice *c, uint32_t kind, uint32_t i) {
    if (kind == POINTS) return outside(c, AT(e->at, i));
    if (kind == EDGES) return most(outside(c, AT(e->at, AT(n->e, i).a)), outside(c, AT(e->at, AT(n->e, i).b)));
    double far = 0.;
    for (uint32_t k = 0; k < AT(e->f, i).n; k++) far = most(far, outside(c, AT(e->at, AT(e->c, AT(e->f, i).from + k))));
    return far;
}
static double from_edge(D3 p, D3 a, D3 b) { const D3 d = dsub(b, a); const double l = ddot(d, d), t = l > 0. ? within(ddot(dsub(p, a), d) / l, 0., 1.) : 0.; return dlen(dsub(p, dadd(a, dmul(d, t)))); }
static double from_face(const EditMesh *e, uint32_t f, D3 p) {
    const EditFace *x = &AT(e->f, f);
    const D3 way = edit_normal(e, f), at = edit_middle(e, f), on = dsub(p, dmul(way, ddot(dsub(p, at), way)));
    // Within its outline as seen along its normal: as often round it as once.
    double turned = 0., rim = INFINITY;
    for (uint32_t k = 0; k < x->n; k++) {
        const D3 a = AT(e->at, AT(e->c, x->from + k)), b = AT(e->at, AT(e->c, x->from + (k + 1) % x->n)), u = dsub(a, on), v = dsub(b, on);
        turned += atan2(ddot(dcross(u, v), way), ddot(u, v) - ddot(u, way) * ddot(v, way));
        rim = least(rim, from_edge(p, a, b));
    }
    return fabs(turned) > PI64 ? least(fabs(ddot(dsub(p, at), way)), rim) : rim;
}
static double from(const EditMesh *e, const EditNet *n, uint32_t kind, uint32_t i, D3 p) {
    return kind == FACES ? from_face(e, i, p) : kind == POINTS ? dlen(dsub(p, AT(e->at, i))) : from_edge(p, AT(e->at, AT(n->e, i).a), AT(e->at, AT(n->e, i).b));
}
static const char *asked(Mem *own, const EditChoice *c) {
    const char *all = "";
    for (size_t i = 0; i < c->of.n && i < 4; i++) all = edit_why(own, "%s%s\"%s\"", all, i ? " and " : "", c->of.p[i]);
    return c->of.n ? all : "its faces by number";
}
/// The faces a run of edges goes on through: past a point where four edges meet, to the one across.
static uint32_t straight_on(const EditMesh *e, const EditNet *n, const Ids *start, const Ids *at, uint32_t edge, uint32_t v) {
    const uint32_t from_ = AT(*start, v), to = AT(*start, v + 1);
    uint32_t across = NONE, met = 0;
    bool open = false;
    for (uint32_t i = from_; i < to; i++) {
        const uint32_t x = AT(*at, i);
        const EditEdge *k = &AT(n->e, x);
        met++;
        open |= k->many != 2;
        if (x == edge) continue;
        // Of no face that the edge is of.
        bool side = false;
        for (int a = 0; a < 2 && !side; a++) for (int b = 0; b < 2; b++) { const uint32_t f = edit_face_at(n, &AT(n->e, edge), a); side |= f != NONE && f == edit_face_at(n, k, b); }
        if (!side) across = across == NONE ? x : NONE - 1;
    }
    if (AT(n->e, edge).many == 1) {                                         // along a rim
        uint32_t next = NONE;
        for (uint32_t i = from_; i < to; i++) if (AT(*at, i) != edge && AT(n->e, AT(*at, i)).many == 1) next = next == NONE ? AT(*at, i) : NONE - 1;
        return next == NONE - 1 ? NONE : next;
    }
    // A sharp edge goes on by the only other sharp one: round the rim of a bore, however the faces beside it are parted.
    if (bends(e, n, &AT(n->e, edge), 30.)) {
        uint32_t next = NONE;
        for (uint32_t i = from_; i < to; i++) if (AT(*at, i) != edge && bends(e, n, &AT(n->e, AT(*at, i)), 30.)) next = next == NONE ? AT(*at, i) : NONE - 1;
        if (next < NONE - 1) return next;
    }
    // Where only two edges meet at all, or three on a rim, it goes on too.
    if (met == 2) for (uint32_t i = from_; i < to; i++) if (AT(*at, i) != edge) return AT(*at, i);
    return met == 4 && !open && across < NONE - 1 ? across : NONE;
}
static void looped(Mem *own, const EditMesh *e, const EditNet *n, Flags *on) {
    Ids start = {0}, at = {0}, put = {0}, todo = {0};
    SIZED(own, start, e->at.n + 1);
    FILL(start, 0);
    for (size_t i = 0; i < n->e.n; i++) { AT(start, n->e.p[i].a + 1)++; AT(start, n->e.p[i].b + 1)++; }
    for (size_t v = 0; v < e->at.n; v++) AT(start, v + 1) += AT(start, v);
    SIZED(own, at, n->e.n * 2);
    SIZED(own, put, start.n);
    copy(put.p, start.p, start.n * sizeof *start.p);
    for (uint32_t i = 0; i < n->e.n; i++) { AT(at, AT(put, n->e.p[i].a)++) = i; AT(at, AT(put, n->e.p[i].b)++) = i; }
    for (uint32_t i = 0; i < on->n; i++) if (on->p[i]) PUSH(own, todo, i);
    while (todo.n) {
        const uint32_t x = todo.p[--todo.n], v[2] = {AT(n->e, x).a, AT(n->e, x).b};
        for (int k = 0; k < 2; k++) { const uint32_t o = straight_on(e, n, &start, &at, x, v[k]); if (o != NONE && !AT(*on, o)) { AT(*on, o) = 1; PUSH(own, todo, o); } }
    }
}
static void ringed(Mem *own, const EditMesh *e, const EditNet *n, Flags *on) {
    Ids todo = {0};
    for (uint32_t i = 0; i < on->n; i++) if (on->p[i]) PUSH(own, todo, i);
    while (todo.n) {
        const uint32_t x = todo.p[--todo.n];
        for (int k = 0; k < 2; k++) {
            const uint32_t c = AT(n->e, x).c[k];
            if (c == NONE || AT(e->f, AT(n->face, c)).n != 4) continue;
            const uint32_t o = AT(n->edge, edit_next(e, n, edit_next(e, n, c)));
            if (!AT(*on, o)) { AT(*on, o) = 1; PUSH(own, todo, o); }
        }
    }
}
static void grown(Mem *own, const EditMesh *e, const EditNet *n, EditPick *p) {
    const Flags points = edit_points_of(own, e, n, p);
    if (p->kind == FACES) { for (size_t f = 0; f < e->f.n; f++) for (uint32_t k = 0; k < e->f.p[f].n; k++) if (AT(points, AT(e->c, e->f.p[f].from + k))) AT(p->on, f) = 1; return; }
    if (p->kind == EDGES) { for (size_t i = 0; i < n->e.n; i++) if (AT(points, n->e.p[i].a) || AT(points, n->e.p[i].b)) AT(p->on, i) = 1; return; }
    Flags more = none(own, e->at.n);
    copy(more.p, points.p, points.n);
    for (size_t i = 0; i < n->e.n; i++) if (AT(points, n->e.p[i].a) || AT(points, n->e.p[i].b)) AT(more, n->e.p[i].a) = AT(more, n->e.p[i].b) = 1;
    p->on = more;
}

Why edit_pick(Mem *m, Mem *own, const EditMesh *e, const EditNet *n, const EditChoice *c, uint32_t want, EditPick *out) {
    EditPick p = {.kind = ANY_KIND};
    for (size_t i = 0; i < c->of.n; i++) {
        EditPick o;
        Why why = meant(m, own, e, n, c->of.p[i], &o);
        if (why) return why;
        // Two kinds together are of the finer one.
        if (p.kind != ANY_KIND && o.kind != p.kind) {
            const uint32_t kind = o.kind > p.kind ? o.kind : p.kind;
            EditPick *less = o.kind < kind ? &o : &p;
            *less = kind == POINTS ? (EditPick){.kind = POINTS, .on = edit_points_of(own, e, n, less)} : (EditPick){.kind = EDGES, .on = outline_of(own, e, n, &less->on)};
        }
        if (p.kind == ANY_KIND) p = o; else for (size_t k = 0; k < p.on.n; k++) p.on.p[k] |= AT(o.on, k);
    }
    if (c->ids.n) {
        const uint32_t kind = p.kind == ANY_KIND ? want == ANY_KIND ? (uint32_t)FACES : want == POINTS ? (uint32_t)FACES : want : p.kind;
        if (p.kind == ANY_KIND) p = (EditPick){.kind = kind, .on = none(own, many_of(e, n, kind))};
        else FILL(p.on, 0);
        for (size_t i = 0; i < c->ids.n; i++) {
            if (c->ids.p[i] >= p.on.n) return edit_why(m, "there is no number %u: its %s are 0 to %zu here", c->ids.p[i], KIND[kind], p.on.n - 1);
            AT(p.on, c->ids.p[i]) = 1;
        }
    }
    if (p.kind == ANY_KIND) return "nothing is chosen";
    size_t left = counted(&p.on);
    if (want == EDGES && p.kind == FACES) {
        Flags rim = outline_of(own, e, n, &p.on);
        p = (EditPick){.kind = EDGES, .on = left && !counted(&rim) ? edges_of_faces(own, e, n, &p.on) : rim};
    } else if (want == EDGES && p.kind == POINTS) return edit_why(m, "it takes edges, and %s is points", asked(own, c));
    else if (want == FACES && p.kind != FACES) return edit_why(m, "it takes faces, and %s is %s", asked(own, c), KIND[p.kind]);
    const char *const kind = KIND[p.kind];
    left = counted(&p.on);
    if (!left) {
        if (c->of.n == 1 && !strcmp(c->of.p[0], "open")) return "nothing is open: every edge has a face on both sides. delete(..) makes an opening";
        // A side nothing looks to: what comes nearest to it.
        for (size_t s = 0; c->of.n == 1 && s < sizeof SIDES / sizeof *SIDES; s++) if (!strncmp(c->of.p[0], SIDES[s].name, strlen(SIDES[s].name)) && e->f.n) {
            double best = -2.;
            uint32_t at = 0;
            const D3 way = d3((double)SIDES[s].way[0], (double)SIDES[s].way[1], (double)SIDES[s].way[2]);
            for (uint32_t f = 0; f < e->f.n; f++) { const double d = ddot(edit_normal(e, f), way); if (d > best) { best = d; at = f; } }
            return edit_why(m, "no face is \"%s\", within 25 degrees: the nearest to it, at %s, is %.0f degrees off; facing=((%g, %g, %g), %.0f) takes it", c->of.p[0], edit_spot(own, edit_middle(e, at)), acos(within(best, -1., 1.)) * 180. / PI64,
                way.c[0], way.c[1], way.c[2], ceil(acos(within(best, -1., 1.)) * 180. / PI64 + .5));
        }
        return edit_why(m, "%s comes to no %s", asked(own, c), kind);
    }
    const D3s normals = (c->faces || c->boxed) && p.kind == POINTS ? edit_normals(own, e) : (D3s){0};
    const char *of = edit_why(own, "of the %zu %s that %s is, none", left, kind, asked(own, c));
    if (c->boxed) {
        double best = INFINITY;
        D3 at = {{0., 0., 0.}};
        const size_t were = left;
        for (uint32_t i = 0; i < p.on.n; i++) {
            if (!p.on.p[i]) continue;
            const double d = farthest(e, n, c, p.kind, i);
            if (d > 0.) { p.on.p[i] = 0; left--; if (d < best) { best = d; at = look(e, n, &normals, p.kind, i).at; } }
        }
        if (!left) return edit_why(m, "%s is wholly within=%s to %s: the nearest, at %s, sticks out by %.3g", were == 1 ? edit_why(own, "%s, one of the %s,", asked(own, c), kind) : of, edit_spot(own, c->lo), edit_spot(own, c->hi), edit_spot(own, at), best);
        of = edit_why(own, "of the %zu %s left within the box, none", left, kind);
    }
    if (c->faces) {
        const D3 way = dway(c->facing);
        const double at_least = cos(c->lean * PI64 / 180.) - 1e-9;
        double best = -2.;
        Look near = {0};
        for (uint32_t i = 0; i < p.on.n; i++) {
            if (!p.on.p[i]) continue;
            const Look l = look(e, n, &normals, p.kind, i);
            const double d = ddot(l.way, way);
            if (d < at_least) { p.on.p[i] = 0; left--; }
            if (d > best) { best = d; near = l; }
        }
        if (!left) return edit_why(m, "%s looks to %s within %g degrees: the nearest to it, at %s, looks to %s, %.0f degrees off", of, edit_spot(own, way), c->lean, edit_spot(own, near.at), edit_spot(own, near.way), acos(within(best, -1., 1.)) * 180. / PI64);
        of = edit_why(own, "of the %zu %s left that look there, none", left, kind);
    }
    if (c->runs) {
        if (p.kind != EDGES) return edit_why(m, "along= is of edges, and %s is %s: \"edges\", or \"%s.edges\"", asked(own, c), kind, c->of.n ? c->of.p[0] : "last");
        const D3 way = dway(c->along);
        double best = -1.;
        D3 at = {{0., 0., 0.}};
        for (uint32_t i = 0; i < p.on.n; i++) {
            if (!p.on.p[i]) continue;
            const double d = fabs(ddot(dway(dsub(AT(e->at, AT(n->e, i).b), AT(e->at, AT(n->e, i).a))), way));
            if (d < .8660254) { p.on.p[i] = 0; left--; }
            if (d > best) { best = d; at = look(e, n, &normals, EDGES, i).at; }
        }
        if (!left) return edit_why(m, "%s runs along %s: the nearest to it, at %s, is %.0f degrees off", of, edit_spot(own, way), edit_spot(own, at), acos(within(best, 0., 1.)) * 180. / PI64);
    }
    for (size_t i = 0; i < c->but.n; i++) {
        EditPick o;
        Why why = meant(m, own, e, n, c->but.p[i], &o);
        if (why) return why;
        if (o.kind != p.kind) {
            if (p.kind == POINTS) o.on = edit_points_of(own, e, n, &o);
            else if (p.kind == EDGES && o.kind == FACES) o.on = edges_of_faces(own, e, n, &o.on);
            else return edit_why(m, "but=\"%s\" is %s, and %s is %s", c->but.p[i], KIND[o.kind], asked(own, c), kind);
        }
        for (size_t k = 0; k < p.on.n; k++) p.on.p[k] = p.on.p[k] && !AT(o.on, k);
        if (!counted(&p.on)) return edit_why(m, "but=\"%s\" leaves nothing of the %zu %s", c->but.p[i], left, kind);
        left = counted(&p.on);
    }
    if (c->near.n) {
        Flags some = none(own, p.on.n);
        D3 lo = d3(INFINITY, INFINITY, INFINITY), hi = d3(-INFINITY, -INFINITY, -INFINITY);
        for (size_t i = 0; i < e->at.n; i++) for (size_t k = 0; k < 3; k++) { lo.c[k] = least(lo.c[k], e->at.p[i].c[k]); hi.c[k] = most(hi.c[k], e->at.p[i].c[k]); }
        const double across = dlen(dsub(hi, lo));
        for (size_t q = 0; q < c->near.n; q++) {
            double best = INFINITY;
            uint32_t at = NONE;
            // Of two as near as each other the one that looks more to the place.
            for (uint32_t i = 0; i < p.on.n; i++) {
                if (!p.on.p[i]) continue;
                double d = from(e, n, p.kind, i, c->near.p[q]);
                if (p.kind == FACES) { const D3 to = dsub(c->near.p[q], edit_middle(e, i)); d += 1e-7 * dlen(to) - 1e-7 * ddot(to, edit_normal(e, i)); }
                if (d < best) { best = d; at = i; }
            }
            if (at != NONE) AT(some, at) = 1;
            // So far off that it is no place on it, while a hundredth of it is: written in centimetres.
            if (at != NONE && best > 20. * across && from(e, n, p.kind, at, dmul(c->near.p[q], 0.01)) < across) return edit_why(m, "near=%s is %.3g m off all of it: a place is in metres, %s", edit_spot(own, c->near.p[q]), best, edit_spot(own, dmul(c->near.p[q], 0.01)));
        }
        p.on = some;
    }
    if (c->loop || c->ring) {
        if (p.kind != EDGES) return edit_why(m, "%s goes on from edges, and %s is %s: \"edges\", or \"%s.edges\"", c->loop ? "loop=True" : "ring=True", asked(own, c), kind, c->of.n ? c->of.p[0] : "last");
        if (c->loop) looped(own, e, n, &p.on); else ringed(own, e, n, &p.on);
    }
    for (uint32_t i = 0; i < c->grow && i < 1000; i++) grown(own, e, n, &p);
    if (want == POINTS) p = (EditPick){.kind = POINTS, .on = edit_points_of(own, e, n, &p)};
    p.n = counted(&p.on);
    *out = p;
    return NULL;
}

// ---- pieces and their outlines
EditPieces edit_pieces(Mem *own, const EditMesh *e, const EditNet *n, const Flags *on, bool each) {
    EditPieces p = {0};
    SIZED(own, p.of, e->f.n);
    FILL(p.of, NONE);
    p.seen = none(own, e->c.n);
    for (uint32_t s = 0; s < e->f.n; s++) {
        if (!AT(*on, s) || AT(p.of, s) != NONE) continue;
        const uint32_t g = (uint32_t)p.faces.n;
        Ids mine = {0};
        AT(p.of, s) = g;
        PUSH(own, mine, s);
        for (size_t i = 0; !each && i < mine.n; i++) for (uint32_t k = 0; k < AT(e->f, mine.p[i]).n; k++) {
            const uint32_t t = edit_twin(n, AT(e->f, mine.p[i]).from + k), o = t == NONE ? NONE : AT(n->face, t);
            if (o == NONE || !AT(*on, o) || AT(p.of, o) != NONE) continue;
            AT(p.of, o) = g;
            PUSH(own, mine, o);
        }
        PUSH(own, p.faces, mine);
    }
    return p;
}
EditSets edit_outline(Mem *own, const EditMesh *e, const EditNet *n, EditPieces *p, uint32_t which) {
    EditSets out = {0};
    const Ids *mine = &AT(p->faces, which);
    size_t most_ = 0;
    for (size_t i = 0; i < mine->n; i++) most_ += AT(e->f, mine->p[i]).n;
    #define RIM(c) ({ const uint32_t t_ = edit_twin(n, c); t_ == NONE || AT(p->of, AT(n->face, t_)) != which; })
    for (size_t i = 0; i < mine->n; i++) for (uint32_t k = 0; k < AT(e->f, mine->p[i]).n; k++) {
        const uint32_t first = AT(e->f, mine->p[i]).from + k;
        if (AT(p->seen, first) || !RIM(first)) continue;
        Ids l = {0};
        for (uint32_t c = first; !AT(p->seen, c); ) {
            AT(p->seen, c) = 1;
            PUSH(own, l, c);
            // On round the point it ends at, through the faces of the piece, to the next that is on the outline.
            uint32_t d = edit_next(e, n, c);
            for (size_t x = 0; x <= most_ && !RIM(d); x++) d = edit_next(e, n, edit_twin(n, d));
            c = d;
        }
        PUSH(own, out, l);
    }
    #undef RIM
    return out;
}

// ---- for whoever wrote the recipe
Why edit_list(Mem *mem, const EditMesh *e, const EditChoice *what, uint32_t *kind, EditSeens *out) {
    Mem own;
    mem_open(&own);
    const EditNet n = edit_net(&own, e);
    EditPick p;
    Why why = edit_pick(mem, &own, e, &n, what, ANY_KIND, &p);
    if (!why) {
        const D3s normals = edit_normals(&own, e);
        *kind = p.kind;
        for (uint32_t i = 0; i < p.on.n; i++) {
            if (!p.on.p[i]) continue;
            const Look l = look(e, &n, &normals, p.kind, i);
            const D3 way = p.kind == EDGES ? dway(dsub(AT(e->at, AT(n.e, i).b), AT(e->at, AT(n.e, i).a))) : l.way;
            PUSH(mem, *out, (EditSeen){i, l.at, way, l.size, p.kind == FACES ? AT(e->f, i).n : p.kind == EDGES ? 2 : 1});
        }
    }
    mem_close(&own);
    return why;
}
static Xf standing(D3 at, D3 z) {
    if (dlen(z) < .5) z = d3(0., 0., 1.);
    const D3 up = fabs(z.c[2]) > .999 ? d3(0., 1., 0.) : d3(0., 0., 1.), x = dway(dcross(up, z)), y = dcross(z, x);
    Xf o;
    for (int k = 0; k < 3; k++) { o.m[k][0] = x.c[k]; o.m[k][1] = y.c[k]; o.m[k][2] = z.c[k]; o.m[k][3] = at.c[k]; }
    return o;
}
Why edit_places(Mem *mem, const EditMesh *e, const EditChoice *what, bool each, EditXfs *out) {
    Mem own;
    mem_open(&own);
    const EditNet n = edit_net(&own, e);
    EditPick p;
    Why why = edit_pick(mem, &own, e, &n, what, ANY_KIND, &p);
    if (!why) {
        const D3s normals = edit_normals(&own, e);
        Ids piece = {0};
        uint32_t many = 1;
        if (p.kind == FACES && each) { const EditPieces all = edit_pieces(&own, e, &n, &p.on, false); piece = all.of; many = (uint32_t)all.faces.n; }
        else { SIZED(&own, piece, p.on.n); uint32_t next = 0; for (size_t i = 0; i < p.on.n; i++) piece.p[i] = !p.on.p[i] ? NONE : each ? next++ : 0; if (each) many = next; }
        D3s at = {0}, way = {0};
        Reals much = {0};
        SIZED(&own, at, many); SIZED(&own, way, many); SIZED(&own, much, many);
        FILL(at, ((D3){{0., 0., 0.}})); FILL(way, ((D3){{0., 0., 0.}})); FILL(much, 0.);
        for (uint32_t i = 0; i < p.on.n; i++) {
            const uint32_t g = AT(piece, i);
            if (g == NONE) continue;
            const Look l = look(e, &n, &normals, p.kind, i);
            const double k = p.kind == POINTS ? 1. : l.size;
            AT(at, g) = dadd(AT(at, g), dmul(l.at, k));
            AT(way, g) = dadd(AT(way, g), dmul(l.way, k));
            AT(much, g) += k;
        }
        for (uint32_t g = 0; g < many; g++) PUSH(mem, *out, standing(dmul(AT(at, g), 1. / most(AT(much, g), 1e-300)), dway(AT(way, g))));
    }
    mem_close(&own);
    return why;
}
