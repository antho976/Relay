// Pictures as arrays: into a .glb as PNG files, and out of one.
#include "door/door.h"
#include "file/png.h"

const ImportArray *door_any(const Door *d, const char *name) {
    for (size_t i = 0; i < d->in.n; i++) for (size_t k = 0; k < d->in.p[i].all.n; k++) if (!strcmp(d->in.p[i].all.p[k].name, name)) return &d->in.p[i].all.p[k];
    return NULL;
}
typedef struct { const ImportArray *a; Bytes *to; bool srgb; char why[240]; } Packing;
LIST(Packing, Packings);
static void pack_some(void *of, size_t from, size_t to) {
    Packings *l = of;
    for (size_t i = from; i < to; i++) {
        Packing *p = &AT(*l, i);
        const PngAsk ask = {.wide = (uint32_t)p->a->deep, .high = (uint32_t)p->a->rows, .kind = p->a->each == 1 ? PNG_GREY : p->a->each == 3 ? PNG_RGB : PNG_RGBA, .bits = 8, .how = PNG_QUICK, .srgb = p->srgb};
        Mem own;
        Wrong w = {{0}};
        mem_open(&own);
        Bytes b = {0};
        if (png_write(&own, &ask, p->a->p, p->a->rows * p->a->deep * p->a->each, &b, &w)) copy(p->to->p, b.p, b.n > p->to->n ? 0 : b.n), p->to->n = b.n;
        else copy(p->why, w.why, sizeof p->why);
        mem_close(&own);
    }
}
const char *door_pics(Door *d, size_t mats, DoorPics *out) {
    static const char *const OF[DOOR_PICS] = {"color", "normal", "orm", "glow"};
    Mem *m = d->m;
    Packings all = {0};
    *out = (DoorPics){0};
    SIZED(m, *out, mats);
    memset(out->p, 0, mats * sizeof *out->p);
    for (size_t i = 0; i < mats; i++) for (size_t k = 0; k < DOOR_PICS; k++) {
        const char *name = jot_fmt(m, "%s%zu", OF[k], i);
        const ImportArray *a = door_any(d, name);
        if (!a) continue;
        const bool good = a->kind == 'u' && a->size == 1 && !a->turned && (a->each == 3 || (a->each == 4 && k == DOOR_COLOR)) && a->rows && a->rows <= 8192 && a->deep <= 8192;
        if (!good) return jot_fmt(m, "the picture %s of material %zu is (%zu, %zu, %zu): it is to be (high, wide, 3) of uint8, colour with 4 where some of it is seen through, 8192 a side at most", OF[k], i, a->rows, a->deep, a->each);
        DoorPic *p = &out->p[i];
        p->any = true;
        p->size = p->size > a->rows ? p->size : (uint32_t)a->rows;
        // No PNG is longer than what is in it and a little.
        SIZED(m, p->file[k], a->rows * (a->deep * a->each + 16) + a->rows * a->deep * a->each / 8 + 4096);
        PUSH(m, all, (Packing){.a = a, .to = &p->file[k], .srgb = k == DOOR_COLOR || k == DOOR_GLOW});
    }
    share(all.n, 1, d->threads, pack_some, &all);
    for (size_t i = 0; i < all.n; i++) if (all.p[i].why[0]) return jot_fmt(m, "a picture of it: %s", all.p[i].why);
    return NULL;
}
const char *door_pixels(Door *d, const void *png, size_t n) {
    Png p;
    Wrong w = {{0}};
    if (!png_read(d->m, png, n, true, &p, &w)) return jot_fmt(d->m, "%s", w.why);
    const size_t each = png_channels(p.kind);
    if (p.row != p.wide * each) return "its rows are not of whole pixels";
    door_give(d, "pixels", p.px.p, p.high, p.wide, each, 'u', 1);
    return NULL;
}
