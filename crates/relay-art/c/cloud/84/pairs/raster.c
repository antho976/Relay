#include <math.h>
#include <stdint.h>
// Orthographic: p in pixels (x right, y down, z toward the eye). id: -1 for none; b: two shares; z.
void raster(const double *p, const int32_t *f, int64_t nf, int w, int h, int32_t *id, float *b, float *z) {
    for (int64_t i = 0; i < (int64_t)w * h; i++) { id[i] = -1; z[i] = -1e30f; }
    for (int64_t t = 0; t < nf; t++) {
        const double *a = p + 3 * f[3*t], *q = p + 3 * f[3*t+1], *c = p + 3 * f[3*t+2];
        double d = (q[0]-a[0])*(c[1]-a[1]) - (q[1]-a[1])*(c[0]-a[0]);
        if (!(d < 0)) continue;     // seen from behind (y goes down)
        double x0 = fmin(a[0], fmin(q[0], c[0])), x1 = fmax(a[0], fmax(q[0], c[0])), y0 = fmin(a[1], fmin(q[1], c[1])), y1 = fmax(a[1], fmax(q[1], c[1]));
        int i0 = (int)fmax(ceil(x0 - .5), 0), i1 = (int)fmin(floor(x1 - .5), w - 1), j0 = (int)fmax(ceil(y0 - .5), 0), j1 = (int)fmin(floor(y1 - .5), h - 1);
        for (int j = j0; j <= j1; j++) for (int i = i0; i <= i1; i++) {
            double x = i + .5, y = j + .5, v = ((x-a[0])*(c[1]-a[1]) - (y-a[1])*(c[0]-a[0])) / d, u = ((q[0]-a[0])*(y-a[1]) - (q[1]-a[1])*(x-a[0])) / d;
            if (v < 0 || u < 0 || u + v > 1) continue;
            double zz = a[2] + v * (q[2]-a[2]) + u * (c[2]-a[2]); int64_t k = (int64_t)j * w + i;
            if (zz > z[k]) { z[k] = (float)zz; id[k] = (int32_t)t; b[2*k] = (float)v; b[2*k+1] = (float)u; }
        }
    }
}
