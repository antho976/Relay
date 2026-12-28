// The flat cloths of c/cloth, whose types do not go with the calls' own.
#include <float.h>
#include "cloth/cut.h"

void call_cut_rect(Mem *m, double w, double h, double step, D3s *at);
const char *call_cut_outline(Mem *m, D2s outer, const D2s *holes, size_t many, double step, D3s *at);

void call_cut_rect(Mem *m, double w, double h, double step, D3s *at) { size_t n[2]; *at = cloth_rect(m, w, h, step, n).at; }
const char *call_cut_outline(Mem *m, D2s outer, const D2s *holes, size_t many, double step, D3s *at) {
    double lo[2] = {DBL_MAX, DBL_MAX}, hi[2] = {-DBL_MAX, -DBL_MAX}; ClothPattern p = {0}; size_t n = 0;
    for (size_t l = 0; l <= many; l++) { const D2s *of = l ? &holes[l - 1] : &outer; for (size_t i = 0; i < of->n; i++) for (int k = 0; k < 2; k++) { lo[k] = least(lo[k], of->p[i].c[k]); hi[k] = most(hi[k], of->p[i].c[k]); } }
    Why why = cloth_too_large(m, hi[0] - lo[0], hi[1] - lo[1], step);
    if (why) return why;
    why = cloth_outline(m, outer, holes, many, step, &p, &n);
    if (!why) *at = p.at;
    return why;
}
