// Where goods can stand on a thing. It is looked down on through a net of places: each keeps every height its skin is met at and which way that looks, so a
// board is what looks up with air over it. The largest square of each height is taken out of what is there, and again from what is left.
#include "goods/tops.h"
#include "base/sort.h"

enum { AT_LEVEL = 4, SEAM = 2 };
#define MOST 220.
#define LEAST_HIGH .045
#define LEAST_SIDE .07
typedef struct { float z; bool up, flat; } Met;
typedef struct { uint32_t cell; float z, high; } Free;
LIST(Met, Mets);
LIST(Free, Frees);
LIST(Mets, Cells);
LIST(bool, Ways);
LIST(uint32_t, Counts);
typedef struct { size_t x0, x1, y0, y1; double area; } Square_;

/// The largest that is all there, by how many places on end each stands on.
static Square_ largest(const Ways *there, Counts *tall, Counts *from, size_t nx, size_t ny) {
    Square_ best = {0};
    FILL(*tall, 0);
    for (size_t j = 0; j < ny; j++) {
        size_t n = 0;
        for (size_t i = 0; i < nx; i++) AT(*tall, i) = AT(*there, j * nx + i) ? AT(*tall, i) + 1 : 0;
        for (size_t i = 0; i <= nx; i++) {
            const uint32_t h = i < nx ? AT(*tall, i) : 0;
            while (n && AT(*tall, AT(*from, n - 1)) >= h) {
                const size_t high = AT(*tall, AT(*from, --n)), x0 = n ? AT(*from, n - 1) + 1 : 0;
                const double area = (double)high * (double)(i - x0);
                if (area > best.area) best = (Square_){x0, i, j + 1 - high, j + 1, area};
            }
            if (i < nx) AT(*from, n++) = (uint32_t)i;
        }
    }
    return best;
}
void goods_tops(Mem *m, const Tri3s *of, GoodsTops *out) {
    *out = (GoodsTops){0};
    if (!of->n) return;
    V3 lo = of->p[0].p[0], hi = lo;
    for (size_t i = 0; i < of->n; i++) for (int k = 0; k < 3; k++) for (int c = 0; c < 3; c++) { const float v = of->p[i].p[k].c[c]; if (!(fabsf(v) < 1e4f)) return; if (v < lo.c[c]) lo.c[c] = v; if (v > hi.c[c]) hi.c[c] = v; }
    const double w = (double)hi.c[0] - (double)lo.c[0], d = (double)hi.c[1] - (double)lo.c[1], cell = most(most(w, d) / MOST, .008);
    if (w < LEAST_SIDE || d < LEAST_SIDE) return;
    // Off the round numbers, where edges lie.
    const double ox = (double)lo.c[0] + cell * .4913, oy = (double)lo.c[1] + cell * .4877; const size_t nx = (size_t)(w / cell) + 1, ny = (size_t)(d / cell) + 1;
    Cells met = {0};
    for (size_t i = 0; i < nx * ny; i++) PUSH(m, met, (Mets){0});
    for (size_t i = 0; i < of->n; i++) {
        const V3 *p = of->p[i].p; const double ax = (double)p[0].c[0], ay = (double)p[0].c[1], ux = (double)p[1].c[0] - ax, uy = (double)p[1].c[1] - ay, vx = (double)p[2].c[0] - ax, vy = (double)p[2].c[1] - ay, det = ux * vy - uy * vx, az = (double)p[0].c[2], uz = (double)p[1].c[2] - az, vz = (double)p[2].c[2] - az;
        if (fabs(det) < 1e-12) continue;
        // Nothing stays on what falls away by over 30 degrees.
        const bool flat = hypot(uy * vz - uz * vy, uz * vx - ux * vz) < .58 * fabs(det);
        const double x0 = least(ax, least(ax + ux, ax + vx)), x1 = most(ax, most(ax + ux, ax + vx)), y0 = least(ay, least(ay + uy, ay + vy)), y1 = most(ay, most(ay + uy, ay + vy));
        const size_t i0 = (size_t)most(0., ceil((x0 - ox) / cell)), j0 = (size_t)most(0., ceil((y0 - oy) / cell));
        for (size_t y = j0; y < ny && oy + (double)y * cell <= y1; y++) for (size_t x = i0; x < nx && ox + (double)x * cell <= x1; x++) {
            const double qx = ox + (double)x * cell - ax, qy = oy + (double)y * cell - ay, a = (qx * vy - qy * vx) / det, b = (ux * qy - uy * qx) / det;
            if (a >= 0. && b >= 0. && a + b <= 1.) PUSH(m, AT(met, y * nx + x), (Met){(float)(az + a * uz + b * vz), det > 0., flat});
        }
    }
    Frees all = {0};
    for (size_t c = 0; c < nx * ny; c++) {
        Mets *l = &AT(met, c);
        for (size_t i = 1; i < l->n; i++) for (size_t k = i; k && l->p[k].z < l->p[k - 1].z; k--) { const Met t = l->p[k]; l->p[k] = l->p[k - 1]; l->p[k - 1] = t; }
        for (size_t i = 0; i < l->n; i++) {
            size_t k = i + 1;
            if (!l->p[i].up || !l->p[i].flat) continue;
            while (k < l->n && l->p[k].z < l->p[i].z + 2e-4f) k++;
            // What looks up next is met from inside: there is no air between.
            if (k < l->n && l->p[k].up) continue;
            const float high = k < l->n ? l->p[k].z - l->p[i].z : 9.f;
            if (high >= (float)LEAST_HIGH) PUSH(m, all, (Free){(uint32_t)c, l->p[i].z, high});
        }
    }
    Keyeds order = {0}, spare = {0};
    for (size_t i = 0; i < all.n; i++) PUSH(m, order, (Keyed){(uint64_t)(((double)all.p[i].z + 1e4) * 1e5), (uint32_t)i});
    sort_keyed(m, &order, &spare, 1);
    Ways there = {0}; Floats high = {0}, at_z = {0}; Counts tall = {0}, from = {0}; Frees seams = {0};
    SIZED(m, there, nx * ny); SIZED(m, high, nx * ny); SIZED(m, at_z, nx * ny); SIZED(m, tall, nx); SIZED(m, from, nx);
    for (size_t i = 0, e; i < order.n; i = e) {
        const float z = AT(all, order.p[i].v).z;
        for (e = i; e < order.n && AT(all, order.p[e].v).z - z < .004f; e++) {}
        // A slope has a little at every height: none of it is a place, and there are many.
        if ((double)(e - i) * cell * cell < .004) continue;
        FILL(there, false); FILL(high, 0.f); FILL(at_z, 0.f);
        for (size_t q = i; q < e; q++) { const Free *f = &AT(all, order.p[q].v); AT(there, f->cell) = true; AT(high, f->cell) = f->high; AT(at_z, f->cell) = f->z; }
        // The seam between two boards is bridged, and nothing that stands up in between: over a seam its height is met by nothing.
        for (size_t c = 0; c < nx * ny; c++) {
            const size_t x = c % nx, y = c / nx; bool clear = !AT(there, c);
            for (size_t q = 0; clear && q < AT(met, c).n; q++) { const float by = AT(AT(met, c), q).z - z; clear = !(by > .002f && by < .06f); }
            for (size_t step = 0; clear && step < 2; step++) {
                const size_t on = step ? nx : 1, at = step ? y : x, end = step ? ny : nx; float side[2] = {0.f, 0.f};
                for (size_t q = 1; q <= SEAM; q++) { if (at >= q && side[0] <= 0.f && AT(there, c - q * on)) side[0] = AT(high, c - q * on); if (at + q < end && side[1] <= 0.f && AT(there, c + q * on)) side[1] = AT(high, c + q * on); }
                if (side[0] > 0.f && side[1] > 0.f) { PUSH(m, seams, (Free){(uint32_t)c, z, leastf(side[0], side[1])}); break; }
            }
        }
        for (size_t q = 0; q < seams.n; q++) { const Free *f = &AT(seams, q); AT(there, f->cell) = true; AT(high, f->cell) = f->high; }
        seams.n = 0;
        for (int k = 0; k < AT_LEVEL; k++) {
            const Square_ s = largest(&there, &tall, &from, nx, ny); const double x = (double)(s.x1 - s.x0) * cell, y = (double)(s.y1 - s.y0) * cell; float free_ = 9.f;
            if (x - cell < LEAST_SIDE || y - cell < LEAST_SIDE || x * y < .008) break;
            float top = z;
            for (size_t b = s.y0; b < s.y1; b++) for (size_t a = s.x0; a < s.x1; a++) { const size_t c = b * nx + a; if (AT(high, c) < free_) free_ = AT(high, c); if (AT(at_z, c) > top) top = AT(at_z, c); AT(there, c) = false; }
            const double x0 = ox + ((double)s.x0 - .4913) * cell, y0 = oy + ((double)s.y0 - .4877) * cell, in = cell * .5;
            PUSH(m, *out, (GoodsTop){{{x0 + in, y0 + in}}, {{x0 + x - in, y0 + y - in}}, (double)top, (double)free_});
        }
    }
    // A top is told by its highest place, and by that two close ones may stand the other way round.
    for (size_t i = 1; i < out->n; i++) for (size_t k = i; k && out->p[k].z < out->p[k - 1].z; k--) { const GoodsTop was = out->p[k]; out->p[k] = out->p[k - 1]; out->p[k - 1] = was; }
}
