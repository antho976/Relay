// Reads what is asked, and the files it names, and writes what came of it.
#include "drape/in.h"
#include "drape/ask.h"
#include "drape/taut.h"
#include "mats/mats.h"
#include "model/npz.h"

static const Json *said(const Json *ask, const char *key) { const Json *j = json_get(ask, key); return j && j->kind != JSON_NULL ? j : NULL; }
static const char *word_of(Mem *m, const Json *j) { Bytes b = {0}; bytes_put(m, &b, j->text, j->n); PUSH(m, b, 0); return memchr(j->text, 0, j->n) ? NULL : (const char *)b.p; }
static Why number_of(Mem *m, const Json *ask, const char *key, double *to) {
    const Json *j = said(ask, key);
    if (j && !json_f64(j, to)) return drape_why(m, "%s is a number", key);
    return NULL;
}
static Why yes_of(Mem *m, const Json *ask, const char *key, bool *to) {
    const Json *j = said(ask, key);
    if (j && j->kind != JSON_TRUE && j->kind != JSON_FALSE) return drape_why(m, "%s is true or false", key);
    if (j) *to = j->kind == JSON_TRUE;
    return NULL;
}
static Why path_said(Mem *m, const Json *ask, const char *key, const char **to) {
    const Json *j = said(ask, key);
    if (j && (j->kind != JSON_TEXT || !j->n || !(*to = word_of(m, j)))) return drape_why(m, "%s is a file: \"w/cloth.npz\"", key);
    return NULL;
}
/// How its files are to be read: a unit of theirs in metres, and whether an .npz has y up. A .glb always has.
typedef struct { double scale; bool y_up; } Units;
static Why units_of(Mem *m, const Json *ask, Units *u) {
    const Json *up = said(ask, "up");
    *u = (Units){.scale = 1.};
    Why why = number_of(m, ask, "scale", &u->scale);
    if (why) return why;
    if (!(u->scale > 1e-6 && u->scale < 1e6)) return "scale is how many metres one unit of the files is: 0.01 for centimetres";
    if (up && !json_is(up, "z") && !json_is(up, "y")) return "up is \"z\" or \"y\"";
    u->y_up = up && json_is(up, "y");
    return NULL;
}
LIST(DrapeBody, DrapeBodies);
static Why bodies_of(Mem *m, const Json *ask, const DrapeAsker *by, const Units *u, DrapeBodies *to) {
    const Json *on = said(ask, "on");
    const size_t n = !on ? 0 : on->kind == JSON_LIST ? on->n : 1;
    if (n > DRAPE_BODIES) return drape_why(m, "on has %zu files: %d at the most", n, DRAPE_BODIES);
    for (size_t i = 0; i < n; i++) {
        const Json *j = on->kind == JSON_LIST ? json_at(on, i) : on;
        const char *path = j->kind == JSON_TEXT && j->n ? word_of(m, j) : NULL;
        if (!path) return "on is the files it lies on: [\"w/body.glb\", \"w/bag.npz\"]";
        DrapeBody b = {.name = path};
        Bytes file = {0};
        Why why = by->read(by->of, m, path, &file);
        if (why) return why;
        if ((why = drape_body(m, file.p, file.n, path, u->y_up, u->scale, &b.mesh))) return drape_why(m, "%s: %s", path, why);
        PUSH(m, *to, b);
    }
    return NULL;
}

// ------------------------------------------------------------------ cloth

static void halfway(Mem *m, Reals *l, Edges mid) { if (l->n) for (size_t i = 0; i < mid.n; i++) PUSH(m, *l, (AT(*l, AT(mid, i).v[0]) + AT(*l, AT(mid, i).v[1])) / 2.); }
static void halfway3(Mem *m, D3s *l, Edges mid) { if (l->n) for (size_t i = 0; i < mid.n; i++) PUSH(m, *l, dmul(dadd(AT(*l, AT(mid, i).v[0]), AT(*l, AT(mid, i).v[1])), 0.5)); }
/// Its triangles in four, and all that was told by point told of the new ones too.
static void finer(Mem *m, DrapeCloth *c, DrapeMore *more) {
    Edges mid = {0};
    Ids of = {0};
    const size_t had = c->at.n, faces = c->tris.n;
    drape_finer(m, &c->at, &c->tris, &mid);
    halfway3(m, &c->rest, mid);
    halfway3(m, &c->way, mid);
    Reals *const BY[] = {&c->slack[0], &c->slack[1], &c->stiff, &c->weight, &c->press, &c->packed};
    for (size_t i = 0; i < sizeof BY / sizeof *BY; i++) halfway(m, BY[i], mid);
    if (c->pin.n) for (size_t i = 0; i < mid.n; i++) PUSH(m, c->pin, AT(c->pin, AT(mid, i).v[0]) && AT(c->pin, AT(mid, i).v[1]));
    // Two sides whose ends are sewn are sewn in their middles.
    if (c->seams.n) {
        Ids with = {0};
        Book sides = book_of(m, mid.n);
        SIZED(m, with, had);
        FILL(with, NOT_ONE);
        for (size_t i = 0; i < c->seams.n; i++) AT(with, AT(c->seams, i).v[0]) = AT(c->seams, i).v[1];
        for (size_t i = 0; i < mid.n; i++) *book_at(&sides, side_key(AT(mid, i).v[0], AT(mid, i).v[1])) = (uint32_t)(had + i);
        for (size_t i = 0; i < mid.n; i++) {
            const uint32_t a = AT(with, AT(mid, i).v[0]), b = AT(with, AT(mid, i).v[1]);
            if (a == NOT_ONE || b == NOT_ONE || a == b) continue;
            const uint32_t to = book_has(&sides, side_key(a, b));
            if (to != NOT_ONE && to != had + i) PUSH(m, c->seams, (Edge){{(uint32_t)(had + i), to}});
        }
    }
    APPEND(m, more->between, mid);
    for (size_t t = 0; t < faces; t++) for (int k = 0; k < 4; k++) PUSH(m, of, more->of.n ? AT(more->of, t) : (uint32_t)t);
    more->of = of;
}
static Why cloth_asked(Mem *mem, Mem *m, const Json *ask, const DrapeAsker *by, DrapeAnswer *out) {
    const char *path = NULL, *data = NULL;
    Units u;
    DrapeFile f = {0};
    DrapeCloth c = {0};
    DrapeBodies on = {0};
    DrapeSet set = drape_usual();
    double thick = 0., times = 0., points = (double)set.points;
    Bytes file = {0}, more_ = {0};
    Why why;
    if ((why = path_said(m, ask, "path", &path)) || (why = path_said(m, ask, "data", &data)) || (why = units_of(m, ask, &u))) return why;
    if (!path) return "path is the cloth: an .npz of v (n, 3), f (m, 3) and what else is by point, or a .glb";
    struct { const char *key; double *to; } const NUMBERS[] = {{"gap", &set.gap}, {"friction", &set.friction}, {"gravity", &set.gravity}, {"floor", &set.floor}, {"points", &points}, {"time", &set.time}, {"thick", &thick}, {"finer", &times}};
    for (size_t i = 0; i < sizeof NUMBERS / sizeof *NUMBERS; i++) if ((why = number_of(m, ask, NUMBERS[i].key, NUMBERS[i].to))) return why;
    if ((why = yes_of(m, ask, "rough", &set.rough))) return why;
    set.floored = said(ask, "floor") != NULL;
    if (!(points >= 100. && points <= 200000.)) return "points is how many of them are let fall, 100 to 200000: 24000 is usual, the rest go along";
    if (!(times >= 0. && times <= 3.) || times != floor(times)) return "finer is how often each triangle is cut in four: 0 to 3";
    if (!(thick >= 0. && thick < 1.)) return "thick is metres: 0.002 is thick linen, 0 leaves it a sheet";
    set.points = (size_t)points;
    const Json *fabric = said(ask, "fabric");
    if (fabric) {
        const char *name = fabric->kind == JSON_TEXT ? word_of(m, fabric) : NULL;
        const MatsFabric *is = name ? mats_fabric(m, (Text){name, strlen(name)}) : NULL;
        if (!is) {
            const char *all = "";
            for (int i = 0; i < MATS_FABRICS; i++) all = drape_why(m, "%s%s%s", all, i ? ", " : "", mats_fabrics[i].name);
            return drape_why(m, "fabric is one of: %s", all);
        }
        set.fabric = is->is;
    }
    if ((why = by->read(by->of, m, path, &file))) return why;
    if ((why = drape_read(m, file.p, file.n, u.y_up, u.scale, &f))) return drape_why(m, "%s: %s", path, why);
    if (!f.npz && (times > 0. || thick > 0.)) return "finer and thick make new points, and a .glb's lists are kept as they are: give it as an .npz for those";
    if (data) {
        if ((why = by->read(by->of, m, data, &more_))) return why;
        if (!import_is_npz(more_.p, more_.n)) return drape_why(m, "data=%s is no .npz: np.savez(path, pin=.., slack=..), by point", data);
        if ((why = drape_arrays(m, &f, more_.p, more_.n, &c))) return drape_why(m, "%s: %s", data, why);
    }
    if (f.npz && (why = drape_arrays(m, &f, file.p, file.n, &c))) return drape_why(m, "%s: %s", path, why);
    c.at = f.at;
    c.tris = f.tris;
    if ((why = bodies_of(m, ask, by, &u, &on))) return why;
    DrapeMore more = {0};
    const size_t given = f.at.n;
    for (int k = 0; k < (int)times; k++) {
        if (c.tris.n > DRAPE_MOST / 4) return drape_why(m, "finer=%.0f makes over %d triangles of it", times, DRAPE_MOST);
        finer(m, &c, &more);
    }
    set.go_on = by->go_on;
    set.of = by->of;
    DrapeEnd e;
    if ((why = drape_settle(m, &c, on.p, on.n, &set, by->threads, &e))) return why;
    if (thick > 0.) {
        const size_t n = e.at.n;
        const Ids was = more.of;
        D3 lo = d3(MOST, MOST, MOST), hi = d3(-MOST, -MOST, -MOST);
        for (size_t i = 0; i < c.at.n; i++) { lo = dleast(lo, AT(c.at, i)); hi = dmost(hi, AT(c.at, i)); }
        // Its inner side stays where it lay, so what it lies on does not come through.
        const Ids one = drape_one(m, c.at, dlen(dsub(hi, lo)) * 1e-6);
        Tris joined = {0};
        for (size_t t = 0; t < c.tris.n; t++) { Tri v = AT(c.tris, t); for (int k = 0; k < 3; k++) v.v[k] = AT(one, v.v[k]); PUSH(m, joined, v); }
        const D3s ways = drape_ways(m, e.at, joined);
        for (size_t i = 0; i < n; i++) AT(e.at, i) = dadd(AT(e.at, i), dmul(AT(ways, AT(one, i)), thick));
        more.of = (Ids){0};
        drape_thick(m, &e.at, &c.tris, thick, one, &more.of);
        if (was.n) for (size_t i = 0; i < more.of.n; i++) AT(more.of, i) = AT(was, AT(more.of, i));
        for (size_t i = 0; i < n; i++) { PUSH(m, more.between, (Edge){{(uint32_t)i, (uint32_t)i}}); PUSH(m, e.stretch, AT(e.stretch, i)); }
    }
    more.tris = c.tris;
    if ((why = drape_written(mem, &f, e.at, more.of.n ? &more : NULL, e.stretch, &out->file))) return drape_why(m, "%s: %s", path, why);
    out->given = given;
    out->points = e.at.n;
    out->solved = e.solved;
    out->seconds = e.seconds;
    out->stretched = e.stretched;
    for (size_t i = 0; i < e.faults.n; i++) {
        const DrapeFault *q = &AT(e.faults, i);
        PUSH(mem, out->wrong, ((DrapeWrong){drape_why(mem, "%s", q->what), q->point, {q->at.c[0], q->at.c[1], q->at.c[2]}}));
    }
    return NULL;
}
static const char *passed_on(Mem *mem, Mem *own, Why why) { if (why) why = drape_why(mem, "%s", why); mem_close(own); return why; }
const char *drape_asked(Mem *mem, const Json *ask, const DrapeAsker *by, DrapeAnswer *out) {
    Mem own;
    mem_open(&own);
    *out = (DrapeAnswer){0};
    return passed_on(mem, &own, cloth_asked(mem, &own, ask, by, out));
}

// ------------------------------------------------------------------ lines and rays

static Why three_of(const Json *j, V3 *to) {
    for (uint64_t k = 0; k < 3; k++) { double x; if (!j || j->kind != JSON_LIST || j->n != 3 || !json_f64(json_at(j, k), &x) || !(fabs(x) < 1e6)) return "no"; to->c[k] = (float)x; }
    return NULL;
}
static V3 raised(V3 p, const Units *u, double by) { return mul(u->y_up ? v3(p.c[0], -p.c[2], p.c[1]) : p, (float)by); }
static V3 lowered(V3 p, const Units *u, double by) { p = mul(p, (float)(1. / by)); return u->y_up ? v3(p.c[0], p.c[2], -p.c[1]) : p; }
static Why meshes_of(Mem *m, const Json *ask, const DrapeAsker *by, Units *u, const Mesh **to, size_t *n) {
    DrapeBodies on = {0};
    LIST(Mesh, Forms);
    Forms l = {0};
    Why why = units_of(m, ask, u);
    if (why || (why = bodies_of(m, ask, by, u, &on))) return why;
    if (!on.n) return "on is the files it lies on: [\"w/body.glb\", \"w/bag.npz\"]";
    for (size_t i = 0; i < on.n; i++) PUSH(m, l, AT(on, i).mesh);
    *to = l.p;
    *n = l.n;
    return NULL;
}
static Why line_asked(Mem *mem, Mem *m, const Json *ask, const DrapeAsker *by, DrapeLine *out) {
    Units u;
    const Mesh *on;
    size_t many;
    double wide_ = 0., gap = 0.001, step = 0.;
    bool closed = false;
    V3s through = {0};
    V3 way = v3(0.f, 0.f, 0.f);
    const Json *l = said(ask, "through"), *side = said(ask, "way");
    Why why;
    if ((why = number_of(m, ask, "wide", &wide_)) || (why = number_of(m, ask, "gap", &gap)) || (why = number_of(m, ask, "step", &step)) || (why = yes_of(m, ask, "closed", &closed))) return why;
    if (!l || l->kind != JSON_LIST) return "through is the places it passes in order: [[x, y, z], ..]; the first and the last hold it, those between say which way round";
    if (l->n > 1000) return "through has more than 1000 places";
    if (side && three_of(side, &way)) return "way is which side of the bodies it lies on: [x, y, z]";
    if ((why = meshes_of(m, ask, by, &u, &on, &many))) return why;
    for (size_t i = 0; i < l->n; i++) { V3 p; if (three_of(json_at(l, i), &p)) return drape_why(m, "place %zu of through is not [x, y, z]", i); PUSH(m, through, raised(p, &u, u.scale)); }
    way = raised(way, &u, 1.);
    DrapeTaut t;
    if ((why = drape_taut(m, on, many, through, side ? &way : NULL, closed, (float)wide_, (float)gap, (float)step, by->threads, &t))) return why;
    V3s at = {0}, ways = {0};
    for (size_t i = 0; i < t.at.n; i++) { PUSH(mem, at, lowered(AT(t.at, i), &u, u.scale)); PUSH(mem, ways, lowered(AT(t.out, i), &u, 1.)); }
    for (size_t i = 0; i < t.off.n; i++) { AT(t.off, i) /= (float)u.scale; AT(t.along, i) /= (float)u.scale; }
    if ((why = drape_listed(mem, (const char *const[]){"p", "n", "off", "along"}, (const void *const[]){at.p, ways.p, t.off.p, t.along.p}, (const size_t[]){3, 3, 1, 1}, "ffff", 4, at.n, &out->file))) return why;
    out->n = at.n;
    out->at = (const float *)at.p;
    out->out = (const float *)ways.p;
    const Floats off = COPY_OF(mem, t.off);
    out->off = off.p;
    out->long_ = t.long_ / (float)u.scale;
    return NULL;
}
const char *drape_line_asked(Mem *mem, const Json *ask, const DrapeAsker *by, DrapeLine *out) {
    Mem own;
    mem_open(&own);
    *out = (DrapeLine){0};
    return passed_on(mem, &own, line_asked(mem, &own, ask, by, out));
}
static Why rays_asked(Mem *mem, Mem *m, const Json *ask, const DrapeAsker *by, DrapeSeen *out) {
    static const char *const NEED[] = {"o", "d"};
    Units u;
    const Mesh *on;
    const char *path = NULL;
    size_t many;
    double far = 1e4;
    ImportArrays all = {0};
    Bytes file = {0};
    V3s from = {0}, way = {0};
    const ImportArray *of[2] = {NULL, NULL};
    Why why;
    if ((why = path_said(m, ask, "path", &path)) || (why = number_of(m, ask, "far", &far))) return why;
    if (!path) return "path is an .npz of o, where the rays begin (n, 3), and d, their ways (n, 3); without d the nearest place to each is looked for";
    if (!(far > 0. && far < 1e6)) return "far is how far they go, metres";
    if ((why = by->read(by->of, m, path, &file))) return why;
    if (!import_is_npz(file.p, file.n)) return drape_why(m, "%s is no .npz", path);
    if ((why = import_arrays(m, file.p, file.n, NEED, 2, &all))) return drape_why(m, "%s %s", path, why);
    for (size_t i = 0; i < all.n; i++) for (int k = 0; k < 2; k++) if (!strcmp(AT(all, i).name, NEED[k])) of[k] = &AT(all, i);
    if (!of[0]) return drape_why(m, "%s has no array o: where the rays begin, (n, 3)", path);
    for (int k = 0; k < 2; k++) if (of[k] && (of[k]->each != 3 || of[k]->deep != 1 || of[k]->rows != of[0]->rows)) return drape_why(m, "%s: %s is (%zu, %zu), and (%zu, 3) is wanted", path, NEED[k], of[k]->rows, of[k]->each * of[k]->deep, of[0]->rows);
    if (of[0]->rows > 20000000) return "20 million rays at a time";
    if ((why = meshes_of(m, ask, by, &u, &on, &many))) return why;
    for (size_t i = 0; i < of[0]->rows; i++) for (int k = 0; k < 2; k++) {
        if (!of[k]) continue;
        const V3 p = v3((float)import_at(of[k], i, 0, 0), (float)import_at(of[k], i, 0, 1), (float)import_at(of[k], i, 0, 2));
        if (k) PUSH(m, way, raised(p, &u, 1.)); else PUSH(m, from, raised(p, &u, u.scale));
    }
    const DrapeHit *h = drape_rays(m, on, many, from, way, (float)far, by->threads);
    Floats t = {0};
    V3s at = {0}, n = {0};
    LIST(int32_t, Wholes);
    Wholes body = {0}, face = {0};
    for (size_t i = 0; i < from.n; i++) {
        const bool is = h[i].body != UINT32_MAX;
        PUSH(m, t, h[i].far / (float)u.scale);
        PUSH(m, at, lowered(h[i].at, &u, u.scale));
        PUSH(m, n, lowered(h[i].way, &u, 1.));
        PUSH(m, body, is ? (int32_t)h[i].body : -1);
        PUSH(m, face, is ? (int32_t)h[i].face : -1);
        out->hit += is;
    }
    out->n = from.n;
    return drape_listed(mem, (const char *const[]){"t", "p", "n", "body", "face"}, (const void *const[]){t.p, at.p, n.p, body.p, face.p}, (const size_t[]){1, 3, 3, 1, 1}, "fffii", 5, t.n, &out->file);
}
const char *drape_rays_asked(Mem *mem, const Json *ask, const DrapeAsker *by, DrapeSeen *out) {
    Mem own;
    mem_open(&own);
    *out = (DrapeSeen){0};
    return passed_on(mem, &own, rays_asked(mem, &own, ask, by, out));
}
