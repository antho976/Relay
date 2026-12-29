// What every kind is put together of: points with what holds them and what they are, thin leaves, bars, eyes.
#include "fish/work.h"

uint32_t part_point(Fish *f, FishStuff s, V3 at, Told told, const Hang *h) {
    FishPart *p = &SPOT(f->b->part, s);
    PUSH(f->m, p->at, v3(X(at), Y(at) - f->at, Z(at)));
    for (int k = 0; k < SEA_MARKS; k++) PUSH(f->m, p->mark[k], withinf(told.c[k], 0.f, 1.f));
    PUSH(f->m, p->hang, *h);
    return (uint32_t)p->at.n - 1;
}
void part_face(Fish *f, FishStuff s, uint32_t a, uint32_t b, uint32_t c) {
    if (a == b || b == c || c == a) return;
    PUSH(f->m, SPOT(f->b->part, s).tris, ((Tri){{a, b, c}}));
}
void part_four(Fish *f, FishStuff s, uint32_t a, uint32_t b, uint32_t c, uint32_t d) {
    // Along the shorter way across, so that a bent four does not fold.
    const V3s *at = &SPOT(f->b->part, s).at;
    if (len(sub(AT(*at, a), AT(*at, c))) <= len(sub(AT(*at, b), AT(*at, d)))) { part_face(f, s, a, b, c); part_face(f, s, a, c, d); }
    else { part_face(f, s, a, b, d); part_face(f, s, b, c, d); }
}
size_t part_named(const Fish *f, const char *name) {
    for (size_t i = 0; i < f->b->bones.n; i++) if (!strcmp(f->b->bones.p[i].name, name)) return i;
    give_up("a fish: no such bone");
}
size_t part_bone(Fish *f, const char *name, const char *parent, V3 at) {
    PUSH(f->m, f->b->bones, ((MechBone){rig_words(f->m, "%s", name), parent ? rig_words(f->m, "%s", parent) : NULL, v3(X(at), Y(at) - f->at, Z(at)), true, {{0.f, 0.f, 0.f}}}));
    return f->b->bones.n - 1;
}
Hang part_hung(const size_t *bones, const float *by, size_t n) {
    Share all[24]; size_t many = 0;
    for (size_t i = 0; i < n; i++) {
        if (!(by[i] > 1e-4f)) continue;
        size_t k = 0;
        while (k < many && SPOT(all, k).bone != bones[i]) k++;
        if (k == many) { SPOT(all, k) = (Share){(uint16_t)bones[i], 0.f}; many++; }
        SPOT(all, k).by += by[i];
    }
    Hang o = {0}; float sum = 0.f;
    for (int c = 0; c < 4; c++) {
        size_t best = many;
        for (size_t k = 0; k < many; k++) if (SPOT(all, k).by > 0.f && (best == many || SPOT(all, k).by > SPOT(all, best).by)) best = k;
        if (best == many) break;
        o.c[c] = SPOT(all, best); sum += o.c[c].by; SPOT(all, best).by = 0.f;
    }
    if (!(sum > 0.f)) return rig_whole(n ? bones[0] : 0);
    for (int c = 0; c < 4; c++) o.c[c].by /= sum;
    return o;
}
Hang part_mixed(const Hang *a, const Hang *b, float t) {
    size_t bones[8]; float by[8];
    for (size_t c = 0; c < 4; c++) { bones[c] = a->c[c].bone; by[c] = a->c[c].by * (1.f - t); bones[c + 4] = b->c[c].bone; by[c + 4] = b->c[c].by * t; }
    return part_hung(bones, by, 8);
}
Hang part_chain(const size_t *bones, const float *starts, size_t n, float t) {
    // Each hands over to the next round the joint between them, over most of the shorter of the two.
    float before = 1.f, by[24];
    for (size_t i = 0; i < n; i++) {
        float after = 0.f;
        if (i + 1 < n) {
            const float a = i ? starts[i + 1] - starts[i] : i + 2 < n ? starts[i + 2] - starts[i + 1] : 1.f, b = i + 2 < n ? starts[i + 2] - starts[i + 1] : a, wide = 0.95f * leastf(a, b);
            after = ease_(starts[i + 1] - wide * 0.5f, starts[i + 1] + wide * 0.5f, t);
        }
        SPOT(by, i) = mostf(before - after, 0.f);
        before = after;
    }
    return part_hung(bones, by, n);
}
size_t part_many(const Fish *f, float n, size_t low) { if (f->plain) low = low > 5 ? low * 3 / 5 : 3; size_t k = place((double)roundf(n * f->fine)); return k > low ? k : low; }

void part_shell(Fish *f, FishStuff s, const Leaves *g, size_t n, size_t m) {
    const size_t w = m + 1; Ids id[2] = {{0}, {0}};
#define HERE(i, j) AT(*g, (i) * w + (j))
    for (int k = 0; k < 2; k++) for (size_t i = 0; i <= n; i++) for (size_t j = 0; j <= m; j++) {
        const Leaf *l = &HERE(i, j);
        V3 a = sub(HERE(i < n ? i + 1 : n, j).at, HERE(i ? i - 1 : 0, j).at), b = sub(HERE(i, j < m ? j + 1 : m).at, HERE(i, j ? j - 1 : 0).at), way = unit(cross(a, b));
        PUSH(f->m, id[k], part_point(f, s, add(l->at, mul(way, k ? -l->thick : l->thick)), l->told, &l->on));
    }
#define FOUR(a, b, c, d) part_four(f, s, a, b, c, d)
#define ID(k, i, j) AT(id[k], (i) * w + (j))
    for (size_t i = 0; i < n; i++) for (size_t j = 0; j < m; j++) {
        FOUR(ID(0, i, j), ID(0, i + 1, j), ID(0, i + 1, j + 1), ID(0, i, j + 1));
        FOUR(ID(1, i, j + 1), ID(1, i + 1, j + 1), ID(1, i + 1, j), ID(1, i, j));
    }
    // A thin rim that nobody sees from where such a shoal is seen.
    if (f->plain && f->fine < 0.3f) return;
    for (size_t i = 0; i < n; i++) { FOUR(ID(0, i + 1, 0), ID(0, i, 0), ID(1, i, 0), ID(1, i + 1, 0)); FOUR(ID(0, i, m), ID(0, i + 1, m), ID(1, i + 1, m), ID(1, i, m)); }
    for (size_t j = 0; j < m; j++) { FOUR(ID(0, n, j + 1), ID(0, n, j), ID(1, n, j), ID(1, n, j + 1)); FOUR(ID(0, 0, j), ID(0, 0, j + 1), ID(1, 0, j + 1), ID(1, 0, j)); }
#undef ID
#undef FOUR
#undef HERE
}

void part_tube(Fish *f, FishStuff s, const Knots *l, size_t sides, V3 up, float flat, Told (*is)(const void *of, float along, float round), const void *of) {
    if (l->n < 2 || sides < 3) give_up("a fish: a bar of nothing");
    V3 y = up; uint32_t first = 0; const size_t n = l->n;
    float long_ = 0.f, way = 0.f;
    for (size_t i = 1; i < n; i++) long_ += len(sub(l->p[i].at, l->p[i - 1].at));
    const uint32_t foot = part_point(f, s, l->p[0].at, is(of, 0.f, 0.5f), &l->p[0].on);
    for (size_t i = 0; i < n; i++) {
        V3 d = unit(sub(l->p[i + 1 < n ? i + 1 : i].at, l->p[i ? i - 1 : 0].at));
        // Carried along without a twist.
        y = unit(sub(y, mul(d, dot(y, d))));
        V3 x = cross(y, d);
        if (i) way += len(sub(l->p[i].at, l->p[i - 1].at));
        for (size_t j = 0; j < sides; j++) {
            const float a = FTAU * (float)j / (float)sides, r = l->p[i].r;
            uint32_t id = part_point(f, s, add(l->p[i].at, add(mul(x, sinf(a) * r), mul(y, -cosf(a) * r * flat))), is(of, way / mostf(long_, 1e-9f), 0.5f - 0.5f * cosf(a)), &l->p[i].on);
            if (!i && !j) first = id;
        }
    }
    const V3 last = l->p[n - 1].at, before = l->p[n - 2].at;
    const uint32_t tip = part_point(f, s, add(last, mul(unit(sub(last, before)), l->p[n - 1].r * 0.8f)), is(of, 1.f, 0.5f), &l->p[n - 1].on), many = (uint32_t)sides;
    for (uint32_t j = 0; j < many; j++) {
        const uint32_t k = (j + 1) % many;
        part_face(f, s, foot, first + k, first + j);
        for (uint32_t i = 0; i + 1 < n; i++) part_four(f, s, first + i * many + k, first + (i + 1) * many + k, first + (i + 1) * many + j, first + i * many + j);
        const uint32_t end = first + (uint32_t)(n - 1) * many;
        part_face(f, s, end + k, tip, end + j);
    }
}

void part_eye(Fish *f, V3 at, V3 way, float r, float most_, const Hang *on) {
    // One of a thousand and more has none that anybody could see.
    if (f->plain && f->fine < 0.18f) return;
    const size_t sides = f->plain ? (f->fine < 0.3f ? 5 : 7) : part_many(f, 26.f, 12), rows = f->plain ? (f->fine < 0.3f ? 1 : 2) : part_many(f, 8.f, 5);
    V3 z = unit(way), x = unit(cross(v3(0.f, 0.f, 1.f), z)), y = cross(z, x);
    // From the middle of what it sees by to a little under the lids, where it is .8 off; what is under the skin is shut flat.
    const uint32_t pole = part_point(f, FISH_EYE, add(at, mul(z, r)), (Told){{[SEA_EYE] = 0.f}}, on);
    uint32_t row = pole + 1;
    for (size_t i = 1; i <= rows; i++) {
        const float a = most_ * 1.25f * powf((float)i / (float)rows, 0.9f);
        for (size_t j = 0; j < sides; j++) {
            const float b = FTAU * (float)j / (float)sides;
            uint32_t id = part_point(f, FISH_EYE, add(at, add(mul(z, r * cosf(a)), add(mul(x, r * sinf(a) * cosf(b)), mul(y, r * sinf(a) * sinf(b))))), (Told){{[SEA_EYE] = 0.8f * a / most_}}, on);
            if (!j) row = id;
        }
        for (uint32_t j = 0; j < sides; j++) {
            const uint32_t k = (j + 1) % (uint32_t)sides, n = (uint32_t)sides;
            if (i == 1) part_face(f, FISH_EYE, pole, row + j, row + k); else part_four(f, FISH_EYE, row - n + j, row + j, row + k, row - n + k);
        }
    }
    const uint32_t back = part_point(f, FISH_EYE, add(at, mul(z, r * (cosf(most_ * 1.25f) - 0.3f))), (Told){{[SEA_EYE] = 1.f}}, on);
    for (uint32_t j = 0; j < sides; j++) part_face(f, FISH_EYE, row + (j + 1) % (uint32_t)sides, row + j, back);
}

void part_dome(Fish *f, V3 at, V3 way, float r, V3 into, const Hang *on, Told told) {
    // From under the ball over a soft lid down into whatever it stands in.
    static const float OFF[7] = {0.90f, 0.99f, 1.12f, 1.36f, 1.70f, 2.10f, 2.50f}, HIGH[7] = {-0.04f, 0.13f, 0.16f, 0.02f, -0.34f, -0.86f, -1.50f};
    const V3 z = unit(way), x = unit(cross(v3(0.f, 0.f, 1.f), z)), y = cross(z, x); const size_t many = part_many(f, 20.f, 10); Ids last = {0};
    for (int i = 0; i < 7; i++) {
        Ids row = {0};
        for (size_t j = 0; j < many; j++) {
            const float a = FTAU * (float)j / (float)many;
            Told t = told; t.c[SEA_EYE] = i < 4 ? 1.f - 0.25f * (float)i : 0.f;
            PUSH(f->m, row, part_point(f, FISH_SKIN, add(at, add(i > 3 ? mul(into, -r * HIGH[i]) : mul(z, r * HIGH[i]), add(mul(x, r * OFF[i] * cosf(a)), mul(y, r * OFF[i] * sinf(a))))), t, on));
        }
        for (size_t j = 0; i && j < many; j++) { const size_t k = (j + 1) % many; part_four(f, FISH_SKIN, last.p[j], row.p[j], row.p[k], last.p[k]); }
        last = row;
    }
}
