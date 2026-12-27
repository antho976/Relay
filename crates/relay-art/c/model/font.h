// A font file, read as far as letters are drawn from it (font.c). What it holds points into the file's bytes.
#pragma once
#include <float.h>
#include "base/vec.h"
#include "base/safe.h"

typedef struct { const uint8_t *p; size_t n; } FontBytes;
typedef struct { FontBytes hmtx, loca, glyf, cmap; uint16_t glyphs, wides, places; bool far; int16_t high; } Font;        // `high`: its capitals
typedef struct { void *of; void (*start)(void *of, V2 p); void (*line)(void *of, V2 p); void (*bend)(void *of, V2 a, V2 p); } FontPen;
const char *font_open(const uint8_t *p, size_t n, Font *out);        // why not, or NULL
bool font_letter(const Font *f, uint32_t code, uint16_t *out);
uint16_t font_wide(const Font *f, uint16_t id);
void font_draw(const Font *f, uint16_t id, const FontPen *pen);
