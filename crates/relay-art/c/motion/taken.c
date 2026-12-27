#pragma GCC diagnostic ignored "-Wpragmas"
#pragma GCC diagnostic ignored "-Wunknown-warning-option"
#pragma GCC diagnostic ignored "-Wc23-extensions"
#include "motion/move.h"

const char *const taken_CREDIT[2] = {
    "100STYLE (Ian Mason, Sebastian Starke, Taku Komura: Real-Time Style Modelling of Human Locomotion via Feature-Wise Transformations and Local Motion Phases, 2022), https://doi.org/10.5281/zenodo.8127870, CC BY 4.0 (https://creativecommons.org/licenses/by/4.0/), changed",
    "Touché sword fighting recordings (Javier Dehesa, Andrew Vidler, Christof Lutteroth, Julian Padget: Touché: Data-Driven Interactive Sword Fighting in Virtual Reality, CHI 2020), https://researchdata.bath.ac.uk/754, CC BY 4.0 (https://creativecommons.org/licenses/by/4.0/), changed",
};

TakenRows taken_smooth(Mem *m, TakenRows at) {
    static const float MUCH[8] = {1.f, 1.f, 1.f, 1.f, 0.85f, 0.6f, 0.3f, 0.1f};
    size_t n = at.n;
    TakenRows o = {0};
    SIZED(m, o, n);
    for (size_t i = 0; i < n; i++) o.p[i] = (TakenRow){0};
    for (size_t k = 0; k < 8; k++) {
        TakenRow s = {0}, c = {0};
        for (size_t i = 0; i < n; i++) {
            float a = TAUf * (float)((k * i) % n) / (float)n, y = sinf(a), x = cosf(a);
            for (int j = 0; j < TAKEN_WIDE; j++) { s.c[j] += at.p[i].c[j] * y; c.c[j] += at.p[i].c[j] * x; }
        }
        float by = MUCH[k] * (k == 0 ? 1.f : 2.f) / (float)n;
        for (size_t i = 0; i < n; i++) {
            float a = TAUf * (float)((k * i) % n) / (float)n, y = sinf(a), x = cosf(a);
            for (int j = 0; j < TAKEN_WIDE; j++) o.p[i].c[j] += by * (s.c[j] * y + c.c[j] * x);
        }
    }
    return o;
}
TakenRow taken_between(TakenRows at, double u) {
    size_t n = at.n;
    double t = remd(u, 1.) * (double)n;
    if (!n) give_up("a cycle of no moments");
    size_t i = place(t) % n;
    float x = (float)fractd(t), x2 = x * x, x3 = x * x * x;
    const float *a = at.p[(i + n - 1) % n].c, *b = at.p[i].c, *c = at.p[(i + 1) % n].c, *d = at.p[(i + 2) % n].c;
    TakenRow o;
    for (int k = 0; k < TAKEN_WIDE; k++)
        o.c[k] = 0.5f * (2.f * b[k] + (c[k] - a[k]) * x + (2.f * a[k] - 5.f * b[k] + 4.f * c[k] - d[k]) * x2 + (3.f * (b[k] - c[k]) + d[k] - a[k]) * x3);
    return o;
}

// ---- the file, read once for the program
static const unsigned char FILE_[] = {
#embed "../../assets/motion/motion.bin"
};
enum { MOST_CYCLES = 256 };
static Cycle all[MOST_CYCLES];
static TakenRow rows[sizeof FILE_ / (2 * TAKEN_WIDE) + 1];
static size_t many;
static pthread_once_t once = PTHREAD_ONCE_INIT;
static uint32_t whole4(const unsigned char *b) { return (uint32_t)b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24; }
static float real4(const unsigned char *b) { uint32_t x = whole4(b); float f; memcpy(&f, &x, 4); return f; }

static void read_all(void) {
    size_t at = 12, end = sizeof FILE_, used = 0;
    if (end < at || memcmp(FILE_, "RAMOTION", 8)) return;
    size_t n = whole4(FILE_ + 8);
    if (n > MOST_CYCLES) return;
    for (size_t c = 0; c < n; c++) {
        if (end - at < 36 + 28 + 4 * TAKEN_WIDE) return;
        Cycle *o = &all[c];
        memcpy(o->style, FILE_ + at, 16);
        memcpy(o->kind, FILE_ + at + 16, 16);
        size_t moments = whole4(FILE_ + at + 32);
        at += 36;
        float *to[7] = {&o->pace, &o->long_, &o->stand, &o->apart, &o->toes, &o->low, &o->seconds}, step[TAKEN_WIDE];
        for (int k = 0; k < 7; k++) *to[k] = real4(FILE_ + at + 4 * k);
        at += 28;
        for (int k = 0; k < TAKEN_WIDE; k++) step[k] = real4(FILE_ + at + 4 * k);
        at += 4 * TAKEN_WIDE;
        if (moments > (end - at) / (2 * TAKEN_WIDE)) return;
        o->at = (TakenRows){rows + used, moments, moments};
        for (size_t i = 0; i < moments; i++, used++) for (int k = 0; k < TAKEN_WIDE; k++, at += 2) rows[used].c[k] = (float)(int16_t)(uint16_t)(FILE_[at] | FILE_[at + 1] << 8) * step[k];
    }
    many = n;
}
size_t taken_all(const Cycle **out) { pthread_once(&once, read_all); *out = all; return many; }
const Cycle *taken_of(const char *style, const char *kind) {
    const Cycle *c;
    size_t n = taken_all(&c);
    for (size_t i = 0; i < n; i++) if (!strcmp(c[i].style, style) && !strcmp(c[i].kind, kind)) return &c[i];
    return NULL;
}

// ---- what a body that stands never stops doing
static TakenRow raw(const SwayOf *s, double t) {
    if (!s->c) return (TakenRow){0};
    double fade = least(0.3 * s->long_, 1.5 * s->slow);
    TakenRow x = taken_between(s->c->at, s->from + t / s->slow / (double)s->c->seconds);
    if (t >= fade) return x;
    TakenRow y = taken_between(s->c->at, s->from + (t + s->long_) / s->slow / (double)s->c->seconds);
    float u = soft01f(clamp01f((float)(t / fade)));
    for (int k = 0; k < TAKEN_WIDE; k++) x.c[k] = y.c[k] + (x.c[k] - y.c[k]) * u;
    return x;
}
SwayOf taken_sway(const char *style, float from, double long_, double slow) {
    SwayOf s = {.c = taken_of(style, "stand"), .from = (double)from, .long_ = long_, .slow = slow};
    if (!s.c) s.c = taken_of("", "stand");
    s.zero = raw(&s, 0.);
    return s;
}
TakenRow taken_sway_at(const SwayOf *s, double t) {
    TakenRow x = raw(s, t >= s->long_ ? 0. : t);
    for (int k = 0; k < TAKEN_WIDE; k++) x.c[k] = withinf(x.c[k] - s->zero.c[k], -7.f, 7.f);
    return x;
}

bool taken_at_pace(Mem *m, const char *style, const char *kind, double pace, Cycle *out) {
    const Cycle *a = taken_of(style, kind);
    if (!a) return false;
    const Cycle *b = taken_of(style, rig_words(m, "%s+", kind));
    *out = *a;
    if (!b) return true;
    float u = clamp01f(((float)pace - a->pace) / (b->pace - a->pace));
#define MIX(what) out->what = a->what + (b->what - a->what) * u
    MIX(pace); MIX(long_); MIX(stand); MIX(apart); MIX(toes); MIX(low); MIX(seconds);
#undef MIX
    size_t n = a->at.n < b->at.n ? a->at.n : b->at.n;
    out->at = (TakenRows){0};
    SIZED(m, out->at, n);
    for (size_t i = 0; i < n; i++) for (int k = 0; k < TAKEN_WIDE; k++) {
        float p = a->at.p[i].c[k], q = b->at.p[i].c[k];
        out->at.p[i].c[k] = p + (remf(q - p + 540.f, 360.f) - 180.f) * u;
    }
    return true;
}

// ---- whom it is owed to
static bool recorded(const Json *d, const char *who) { const Json *r = json_get(d, "recorded"); return r && json_is(r, who); }
void taken_owe(Mem *m, Clip *c, size_t which) {
    const char *who = SPOT(taken_CREDIT, which);
    for (size_t i = 0; i < c->did.n; i++) if (recorded(&c->did.p[i], who)) return;
    JsonPair *said = NULL;
    size_t cap = 0;
    said = mem_grow(m, said, &cap, 1, sizeof *said);
    said[0] = (JsonPair){"recorded", 8, {.kind = JSON_TEXT, .n = strlen(who), .text = who}};
    ADDED(m, c->did, (Json){.kind = JSON_OBJECT, .n = 1, .pairs = said});
}
Words taken_owed(Mem *m, const Figure *f) {
    Words o = {0};
    for (int w = 0; w < 2; w++) {
        bool any = false;
        for (size_t i = 0; i < f->clips.n; i++) for (size_t k = 0; k < f->clips.p[i].did.n; k++) any |= recorded(&f->clips.p[i].did.p[k], taken_CREDIT[w]);
        if (any) PUSH(m, o, taken_CREDIT[w]);
    }
    return o;
}
