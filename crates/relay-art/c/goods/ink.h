// The drawing table of litho.c: shapes, letters and signs laid one over another on a sheet. x runs across from 0 to `wide`, y down from 0 to 1.
#pragma once
#include "goods/litho.h"
#include "model/font.h"
#include "model/skin.h"

LIST(D2s, InkLoops);
typedef struct { D3 c[3]; } InkSet;                       // paper, main ink, second ink
typedef struct {
    Mem *m; const LithoAsk *a;
    size_t w, h; double wide; LithoDots px; float *acc;
    Font fonts[2]; bool has[2];
    Rolls d;
    double turn, about[2];                                // all that is drawn next is turned by this, degrees, about there
} Ink;
#define NEXT_(d) rolls_next(&(d))
#define HEX(n) litho_ink_hex(0x##n)
D3 litho_ink_hex(uint32_t n);
D3 litho_ink_mix(D3 a, D3 b, double t);
static inline D3 litho_ink_dim(D3 a, double k) { return d3(a.c[0] * k, a.c[1] * k, a.c[2] * k); }
double litho_ink_light(D3 c);
/// Fills loops; what runs the other way round is a hole. `cover` 0 to 1.
void litho_ink_fill(Ink *k, InkLoops l, D3 c, double cover);
void litho_ink_poly(Ink *k, const D2 *p, size_t n, D3 c, double cover);
#define POLY(k, c, cover, ...) litho_ink_poly(k, (const D2[]){__VA_ARGS__}, sizeof((const D2[]){__VA_ARGS__}) / sizeof(D2), c, cover)
void litho_ink_rect(Ink *k, double x0, double y0, double x1, double y1, D3 c, double cover);
void litho_ink_round(Ink *k, double x0, double y0, double x1, double y1, double r, D3 c, double cover);
void litho_ink_frame(Ink *k, double x0, double y0, double x1, double y1, double t, D3 c, double cover);
void litho_ink_oval(Ink *k, double x, double y, double rx, double ry, D3 c, double cover);
static inline void litho_ink_disc(Ink *k, double x, double y, double r, D3 c, double cover) { litho_ink_oval(k, x, y, r, r, c, cover); }
void litho_ink_ring(Ink *k, double x, double y, double r, double t, D3 c, double cover);
void litho_ink_line(Ink *k, double x0, double y0, double x1, double y1, double t, D3 c, double cover);
void litho_ink_path(Ink *k, const D2 *p, size_t n, double t, bool closed, D3 c, double cover);          // a line of that width through points
void litho_ink_star(Ink *k, double x, double y, double r, double r1, int n, double turn, D3 c, double cover);
/// Smooth through points: an outline of few numbers.
void litho_ink_blob(Ink *k, const D2 *p, size_t n, D3 c, double cover);
#define BLOB(k, c, cover, ...) litho_ink_blob(k, (const D2[]){__VA_ARGS__}, sizeof((const D2[]){__VA_ARGS__}) / sizeof(D2), c, cover)
enum { SERIF, SANS };
/// Text with its capitals `size` high, its foot at `y`; `align` 0 from x, .5 about it, 1 up to it. Squeezed to `most` across where that is above 0. How long it came.
double litho_ink_text(Ink *k, LithoWord t, double x, double y, double size, int font, double align, double most_, D3 c, double cover);
double litho_ink_long(Ink *k, LithoWord t, double size, int font);
void litho_ink_slant(Ink *k, LithoWord t, double x, double y, double size, int font, double align, double most_, double lean, D3 c, double cover);
void litho_ink_arc(Ink *k, LithoWord t, double x, double y, double r, double size, int font, bool under, D3 c, double cover);       // round a middle
/// Lines of plain text from `from` words on in what `which` of the ready writings says, filling the box; `size` its capitals.
void litho_ink_lines(Ink *k, int which, size_t from, double x0, double y0, double x1, double y1, double size, int font, bool even, D3 c, double cover);
void litho_ink_hand(Ink *k, int which, size_t from, double x0, double y0, double x1, double y1, double size, D3 c, double cover);   // by hand
/// Fades from one ink to another down the box.
void litho_ink_fade(Ink *k, double x0, double y0, double x1, double y1, D3 a, D3 b);
void litho_ink_each(Ink *k, LithoDot (*f)(const void *of, double x, double y, LithoDot was), const void *of);
void litho_ink_bars(Ink *k, double x0, double y0, double x1, double y1, uint32_t seed);                  // the shop's code on a white field
static inline LithoWord litho_ink_word(const char *s) { return (LithoWord){s, strlen(s)}; }
#define W(s) litho_ink_word(s)
// ---- signs.c
/// A sign by name in a square `r` to each side; false: there is none of that name.
bool litho_sign_put(Ink *k, LithoWord name, double x, double y, double r, D3 c, bool plain);             // plain: all in that ink
const char *litho_sign_for(LithoWord word);                     // the sign that goes with what a label says; NULL: none
