// Lines drawn tight round meshes (door/cords.c, cord/): as the arrays numpy writes, any at all; and as a few lines and a thing that are some, changed at random: wound, tangled, closed, pinned within
// wood, of one place given twice, a strap as broad as a sheet. Refused with a reason, or laid: as many numbers in every list, and each of them one.
#include "door/door.h"
#include "fuzz/fuzz.h"
#include <string.h>

typedef struct { const uint8_t *p; size_t n, at; } Left;
static uint8_t byte_of(Left *l) { const uint8_t x = l->at < l->n ? l->p[l->at] : 0; l->at++; return x; }
static double part(Left *l) { return byte_of(l) / 255.; }
static double small(Left *l) { const uint8_t a = byte_of(l), b = byte_of(l); return ((a << 8 | b) - 32768) / 32768. * .05; }
static void gives(Mem *m, ImportArrays *o, const char *name, const void *p, size_t rows, size_t each, char kind, size_t size) {
    ImportArray a = {.p = p, .rows = rows, .deep = 1, .each = each, .kind = kind, .size = size};
    memcpy(a.name, name, strlen(name) + 1);
    PUSH(m, *o, a);
}
static Bytes box(Mem *m, Left *l) {
    static const uint32_t F[12][3] = {{0, 2, 1}, {1, 2, 3}, {4, 5, 6}, {5, 7, 6}, {0, 1, 4}, {1, 5, 4}, {2, 6, 3}, {3, 6, 7}, {0, 4, 2}, {2, 4, 6}, {1, 3, 5}, {3, 7, 5}};
    const uint8_t how = byte_of(l);
    V3s at = {0};
    Ids f = {0};
    ImportArrays o = {0};
    const double x = small(l), y = small(l), wide_ = .004 + .03 * part(l);
    for (int k = 0; k < 8; k++) PUSH(m, at, v3((float)(x + (k & 1 ? wide_ : -wide_)), (float)(y + (k & 2 ? wide_ : -wide_)), k & 4 ? .1f : -.1f));
    // Whole, open, or of whatever three corners.
    for (int k = 0; k < (how % 4 == 1 ? 7 : 12); k++) for (int c = 0; c < 3; c++) PUSH(m, f, how % 4 == 2 ? byte_of(l) % 8u : F[k][c]);
    if (how % 4 == 3) AT(at, how >> 2 & 7) = v3((float)small(l) * 20.f, (float)small(l), (float)small(l));
    gives(m, &o, "v", at.p, at.n, 3, 'f', 4);
    gives(m, &o, "f", f.p, f.n / 3, 3, 'u', 4);
    return import_npz_of(m, o.p, o.n);
}
/// So many steps, and nobody waits any more: what never comes to rest takes its time under the checkers.
static bool waits(void *of) { int *left = of; return --*left > 0; }
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    static const char *const ASKS[] = {"{\"do\": \"cords\"}", "{\"do\": \"cords\", \"stiff\": 0, \"grip\": 0, \"press\": 0}", "{\"do\": \"cords\", \"stiff\": 20, \"grip\": 10, \"press\": 0.5}", "{\"do\": \"cords\", \"stiff\": 3, \"grip\": 0.1}"};
    if (n < 4) return 0;
    Mem m;
    mem_open(&m);
    Left l = {p, n, 0};
    JsonWrong w;
    const uint8_t how = byte_of(&l);
    const Tree *q = jot_read(&m, jot_t(ASKS[how % 4]), &w);
    DoorNames names = {0};
    Bytes files[3] = {{0}}, glb = {0};
    PUSH(&m, names, "a.npz");
    if (how & 128) bytes_put(&m, &files[0], p + 1, n - 1);
    else {
        D3s at = {0};
        Ids first = {0};
        Flags pin = {0};
        Reals r = {0}, wide_ = {0}, slack = {0};
        PUSH(&m, first, 0);
        for (int lines = 1 + byte_of(&l) % 3; lines > 0; lines--) {
            const uint8_t is = byte_of(&l);
            const double thick = .004 + .01 * part(&l);
            PUSH(&m, r, thick); PUSH(&m, wide_, is & 1 ? thick * 20. * part(&l) : 0.); PUSH(&m, slack, is & 2 ? part(&l) : 0.);
            const size_t from = at.n;
            for (int k = 2 + byte_of(&l) % 5; k > 0; k--) {
                const double x = small(&l), y = small(&l), z = small(&l);
                PUSH(&m, at, d3(x, y, z)); PUSH(&m, pin, byte_of(&l) % 4 == 0);
            }
            if (is & 4) { PUSH(&m, at, AT(at, from)); PUSH(&m, pin, 0); }
            if (is == 255) { PUSH(&m, at, d3(NAN, 1e300, 0.)); PUSH(&m, pin, 1); }
            PUSH(&m, first, (uint32_t)at.n);
        }
        ImportArrays o = {0};
        gives(&m, &o, "at", at.p, at.n, 3, 'f', 8);
        gives(&m, &o, "first", first.p, first.n, 1, 'u', 4);
        gives(&m, &o, "pin", pin.p, pin.n, 1, 'u', 1);
        gives(&m, &o, "r", r.p, r.n, 1, 'f', 8);
        gives(&m, &o, "wide", wide_.p, r.n, 1, 'f', 8);
        gives(&m, &o, "slack", slack.p, r.n, 1, 'f', 8);
        files[0] = import_npz_of(&m, o.p, o.n);
    }
    for (int k = how >> 2 & 3; k > 1; k--) { files[names.n] = box(&m, &l); PUSH(&m, names, "b.npz"); }
    int left = 20 + byte_of(&l) / 2;
    Door d = {.m = &m, .req = q, .threads = 1, .go_on = waits, .of = &left, .say = jot_object(&m)};
    const char *why = door_do(&d, "cords", &names, files, &glb);
    if (why && !*why) give_up("refused without a reason");
    if (!why) {
        size_t rows = 0;
        for (size_t i = 0; i < d.out.n; i++) {
            const ImportArray *a = &d.out.p[i];
            fuzz_look(a->p, a->rows * a->deep * a->each * a->size);
            if (!strcmp(a->name, "first")) continue;
            if (rows && a->rows != rows) give_up("lists of unlike length");
            rows = a->rows;
            // off is without end where nothing is near.
            if (a->kind == 'f') for (size_t r = 0; r < a->rows; r++) for (size_t k = 0; k < a->each; k++) { const double x = import_at(a, r, 0, k); if (strcmp(a->name, "off") ? !isfinite(x) : isnan(x)) give_up(jot_fmt(&m, "%s has what is no number", a->name)); }
        }
        if (!rows) give_up("laid, and nothing came back");
    }
    mem_close(&m);
    return 0;
}
