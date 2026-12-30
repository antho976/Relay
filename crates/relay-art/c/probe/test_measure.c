// What is measured for probe/great.c, for setting a bound: test_measure <file.glb ..>, a line for each file, and what is told of it. Built by hand, as skin_of/test_measure.c is.
#include <stdio.h>
#include <time.h>
#include "ask/look.h"
#include "file/bytes.h"
#include "probe/pack.h"
#include "probe/great.h"
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (double)t.tv_sec + (double)t.tv_nsec * 1e-9; }
int main(int n, char **files) {
    for (int i = 1; i < n; i++) {
        Mem own, *m = &own;
        mem_open(m);
        Bytes b = {0};
        FILE *in = fopen(files[i], "rb");
        if (!in) return 1;
        uint8_t part[65536];
        for (size_t k; (k = fread(part, 1, sizeof part, in)) > 0;) bytes_put(m, &b, part, k);
        fclose(in);
        ProbeFile f;
        const char *why = probe_whole(m, files[i], &b);
        if (!why) why = probe_read(m, b.p, b.n, &f);
        if (why) { printf("%s: %s\n", files[i], why); mem_close(m); continue; }
        LIST(const Picture *, Shown);
        Shown all = {0};
        for (size_t k = 0; k < f.images.n; k++) {
            size_t one = 0;
            Picture *p = mem_grow(m, NULL, &one, 1, sizeof *p);
            const char *no;
            const bool is = f.images.p[k].p && look_picture(m, f.images.p[k].p, f.images.p[k].n, p, &no);
            PUSH(m, all, is ? p : NULL);
        }
        const double t0 = now();
        ProbeFinds l = {0};
        const ProbeForm s = probe_sides(m, &f, 3, &l);
        const double t1 = now();
        const ProbeGreats g = probe_great(m, &f, all.p, 3);
        const double t2 = now();
        const ProbeWays w = probe_ways(m, &f);
        double turned = 0., leaning = 0., none = 0., area = 0.;
        for (size_t k = 0; k < w.n; k++) { const ProbeWay *x = &w.p[k]; area += x->area; turned += x->meant ? 0. : x->turned * x->area; leaning += x->leaning * x->area; none += x->none * x->area; }
        area = most(area, 1e-30);
        printf("# %s: %.2f s sides, %.2f s all; %.3g m; backs hole %.4f sheet %.4f inside %.4f turned %.4f through %.4f; against %.4f leaning %.4f none %.4f\n", files[i], t1 - t0, t2 - t1, (double)s.big, (double)s.back[0], (double)s.back[1], (double)s.back[2], (double)s.back[3], (double)s.back[4], turned / area, leaning / area, none / area);
        for (size_t k = 0; k < g.n; k++) printf("  %s (%.2f, %s): %s\n", g.p[k].check, g.p[k].worth, g.p[k].placed ? probe_at(m, g.p[k].at) : "-", g.p[k].text);
        mem_close(m);
    }
    return 0;
}
