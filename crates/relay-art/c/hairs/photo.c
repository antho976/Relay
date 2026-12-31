// See hairs.h. What review/see.c reckons as a room is a room here: its two lamps as far suns, wide ones, and the grey that comes from all round as a sky, each as strong as there, so that
// a thing with hairs lies beside one without in the same light.
#include "hairs/hairs.h"
#include "file/json.h"

/// A hair is thinner than a pixel, and what takes the noise out of a picture (render) makes specks and steps of such: it is drawn so many times as wide and as high, and each pixel is
/// the mean of what is there.
enum { FINER = 2 };
static V3 from_side(const Eye *e, float turn, float tilt) {
    const float st = sinf(to_radians(turn)), ct = cosf(to_radians(turn)), sp = sinf(to_radians(tilt)), cp = cosf(to_radians(tilt));
    return unit(add(add(mul(e->right, st * cp), mul(e->back, ct * cp)), mul(e->up, sp)));
}
bool hairs_photo(Mem *m, const HairsShot *s, const SeeCam *cam, const size_t size[2], SeeLight light, SeePhoto *out, const char **why) {
    const Eye *e = &cam->eye;
    const V3 key = from_side(e, light.turn, light.tilt), rim = from_side(e, 150.f, 30.f);
    Json j;
    JsonWrong w;
    Ask ask;
    DrawOut d;
    // Of a lamp straight on a white wall see.c makes so much light: a sun of pi times that.
    const char *t = ask_say(m, "{\"of\":\"it\",\"lights\":[{\"sun\":[%g,%g,%g],\"angle\":14,\"power\":%g},{\"sun\":[%g,%g,%g],\"angle\":24,\"power\":%g}],\"env\":{\"top\":[0.715,0.715,0.715],\"horizon\":[0.49,0.49,0.49],\"ground\":[0.265,0.265,0.265],\"fall\":1},"
        "\"tone\":\"neutral\",\"background\":\"#2e3034\",\"floor\":false,\"bloom\":0,\"size\":[%zu,%zu],\"samples\":12,\"noise\":0,\"denoise\":true,\"draft\":true}",
        (double)key.c[0], (double)key.c[1], (double)key.c[2], (double)light.key * .85 * 3.14159265, (double)rim.c[0], (double)rim.c[1], (double)rim.c[2], .22 * 3.14159265, FINER * size[0], FINER * size[1]);
    if (!json_read(m, t, strlen(t), &j, &w)) { *why = ask_say(m, "%s", w.why); return false; }
    if (!ask_read(s->kit->star, &j, &ask)) { const Text no = star_wrong(s->kit->star)->why; *why = ask_say(m, "%.*s", (int)no.n, no.p); return false; }
    Eye eye = *e;
    for (int k = 0; k < 2; k++) eye.off[k] += cam->off[k] * e->half[k];
    DrawKit kit = *s->kit;
    kit.eye = &eye;
    const World room = ask_world(m, &ask.env);
    const Given g = {.model = s->model, .mats = s->mats, .ask = ask_plain("it"), .put = xf_none()};
    if (!draw_ask(m, &kit, &g, 1, NULL, 0, &ask, &room, NULL, &d, why)) return false;
    took_close(&d.took);
    const Bytes b = print_rgba8(m, &d.print, kit.threads);
    *out = (SeePhoto){.w = size[0], .h = size[1]};
    SIZED(m, out->px, out->w * out->h);
    for (size_t i = 0; i < out->px.n; i++) {
        const size_t x = i % out->w * FINER, y = i / out->w * FINER;
        for (size_t k = 0; k < 4; k++) {
            unsigned sum = FINER * FINER / 2;
            for (size_t q = 0; q < FINER * FINER; q++) sum += AT(b, ((y + q / FINER) * out->w * FINER + x + q % FINER) * 4 + k);
            ((uint8_t *)&out->px.p[i])[k] = (uint8_t)(sum / (FINER * FINER));
        }
    }
    return true;
}
