// A body's materials, pictures and all, read off the file it is made into. See body.h; the C of `Body::materials`.
#include "review/body.h"
#include "ask/look.h"
#include "ask/thing.h"

void review_looks(Mem *m, BodyOf *b, const void *glb, size_t n, void *shelf, unsigned threads) {
    DrawModel model;
    Look look;
    Notes notes = {0};
    LookMats all = {0};
    LookKit kit;
    const char *why;
    bool good = viewed_read(m, glb, n, b->name, &model, &look, &notes, &why);
    look_kit(&kit, m, shelf, threads);
    if (good) all = look_of(&kit, &look, model.mats.p, model.mats.n, &notes);
    b->looks.n = b->more.n = 0;
    for (size_t i = 0; i < b->mats.n; i++) {
        size_t k = 0;
        while (k < all.n && strcmp(all.p[k].mat.name, b->mats.p[i])) k++;
        Material x = k < all.n ? all.p[k].mat : look_by_name(m, b->mats.p[i]).mat;
        if (good) material_ready(m, &x, threads);
        PUSH(m, b->looks, x);
        PUSH(m, b->more, k < all.n ? ((BodyMore){all.p[k].ao, all.p[k].ao_file.p, all.p[k].ao_file.n, all.p[k].both}) : (BodyMore){0});
    }
}
