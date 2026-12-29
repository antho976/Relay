// The cameras found, by their names, in one file of the worktree: with what the next match needs to stand there again, and in plain numbers for
// an agent's own programs. See photo.h.
#include "photo/in.h"

static float real_at(const Json *l, size_t i) { double x; return json_f64(json_at(l, i), &x) ? (float)x : NAN; }
static const char *text_of(Mem *m, const Json *j) { return j->kind == JSON_TEXT ? ask_say(m, "%.*s", (int)j->n, j->text) : NULL; }
bool photo_kept_read(Mem *m, const char *name, const Json *j, PhotoKept *out) {
    const Json *aim = json_get(j, "aim"), *mid = json_get(j, "mid");
    double x;
    float a[7];
    PhotoKept k = {.name = name, .photo = text_of(m, json_get(j, "photo")), .hash = text_of(m, json_get(j, "hash"))};
    if (!k.photo || !k.hash || aim->kind != JSON_LIST || aim->n != 7 || mid->kind != JSON_LIST || mid->n != 3) return false;
    for (size_t i = 0; i < 7; i++) { a[i] = real_at(aim, i); if (!isfinite(a[i])) return false; }
    for (size_t i = 0; i < 3; i++) { k.cam.mid.c[i] = real_at(mid, i); if (!isfinite(k.cam.mid.c[i])) return false; }
    k.cam.aim = (AimCam){a[0], a[1], a[2], a[3], a[4], {a[5], a[6]}};
    k.cam.reach = json_f64(json_get(j, "reach"), &x) ? (float)x : 0.f;
    k.wide = json_f64(json_get(j, "wide"), &x) ? (float)x : 0.f;
    k.said = json_get(j, "said")->kind == JSON_TRUE;
    k.held = json_get(j, "held")->kind == JSON_TRUE;
    if (!(k.cam.reach > 0.f && k.wide > 0.f && k.cam.aim.deep > 0.f && k.cam.aim.size > 0.f)) return false;
    const AimShape s = photo_shape(&k.cam);
    k.eye = aim_eye(&k.cam.aim, &s, k.wide);
    for (int i = 0; i < 3; i++) if (!isfinite(k.eye.at.c[i])) return false;
    *out = k;
    return true;
}
bool photo_named(Mem *m, const char *root, const char *name, PhotoKept *out, const char **why) {
    Json all;
    bool is;
    if (!folder_json(m, root, PHOTO_CAMERAS, false, &all, &is, why)) return false;
    if (is && photo_kept_read(m, name, json_get(&all, name), out)) return true;
    const char *there = "";
    for (size_t i = 0; is && i < all.n; i++) there = ask_say(m, "%s%s%.*s", there, i ? ", " : "", (int)all.pairs[i].len, all.pairs[i].key);
    *why = *there ? ask_say(m, "no camera %s is kept; there are %s", name, there) : ask_say(m, "no camera %s is kept: match with reference=<a photograph> finds one and keeps it under the photograph's name", name);
    return false;
}
static Doc *three(Mem *m, V3 v, double by) { Doc *l = stuff_doc_list(m); for (int k = 0; k < 3; k++) stuff_doc_add(m, l, stuff_doc_real(m, round((double)v.c[k] * by) / by)); return l; }
static Doc *exact(Mem *m, float x) { return stuff_doc_real(m, (double)x); }
bool photo_put(Mem *m, const char *root, const PhotoKept *k, size_t high, const char **why) {
    Json all;
    bool is;
    int held;
    if (!folder_hold(m, root, PHOTO_CAMERAS, &held, why)) return false;
    bool ok = folder_json(m, root, PHOTO_CAMERAS, false, &all, &is, why);
    if (ok) {
        Doc *d = is ? stuff_doc(m, &all) : stuff_doc_object(m), *o = stuff_doc_object(m), *aim = stuff_doc_list(m), *mid = stuff_doc_list(m), *c = stuff_doc_list(m);
        const AimCam *a = &k->cam.aim;
        const float of[7] = {a->turn, a->tilt, a->roll, a->deep, a->size, a->at[0], a->at[1]};
        for (int i = 0; i < 7; i++) stuff_doc_add(m, aim, exact(m, of[i]));
        for (int i = 0; i < 3; i++) stuff_doc_add(m, mid, exact(m, k->cam.mid.c[i]));
        // As one projects with it: x = c[0] + f * dot(p - from, right) / dot(from - p, back), y = c[1] - f * dot(p - from, up) / dot(from - p, back).
        const double high_ = (double)high;
        stuff_doc_set(m, o, "photo", stuff_doc_text(m, k->photo));
        stuff_doc_set(m, o, "from", three(m, k->eye.at, 1e5));
        stuff_doc_set(m, o, "right", three(m, k->eye.right, 1e6));
        stuff_doc_set(m, o, "up", three(m, k->eye.up, 1e6));
        stuff_doc_set(m, o, "back", three(m, k->eye.back, 1e6));
        stuff_doc_set(m, o, "f", stuff_doc_real(m, round(high_ / 2. / (double)k->eye.half[1] * 100.) / 100.));
        stuff_doc_add(m, c, stuff_doc_real(m, round(high_ * (double)k->wide / 2. * 10.) / 10.));
        stuff_doc_add(m, c, stuff_doc_real(m, high_ / 2.));
        stuff_doc_set(m, o, "c", c);
        stuff_doc_set(m, o, "pixel", stuff_doc_text(m, "x = c[0] + f*dot(p-from, right)/dot(from-p, back); y = c[1] - f*dot(p-from, up)/dot(from-p, back)"));
        stuff_doc_set(m, o, "hash", stuff_doc_text(m, k->hash));
        stuff_doc_set(m, o, "aim", aim);
        stuff_doc_set(m, o, "mid", mid);
        stuff_doc_set(m, o, "reach", exact(m, k->cam.reach));
        stuff_doc_set(m, o, "wide", exact(m, k->wide));
        if (k->said) stuff_doc_set(m, o, "said", stuff_doc_true(m, true));
        if (k->held) stuff_doc_set(m, o, "held", stuff_doc_true(m, true));
        stuff_doc_set(m, d, k->name, o);
        const Bytes t = folder_text(m, d);
        ok = folder_write(m, root, PHOTO_CAMERAS, t.p, t.n, why);
    }
    folder_let(held);
    return ok;
}
static Doc *camera_doc(Mem *m, const char *root, const Json *j, float *wide, const char **why) {
    static const char SIGN[] = "photo:";
    enum { LONG = sizeof SIGN - 1 };
    if (j->kind != JSON_TEXT || j->n <= LONG || memcmp(j->text, SIGN, LONG)) return stuff_doc(m, j);
    PhotoKept k;
    if (!photo_named(m, root, ask_say(m, "%.*s", (int)(j->n - LONG), j->text + LONG), &k, why)) return NULL;
    const AimShape s = photo_shape(&k.cam);
    const V3 to = sub(k.eye.at, mul(k.eye.back, k.cam.reach / k.cam.aim.deep));
    Doc *d = stuff_doc_object(m), *of[2] = {stuff_doc_list(m), stuff_doc_list(m)};
    for (int i = 0; i < 3; i++) { stuff_doc_add(m, of[0], exact(m, k.eye.at.c[i])); stuff_doc_add(m, of[1], exact(m, to.c[i])); }
    stuff_doc_set(m, d, "from", of[0]);
    stuff_doc_set(m, d, "to", of[1]);
    stuff_doc_set(m, d, "roll", exact(m, k.cam.aim.roll));
    stuff_doc_set(m, d, "lens", exact(m, aim_lens(&k.cam.aim, &s, k.wide)));
    *wide = k.wide;
    return d;
}
const Json *photo_stood(Mem *m, const char *root, const Json *req, const char **why) {
    const Json *c = json_get(req, "camera");
    float wide = 0.f;
    Doc *is;
    *why = NULL;
    if (c->kind == JSON_LIST) {
        is = stuff_doc_list(m);
        for (size_t i = 0; i < c->n; i++) { Doc *one = camera_doc(m, root, json_at(c, i), &wide, why); if (!one) return NULL; stuff_doc_add(m, is, one); }
    } else if (!(is = camera_doc(m, root, c, &wide, why))) return NULL;
    if (!(wide > 0.f)) return req;
    Doc *d = stuff_doc(m, req);
    stuff_doc_set(m, d, "camera", is);
    if (json_get(req, "size")->kind == JSON_NULL) {
        Doc *size = stuff_doc_list(m);
        const float by = 768.f / mostf(wide, 1.f);
        stuff_doc_add(m, size, stuff_doc_whole(m, place((double)roundf(by * wide))));
        stuff_doc_add(m, size, stuff_doc_whole(m, place((double)roundf(by))));
        stuff_doc_set(m, d, "size", size);
    }
    const Bytes t = folder_text(m, d);
    Json *o = mem_grow(m, NULL, &(size_t){0}, 1, sizeof *o);
    JsonWrong w;
    if (!json_read(m, t.p, t.n, o, &w)) give_up("what was just written is no JSON");
    return o;
}
