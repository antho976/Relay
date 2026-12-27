// Frames as a film, and side by side. The C of src/video.rs.
//
// Handed in: what starts a program (`FilmBy`), as whoever runs this has it; with none a film is a PNG that moves.
#pragma once
#include "file/bytes.h"

/// Rows from the top, red, green, blue; all of one size.
typedef struct { const uint8_t *const *frames; size_t n; size_t size[2]; float fps; } FilmOf;
/// `through`: the film by one codec with its words, ended by a NULL, as a file ending as `end`, given back whole. FILM_NONE: there is no such
/// program; FILM_BAD: `why` says what it said.
typedef enum { FILM_DONE, FILM_NONE, FILM_BAD } FilmCame;
typedef struct { void *of; FilmCame (*through)(void *of, Mem *m, const FilmOf *f, const char *codec, const char *const *how, const char *end, Bytes *out, const char **why); } FilmBy;
/// `end`: the ending its name gets; `note`: what is to be said of it, or NULL.
typedef struct { Bytes bytes; const char *end, *note; } FilmMade;
FilmMade film_encode(Mem *m, const FilmOf *f, bool webm, const FilmBy *by, unsigned threads);
/// The frames as one PNG that moves, over and over.
Bytes film_moving(Mem *m, const FilmOf *f, unsigned threads);
/// Pixels with a fourth channel laid on a colour, as three.
Bytes film_flat(Mem *m, const uint8_t *rgba, size_t pixels, const uint8_t on[3], unsigned threads);
/// Up to `most` of its frames, evenly through it, side by side.
Bytes film_strip(Mem *m, const FilmOf *f, size_t most, size_t wide, size_t size[2]);
Bytes film_png(Mem *m, const uint8_t *rgb, const size_t size[2]);
/// `ffmpeg` by its codec's words, as the Rust gives them; ended by a NULL. For who hands in `through`. `to`: the file it writes.
LIST(const char *, FilmWords);
FilmWords film_words(Mem *m, const FilmOf *f, const char *codec, const char *const *how, const char *end, const char *to);
/// `through` by the ffmpeg on the PATH, `of` a folder (`const char *`) a file may be written in for a moment. It is given up on after five minutes.
FilmCame film_run(void *of, Mem *m, const FilmOf *f, const char *codec, const char *const *how, const char *end, Bytes *out, const char **why);
