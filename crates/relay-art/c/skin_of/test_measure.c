// What is measured of a model's pictures, for setting a bound: test_measure <file.glb ..>, a line for each stuff. Built by hand:
//   clang <flags of check.sh> -O2 skin_of/test_measure.c $(ls */*.c | grep -vE '/(test|fuzz)|^art/' | ./kept.sh ..) $(other/build.sh clang++) -lm
#include "probe/pack.h"
#include "skin_of/in.h"
#include <stdlib.h>
static void hears(const char *stuff, const DyedNumbers *n) {
    if (!stuff) { printf("LIT %.3f times %.2f no %.3f of %.0f\n", n->lit, n->lit_by, n->lit_no, n->lit_of); return; }
    printf("%-24.24s light %.4f %.4f %.4f metal %.3f %.3f %.3f rough %.2f %.2f %.2f | dark %.3f bright %.3f metal %.2f dull %.3f copy %.3f/%.4f | ", stuff, n->part[0][0], n->part[0][1], n->part[0][2], n->part[1][0], n->part[1][1], n->part[1][2], n->part[2][0], n->part[2][1], n->part[2][2], n->dark, n->bright, n->metal, n->metal_dark, n->copy, n->copy_off);
    for (int i = 0; i < 2; i++) for (int k = 0; k < 4; k++) if (n->votes[i][k][0] > 0.) printf("%s%d:%.0f %.2f/%.2f ", i ? "M" : "V", k, n->votes[i][k][0], n->votes[i][k][1], n->votes[i][k][2]);
    printf("| ring %.2f %.2f %.2f %.2f long %.2f | soft %.3f of %.2f | tile %.1f blotch %.3f torn %.1f %.1f grain %.2f | again %.2f at %.0f lone %.1f\n", n->ring[0], n->ring[1], n->ring[2], n->ring[3], n->ring_n, n->soft, n->soft_of, n->tile[0], n->tile[1], n->tile[2], n->tile[3], n->tile[4], n->again, n->again_px, n->lone);
}
int main(int n, char **files) {
    for (int i = 1; i < n; i++) {
        Mem own, *m = &own;
        mem_open(m);
        Bytes b = {0};
        FILE *f = fopen(files[i], "rb");
        if (!f) return 1;
        uint8_t part[65536];
        for (size_t k; (k = fread(part, 1, sizeof part, f)) > 0;) bytes_put(m, &b, part, k);
        fclose(f);
        const char *why = probe_whole(m, files[i], &b);
        ProbeFile file;
        if (!why) why = probe_read(m, b.p, b.n, &file);
        if (why) { printf("%s: %s\n", files[i], why); mem_close(m); continue; }
        ProbeFinds l = {0};
        const ProbeForm s = probe_form(m, &file, 4, &l);
        file.hears = hears;
        printf("# %s\n", files[i]);
        l.n = 0;
        probe_skin(m, &file, &s, 4, &l);
        for (size_t k = 0; k < l.n; k++) if (strncmp(l.p[k].check, "uv_", 3) || !strcmp(l.p[k].check, "uv_bleed")) printf("%c %s: %s\n", l.p[k].quiet ? '~' : '=', l.p[k].check, l.p[k].message);
        mem_close(m);
    }
    return 0;
}
