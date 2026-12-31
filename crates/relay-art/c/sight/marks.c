// Whether a model is too clean beside the photograph it is made after: how strongly threads, scratches, pores and stains stand out in the plain places of each stuff, in the one and in the
// other. Forms, folds and edges are none of it, and neither is how bright or how hard the light is: a photograph is harder than a model at every size, so only much more is told.
// Never that a model is too dirty: a photograph has more of such contrast than even a dirty one, or is soft and has none (told by neither). See sight.h.
#include "sight/in.h"

enum { WIN = 14, WINS = WIN * WIN, TERMS = 6, LEAST_WINS = 20 };
#define DARK .008f                                   // of white: under it a photograph has no more to tell
#define FLOOR .004f
/// What a bent plane is made of in a window, each of length one and square to the others.
static void planes_of(float q[TERMS][WINS]) {
    for (int t = 0; t < TERMS; t++) {
        for (int i = 0; i < WINS; i++) { const float x = ((float)(i % WIN) - 6.5f) / 6.5f, y = ((float)(i / WIN) - 6.5f) / 6.5f; q[t][i] = (float[TERMS]){1.f, x, y, x * x, y * y, x * y}[t]; }
        for (int o = 0; o <= t; o++) {
            float by = 0.f;
            for (int i = 0; i < WINS; i++) by += q[t][i] * q[o][i];
            for (int i = 0; i < WINS; i++) q[t][i] = o < t ? q[t][i] - by * q[o][i] : q[t][i] / sqrtf(by);
        }
    }
}
/// How far a window strays from a bent plane laid through it; `bent`: and how far that plane goes itself.
static float strays(const float z[WINS], float q[TERMS][WINS], float *bent) {
    float all = 0.f, by[TERMS] = {0.f}, slow = 0.f;
    for (int t = 0; t < TERMS; t++) for (int i = 0; i < WINS; i++) by[t] += z[i] * q[t][i];
    for (int t = 1; t < TERMS; t++) slow += by[t] * by[t];
    for (int i = 0; i < WINS; i++) { float r = z[i]; for (int t = 0; t < TERMS; t++) r -= by[t] * q[t][i]; all += r * r; }
    *bent = sqrtf(slow / (float)WINS);
    return sqrtf(all / (float)WINS);
}
/// As the eight bits of a photograph would have it.
static float held(float y) { return material_to_linear(roundf(material_to_srgb(withinf(y, 0.f, 1.f)) * 255.f) / 255.f); }
static float share_of(const Floats *f, size_t of4) { return AT(*f, (f->n - 1) * of4 / 4); }

const char *sight_marks(Mem *to, const SightMarks *s) {
    typedef struct { float times, metre; size_t stuff; } Clean;
    struct { Clean *p; size_t n, cap; } all = {0};
    Mem own, *m = &own;
    mem_open(m);
    float q[TERMS][WINS];
    planes_of(q);
    struct { size_t *p; size_t n, cap; } wins = {0};
    Floats lights[2] = {{0}, {0}}, marks[2] = {{0}, {0}}, metres = {0};
    for (size_t k = 0; k < s->names_n; k++) {
        if (!s->names[k]) continue;
        wins.n = metres.n = 0;
        for (int e = 0; e < 2; e++) lights[e].n = marks[e].n = 0;
        for (size_t y = 0; y + WIN <= s->h; y += WIN) for (size_t x = 0; x + WIN <= s->w; x += WIN) {
            float sum[2] = {0.f, 0.f};
            bool good = true;
            for (size_t i = 0; i < WINS && good; i++) {
                const size_t at = (y + i / WIN) * s->w + x + i % WIN;
                good = AT(s->stuff, at) == k;
                if (good) { sum[0] += AT(s->photo, at); sum[1] += AT(s->model, at); }
            }
            if (!good || sum[0] < DARK * (float)WINS || !(sum[1] > 1e-5f * (float)WINS)) continue;
            PUSH(m, wins, y * s->w + x);
            for (int e = 0; e < 2; e++) PUSH(m, lights[e], sum[e] / (float)WINS);
            PUSH(m, metres, AT(s->metre, (y + WIN / 2) * s->w + x + WIN / 2));
        }
        if (wins.n < LEAST_WINS) continue;
        for (int e = 0; e < 2; e++) subject_sort(m, &lights[e]);
        subject_sort(m, &metres);
        // The model as bright as the photograph is on this stuff.
        const float gain = share_of(&lights[0], 2) / share_of(&lights[1], 2);
        for (size_t i = 0; i < wins.n; i++) {
            float z[2][WINS], stray[2], bent[2];
            for (size_t j = 0; j < WINS; j++) { const size_t at = wins.p[i] + j / WIN * s->w + j % WIN; z[0][j] = logf(AT(s->photo, at) + FLOOR); z[1][j] = logf(held(AT(s->model, at) * gain) + FLOOR); }
            for (int e = 0; e < 2; e++) stray[e] = strays(z[e], q, &bent[e]);
            if (bent[0] < .25f) for (int e = 0; e < 2; e++) PUSH(m, marks[e], stray[e]);
        }
        if (marks[0].n < LEAST_WINS) continue;
        for (int e = 0; e < 2; e++) subject_sort(m, &marks[e]);
        float times[4];
        for (size_t t = 1; t < 4; t++) times[t] = share_of(&marks[0], t) / mostf(share_of(&marks[1], t), .004f);
        if (times[2] >= 2.05f && times[1] >= 1.6f && times[3] >= 1.6f && share_of(&marks[0], 2) >= .08f) PUSH(m, all, ((Clean){times[2], share_of(&metres, 2), k}));
    }
    const char *out = NULL;
    if (all.n) {
        enum { NAMED = 4 };
        const char *l = "";
        float fine = 0.f;
        for (size_t n = 0; n < all.n && n < NAMED; n++) {
            size_t best = 0;
            for (size_t i = 1; i < all.n; i++) if (all.p[i].times > all.p[best].times) best = i;
            fine = mostf(fine, all.p[best].metre * 1000.f);
            const char *name = s->names[all.p[best].stuff];
            size_t long_ = strlen(name);
            while (long_ > 1 && name[long_ - 1] == ' ') long_--;
            l = ask_say(m, "%s%s%.1f%s on %.*s", l, n ? ", " : "", (double)all.p[best].times, n ? "" : " times as strong", (int)long_, name);
            all.p[best].times = 0.f;
        }
        if (all.n > NAMED) l = ask_say(m, "%s and %zu more", l, all.n - NAMED);
        out = ask_say(to, "too clean or too smooth: in plain places the photo's fine marks (threads, scratches, pores, stains of %.2g to %.2g mm) are %s", (double)(fine * 1.5f), (double)(fine * 5.f), l);
    }
    mem_close(m);
    return out;
}
