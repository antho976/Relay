#include "stuff/said.h"
#include "stuff/marked.h"

static V3 way_of(const Marked *h, const Round *at, V3 n) {
    V3 first = at->v[0] < h->skin.n ? h->skin.p[at->v[0]].way : v3(0.f, 0.f, 0.f), sum = v3(0.f, 0.f, 0.f);
    for (int j = 0; j < 3; j++) {
        V3 d = at->v[j] < h->skin.n ? h->skin.p[at->v[j]].way : v3(0.f, 0.f, 0.f);
        sum = add(sum, mul(d, dot(d, first) < 0.f ? -at->w[j] : at->w[j]));
    }
    return unit(sub(sum, mul(n, dot(sum, n))));
}
static float much(const Marked *h, const Round *at, uint32_t k) {
    float sum = -0.f;
    for (int j = 0; j < 3; j++) sum += (at->v[j] < h->skin.n ? h->skin.p[at->v[j]].is[k] : 0.f) * at->w[j];
    return sum;
}

typedef struct { V3s p, way; Floats on; Bytes is; } NetRoom;
static const char ROOM_P, ROOM_WAY, ROOM_ON, ROOM_IS;
/// A net of furrows, as much of it as is there. Several coats ask for each.
static void net(const Marked *h, uint32_t k, float apart, float long_, float broad, Batch *b, Floats out) {
    const size_t n = out.n;
    bool fresh;
    float *had = batch_kept(b, (const char *)h + k, sizeof *had, &fresh);
    if (!fresh) { copy(out.p, had, n * sizeof *had); return; }
    apart = apart * h->s;
    float shown = smoothstep((apart / at_least(b->px, 1e-9f) - 2.f) / 2.f);
    if (shown <= 0.f || !b->of.n || !h->skin.n) { FILL(out, 0.f); copy(had, out.p, n * sizeof *had); return; }
    // A line is no thinner than the pixels can hold.
    broad = fleast(fmost(broad, 1.5f * b->px / apart), 0.6f);
    bool own;
    NetRoom r = {.p = {batch_kept(b, &ROOM_P, sizeof(V3), &own), n, n}, .way = {batch_kept(b, &ROOM_WAY, sizeof(V3), &own), n, n}, .on = {batch_kept(b, &ROOM_ON, sizeof(float), &own), n, n}, .is = {batch_kept(b, &ROOM_IS, 1, &own), n, n}};
    for (size_t i = 0; i < n; i++) {
        const Round *at = &AT(b->of, i);
        r.on.p[i] = much(h, at, k);
        r.is.p[i] = r.on.p[i] > 0.004f;
        r.p.p[i] = mul(b->p.p[i], 1.f / apart);
        r.way.p[i] = r.is.p[i] ? way_of(h, at, b->n.p[i]) : v3(0.f, 0.f, 0.f);
    }
    noise_furrows(r.is, r.p, b->n, r.way, long_, broad, 0x51e + k, out);
    for (size_t i = 0; i < n; i++) out.p[i] *= r.on.p[i] * shown;
    copy(had, out.p, n * sizeof *had);
}
static const float NETS[2][3] = {{0.0105f, 3.0f, 0.34f}, {0.0038f, 2.2f, 0.36f}};

static void ink(const Marked *h, bool drawn, const Batch *b, Floats out) {
    for (size_t i = 0; i < out.n; i++) {
        size_t best = 0;
        float far = 0.f;
        for (size_t c = 0; c < h->charts; c++) {
            float d = h->within(h->of, c, &AT(b->of, i));
            if (!c || rank(d) >= rank(far)) { best = c; far = d; }
        }
        out.p[i] = drawn ? (h->charts ? far : -1.f) : h->charts ? h->cover(h->of, best, far, b->px) : 0.f;
    }
}

void marked_run(const Marked *h, uint32_t is, Batch *b, Floats out) {
    const size_t n = out.n;
    if (!h) { FILL(out, 0.f); return; }
    if (n != b->p.n) give_up("a skin asked at other places than there are");
    if (is >= HIDE_IS_PORE && is <= HIDE_IS_NETTED) {
        const uint32_t k = is - HIDE_IS_PORE;
        if (is >= HIDE_IS_FOLDED) { const float *of = NETS[is - HIDE_IS_FOLDED]; net(h, k, of[0], of[1], of[2], b, out); return; }
        for (size_t i = 0; i < n; i++) out.p[i] = much(h, &AT(b->of, i), k);
        return;
    }
    if (is == HIDE_IS_SUNK) {
        // As deep as they are large.
        static const float DEEP[2] = {0.085f, 0.050f};
        static const char ROOM_ONE;
        bool own;
        Floats one = {batch_kept(b, &ROOM_ONE, sizeof(float), &own), n, n};
        FILL(out, 0.f);
        for (uint32_t k = 0; k < 2; k++) {
            net(h, HIDE_IS_FOLDED + k - HIDE_IS_PORE, NETS[k][0], NETS[k][1], NETS[k][2], b, one);
            float deep = DEEP[k] * NETS[k][0] * h->s;
            for (size_t i = 0; i < n; i++) out.p[i] += one.p[i] * deep;
        }
        return;
    }
    if (h->charts || is == HIDE_IS_DRAWN) {
        if (is == HIDE_IS_DRAWN || is == HIDE_IS_INK) ink(h, is == HIDE_IS_DRAWN, b, out); else FILL(out, 0.f);
        return;
    }
    if (is >= MARKED_SAYS) give_up("a number no skin has");
    bool fresh;
    float (*had)[MARKED_SAYS] = batch_kept(b, (const char *)h + 8, sizeof *had, &fresh);
    if (fresh) { memset(had, 0, n * sizeof *had); h->run(h->of, b->p, b->n, b->px, had); }
    for (size_t i = 0; i < n; i++) out.p[i] = had[i][is];
}
