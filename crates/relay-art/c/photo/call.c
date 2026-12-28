// See photo.h.
#include "photo/in.h"
#include "review/bones.h"
#include "review/match_in.h"
#include "review/measure.h"
#include "view/view.h"

enum { MEASURED = 900, READ = 1280, CLOSE = 4096, MANY = 12 };
#define SAY(...) ask_say(m, __VA_ARGS__)
static const char *text_at(Mem *m, const Json *req, const char *k) { const Json *j = json_get(req, k); return j->kind == JSON_TEXT ? SAY("%.*s", (int)j->n, j->text) : NULL; }
static MaybeF number(const Json *o, const char *k) { double x; return json_f64(json_get(o, k), &x) ? (MaybeF){true, (float)x} : (MaybeF){0}; }

/// One photograph of the call.
typedef struct {
    const char *path, *hash, *name;
    const Json *says;
    AimHint hint;
    Bytes file;
    PlateOf plate;
    CutOf cut;
    size_t high;                                 // of the file, in pixels
    PhotoPairs pairs;
    PhotoFound found;
    Eye eye;
    PhotoStage stage, across;                    // `across`: by the other camera, where nobody can tell which of the two it is
    PhotoOffs offs;
    PhotoToned toned;
    MatchInside inside;
    SeeLight light;
    bool kept, held;
} Photo;
LIST(Photo, Photos);

/// Lengths as one says them of a thing so large.
typedef struct { const char *unit; float by; int digits; } Unit;
static Unit unit_of(float side) { return side < 3.f ? (Unit){"mm", 1e3f, side < 0.6f} : side < 60.f ? (Unit){"cm", 1e2f, 0} : (Unit){"m", 1.f, 1}; }
static const char *length(Mem *m, Unit u, float x) { const double by = u.digits ? 10. : 1.; return SAY("%.*f", u.digits, round((double)(x * u.by) * by) / by + 0.); }
static double near_(float x, double by) { return round((double)x * by) / by + 0.; }
static const char *place_said(Mem *m, V3 p, float side) { const int d = side < 0.6f ? 4 : side < 30.f ? 3 : 2; return SAY("[%.*f, %.*f, %.*f]", d, near_(p.c[0], 1e4), d, near_(p.c[1], 1e4), d, near_(p.c[2], 1e4)); }

// ---- what is asked
static bool pairs_of(Mem *m, Photo *s, const Json *l, const char **why) {
    static const char RIGHT[] = "points is [{\"photo\": [x, y], \"model\": [x, y, z]}, ..]: a place in the photograph, in the file's pixels, and the same place on the model, in metres; four or more";
    V2s at = {0};
    if (l->kind == JSON_NULL) return true;
    if (l->kind != JSON_LIST) { *why = RIGHT; return false; }
    for (size_t i = 0; i < l->n; i++) {
        const Json *o = json_at(l, i), *a = json_get(o, "photo"), *b = json_get(o, "model"), *n = json_get(o, "name");
        PhotoPair p = {.name = n->kind == JSON_TEXT ? SAY("%.*s", (int)n->n, n->text) : NULL};
        bool is = a->kind == JSON_LIST && a->n == 2 && b->kind == JSON_LIST && b->n == 3;
        double x;
        for (size_t k = 0; k < 2 && is; k++) if ((is = json_f64(json_at(a, k), &x))) p.seen.c[k] = (float)x;
        for (size_t k = 0; k < 3 && is; k++) if ((is = json_f64(json_at(b, k), &x))) p.at.c[k] = (float)x;
        for (size_t k = 0; k < 3; k++) is = is && isfinite(p.at.c[k]);
        if (!is) { *why = SAY("point %zu is not one: %s", i + 1, RIGHT); return false; }
        PUSH(m, at, p.seen);
        PUSH(m, s->pairs, p);
    }
    const bool shares = subject_shares(&at);
    for (size_t i = 0; i < s->pairs.n; i++) {
        s->pairs.p[i].seen = snap_place(&s->plate, at.p[i], shares);
        const float x = s->pairs.p[i].seen.c[0], y = s->pairs.p[i].seen.c[1];
        if (!(x >= 0.f && y >= 0.f && x <= (float)s->plate.w && y <= (float)s->plate.h)) { *why = SAY("point %zu is not on the photograph, which is %.0f x %zu pixels", i + 1, (double)roundf((float)s->plate.w * s->plate.by), s->high); return false; }
    }
    return true;
}
/// Which way it was taken, about, as the agent says it: a number of degrees, or for the turn a word.
bool photo_hinted(Mem *m, const char *path, const Json *says, AimHint *out, const char **why) {
    static const char *const KEYS[3] = {"turn", "tilt", "lens"}, *const SIDES[4] = {"front", "left", "back", "right"};
    MaybeF *const to[3] = {&out->turn, &out->tilt, &out->lens};
    for (int k = 0; k < 3; k++) {
        const Json *j = json_get(says, KEYS[k]);
        *to[k] = number(says, KEYS[k]);
        for (int i = 0; !k && i < 4; i++) if (json_is(j, SIDES[i])) *to[k] = (MaybeF){true, i == 3 ? -90.f : 90.f * (float)i};
        if (j->kind != JSON_NULL && (!to[k]->is || !isfinite(to[k]->x) || fabsf(to[k]->x) > 1e4f)) { *why = SAY("%s: %s", path, k == 2 ? "lens is millimetres on a 36 mm picture, such as 50" : k ? "tilt is degrees: 0 level, 20 a little from above" : "turn is the side it shows, about, in degrees: 0 the front, 90 its left, 180 the back, -90 its right"); return false; }
    }
    if (out->lens.is && !(out->lens.x > 1.f)) { *why = SAY("%s: lens is millimetres on a 36 mm picture, such as 50", path); return false; }
    return true;
}
static bool shots_of(Mem *m, const char *root, const Json *req, unsigned threads, Photos *out, const char **why) {
    static const char *const KEYS[] = {"photo", "path", "camera", "points", "box", "polygon", "mask", "turn", "tilt", "lens"};
    const Json *r = json_get(req, "reference");
    const size_t n = r->kind == JSON_LIST ? r->n : 1;
    if (!n) { *why = "reference is a photograph in the worktree, or a list of them"; return false; }
    if (n > MANY) { *why = SAY("%zu photographs at once: %d at most", n, MANY); return false; }
    for (size_t i = 0; i < n; i++) {
        const Json *j = r->kind == JSON_LIST ? json_at(r, i) : r;
        Photo s = {.says = n == 1 && j->kind == JSON_TEXT ? req : j};
        for (size_t k = 3; k < sizeof KEYS / sizeof *KEYS && s.says != req; k++) if (json_get(req, KEYS[k])->kind != JSON_NULL) { *why = SAY("%s beside `reference` is of one photograph said by its path alone: put it in that one's {\"photo\": .., \"%s\": ..}", KEYS[k], KEYS[k]); return false; }
        s.path = j->kind == JSON_TEXT ? SAY("%.*s", (int)j->n, j->text) : text_at(m, j, json_get(j, "photo")->kind != JSON_NULL ? "photo" : "path");
        if (!s.path) { *why = "one of `reference` is a path, or {\"path\": \"refs/a.jpg\", \"turn\": 90}: turn is the side it shows, about: 0 the front, 90 its left, 180 the back, -90 its right; also tilt, lens, points, box, polygon, mask, camera"; return false; }
        for (size_t k = 0; j->kind == JSON_OBJECT && k < j->n; k++) {
            bool is = false;
            for (size_t q = 0; q < sizeof KEYS / sizeof *KEYS; q++) is |= j->pairs[k].len == strlen(KEYS[q]) && !memcmp(j->pairs[k].key, KEYS[q], j->pairs[k].len);
            if (!is) { *why = SAY("%s: a photograph takes no `%.*s`; it takes path, turn (the side it shows: 0 the front, 90 its left, 180 the back), tilt, lens, points, box, polygon, mask, camera", s.path, (int)j->pairs[k].len, j->pairs[k].key); return false; }
        }
        if (!photo_hinted(m, s.path, s.says, &s.hint, why)) return false;
        Bytes mask = {0};
        const char *masked = text_at(m, s.says, "mask");
        if (!folder_read(m, root, s.path, &s.file, why) || (masked && !folder_read(m, root, masked, &mask, why))) return false;
        if (!snap_read(m, s.file.p, s.file.n, READ, threads, &s.plate, why) || !subject_of(m, &s.plate, s.says, masked ? mask.p : NULL, mask.n, threads, &s.cut, why)) { *why = SAY("%s: %s", s.path, *why); return false; }
        s.hash = match_hash(m, &s.file);
        s.high = place((double)roundf((float)s.plate.h * s.plate.by));
        if (!pairs_of(m, &s, json_get(s.says, "points"), why)) { *why = SAY("%s: %s", s.path, *why); return false; }
        PUSH(m, *out, s);
    }
    return true;
}
const char *photo_name(Mem *m, const char *root, const PhotoNamed *all, size_t i, const char *said, PhotoKept *was, bool *is, const char **why) {
    const PhotoNamed *s = &all[i];
    const char *name = said ? said : match_stem(m, s->path);
    Json j;
    *is = false;
    if (!folder_json(m, root, PHOTO_CAMERAS, false, &j, is, why)) return NULL;
    const bool any = *is;
    for (int turn = 0; turn < 2; turn++) {
        *is = any && photo_kept_read(m, name, json_get(&j, name), was);
        if (*is && strcmp(was->hash, s->hash)) *is = false; else if (*is) return name;
        bool taken = any && json_get(&j, name)->kind == JSON_OBJECT;
        for (size_t k = 0; k < i; k++) taken |= !strcmp(all[k].name, name) && strcmp(all[k].path, s->path);
        // The same file with another picture in it now is asked anew under its old name.
        if (said || !taken || turn || (any && json_is(json_get(json_get(&j, name), "photo"), s->path))) return name;
        const char *end = strrchr(s->path, '/'), *from = end;
        while (from && from > s->path && from[-1] != '/') from--;
        name = end ? SAY("%.*s/%s", (int)(end - from), from, name) : SAY("%s.%.4s", name, s->hash);
    }
    return name;
}
/// How much better a photograph has to like a lens of its own to be let have it, and how close two cameras of it are that nobody should choose between.
#define APART 0.08f
#define CLOSE_ 0.008f
/// The camera of one: the kept one while it fits, or found anew.
static bool aimed(Mem *m, const char *root, const BodyOf *b, const Mesh *mesh, const Photos *all, size_t i, const char *said, unsigned threads, BodyNames *unsure, const char **why) {
    Photo *s = &all->p[i];
    const bool anew = said && !strcmp(said, "new");
    PhotoKept was;
    bool is;
    PhotoNamed names[MANY];
    for (size_t k = 0; k <= i; k++) SPOT(names, k) = (PhotoNamed){all->p[k].path, all->p[k].hash, all->p[k].name};
    if (!(s->name = photo_name(m, root, names, i, anew ? NULL : said, &was, &is, why))) return false;
    const PhotoAsk ask = {&s->pairs, s->hint, 0.f};
    const char *tag = all->n > 1 ? SAY("%s: ", s->name) : "";
    // One that was found by points before there was a model holds, however rough the model still is.
    if (is && was.held && !anew && !s->pairs.n) { s->found = photo_fits(mesh, &s->cut, &was.cam, threads); s->kept = s->held = true; }
    else if (is && !anew && !s->pairs.n && !ask.hint.turn.is && !ask.hint.tilt.is && !ask.hint.lens.is) {
        s->found = photo_fits(mesh, &s->cut, &was.cam, threads);
        const PhotoFound now = photo_near(mesh, &s->cut, &ask, &was.cam, threads);
        const bool behind = s->found.meets > 0.6f && !was.said && photo_behind(b, mesh, &s->cut, &s->plate.px, &was.cam, threads);
        s->kept = s->found.meets > 0.6f && !behind;
        if (s->kept && now.off < s->found.off * 0.75f && s->found.off - now.off > 0.0015f)
            PUSH(m, *unsure, SAY("%sthe kept camera is off by %.1f%% of the height where one found for this model would be by %.1f%%: camera=\"new\" finds it, unless the model has moved", tag, (double)(s->found.off * 100.f), (double)(now.off * 100.f)));
        if (!s->kept) PUSH(m, *unsure, SAY("%sthe kept camera %s: a new one was found", tag, behind ? "showed the model from its other side" : "did not show the model where the photograph has it"));
    }
    if (!s->kept && !photo_find(b, mesh, &s->cut, &s->plate.px, &ask, threads, &s->found)) { *why = SAY("%s: no camera was found that shows the model where the photograph has its subject: give points, four or more", s->path); return false; }
    return true;
}
static float lens_of(const Photo *s) { const AimShape shape = photo_shape(&s->found.cam); return aim_lens(&s->found.cam.aim, &shape, (float)s->plate.w / (float)s->plate.h); }
/// The top of three places a step apart, in steps from the middle one.
static float top_of(float l, float mid, float r) { const float bend = l + r - 2.f * mid; return bend < -1e-6f ? withinf(0.5f * (l - r) / bend, -0.5f, 0.5f) : 0.f; }
/// Near by with a wide lens and level, or from afar with a long one and from above: one photograph's outline is nearly the same. Photographs given together are most
/// likely of one lens, so all of them are asked at each, and those that have a camera already say theirs. Where it stays close it is said to be open.
static void one_set(Mem *m, const BodyOf *b, const Mesh *mesh, Photos *all, unsigned threads, BodyNames *unsure) {
    enum { L = PHOTO_LENSES, T = PHOTO_TILTS };
    size_t of[MANY], n = 0, known = 0, lost[MANY], none = 0;
    double said = 0.;
    for (size_t i = 0; i < all->n; i++) {
        const Photo *s = &all->p[i];
        if (s->found.weak && s->found.open && !s->hint.lens.is) SPOT(lost, none++) = i;
        if (s->found.open || s->found.weak) continue;
        if (s->kept || s->pairs.n >= 4 || s->hint.lens.is) { said += log2((double)mostf(lens_of(s), 1.f)); known++; } else SPOT(of, n++) = i;
    }
    if (!n) return;
    PhotoWays *w = mem_grow(m, NULL, &(size_t){0}, n + 1, sizeof *w);
    float best[MANY][L], sum[L];
    for (size_t l = 0; l < L; l++) {
        const float usual = log2f(photo_ladder(l) / 80.f), theirs = known ? log2f(photo_ladder(l)) - (float)(said / (double)known) : 0.f;
        // Hardly anything speaks for a lens that is neither: then the usual one.
        sum[l] = known ? -0.1f * (float)n * theirs * theirs : -0.004f * (float)n * usual * usual;
    }
    for (size_t k = 0; k < n; k++) {
        Photo *s = &all->p[of[k]];
        photo_ways(b, mesh, &s->cut, &s->plate.px, &(PhotoAsk){&s->pairs, s->hint, 0.f}, &s->found.cam, threads, &w[k]);
        for (size_t l = 0; l < L; l++) { best[k][l] = -9.f; for (size_t t = 0; t < T; t++) best[k][l] = mostf(best[k][l], w[k].worth[l * T + t]); sum[l] += best[k][l]; }
    }
    size_t top = 0;
    for (size_t l = 1; l < L; l++) if (sum[l] > sum[top]) top = l;
    const float lens = photo_ladder(top) * powf(2.f, 0.5f * (top && top + 1 < L ? top_of(sum[top - 1], sum[top], sum[top + 1]) : 0.f));
    for (size_t k = 0; k < n; k++) {
        Photo *s = &all->p[of[k]];
        const float *worth = w[k].worth;
        float own = -9.f;
        size_t t = 0;
        for (size_t l = 0; l < L; l++) own = mostf(own, best[k][l]);
        for (size_t q = 1; q < T; q++) if (worth[top * T + q] > worth[top * T + t]) t = q;
        // A model that is right to the hair says its lens itself, and a picture may say clearly that it is of another.
        if (s->found.off < w[k].hair && s->found.off * 1.2f < w[k].off[top * T + t]) continue;
        if (own > best[k][top] + APART) { if (n + known > 1) PUSH(m, *unsure, SAY("%s: %.0f mm, a lens unlike the others' (%.0f), fits it clearly better: is it of the same set?", s->name, near_(lens_of(s), 1.), near_(lens, 1.))); continue; }
        const float *row = &worth[top * T], tilt = w[k].cam[top * T + t].tilt + PHOTO_PACE * (t && t + 1 < T ? top_of(row[t - 1], row[t], row[t + 1]) : 0.f);
        PhotoCam from = s->found.cam;
        from.aim = w[k].cam[top * T + t];
        const PhotoFound was = s->found, now = photo_near(mesh, &s->cut, &(PhotoAsk){&s->pairs, {{true, from.aim.turn}, {true, tilt}, {true, lens}}, 2.f}, &from, threads);
        s->found.cam = now.cam; s->found.meets = now.meets; s->found.off = now.off;
        s->found.cam.aim.turn = aim_wrap(now.cam.aim.turn);
        // What else would be as good: of all lenses that the set bears.
        size_t far = SIZE_MAX;
        for (size_t q = 0; q < (size_t)(L * T); q++) {
            const float less = sum[top] - best[k][top] + row[t] - (sum[q / T] - best[k][q / T] + worth[q]), aside = fabsf(w[k].cam[q].tilt - tilt);
            if (less < CLOSE_ && aside >= 10.f && (far == SIZE_MAX || worth[q] > worth[far])) far = q;
        }
        if (far != SIZE_MAX && !s->hint.tilt.is) { s->found.open = s->found.level = true; s->found.other = was.cam; s->found.other.aim = w[k].cam[far]; }
    }
    // One that no camera fitted, asked once more by the lens of the others.
    for (size_t k = 0; k < none && n + known > 1; k++) {
        Photo *s = &all->p[lost[k]];
        photo_ways(b, mesh, &s->cut, &s->plate.px, &(PhotoAsk){&s->pairs, {s->hint.turn, s->hint.tilt, {true, lens}}, 0.f}, &s->found.cam, threads, &w[n]);
        size_t t = 0;
        for (size_t q = 1; q < T; q++) if (w[n].worth[top * T + q] > w[n].worth[top * T + t]) t = q;
        // Its lens is not guessed at any more, so a little less will do.
        if (w[n].worth[top * T + t] < 0.7f * PHOTO_FITS) continue;
        PhotoCam from = s->found.cam;
        from.aim = w[n].cam[top * T + t];
        const PhotoFound now = photo_near(mesh, &s->cut, &(PhotoAsk){&s->pairs, {{true, from.aim.turn}, {true, from.aim.tilt}, {true, lens}}, 2.f}, &from, threads);
        s->found = now;
        s->found.clear = 1.f;
        s->found.cam.aim.turn = aim_wrap(now.cam.aim.turn);
        PUSH(m, *unsure, SAY("%s: a camera fits it only by the lens of the others: look at the picture before counting on it", s->name));
    }
}
/// What is to be said of a camera, and it is kept.
static bool aim_done(Mem *m, const char *root, const Photos *all, size_t i, BodyNames *unsure, const char **why) {
    Photo *s = &all->p[i];
    const char *tag = all->n > 1 ? SAY("%s: ", s->name) : "";
    const AimShape shape = photo_shape(&s->found.cam);
    const float wide_ = (float)s->plate.w / (float)s->plate.h;
    s->eye = aim_eye(&s->found.cam.aim, &shape, wide_);
    for (size_t k = 0; k < s->cut.notes.n; k++) PUSH(m, *unsure, SAY("%s%s", tag, s->cut.notes.p[k]));
    const float turns = aim_wrap(s->found.other.aim.turn);
    if (s->found.open) return true;
    if (s->found.is && s->found.same) PUSH(m, *unsure, SAY("%sthe model looks the same from turn %.0f: the photograph is taken for one from turn %.0f; if it is the other say turn=%.0f", tag, near_(turns, 1.), near_(aim_wrap(s->found.cam.aim.turn), 1.), near_(turns, 1.)));
    else if (s->found.is && s->found.clear < 2.f * PHOTO_CLEAR) PUSH(m, *unsure, SAY("%sif the picture shows the wrong side of the model say turn=%.0f: from there it fits a little less well", tag, near_(turns, 1.)));
    // A pair that the others do not bear out was read wrong, or is where the model is wrong.
    Floats off = {0};
    for (size_t k = 0; k < s->pairs.n; k++) { const V2 q = photo_at(&s->eye, s->pairs.p[k].at, s->plate.w, s->plate.h); PUSH(m, off, hypotf(q.c[0] - s->pairs.p[k].seen.c[0], q.c[1] - s->pairs.p[k].seen.c[1])); }
    for (size_t k = 0; k < off.n; k++) {
        float rest = 0.f;
        for (size_t q = 0; q < off.n; q++) if (q != k) rest += off.p[q] / (float)(off.n - 1);
        if (off.p[k] > 3.f * rest + 0.008f * (float)s->plate.h) PUSH(m, *unsure, SAY("%spoint %zu%s%s is %.0f pixels from where the camera of the others has it: read wrong, or the model is wrong there", tag, k + 1, s->pairs.p[k].name ? " " : "", s->pairs.p[k].name ? s->pairs.p[k].name : "", (double)(off.p[k] * s->plate.by)));
    }
    if (s->found.weak && s->found.meets >= 0.8f) PUSH(m, *unsure, SAY("%sno camera fits this one well: look at the picture before counting on its numbers", tag));
    if (s->found.meets < 0.8f && s->held) PUSH(m, *unsure, SAY("%sby the camera your points gave, the outlines share %.0f%%", tag, (double)(s->found.meets * 100.f)));
    else if (s->found.meets < 0.8f) PUSH(m, *unsure, SAY("%sthe outlines share only %.0f%%: a wrong camera or cut makes every number wrong; look at the picture, and give points or box", tag, (double)(s->found.meets * 100.f)));
    if (s->kept) return true;
    return photo_put(m, root, &(PhotoKept){.name = s->name, .photo = s->path, .hash = s->hash, .cam = s->found.cam, .eye = s->eye, .wide = wide_, .said = s->hint.turn.is || s->pairs.n >= 4}, s->high, why);
}

// ---- in words
static void bounds_of(const Flags *on, size_t w, size_t b[4]) {
    b[0] = b[1] = SIZE_MAX;
    b[2] = b[3] = 0;
    for (size_t i = 0; i < on->n; i++) if (on->p[i]) { const size_t x = i % w, y = i / w; if (x < b[0]) b[0] = x; if (y < b[1]) b[1] = y; if (x + 1 > b[2]) b[2] = x + 1; if (y + 1 > b[3]) b[3] = y + 1; }
    if (b[2] <= b[0]) b[0] = b[1] = 0, b[2] = b[3] = 1;
}
/// Where on the picture's subject, in words.
static const char *where(V2 at, const size_t b[4]) {
    static const char *const WORDS[3][3] = {{"top left", "top", "top right"}, {"left", "middle", "right"}, {"bottom left", "bottom", "bottom right"}};
    int k[2];
    for (int c = 0; c < 2; c++) { const float t = (at.c[c] - (float)b[c]) / mostf((float)(b[c + 2] - b[c]), 1.f); k[c] = t < 0.34f ? 0 : t < 0.67f ? 1 : 2; }
    return WORDS[k[1]][k[0]];
}
static V2 on_file(const Photo *s, V2 at) {
    const PhotoStage *g = &s->stage;
    return (V2){{(g->box[0] + at.c[0] / (float)g->g.w * (g->box[2] - g->box[0])) * s->plate.by, (g->box[1] + at.c[1] / (float)g->g.h * (g->box[3] - g->box[1])) * s->plate.by}};
}
/// What a place is of: the nearest named point, the part where there are more than one; NULL for neither.
static const char *whose(const Photo *s, const BodyOf *b, V3 at, uint32_t tri, float side) {
    float best = 0.05f * side;
    const char *is = NULL;
    for (size_t i = 0; i < s->pairs.n; i++) if (s->pairs.p[i].name && len(sub(s->pairs.p[i].at, at)) < best) { best = len(sub(s->pairs.p[i].at, at)); is = s->pairs.p[i].name; }
    return is ? is : b->parts.n > 1 && tri < b->part.n ? AT(b->parts, b->part.p[tri]).name : NULL;
}
static const char *place_line(Mem *m, const Photo *s, const BodyOf *b, const PhotoPlace *p, Unit u, bool tagged) {
    size_t box[4];
    bounds_of(&s->stage.g.want.on, s->stage.g.w, box);
    const V2 px = on_file(s, p->seen);
    const char *of = whose(s, b, p->at, p->tri, s->offs.side), *head = SAY("%s%s%s%s%s photo [%.0f, %.0f], model %s:", tagged ? s->name : "", tagged ? ", " : "", of ? of : "", of ? ", " : "", SAY("%s%s", where(p->seen, box), p->tip > 0 ? ", a tip," : p->tip < 0 ? ", a hollow," : ""), (double)px.c[0], (double)px.c[1], place_said(m, p->at, s->offs.side));
    const char *way = SAY("[%s, %s, %s]", length(m, u, p->by.c[0]), length(m, u, p->by.c[1]), length(m, u, p->by.c[2]));
    if (p->gap) return SAY("%s a gap of %s x %s %s that %s", head, length(m, u, p->size[0]), length(m, u, p->size[1]), u.unit, p->kind == PHOTO_MISSING ? "the photo has not: close it" : "yours has not: open it");
    if (p->kind == PHOTO_MISSING) return SAY("%s missing: the photo has %s x %s %s more, %s out; grow by %s %s", head, length(m, u, p->size[0]), length(m, u, p->size[1]), u.unit, length(m, u, p->far), way, u.unit);
    if (p->kind == PHOTO_EXTRA) return SAY("%s too much: %s x %s %s that the photo has not, %s out; cut by %s %s", head, length(m, u, p->size[0]), length(m, u, p->size[1]), u.unit, length(m, u, p->far), way, u.unit);
    const char *lies = "";
    const float small = 0.25f * p->far;
    if (fabsf(p->up) > small) lies = SAY("%s %s too %s", length(m, u, fabsf(p->up)), u.unit, p->up > 0.f ? "low" : "high");
    if (fabsf(p->right) > small) lies = SAY("%s%s%s %s too far %s", lies, *lies ? ", " : "", length(m, u, fabsf(p->right)), u.unit, p->right > 0.f ? "left" : "right");
    return SAY("%s lies %s; move by %s %s", head, lies, way, u.unit);
}
static const char *hex(Mem *m, Rgba c) { return SAY("#%02x%02x%02x", c.c[0], c.c[1], c.c[2]); }
/// How one colour is beside another, in a word or two.
static const char *beside(Mem *m, Rgba mine, Rgba theirs) {
    const V3 d = sub(subject_lab(mine), subject_lab(theirs));
    const char *hue = fabsf(d.c[1]) < 0.012f && fabsf(d.c[2]) < 0.012f ? "" : fabsf(d.c[1]) > fabsf(d.c[2]) ? (d.c[1] > 0.f ? "redder" : "greener") : d.c[2] > 0.f ? "yellower" : "bluer";
    const char *light = fabsf(d.c[0]) < 0.02f ? "" : d.c[0] > 0.f ? "lighter" : "darker";
    return *hue && *light ? SAY("%s, %s", light, hue) : *hue ? hue : *light ? light : "about alike";
}
static void add_all(Mem *m, Doc *l, const BodyNames *n) { for (size_t i = 0; i < n->n; i++) stuff_doc_add(m, l, stuff_doc_text(m, n->p[i])); }
static void set_all(Mem *m, Doc *d, const char *key, const BodyNames *n) { if (n->n) { Doc *l = stuff_doc_list(m); add_all(m, l, n); stuff_doc_set(m, d, key, l); } }

// ---- the picture
static void sized(const float box[4], size_t side, bool larger, size_t to[2]) {
    const float w = box[2] - box[0], h = box[3] - box[1], k = (float)side / mostf(mostf(w, h), 1.f), by = larger ? k : leastf(k, 1.f);
    to[0] = place((double)roundf(w * by));
    to[1] = place((double)roundf(h * by));
    for (int i = 0; i < 2; i++) if (to[i] < 8) to[i] = 8;
}
typedef struct { size_t shot; const PhotoPlace *is; } Worst;
LIST(Worst, Worsts);
/// Close to places of the photographs, each by its number in the answer or as a place of the first, in its file's pixels.
static bool close_rows(Mem *m, const char *root, const BodyOf *b, const Mesh *mesh, const Json *req, Photos *all, const Worsts *worst, unsigned threads, PhotoRows *rows, const char **why) {
    static const char RIGHT[] = "near is the number of a place in `outline`, [x, y] in the photograph's pixels, or a list of those; across= how many pixels it shows";
    const Json *near = json_get(req, "near");
    double x;
    const bool list = near->kind == JSON_LIST && !(near->n == 2 && json_at(near, 0)->kind == JSON_NUMBER && json_at(near, 1)->kind == JSON_NUMBER && json_f64(json_at(near, 0), &x) && (x > (double)worst->n || !json_u64(json_at(near, 0), &(uint64_t){0})));
    const size_t n = list ? near->n : 1;
    if (n > MANY) { *why = SAY("near has %zu places: %d at most", n, MANY); return false; }
    struct { bool is; PlateOf plate; CutOf cut; } *fine = mem_grow(m, NULL, &(size_t){0}, all->n, sizeof *fine);
    for (size_t i = 0; i < n; i++) {
        const Json *j = list ? json_at(near, i) : near;
        uint64_t at;
        size_t of = 0;
        V2 mid;
        const char *head;
        if (json_u64(j, &at)) {
            if (!at || at > worst->n) { *why = SAY("no place %llu: this answer has %zu", (unsigned long long)at, worst->n); return false; }
            of = worst->p[at - 1].shot;
            mid = on_file(&all->p[of], worst->p[at - 1].is->seen);
            head = SAY("%llu. %s", (unsigned long long)at, all->p[of].name);
        } else {
            double y;
            if (j->kind != JSON_LIST || j->n != 2 || !json_f64(json_at(j, 0), &x) || !json_f64(json_at(j, 1), &y)) { *why = RIGHT; return false; }
            mid = (V2){{(float)x, (float)y}};
            head = SAY("%s %.0f, %.0f", all->p[0].name, x, y);
        }
        Photo *s = &all->p[of];
        // As fine as the file has it, not as the numbers were taken.
        if (!fine[of].is) {
            fine[of].is = true;
            fine[of].plate = s->plate;
            if (s->plate.by > 1.f && !snap_read(m, s->file.p, s->file.n, CLOSE, threads, &fine[of].plate, why)) return false;
            const PlateOf *p = &fine[of].plate;
            const PhotoStage *t = &s->stage;
            CutOf c = {.w = p->w, .h = p->h, .how = s->cut.how};
            SIZED(m, c.mask, p->w * p->h);
            // Where the numbers were taken, the outline they were taken of: with its gaps.
            for (size_t k = 0; k < c.mask.n; k++) {
                const float x_ = ((float)(k % p->w) + 0.5f) * (float)s->plate.w / (float)p->w, y_ = ((float)(k / p->w) + 0.5f) * (float)s->plate.h / (float)p->h;
                const float u = (x_ - t->box[0]) / (t->box[2] - t->box[0]), v = (y_ - t->box[1]) / (t->box[3] - t->box[1]);
                c.mask.p[k] = u >= 0.f && v >= 0.f && u < 1.f && v < 1.f ? AT(t->g.want.on, place((double)(v * (float)t->g.h)) * t->g.w + place((double)(u * (float)t->g.w)))
                    : AT(s->cut.mask, place((double)y_) * s->plate.w + place((double)x_));
            }
            fine[of].cut = c;
        }
        const PlateOf *p = &fine[of].plate;
        size_t sub_[4];
        subject_bounds(&s->cut, sub_);
        const float whole_ = (float)(sub_[2] - sub_[0] > sub_[3] - sub_[1] ? sub_[2] - sub_[0] : sub_[3] - sub_[1]) * s->plate.by;
        const float wide_ = mostf(json_f64(json_get(req, "across"), &x) ? (float)x : 0.22f * whole_, 8.f) / p->by, cx = mid.c[0] / p->by, cy = mid.c[1] / p->by;
        if (!(cx >= 0.f && cy >= 0.f && cx <= (float)p->w && cy <= (float)p->h && wide_ > 0.f)) { *why = SAY("%.0f, %.0f is not on the photograph %s", (double)mid.c[0], (double)mid.c[1], s->path); return false; }
        const float half = leastf(wide_, (float)(p->w < p->h ? p->w : p->h)) / 2.f, x0 = withinf(cx - half, 0.f, (float)p->w - 2.f * half), y0 = withinf(cy - half, 0.f, (float)p->h - 2.f * half), box[4] = {x0, y0, x0 + 2.f * half, y0 + 2.f * half};
        PhotoRow r = {.head = head};
        sized(box, 300, true, r.to);
        PhotoStage *g = mem_grow(m, NULL, &(size_t){0}, 1, sizeof *g);
        *g = photo_stage(m, b, mesh, p, &fine[of].cut, &s->eye, box, r.to, false, &s->light, true, threads);
        r.stage = g;
        PUSH(m, *rows, r);
    }
    (void)root;
    return true;
}

Doc *photo_call(Mem *m, Star *star, const char *root, const Json *req, const MatchMaker *k, unsigned threads) {
    static const char *const THEIRS[] = {"mine", "landmarks", "clip", "time"};
    const char *path = text_at(m, req, "path"), *thing = text_at(m, req, "asset"), *why = "";
    const Json *ref = json_get(req, "reference"), *cam = json_get(req, "camera");
    const bool own = ref->kind == JSON_LIST || ref->kind == JSON_OBJECT || cam->kind != JSON_NULL || json_get(req, "points")->kind != JSON_NULL || json_get(req, "near")->kind != JSON_NULL;
    if (ref->kind == JSON_NULL) return NULL;
    for (size_t i = 0; i < sizeof THEIRS / sizeof *THEIRS; i++) if (json_get(req, THEIRS[i])->kind != JSON_NULL) return own ? folder_fail(m, SAY("%s goes with one reference and without camera, points and near", THEIRS[i])) : NULL;
    if (json_get(req, "size")->kind != JSON_NULL && (path || text_at(m, req, "recipe"))) return folder_fail(m, "size goes with points by name, for photographs without a model: a model has its own");
    if (cam->kind != JSON_NULL && (cam->kind != JSON_TEXT || !cam->n)) return folder_fail(m, "camera is the name to keep the photograph's camera under, or \"new\" to find it again");
    if (!path) path = text_at(m, req, "recipe");
    if (json_get(req, "points")->kind == JSON_OBJECT) return path ? folder_fail(m, "points by name are for photographs without a model: leave path out. With one a point is {\"photo\": [x, y], \"model\": [x, y, z]}, in a list") : photo_points(m, root, req, threads);
    if (!path && ref->kind != JSON_NULL) return folder_fail(m, "match needs path, the model. Before there is one, points={\"beak\": {\"1\": [812, 455], \"3\": [640, 470]}, ..} finds the photographs' cameras and where those points are: art_spec topic photo");
    if (!thing) thing = text_at(m, req, "figure");
    BriefBody made;
    Doc *bad = NULL;
    if (!k->thing(k->of, m, path, thing, &made, &bad)) return bad;
    const BodyOf *b = made.body;
    // One that can stand otherwise than the picture has it is held by its joints: match_call.
    if (review_joints(b) > 1 && !own) return NULL;
    ReviewStand st;
    Photos all = {0};
    BodyNames unsure = {0};
    if (!review_stand(m, star, b, review_when(m, b, req), threads, &st, &why) || !shots_of(m, root, req, threads, &all, &why)) return folder_fail(m, why);
    Worsts worst = {0};
    for (size_t i = 0; i < all.n; i++) {
        const char *said = text_at(m, all.p[i].says, "camera");
        if (!said && cam->kind == JSON_TEXT && (all.n == 1 || json_is(cam, "new"))) said = SAY("%.*s", (int)cam->n, cam->text);
        if (!aimed(m, root, b, st.mesh, &all, i, said, threads, &unsure, &why)) return folder_fail(m, why);
    }
    one_set(m, b, st.mesh, &all, threads, &unsure);
    for (size_t i = 0; i < all.n; i++) {
        Photo *s = &all.p[i];
        if (!aim_done(m, root, &all, i, &unsure, &why)) return folder_fail(m, why);
        const bool open = s->found.open;
        // The part of the picture both are in.
        size_t c[4];
        float lo[2] = {FLT_MAX, FLT_MAX}, hi[2] = {-FLT_MAX, -FLT_MAX};
        const float w = (float)s->plate.w, h = (float)s->plate.h;
        subject_bounds(&s->cut, c);
        for (size_t q = 0; q < st.mesh->at.n; q++) { const V2 at = photo_at(&s->eye, st.mesh->at.p[q], s->plate.w, s->plate.h); if (isfinite(at.c[0]) && isfinite(at.c[1])) for (int d = 0; d < 2; d++) { lo[d] = leastf(lo[d], at.c[d]); hi[d] = mostf(hi[d], at.c[d]); } }
        const float edge = 0.03f * (float)(c[3] - c[1] > c[2] - c[0] ? c[3] - c[1] : c[2] - c[0]);
        float box[4] = {floorf(mostf(leastf(lo[0], (float)c[0]) - edge, 0.f)), floorf(mostf(leastf(lo[1], (float)c[1]) - edge, 0.f)), ceilf(leastf(mostf(hi[0], (float)c[2]) + edge, w)), ceilf(leastf(mostf(hi[1], (float)c[3]) + edge, h))};
        // What was taken for the subject may be the least of it.
        if (open && s->found.weak) { box[0] = box[1] = 0.f; box[2] = w; box[3] = h; }
        if (!(box[2] > box[0] + 8.f && box[3] > box[1] + 8.f)) return folder_fail(m, SAY("%s: the camera shows the model beside the picture: give points, four or more", s->path));
        size_t to[2];
        sized(box, MEASURED, false, to);
        s->stage = photo_stage(m, b, st.mesh, &s->plate, &s->cut, &s->eye, box, to, !strcmp(s->cut.how, "colour") || !strcmp(s->cut.how, "box and colour"), &s->light, false, threads);
        if (open && s->found.weak) continue;
        if (open) {
            const AimShape shape = photo_shape(&s->found.other);
            const Eye eye = aim_eye(&s->found.other.aim, &shape, w / h);
            s->across = photo_stage(m, b, st.mesh, &s->plate, &s->cut, &eye, box, to, false, &s->light, true, threads);
            continue;
        }
        const PhotoRim rim = photo_rim_of(m, s->stage.rim.seen, &s->stage.cam, threads);
        s->stage.rim = rim;
        s->offs = photo_offs(m, &s->stage.g, &s->stage.rim, &s->stage.cam, 6, threads);
        s->toned = photo_toned(m, &s->stage.g, &s->stage.rim.seen, &s->stage.cam, 3);
        Ids region = {0};
        SIZED(m, region, to[0] * to[1]);
        for (size_t q = 0; q < region.n; q++) { const uint32_t t = rim.seen.tri.p[q]; region.p[q] = t == SEE_NONE ? UINT32_MAX : AT(b->region, t); }
        s->inside = match_inside(m, &s->stage.g, &region, &b->regions);
        s->inside.of[0] = 1.f - (1.f - sides_meets(&s->stage.g)) * 2.2f;
        for (size_t q = 0; q < s->offs.places.n; q++) PUSH(m, worst, ((Worst){i, &s->offs.places.p[q]}));
    }
    // ---- the answer: the worst of all photographs first
    for (size_t i = 1; i < worst.n; i++) { const Worst x = worst.p[i]; size_t j = i; for (; j && x.is->far > worst.p[j - 1].is->far; j--) worst.p[j] = worst.p[j - 1]; worst.p[j] = x; }
    if (worst.n > 5) worst.n = 5;
    size_t sure = 0;
    float side = 0.f;
    for (size_t i = 0; i < all.n; i++) if (!all.p[i].found.open) { side = sure ? side : all.p[i].offs.side; sure++; }
    const Unit u = unit_of(side);
    const bool tagged = all.n > 1;
    Doc *said = stuff_doc_object(m), *photos = stuff_doc_list(m);
    BodyNames open = {0}, lines = {0}, colour = {0}, detail = {0};
    struct { MatchLook *p; size_t n, cap; } looks = {0};
    float of[4] = {0.f};
    for (size_t i = 0; i < worst.n; i++) PUSH(m, lines, SAY("%zu. %s", i + 1, place_line(m, &all.p[worst.p[i].shot], b, worst.p[i].is, u, tagged)));
    for (size_t i = 0; i < all.n; i++) {
        const Photo *s = &all.p[i];
        const char *tag = tagged ? SAY("%s: ", s->name) : "";
        if (s->found.open) {
            const AimCam *a = &s->found.cam.aim, *b_ = &s->found.other.aim;
            const char *again = SAY("{\"path\": \"%s\", \"turn\": %.0f}", s->path, near_(aim_wrap(a->turn), 1.));
            if (s->found.weak) PUSH(m, open, SAY("%sno camera fits well, the best (turn %.0f, tilt %.0f) neither: nothing is said of it and no camera is kept. Is the yellow line in the picture round the thing? If not, give box, polygon or mask; if so, say about which side it shows: %s in `reference` (0 front, 90 its left, 180 back)", tag, near_(aim_wrap(a->turn), 1.), near_(a->tilt, 1.), again));
            else if (s->found.level) {
                const AimShape o_ = photo_shape(&s->found.other);
                PUSH(m, open, SAY("%staken from tilt %.0f with a %.0f mm lens (A) or from tilt %.0f with %.0f mm (B)? Both fit alike, so nothing is said of it and no camera is kept. See A and B in the picture beside the photo, then ask again with {\"path\": \"%s\", \"tilt\": %.0f} or %.0f in `reference`; points by name in this photo and another tell it too (art_spec topic photo)", tag,
                    near_(a->tilt, 1.), near_(lens_of(s), 1.), near_(b_->tilt, 1.), near_(aim_lens(b_, &o_, (float)s->plate.w / (float)s->plate.h), 1.), s->path, near_(a->tilt, 1.), near_(b_->tilt, 1.)));
            } else PUSH(m, open, SAY("%staken from turn %.0f, tilt %.0f (A) or from turn %.0f, tilt %.0f (B)? Both fit, so nothing is said of it and no camera is kept. See A and B in the picture beside the photo, then ask again with %s or %.0f in `reference`", tag,
                near_(aim_wrap(a->turn), 1.), near_(a->tilt, 1.), near_(aim_wrap(b_->turn), 1.), near_(b_->tilt, 1.), again, near_(aim_wrap(b_->turn), 1.)));
            continue;
        }
        const size_t some = tagged ? 1 : 3;
        const float more = s->toned.lighter;
        if (s->toned.grey) PUSH(m, unsure, SAY("%sthe photograph has no colour: only light and dark are told apart, and score.colour says little", tag));
        PUSH(m, colour, SAY("%son the whole photo %s, yours %s: %s%s", tag, hex(m, s->toned.theirs), hex(m, s->toned.mine), beside(m, s->toned.mine, s->toned.theirs), fabsf(more) > 0.1f ? SAY(" (%.0f%% %s light)", (double)fabsf(more * 100.f), more > 0.f ? "more" : "less") : ""));
        for (size_t q = 0; q < s->toned.places.n && q < some; q++) {
            const PhotoTone *t = &s->toned.places.p[q];
            const V2 px = on_file(s, t->seen);
            const char *part = whose(s, b, t->at, t->tri, s->offs.side);
            PUSH(m, colour, SAY("%s%s%sphoto [%.0f, %.0f], model %s: beside the rest yours is %s (photo %s, yours made as light %s)", tag, part ? part : "", part ? ", " : "", (double)px.c[0], (double)px.c[1], place_said(m, t->at, s->offs.side), beside(m, t->mine, t->theirs), hex(m, t->theirs), hex(m, t->mine)));
        }
        for (size_t q = 0; q < s->inside.detail.n && q < some; q++) PUSH(m, detail, SAY("%s%s", tag, s->inside.detail.p[q]));
        for (int q = 0; q < 4; q++) of[q] += withinf(s->inside.of[q], 0.f, 1.f) / (float)sure;
        Doc *kept = stuff_doc_object(m), *look = stuff_doc_object(m), *faults = stuff_doc_list(m);
        stuff_doc_set(m, look, "score", match_scores(m, s->inside.of));
        stuff_doc_set(m, kept, "zones", s->inside.zones);
        stuff_doc_set(m, kept, "faults", faults);
        stuff_doc_set(m, kept, "off", stuff_doc_real(m, (double)s->offs.mean));
        stuff_doc_set(m, look, "kept", kept);
        PUSH(m, looks, ((MatchLook){.said = look, .reference = s->hash, .path = s->path}));
    }
    if (looks.n && !match_keep(m, root, req, b->name, SAY("%.12s", made.key), looks.p, looks.n, &bad)) return bad;
    for (size_t i = 0, k_ = 0; i < all.n; i++) {
        const Photo *s = &all.p[i];
        if (s->found.open) continue;
        const AimShape shape = photo_shape(&s->found.cam);
        const AimCam *a = &s->found.cam.aim;
        Doc *o = stuff_doc_object(m);
        const Doc *then = AT(looks, k_++).then;
        double x;
        stuff_doc_set(m, o, "camera", stuff_doc_text(m, s->name));
        stuff_doc_set(m, o, "turn", stuff_doc_real(m, near_(aim_wrap(a->turn), 10.)));
        stuff_doc_set(m, o, "tilt", stuff_doc_real(m, near_(a->tilt, 10.)));
        stuff_doc_set(m, o, "roll", stuff_doc_real(m, near_(a->roll, 10.)));
        stuff_doc_set(m, o, "lens", stuff_doc_real(m, near_(aim_lens(a, &shape, (float)s->plate.w / (float)s->plate.h), 1.)));
        stuff_doc_set(m, o, "off", stuff_doc_text(m, SAY("%s %s on the whole, %s at most; %.0f%% of the outline is within 1%% of its size", length(m, u, s->offs.mean), u.unit, length(m, u, s->offs.most), (double)(s->offs.within * 100.f))));
        if (then && stuff_doc_f64(stuff_doc_get(stuff_doc_get(then, "kept"), "off"), &x)) stuff_doc_set(m, o, "was", stuff_doc_text(m, SAY("%s %s", length(m, u, (float)x), u.unit)));
        stuff_doc_add(m, photos, o);
    }
    stuff_doc_set(m, said, "asset", stuff_doc_text(m, b->name));
    set_all(m, said, "undecided", &open);
    if (sure) { stuff_doc_set(m, said, "score", match_scores(m, of)); stuff_doc_set(m, said, "photos", photos); }
    if (lines.n) set_all(m, said, "outline", &lines);
    set_all(m, said, "colour", &colour);
    set_all(m, said, "detail", &detail);
    set_all(m, said, "unsure", &unsure);
    PhotoRows rows = {0};
    if (json_get(req, "near")->kind != JSON_NULL && !all.p[0].found.open) { if (!close_rows(m, root, b, st.mesh, req, &all, &worst, threads, &rows, &why)) return folder_fail(m, why); }
    else for (size_t i = 0; i < all.n; i++) {
        PhotoRow r = {.head = tagged ? SAY("PHOTO %s", all.p[i].name) : "PHOTO", .stage = &all.p[i].stage};
        if (all.p[i].found.open && !all.p[i].found.weak) r.across = &all.p[i].across;
        r.level = all.p[i].found.level;
        for (int q = 0; q < 2; q++) { const AimCam *a = q ? &all.p[i].found.other.aim : &all.p[i].found.cam.aim; r.turn[q] = (float)near_(r.level ? a->tilt : aim_wrap(a->turn), 1.); }
        sized(all.p[i].stage.box, all.n < 2 ? 440 : all.n < 4 ? 360 : 280, false, r.to);
        for (size_t q = 0; q < worst.n; q++) if (worst.p[q].shot == i) { PUSH(m, r.marks, worst.p[q].is->seen); PUSH(m, r.numbers, (uint32_t)q + 1); }
        PUSH(m, rows, r);
    }
    const SeePaper paper = photo_paper(m, &rows, threads);
    const Bytes png = see_png(m, &paper);
    const char *out = SAY(".relay-art/match/%s.png", match_file(m, b->name));
    if (!folder_write(m, root, out, png.p, png.n, &why)) return folder_fail(m, why);
    stuff_doc_set(m, said, "path", stuff_doc_text(m, out));
    stuff_doc_set(m, said, "tokens", stuff_doc_whole(m, see_tokens(&paper)));
    if (json_get(req, "inline")->kind == JSON_TRUE) stuff_doc_set(m, said, "png_base64", view_base64(m, &png));
    return said;
}
