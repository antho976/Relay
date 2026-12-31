// One picture of a sheet: lit by the path tracer, a few rays a pixel and smoothed unless the clean one is asked for; all else by c/sight, in hundredths of a second.
#include "onlook/in.h"

const char *const onlook_lights[ONLOOK_LIGHTS] = {"neutral", "day", "night"};
const char *const onlook_shows[ONLOOK_SHOWS] = {"lit", "clay", "color", "normals", "texels"};
// The neutral light is so bright that a flat rough side towards it has about the colour it was given: a third brighter pale fur came out as cream.
const uint8_t onlook_greys[ONLOOK_LIGHTS][2] = {{120, 168}, {122, 137}, {44, 52}};

static SeePhoto photo_of(Mem *m, const Print *p, unsigned threads) {
    SeePhoto o = {.w = p->size[0], .h = p->size[1]};
    const Bytes b = print_rgba8(m, p, threads);
    SIZED(m, o.px, o.w * o.h);
    copy((uint8_t *)o.px.p, b.p, o.px.n * sizeof *o.px.p);
    return o;
}
/// One grey, or that with the relief of its pictures on it: what they add to its form.
static Materials greys_of(Mem *m, const OnlookModel *a, bool relief) {
    Materials o = {0};
    for (size_t i = 0; i < a->clay.n; i++) {
        Material x = a->clay.p[i];
        if (relief) { x.normal_map = AT(a->lit, i).normal_map; x.bump = a->lit.p[i].bump; }
        PUSH(m, o, x);
    }
    return o;
}
static bool traced(Onlook *o, OnlookModel *a, const OnlookEye *e, const size_t size[2], OnlookHow how, SeePhoto *out, OnlookDrawn *said) {
    static const char *const LIGHTS[ONLOOK_LIGHTS] = {"\"product\",\"exposure\":-0.27", "\"day\",\"exposure\":-0.15", "\"night\",\"exposure\":0"};
    Mem *m = o->m;
    Json j;
    JsonWrong w;
    Ask ask;
    const bool below = e->from.c[2] < a->lo.c[2];
    const char *t = SAY("{\"of\":\"it\",\"light\":%s,\"tone\":\"neutral\",\"background\":\"%s\",\"floor\":%s,\"size\":[%zu,%zu],\"samples\":%d,\"noise\":%s,\"bloom\":0.06,\"denoise\":true%s}", SPOT(LIGHTS, how.light), how.light == ONLOOK_NIGHT ? "#1d2027" : "#6d6d6f",
        below ? "false" : "\"shadow\"", size[0], size[1], how.clean ? 128 : (a->glassy || (a->glass && how.near)) && how.show == ONLOOK_LIT ? 16 : 10, how.clean ? "0.03" : "0", how.clean ? "" : ",\"draft\":true");
    if (!json_read(m, t, strlen(t), &j, &w)) { o->why = SAY("%s", w.why); return false; }
    if (!ask_read(o->star, &j, &ask)) { { const Text t = star_wrong(o->star)->why; o->why = SAY("%.*s", (int)t.n, t.p); } return false; }
    View *v = &ask.camera.view;
    *v = eye_view();
    v->from = (MaybeV3){true, e->from};
    v->to = (MaybeV3){true, e->to};
    v->roll = e->roll;
    v->lens = e->lens;
    copy(ask.part, e->part, sizeof ask.part);
    ask.whole[0] = (float)size[0] / (e->part[2] - e->part[0]);
    ask.whole[1] = (float)size[1] / (e->part[3] - e->part[1]);
    if (!o->k->ready) { scene_tables(&o->k->tables); o->k->ready = true; }
    const DrawKit kit = {.star = o->star, .tables = &o->k->tables, .threads = o->with->threads, .stop = o->with->stop, .shelf = o->with->shelf};
    Materials looks = a->lit;
    if (how.show != ONLOOK_LIT) looks = greys_of(m, a, how.show == ONLOOK_NORMALS);
    const Given g = {.model = a->hairs && how.show == ONLOOK_LIT && !how.strips ? a->hairs : a->f.whole, .mats = looks, .ask = ask_plain("it"), .put = xf_none()};
    DrawOut d;
    if (!draw_ask(m, &kit, &g, 1, NULL, 0, &ask, NULL, NULL, &d, &o->why)) return false;
    took_close(&d.took);
    *out = photo_of(m, &d.print, o->with->threads);
    said->traced = true;
    const Doc *by = stuff_doc_get(d.report, "gpu"), *n = stuff_doc_get(d.report, "samples");
    double x = 0.;
    said->card = by != NULL && !stuff_doc_is(by, JSON_FALSE);
    if (n && stuff_doc_f64(n, &x)) said->samples = (float)x;
    return true;
}
/// The checker a texel's size is seen by: each square so many texels that it can be told from its neighbours in this picture.
static uint32_t squares(const OnlookModel *a, const SeeCam *cam, V3 at, size_t wide) {
    const float px = see_pixel(cam, wide, see_far(cam, at)), texel = a->facts.middle > 0.f ? 1.f / a->facts.middle : 0.f;
    uint32_t n = 4;
    while (n < 1024 && texel * (float)n < px * 9.f) n *= 2;
    return n;
}
bool onlook_draw(Onlook *o, OnlookModel *a, const OnlookEye *e, const size_t size[2], OnlookHow how, SeePhoto *out, OnlookDrawn *said) {
    enum { CHECK = 64 };
    static const bool NO[LOOKS];
    Mem *m = o->m;
    *said = (OnlookDrawn){0};
    // Close by, the quick clay's shadows have steps as wide as a strap, and one takes them for faults of the form.
    if (how.show == ONLOOK_LIT || (how.near && (how.show == ONLOOK_CLAY || how.show == ONLOOK_NORMALS))) return traced(o, a, e, size, how, out, said);
    const SeeCam cam = onlook_cam(e);
    const unsigned threads = o->with->threads;
    SeeSeen seen = {0};
    if (how.show == ONLOOK_CLAY || how.show == ONLOOK_NORMALS) {
        BodyOf b = a->form;
        b.painted = true;
        b.looks = greys_of(m, a, how.show == ONLOOK_NORMALS);
        *out = see_photo(m, &b, b.mesh, &cam, size, 2, (SeeLight){-38.f, 42.f, 1.f, true}, threads);
        return true;
    }
    BodyOf b = a->body;
    Rgbas checks = {0};
    Sight k = sight_open(m, &b, b.mesh, &a->facts, NO, threads);
    if (how.show == ONLOOK_TEXELS) {
        said->square = squares(a, &cam, e->to, size[0]);
        SIZED(m, checks, CHECK * CHECK);
        for (size_t i = 0; i < checks.n; i++) checks.p[i] = (i % CHECK < CHECK / 2) == (i / CHECK < CHECK / 2) ? (Rgba){{238, 238, 238, 255}} : (Rgba){{52, 54, 62, 255}};
        b.looks = (Materials){0};
    }
    for (size_t i = 0; i < a->body.looks.n; i++) {
        const Material *x = &a->body.looks.p[i];
        const MatLaid *l = how.show == ONLOOK_COLOR || x->color_map.of ? &x->color_map : x->normal_map.of ? &x->normal_map : &x->orm_map;
        SightMap *to = &k.maps[i][LOOK_COLOR];
        if (how.show == ONLOOK_TEXELS) {
            Material plain = material_plain();
            plain.color = l->of ? v3(1.f, 1.f, 1.f) : v3(.6f, .05f, .05f);
            PUSH(m, b.looks, plain);
        }
        if (!l->of) continue;
        copy(to->by, l->by, sizeof to->by);
        if (how.show == ONLOOK_COLOR) {
            // As fine as it is: smaller ones would smear where the file does not.
            SIZED(m, to->px, l->of->wide * l->of->high);
            copy(to->px.p, l->of->px, to->px.n * sizeof *to->px.p);
            to->w = l->of->wide;
            to->h = l->of->high;
            continue;
        }
        to->px = checks;
        to->w = to->h = CHECK;
        for (int c = 0; c < 3; c++) { to->by[0][c] *= (float)l->of->wide / (2.f * (float)said->square); to->by[1][c] *= (float)l->of->high / (2.f * (float)said->square); }
    }
    *out = sight_draw(m, &k, LOOK_COLOR, &cam, size, SEE_LIGHT, &seen);
    return true;
}
