// The letters of a text, large and small, as Rust has them.
#include "talk/in.h"
#define LOWER small_letters                                  // recipe.h has a word of that name
#include "star/letters.h"

static bool in_runs(uint32_t c, const uint32_t (*runs)[2], size_t n) { size_t lo = 0, hi = n; while (lo < hi) { size_t m = (lo + hi) / 2; if (runs[m][1] < c) lo = m + 1; else hi = m; } return lo < n && runs[lo][0] <= c; }
#define IN(c, runs) in_runs(c, runs, sizeof(runs) / sizeof *(runs))
Ids talk_letters(Mem *m, Text t) { Ids o = {0}; for (const char *p = t.p, *end = t.p + t.n; p < end;) PUSH(m, o, star_in_letter(&p, end)); return o; }
static void small(Mem *m, Ids *o, uint32_t c) {
    size_t n = sizeof TO_LOWER_MORE / sizeof *TO_LOWER_MORE;
    for (size_t i = 0; i < n; i++) if (TO_LOWER_MORE[i][0] == c) { for (int k = 1; k < 4; k++) if (TO_LOWER_MORE[i][k]) PUSH(m, *o, TO_LOWER_MORE[i][k]); return; }
    n = sizeof TO_LOWER / sizeof *TO_LOWER;
    for (size_t i = 0; i < n && TO_LOWER[i].from <= c; i++) if (c <= TO_LOWER[i].to && (c - TO_LOWER[i].from) % TO_LOWER[i].step == 0) { c = (uint32_t)((int32_t)c + TO_LOWER[i].add); break; }
    PUSH(m, *o, c);
}
/// All in small letters, as Rust's `to_lowercase` has it.
Ids talk_small(Mem *m, Ids t) {
    Ids o = {0};
    for (size_t i = 0; i < t.n; i++) {
        uint32_t c = t.p[i];
        if (c < 0x80) { PUSH(m, o, c >= 'A' && c <= 'Z' ? c + 32 : c); continue; }
        if (c != 0x3A3) { small(m, &o, c); continue; }
        // A sigma that ends a word has a form of its own.
        size_t a = i, b = i + 1;
        while (a && IN(t.p[a - 1], IGNORED)) a--;
        while (b < t.n && IN(t.p[b], IGNORED)) b++;
        PUSH(m, o, a && IN(t.p[a - 1], CASED) && !(b < t.n && IN(t.p[b], CASED)) ? 0x3C2 : 0x3C3);
    }
    return o;
}
bool talk_large(uint32_t c) { return IN(c, UPPER); }
