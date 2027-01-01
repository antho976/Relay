// `match` before there is a model: points somebody named in the photographs give the cameras, kept as match keeps those it finds, and the places of the points,
// kept for solid.clay(seen="photo:<name>"). c/photo/solve does the sums; here is what is asked, what is said of it, and the picture.
#include "photo/in.h"
#include "photo/solve.h"
#include "review/match_in.h"
#include "view/view.h"

enum { READ = 1280, SHOTS = 12, POINTS = 60, SAID = 6 };
#define SAY(...) ask_say(m, __VA_ARGS__)
static const char RIGHT[] = "points is {\"beak tip\": {\"1\": [812, 455], \"3\": [640, 470], \"x\": 0}, \"ear_l\": {..}, \"ear_r\": {..}}: a name you give, where it is in each photograph (its name without folder and ending) in the file's pixels; "
    "x, y or z in metres where it is known (x=0 the middle plane, or y=0 for a thing that looks along x; z=0 the ground); ring: \"rim\" for points of one level circle; _l and _r are a mirrored pair, _l on ITS left";

typedef struct { const char *path, *name, *hash; const Json *says; AimHint hint; PlateOf plate; double wide, high; } Taken;
LIST(Taken, Shots1);
typedef struct { Shots1 shots; SolvePoints points; SolveShots how; SolveSeens seen; double size[3]; size_t mirror; } Asked;

// ---- what is asked
static bool parted(char c) { return c == ' ' || c == '_' || c == '-' || c == '.'; }
/// The name of its mirror image, or NULL for one that is on no side.
static const char *mirrored(Mem *m, const char *name) {
    static const char *const SIDES[][2] = {{"l", "r"}, {"left", "right"}, {"L", "R"}, {"Left", "Right"}};
    const size_t n = strlen(name);
    for (size_t from = 0; from < n; from++) {
        if (from && !parted(name[from - 1])) continue;
        size_t to = from;
        while (to < n && !parted(name[to])) to++;
        for (int i = 0; i < 4; i++) for (int k = 0; k < 2; k++) if (strlen(SIDES[i][k]) == to - from && !memcmp(name + from, SIDES[i][k], to - from)) return SAY("%.*s%s%s", (int)from, name, SIDES[i][1 - k], name + to);
    }
    return NULL;
}
static bool two_of(const Json *j, V2 *out) {
    double x, y;
    if (j->kind != JSON_LIST || j->n != 2 || !json_f64(json_at(j, 0), &x) || !json_f64(json_at(j, 1), &y) || !(fabs(x) < 1e6) || !(fabs(y) < 1e6)) return false;
    *out = (V2){{(float)x, (float)y}};
    return true;
}
/// Which photograph a key names; SIZE_MAX none, `all->n` more than one.
static size_t shot_of(Mem *m, const Shots1 *all, const char *key) {
    size_t is = SIZE_MAX;
    for (size_t i = 0; i < all->n; i++) {
        const Taken *s = &all->p[i];
        const char *file = strrchr(s->path, '/');
        if (!strcmp(key, s->path) || !strcmp(key, s->name)) return i;
        if (!strcmp(key, file ? file + 1 : s->path) || !strcmp(key, match_stem(m, s->path))) is = is == SIZE_MAX ? i : all->n;
    }
    return is;
}
static bool shots_asked(Mem *m, const char *root, const Json *req, unsigned threads, Asked *o, const char **why) {
    static const char *const KEYS[] = {"path", "photo", "turn", "tilt", "lens", "camera"};
    const Json *r = json_get(req, "reference");
    const size_t n = r->kind == JSON_LIST ? r->n : 1;
    PhotoNamed names[SHOTS];
    if (!n || n > SHOTS) { *why = SAY("reference is a photograph in the worktree, or a list of 1 to %d of them", SHOTS); return false; }
    for (size_t i = 0; i < n; i++) {
        const Json *j = r->kind == JSON_LIST ? json_at(r, i) : r, *p = j->kind == JSON_TEXT ? j : json_get(j, json_get(j, "path")->kind != JSON_NULL ? "path" : "photo"), *cam = json_get(j, "camera");
        if (p->kind != JSON_TEXT) { *why = "one of `reference` is a path, or {\"path\": \"refs/a.jpg\", \"turn\": 90}: turn is the side it shows, about: 0 the front, 90 its left, 180 the back, -90 its right; also tilt, lens"; return false; }
        Taken s = {.path = SAY("%.*s", (int)p->n, p->text), .says = j->kind == JSON_TEXT && n == 1 ? req : j};
        for (size_t k = 0; j->kind == JSON_OBJECT && k < j->n; k++) {
            bool is = false;
            for (size_t q = 0; q < sizeof KEYS / sizeof *KEYS; q++) is |= j->pairs[k].len == strlen(KEYS[q]) && !memcmp(j->pairs[k].key, KEYS[q], j->pairs[k].len);
            if (!is) { *why = SAY("%s: a photograph takes no `%.*s` beside points by name; it takes path, turn (the side it shows: 0 the front, 90 its left, 180 the back), tilt, lens", s.path, (int)j->pairs[k].len, j->pairs[k].key); return false; }
        }
        for (size_t k = 0; k < i; k++) if (!strcmp(o->shots.p[k].path, s.path)) { *why = SAY("%s is in `reference` twice", s.path); return false; }
        Bytes file = {0};
        PhotoKept was;
        bool is;
        if (!photo_hinted(m, s.path, s.says, &s.hint, why) || !folder_read(m, root, s.path, &file, why)) return false;
        if (!snap_read(m, file.p, file.n, READ, threads, &s.plate, why)) { *why = SAY("%s: %s", s.path, *why); return false; }
        s.hash = match_hash(m, &file);
        SPOT(names, i) = (PhotoNamed){s.path, s.hash, ""};
        if (!(s.name = photo_name(m, root, names, i, cam->kind == JSON_TEXT && cam->n && !json_is(cam, "new") ? SAY("%.*s", (int)cam->n, cam->text) : NULL, &was, &is, why))) return false;
        SPOT(names, i).name = s.name;
        s.wide = (double)roundf((float)s.plate.w * s.plate.by);
        s.high = (double)roundf((float)s.plate.h * s.plate.by);
        PUSH(m, o->shots, s);
        PUSH(m, o->how, ((SolveShot){.wide = s.wide, .high = s.high, .sharp = .0025 * most(s.wide, s.high), .turned = s.hint.turn.is, .tilted = s.hint.tilt.is, .lensed = s.hint.lens.is, .turn = (double)s.hint.turn.x, .tilt = within((double)s.hint.tilt.x, -89., 89.), .lens = within((double)s.hint.lens.x, 8., 2000.)}));
    }
    return true;
}
static bool points_asked(Mem *m, const Json *req, Asked *o, const char **why) {
    static const char *const AXES[3] = {"x", "y", "z"};
    const Json *l = json_get(req, "points");
    CutNotes rings = {0};
    V2s at = {0};
    if (!l->n) { *why = RIGHT; return false; }
    if (l->n > POINTS) { *why = SAY("%zu points: %d at most, and 6 to 12 do", l->n, POINTS); return false; }
    for (size_t i = 0; i < l->n; i++) {
        const JsonPair *one = &l->pairs[i];
        SolvePoint p = {.name = SAY("%.*s", (int)one->len, one->key), .pair = -1, .ring = -1};
        V2 seen;
        size_t many = 0;
        for (size_t k = 0; k < i; k++) if (!strcmp(o->points.p[k].name, p.name)) { *why = SAY("points has \"%s\" twice", p.name); return false; }
        if (o->shots.n == 1 && two_of(&one->is, &seen)) { PUSH(m, o->seen, ((SolveSeen){.point = i})); PUSH(m, at, seen); PUSH(m, o->points, p); continue; }
        if (one->is.kind != JSON_OBJECT) { *why = SAY("point \"%s\": %s", p.name, RIGHT); return false; }
        for (size_t k = 0; k < one->is.n; k++) {
            const JsonPair *q = &one->is.pairs[k];
            const char *key = SAY("%.*s", (int)q->len, q->key);
            bool axis = false;
            double x;
            for (int a = 0; a < 3; a++) if (!strcmp(key, AXES[a])) {
                axis = true;
                if (!json_f64(&q->is, &x) || !(fabs(x) <= 1e4)) { *why = SAY("point \"%s\": %s is where it lies in metres, a number", p.name, key); return false; }
                p.has[a] = true;
                p.known[a] = x;
            }
            if (axis) continue;
            if (!strcmp(key, "ring")) {
                if (q->is.kind != JSON_TEXT) { *why = SAY("point \"%s\": ring is a name that all points of one level circle have, such as \"rim\"", p.name); return false; }
                const char *ring = SAY("%.*s", (int)q->is.n, q->is.text);
                size_t r = 0;
                while (r < rings.n && strcmp(rings.p[r], ring)) r++;
                if (r == rings.n) PUSH(m, rings, ring);
                p.ring = (int)r;
                continue;
            }
            const size_t s = shot_of(m, &o->shots, key);
            if (s >= o->shots.n) {
                const char *all = "";
                for (size_t c = 0; c < o->shots.n; c++) all = SAY("%s%s%s", all, c ? ", " : "", o->shots.p[c].name);
                *why = SAY("point \"%s\": \"%s\" is %s; there are %s, and x, y, z, ring", p.name, key, s == SIZE_MAX ? "no photograph of `reference`" : "more than one of them: write its folder too", all);
                return false;
            }
            if (!two_of(&q->is, &seen)) { *why = SAY("point \"%s\" in %s is a place in the file's pixels, [x, y]", p.name, key); return false; }
            for (size_t c = 0; c < o->seen.n; c++) if (o->seen.p[c].point == i && o->seen.p[c].shot == s) { *why = SAY("point \"%s\" is in %s twice", p.name, key); return false; }
            PUSH(m, o->seen, ((SolveSeen){.shot = s, .point = i}));
            PUSH(m, at, seen);
            many++;
        }
        if (!many) { *why = SAY("point \"%s\" is in no photograph: %s", p.name, RIGHT); return false; }
        PUSH(m, o->points, p);
    }
    // Middle points at y = 0 and none at x = 0: a thing that looks along x.
    bool on[2] = {false, false};
    for (size_t i = 0; i < o->points.n; i++) for (int k = 0; k < 2; k++) on[k] |= o->points.p[i].has[k] && o->points.p[i].known[k] == 0.;
    o->mirror = on[1] && !on[0];
    const bool shares = subject_shares(&at);
    for (size_t i = 0; i < o->seen.n; i++) {
        SolveSeen *s = &o->seen.p[i];
        const Taken *shot = &AT(o->shots, s->shot);
        s->at[0] = (double)at.p[i].c[0] * (shares ? shot->wide : 1.);
        s->at[1] = (double)at.p[i].c[1] * (shares ? shot->high : 1.);
        if (!(s->at[0] >= 0. && s->at[1] >= 0. && s->at[0] <= shot->wide && s->at[1] <= shot->high)) { *why = SAY("point \"%s\" is not on %s, which is %.0f x %.0f pixels", o->points.p[s->point].name, shot->path, shot->wide, shot->high); return false; }
    }
    for (size_t i = 0; i < o->points.n; i++) {
        const char *other = mirrored(m, o->points.p[i].name);
        for (size_t k = 0; other && k < o->points.n; k++) if (k != i && !strcmp(o->points.p[k].name, other)) o->points.p[i].pair = (int)k;
    }
    // A pair is one from both ends.
    for (size_t i = 0; i < o->points.n; i++) { const int k = o->points.p[i].pair; if (k >= 0 && AT(o->points, k).pair != (int)i) o->points.p[i].pair = -1; }
    for (size_t s = 0; s < o->shots.n; s++) {
        size_t many = 0;
        for (size_t i = 0; i < o->seen.n; i++) many += o->seen.p[i].shot == s;
        const size_t need = o->shots.n > 1 ? 3 : 4;
        if (many < need) { *why = SAY("%s has %zu of the points: a camera needs %zu, and is surer with 6 to 10, far from each other and at different depths", o->shots.p[s].path, many, need); return false; }
    }
    return true;
}
static bool size_asked(const Json *req, Asked *o, const char **why) {
    static const char *const OF[3] = {"width", "length", "height"};
    static const char SIZES[] = "size is metres from the one end of the points to the other: {\"height\": .26}, or width (x), length (y, front to back); a number alone is the height";
    const Json *j = json_get(req, "size");
    double x;
    if (j->kind == JSON_NULL) return true;
    const bool one = json_f64(j, &x);
    if (!one && (j->kind != JSON_OBJECT || !j->n)) { *why = SIZES; return false; }
    for (size_t i = 0; i < (one ? 1 : j->n); i++) {
        int k = one ? 2 : -1;
        for (int a = 0; a < 3 && !one; a++) if (j->pairs[i].len == strlen(OF[a]) && !memcmp(j->pairs[i].key, OF[a], j->pairs[i].len)) k = a;
        if (k < 0 || (!one && !json_f64(&j->pairs[i].is, &x)) || !(x > 1e-4 && x < 1e4)) { *why = SIZES; return false; }
        o->size[k] = x;
    }
    return true;
}

// ---- what is kept
static PhotoKept kept_of(const Taken *s, const SolveCam *c, const Solved *is) {
    D3 lo = is->places.p[0].at, hi = lo;
    for (size_t i = 0; i < is->places.n; i++) for (int k = 0; k < 3; k++) { lo.c[k] = least(lo.c[k], is->places.p[i].at.c[k]); hi.c[k] = most(hi.c[k], is->places.p[i].at.c[k]); }
    const D3 mid = dmul(dadd(lo, hi), .5);
    const double reach = most(dlen(dsub(hi, lo)) / 2., 1e-5);
    PhotoCam q = {.aim = {.turn = (float)c->turn, .tilt = (float)c->tilt, .roll = (float)c->roll}, .mid = v3((float)mid.c[0], (float)mid.c[1], (float)mid.c[2]), .reach = (float)reach};
    const AimShape flat = {.mid = v3(0.f, 0.f, 0.f), .reach = 1.f};
    const Eye e = aim_eye(&(AimCam){.turn = q.aim.turn, .tilt = q.aim.tilt, .roll = q.aim.roll, .deep = 1.f, .size = 1.f}, &flat, 1.f);
    const double away = most(c->away - ddot(mid, wide(e.back)), reach * .05);
    q.aim.deep = (float)(reach / away);
    q.aim.size = (float)(c->f / away);
    q.aim.at[0] = (float)(c->at[0] - ddot(mid, wide(e.right)));
    q.aim.at[1] = (float)(c->at[1] - ddot(mid, wide(e.up)));
    const AimShape shape = photo_shape(&q);
    const float across = (float)(s->wide / s->high);
    return (PhotoKept){.name = s->name, .photo = s->path, .hash = s->hash, .cam = q, .eye = aim_eye(&q.aim, &shape, across), .wide = across, .said = true, .held = true};
}
static Doc *numbers(Mem *m, const double *x, size_t n, double by) { Doc *l = stuff_doc_list(m); for (size_t i = 0; i < n; i++) stuff_doc_add(m, l, stuff_doc_real(m, round(x[i] * by) / by + 0.)); return l; }
static Doc *of_v3(Mem *m, V3 v, double by) { const D3 d = wide(v); return numbers(m, d.c, 3, by); }
/// `f` in pixels, `c` the middle of the picture, `away` how far the plane through the thing's middle is.
static bool put(Mem *m, const char *root, const Asked *a, const Solved *is, const PhotoKept *k, const char **why) {
    Json all;
    bool there;
    int held;
    if (!folder_hold(m, root, PHOTO_POINTS, &held, why)) return false;
    bool ok = folder_json(m, root, PHOTO_POINTS, false, &all, &there, why);
    if (ok) {
        Doc *d = there ? stuff_doc(m, &all) : stuff_doc_object(m);
        for (size_t i = 0; i < a->shots.n; i++) {
            const Taken *s = &a->shots.p[i];
            const Eye *e = &k[i].eye;
            Doc *o = stuff_doc_object(m), *points = stuff_doc_object(m);
            const double mid[2] = {s->wide / 2., s->high / 2.};
            stuff_doc_set(m, o, "photo", stuff_doc_text(m, s->path));
            stuff_doc_set(m, o, "from", of_v3(m, e->at, 1e6));
            stuff_doc_set(m, o, "right", of_v3(m, e->right, 1e7));
            stuff_doc_set(m, o, "up", of_v3(m, e->up, 1e7));
            stuff_doc_set(m, o, "back", of_v3(m, e->back, 1e7));
            stuff_doc_set(m, o, "f", stuff_doc_real(m, round(is->cams.p[i].f * s->high * 100.) / 100.));
            stuff_doc_set(m, o, "c", numbers(m, mid, 2, 10.));
            stuff_doc_set(m, o, "away", stuff_doc_real(m, round((double)(k[i].cam.reach / k[i].cam.aim.deep) * 1e6) / 1e6));
            stuff_doc_set(m, o, "mid", stuff_doc_text(m, a->mirror ? "y" : "x"));
            for (size_t p = 0; p < a->points.n; p++) stuff_doc_set(m, points, a->points.p[p].name, numbers(m, is->places.p[p].at.c, 3, 1e6));
            stuff_doc_set(m, o, "points", points);
            // Where each was named, in this photograph's pixels: solid.form(seen=) reads it.
            Doc *seen = stuff_doc_object(m);
            for (size_t p = 0; p < a->seen.n; p++) if (a->seen.p[p].shot == i) stuff_doc_set(m, seen, a->points.p[a->seen.p[p].point].name, numbers(m, a->seen.p[p].at, 2, 100.));
            stuff_doc_set(m, o, "seen", seen);
            stuff_doc_set(m, d, s->name, o);
        }
        const Bytes t = folder_text(m, d);
        ok = folder_write(m, root, PHOTO_POINTS, t.p, t.n, why);
    }
    folder_let(held);
    for (size_t i = 0; ok && i < a->shots.n; i++) ok = photo_put(m, root, &k[i], place(a->shots.p[i].high), why);
    return ok;
}

// ---- the picture
static void line(SeePaper *p, double x0, double y0, double x1, double y1, Rgba c) {
    const int n = 1 + (int)within(hypot(x1 - x0, y1 - y0), 0., 4000.);
    for (int i = 0; i <= n; i++) { const double t = (double)i / n; see_dot(p, whole(round(x0 + (x1 - x0) * t)), whole(round(y0 + (y1 - y0) * t)), c); }
}
static SeePaper drawn(Mem *m, const Asked *a, const Solved *is) {
    enum { HEAD = 9, WIDEST = 1500, GAP = 6 };
    const Rgba pale = {{230, 232, 236, 255}}, read = {{255, 225, 60, 255}}, found = {{70, 225, 255, 255}}, bad = {{255, 70, 60, 255}};
    const size_t n = a->shots.n, side = n < 2 ? 760 : n < 4 ? 600 : 420;
    typedef struct { double box[4]; size_t w, h, x, y; } Part;
    Part *part = mem_grow(m, NULL, &(size_t){0}, n, sizeof *part);
    size_t w = 1, h = 1, x = 0, y = 0, high = 0;
    double (*on)[2] = mem_grow(m, NULL, &(size_t){0}, n * a->points.n, sizeof *on);
    for (size_t i = 0; i < n; i++) {
        const Taken *s = &a->shots.p[i];
        double lo[2] = {s->wide, s->high}, hi[2] = {0., 0.};
        for (size_t p = 0; p < a->points.n; p++) {
            double *q = on[i * a->points.n + p];
            solve_on(&is->cams.p[i], &a->how.p[i], is->places.p[p].at, q);
            const double end[2] = {s->wide, s->high};
            for (int k = 0; k < 2; k++) { lo[k] = least(lo[k], within(q[k], 0., end[k])); hi[k] = most(hi[k], within(q[k], 0., end[k])); }
        }
        for (size_t k = 0; k < a->seen.n; k++) if (a->seen.p[k].shot == i) for (int c = 0; c < 2; c++) { lo[c] = least(lo[c], a->seen.p[k].at[c]); hi[c] = most(hi[c], a->seen.p[k].at[c]); }
        const double edge = .12 * most(hi[0] - lo[0], hi[1] - lo[1]) + 8.;
        Part *q = &part[i];
        *q = (Part){.box = {most(lo[0] - edge, 0.), most(lo[1] - edge, 0.), least(hi[0] + edge, s->wide), least(hi[1] + edge, s->high)}};
        const double by = (double)side / most(q->box[2] - q->box[0], q->box[3] - q->box[1]);
        q->w = place(within(round((q->box[2] - q->box[0]) * by), 8., (double)side));
        q->h = place(within(round((q->box[3] - q->box[1]) * by), 8., (double)side));
        if (x && x + q->w > WIDEST) { x = 0; y += high + 2; high = 0; }
        q->x = x; q->y = y;
        x += q->w;
        high = q->h + HEAD > high ? q->h + HEAD : high;
        w = x > w ? x : w;
        h = y + high > h ? y + high : h;
        x += GAP;
    }
    SeePaper p = see_paper(m, w, h);
    for (size_t i = 0; i < n; i++) {
        const Part *q = &part[i];
        const PlateOf *plate = &a->shots.p[i].plate;
        const double kx = (q->box[2] - q->box[0]) / (double)q->w, ky = (q->box[3] - q->box[1]) / (double)q->h, by = 1. / (double)plate->by;
        const size_t many = place(within(ceil(kx * by), 1., 8.));
        for (size_t v = 0; v < q->h; v++) for (size_t u = 0; u < q->w; u++) {
            uint32_t sum[3] = {0, 0, 0};
            for (size_t k = 0; k < many * many; k++) {
                const size_t sx = place((q->box[0] + ((double)u + ((double)(k % many) + .5) / (double)many) * kx) * by), sy = place((q->box[1] + ((double)v + ((double)(k / many) + .5) / (double)many) * ky) * by);
                const Rgba c = AT(plate->px, (sy < plate->h ? sy : plate->h - 1) * plate->w + (sx < plate->w ? sx : plate->w - 1));
                for (int e = 0; e < 3; e++) sum[e] += c.c[e];
            }
            Rgba c = {{0, 0, 0, 255}};
            for (int e = 0; e < 3; e++) c.c[e] = (uint8_t)(sum[e] / (uint32_t)(many * many));
            see_dot(&p, (int64_t)(q->x + u), (int64_t)(q->y + HEAD + v), c);
        }
        see_say(&p, SAY("PHOTO %s", a->shots.p[i].name), (int64_t)q->x + 1, (int64_t)q->y + 1, 1, pale);
        #define ON(v) (double)q->x + ((v)[0] - q->box[0]) / kx, (double)(q->y + HEAD) + ((v)[1] - q->box[1]) / ky
        for (size_t k = 0; k < a->points.n; k++) {
            const double *f = on[i * a->points.n + k], at[2] = {ON(f)};
            const SolveSeen *s = NULL;
            bool odd = false;
            for (size_t c = 0; c < a->seen.n; c++) if (a->seen.p[c].shot == i && a->seen.p[c].point == k) { s = &a->seen.p[c]; for (size_t d = 0; d < is->odd.n; d++) odd |= is->odd.p[d].seen == c; }
            // On the picture at all?
            if (f[0] >= q->box[0] && f[1] >= q->box[1] && f[0] <= q->box[2] && f[1] <= q->box[3]) for (int c = 0; c < 28; c++) { const double t = c * .2243995; see_dot(&p, whole(round(at[0] + 5. * cos(t))), whole(round(at[1] + 5. * sin(t))), found); }
            else if (!s) continue;
            double to[2] = {at[0], at[1]};
            if (s) {
                const double r[2] = {ON(s->at)};
                const Rgba c = odd ? bad : read;
                line(&p, r[0] - 4., r[1], r[0] + 4., r[1], c);
                line(&p, r[0], r[1] - 4., r[0], r[1] + 4., c);
                if (hypot(r[0] - at[0], r[1] - at[1]) > 6.) line(&p, r[0], r[1], at[0], at[1], c);
                to[0] = r[0]; to[1] = r[1];
            }
            const char *name = SAY("%.18s", a->points.p[k].name);
            const int64_t long_ = 6 * (int64_t)strlen(name), right = (int64_t)(q->x + q->w);
            const int64_t tx = whole(to[0]) + 8 + long_ > right ? whole(to[0]) - 8 - long_ : whole(to[0]) + 8;
            see_say(&p, name, tx < (int64_t)q->x ? (int64_t)q->x : tx, whole(to[1]) - 3, 1, odd ? bad : s ? read : found);
        }
        #undef ON
    }
    return p;
}

// ---- what is said
/// A length as one says it of a thing so large.
static const char *long_(Mem *m, double x, double side) { return side < 3. ? SAY("%.*f mm", side < .6, x * 1e3) : side < 60. ? SAY("%.0f cm", x * 100.) : SAY("%.1f m", x); }
static void add_all(Mem *m, Doc *d, const char *key, const CutNotes *n) { if (!n->n) return; Doc *l = stuff_doc_list(m); for (size_t i = 0; i < n->n; i++) stuff_doc_add(m, l, stuff_doc_text(m, n->p[i])); stuff_doc_set(m, d, key, l); }
static const char *seen_in(Mem *m, const Asked *a, const Solved *is, size_t point, size_t *many) {
    const char *o = "";
    *many = 0;
    for (size_t i = 0; i < a->seen.n; i++) {
        bool out = a->seen.p[i].point != point;
        for (size_t k = 0; k < is->odd.n; k++) out |= is->odd.p[k].seen == i;
        if (!out) o = SAY("%s%s%s", o, (*many)++ ? ", " : "", a->shots.p[a->seen.p[i].shot].name);
    }
    return o;
}
/// Whether the points named reach as far as the thing does in a photograph, up and down.
static void ends(Mem *m, const Asked *a, const Solved *is, unsigned threads, CutNotes *unsure) {
    size_t lo = 0, hi = 0;
    for (size_t i = 0; i < is->places.n; i++) { if (is->places.p[i].at.c[2] < is->places.p[lo].at.c[2]) lo = i; if (is->places.p[i].at.c[2] > is->places.p[hi].at.c[2]) hi = i; }
    double over[2] = {0., 0.};
    size_t in[2] = {0, 0};
    for (size_t s = 0; s < a->shots.n; s++) {
        Mem own;
        CutOf cut;
        const char *why;
        mem_open(&own);
        const Json none = {0};
        if (fabs(is->cams.p[s].tilt) < 25. && subject_of(&own, &a->shots.p[s].plate, &none, NULL, 0, threads, &cut, &why) && cut.sure > .5f && !cut.runs[1] && !cut.runs[3]) {
            size_t b[4];
            double top[2], end[2];
            subject_bounds(&cut, b);
            solve_on(&is->cams.p[s], &a->how.p[s], is->places.p[hi].at, top);
            solve_on(&is->cams.p[s], &a->how.p[s], is->places.p[lo].at, end);
            const double by = (double)a->shots.p[s].plate.by, high = most(end[1] - top[1], 1.);
            // What is as low but nearer the lens lies lower in the picture, a tail before the feet, and what is as high but farther off higher: that is no other end.
            const double tall = is->places.p[hi].at.c[2] - is->places.p[lo].at.c[2], deep = (double)(b[2] - b[0]) * by * tall / high, turn = is->cams.p[s].turn * 3.141592653589793 / 180.;
            for (int k = 0; k < 4; k++) {
                D3 q = is->places.p[k < 2 ? hi : lo].at;
                double on[2];
                q.c[0] += (k % 2 ? 1. : -1.) * deep * sin(turn); q.c[1] -= (k % 2 ? 1. : -1.) * deep * cos(turn);
                solve_on(&is->cams.p[s], &a->how.p[s], q, on);
                if (k < 2) top[1] = least(top[1], on[1]); else end[1] = most(end[1], on[1]);
            }
            const double up = (top[1] - (double)b[1] * by) / high, down = ((double)b[3] * by - end[1]) / high;
            if (up > over[0]) { over[0] = up; in[0] = s; }
            if (down > over[1]) { over[1] = down; in[1] = s; }
        }
        mem_close(&own);
    }
    for (int k = 0; k < 2; k++) if (over[k] > .03 && over[k] < 1.5) PUSH(m, *unsure, SAY("height is from %s to %s, the lowest and the highest you named, but in %s the thing goes on %.0f%% %s: name the %s", a->points.p[lo].name, a->points.p[hi].name, a->shots.p[in[k]].name, over[k] * 100., k ? "below" : "above", k ? "place lowest there" : "place highest there"));
}
/// The outline of the thing in a photograph, in the file's own pixels, row by row: "700: 315-500 640-900". A limb's middle and its thickness are read off it.
static const char *rows(Mem *m, const Taken *s, unsigned threads, CutNotes *unsure) {
    enum { ROWS = 24, RUNS = 5 };
    const Json none = {0};
    const char *why = "", *o = "";
    const double by = (double)s->plate.by;
    CutOf cut;
    if (!subject_of(m, &s->plate, &none, NULL, 0, threads, &cut, &why)) { PUSH(m, *unsure, SAY("%s: no outline, %s", s->name, why)); return NULL; }
    if (cut.sure < .5f) PUSH(m, *unsure, SAY("%s: the thing is not clearly told from what is behind it, so its outline may be wrong", s->name));
    size_t b[4];
    subject_bounds(&cut, b);
    for (size_t r = 0; r < ROWS && b[3] > b[1]; r++) {
        // The first and the last a little within, so that a tip is there.
        const size_t y = b[1] + place(((double)r + .1) / ((double)ROWS - .8) * (double)(b[3] - b[1]));
        const char *row = "";
        size_t many = 0;
        for (size_t x = 0; y < cut.h && x < cut.w; x++) {
            if (!AT(cut.mask, y * cut.w + x)) continue;
            const size_t from = x;
            while (x < cut.w && AT(cut.mask, y * cut.w + x)) x++;
            if (x - from >= 3 && many++ < RUNS) row = SAY("%s %.0f-%.0f", row, (double)from * by, (double)x * by);
        }
        if (many) o = SAY("%s%s%.0f:%s", o, *o ? "; " : "", ((double)y + .5) * by, row);
    }
    return o;
}
/// What to ask once there is a model: with as many of the photographs by name as a short line holds. One whose camera was given a name is asked for by it.
static const char *then(Mem *m, const Asked *a) {
    enum { SHORT = 159 };
    const char *all = "", *best = NULL;
    for (size_t i = 0; i <= a->shots.n; i++) {
        const char *o = SAY("match out.glb reference=[%s%s]: lays its outline over these photos by these cameras and says in mm what to move", all, i == a->shots.n ? "" : i ? ", .." : "..");
        if (strlen(o) <= SHORT) best = o;
        if (i == a->shots.n) break;
        const Taken *s = &a->shots.p[i];
        const Json *cam = json_get(s->says, "camera");
        all = SAY(cam->kind == JSON_TEXT && cam->n && !json_is(cam, "new") ? "%s%s{\"path\": \"%s\", \"camera\": \"%s\"}" : "%s%s\"%s\"", all, i ? ", " : "", s->path, s->name);
    }
    return best;
}
Doc *photo_points(Mem *m, const char *root, const Json *req, unsigned threads) {
    static const char *const NOT[] = {"near", "across", "box", "polygon", "mask", "against", "asset", "camera"};
    Asked a = {0};
    Solved is;
    const char *why = "";
    const Json *cam = json_get(req, "camera");
    for (size_t i = 0; i < sizeof NOT / sizeof *NOT; i++) if (json_get(req, NOT[i])->kind != JSON_NULL && !(cam->kind == JSON_TEXT && !strcmp(NOT[i], "camera"))) return folder_fail(m, SAY("%s does not go with points by name: there is no model yet", NOT[i]));
    const Json *l = json_get(req, "lens");
    const bool one = json_is(l, "one");
    if (l->kind == JSON_TEXT && !one) return folder_fail(m, "lens is millimetres on 36, or \"one\": all photographs by one camera at one zoom");
    const Json *r = json_get(req, "reference");
    if (r->kind != JSON_TEXT && !(r->kind == JSON_LIST && r->n == 1 && json_at(r, 0)->kind == JSON_TEXT)) for (int i = 0; i < (one ? 2 : 3); i++) if (json_get(req, ((const char *const[]){"turn", "tilt", "lens"})[i])->kind != JSON_NULL) return folder_fail(m, "turn, tilt and lens are of one photograph: put them in its {\"path\": .., \"turn\": ..}");
    if (!shots_asked(m, root, req, threads, &a, &why) || !points_asked(m, req, &a, &why) || !size_asked(req, &a, &why)) return folder_fail(m, why);
    const SolveAsk ask = {.points = &a.points, .shots = &a.how, .seen = a.seen.p, .n = a.seen.n, .size = {a.size[0], a.size[1], a.size[2]}, .mirror = a.mirror, .one = one};
    if (!solve_shots(m, &ask, &is, &why)) return folder_fail(m, why);
    PhotoKept *kept = mem_grow(m, NULL, &(size_t){0}, a.shots.n, sizeof *kept);
    for (size_t i = 0; i < a.shots.n; i++) {
        kept[i] = kept_of(&a.shots.p[i], &is.cams.p[i], &is);
        const PhotoKept *k = &kept[i];
        bool ok = isfinite(k->cam.aim.deep) && k->cam.aim.deep > 0.f && isfinite(k->cam.aim.size) && k->cam.aim.size > 0.f && isfinite(k->cam.reach);
        for (int q = 0; q < 3; q++) ok = ok && isfinite(k->eye.at.c[q]) && isfinite(k->cam.mid.c[q]);
        if (!ok) return folder_fail(m, "no camera fits these points: look at their places again");
    }
    if (!put(m, root, &a, &is, kept, &why)) return folder_fail(m, why);

    D3 lo = is.places.p[0].at, hi = lo;
    for (size_t i = 0; i < is.places.n; i++) for (int k = 0; k < 3; k++) { lo.c[k] = least(lo.c[k], is.places.p[i].at.c[k]); hi.c[k] = most(hi.c[k], is.places.p[i].at.c[k]); }
    const double side = most(most(hi.c[0] - lo.c[0], hi.c[1] - lo.c[1]), most(hi.c[2] - lo.c[2], 1e-6));
    Doc *said = stuff_doc_object(m), *photos = stuff_doc_list(m), *points = stuff_doc_object(m);
    CutNotes again = {0}, unsure = {0};
    if (is.turned != SIZE_MAX) PUSH(m, unsure, SAY("%s: turn %.0f does not fit the other photographs, %.0f does and is taken (90 is its left side, -90 its right)", a.shots.p[is.turned].name, (double)a.shots.p[is.turned].hint.turn.x, is.turn));
    if (is.swapped != SIZE_MAX) PUSH(m, unsure, SAY("%s: _l and _r look exchanged in it, and are taken the other way round: _l is ITS left, on your right from the front", a.shots.p[is.swapped].name));
    for (size_t i = 0; i < is.odd.n; i++) {
        const SolveOdd *o = &is.odd.p[i];
        const SolveSeen *s = &a.seen.p[o->seen];
        PUSH(m, again, SAY("%s in %s: read at [%.0f, %.0f], by the rest it is at [%.0f, %.0f], %.0f px off, and is left out%s", a.points.p[s->point].name, a.shots.p[s->shot].name, s->at[0], s->at[1], o->by[0], o->by[1], o->off,
            o->twin != SIZE_MAX ? SAY(". Or it is wrong in %s", a.shots.p[o->twin].name) : ""));
    }
    for (size_t i = 0; i < a.shots.n; i++) {
        const SolveCam *c = &is.cams.p[i];
        const Taken *s = &a.shots.p[i];
        const PhotoCam *q = &kept[i].cam;
        const AimShape shape = photo_shape(q);
        const double lens = (double)aim_lens(&q->aim, &shape, kept[i].wide);
        Doc *o = stuff_doc_object(m);
        stuff_doc_set(m, o, "camera", stuff_doc_text(m, s->name));
        stuff_doc_set(m, o, "turn", stuff_doc_real(m, round((double)aim_wrap((float)c->turn) * 10.) / 10. + 0.));
        stuff_doc_set(m, o, "tilt", stuff_doc_real(m, round(c->tilt * 10.) / 10. + 0.));
        stuff_doc_set(m, o, "roll", stuff_doc_real(m, round(c->roll * 10.) / 10. + 0.));
        stuff_doc_set(m, o, "lens", stuff_doc_real(m, round(lens)));
        stuff_doc_set(m, o, "away", stuff_doc_real(m, round((double)(q->reach / q->aim.deep) * 1e3) / 1e3));
        stuff_doc_set(m, o, "sure", stuff_doc_text(m, SAY("turn +-%.0f, tilt +-%.0f, lens +-%.0f%%", ceil(least(c->sure[0], 180.)), ceil(least(c->sure[1], 90.)), round(least(c->sure[2], 1.) * 100.))));
        stuff_doc_set(m, o, "off_px", stuff_doc_real(m, round(is.mean.p[i] * 10.) / 10.));
        stuff_doc_set(m, o, "pixel_mm", stuff_doc_real(m, round((double)(q->reach / q->aim.deep) / (c->f * s->high) * 1e6) / 1e3));
        stuff_doc_add(m, photos, o);
    }
    for (size_t i = 0; i < a.points.n; i++) stuff_doc_set(m, points, a.points.p[i].name, numbers(m, is.places.p[i].at.c, 3, side < .6 ? 1e4 : side < 30. ? 1e3 : 1e2));
    // The worst of those that stayed in.
    const char *worst = "";
    Flags done = {0};
    SIZED(m, done, a.seen.n);
    FILL(done, 0);
    for (size_t i = 0; i < is.odd.n; i++) AT(done, is.odd.p[i].seen) = 1;
    for (int n = 0; n < 3; n++) {
        size_t top = SIZE_MAX;
        for (size_t i = 0; i < a.seen.n; i++) if (!done.p[i] && (top == SIZE_MAX || is.off.p[i] > is.off.p[top])) top = i;
        if (top == SIZE_MAX) break;
        done.p[top] = 1;
        worst = SAY("%s%s%s in %s %.1f", worst, n ? ", " : "", a.points.p[a.seen.p[top].point].name, a.shots.p[a.seen.p[top].shot].name, is.off.p[top]);
    }
    if (a.shots.n == 1) PUSH(m, unsure, "one photograph: how deep a point lies comes from its mirror image, x= and the ground alone, and lens and tilt are the usual ones as far as those say nothing");
    if (!is.sized) PUSH(m, unsure, "no size is said, so the metres are made up: size={\"height\": .26}");
    else if (a.size[2] > 0.) ends(m, &a, &is, threads, &unsure);
    for (size_t i = 0; i < a.points.n; i++) {
        const int k = a.points.p[i].pair;
        if (k < (int)i) continue;
        const D3 p = is.places.p[i].at, q = is.places.p[k].at;
        D3 d = dsub(p, q);
        d.c[a.mirror] = p.c[a.mirror] + q.c[a.mirror];
        if (dlen(d) > .04 * side) PUSH(m, unsure, SAY("%s and %s are %s from being mirror images: a reading is wrong, or the thing is not alike on both sides: then name them without _l and _r", a.points.p[i].name, a.points.p[k].name, long_(m, dlen(d), side)));
    }
    // What holds the front, and whether there is more than the cameras need by themselves: without that all fits, right or wrong.
    size_t middle = 0, pairs = 0;
    double spare = 7. - 6. * (double)a.shots.n;
    for (size_t i = 0; i < a.points.n; i++) {
        const SolvePoint *p = &a.points.p[i];
        size_t many = 0;
        for (size_t k = 0; k < a.seen.n; k++) many += a.seen.p[k].point == i;
        middle += p->has[a.mirror];
        pairs += p->pair > (int)i;
        spare += most(2. * (double)many + (p->has[0] ? 1. : 0.) + (p->has[1] ? 1. : 0.) + (p->has[2] ? 1. : 0.) + (p->pair >= 0 ? 1.5 : 0.) - 3., 0.);
    }
    if (!pairs && middle < 2) PUSH(m, unsure, "where the front is comes from turn= alone, so all of it may be turned by as much as that is wrong: a pair (_l and _r) or two places with \"x\": 0 tell it");
    bool deep = a.shots.n < 2;
    for (size_t i = 0; i < a.points.n; i++) deep |= a.points.p[i].has[1 - a.mirror];
    if (!deep) PUSH(m, unsure, SAY("no point's %c is given, so %c = 0 is the middle of these points and not your model's: give one of them its %c, or move the model there", "xy"[1 - a.mirror], "xy"[1 - a.mirror], "xy"[1 - a.mirror]));
    if (spare < 6.) PUSH(m, unsure, SAY("hardly more is read than the cameras need, so a wrong reading would fit as well as a right one, off_px says nothing of it, and places may be 10%% off: %s", a.shots.n > 1 ? "name 2 or 3 more points, each in two photographs or more" : "say x, y or z of more points, or name more pairs"));
    // What nobody can know of these points, the least known first.
    FILL(done, 0);
    size_t left = 0;
    const char *least_known = "";
    for (size_t n = 0; n < a.points.n; n++) {
        size_t top = SIZE_MAX, many;
        double by = .03 * side;
        for (size_t i = 0; i < a.points.n && i < done.n; i++) { const D3 s = is.places.p[i].sure; const double x = most(s.c[0], most(s.c[1], s.c[2])); if (!done.p[i] && x > by) { by = x; top = i; } }
        if (top == SIZE_MAX) break;
        done.p[top] = 1;
        if (n >= SAID) { left++; continue; }
        const D3 s = is.places.p[top].sure;
        const int k = s.c[0] >= s.c[1] && s.c[0] >= s.c[2] ? 0 : s.c[1] >= s.c[2] ? 1 : 2;
        const char *in = seen_in(m, &a, &is, top, &many);
        least_known = SAY("%s%s %c +-%s%s", n ? SAY("%s, ", least_known) : "", a.points.p[top].name, "xyz"[k], long_(m, by, side), many < 2 && a.shots.n > 1 ? many ? SAY(" (seen in %s only)", in) : " (rightly in none)" : "");
    }
    if (*least_known) PUSH(m, unsure, SAY("not well known: %s%s", least_known, left ? SAY(", and %zu more", left) : ""));
    stuff_doc_set(m, said, "photos", photos);
    stuff_doc_set(m, said, "points", points);
    add_all(m, said, "look_again", &again);
    stuff_doc_set(m, said, "worst_px", stuff_doc_text(m, worst));
    if (json_get(req, "outline")->kind == JSON_TRUE) {
        Doc *l = stuff_doc_object(m);
        for (size_t i = 0; i < a.shots.n; i++) { const char *o = rows(m, &a.shots.p[i], threads, &unsure); if (o) stuff_doc_set(m, l, a.shots.p[i].name, stuff_doc_text(m, o)); }
        stuff_doc_set(m, said, "outlines", l);
    }
    add_all(m, said, "unsure", &unsure);
    const SeePaper paper = drawn(m, &a, &is);
    const Bytes png = see_png(m, &paper);
    const char *out = SAY(".relay-art/match/points_%s.png", match_file(m, a.shots.p[0].name));
    if (!folder_write(m, root, out, png.p, png.n, &why)) return folder_fail(m, why);
    stuff_doc_set(m, said, "path", stuff_doc_text(m, out));
    stuff_doc_set(m, said, "tokens", stuff_doc_whole(m, see_tokens(&paper)));
    stuff_doc_set(m, said, "clay", stuff_doc_text(m, SAY("solid.clay(seen=\"photo:%s\") takes that photo's pixels and these names; view photo=\"photo:%s\" has a model's outline on it", a.shots.p[0].name, a.shots.p[0].name)));
    if (json_get(req, "inline")->kind == JSON_TRUE) stuff_doc_set(m, said, "png_base64", view_base64(m, &png));
    stuff_doc_set(m, said, "next", stuff_doc_text(m, then(m, &a)));
    return said;
}
