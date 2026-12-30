// Whether a change brought a thing nearer to its photographs: the version before and the one now, both measured by the camera that is kept of each photograph,
// so that nothing but the change makes the difference. See photo.h.
#include "photo/inside.h"

enum { MEASURED = 700, READ = 1280, MANY = 4 };
static const char *text_of(Mem *m, const Json *j) { return j->kind == JSON_TEXT ? ask_say(m, "%.*s", (int)j->n, j->text) : NULL; }
typedef struct { const char *path, *name; Eye eye; } KnownOne;
LIST(KnownOne, Known);
/// The photographs the thing was matched with, the last looked at first, each with a camera that is still of that picture.
static bool known(Mem *m, const char *root, const char *name, const char *only, Known *out, const char **why) {
    Json looks, cams;
    bool is, are;
    if (!folder_json(m, root, PHOTO_CAMERAS, false, &cams, &are, why) || !folder_json(m, root, ask_say(m, ".relay-art/match/%s.json", match_file(m, name)), false, &looks, &is, why)) return false;
    if (!are) return true;
    const Json *l = is ? json_get(&looks, "looks") : NULL;
    for (size_t c = 0; c < cams.n && out->n < MANY; c++) {
        PhotoKept k;
        const char *at = ask_say(m, "%.*s", (int)cams.pairs[c].len, cams.pairs[c].key);
        if (!photo_kept_read(m, at, json_get(&cams, at), &k)) continue;
        bool of_it = only && !strcmp(only, k.photo);
        for (size_t i = 0; !only && l && l->kind == JSON_LIST && i < l->n && !of_it; i++) { const char *h = text_of(m, json_get(json_at(l, i), "reference")); of_it = h && !strcmp(h, k.hash); }
        if (of_it) PUSH(m, *out, ((KnownOne){k.photo, k.name, k.eye}));
    }
    return true;
}
bool photo_beside(Mem *m, const char *root, const char *name, const char *only, const RAssetRecipe *a, const BodyOf *const of[2], unsigned threads, PhotoBesides *out, const char **why) {
    static const Json NONE = {.kind = JSON_NULL};
    Known all = {0};
    *out = (PhotoBesides){0};
    if (!known(m, root, name, only, &all, why)) return false;
    if (only && !all.n) PUSH(m, all, ((KnownOne){.path = only}));
    const BodyOf clay[2] = {photo_clay(m, of[0]), photo_clay(m, of[1])};
    for (size_t i = 0; i < all.n; i++) {
        KnownOne *s = &all.p[i];
        Mem own;
        Bytes file;
        PlateOf plate;
        CutOf cut;
        const char *no = NULL;
        mem_open(&own);
        bool ok = folder_read(&own, root, s->path, &file, &no) && snap_read(&own, file.p, file.n, READ, threads, &plate, &no) && subject_of(&own, &plate, &NONE, NULL, 0, threads, &cut, &no);
        if (ok && !s->name) {
            // No camera of it is kept: the clay's own, where the recipe has the places of this photograph written in it.
            PhotoClay c;
            ok = a && photo_by_clay(a, s->path, (double)((float)plate.w * plate.by), (double)((float)plate.h * plate.by), NULL, &c);
            if (ok) { s->eye = c.eye; s->name = match_stem(m, s->path); } else no = "no camera of it is kept: art_match(path, reference) finds one";
        }
        if (!ok) { if (only) *why = no && !strncmp(no, s->path, strlen(s->path)) ? ask_say(m, "%s", no) : ask_say(m, "%s: %s", s->path, no ? no : "it cannot be read"); mem_close(&own); if (only) return false; continue; }
        // One box for both, that holds them and the subject.
        size_t c[4];
        subject_bounds(&cut, c);
        float box[4] = {(float)c[0], (float)c[1], (float)c[2], (float)c[3]};
        const float w = (float)plate.w, h = (float)plate.h, edge = 0.03f * mostf(box[2] - box[0], box[3] - box[1]);
        for (int k = 0; k < 2; k++) for (size_t q = 0; q < of[k]->mesh->at.n; q++) {
            const V2 at = photo_at(&s->eye, of[k]->mesh->at.p[q], plate.w, plate.h);
            if (!isfinite(at.c[0]) || !isfinite(at.c[1])) continue;
            for (int d = 0; d < 2; d++) { box[d] = leastf(box[d], at.c[d]); box[d + 2] = mostf(box[d + 2], at.c[d]); }
        }
        box[0] = floorf(mostf(box[0] - edge, 0.f)); box[1] = floorf(mostf(box[1] - edge, 0.f)); box[2] = ceilf(leastf(box[2] + edge, w)); box[3] = ceilf(leastf(box[3] + edge, h));
        if (box[2] > box[0] + 8.f && box[3] > box[1] + 8.f) {
            const float by = leastf((float)MEASURED / mostf(box[2] - box[0], box[3] - box[1]), 1.f);
            const size_t to[2] = {place((double)roundf(mostf((box[2] - box[0]) * by, 8.f))), place((double)roundf(mostf((box[3] - box[1]) * by, 8.f)))};
            PhotoBeside b = {.name = s->name, .in = true};
            SeeLight lit = SEE_LIGHT;
            for (int k = 0; k < 2; k++) {
                PhotoStage g = photo_stage(&own, of[k], of[k]->mesh, &plate, &cut, &s->eye, box, to, false, &lit, k == 1, threads);
                g.rim = photo_rim_of(&own, g.rim.seen, &g.cam, threads);
                const PhotoOffs o = photo_offs(&own, &g.g, &g.rim, &g.cam, 1, threads);
                const PhotoInner in = photo_inner(&own, &clay[k], of[k]->mesh, &g, threads);
                b.off[k] = o.mean;
                b.side = o.side;
                b.inside[k] = in.is ? in.alike : 0.f;
                b.in &= in.is;
            }
            PUSH(m, *out, b);
        }
        mem_close(&own);
    }
    return true;
}
