// How far a field's outline leaves a photograph's: relay_art.py has walked its rays and says what each pixel met; sight/outline.c does the rest.
#include "door/door.h"
#include "sight/sight.h"

const char *door_outlined(Door *d) {
    Mem *m = d->m;
    const DoorIn *of = &d->in.p[0];
    const ImportArray *a[4] = {NULL};
    static const char *const NAMES[4] = {"photo", "metre", "p", "lie"};
    for (size_t i = 0; i < of->all.n; i++) for (int k = 0; k < 4; k++) if (!strcmp(of->all.p[i].name, NAMES[k])) a[k] = &of->all.p[i];
    const ImportArray *photo = a[0], *metre = a[1], *p = a[2], *lie = a[3];
    if (!photo || !metre || !p || !lie || photo->kind != 'u' || photo->size != 1 || photo->turned || photo->each < 3 || photo->each > 4 || photo->rows > 1 << 14 || photo->deep > 1 << 14 || metre->each * metre->deep > 1 << 14 || metre->rows > 1 << 14
        || p->rows != metre->rows || p->deep != metre->deep * metre->each || p->each != 3 || lie->rows != 1 || lie->deep * lie->each != 8) return "outline takes photo (h, w, 3 or 4) bytes, metre (h, w), p (h, w, 3) and lie (1, 8)";
    PlateOf plate = {.w = photo->deep, .h = photo->rows, .by = 1.f};
    SIZED(m, plate.px, plate.w * plate.h);
    for (size_t i = 0; i < plate.px.n; i++) for (size_t c = 0; c < 4; c++) plate.px.p[i].c[c] = c < photo->each ? photo->p[i * photo->each + c] : 255;
    SightShape s = {.w = p->deep, .h = p->rows};
    float *const to[8] = {&s.from[0], &s.from[1], &s.by[0], &s.by[1], &s.turn[0], &s.turn[1], &s.turn[2], &s.turn[3]};
    for (size_t k = 0; k < 8; k++) { *to[k] = (float)import_at(lie, 0, k / lie->each, k % lie->each); if (!(fabsf(*to[k]) < 1e6f)) return "lie is no number"; }
    SIZED(m, s.on, s.w * s.h); SIZED(m, s.metre, s.on.n); SIZED(m, s.at, s.on.n);
    for (size_t i = 0; i < s.on.n; i++) {
        const size_t x = i % s.w, y = i / s.w;
        const float px = (float)import_at(metre, y, x / metre->each, x % metre->each);
        s.on.p[i] = px > 0.f && isfinite(px);
        s.metre.p[i] = s.on.p[i] ? px : 0.f;
        for (size_t c = 0; c < 3; c++) s.at.p[i].c[c] = s.on.p[i] ? (float)import_at(p, y, x, c) : 0.f;
    }
    const SightWords l = sight_outline(m, &plate, &s, d->threads);
    for (size_t i = 0; i < l.n; i++) door_note(d, "off", l.p[i]);
    return NULL;
}
