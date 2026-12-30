// An eye that nobody sees, for it lies under the skin of its head. Of whatever else is out of sight (an engine, teeth behind shut lips, a bolt's shaft) one cannot
// tell whether it is to be; an eye is made to be seen.
#include "check/spoilt.h"

#define F(...) jot_fmt(m, __VA_ARGS__)
enum { LOOKS = 160, WAYS = 24 };
static bool letter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
/// Whether a name says an eye: "Eye_L", "M_LeftIris", and not an eyelid, an eyebolt or an eyepiece.
static bool of_eye(const char *name) {
    static const char *const IS[] = {"eye", "eyes", "eyeball", "eyeballs", "iris", "irises", "sclera", "cornea", "pupil", "pupils"}, *const NOT[] = {"lid", "lids", "brow", "brows", "lash", "lashes", "socket", "sockets", "patch", "shadow", "liner", "bolt", "hook", "screw", "piece", "glass", "glasses", "wear", "ring", "hole", "let", "slit"};
    bool is = false;
    for (const char *p = name ? name : ""; *p;) {
        char word[16];
        size_t n = 0;
        while (*p && !letter(*p)) p++;
        for (; letter(p[n]) && !(n && p[n] >= 'A' && p[n] <= 'Z' && p[n - 1] >= 'a'); n++) if (n < sizeof word - 1) word[n] = (char)(p[n] | 32);
        p += n;
        word[n < sizeof word - 1 ? n : sizeof word - 1] = 0;
        for (size_t i = 0; i < sizeof IS / sizeof *IS; i++) is |= !strcmp(word, IS[i]);
        for (size_t i = 0; i < sizeof NOT / sizeof *NOT; i++) if (!strcmp(word, NOT[i])) return false;
    }
    return is;
}
typedef struct { const CheckSpoilt *w; const Flags *eye; } Hides;
/// What hides it: no eye, nothing one sees through, no hair.
static bool hides(const void *of, uint32_t t) {
    const Hides *x = of;
    const uint32_t part = AT(x->w->home, t), i = AT(x->w->f->parts, part).mat;
    const ProbeMat *m = i < x->w->f->mats.n ? &x->w->f->mats.p[i] : NULL;
    return !AT(*x->eye, part) && !(m && (m->clear || m->cut || m->blend));
}
static bool met(void *of, const Met *h) { return hides(of, h->tri); }
void check_buried(CheckSpoilt *w) {
    Mem *m = w->m, own;
    const ProbeForm *s = w->s;
    const ProbeFile *f = w->f;
    Flags eye = {0};
    bool any = false, other = false;
    SIZED(m, eye, f->parts.n);
    for (size_t i = 0; i < f->parts.n; i++) {
        const uint32_t k = f->parts.p[i].mat;
        // Its stuff says it; a node named so may hold its lids as well.
        eye.p[i] = k < f->mats.n && of_eye(f->mats.p[k].name);
        any |= eye.p[i] != 0;
        other |= !eye.p[i];
    }
    if (!any || !other) return;
    mem_open(&own);
    // Each eye by itself: its ball, its iris and the clear skin over them are pieces whose boxes meet.
    const size_t n = s->pieces.n;
    Ids of = {0};
    SIZED(&own, of, n);
    size_t many = 0;
    for (size_t i = 0; i < n; i++) of.p[i] = AT(eye, s->pieces.p[i].part) ? (uint32_t)i : PROBE_NONE;
    for (bool more = true; more;) {
        more = false;
        for (size_t i = 0; i < n; i++) for (size_t k = 0; of.p[i] != PROBE_NONE && k < i; k++) {
            if (of.p[k] == PROBE_NONE || of.p[k] == of.p[i]) continue;
            const ProbePiece *a = &s->pieces.p[i], *b = &s->pieces.p[k];
            bool apart = false;
            for (int c = 0; c < 3; c++) apart |= a->lo.c[c] > b->hi.c[c] || b->lo.c[c] > a->hi.c[c];
            if (!apart) { of.p[i] = of.p[k] = of.p[i] < of.p[k] ? of.p[i] : of.p[k]; more = true; }
        }
        if (++many > 64) { mem_close(&own); return; }           // no pair of eyes, but a swarm of them
    }
    const Wide tree = bvh_wide(&own, &s->tree, w->threads);
    Hides by = {w, &eye};
    ProbeSpots at = {0};
    ProbeMarks marks = {0};
    for (size_t g = 0; g < n; g++) {
        if (of.p[g] != g) continue;
        size_t all = 0, nth = 0;
        bool seen = false;
        float least_ = INFINITY;
        uint32_t over = PROBE_NONE;
        for (size_t t = 0; t < w->way.n; t++) { const bool is = of.p[AT(s->piece, t)] == g; all += is; seen |= is && AT(s->seen.looks, t); }
        const size_t step = all / LOOKS + 1;
        for (size_t t = 0; t < w->way.n && !seen; t++) {
            if (of.p[AT(s->piece, t)] != g || nth++ % step) continue;
            V3 p = v3(0.f, 0.f, 0.f), way = w->way.p[t];
            for (size_t k = 0; k < 3; k++) p = add(p, mul(AT(s->mesh.at, AT(s->mesh.corners, t * 3 + k)), 1.f / 3.f));
            if (!(len(way) > .5f)) continue;
            // It is under the skin where the first thing over it, whichever way one looks, turns its back to it. One that is behind a visor or a lid has their front there.
            for (int k = 0; k <= WAYS && !seen; k++) {
                const float z = 1.f - ((float)k + .5f) / (float)WAYS, r = sqrtf(mostf(1.f - z * z, 0.f)), a = 2.3999632f * (float)k;
                V3 to = k == WAYS ? way : v3(r * cosf(a), r * sinf(a), k % 2 ? z : -z);
                if (dot(to, way) < 0.f) to = mul(to, -1.f);
                Met h;
                if (dot(to, way) < .1f) continue;
                if (!wide_first(&tree, 0, add(p, mul(to, 1e-5f * s->big)), to, 4.f * s->big, met, &by, &h)) { seen = true; break; }
                seen = dot(AT(w->way, h.tri), to) < 0.f;
                if (k == WAYS && !seen && h.t < least_) { least_ = h.t; over = w->home.p[h.tri]; }
            }
        }
        if (seen || over == PROBE_NONE) continue;
        const ProbePiece *p = &s->pieces.p[g];
        PUSH(m, at, ((ProbeSpot){p->mid, least_, 1, p->part, F("%s under %s", probe_mm(m, (double)least_), AT(f->parts, over).mat < f->mats.n && f->mats.p[f->parts.p[over].mat].name ? f->mats.p[f->parts.p[over].mat].name : "its skin")}));
        for (size_t t = 0; f->marked && t < w->way.n; t++) if (of.p[AT(s->piece, t)] == g) check_face(w, &marks, (uint32_t)t);
    }
    mem_close(&own);
    if (!at.n) return;
    const char *t = "";
    for (size_t i = 0; i < at.n && i < 3; i++) t = F("%s%s%s, %s", t, i ? "; " : "", probe_at(m, at.p[i].at), at.p[i].also);
    check_told(w, "buried", F("%zu eye%s nobody sees, all of it lies inside the head: %s", at.n, at.n == 1 ? "" : "s", t), "bring it out by more than that, or open the skin before it", at, "m under the skin")->marks = marks;
}
