// See set.h. The set's own way through; icons, portraits and cards.
#include "make/in.h"
#include "sheet2d/in.h"

// ---- what is asked
bool deck_set_failed(DeckJob *j, const char *why) { j->no = folder_fail(j->m, why); return false; }
void deck_set_note(DeckJob *j, Notes *l, const char *what) {
    for (size_t i = 0; i < l->n; i++) if (!strcmp(l->p[i], what)) return;
    PUSH(j->m, *l, ask_say(j->m, "%s", what));
}
bool deck_set_said(const DeckJob *j, const char *k) { return json_get(j->said, k)->kind != JSON_NULL; }
void deck_set_num(Mem *m, Doc *d, const char *k, double x) { stuff_doc_set(m, d, k, stuff_doc_real(m, x)); }
void deck_set_nums(Mem *m, Doc *d, const char *k, const float *x, size_t n) { Doc *l = stuff_doc_list(m); for (size_t i = 0; i < n; i++) stuff_doc_add(m, l, stuff_doc_real(m, (double)x[i])); stuff_doc_set(m, d, k, l); }
static const char *word(Mem *m, const Json *j) { return j->kind == JSON_TEXT ? ask_say(m, "%.*s", (int)j->n, j->text) : NULL; }

/// SM_Axe is Axe; of a file or a recipe its own name.
static const char *plain(Mem *m, const char *of) {
    static const char *const BEFORE[] = {"SM_", "SK_", "T_"};
    const char *from = strrchr(of, '/'), *dot = strrchr(of, '.');
    from = from ? from + 1 : of;
    size_t n = dot && dot > from ? (size_t)(dot - from) : strlen(from);
    for (size_t i = 0; i < 3; i++) { const size_t k = strlen(BEFORE[i]); if (n > k && !strncmp(from, BEFORE[i], k)) { from += k; n -= k; break; } }
    char *out = mem_grow(m, NULL, &(size_t){0}, n + 1, 1);
    // A name in Godot's files stands in quotes, and a - tells a clip from its way.
    for (size_t i = 0; i < n; i++) out[i] = strchr("\"\\\n\r\t-&^", from[i]) && from[i] ? '_' : from[i];
    return out;
}
DeckThings deck_set_things(DeckJob *j) {
    const Json *of = json_get(j->said, "of");
    DeckThings out = {0};
    const bool many = of->kind == JSON_LIST;
    for (size_t i = 0; i < (many ? of->n : of->kind == JSON_NULL ? 0 : 1); i++) {
        const Json *is = many ? &of->list[i] : of, *figure = json_get(is, "figure");
        const char *called = is->kind == JSON_TEXT ? word(j->m, is) : figure->kind == JSON_TEXT ? word(j->m, figure) : word(j->m, json_get(is, "of"));
        DeckThing t = {is, &AT(j->a->ones, i), NULL, called && !strncmp(called, "SK_", 3), DOLL_NOT};
        t.name = t.own->name ? t.own->name : plain(j->m, called ? called : "picture");
        // Two of one name are told apart: their clips, their looks.
        size_t twice = 1;
        const char *first = t.name;
        for (size_t k = 0; k < out.n; k++) if (!strcmp(out.p[k].name, t.name)) { t.name = ask_say(j->m, "%s_%zu", first, ++twice); k = (size_t)-1; }
        PUSH(j->m, out, t);
    }
    return out;
}
const RRecipe *deck_set_recipe(DeckJob *j, const char *rel) {
    Bytes b;
    const char *why;
    const RRecipe *r;
    AskWrong w = {0};
    if (folder_figure(rel) || !folder_read(j->m, j->t->root, rel, &b, &why) || utf8_good(b.p, b.n) != b.n) return NULL;
    return j->t->maker->recipe(j->t->maker->of, j->m, rel, (const char *)b.p, b.n, &r, &w) ? r : NULL;
}
Doc *deck_set_thing(Mem *m, const DeckThing *of) {
    if (of->is->kind == JSON_OBJECT) return stuff_doc(m, of->is);
    Doc *d = stuff_doc_object(m);
    stuff_doc_set(m, d, "of", stuff_doc(m, of->is));
    return d;
}
Doc *deck_set_ask(DeckJob *j, Mem *m, const DeckThing *of) {
    static const char *const NOT[] = {"of", "out", "size", "relief"};
    Doc *d = stuff_doc(m, j->said);
    for (size_t i = 0; i < sizeof NOT / sizeof *NOT; i++) stuff_doc_take(d, NOT[i]);
    stuff_doc_set(m, d, "path", stuff_doc_text(m, j->rel));
    if (of) { Doc *l = stuff_doc_list(m); stuff_doc_add(m, l, deck_set_thing(m, of)); stuff_doc_set(m, d, "of", l); }
    return d;
}
void deck_set_sun(DeckJob *j, Mem *m, Doc *ask, float turn) {
    static const char *const LIGHT[] = {"light", "lights", "env", "sky", "mood"};
    for (size_t i = 0; i < sizeof LIGHT / sizeof *LIGHT; i++) if (deck_set_said(j, LIGHT[i])) return;
    const float t = turn * 3.14159265f / 180.f;
    const V3 right = v3(cosf(t), sinf(t), 0.f), to = v3(sinf(t), -cosf(t), 0.f), way = add(add(mul(right, -.55f), mul(to, .42f)), v3(0.f, 0.f, .8f));
    Doc *l = stuff_doc_list(m), *sun = stuff_doc_object(m), *env = stuff_doc_object(m);
    deck_set_nums(m, sun, "sun", way.c, 3);
    deck_set_num(m, sun, "angle", 3.);
    deck_set_num(m, sun, "power", 3.4);
    stuff_doc_set(m, sun, "color", stuff_doc_text(m, "#fff3e0"));
    stuff_doc_add(m, l, sun);
    stuff_doc_set(m, ask, "lights", l);
    stuff_doc_set(m, env, "top", stuff_doc_text(m, "#c9d8ec"));
    stuff_doc_set(m, env, "horizon", stuff_doc_text(m, "#b9bfca"));
    stuff_doc_set(m, env, "ground", stuff_doc_text(m, "#6f675c"));
    deck_set_num(m, env, "power", .95);
    stuff_doc_set(m, ask, "env", env);
}
void deck_set_flat(Mem *m, Doc *ask, float turn, float tilt, const size_t size[2], const float pivot[2], float metre) {
    View v = eye_view();
    V3 w[3];
    v.turn = turn;
    v.tilt = tilt;
    eye_ways(&v, v3(0.f, 0.f, 0.f), w);
    const V3 to = add(mul(w[0], ((float)size[0] / 2.f - pivot[0]) / metre), mul(w[1], (pivot[1] - (float)size[1] / 2.f) / metre));
    Doc *c = stuff_doc_object(m);
    deck_set_num(m, c, "turn", (double)turn);
    deck_set_num(m, c, "tilt", (double)tilt);
    stuff_doc_set(m, c, "flat", stuff_doc_true(m, true));
    deck_set_num(m, c, "across", (double)((float)(size[0] > size[1] ? size[0] : size[1]) / metre));
    deck_set_nums(m, c, "to", to.c, 3);
    stuff_doc_set(m, ask, "camera", c);
}

// ---- asked
const Json *deck_set_written(Mem *m, const Doc *d) {
    Bytes b = folder_text(m, d);
    JsonWrong w;
    Json *j = mem_grow(m, NULL, &(size_t){0}, 1, sizeof *j);
    if (!json_read(m, b.p, b.n, j, &w)) give_up("what was just written is no JSON");
    return j;
}
/// The answer of c/ask, or false with its reason told as this set's.
static bool answered(DeckJob *j, Mem *m, const Json *v, const char *of) {
    const Json *e = json_get(v, "error"), *why = json_get(e, "message");
    if (e->kind != JSON_OBJECT) return true;
    j->no = stuff_doc_copy(j->m, stuff_doc(j->m, deck_set_written(j->m, stuff_doc(m, v))));
    if (of && json_get(e, "at")->kind == JSON_NULL && why->kind == JSON_TEXT) j->no = folder_fail(j->m, ask_say(j->m, "%s: %.*s", of, (int)why->n, why->text));
    return false;
}
static void told(void *of, const V3 *p, size_t n, size_t moments, const Given *given, size_t many) {
    typedef struct { Mem *m; DeckSeen *out; } Seeing;
    const Seeing *s = of;
    s->out->moments = moments;
    SIZED(s->m, s->out->points, n);
    copy(s->out->points.p, p, n * sizeof *p);
    for (size_t i = 0; i < many; i++) for (size_t k = 0; k < given[i].model->clips.n; k++) { DrawClip c = given[i].model->clips.p[k]; c.name = ask_say(s->m, "%s", c.name); PUSH(s->m, s->out->clips, c); }
    for (size_t i = 0; i < many; i++) s->out->body |= !given[i].model->thing;
    for (size_t i = 0; i < many; i++) {
        const Given *g = &given[i];
        if (g->beside || !g->ask.seen) continue;
        const Xf put = draw_place(g, &(DrawCell){0});
        const char *name = g->ask.figure ? g->ask.figure : g->ask.of ? g->ask.of : g->model->name;
        DeckMark k = {.name = ask_say(s->m, "%s", name), .at = xf_point(&put, v3(0.f, 0.f, 0.f)), .lo = v3(FLT_MAX, FLT_MAX, FLT_MAX), .hi = v3(-FLT_MAX, -FLT_MAX, -FLT_MAX), .many = g->many.n ? g->many.n : 1};
        for (size_t q = 0; q < g->model->mesh.at.n && !g->many.n; q++) { const V3 at = xf_point(&put, g->model->mesh.at.p[q]); k.lo = lower(k.lo, at); k.hi = upper(k.hi, at); }
        PUSH(s->m, s->out->marks, k);
    }
}
bool deck_set_seen(DeckJob *j, Mem *m, Doc *ask, DeckSeen *out) {
    struct { Mem *m; DeckSeen *out; } s = {m, out};
    const DrawMeasure measure = {&s, told};
    AskTool t = *j->t;
    Mem own;
    *out = (DeckSeen){0};
    t.measure = &measure;
    mem_open(&own);
    Doc *d = stuff_doc_copy(&own, ask);
    stuff_doc_set(&own, d, "fresh", stuff_doc_true(&own, true));
    stuff_doc_set(&own, d, "name", stuff_doc_text(&own, ask_say(&own, "%s.measure", j->name)));
    const Json *v = deck_set_written(&own, ask_render(&own, &t, deck_set_written(&own, d)));
    const bool good = out->moments > 0;
    if (!good) answered(j, &own, v, NULL);
    mem_close(&own);
    return good;
}
/// A picture out of its file, in light. `number`: what is in it is no colour.
static bool read_print(Mem *m, const Bytes *b, bool number, Print *out, const char **why) {
    Png p;
    Wrong w;
    if (!png_read(m, b->p, b->n, false, &p, &w)) { *why = ask_say(m, "%s", w.why); return false; }
    const size_t many = png_channels(p.kind), step = p.bits / 8u;
    *out = print_empty(m, p.wide, p.high);
    if (many < 2 || !step) { *why = "a picture of another kind than was asked for"; return false; }
    for (size_t y = 0; y < p.high; y++) for (size_t x = 0; x < p.wide; x++) {
        const uint8_t *q = SPAN(p.px, y * p.row + x * many * step, many * step);
        RenderPixel *o = &AT(out->px, y * p.wide + x);
        float c[4] = {0.f, 0.f, 0.f, 1.f};
        // A depth is one number and how much of it is there.
        for (size_t k = 0; k < many; k++) c[many == 2 && k ? 3 : k] = step == 2 ? (float)(q[k * 2] << 8 | q[k * 2 + 1]) / 65535.f : (float)q[k] / 255.f;
        for (int k = 0; k < 3; k++) o->c[k] = (number ? c[k] : material_to_linear(c[k])) * c[3];
        o->c[3] = c[3];
    }
    return true;
}
static bool read_at(DeckJob *j, Mem *m, const Json *path, bool number, Print *out) {
    const char *rel = word(m, path), *why = "it was not written";
    Bytes b;
    if (rel && folder_read(m, j->t->root, rel, &b, &why) && read_print(m, &b, number, out, &why)) return true;
    return deck_set_failed(j, ask_say(j->m, "%s: %s", rel ? rel : "a picture of the set", why));
}
bool deck_set_drawn(DeckJob *j, Mem *m, Doc *ask, size_t by, const char *called, const char *shown, DeckDrawn *out) {
    *out = (DeckDrawn){0};
    stuff_doc_set(m, ask, "bits", stuff_doc_whole(m, 16));
    stuff_doc_set(m, ask, "name", stuff_doc_text(m, ask_say(m, "%s.set.%s", j->name, called)));
    stuff_doc_set(m, ask, "out", stuff_doc_text(m, ask_say(m, ".relay-art/sets/%s/%s.png", j->name, called)));
    if (j->relief) stuff_doc_set(m, ask, "relief", stuff_doc_true(m, true));
    if (j->fresh) stuff_doc_set(m, ask, "fresh", stuff_doc_true(m, true));
    if (!deck_set_said(j, "seconds")) deck_set_num(m, ask, "seconds", 900.);
    // Each of its pixels is the mean of `by` times `by` that were drawn, and so is their noise.
    if (by > 1 && !stuff_doc_get(ask, "noise") && !deck_set_said(j, "samples") && !deck_set_said(j, "draft")) deck_set_num(m, ask, "noise", by > 3 ? .14 : .07);
    const Json *v = out->answer = deck_set_written(m, ask_render(m, j->t, deck_set_written(m, ask)));
    if (!answered(j, m, v, shown) || !read_at(j, m, json_get(v, "path"), false, &out->pic)) return false;
    if (j->relief) {
        double span[2] = {0., 0.};
        if (!read_at(j, m, json_get(v, "normal"), true, &out->normal) || !read_at(j, m, json_get(v, "depth"), true, &out->depth)) return false;
        for (size_t i = 0; i < 2; i++) json_f64(json_at(json_get(v, "depth_span"), i), &span[i]);
        out->deep = (float)(span[1] - span[0]);
    }
    const char *const LISTS[] = {"findings", "notes"};
    for (int k = 0; k < 2; k++) for (size_t i = 0; i < json_get(v, SPOT(LISTS, k))->n && json_get(v, SPOT(LISTS, k))->kind == JSON_LIST; i++) {
        const char *w = word(m, json_at(json_get(v, SPOT(LISTS, k)), i));
        // How it fills its picture is this set's own doing, and nothing to be changed by whoever asked.
        if (w && shown && !strstr(w, "a longer lens")) deck_set_note(j, k ? &j->notes : &j->findings, ask_say(m, "%s: %s", shown, w));
    }
    j->drawn++;
    return true;
}

// ---- finished
size_t deck_set_by(const DeckJob *j, size_t long_) { return j->a->pixel.is ? long_ <= 160 ? 4 : 2 : long_ <= 256 ? 2 : 1; }
Print deck_set_part(Mem *m, const Print *p, size_t x, size_t y, size_t w, size_t h) {
    Print o = print_empty(m, w, h);
    for (size_t r = 0; r < h; r++) copy(SPAN(o.px, r * w, w), SPAN(p->px, (y + r) * p->size[0] + x, w), w * sizeof(RenderPixel));
    return o;
}
void deck_set_cell(DeckJob *j, Mem *m, DeckDrawn *d, size_t by, const DeckOne *own, const char *name, const char *clip, uint32_t frame, const float pivot[2]) {
    const DeckAsk *a = j->a;
    const size_t w = d->pic.size[0] / by, h = d->pic.size[1] / by;
    DeckCell c = {.name = ask_say(j->m, "%s", name), .clip = clip ? ask_say(j->m, "%s", clip) : NULL, .frame = frame, .pivot = {pivot[0], pivot[1]}, .size = {w, h}};
    const float px = (float)by, reach = hypotf((float)d->pic.size[0], (float)d->pic.size[1]);
    if (a->line.is && a->line.ink && d->normal.px.n) {
        // What counts as a break is told by how large all of it is.
        deck_ink(m, &d->pic, &d->normal, &d->depth, d->deep, d->deep * 6.f / mostf(reach, 1.f), a->line.color, mostf(a->line.width * .4f, 1.f) * (a->pixel.is ? 1.f : px));
    }
    if (d->normal.px.n && j->normals) c.normal = print_smaller(j->m, &d->normal, w, h, j->t->threads);
    if (a->pixel.is) {
        // Its colours are found when all of the set are known.
        PUSH(j->m, j->cels, deck_cel(j->m, &d->pic, by));
        PUSH(j->m, j->cells, c);
        return;
    }
    if (a->line.is) deck_outline(m, &d->pic, a->line.color, a->line.width * px);
    if (a->frame.shape == DECK_CARD) d->pic = deck_carded(m, &d->pic, (size_t[2]){j->size[0] * by, j->size[1] * by}, &a->frame, own, px);
    else if (a->frame.shape) d->pic = deck_framed(m, &d->pic, &a->frame, own, px);
    if (a->frame.shape == DECK_CARD) c.size[0] = j->size[0], c.size[1] = j->size[1];
    c.pic = print_smaller(j->m, &d->pic, c.size[0], c.size[1], j->t->threads);
    PUSH(j->m, j->cells, c);
}
/// Pixel art's colours, once there are all of them; each clip by itself in the order of its frames.
static void colored(DeckJob *j) {
    const DeckAsk *a = j->a;
    V3s pal = a->pixel.these;
    float crawl = 0.f;
    size_t pairs = 0;
    if (!pal.n) pal = deck_palette(j->m, j->cels.p, j->cels.n, a->pixel.colors - (a->line.is && a->pixel.colors > 2));
    uint32_t line = 0;
    if (a->line.is) {
        // The line's colour is one of the palette where one was given: the nearest.
        const DeckLab want = deck_lab(a->line.color);
        float best = FLT_MAX;
        for (size_t i = 0; i < pal.n && a->pixel.these.n; i++) { const DeckLab c = deck_lab(pal.p[i]); float d = 0.f; for (int k = 0; k < 3; k++) d += (c.c[k] - want.c[k]) * (c.c[k] - want.c[k]); if (d < best) best = d, line = (uint32_t)i + 1; }
        if (!line) { V3s more = {0}; for (size_t i = 0; i < pal.n; i++) PUSH(j->m, more, pal.p[i]); PUSH(j->m, more, a->line.color); pal = more; line = (uint32_t)pal.n; }
    }
    // The line is for lines: nothing else is given its colour because it is near, or an eye would run into one.
    V3s inner = pal;
    if (line && !a->pixel.these.n) inner.n--;
    Ids was = {0};
    for (size_t i = 0; i < j->cells.n; i++) {
        DeckCell *c = &j->cells.p[i];
        const bool goes_on = i && c->clip && j->cells.p[i - 1].clip && !strcmp(c->clip, j->cells.p[i - 1].clip);
        const Ids is = deck_colored(j->m, &AT(j->cels, i), &inner, &a->pixel, goes_on ? &j->cels.p[i - 1] : NULL, goes_on ? &was : NULL);
        if (goes_on) { crawl += deck_crawl(&j->cels.p[i - 1], &was, &j->cels.p[i], &is); pairs++; }
        Ids all = {0};
        SIZED(j->m, all, is.n);
        copy(all.p, is.p, is.n * sizeof *is.p);
        if (line) deck_pixel_line(&all, c->size, line);
        c->pic = deck_colors(j->m, &j->cels.p[i], &all, &pal);
        if (c->normal.px.n) for (size_t k = 0; k < all.n; k++) {
            RenderPixel *n = &AT(c->normal.px, k);
            const float by = all.p[k] && n->c[3] > 1e-3f ? 1.f / n->c[3] : 0.f;
            for (int q = 0; q < 3; q++) n->c[q] = by > 0.f ? n->c[q] * by : all.p[k] ? (q == 2 ? 1.f : .5f) : 0.f;
            n->c[3] = all.p[k] ? 1.f : 0.f;
        }
        was = is;
    }
    j->told.palette = pal;
    if (pairs) { if (!j->told.more) j->told.more = stuff_doc_object(j->m); deck_set_num(j->m, j->told.more, "crawl", round((double)(crawl / (float)pairs) * 1e4) / 1e4); }
}

// ---- a thing by itself: how it is held
typedef struct { double m[3][3]; } Turn;                   // rows: right, away, up of the picture
static Turn after(const Turn *a, const Turn *first) { Turn o = {{{0.}}}; for (int i = 0; i < 3; i++) for (int k = 0; k < 3; k++) for (int q = 0; q < 3; q++) o.m[i][k] += a->m[i][q] * first->m[q][k]; return o; }
static Turn round_of(int axis, double degrees) {
    const Xf x = xf_turn(axis, degrees);
    Turn o;
    for (int i = 0; i < 3; i++) for (int k = 0; k < 3; k++) o.m[i][k] = x.m[i][k];
    return o;
}
/// A long thing goes across its picture from corner to corner, its end up at the right and its broad side to the eye; one that lies flat is held up
/// to it; what stands is seen a little from the side and from above. A camera at the front, level, sees it so.
static Turn held(const DeckSeen *s, const char *pose, const size_t size[2], bool *slanting) {
    V3 lo = v3(FLT_MAX, FLT_MAX, FLT_MAX), hi = v3(-FLT_MAX, -FLT_MAX, -FLT_MAX);
    for (size_t i = 0; i < s->points.n; i++) lo = lower(lo, s->points.p[i]), hi = upper(hi, s->points.p[i]);
    const V3 e = sub(hi, lo);
    int by[3] = {0, 1, 2};
    for (int i = 0; i < 2; i++) for (int k = 0; k < 2 - i; k++) if (e.c[by[k]] < e.c[by[k + 1]]) { const int t = by[k]; by[k] = by[k + 1]; by[k + 1] = t; }
    const float aspect = (float)size[0] / (float)size[1];
    const bool stands = by[0] == 2 && lo.c[2] > -.03f * e.c[2] && e.c[2] < 9.f * e.c[by[1]], long_ = e.c[by[0]] > 1.9f * e.c[by[1]];
    *slanting = pose ? !strcmp(pose, "diagonal") : long_ && !stands && !s->body;
    const bool level = pose && !strcmp(pose, "level");
    if (*slanting || level) {
        // The long way goes up, the thin one away from the eye.
        double ways[3][3] = {{0.}};
        const int a = by[0], b = by[2];
        ways[2][a] = a == 1 ? -1. : 1.;
        ways[1][b] = b == 2 ? -1. : b == 0 && a == 2 ? -1. : 1.;
        // The third so that nothing is mirrored: right = away x up.
        double away[3], up[3];
        for (int i = 0; i < 3; i++) away[i] = ways[1][i], up[i] = ways[2][i];
        for (int i = 0; i < 3; i++) ways[0][i] = away[(i + 1) % 3] * up[(i + 2) % 3] - away[(i + 2) % 3] * up[(i + 1) % 3];
        Turn t;
        for (int i = 0; i < 3; i++) for (int k = 0; k < 3; k++) t.m[i][k] = ways[i][k];
        const Turn side = round_of(2, level ? 0. : 24.), lean = round_of(1, level ? 90. : aspect > 1.4f ? 90. - (double)(atanf(1.f / aspect) * 57.29578f) * .4 : aspect < .7f ? (double)(atanf(aspect) * 57.29578f) * .4 : 45.);
        t = after(&side, &t);
        return after(&lean, &t);
    }
    const bool lies = !s->body && e.c[2] < .35f * leastf(e.c[0], e.c[1]);
    const Turn turn = round_of(2, -28.), tilt = round_of(0, lies ? 52. : s->body ? 8. : 18.);
    return after(&tilt, &turn);
}
/// The turns a thing's `rot` has: about x, then y, then z.
static void turns_of(const Turn *t, float out[3]) {
    const double k = 180. / 3.14159265358979323846;
    out[0] = (float)(atan2(t->m[2][1], t->m[2][2]) * k);
    out[1] = (float)(asin(within(-t->m[2][0], -1., 1.)) * k);
    out[2] = (float)(atan2(t->m[1][0], t->m[0][0]) * k);
}
static V3 posed(const Turn *t, V3 p) { V3 o; for (int i = 0; i < 3; i++) o.c[i] = (float)(t->m[i][0] * (double)p.c[0] + t->m[i][1] * (double)p.c[1] + t->m[i][2] * (double)p.c[2]); return o; }

typedef struct { bool own, face, slants; float rot[3], wide, high, tall; const char *idle; } Held;
static bool sides(DeckJob *j) {
    const DeckAsk *a = j->a;
    Mem *m = j->m;
    const DeckThings all = deck_set_things(j);
    if (!all.n) return deck_set_failed(j, ask_say(m, "say what is on them: of=[\"SM_Axe\", \"SM_Bow\"]"));
    LIST(Held, Helds);
    Helds helds = {0};
    size_t art[2] = {j->size[0], j->size[1]}, win[4];
    if (a->kind == DECK_CARDS) { deck_window(j->size, win); art[0] = win[2]; art[1] = win[3]; }
    const size_t by = deck_set_by(j, art[0] > art[1] ? art[0] : art[1]);
    const float slim = (float)(art[0] < art[1] ? art[0] : art[1]);
    float across = 0.f;
    // How each is held, and how large they are beside each other.
    for (size_t i = 0; i < all.n; i++) {
        const DeckThing *t = &all.p[i];
        Held h = {0};
        Mem own;
        DeckSeen seen;
        mem_open(&own);
        Doc *ask = deck_set_ask(j, &own, t);
        const bool good = deck_set_seen(j, &own, ask, &seen);
        if (good) {
            V3 lo = v3(FLT_MAX, FLT_MAX, FLT_MAX), hi = v3(-FLT_MAX, -FLT_MAX, -FLT_MAX);
            // Whoever says how it is turned or looked at has said it.
            h.own = deck_set_said(j, "camera") || (t->is->kind == JSON_OBJECT && (json_get(t->is, "rot")->kind != JSON_NULL || json_get(t->is, "yaw")->kind != JSON_NULL || json_get(t->is, "rest")->kind != JSON_NULL));
            h.face = seen.body && (a->kind == DECK_PORTRAITS || a->kind == DECK_CARDS) && !t->own->pose;
            for (size_t k = 0; k < seen.points.n; k++) h.tall = mostf(h.tall, seen.points.p[k].c[2]);
            const Turn r = held(&seen, t->own->pose, art, &h.slants);
            if (!h.own) turns_of(&r, h.rot);
            for (size_t k = 0; k < seen.points.n; k++) { const V3 p = h.own ? seen.points.p[k] : posed(&r, seen.points.p[k]); lo = lower(lo, p); hi = upper(hi, p); }
            h.wide = hi.c[0] - lo.c[0];
            h.high = hi.c[2] - lo.c[2];
            const float need = mostf(h.wide / (float)art[0], h.high / (float)art[1]) * (float)(art[0] > art[1] ? art[0] : art[1]);
            across = mostf(across, need);
            // With its arms down, where it has a clip in which they are.
            for (size_t k = 0; k < seen.clips.n; k++) if (!strcmp(seen.clips.p[k].name, "Idle")) h.idle = "Idle";
            PUSH(m, helds, h);
        }
        mem_close(&own);
        if (!good) return false;
    }
    for (size_t i = 0; i < all.n; i++) {
        const DeckThing *t = &all.p[i];
        const Held *h = &AT(helds, i);
        Mem own;
        DeckDrawn d;
        mem_open(&own);
        Doc *ask = deck_set_ask(j, &own, t), *thing = AT(stuff_doc_get(ask, "of")->of, 0).is, *c = stuff_doc_get(ask, "camera") ? stuff_doc_get(ask, "camera") : stuff_doc_object(&own);
        const float line = a->line.is && !a->pixel.is ? a->line.width * 2.2f / slim : a->line.is ? 2.2f / slim : 0.f;
        if (h->idle && !stuff_doc_get(thing, "clip")) stuff_doc_set(&own, thing, "clip", stuff_doc_text(&own, h->idle));
        if (h->face && !deck_set_said(j, "camera")) {
            // A head and what shoulders go in, a little from the side.
            stuff_doc_set(&own, c, "on", stuff_doc_text(&own, "head"));
            deck_set_num(&own, c, "near", (double)(h->tall * (a->kind == DECK_CARDS ? .17f : .150f)));
            deck_set_num(&own, c, "turn", 22.);
            deck_set_num(&own, c, "tilt", 3.);
            stuff_doc_set(&own, ask, "camera", c);
        } else if (!deck_set_said(j, "camera")) {
            // From corner to corner it would stick out of a round plate.
            float fill = !a->frame.shape ? .94f : a->frame.shape == DECK_CARD ? .84f : a->frame.shape == DECK_SQUARE ? .76f : h->slants ? .56f : a->frame.shape == DECK_DIAMOND ? .5f : .64f;
            fill = mostf(fill - line, .2f);
            deck_set_num(&own, c, "turn", 0.);
            deck_set_num(&own, c, "tilt", 0.);
            if (!h->own) deck_set_nums(&own, thing, "rot", h->rot, 3);
            else { deck_set_num(&own, c, "turn", 28.); deck_set_num(&own, c, "tilt", 18.); }
            if (a->same) { stuff_doc_set(&own, c, "flat", stuff_doc_true(&own, true)); deck_set_num(&own, c, "across", (double)(across / fill)); }
            else deck_set_num(&own, c, "fill", (double)fill);
            stuff_doc_set(&own, ask, "camera", c);
        }
        if (!deck_set_said(j, "light") && !deck_set_said(j, "lights") && !deck_set_said(j, "env") && !deck_set_said(j, "sky") && !deck_set_said(j, "mood")) stuff_doc_set(&own, ask, "light", stuff_doc_text(&own, h->face ? "soft" : "icon"));
        if (!deck_set_said(j, "exposure") && !h->face) deck_set_num(&own, ask, "exposure", .35);
        const float size[2] = {(float)(art[0] * by), (float)(art[1] * by)};
        deck_set_nums(&own, ask, "size", size, 2);
        const bool good = deck_set_drawn(j, &own, ask, by, t->name, t->name, &d);
        if (good) deck_set_cell(j, &own, &d, by, t->own, t->name, NULL, 0, (float[2]){(float)j->size[0] / 2.f, (float)j->size[1] / 2.f});
        mem_close(&own);
        if (!good) return false;
    }
    return true;
}

// ---- all of it
typedef struct { const char *path; Bytes b; } File;
LIST(File, Files);
/// What an agent is shown: small ones larger, each pixel a square.
static Bytes looked(DeckJob *j, const Bytes *rgba, const size_t size[2], size_t shown[2]) {
    enum { SHOWN = 768 };
    const size_t long_ = size[0] > size[1] ? size[0] : size[1], by = long_ * 2 <= SHOWN ? SHOWN / long_ : 1;
    Print p = print_empty(j->m, size[0] * by, size[1] * by);
    for (size_t y = 0; y < p.size[1]; y++) for (size_t x = 0; x < p.size[0]; x++) {
        const uint8_t *q = SPAN(*rgba, (y / by * size[0] + x / by) * 4, 4);
        const float a = (float)q[3] / 255.f;
        RenderPixel *o = &AT(p.px, y * p.size[0] + x);
        for (int k = 0; k < 3; k++) o->c[k] = material_to_linear((float)q[k] / 255.f) * a;
        o->c[3] = a;
    }
    return ask_shown(j->m, &p, SHOWN, j->t->threads, shown);
}
static Doc *put_out(DeckJob *j) {
    Mem *m = j->m;
    const DeckAsk *a = j->a;
    Files files = {0};
    const char *why, *base = strrchr(j->out, '/');
    const bool grid = a->kind == DECK_ICONS || a->kind == DECK_PORTRAITS || a->kind == DECK_CARDS || a->kind == DECK_TILES || a->kind == DECK_MAP;
    base = base ? base + 1 : j->out;
    if (a->pixel.is) colored(j);
    if ((why = deck_pack(m, &j->cells, a->gap, !grid, j->told.size))) return folder_fail(m, ask_say(m, "%s: a smaller size, fewer clips, ways or fps, or a set each", why));
    j->told.cells = &j->cells;
    j->told.name = j->name;
    j->told.image = base;
    j->told.ask = a;
    const Bytes rgba = deck_sheet(m, &j->cells, j->told.size, a->pixel.is, false, j->t->threads);
    PUSH(m, files, ((File){j->out, deck_png(m, &rgba, j->told.size)}));
    if (j->normals) { const Bytes n = deck_sheet(m, &j->cells, j->told.size, a->pixel.is, true, j->t->threads); PUSH(m, files, ((File){folder_beside(m, j->out, ".normal.png"), deck_png(m, &n, j->told.size)})); }
    const Bytes json = deck_json(m, &j->told);
    PUSH(m, files, ((File){folder_beside(m, j->out, ".json"), json}));
    if (a->godot && a->kind != DECK_MAP) {
        const char *tres = folder_beside(m, j->out, ".tres"), *file = strrchr(tres, '/');
        PUSH(m, files, ((File){tres, deck_tres(m, &j->told)}));
        const Bytes scene = a->kind == DECK_TILES ? (Bytes){0} : deck_tscn(m, &j->told, file ? file + 1 : tres);
        if (scene.n) PUSH(m, files, ((File){folder_beside(m, j->out, ".tscn"), scene}));
    }
    if (a->unreal && a->kind != DECK_MAP) PUSH(m, files, ((File){folder_beside(m, j->out, ".paper2dsprites"), json}));
    for (size_t i = 0; i < j->cells.n && a->apart; i++) {
        DeckCells one = {0};
        DeckCell c = j->cells.p[i];
        for (int k = 0; k < 2; k++) c.at[k] = c.off[k] = 0, c.cut[k] = c.size[k];
        c.as = 0;
        PUSH(m, one, c);
        const Bytes b = deck_sheet(m, &one, c.size, a->pixel.is, false, 1);
        PUSH(m, files, ((File){folder_beside(m, j->out, ask_say(m, "/%s.png", c.name)), deck_png(m, &b, c.size)}));
    }
    size_t shown[2];
    const char *see = ask_say(m, ".relay-art/views/%s.set.png", j->name);
    PUSH(m, files, ((File){see, looked(j, &rgba, j->told.size, shown)}));
    Doc *v = stuff_doc_object(m), *l = stuff_doc_list(m);
    for (size_t i = 0; i < files.n; i++) {
        if (!folder_write(m, j->t->root, files.p[i].path, files.p[i].b.p, files.p[i].b.n, &why)) return folder_fail(m, why);
        if (i && i + 1 < files.n && !strstr(files.p[i].path, ask_say(m, "%.*s/", (int)(strlen(j->out) - 4), j->out))) stuff_doc_add(m, l, stuff_doc_text(m, files.p[i].path));
    }
    stuff_doc_set(m, v, "name", stuff_doc_text(m, j->name));
    stuff_doc_set(m, v, "set", stuff_doc_text(m, deck_kinds[a->kind]));
    stuff_doc_set(m, v, "path", stuff_doc_text(m, j->out));
    stuff_doc_set(m, v, "files", l);
    if (a->apart) stuff_doc_set(m, v, "apart", stuff_doc_text(m, ask_say(m, "%.*s/", (int)(strlen(j->out) - 4), j->out)));
    stuff_doc_set(m, v, "width", stuff_doc_whole(m, j->told.size[0]));
    stuff_doc_set(m, v, "height", stuff_doc_whole(m, j->told.size[1]));
    stuff_doc_set(m, v, "pictures", stuff_doc_whole(m, j->cells.n));
    size_t twice = 0;
    for (size_t i = 0; i < j->cells.n; i++) twice += j->cells.p[i].as != i;
    if (twice) stuff_doc_set(m, v, "alike", stuff_doc_whole(m, twice));
    const float cell[2] = {(float)j->cells.p[0].size[0], (float)j->cells.p[0].size[1]};
    deck_set_nums(m, v, "cell", cell, 2);
    if (j->told.clips.n || a->kind == DECK_TILES) deck_set_nums(m, v, "pivot", j->cells.p[0].pivot, 2);
    if (j->told.metre > 0.f) deck_set_num(m, v, "pixels_per_metre", round((double)j->told.metre * 1e3) / 1e3);
    if (j->told.clips.n) {
        Doc *c = stuff_doc_list(m);
        for (size_t i = 0; i < j->told.clips.n; i++) stuff_doc_add(m, c, stuff_doc_text(m, j->told.clips.p[i].name));
        stuff_doc_set(m, v, "animations", c);
    }
    for (size_t i = 0; j->told.more && i < j->told.more->of.n; i++) stuff_doc_set(m, v, ask_say(m, "%.*s", (int)j->told.more->of.p[i].len, j->told.more->of.p[i].key), j->told.more->of.p[i].is);
    if (j->told.palette.n) stuff_doc_set(m, v, "colors", stuff_doc_whole(m, j->told.palette.n));
    stuff_doc_set(m, v, "preview", stuff_doc_text(m, see));
    stuff_doc_set(m, v, "tokens", stuff_doc_whole(m, (shown[0] * shown[1] + 749) / 750));
    return v;
}
static void listed(DeckJob *j, Doc *v, const char *k, const Notes *l, size_t most_, bool always) {
    Doc *d = stuff_doc_list(j->m);
    for (size_t i = 0; i < l->n && i < most_; i++) stuff_doc_add(j->m, d, stuff_doc_text(j->m, l->p[i]));
    if (l->n > most_) stuff_doc_add(j->m, d, stuff_doc_text(j->m, ask_say(j->m, "and %zu more", l->n - most_)));
    if (l->n || always) stuff_doc_set(j->m, v, k, d);
}
Doc *deck_made(Mem *m, const AskTool *t, const char *rel, const char *name, const Doc *said, bool fresh) {
    static const size_t SIZES[DECK_KINDS][2] = {{128, 128}, {256, 256}, {256, 368}, {0, 0}, {128, 64}, {0, 0}, {1024, 1024}};
    const double begun = shoot_now();
    Star *s = star_open(m, NULL);
    DeckAsk a;
    Json rest;
    if (!deck_read(s, deck_set_written(m, said), &a, &rest)) { const Text no = star_wrong(s)->why; return folder_fail(m, ask_say(m, "%.*s", (int)no.n, no.p)); }
    DeckJob j = {.m = m, .t = t, .rel = rel, .said = &rest, .a = &a, .fresh = fresh};
    const Json *size = json_get(&rest, "size");
    double x, y;
    if (json_f64(size, &x)) j.size[0] = j.size[1] = place(x);
    else if (json_f64(json_at(size, 0), &x) && json_f64(json_at(size, 1), &y)) j.size[0] = place(x), j.size[1] = place(y);
    else for (int k = 0; k < 2; k++) j.size[k] = SIZES[a.kind][k];
    j.normals = deck_set_said(&j, "relief") && json_get(&rest, "relief")->kind != JSON_FALSE;
    j.relief = j.normals || (a.line.is && a.line.ink) || a.kind == DECK_DOLL;
    j.name = name ? plain(m, name) : ask_say(m, "%s_%s", plain(m, rel), deck_kinds[a.kind]);
    const char *out = word(m, json_get(&rest, "out")), *real, *why;
    j.out = out ? out : ask_say(m, ".relay-art/renders/%s.png", j.name);
    if (!folder_inside(m, t->root, j.out, &real, &why) || !folder_ours(m, t->root, folder_beside(m, j.out, ".json"), "meta", &why)) return folder_fail(m, why);
    Doc *v = NULL;
    if (a.kind == DECK_MAP ? deck_set_map(&j) : a.kind == DECK_TILES ? deck_set_tiles(&j) : a.kind == DECK_SPRITES || a.kind == DECK_DOLL ? deck_set_moves(&j) : sides(&j)) v = put_out(&j);
    if (!v) return j.no;
    if (stuff_doc_get(v, "error")) return v;
    listed(&j, v, "notes", &j.notes, 8, false);
    listed(&j, v, "findings", &j.findings, 12, true);
    deck_set_num(m, v, "ms", round((shoot_now() - begun) * 1e3));
    return v;
}
