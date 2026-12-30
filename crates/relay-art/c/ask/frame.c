// Which way the relief of a file's normal pictures lies. The light here takes that from the UVs, as glTF has it, green up; a file may say
// otherwise by tangents of its own, and an engine goes by those: a picture baked with green down, with tangents turned over to fit, is right
// there and was drawn inside out here, dents for bumps. Such a picture is turned over as it is read, so the light need not know.
#include "ask/look.h"
#include "file/bytes.h"
#include "probe/probe.h"

/// How much of the surface of a stuff has the file's tangents along its UVs, and how much against them, both ways of the picture.
typedef struct { double with[2], against[2]; } Ways;
LIST(Ways, WaysOf);
static void ways(const ProbeFile *f, Ways *of, size_t n) {
    for (size_t t = 0; t < f->tris.n; t++) {
        const ProbePart *p = &AT(f->parts, AT(f->part, t));
        if (!p->has_tan || !p->has_uv || !p->has_way || p->mat >= n) continue;
        const Tri v = f->tris.p[t];
        const V3 a = AT(f->at, v.v[0]), e1 = sub(AT(f->at, v.v[1]), a), e2 = sub(AT(f->at, v.v[2]), a);
        const V2 q = AT(f->uv, v.v[0]), q1 = AT(f->uv, v.v[1]), q2 = AT(f->uv, v.v[2]);
        const float du1 = q1.c[0] - q.c[0], dv1 = q1.c[1] - q.c[1], du2 = q2.c[0] - q.c[0], dv2 = q2.c[1] - q.c[1], det = du1 * dv2 - du2 * dv1;
        if (!(fabsf(det) > 1e-20f)) continue;
        const float side = copysignf(1.f, det);
        const V3 along = mul(sub(mul(e1, dv2), mul(e2, dv1)), side), up = mul(sub(mul(e2, du1), mul(e1, du2)), -side);
        const double much = (double)len(cross(e1, e2)) / 6.;
        for (int k = 0; k < 3; k++) {
            const V3 g = AT(f->tan, v.v[k]), third = mul(cross(AT(f->way, v.v[k]), g), len(g) > 1.5f ? -1.f : 1.f);
            const float by[2] = {dot(g, along), dot(third, up)};
            for (int w = 0; w < 2; w++) if (by[w] > 0.f) of[p->mat].with[w] += much; else if (by[w] < 0.f) of[p->mat].against[w] += much;
        }
    }
}
static const Picture *over_turned(Mem *m, const Picture *of, const bool over[2]) {
    Rgbas px = {0};
    size_t cap = 0;
    Mem own;
    mem_open(&own);
    SIZED(m, px, of->wide * of->high);
    copy(px.p, picture_whole(&own, of), px.n * sizeof *px.p);
    mem_close(&own);
    for (size_t i = 0; i < px.n; i++) for (int k = 0; k < 2; k++) if (over[k]) px.p[i].c[k] = (uint8_t)(255 - px.p[i].c[k]);
    Picture *o = mem_grow(m, NULL, &cap, 1, sizeof *o);
    *o = (Picture){.wide = of->wide, .high = of->high, .px = px.p};
    return o;
}
void look_by_tangents(Mem *m, const void *file, size_t n, LookMats *mats) {
    const double NEARLY = .9;                // of some pieces and not of others it is a fault of the file, which `check` tells
    bool any = false;
    for (size_t i = 0; i < mats->n; i++) any |= mats->p[i].mat.normal_map.of != NULL;
    if (!any || n < 4 || memcmp(file, "glTF", 4)) return;
    Mem own;
    mem_open(&own);
    ProbeFile f;
    WaysOf l = {0};
    if (!probe_read(&own, file, n, &f)) {
        SIZED(&own, l, mats->n);
        FILL(l, ((Ways){{0., 0.}, {0., 0.}}));
        ways(&f, l.p, l.n);
    }
    for (size_t i = 0; i < l.n; i++) {
        bool over[2];
        for (int w = 0; w < 2; w++) over[w] = l.p[i].against[w] > NEARLY * (l.p[i].with[w] + l.p[i].against[w]);
        MatLaid *t = &mats->p[i].mat.normal_map;
        if (t->of && (over[0] || over[1])) t->of = over_turned(m, t->of, over);
    }
    mem_close(&own);
}
