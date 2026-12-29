// Bytes packed as Zstandard has it (RFC 8878), and unpacked: UASTC blocks in a .ktx2 are packed so, and it is the one packing glTF allows for them.
// Written: what came before is named by how far back it lies; what is new has codes by how often each byte comes; both as the format's own coder wants them.
#include "small/in.h"

enum { LL_MOST = 35, ML_MOST = 52, OF_MOST = 31, BLOCK_MOST = 128 << 10, HUF_BITS = 11 };
static const uint32_t MAGIC = 0xfd2fb528;
static const uint32_t LL_BASE[36] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 18, 20, 22, 24, 28, 32, 40, 48, 64, 128, 256, 512, 1024, 2048, 4096, 8192, 16384, 32768, 65536};
static const uint8_t LL_MORE[36] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 3, 3, 4, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
static const uint32_t ML_BASE[53] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 37, 39, 41, 43, 47, 51, 59, 67, 83, 99, 131, 259, 515, 1027, 2051, 4099, 8195, 16387, 32771, 65539};
static const uint8_t ML_MORE[53] = {[32] = 1, 1, 1, 1, 2, 2, 3, 3, 4, 4, 5, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
static const int16_t LL_USUAL[36] = {4, 3, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 1, 1, 1, 2, 2, 2, 2, 2, 2, 2, 2, 2, 3, 2, 1, 1, 1, 1, 1, -1, -1, -1, -1};
static const int16_t ML_USUAL[53] = {1, 4, 3, 2, 2, 2, 2, 2, 2, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, -1, -1, -1, -1, -1, -1, -1};
static const int16_t OF_USUAL[29] = {1, 1, 1, 1, 1, 1, 2, 2, 2, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, -1, -1, -1, -1, -1};
HOT unsigned top_bit(uint32_t x) { return 31u - (unsigned)__builtin_clz(x); }

// ---- the coder of states: each symbol has as many states as it is often, and going from one to the next tells it
typedef struct { uint8_t what, bits; uint16_t base; } State;
typedef struct { State at[512]; unsigned log; } States;
/// `often`: how many of the 2^log states each has; -1: one, told with all bits.
static bool states_of(const int16_t *often, unsigned n, unsigned log, States *out) {
    const unsigned size = 1u << log, step = (size >> 1) + (size >> 3) + 3;
    unsigned high = size, at = 0, sum = 0;
    uint16_t next[256] = {0};
    out->log = log;
    for (unsigned s = 0; s < n; s++) sum += often[s] < 0 ? 1u : (unsigned)often[s];
    if (sum != size) return false;
    for (unsigned s = 0; s < n; s++) if (often[s] < 0) { out->at[--high].what = (uint8_t)s; next[s] = 1; } else next[s] = (uint16_t)often[s];
    for (unsigned s = 0; s < n; s++) for (int i = 0; i < often[s]; i++) { out->at[at].what = (uint8_t)s; do at = (at + step) & (size - 1); while (at >= high); }
    for (unsigned i = 0; i < size; i++) {
        const unsigned x = next[out->at[i].what]++;
        out->at[i].bits = (uint8_t)(log - top_bit(x));
        out->at[i].base = (uint16_t)((x << out->at[i].bits) - size);
    }
    return true;
}

// ---- unpacked. Its bits are read from the end backwards.
typedef struct { const uint8_t *p; int64_t at; } Back;             // at: how many bits are left before; below 0: more were taken than there are
static bool back_from(const uint8_t *p, size_t n, Back *b) { if (!n || !p[n - 1]) return false; *b = (Back){p, (int64_t)n * 8 - 8 + (int64_t)top_bit(p[n - 1])}; return true; }
static uint32_t back(Back *b, unsigned n) {
    uint32_t x = 0;
    b->at -= n;
    // Bits before the first are zeroes.
    for (unsigned k = 0; k < n;) {
        const int64_t i = b->at + (int64_t)k;
        if (i < 0) { k++; continue; }
        const unsigned off = (unsigned)(i & 7), some = 8 - off < n - k ? 8 - off : n - k;
        x |= ((uint32_t)b->p[i >> 3] >> off & ((1u << some) - 1)) << k;
        k += some;
    }
    return x;
}
/// How often each symbol comes, as written before a coder's bits. How many bytes that took; 0: it is spoilt.
static size_t read_often(const uint8_t *p, size_t n, unsigned log_most, unsigned most, int16_t *often, unsigned *many, unsigned *log) {
    SlimIn i = slim_from(p, n);
    *log = slim_get(&i, 4) + 5;
    if (*log > log_most) return 0;
    int left = (1 << *log) + 1;
    unsigned s = 0;
    while (left > 1 && s <= most) {
        const unsigned bits = top_bit((uint32_t)left) + 1, less = (1u << bits) - 1 - (unsigned)left;
        slim_fill(&i, bits);
        uint32_t x = (uint32_t)(i.hold & ((1u << bits) - 1));
        const uint32_t low = x & ((1u << (bits - 1)) - 1);
        if (low < less) { x = low; slim_drop(&i, bits - 1); } else { if (x >= 1u << (bits - 1)) x -= less; slim_drop(&i, bits); }
        const int o = (int)x - 1;
        often[s++] = (int16_t)o;
        left -= o < 0 ? 1 : o;
        if (o == 0) for (uint32_t r = 3; r == 3;) { r = slim_get(&i, 2); for (uint32_t k = 0; k < r && s <= most; k++) often[s++] = 0; if (i.bad) return 0; }
        if (i.bad) return 0;
    }
    if (left != 1 || i.bad) return 0;
    *many = s;
    return (size_t)(i.p - p) - i.have / 8;
}
typedef struct { uint8_t what, bits; } Huf;
typedef struct {
    Mem *m;
    Huf huf[1 << HUF_BITS]; unsigned huf_bits;
    States ll, of, ml; bool has[3];
    uint32_t late[3];
    Bytes lits;
} Open;
static size_t read_huf(Open *o, const uint8_t *p, size_t n) {
    uint8_t w[256] = {0};
    unsigned many = 0;
    if (!n) return 0;
    size_t took = 1;
    if (p[0] >= 128) {
        many = p[0] - 127u;
        took += (many + 1) / 2;
        if (took > n) return 0;
        for (unsigned i = 0; i < many; i++) w[i] = i & 1 ? p[1 + i / 2] & 15 : p[1 + i / 2] >> 4;
    } else {
        int16_t often[16] = {0};
        unsigned ns, log;
        States st;
        Back b;
        took += p[0];
        if (took > n) return 0;
        const size_t head = read_often(p + 1, p[0], 6, 12, often, &ns, &log);
        if (!head || head >= p[0] || !states_of(often, ns, log, &st) || !back_from(p + 1 + head, p[0] - head, &b)) return 0;
        unsigned s[2];
        s[0] = back(&b, log);
        s[1] = back(&b, log);
        if (b.at < 0) return 0;
        for (int k = 0;; k ^= 1) {
            if (many >= 254) return 0;
            const State x = st.at[s[k]];
            w[many++] = x.what;
            s[k] = x.base + back(&b, x.bits);
            if (b.at < 0) { w[many++] = st.at[s[k ^ 1]].what; break; }
        }
    }
    uint32_t sum = 0;
    for (unsigned i = 0; i < many; i++) { if (w[i] > HUF_BITS) return 0; sum += w[i] ? 1u << (w[i] - 1) : 0; }
    if (!sum) return 0;
    const unsigned bits = top_bit(sum) + 1;
    const uint32_t left = (1u << bits) - sum;
    if (bits > HUF_BITS || left & (left - 1)) return 0;
    w[many++] = (uint8_t)(top_bit(left) + 1);
    o->huf_bits = bits;
    size_t at = 0;
    for (unsigned x = 1; x <= bits; x++) for (unsigned s = 0; s < many; s++) if (w[s] == x) for (uint32_t k = 0; k < 1u << (x - 1); k++) SPOT(o->huf, at++) = (Huf){(uint8_t)s, (uint8_t)(bits + 1 - x)};
    return took;
}
static bool read_lits(Open *o, const uint8_t *p, size_t n, size_t many) {
    Back b;
    if (!back_from(p, n, &b)) return false;
    for (size_t i = 0; i < many; i++) {
        Back ahead = b;
        const Huf h = SPOT(o->huf, back(&ahead, o->huf_bits));
        b.at -= h.bits;
        if (b.at < 0) return false;
        PUSH(o->m, o->lits, h.what);
    }
    return b.at == 0;
}
static const char SPOILT[] = "its bytes are packed in a way that cannot be read (Zstandard)";
/// One of the three coders of a block. How many bytes it took, SIZE_MAX if it is spoilt.
static size_t read_coder(unsigned how, const uint8_t *p, size_t n, const int16_t *usual, unsigned usual_n, unsigned usual_log, unsigned log_most, unsigned most, States *st, bool *has) {
    int16_t often[64] = {0};
    unsigned ns, log;
    if (how == 3) return *has ? 0 : SIZE_MAX;
    *has = true;
    if (how == 0) return states_of(usual, usual_n, usual_log, st) ? 0 : SIZE_MAX;
    if (how == 1) { if (!n || p[0] > most) return SIZE_MAX; st->log = 0; st->at[0] = (State){p[0], 0, 0}; return 1; }
    const size_t took = read_often(p, n, log_most, most, often, &ns, &log);
    return took && ns <= most + 1 && states_of(often, ns, log, st) ? took : SIZE_MAX;
}
static bool read_block(Open *o, const uint8_t *p, size_t n, size_t begin, size_t most, Bytes *out) {
    if (!n) return false;
    const unsigned kind = p[0] & 3, form = p[0] >> 2 & 3;
    size_t many, packed = 0, head;
    o->lits.n = 0;
    if (kind < 2) {
        head = form == 1 ? 2 : form == 3 ? 3 : 1;
        if (n < head) return false;
        many = form == 1 ? (size_t)(p[0] >> 4 | p[1] << 4) : form == 3 ? (size_t)(p[0] >> 4 | p[1] << 4 | p[2] << 12) : p[0] >> 3;
        packed = kind ? 1 : many;
        if (many > BLOCK_MOST || packed > n - head) return false;
        if (!many) o->lits.n = 0;
        else if (kind) memset(bytes_more(o->m, &o->lits, many), p[head], many);
        else bytes_put(o->m, &o->lits, p + head, many);
    } else {
        head = form < 2 ? 3 : form == 2 ? 4 : 5;
        if (n < head) return false;
        uint64_t x = 0;
        for (size_t i = 0; i < head; i++) x |= (uint64_t)p[i] << 8 * i;
        const unsigned bits = form < 2 ? 10 : form == 2 ? 14 : 18;
        many = (size_t)(x >> 4 & ((1u << bits) - 1));
        packed = (size_t)(x >> (4 + bits) & ((1u << bits) - 1));
        if (many > BLOCK_MOST || packed > n - head) return false;
        const uint8_t *q = p + head;
        size_t left = packed;
        if (kind == 2) { const size_t t = read_huf(o, q, left); if (!t) return false; q += t; left -= t; } else if (!o->huf_bits) return false;
        if (!form) { if (!read_lits(o, q, left, many)) return false; }
        else {
            if (left < 6) return false;
            const size_t a = (size_t)(q[0] | q[1] << 8), b = (size_t)(q[2] | q[3] << 8), c = (size_t)(q[4] | q[5] << 8), each = (many + 3) / 4;
            if (a + b + c > left - 6 || each * 3 > many) return false;
            if (!read_lits(o, q + 6, a, each) || !read_lits(o, q + 6 + a, b, each) || !read_lits(o, q + 6 + a + b, c, each) || !read_lits(o, q + 6 + a + b + c, left - 6 - a - b - c, many - 3 * each)) return false;
        }
    }
    p += head + packed;
    n -= head + packed;
    if (!n) return false;
    size_t seqs = p[0], used = 1, lit = 0;
    if (seqs >= 128) {
        if (n < (seqs == 255 ? 3 : 2)) return false;
        if (seqs == 255) { seqs = (size_t)(p[1] | p[2] << 8) + 0x7f00; used = 3; } else { seqs = (seqs - 128) << 8 | p[1]; used = 2; }
    }
    if (seqs) {
        if (n <= used) return false;
        const uint8_t how = p[used++];
        if (how & 3) return false;
        size_t t = read_coder(how >> 6, p + used, n - used, LL_USUAL, 36, 6, 9, LL_MOST, &o->ll, &o->has[0]);
        if (t == SIZE_MAX) return false;
        used += t;
        t = read_coder(how >> 4 & 3, p + used, n - used, OF_USUAL, 29, 5, 8, OF_MOST, &o->of, &o->has[1]);
        if (t == SIZE_MAX) return false;
        used += t;
        t = read_coder(how >> 2 & 3, p + used, n - used, ML_USUAL, 53, 6, 9, ML_MOST, &o->ml, &o->has[2]);
        if (t == SIZE_MAX) return false;
        used += t;
        Back b;
        if (!back_from(p + used, n - used, &b)) return false;
        unsigned l = back(&b, o->ll.log), f = back(&b, o->of.log), k = back(&b, o->ml.log);
        for (size_t i = 0; i < seqs; i++) {
            const State sl = o->ll.at[l], sf = o->of.at[f], sk = o->ml.at[k];
            const uint32_t far = (1u << sf.what) + back(&b, sf.what), long_ = ML_BASE[sk.what] + back(&b, ML_MORE[sk.what]), some = LL_BASE[sl.what] + back(&b, LL_MORE[sl.what]);
            uint32_t to;
            if (far > 3) { to = far - 3; o->late[2] = o->late[1]; o->late[1] = o->late[0]; o->late[0] = to; }
            else {
                // One of the last three again; where nothing new comes between, the last itself makes no sense, and each means the next.
                const uint32_t which = far - 1 + !some;
                to = which == 3 ? o->late[0] - 1 : o->late[which];
                if (which) { if (which > 1) o->late[2] = o->late[1]; o->late[1] = o->late[0]; o->late[0] = to; }
            }
            if (i + 1 < seqs) { l = sl.base + back(&b, sl.bits); k = sk.base + back(&b, sk.bits); f = sf.base + back(&b, sf.bits); }
            if (b.at < 0 || some > o->lits.n - lit || (size_t)some + long_ > most - out->n) return false;
            bytes_put(o->m, out, o->lits.p + lit, some);
            lit += some;
            if (!to || to > out->n - begin) return false;
            bytes_more(o->m, out, long_);
            uint8_t *d = out->p + out->n - long_;
            for (uint32_t c = 0; c < long_; c++) d[c] = *(d + c - to);
        }
        if (b.at) return false;
    } else if (n != used) return false;
    if (o->lits.n - lit > most - out->n) return false;
    bytes_put(o->m, out, o->lits.p + lit, o->lits.n - lit);
    return true;
}
const char *slim_unsqueeze(Mem *m, const uint8_t *p, size_t n, size_t most, Bytes *out) {
    Open *o = NULL;
    size_t cap = 0;
    while (n) {
        if (n < 8) return SPOILT;
        const uint32_t magic = slim_u32(p);
        if (magic >> 4 == 0x184d2a5) { const uint32_t skip = slim_u32(p + 4); if (skip > n - 8) return SPOILT; p += 8 + skip; n -= 8 + skip; continue; }
        if (magic != MAGIC) return SPOILT;
        const uint8_t h = p[4];
        const bool one = h >> 5 & 1;
        const size_t size = (size_t[]){one ? 1 : 0, 2, 4, 8}[h >> 6], dict = (size_t[]){0, 1, 2, 4}[h & 3], head = 5 + (one ? 0 : 1) + dict + size;
        if (h >> 3 & 1 || n < head) return SPOILT;
        for (size_t i = 0; i < dict; i++) if (p[5 + !one + i]) return SPOILT;
        p += head;
        n -= head;
        if (!o) o = mem_grow(m, NULL, &cap, 1, sizeof *o);
        o->m = m;
        o->huf_bits = 0;
        o->has[0] = o->has[1] = o->has[2] = false;
        o->late[0] = 1; o->late[1] = 4; o->late[2] = 8;
        const size_t begin = out->n;
        for (bool last = false; !last;) {
            if (n < 3) return SPOILT;
            const uint32_t b = (uint32_t)(p[0] | p[1] << 8 | p[2] << 16);
            const size_t long_ = b >> 3;
            const unsigned kind = b >> 1 & 3;
            last = b & 1;
            p += 3;
            n -= 3;
            if (kind == 3 || long_ > BLOCK_MOST || (kind == 1 ? 1 : long_) > n) return SPOILT;
            if (kind < 2 && long_ > most - out->n) return SPOILT;
            if (kind == 0) bytes_put(m, out, p, long_);
            else if (kind == 1) { if (long_) memset(bytes_more(m, out, long_), p[0], long_); }
            else if (!read_block(o, p, long_, begin, most, out)) return SPOILT;
            p += kind == 1 ? 1 : long_;
            n -= kind == 1 ? 1 : long_;
        }
        if (h >> 2 & 1) { if (n < 4) return SPOILT; p += 4; n -= 4; }
    }
    return NULL;
}

// ---- packed
typedef struct { uint32_t some, far, long_; } Seq;                // new bytes, then so many of those `far` back (its number as the format has it)
LIST(Seq, Seqs);
/// For writing: the states of each symbol, in the order their bits count them.
typedef struct { uint16_t state[512], first[64], many[64]; unsigned log; int16_t often[64]; unsigned n; } Teller;
static void teller_of(const int16_t *often, unsigned n, unsigned log, Teller *t) {
    States s;
    if (!states_of(often, n, log, &s)) give_up("a coder whose states do not add up");
    *t = (Teller){.log = log, .n = n};
    unsigned at = 0;
    for (unsigned k = 0; k < n; k++) { SPOT(t->first, k) = (uint16_t)at; at += SPOT(t->many, k) = (uint16_t)(often[k] < 0 ? 1 : often[k]); t->often[k] = often[k]; }
    uint16_t seen[64] = {0};
    for (unsigned i = 0; i < 1u << log; i++) { const unsigned k = s.at[i].what; SPOT(t->state, t->first[k] + SPOT(seen, k)++) = (uint16_t)i; }
}
/// The state from which `what` is told and `*state` comes next; the bits that say so are put out.
static void tell(SlimOut *o, const Teller *t, unsigned what, unsigned *state) {
    const unsigned c = SPOT(t->many, what), v = *state + (1u << t->log);
    unsigned bits = t->log - top_bit(c);
    if (v >> bits < c) bits--;
    slim_put(o, v & ((1u << bits) - 1), bits);
    *state = SPOT(t->state, t->first[what] + (v >> bits) - c);
}
static unsigned tell_last(const Teller *t, unsigned what) { return SPOT(t->state, SPOT(t->first, what)); }
/// So often of 2^log as it is of all, once at least.
static void shared_out(const uint32_t *count, unsigned n, unsigned log, int16_t *often) {
    uint64_t all = 0;
    int left = 1 << log;
    unsigned top = 0;
    for (unsigned k = 0; k < n; k++) all += count[k];
    for (unsigned k = 0; k < n; k++) { const int x = count[k] ? (int)(((uint64_t)count[k] << log) / all) : 0; often[k] = (int16_t)(count[k] && !x ? 1 : x); left -= often[k]; if (count[k] > count[top]) top = k; }
    while (left < 0) { unsigned big = 0; for (unsigned k = 0; k < n; k++) if (often[k] > often[big]) big = k; often[big]--; left++; }
    often[top] = (int16_t)(often[top] + left);
}
static void put_often(SlimOut *o, const int16_t *often, unsigned n, unsigned log) {
    int left = (1 << log) + 1;
    slim_put(o, log - 5, 4);
    for (unsigned s = 0; s < n && left > 1;) {
        const unsigned bits = top_bit((uint32_t)left) + 1, less = (1u << bits) - 1 - (unsigned)left;
        const int c = often[s++];
        unsigned x = (unsigned)(c + 1);
        if (x < less) slim_put(o, x, bits - 1); else { if (x >= 1u << (bits - 1)) x += less; slim_put(o, x, bits); }
        left -= c < 0 ? 1 : c;
        if (!c) { unsigned zeroes = 0; while (s + zeroes < n && !often[s + zeroes]) zeroes++; s += zeroes; for (; zeroes >= 3; zeroes -= 3) slim_put(o, 3, 2); slim_put(o, zeroes, 2); }
    }
    slim_end(o);
}
static void stop(SlimOut *o) { slim_put(o, 1, 1); slim_end(o); }

/// Bytes with codes of up to eleven bits; false where that is no shorter.
static bool put_lits(Mem *m, const Bytes *l, Bytes *out) {
    Ids count = {0};
    SlimCode c;
    unsigned top = 0, bits = 0, kinds = 0;
    SIZED(m, count, 256);
    FILL(count, 0);
    for (size_t i = 0; i < l->n; i++) count.p[l->p[i]]++;
    for (unsigned k = 0; k < 256; k++) if (count.p[k]) { top = k; kinds++; }
    if (kinds < 2 || l->n < 64) return false;
    slim_code(m, count, HUF_BITS, &c);
    for (unsigned k = 0; k <= top; k++) if (c.len.p[k] > bits) bits = c.len.p[k];
    uint32_t of[13] = {0}, code[256] = {0}, at = 0;
    uint8_t w[256] = {0};
    for (unsigned k = 0; k <= top; k++) { w[k] = c.len.p[k] ? (uint8_t)(bits + 1 - c.len.p[k]) : 0; of[w[k]]++; }
    for (unsigned x = 1; x <= bits; x++) for (unsigned k = 0; k <= top; k++) if (w[k] == x) { code[k] = at >> (x - 1); at += 1u << (x - 1); }
    // The last one's weight follows from the others.
    Bytes tree = {0};
    uint32_t many[13] = {0};
    int16_t often[13];
    unsigned ns = 0, used = 0;
    for (unsigned k = 0; k < top; k++) many[w[k]]++;
    for (unsigned k = 0; k < 13; k++) if (many[k]) { ns = k + 1; used++; }
    if (top > 2 && used > 1) {
        SlimOut o = {.m = m};
        Teller t;
        shared_out(many, ns, 6, often);
        put_often(&o, often, ns, 6);
        teller_of(often, ns, 6, &t);
        unsigned s[2];
        s[(top - 1) & 1] = tell_last(&t, w[top - 1]);
        s[top & 1] = tell_last(&t, w[top - 2]);
        for (unsigned k = top - 2; k--;) tell(&o, &t, w[k], &s[k & 1]);
        slim_put(&o, s[1], 6);
        slim_put(&o, s[0], 6);
        stop(&o);
        if (o.to.n < 128) { PUSH(m, tree, (uint8_t)o.to.n); bytes_put(m, &tree, o.to.p, o.to.n); }
    }
    if ((!tree.n || tree.n > 1 + (top + 1) / 2) && top <= 128) { tree.n = 0; PUSH(m, tree, (uint8_t)(127 + top)); for (unsigned k = 0; k < top; k += 2) PUSH(m, tree, (uint8_t)(w[k] << 4 | (k + 1 < top ? w[k + 1] : 0))); }
    if (!tree.n) return false;
    const bool four = l->n >= 1024;
    const size_t each = four ? (l->n + 3) / 4 : l->n;
    Bytes body = {0};
    size_t size[4] = {0};
    for (int k = 0; k < (four ? 4 : 1); k++) {
        SlimOut o = {.m = m};
        const size_t from = each * (size_t)k, to = k == 3 || !four ? l->n : from + each;
        for (size_t i = to; i-- > from;) slim_put(&o, code[l->p[i]], c.len.p[l->p[i]]);
        stop(&o);
        size[k] = o.to.n;
        bytes_put(m, &body, o.to.p, o.to.n);
    }
    const size_t packed = tree.n + (four ? 6 : 0) + body.n;
    if (packed >= l->n || size[0] > 65535 || size[1] > 65535 || size[2] > 65535 || packed >= 1 << 18) return false;
    const unsigned form = !four ? 0 : l->n < 1 << 14 ? 2 : 3, b = form == 0 ? 10 : form == 2 ? 14 : 18, head = form == 0 ? 3 : form == 2 ? 4 : 5;
    const uint64_t x = 2 | form << 2 | (uint64_t)l->n << 4 | (uint64_t)packed << (4 + b);
    for (unsigned i = 0; i < head; i++) PUSH(m, *out, (uint8_t)(x >> 8 * i));
    bytes_put(m, out, tree.p, tree.n);
    for (int k = 0; four && k < 3; k++) { PUSH(m, *out, (uint8_t)size[k]); PUSH(m, *out, (uint8_t)(size[k] >> 8)); }
    bytes_put(m, out, body.p, body.n);
    return true;
}
static unsigned in_steps(const uint32_t *base, unsigned n, uint32_t x) { unsigned k = 0; while (k + 1 < n && base[k + 1] <= x) k++; return k; }
/// A coder for these symbols: its own, or the usual one, whichever tells them in fewer bits. Its two bits of `how`.
static unsigned put_coder(Mem *m, const uint32_t *count, unsigned n, size_t all, const int16_t *usual, unsigned usual_n, unsigned usual_log, unsigned log_most, Teller *t, Bytes *out) {
    unsigned used = 0, top = 0, log = 5;
    for (unsigned k = 0; k < n; k++) if (count[k]) { used++; top = k; }
    if (used == 1) { *t = (Teller){.log = 0, .n = top + 1}; t->many[top] = 1; PUSH(m, *out, (uint8_t)top); return 1; }
    while (log < log_most && ((size_t)1 << log < all / 4 || 1u << log < 2 * used)) log++;
    int16_t often[64] = {0};
    shared_out(count, top + 1, log, often);
    double own = 0., had = 0.;
    for (unsigned k = 0; k <= top; k++) if (count[k]) {
        own += (double)count[k] * ((double)log - log2((double)often[k]));
        had += k < usual_n ? (double)count[k] * ((double)usual_log - log2(usual[k] < 0 ? 1. : (double)usual[k])) : 1e18;
    }
    SlimOut o = {.m = m};
    put_often(&o, often, top + 1, log);
    if (had <= own + 8. * (double)o.to.n) { teller_of(usual, usual_n, usual_log, t); return 0; }
    teller_of(often, top + 1, log, t);
    bytes_put(m, out, o.to.p, o.to.n);
    return 2;
}
static void put_block(Mem *m, const Bytes *lits, const Seqs *l, Bytes *out) {
    if (!put_lits(m, lits, out)) {
        const uint32_t x = (uint32_t)lits->n;
        if (x < 32) PUSH(m, *out, (uint8_t)(x << 3)); else if (x < 4096) { PUSH(m, *out, (uint8_t)(1 << 2 | x << 4)); PUSH(m, *out, (uint8_t)(x >> 4)); } else { PUSH(m, *out, (uint8_t)(3 << 2 | x << 4)); PUSH(m, *out, (uint8_t)(x >> 4)); PUSH(m, *out, (uint8_t)(x >> 12)); }
        bytes_put(m, out, lits->p, lits->n);
    }
    const size_t n = l->n;
    if (n < 128) PUSH(m, *out, (uint8_t)n); else if (n < 0x7f00) { PUSH(m, *out, (uint8_t)((n >> 8) + 128)); PUSH(m, *out, (uint8_t)n); } else { PUSH(m, *out, (uint8_t)255); PUSH(m, *out, (uint8_t)(n - 0x7f00)); PUSH(m, *out, (uint8_t)((n - 0x7f00) >> 8)); }
    if (!n) return;
    typedef struct { uint8_t l, f, k; } Codes;
    LIST(Codes, Codess);
    Codess c = {0};
    uint32_t cl[36] = {0}, cf[32] = {0}, ck[53] = {0};
    for (size_t i = 0; i < n; i++) {
        const Codes x = {(uint8_t)in_steps(LL_BASE, 36, l->p[i].some), (uint8_t)top_bit(l->p[i].far), (uint8_t)in_steps(ML_BASE, 53, l->p[i].long_)};
        PUSH(m, c, x);
        cl[x.l]++; cf[x.f]++; ck[x.k]++;
    }
    Teller tl, tf, tk;
    const size_t how = out->n;
    PUSH(m, *out, (uint8_t)0);
    unsigned h = put_coder(m, cl, 36, n, LL_USUAL, 36, 6, 9, &tl, out) << 6;
    h |= put_coder(m, cf, 32, n, OF_USUAL, 29, 5, 8, &tf, out) << 4;
    h |= put_coder(m, ck, 53, n, ML_USUAL, 53, 6, 9, &tk, out) << 2;
    AT(*out, how) = (uint8_t)h;
    SlimOut o = {.m = m};
    unsigned sl = tell_last(&tl, c.p[n - 1].l), sf = tell_last(&tf, c.p[n - 1].f), sk = tell_last(&tk, c.p[n - 1].k);
    for (size_t i = n; i--;) {
        const Codes x = c.p[i];
        if (i + 1 < n) { tell(&o, &tf, x.f, &sf); tell(&o, &tk, x.k, &sk); tell(&o, &tl, x.l, &sl); }
        slim_put(&o, l->p[i].some - LL_BASE[x.l], LL_MORE[x.l]);
        slim_put(&o, l->p[i].long_ - ML_BASE[x.k], ML_MORE[x.k]);
        slim_put(&o, l->p[i].far - (1u << x.f), x.f);
    }
    slim_put(&o, sk, tk.log);
    slim_put(&o, sf, tf.log);
    slim_put(&o, sl, tl.log);
    stop(&o);
    bytes_put(m, out, o.to.p, o.to.n);
}

enum { HASHED = 17, LOOKS = 48, LONG_ENOUGH = 128 };
HOT uint32_t hash_of(const uint8_t *p) { return slim_u32(p) * 2654435761u >> (32 - HASHED); }
typedef struct { size_t long_, back; } Found;
static Found found(const uint8_t *p, size_t at, size_t n, const Ids *head, const Ids *before, uint32_t late) {
    Found best = {0, 0};
    if (n - at < 5) return best;
    // What was as far back as the last time costs next to nothing.
    if (late && late <= at) { size_t k = 0; while (at + k < n && k < 65536 && p[at + k] == p[at + k - late]) k++; if (k >= 4) best = (Found){k + 2, late}; }
    uint32_t i = AT(*head, hash_of(p + at));
    for (int looks = LOOKS; i && looks-- && best.long_ < LONG_ENOUGH; i = AT(*before, i - 1)) {
        const size_t q = i - 1;
        if (best.long_ && (at + best.long_ >= n || p[q + best.long_] != p[at + best.long_])) continue;
        size_t k = 0;
        while (at + k < n && k < 65536 && p[at + k] == p[q + k]) k++;
        if (k >= 4 && k > best.long_ && (k > 4 || at - q < 4096)) best = (Found){k, at - q};
    }
    if (best.back && best.back == late) best.long_ -= best.long_ > 2 ? 2 : 0;
    return best;
}
void slim_squeeze(Mem *m, const uint8_t *p, size_t n, Bytes *out) {
    Mem own;
    mem_open(&own);
    Bytes b = {0};
    bytes_u32(&own, &b, MAGIC);
    // In one stretch, whose length stands in the head.
    PUSH(&own, b, (uint8_t)(2 << 6 | 1 << 5));
    bytes_u32(&own, &b, (uint32_t)n);
    Ids head = {0}, before = {0};
    SIZED(&own, head, (size_t)1 << HASHED);
    SIZED(&own, before, n);
    FILL(head, 0);
    uint32_t late[3] = {1, 4, 8};
    size_t at = 0, known = 0;
    do {
        const size_t end = n - at < BLOCK_MOST ? n : at + BLOCK_MOST, begin = at;
        Mem step;
        mem_open(&step);
        Bytes lits = {0}, body = {0};
        Seqs l = {0};
        size_t from = at;
        uint32_t was[3];
        memcpy(was, late, sizeof was);
#define KNOW(to) for (; known < (to) && known + 4 <= n; known++) { const uint32_t h_ = hash_of(p + known); AT(before, known) = AT(head, h_); AT(head, h_) = (uint32_t)known + 1; }
        while (at < end) {
            KNOW(at);
            Found f = found(p, at, end, &head, &before, late[0]);
            if (f.long_ < 4) { at++; continue; }
            // One byte later there may be more.
            if (at + 1 < end) { KNOW(at + 1); const Found g = found(p, at + 1, end, &head, &before, late[0]); if (g.long_ > f.long_ + 1) { at++; f = g; } }
            const uint32_t some = (uint32_t)(at - from), back_ = (uint32_t)f.back;
            uint32_t far = back_ + 3;
            for (uint32_t k = 0; k < 3; k++) if (some && late[k] == back_) { far = k + 1; break; } else if (!some && k < 2 && late[k + 1] == back_) { far = k + 1; break; }
            const uint32_t which = far > 3 ? 3 : far - 1 + !some;
            if (which) { if (which > 1) late[2] = late[1]; late[1] = late[0]; late[0] = back_; }
            bytes_put(&step, &lits, p + from, some);
            PUSH(&step, l, ((Seq){some, far, (uint32_t)f.long_}));
            at += f.long_;
            from = at;
        }
        bytes_put(&step, &lits, p + from, end - from);
        put_block(&step, &lits, &l, &body);
        const bool last = end == n, less = body.n < end - begin;
        if (!less) memcpy(late, was, sizeof was);
        const uint32_t h = (uint32_t)last | (less ? 2u << 1 : 0) | (uint32_t)(less ? body.n : end - begin) << 3;
        for (int i = 0; i < 3; i++) PUSH(&own, b, (uint8_t)(h >> 8 * i));
        bytes_put(&own, &b, less ? body.p : p + begin, less ? body.n : end - begin);
        mem_close(&step);
    } while (at < n);
    bytes_put(m, out, b.p, b.n);
    mem_close(&own);
}
