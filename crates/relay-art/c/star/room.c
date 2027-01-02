// Room for a run, and how a mistake is told.
#include <time.h>
#include "star/in.h"

void *star_in_room(Star *s, size_t bytes) {
    if (bytes > SIZE_MAX / 4) give_up("a recipe's room was not asked for by afford");
    bytes = (bytes + 15) & ~(size_t)15;
    s->used += bytes;
    if (bytes > s->left) {
        // A big one has a block of its own, so that what is left of the last one is not lost.
        size_t cap = 0, want = bytes > 1 << 16 ? bytes : (size_t)1 << 18;
        char *p = mem_grow(s->mem, NULL, &cap, want, 1);
        if (want == bytes) return p;
        s->room = p; s->left = want;
    }
    void *p = s->room;
    s->room += bytes; s->left -= bytes;
    return p;
}
bool star_in_afford(Star *s, size_t n, size_t size) {
    if (s->failed) return false;
    if (n <= s->rules.bytes / size && s->used <= s->rules.bytes && n * size <= s->rules.bytes - s->used) return true;
    star_fail(s, "the recipe wants more than %i MB; a list or text is too long, or never stops growing", (int64_t)(s->rules.bytes >> 20));
    return false;
}
bool star_afford(Star *s, size_t n, size_t size) { return star_in_afford(s, n, size); }
void *star_room(Star *s, size_t bytes) { return star_in_room(s, bytes); }

static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (double)t.tv_sec + (double)t.tv_nsec * 1e-9; }
bool star_in_tock(Star *s, size_t work) {
    if (__builtin_expect(s->used > s->rules.bytes, 0)) { s->spent = true; return star_in_afford(s, 1, 1); }
    size_t was = s->work;
    s->work += work;
    if (__builtin_expect(was >> 12 == s->work >> 12, 1)) return true;
    if (s->rules.seconds > 0. && s->until == 0.) s->until = now() + s->rules.seconds;
    if (s->rules.seconds > 0. && now() > s->until) {
        s->spent = true;
        star_fail(s, "the recipe ran for over %g s without finishing; a loop is too long or never ends (RELAY_ART_EVAL_SECS raises the limit)", s->rules.seconds);
        return false;
    }
    return true;
}
bool too_low(Star *s) {
    star_fail(s, "Too many recursion levels");
    return true;
}

void star_in_put(Buf *b, const char *p, size_t n) {
    if (n > b->cap - b->n) {
        size_t want = b->cap * 2 > b->n + n ? b->cap * 2 : b->n + n + 32;
        // Past the limit nothing more is written: the mistake is told, and is what counts.
        if (want > 1 << 16 && !star_in_afford(b->s, want, 1)) return;
        char *q = star_in_room(b->s, want);
        if (b->p) memcpy(q, b->p, b->n);
        b->p = q; b->cap = want;
    }
    if (!n || !b->p) return;
    memcpy(b->p + b->n, p, n);
    b->n += n;
}
void put_s(Buf *b, const char *z) { star_in_put(b, z, strlen(z)); }
void put_c(Buf *b, char c) { if (b->n < b->cap) b->p[b->n++] = c; else star_in_put(b, &c, 1); }
void put_letter(Buf *b, uint32_t c) {
    char o[4]; size_t n;
    if (c < 0x80) { o[0] = (char)c; n = 1; }
    else if (c < 0x800) { o[0] = (char)(0xC0 | c >> 6); o[1] = (char)(0x80 | (c & 63)); n = 2; }
    else if (c < 0x10000) { o[0] = (char)(0xE0 | c >> 12); o[1] = (char)(0x80 | (c >> 6 & 63)); o[2] = (char)(0x80 | (c & 63)); n = 3; }
    else { o[0] = (char)(0xF0 | (c >> 18 & 7)); o[1] = (char)(0x80 | (c >> 12 & 63)); o[2] = (char)(0x80 | (c >> 6 & 63)); o[3] = (char)(0x80 | (c & 63)); n = 4; }
    star_in_put(b, o, n);
}
Text buf_text(const Buf *b) { return (Text){b->p ? b->p : "", b->n}; }

void put_how(Buf *b, const char *how, va_list with) {
    for (const char *p = how; *p; p++) {
        const char *next = strchr(p, '%');
        if (!next) { put_s(b, p); return; }
        star_in_put(b, p, (size_t)(next - p));
        p = next + 1;
        switch (*p) {
            case 's': put_s(b, va_arg(with, const char *)); break;
            case 't': { Text t = va_arg(with, Text); star_in_put(b, t.p, t.n); break; }
            case 'q': put_debug(b, va_arg(with, Text)); break;
            case 'v': put_val(b, va_arg(with, Val)); break;
            case 'y': put_s(b, star_type(va_arg(with, Val))); break;
            case 'i': put_int(b, star_int(va_arg(with, int64_t)), 10, false); break;
            case 'g': put_short(b, va_arg(with, double)); break;
            case 'e': {
                // Its type and what it prints as, a long one with its middle left out.
                Val v = va_arg(with, Val);
                Buf r = {.s = b->s};
                put_val(&r, v);
                put_s(b, star_type(v)); put_s(b, " (repr: ");
                size_t chars = 0;
                for (size_t i = 0; i < r.n; i++) chars += (r.p[i] & 0xC0) != 0x80;
                if (chars > 60) {
                    size_t head = 34, tail = r.n - 17;
                    while (head < r.n && (r.p[head] & 0xC0) == 0x80) head++;
                    while (tail < r.n && (r.p[tail] & 0xC0) == 0x80) tail++;
                    star_in_put(b, r.p, head); put_s(b, "<<...>>"); star_in_put(b, r.p + tail, r.n - tail);
                } else star_in_put(b, r.p, r.n);
                put_c(b, ')');
                break;
            }
            case '%': put_c(b, '%'); break;
            default: give_up("a word of star_fail that is none");
        }
    }
}
/// What is said of a mistake. One that repeats a list of millions leaves its middle out: it is quoted several times over on its way out, and 30 MB
/// of it took 4.6 GB.
static Text why_of(const Buf *b) {
    enum { MOST = 1 << 14, TAIL = 1 << 12 };
    if (b->n <= MOST) return buf_text(b);
    static const char GAP[] = "<<...>>";
    size_t head = MOST - TAIL, tail = b->n - TAIL;
    while ((b->p[head] & 0xC0) == 0x80) head--;
    while (tail < b->n && (b->p[tail] & 0xC0) == 0x80) tail++;
    memcpy(b->p + head, GAP, sizeof GAP - 1);
    memmove(b->p + head + sizeof GAP - 1, b->p + tail, b->n - tail);
    return (Text){b->p, head + sizeof GAP - 1 + b->n - tail};
}
bool star_failed(const Star *s) { return s->failed; }
void star_forgive(Star *s) { s->failed = false; s->wrong = (StarWrong){0}; }
Val star_fail(Star *s, const char *how, ...) {
    if (s->failed) return WRONG;                 // the first mistake is the one that counts
    Buf b = {.s = s};
    size_t used = s->used;
    va_list with;
    va_start(with, how);
    s->failed = false;
    put_how(&b, how, with);
    va_end(with);
    if (s->used < used) s->used = used;
    if (s->failed && !b.n) return WRONG;         // a text too long to be told: that there is no room for it was told in its place
    s->failed = true;
    s->wrong = (StarWrong){.wrong = true, .why = why_of(&b)};
    return WRONG;
}
Val star_fail_in(Star *s, const char *how, ...) {
    if (!s->failed) return WRONG;
    StarWrong was = s->wrong;
    Buf b = {.s = s};
    va_list with;
    va_start(with, how);
    put_how(&b, how, with);
    va_end(with);
    star_in_put(&b, was.why.p, was.why.n);
    s->wrong.why = why_of(&b);
    s->wrong.at = false;                         // it is told where the call is, not in what was called
    return WRONG;
}
void tell_at(Star *s, uint32_t from, uint32_t to) {
    if (!s->wrong.wrong || s->wrong.at) return;
    s->wrong.at = true; s->wrong.from = from; s->wrong.to = to;
}
Val fail_at(Star *s, uint32_t from, uint32_t to, const char *how, ...) {
    if (s->failed) return WRONG;
    Buf b = {.s = s};
    va_list with;
    va_start(with, how);
    put_how(&b, how, with);
    va_end(with);
    if (s->failed && !b.n) { tell_at(s, from, to); return WRONG; }
    s->failed = true;
    s->wrong = (StarWrong){.wrong = true, .at = true, .from = from, .to = to, .why = why_of(&b)};
    return WRONG;
}
