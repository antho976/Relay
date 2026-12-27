// What is where in a picture: things as they stand at a moment, and what bears a name. See draw.h.
#include "ask/draw.h"
#include <float.h>

static Text text(const char *s) { return (Text){s, strlen(s)}; }
static bool is(const char *a, Text b) { return strlen(a) == b.n && !memcmp(a, b.p, b.n); }
static DrawPose pose(const Given *g, int clip, const DrawCell *c) { return (DrawPose){clip, g->ask.time + c->time, c->off}; }

// ---- where it is
bool draw_goes(const Given *g) { return NOT_ALIKE(g->ask.speed) || NOT_ALIKE(g->ask.spin) || g->carried.place; }
/// Turned round an axis, as a figure's joints are.
static Xf spun(V3 way, float radians) {
    float s = sinf(radians / 2.f), w = cosf(radians / 2.f);
    V3 u = mul(unit(way), s);
    Xf o = xf_none();
    for (int k = 0; k < 3; k++) {
        V3 v = v3(k == 0, k == 1, k == 2), t = mul(cross(u, v), 2.f), to = add(add(v, mul(t, w)), cross(u, t));
        for (int r = 0; r < 3; r++) o.m[r][k] = (double)to.c[r];
    }
    return o;
}
Xf draw_place(const Given *g, const DrawCell *c) {
    float t = c->time + c->off, k = g->ask.scale;
    Xf at = xf_at(wide(g->ask.at), wide(g->ask.rot));
    if (draw_goes(g)) {
        Xf by = xf_move(wide(mul(g->ask.speed, t))), turn = spun(g->ask.spin, to_radians(len(g->ask.spin)) * t);
        at = xf_after(&by, &at);
        at = xf_after(&at, &turn);
    }
    Xf o = xf_turn(2, (double)c->turn), size = xf_scale(wide(v3(k, k, k)));
    o = xf_after(&o, &at);
    o = xf_after(&o, &size);
    o = xf_after(&o, &g->put);
    Xf by = g->carried.place ? g->carried.place(g->carried.of, t) : xf_none();
    return xf_after(&o, &by);
}
Mesh draw_mesh(Mem *m, const Given *g, int clip, const DrawCell *c, bool *own) {
    const DrawModel *a = g->model;
    Mesh o;
    *own = a->body && (clip >= 0 || a->poses) && a->body->mesh(a->of, m, pose(g, clip, c), &o);
    return *own ? o : a->mesh;
}
Box3 draw_box(const V3 *p, size_t n) {
    Box3 b = {v3(FLT_MAX, FLT_MAX, FLT_MAX), v3(-FLT_MAX, -FLT_MAX, -FLT_MAX)};
    for (size_t i = 0; i < n; i++) { b.lo = lower(b.lo, p[i]); b.hi = upper(b.hi, p[i]); }
    return b;
}

// ---- by a name
/// What of it bears a name: all of it, or a number in one of its layers.
typedef struct { bool whole, some; const char *layer; uint32_t at; } Pick;
static Pick pick(const Given *g, Text name) {
    Pick o = {.whole = is(g->ask.of, name) || is(g->model->name, name)};
    for (size_t i = 0; i < g->mats.n && !o.some; i++) if (is(g->mats.p[i].name, name)) { o.some = true; o.layer = "mat"; o.at = (uint32_t)i; }
    for (size_t i = 0; i < g->model->named.n && !o.some; i++) if (is(g->model->named.p[i], name)) { o.some = true; o.layer = "named"; o.at = (uint32_t)i; }
    for (size_t i = 0; i < g->model->parts.n && !o.some; i++) if (is(g->model->parts.p[i], name)) { o.some = true; o.layer = "part"; o.at = (uint32_t)i; }
    return o;
}
static const Ids *numbers(const Mesh *m, const char *layer) { const Layer *l = mesh_layer(m, layer); return l && l->data.kind == OF_U32 ? &l->data.u32 : NULL; }
/// The corners of what bears a name: a thing, or what of it is of a material, as it is in the file or as the recipe called it before it
/// was painted.
bool draw_part(Mem *m, const DrawSet *all, Text name, size_t i, const DrawCell *c, V3s *out) {
    const Given *g = &all->given[i];
    Pick p = pick(g, name);
    if (!p.whole && !p.some) return false;
    Mem own;
    mem_open(&own);
    bool made;
    Xf xf = draw_place(g, c);
    Mesh a = draw_mesh(&own, g, all->clips[i], c, &made);
    const Ids *of = p.whole ? NULL : numbers(&a, p.layer);
    *out = (V3s){0};
    for (size_t k = 0; k < a.corners.n; k++) if (p.whole || (of ? AT(*of, k / 3) : 0) == p.at) PUSH(m, *out, xf_point(&xf, AT(a.at, a.corners.p[k])));
    mem_close(&own);
    return out->n > 0;
}
bool draw_part_any(Mem *m, const DrawSet *all, Text name, const DrawCell *c, V3s *out) { for (size_t i = 0; i < all->n; i++) if (draw_part(m, all, name, i, c, out)) return true; return false; }
/// The two points of a named part that are farthest from each other, as a blade's hilt and tip: which thing, and which of its points.
typedef struct { uint32_t bone; Box3 box; bool is; } Hold;
LIST(Hold, Holds);
static uint32_t farthest(const Mesh *m, const Ids *some, uint32_t from) {
    uint32_t best = from;
    float far = 0.f;
    for (size_t i = 0; i < some->n; i++) {
        uint32_t v = some->p[i];
        float d = len(sub(m->at.p[v], m->at.p[from]));
        if (i == 0 || rank(d) > rank(far) || (rank(d) == rank(far) && v <= best)) { best = v; far = d; }
    }
    return best;
}
static bool ends(const Given *g, Text name, uint32_t out[2]) {
    Pick p = pick(g, name);
    if (!p.whole && !p.some) return false;
    const DrawModel *a = g->model;
    const Ids *of = p.whole ? NULL : numbers(&a->mesh, p.layer);
    Mem own;
    mem_open(&own);
    Ids some = {0}, bones = {0}, left = {0};
    Holds by = {0};
    for (size_t k = 0; k < a->mesh.corners.n; k++) if (p.whole || (of ? AT(*of, k / 3) : 0) == p.at) PUSH(&own, some, a->mesh.corners.p[k]);
    // Of what goes with one bone, the longest: not the eyelets on its boots.
    for (size_t i = 0; i < some.n; i++) {
        uint32_t b = a->body && a->body->holds ? a->body->holds(a->of, some.p[i]) : 0;
        PUSH(&own, bones, b);
        while (by.n <= b) PUSH(&own, by, (Hold){0});
        Hold *h = &AT(by, b);
        V3 q = AT(a->mesh.at, some.p[i]);
        if (!h->is) *h = (Hold){b, {q, q}, true};
        h->box.lo = lower(h->box.lo, q);
        h->box.hi = upper(h->box.hi, q);
    }
    const Hold *most_ = NULL;
    for (size_t i = 0; i < by.n; i++) if (by.p[i].is && (!most_ || rank(len(sub(by.p[i].box.hi, by.p[i].box.lo))) > rank(len(sub(most_->box.hi, most_->box.lo))))) most_ = &by.p[i];
    if (most_) for (size_t i = 0; i < some.n; i++) if (bones.p[i] == most_->bone) PUSH(&own, left, some.p[i]);
    if (left.n) {
        uint32_t a_ = farthest(&a->mesh, &left, farthest(&a->mesh, &left, farthest(&a->mesh, &left, left.p[0])));
        out[0] = a_;
        out[1] = farthest(&a->mesh, &left, a_);
    }
    mem_close(&own);
    return most_ != NULL;
}
bool draw_ends(const DrawSet *all, Text name, size_t *which, uint32_t out[2]) {
    for (size_t i = 0; i < all->n; i++) if (ends(&all->given[i], name, out)) { *which = i; return true; }
    return false;
}
void draw_points(const Given *g, int clip, const DrawCell *c, const uint32_t *some, size_t n, V3 *out) {
    Xf xf = draw_place(g, c);
    const DrawModel *a = g->model;
    Mem own;
    mem_open(&own);
    if (clip >= 0 && a->body && a->body->points) a->body->points(a->of, &own, pose(g, clip, c), some, n, out);
    else for (size_t i = 0; i < n; i++) out[i] = AT(a->mesh.at, some[i]);
    mem_close(&own);
    for (size_t i = 0; i < n; i++) out[i] = xf_point(&xf, out[i]);
}
bool draw_joint(const DrawModel *a, Text name) { uint32_t j; return a->body && a->body->joint && a->body->joint(a->of, name, &j); }

static void name_too(Mem *m, DrawNames *all, const char *n) { for (size_t i = 0; i < all->n; i++) if (!strcmp(all->p[i], n)) return; PUSH(m, *all, n); }
static bool no_such(Mem *m, const DrawSet *set, Text name, const char **why) {
    DrawNames all = {0};
    for (size_t i = 0; i < set->n; i++) {
        const Given *g = &set->given[i];
        const DrawNames *of[2] = {&g->model->named, &g->model->parts};
        name_too(m, &all, g->model->name);
        for (size_t k = 0; k < g->mats.n; k++) name_too(m, &all, g->mats.p[k].name);
        for (int l = 0; l < 2; l++) for (size_t k = 0; k < of[l]->n; k++) if (*of[l]->p[k]) name_too(m, &all, of[l]->p[k]);
        for (size_t k = 0; k < g->model->joints.n; k++) name_too(m, &all, g->model->joints.p[k]);
    }
    Text said = opts_quoted(set->kit->star, name);
    const char *near = star_nearest(set->kit->star, name, all.p, all.n);
    if (near) { Text n = opts_quoted(set->kit->star, text(near)); *why = ask_say(m, "nothing in the picture is named %.*s; did you mean %.*s?", (int)said.n, said.p, (int)n.n, n.p); return false; }
    Text l = opts_listed(set->kit->star, all.p, all.n < 30 ? all.n : 30);
    *why = ask_say(m, "nothing in the picture is named %.*s; a thing, a material or a bone is, or say a place [x, y, z]: %.*s", (int)said.n, said.p, (int)l.n, l.p);
    return false;
}
/// Where a named part of the picture is: the top of a thing or of what is made of a material, or a bone.
static bool find(Mem *m, const DrawSet *set, Text name, const DrawCell *c, V3 *at, DrawReach *r, const char **why) {
    Mem own;
    mem_open(&own);
    int found = 0;
    for (size_t i = 0; i < set->n && !found; i++) {
        const Given *g = &set->given[i];
        const DrawModel *a = g->model;
        V3s p;
        if (draw_part(&own, set, name, i, c, &p) && fx_top(p.p, p.n, at, &r->r)) { r->is = true; found = 1; break; }
        // A bone, or a place on it as a recipe says one: `head+0,.1,.12`, `spine_04:.5@0`. It goes with the bone.
        size_t end = 0;
        uint32_t j;
        while (end < name.n && !strchr("+:@", name.p[end])) end++;
        if (!a->body || !a->body->joint || !a->body->joint(a->of, (Text){name.p, end}, &j)) continue;
        Xf xf = draw_place(g, c);
        r->is = false;
        found = 1;
        if (end == name.n) *at = a->body->bone(a->of, pose(g, set->clips[i], c), j);
        else if (!a->body->mount(a->of, pose(g, set->clips[i], c), name, j, at, m, why)) found = -1;
        *at = xf_point(&xf, *at);
    }
    mem_close(&own);
    return found ? found > 0 : no_such(m, set, name, why);
}
bool draw_placed(Mem *m, const DrawSet *all, const MoodSpot *s, const DrawCell *c, V3 *at, DrawReach *r, const char **why) {
    DrawReach none;
    if (!r) r = &none;
    *r = (DrawReach){0};
    if (!s->of) { *at = s->at; return true; }
    if (!find(m, all, text(s->of), c, at, r, why)) return false;
    *at = add(*at, s->at);
    return true;
}
/// Where a halo goes when it is not said: behind a figure's head, or behind the top of anything else.
bool draw_halo(Mem *m, const DrawSet *all, const HaloAsk *h, const DrawCell *c, float tall, V3 *at, float *r, const char **why) {
    static const char *const HEADS[] = {"head", "Head", "mixamorig:Head", "DEF-spine.006", "neck_01"};
    *r = h->r.is ? h->r.x : tall * .155f;
    if (h->placed) return draw_placed(m, all, &h->at, c, at, NULL, why);
    DrawReach none;
    for (size_t i = 0; i < all->n; i++) {
        if (!all->given[i].ask.seen) continue;
        for (size_t k = 0; k < 5; k++) {
            if (!draw_joint(all->given[i].model, text(HEADS[k]))) continue;
            DrawSet one = {all->kit, &all->given[i], all->clips, 1};           // the first one's clip, whichever this is: so the Rust has it
            if (!find(m, &one, text(HEADS[k]), c, at, &none, why)) return false;
            *at = add(*at, v3(0.f, tall * .055f, tall * .045f));
            return true;
        }
    }
    for (size_t i = 0; i < all->n; i++) {
        if (!all->given[i].ask.seen) continue;
        if (!find(m, all, text(all->given[i].ask.of), c, at, &none, why)) return false;
        *at = add(*at, v3(0.f, tall * .07f, -tall * .09f));
        return true;
    }
    *why = "nothing in the picture is seen";
    return false;
}

// ---- what the camera is told to fill the picture with
/// Whether a bone's name means the head, however it is written: `moved::plain` of src/rig, as far as that.
static bool head(Text name) {
    static const char *const NOTHING[] = {"l", "left", "r", "right", "def", "bip01", "bip001"};
    size_t from = name.n;
    while (from > 0 && name.p[from - 1] != ':' && name.p[from - 1] != '|') from--;
    if (name.n - from >= 9 && !memcmp(name.p + from, "mixamorig", 9)) from += 9;
    char word[8], all[5];
    size_t n = 0, many = 0;                                                // of one word, and of all, their digits left out; more than fits is no head
    for (size_t i = from; i <= name.n; i++) {
        unsigned char c = i < name.n ? (unsigned char)name.p[i] : '_', was = i > from ? (unsigned char)name.p[i - 1] : ' ';
        bool high = c >= 'A' && c <= 'Z', letter = high || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9');
        if (!letter || (high && was >= 'a' && was <= 'z')) {
            bool is_ = n > 0;
            for (size_t k = 0; k < sizeof NOTHING / sizeof *NOTHING; k++) if (n < sizeof word && strlen(NOTHING[k]) == n && !memcmp(NOTHING[k], word, n)) is_ = false;
            for (size_t k = 0; is_ && k < n && k < sizeof word; k++) if (word[k] < '0' || word[k] > '9') { if (many < sizeof all) all[many] = word[k]; many++; }
            if (is_ && n >= sizeof word) return false;
            n = 0;
        }
        if (letter) { if (n < sizeof word) word[n] = (char)(high ? c + 32 : c); n++; }
    }
    return many == 4 && !memcmp(all, "head", 4);
}
/// What a camera on a head looks at: the height of its eyes, for its bone is at the neck and one looks up its nose from there. Close by it is
/// the place between them, and as more is shown the middle of the skull behind.
static bool eyes(Mem *m, const DrawSet *all, Text name, float r, const DrawCell *c, V3 *out) {
    if (!head(name)) return false;
    for (size_t i = 0; i < all->n; i++) {
        const Given *g = &all->given[i];
        uint32_t j;
        V3s own;
        if (!g->model->body || !g->model->body->joint || !g->model->body->joint(g->model->of, name, &j) || !draw_part(m, all, T("Eye"), i, c, &own)) continue;
        Box3 b = draw_box(own.p, own.n);
        Xf xf = draw_place(g, c);
        V3 between = mul(add(b.lo, b.hi), .5f), bone = xf_point(&xf, g->model->body->bone(g->model->of, pose(g, all->clips[i], c), j));
        V3 back = sub(v3(bone.c[0], bone.c[1], between.c[2]), between);
        *out = add(between, mul(back, withinf((r - .06f) / mostf(len(back), 1e-6f), 0.f, 1.f)));
        return true;
    }
    return false;
}
bool draw_close(Mem *m, const DrawSet *all, const EyeAsk *view, float tall, const DrawCell *cells, size_t n, const V3s *points, V3s *out, const char **why) {
    const MoodSpot *s = &view->on;
    *out = (V3s){0};
    for (size_t i = 0; i < n; i++) {
        V3s own = {0}, there = {0};
        bool has = s->of && draw_part_any(m, all, text(s->of), &cells[i], &own);
        if (has && !view->near.is) { for (size_t k = 0; k < own.n; k++) PUSH(m, *out, own.p[k]); continue; }
        // So far round the middle of it, whatever is there.
        float r = view->near.is ? view->near.x : tall * .12f;
        V3 p;
        if (has) { Box3 b = draw_box(own.p, own.n); p = mul(add(b.lo, b.hi), .5f); }
        else if (!(s->of && !NOT_ALIKE(s->at) && eyes(m, all, text(s->of), r, &cells[i], &p)) && !draw_placed(m, all, s, &cells[i], &p, NULL, why)) return false;
        for (size_t k = 0; k < points->n; k++) if (len(sub(points->p[k], p)) < r) PUSH(m, there, points->p[k]);
        if (there.n < 12) for (int k = 0; k < 6; k++) { V3 q = p; q.c[k / 2] += k % 2 == 0 ? r : -r; PUSH(m, *out, q); }
        for (size_t k = 0; k < there.n; k++) PUSH(m, *out, there.p[k]);
    }
    return true;
}
