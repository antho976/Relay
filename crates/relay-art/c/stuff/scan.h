// src/tex/scan.rs in C: real ground, bark and rock, scanned, that take their colour from the recipe. The pictures are in the program
// (files.c) and read by libwebp (c/other).
#pragma once
#include "stuff/files.h"
#include "tex/field.h"

typedef enum { SCAN_HEIGHT, SCAN_ROUGH } ScanIs;
/// What it is to be on the whole, if `has`; else as it was found. `grows`: only what grows in it takes that colour, and the rest `earth`.
typedef struct { bool has, grows; D3 to, earth; } ScanTint;

typedef struct ScanMade ScanMade;
/// Those unpacked, the last few used: 45 MB each. One for a program; asked by as many threads as like to.
typedef struct ScanShelf ScanShelf;
ScanShelf *scan_open(Mem *m);
void scan_close(ScanShelf *s);

/// Which one it is by its name, -1 for none; how many metres of the real thing it goes across; how rough it is on the whole (0.85 of none).
int scan_number(const char *word);
double scan_metres(int number);
double scan_rough(int number);
/// What a tint is on the whole.
D3 scan_plain(const ScanTint *t, int number);

/// How a scan lies on what is painted: `scale` times its true size; on a `tile` that repeats (else 0), whole turns of it. `px`: metres a
/// pixel. The scan is held until `scan_let_go`.
typedef struct { const ScanMade *scan; size_t level; float turn, large; bool along; ScanShelf *shelf; int number; } ScanLaid;
bool scan_lay(ScanShelf *s, int number, double scale, float tile, float px, unsigned threads, ScanLaid *out);
void scan_let_go(ScanLaid *l);
/// How high it stands in metres, or how rough it is, at each place; `n` which way each faces.
void scan_read(const ScanLaid *l, ScanIs is, V3s p, V3s n, Floats out);
void scan_color(const ScanLaid *l, const ScanTint *t, V3s p, V3s n, V3s out);

/// A picture's red, green, blue and (four `channels`) how much of it is there. The file is one of ours.
typedef struct { size_t wide, high, channels; Bytes px; } ScanPicture;
ScanPicture scan_picture(Mem *m, const unsigned char *file, size_t n);
/// A colour that was written, as light, and back.
static inline float scan_linear(float c) { return c <= 0.04045f ? c / 12.92f : powf((c + 0.055f) / 1.055f, 2.4f); }
static inline float scan_srgb(float c) { return c <= 0.0031308f ? c * 12.92f : 1.055f * powf(c, 1.f / 2.4f) - 0.055f; }
