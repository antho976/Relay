// The words of a call that puts bones into a mesh (service/putin.c): any JSON at all, on one small body with an arm and a leg. It is told why not, or the
// figure hangs together.
#include "fuzz/fuzz.h"
#include "bones/bones.h"
#include "service/putin.h"
static void bar(Mem *m, Mesh *o, V3 a, V3 b, float wide) {
    enum { ROWS = 9, SIDES = 6 };
    const uint32_t from = (uint32_t)o->at.n; const V3 d = unit(sub(b, a)), x = unit(cross(d, v3(0.3f, 0.9f, 0.2f))), y = cross(d, x);
    for (uint32_t i = 0; i < ROWS; i++) for (uint32_t k = 0; k < SIDES; k++) {
        const float t = (float)k / (float)SIDES * 6.2831853f, w = i % (ROWS - 1) ? wide : wide * 0.3f;
        PUSH(m, o->at, add(lerp(a, b, (float)i / (float)(ROWS - 1)), add(mul(x, cosf(t) * w), mul(y, sinf(t) * w))));
    }
    if (!o->from.n) PUSH(m, o->from, 0);
    for (uint32_t i = 0; i + 1 < ROWS; i++) for (uint32_t k = 0; k < SIDES; k++) {
        const uint32_t p = from + i * SIDES + k, q = from + i * SIDES + (k + 1) % SIDES;
        PUSH(m, o->corners, p); PUSH(m, o->corners, q); PUSH(m, o->corners, q + SIDES); PUSH(m, o->from, (uint32_t)o->corners.n);
        PUSH(m, o->corners, p); PUSH(m, o->corners, q + SIDES); PUSH(m, o->corners, p + SIDES); PUSH(m, o->from, (uint32_t)o->corners.n);
    }
    for (uint32_t k = 1; k + 1 < SIDES; k++) {
        const uint32_t p = from + (ROWS - 1) * SIDES;
        PUSH(m, o->corners, from); PUSH(m, o->corners, from + k + 1); PUSH(m, o->corners, from + k); PUSH(m, o->from, (uint32_t)o->corners.n);
        PUSH(m, o->corners, p); PUSH(m, o->corners, p + k); PUSH(m, o->corners, p + k + 1); PUSH(m, o->from, (uint32_t)o->corners.n);
    }
}
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    Mem m; JsonWrong w; Figure f = {.name = "SK_X"};
    mem_open(&m);
    const Tree *req = jot_read(&m, (Text){(const char *)p, n}, &w);
    if (req) {
        bar(&m, &f.mesh, v3(0.f, 0.f, 0.4f), v3(0.f, 0.f, 1.2f), 0.13f); bar(&m, &f.mesh, v3(0.05f, 0.f, 0.5f), v3(0.1f, 0.f, 0.f), 0.06f); bar(&m, &f.mesh, v3(0.f, 0.f, 1.1f), v3(0.6f, 0.f, 1.2f), 0.05f);
        PUSH(&m, f.mats, "Skin");
        const char *why = service_put_in(&m, req, &f, 1);
        if (why && !*why) give_up("refused without a reason");
        if (!why) {
            if (f.skin.n != f.mesh.at.n) give_up("a point is held by nothing");
            for (size_t j = 0; j < f.joints.n; j++) if (j ? f.joints.p[j].parent >= j : f.joints.p[j].parent != NO_BONE) give_up("a bone hangs on none before it");
            for (size_t v = 0; v < f.skin.n; v++) for (int k = 0; k < HANGS; k++) if (f.skin.p[v].c[k].by > 0.f && f.skin.p[v].c[k].bone >= f.joints.n) give_up("a point is held by a bone that is none");
        }
    }
    mem_close(&m);
    return 0;
}
