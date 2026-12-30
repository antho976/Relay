#include "groom/maps.h"

static Maps *kept(Mem *m, Maps x) {
    size_t cap = 0;
    Maps *o = mem_grow(m, NULL, &cap, 1, sizeof *o);
    *o = x;
    return o;
}
Maps groom_maps(Mem *m, const char *mat, GroomPics files, uint32_t size, size_t drawings) {
    Maps o = {.size = size, .material = mat, .green = GREEN_UNREAL, .out = OUT_GLB, .said = {.size = size, .pieces = drawings}};
    for (size_t i = 0; i < files.n; i++) PUSH(m, o.files, (Pic){(PicIs)AT(files, i).is, AT(files, i).png});
    return o;
}
const Maps *groom_maps_with(Mem *m, const Maps *had, const Maps *more) {
    if (!had) return kept(m, *more);
    Maps o = *had;
    o.others = (MapsList){0};
    for (size_t i = 0; i < had->others.n; i++) PUSH(m, o.others, AT(had->others, i));
    PUSH(m, o.others, *more);
    return kept(m, o);
}
static bool is_of(const Maps *x, Words hairy) {
    for (size_t i = 0; i < hairy.n; i++) if (!strcmp(AT(hairy, i), x->material)) return true;
    return false;
}
const Maps *groom_maps_bare(Mem *m, const Maps *all, Words hairy) {
    if (!all || !hairy.n) return all;
    Maps o = {0};
    bool has = false;
    for (size_t i = 0; i <= all->others.n; i++) {
        Maps one = i ? AT(all->others, i - 1) : *all;
        if (is_of(&one, hairy)) continue;
        one.others = (MapsList){0};
        if (has) PUSH(m, o.others, one);
        else { o = one; has = true; }
    }
    return has ? kept(m, o) : NULL;
}
float groom_maps_mb(const Maps *all, Words hairy) {
    float mb = -0.f;
    for (size_t i = 0; all && i <= all->others.n; i++) { const Maps *one = i ? &AT(all->others, i - 1) : all; if (is_of(one, hairy)) mb += one->said.memory_mb; }
    return mb;
}
const Maps *groom_maps_drawn(Mem *m, const FigMaps *l) {
    const Maps *all = NULL;
    for (size_t i = 0; i < l->n; i++) {
        const FigMap *x = &l->p[i];
        Maps one;
        if (x->made) { one = *x->made; one.material = x->material; one.others = (MapsList){0}; }
        else {
            GroomPics pics = {0};
            static const PicIs IS[FIG_KINDS] = {PIC_COLOR, PIC_NORMAL, PIC_ORM, PIC_GLOW, PIC_GRAIN, PIC_CLEAR};
            for (int k = 0; k < FIG_KINDS; k++) if (x->file[k].n) PUSH(m, pics, ((GroomPic){(uint32_t)IS[k], x->file[k]}));
            one = groom_maps(m, x->material, pics, x->size, x->drawings);
        }
        all = groom_maps_with(m, all, &one);
    }
    return all;
}
