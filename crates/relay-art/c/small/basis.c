// Blocks made of a few ends and a few patterns, told in few bits (BasisLZ, as KTX 2.0 and the Khronos Data Format Specification have it), and read again.
// Where a block has the ends of the one to its left, above or across it, two bits say so; else how far on in the list its own lie. A pattern is told by its number, or by
// where it stands among those had lately.
#include "small/in.h"

enum { LATE = 64, RUN_LEAST = 3, RUNS = 64, SAME_AS_LAST = 256, SAME_LEAST = 3 };
static const uint8_t ORDER[21] = {17, 18, 19, 20, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15, 16};
static const uint8_t MOST_OF[3] = {9, 21, 31};
HOT int band(int five) { return five > MOST_OF[0] ? five > MOST_OF[1] ? 2 : 1 : 0; }

// ---- written
/// A number in pieces of `by` bits, each with one more that says whether there is another.
static void put_long(SlimOut *o, uint32_t x, unsigned by) { do { const uint32_t p = x & ((1u << by) - 1); x >>= by; slim_put(o, p | (x ? 1u << by : 0), by + 1); } while (x); }
static void put_code(Mem *m, SlimOut *o, const SlimCode *c) {
    size_t n = c->len.n;
    while (n && !c->len.p[n - 1]) n--;
    slim_put(o, (uint32_t)n, 14);
    if (!n) return;
    typedef struct { uint8_t what, more; } Said;
    LIST(Said, Saids);
    Saids l = {0};
    for (size_t i = 0; i < n;) {
        size_t run = 1;
        while (i + run < n && c->len.p[i + run] == c->len.p[i]) run++;
        i += run;
        const uint8_t x = c->len.p[i - 1];
        if (x) { PUSH(m, l, ((Said){x, 0})); run--; }
        while (run) {
            const size_t some = x ? run >= 7 ? run < 134 ? run : 134 : run >= 3 ? run : 0 : run >= 11 ? run < 138 ? run : 138 : run >= 3 ? run : 0;
            if (!some) { PUSH(m, l, ((Said){x, 0})); run--; continue; }
            if (x) PUSH(m, l, ((Said){some >= 7 ? 20 : 19, (uint8_t)(some - (some >= 7 ? 7 : 3))})); else PUSH(m, l, ((Said){some >= 11 ? 18 : 17, (uint8_t)(some - (some >= 11 ? 11 : 3))}));
            run -= some;
        }
    }
    Ids often = {0};
    SlimCode by;
    SIZED(m, often, 21);
    FILL(often, 0);
    for (size_t i = 0; i < l.n; i++) AT(often, l.p[i].what)++;
    slim_code(m, often, 7, &by);
    int most_ = 21;
    while (most_ > 1 && !by.len.p[ORDER[most_ - 1]]) most_--;
    slim_put(o, (uint32_t)most_, 5);
    for (int i = 0; i < most_; i++) slim_put(o, by.len.p[ORDER[i]], 3);
    for (size_t i = 0; i < l.n; i++) { slim_say(o, &by, l.p[i].what); if (l.p[i].what > 16) slim_put(o, l.p[i].more, (unsigned[]){3, 7, 2, 7}[l.p[i].what - 17]); }
}
static SlimCode code_of(Mem *m, Ids often) { SlimCode c; slim_code(m, often, 16, &c); return c; }
static Ids none_of(Mem *m, size_t n) { Ids l = {0}; SIZED(m, l, n); FILL(l, 0); return l; }

static void put_ends(Mem *m, SlimEndss l, Bytes *out) {
    Ids often[3], far = none_of(m, 8);
    for (int k = 0; k < 3; k++) often[k] = none_of(m, 32);
    bool grey = true;
    for (size_t i = 0; i < l.n; i++) grey &= l.p[i].c[0] == l.p[i].c[1] && l.p[i].c[1] == l.p[i].c[2];
    SlimCode by[3], t = {0};
    SlimOut o = {.m = m};
    for (int pass = 0; pass < 2; pass++) {
        int was[3] = {16, 16, 16}, last = 0;
        if (pass) {
            for (int k = 0; k < 3; k++) { by[k] = code_of(m, often[k]); put_code(m, &o, &by[k]); }
            t = code_of(m, far);
            put_code(m, &o, &t);
            slim_put(&o, grey, 1);
        }
        for (size_t i = 0; i < l.n; i++) {
            const size_t d = (size_t)((l.p[i].t - last) & 7);
            if (pass) slim_say(&o, &t, d); else far.p[d]++;
            last = l.p[i].t;
            for (int k = 0; k < (grey ? 1 : 3); k++) {
                const size_t s = (size_t)((l.p[i].c[k] - was[k]) & 31);
                const int b = band(was[k]);
                if (pass) slim_say(&o, &by[b], s); else often[b].p[s]++;
                was[k] = l.p[i].c[k];
            }
        }
    }
    slim_end(&o);
    *out = o.to;
}
static void put_shapes(Mem *m, Ids l, Bytes *out) {
    Ids often = none_of(m, 256);
    for (size_t i = 1; i < l.n; i++) for (int k = 0; k < 4; k++) often.p[(l.p[i] ^ l.p[i - 1]) >> 8 * k & 255]++;
    const SlimCode by = code_of(m, often);
    SlimOut o = {.m = m}, whole_ = {.m = m};
    slim_put(&o, 0, 3);
    slim_put(&whole_, 4, 3);
    put_code(m, &o, &by);
    for (size_t i = 0; i < l.n; i++) for (int k = 0; k < 4; k++) {
        slim_put(&whole_, l.p[i] >> 8 * k & 255, 8);
        if (!i) slim_put(&o, l.p[i] >> 8 * k & 255, 8); else slim_say(&o, &by, (l.p[i] ^ l.p[i - 1]) >> 8 * k & 255);
    }
    slim_end(&o);
    slim_end(&whole_);
    *out = o.to.n < whole_.to.n ? o.to : whole_.to;
}

/// What a slice says, one thing after another: in which code, what, and bits beside it.
typedef enum { IN_PRED, IN_DELTA, IN_SHAPE, IN_RUN, CODES_ } In;
typedef struct { uint32_t what, more; uint8_t in, by; } Say;       // by: pieces of so many bits, 0 for none
LIST(Say, Says);
static uint32_t pred_at(const SlimEtc *of, const SlimSlice *s, size_t x, size_t y) {
    if (x >= s->wide || y >= s->high) return 0;
    const size_t i = s->from + y * s->wide + x;
    const uint32_t e = AT(of->end, i);
    return x && AT(of->end, i - 1) == e ? 0 : y && AT(of->end, i - s->wide) == e ? 1 : x && y && AT(of->end, i - s->wide - 1) == e ? 2 : 3;
}
static uint32_t preds_at(const SlimEtc *of, const SlimSlice *s, size_t x, size_t y) { return pred_at(of, s, x, y) | pred_at(of, s, x + 1, y) << 2 | pred_at(of, s, x, y + 1) << 4 | pred_at(of, s, x + 1, y + 1) << 6; }
static void said(Mem *m, const SlimEtc *of, const SlimSlice *s, Says *out) {
    const uint32_t shapes = (uint32_t)of->shapes.n;
    uint32_t late[LATE] = {0}, last_end = 0, last_pred = 0;
    size_t at = LATE / 2, same = 0, run = 0;
    for (size_t y = 0; y < s->high; y++) for (size_t x = 0; x < s->wide; x++) {
        const size_t i = s->from + y * s->wide + x;
        const uint32_t pred = pred_at(of, s, x, y), end = AT(of->end, i), shape = AT(of->shape, i);
        if (!(x & 1) && !(y & 1)) {
            if (same) same--;
            else {
                // How many of the next pairs of rows' fours say what the last did.
                const uint32_t p = preds_at(of, s, x, y);
                size_t n = 0;
                for (size_t v = y, u = x; v < s->high && preds_at(of, s, u, v) == last_pred; n++) if ((u += 2) >= s->wide) { u = 0; v += 2; }
                if (n >= SAME_LEAST) { PUSH(m, *out, ((Say){SAME_AS_LAST, (uint32_t)n - SAME_LEAST, IN_PRED, 4})); same = n - 1; } else { PUSH(m, *out, ((Say){p, 0, IN_PRED, 0})); last_pred = p; }
            }
        }
        if (pred == 3) PUSH(m, *out, ((Say){(uint32_t)((end + of->ends.n - last_end) % of->ends.n), 0, IN_DELTA, 0}));
        last_end = end;
        if (run) { run--; continue; }
        int k = 0;
        while (k < LATE && late[k] != shape) k++;
        if (!k) {
            // The first of those had lately, how often in a row.
            size_t n = 0;
            while (i + n < s->from + s->wide * s->high && AT(of->shape, i + n) == shape) n++;
            if (n >= RUN_LEAST) {
                PUSH(m, *out, ((Say){shapes + LATE, 0, IN_SHAPE, 0}));
                const bool long_ = n - RUN_LEAST >= RUNS - 1;
                PUSH(m, *out, ((Say){long_ ? RUNS - 1 : (uint32_t)(n - RUN_LEAST), long_ ? (uint32_t)(n - RUN_LEAST) : 0, IN_RUN, long_ ? 7 : 0}));
                run = n - 1;
                continue;
            }
        }
        PUSH(m, *out, ((Say){k < LATE ? shapes + (uint32_t)k : shape, 0, IN_SHAPE, 0}));
        if (k == LATE) { late[at++] = shape; if (at == LATE) at = LATE / 2; }
        else if (k) { const uint32_t t = late[k / 2]; late[k / 2] = late[k]; late[k] = t; }
    }
}
void slim_basis(Mem *m, const SlimEtc *of, SlimSlices slices, Bytes *ends, Bytes *shapes, Bytes *tables, Bytes *told, size_t *each) {
    put_ends(m, of->ends, ends);
    put_shapes(m, of->shapes, shapes);
    Ids often[CODES_] = {none_of(m, 257), none_of(m, of->ends.n), none_of(m, of->shapes.n + LATE + 1), none_of(m, RUNS)};
    LIST(Says, Saidss);
    Saidss all = {0};
    for (size_t s = 0; s < slices.n; s++) {
        Says l = {0};
        said(m, of, &slices.p[s], &l);
        for (size_t i = 0; i < l.n; i++) AT(often[l.p[i].in], l.p[i].what)++;
        PUSH(m, all, l);
    }
    SlimCode by[CODES_];
    SlimOut o = {.m = m};
    for (int k = 0; k < CODES_; k++) { by[k] = code_of(m, often[k]); put_code(m, &o, &by[k]); }
    slim_put(&o, LATE, 13);
    slim_end(&o);
    *tables = o.to;
    for (size_t s = 0; s < all.n; s++) {
        SlimOut b = {.m = m};
        for (size_t i = 0; i < all.p[s].n; i++) { const Say *x = &all.p[s].p[i]; slim_say(&b, &by[x->in], x->what); if (x->by) put_long(&b, x->more, x->by); }
        slim_end(&b);
        bytes_put(m, told, b.to.p, b.to.n);
        each[s] = b.to.n;
    }
}

// ---- read
static uint32_t get_long(SlimIn *i, unsigned by) {
    uint32_t x = 0;
    for (unsigned at = 0; at < 32; at += by) { const uint32_t s = slim_get(i, by + 1); x |= (s & ((1u << by) - 1)) << at; if (!(s >> by)) return x; }
    i->bad = true;
    return x;
}
static bool get_code(Mem *m, SlimIn *i, SlimHear *out) {
    *out = (SlimHear){0};
    const uint32_t n = slim_get(i, 14);
    if (!n) return !i->bad;
    const uint32_t many = slim_get(i, 5);
    if (!many || many > 21) return false;
    SlimCode by = {0}, c = {0};
    SlimHear h;
    SIZED(m, by.len, 21);
    FILL(by.len, 0);
    for (uint32_t k = 0; k < many; k++) by.len.p[ORDER[k]] = (uint8_t)slim_get(i, 3);
    if (!slim_ears(m, &by, &h)) return false;
    while (c.len.n < n) {
        const uint32_t x = slim_hear(i, &h);
        if (i->bad) return false;
        if (x <= 16) { PUSH(m, c.len, (uint8_t)x); continue; }
        uint32_t run = x == 17 ? slim_get(i, 3) + 3 : x == 18 ? slim_get(i, 7) + 11 : x == 19 ? slim_get(i, 2) + 3 : slim_get(i, 7) + 7;
        const uint8_t v = x < 19 ? 0 : c.len.n ? c.len.p[c.len.n - 1] : 0;
        if ((x >= 19 && !v) || run > n - c.len.n) return false;
        while (run--) PUSH(m, c.len, v);
    }
    return !i->bad && slim_ears(m, &c, out);
}
#define BAD "its blocks are packed in a way that is not known"
const char *slim_basis_begin(Mem *m, const uint8_t *ends, size_t n_ends, size_t many, const uint8_t *shapes, size_t n_shapes, size_t many_shapes, const uint8_t *tables, size_t n_tables, SlimHeard *out) {
    *out = (SlimHeard){0};
    if (!many || !many_shapes) return BAD;
    SlimIn i = slim_from(ends, n_ends);
    SlimHear c[3], t, by;
    for (int k = 0; k < 3; k++) if (!get_code(m, &i, &c[k])) return BAD;
    if (!get_code(m, &i, &t)) return BAD;
    const bool grey = slim_get(&i, 1);
    int was[3] = {16, 16, 16}, last = 0;
    for (size_t e = 0; e < many && !i.bad; e++) {
        SlimEnds x;
        x.t = (uint8_t)(last = (int)((slim_hear(&i, &t) + (uint32_t)last) & 7));
        for (int k = 0; k < (grey ? 1 : 3); k++) x.c[k] = (uint8_t)(was[k] = (int)((slim_hear(&i, &c[band(was[k])]) + (uint32_t)was[k]) & 31));
        if (grey) x.c[1] = x.c[2] = x.c[0];
        PUSH(m, out->ends, x);
    }
    if (i.bad) return BAD;
    i = slim_from(shapes, n_shapes);
    const uint32_t how = slim_get(&i, 3);
    if (how & 3) return BAD;
    if (!how && !get_code(m, &i, &by)) return BAD;
    uint32_t is = 0;
    for (size_t s = 0; s < many_shapes && !i.bad; s++) {
        uint32_t x = 0;
        for (int k = 0; k < 4; k++) x |= (how || !s ? slim_get(&i, 8) : slim_hear(&i, &by) & 255) << 8 * k;
        is = how || !s ? x : is ^ x;
        PUSH(m, out->shapes, is);
    }
    if (i.bad) return BAD;
    i = slim_from(tables, n_tables);
    if (!get_code(m, &i, &out->pred) || !get_code(m, &i, &out->delta) || !get_code(m, &i, &out->shape) || !get_code(m, &i, &out->run)) return BAD;
    out->late = slim_get(&i, 13);
    return i.bad || !out->late ? BAD : NULL;
}
const char *slim_basis_slice(Mem *m, const SlimHeard *by, const uint8_t *p, size_t n, size_t wide, size_t high, Ids *end, Ids *shape) {
    SlimIn i = slim_from(p, n);
    Ids late = none_of(m, by->late);
    Flags below = {0};
    SIZED(m, below, wide);
    SIZED(m, *end, wide * high);
    SIZED(m, *shape, wide * high);
    const uint32_t shapes = (uint32_t)by->shapes.n;
    size_t at = by->late / 2, same = 0, run = 0;
    uint32_t last_pred = 0, last = 0, preds = 0;
    for (size_t y = 0; y < high; y++) for (size_t x = 0; x < wide; x++) {
        const size_t k = y * wide + x;
        if (!(x & 1)) {
            if (y & 1) preds = AT(below, x);
            else {
                if (same) { same--; preds = last_pred; }
                else if ((preds = slim_hear(&i, &by->pred)) == SAME_AS_LAST) { same = (size_t)get_long(&i, 4) + SAME_LEAST - 1; preds = last_pred; }
                else last_pred = preds;
                AT(below, x) = (uint8_t)(preds >> 4);
            }
        }
        const uint32_t pred = preds & 3;
        preds >>= 2;
        if ((!x && !(pred & 1)) || (!y && (pred == 1 || pred == 2))) return BAD;
        uint32_t e = pred == 0 ? last : pred == 1 ? end->p[k - wide] : pred == 2 ? end->p[k - wide - 1] : last + slim_hear(&i, &by->delta);
        if (e >= by->ends.n) e -= (uint32_t)by->ends.n;
        uint32_t s = shapes;
        if (run) run--;
        else if ((s = slim_hear(&i, &by->shape)) == shapes + by->late) {
            const uint32_t r = slim_hear(&i, &by->run);
            run = (r == RUNS - 1 ? (size_t)get_long(&i, 7) : r) + RUN_LEAST - 1;
            s = shapes;
        }
        if (s >= shapes) {
            const size_t q = s - shapes;
            if (q >= by->late) return BAD;
            s = late.p[q];
            if (q) { const uint32_t t = late.p[q / 2]; late.p[q / 2] = s; late.p[q] = t; }
        } else { AT(late, at) = s; if (++at == by->late) at = by->late / 2; }
        if (i.bad || e >= by->ends.n || s >= shapes) return BAD;
        end->p[k] = last = e;
        shape->p[k] = s;
    }
    return NULL;
}
