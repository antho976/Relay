// What the files of c/small share: bits one after another, the lowest first, and codes of as many bits as a thing is rare.
#pragma once
#include "base/eight.h"
#include "small/small.h"

LIST(uint16_t, Shorts);
/// A number held between two others.
HOT int slim_in(int x, int lo, int hi) { return x < lo ? lo : x > hi ? hi : x; }
HOT uint32_t slim_u32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }

// ---- code.c: bits written and read
typedef struct { Mem *m; Bytes to; uint64_t hold; unsigned have; } SlimOut;
/// `n` bits, 32 at most.
static inline void slim_put(SlimOut *o, uint32_t x, unsigned n) {
    o->hold |= (uint64_t)x << o->have;
    for (o->have += n; o->have >= 8; o->have -= 8, o->hold >>= 8) PUSH(o->m, o->to, (uint8_t)o->hold);
}
void slim_end(SlimOut *o);             // up to a whole byte
/// Past the end there are zeroes, `over` of them, and `bad` is set by whoever takes one.
typedef struct { const uint8_t *p, *end; uint64_t hold; unsigned have, over; bool bad; } SlimIn;
static inline SlimIn slim_from(const uint8_t *p, size_t n) { return (SlimIn){.p = p, .end = p + n}; }
static inline void slim_fill(SlimIn *i, unsigned n) { while (i->have < n) { if (i->p < i->end) i->hold |= (uint64_t)*i->p++ << i->have; else i->over += 8; i->have += 8; } }
static inline void slim_drop(SlimIn *i, unsigned n) { i->hold >>= n; i->have -= n; if (i->have < i->over) i->bad = true; }
static inline uint32_t slim_get(SlimIn *i, unsigned n) {
    if (!n) return 0;
    slim_fill(i, n);
    const uint32_t x = (uint32_t)(i->hold & (((uint64_t)1 << n) - 1));
    slim_drop(i, n);
    return x;
}
/// How many bits each thing takes, and which, the first bit lowest.
typedef struct { Flags len; Shorts bits; } SlimCode;
/// Of how often each comes, none longer than `most` bits.
void slim_code(Mem *m, Ids often, unsigned most, SlimCode *out);
/// The bits from their lengths; false where no code has such.
bool slim_bits(Mem *m, SlimCode *c);
static inline void slim_say(SlimOut *o, const SlimCode *c, size_t what) { slim_put(o, AT(c->bits, what), AT(c->len, what)); }
/// For reading: what the next `most` bits begin with, a thing and how long it is.
typedef struct { Ids at; unsigned most; } SlimHear;
bool slim_ears(Mem *m, SlimCode *c, SlimHear *out);
static inline uint32_t slim_hear(SlimIn *i, const SlimHear *h) {
    if (!h->most) { i->bad = true; return 0; }
    slim_fill(i, h->most);
    const uint32_t x = AT(h->at, i->hold & ((1u << h->most) - 1));
    if (!x) { i->bad = true; return 0; }
    slim_drop(i, x >> 24);
    return x & 0xffffff;
}

// ---- etc1s.c: blocks of four by four, all of them made of a few ends and a few patterns
typedef struct { uint8_t c[3], t; } SlimEnds;       // five bits a channel, and how far apart its four shades lie
LIST(SlimEnds, SlimEndss);
/// A run of blocks that is told by itself: a level's colour, or its fourth channel.
typedef struct { size_t wide, high, from; } SlimSlice;
LIST(SlimSlice, SlimSlices);
extern const int slim_SHADES[8][4];
typedef struct { SlimEndss ends; Ids shapes; Ids end, shape; } SlimEtc;     // shapes: two bits a pixel, row by row; end, shape: of each block
/// `px`: sixteen pixels a block, three bytes each.
void slim_etc1s(Mem *m, const uint8_t *px, size_t blocks, SlimSlices slices, SlimIs is, int fine, unsigned threads, SlimEtc *out);
/// The sixteen pixels of one, as a card shows them.
void slim_etc_shown(SlimEnds e, uint32_t shape, uint8_t out[16][3]);

// ---- basis.c: those told in as few bits as they need, and read again
void slim_basis(Mem *m, const SlimEtc *of, SlimSlices slices, Bytes *ends, Bytes *shapes, Bytes *tables, Bytes *told, size_t *each);
typedef struct { SlimEndss ends; Ids shapes; SlimHear pred, delta, shape, run; uint32_t late; } SlimHeard;
const char *slim_basis_begin(Mem *m, const uint8_t *ends, size_t n_ends, size_t many, const uint8_t *shapes, size_t n_shapes, size_t many_shapes, const uint8_t *tables, size_t n_tables, SlimHeard *out);
const char *slim_basis_slice(Mem *m, const SlimHeard *by, const uint8_t *p, size_t n, size_t wide, size_t high, Ids *end, Ids *shape);

// ---- astc.c: what both kinds of block with ends and weights share; uastc.c
/// How whole numbers up to `most` are written there: bits, and a third or a fifth of one.
typedef struct { uint8_t bits, threes, fives; uint16_t many; } SlimSteps;
extern const SlimSteps slim_STEPS[21];
int slim_end_of(int steps, int v);                       // 0 to 255
int slim_weight_of(int steps, int v);                    // 0 to 64
int slim_part(int seed, int x, int y, int z, int parts, bool few);
/// Sixteen pixels a block, row by row.
void slim_uastc(const uint8_t (*px)[4], size_t blocks, SlimIs is, bool clear, int fine, unsigned threads, uint8_t *out);
bool slim_uastc_shown(const uint8_t b[16], uint8_t out[16][4]);
/// `side` by `side` pixels.
void slim_astc(const uint8_t (*px)[4], int side, SlimIs is, bool clear, int fine, uint8_t out[16]);
bool slim_astc_shown(const uint8_t b[16], int side, bool seen, uint8_t (*out)[4]);

// ---- zstd.c
void slim_squeeze(Mem *m, const uint8_t *p, size_t n, Bytes *out);
/// NULL or why not: at most `most` bytes come of it.
const char *slim_unsqueeze(Mem *m, const uint8_t *p, size_t n, size_t most, Bytes *out);

// ---- pack.c: rows of numbers (0xa0) and triangles (0xe1) as EXT_meshopt_compression has them
void slim_rows(Mem *m, const uint8_t *p, size_t count, size_t wide, Bytes *out);
/// `count`: three a triangle. Points told in the order they are first met come out smallest.
void slim_corners(Mem *m, const uint32_t *p, size_t count, Bytes *out);
void slim_order(Ids *corners, size_t points);
double slim_worked(const Ids *corners);
void slim_way(V3 n, float w, uint8_t out[4]);                    // OCTAHEDRAL
void slim_turn(const float q[4], int bits, int16_t out[4]);      // QUATERNION
void slim_even(const float *p, size_t n, int bits, uint32_t *out);   // EXPONENTIAL
