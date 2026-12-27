// The packing inside a PNG: zlib streams, and the two sums.
#pragma once
#include "file/bytes.h"

/// Unpacks a zlib stream until `len` bytes are there; false if it holds fewer, or is broken before then. What comes after them is
/// not looked at, nor the stream's own sum: as the Rust's reader has it. `to` has room for `len` bytes and SPARE more.
enum { SPARE = 32 };
bool file_unpack(const uint8_t *p, size_t n, uint8_t *to, size_t len, Wrong *w);
/// The most bytes a stream of `n` can hold: 258 for two bits.
static inline uint64_t unpack_most(uint64_t n) { return n > UINT64_MAX / 2048 ? UINT64_MAX : (n + 1) * 1032; }

/// fdeflate's fast packing of rows of a PNG: one fixed code made for them, and runs of zeros. The same bytes as the crate's.
typedef struct { Mem *m; Bytes *out; uint64_t bits; unsigned held; uint32_t sum; uint16_t code[286]; } Pack;
void pack_open(Pack *k, Mem *m, Bytes *out);
void pack_row(Pack *k, const uint8_t *p, size_t n);
void pack_close(Pack *k);

/// adler32 of more bytes; the first is asked with 1.
uint32_t file_adler(uint32_t sum, const uint8_t *p, size_t n);
/// The sum PNG chunks end with, by tables worked out once for a file.
typedef struct { uint32_t t[16][256]; } Crc;
void crc_open(Crc *c);
uint32_t file_crc(const Crc *c, uint32_t sum, const uint8_t *p, size_t n);   // the first is asked with 0
