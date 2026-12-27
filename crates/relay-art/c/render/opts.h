// The options of one object of a call, each asked for by name: the C of `Opts` in src/render/ask.rs. What is wrong is told to a run of the
// recipe language (`star_fail`), which has the words for it; after the first mistake nothing more is told, so that whoever reads may ask
// for all of them and look once, `star_failed`, whether it was good.
#pragma once
#include "file/json.h"
#include "render/mood.h"
#include "star/star.h"

typedef struct { Star *s; Text what; const Json *map; } Opts;          // map: NULL where nothing was said
Opts opts_of(Star *s, const Json *v, Text what, const char *const *names, size_t n);     // v: NULL or null for nothing said
const Json *opts_get(const Opts *o, const char *k);                    // NULL: not said, or null
float opts_num(const Opts *o, const char *k, float or);
float opts_part(const Opts *o, const char *k, float or, float low, float high);          // a number from `low` to `high`
bool opts_flag(const Opts *o, const char *k, bool or);
bool opts_text(const Opts *o, const char *k, Text *out);               // false, and `out` as it was: not said
bool opts_color(const Opts *o, const char *k, V3 *out);
bool opts_v3(const Opts *o, const char *k, V3 *out);

bool opts_nums(const Json *v, float *out, size_t n);                   // a list of just so many numbers
bool opts_hex(Text s, V3 *out);                                        // "#ff8800", as a screen has it, in linear light
V3 opts_a_color(Star *s, const Json *v, Text what);                    // the same, or three numbers of linear light
MoodSpot opts_a_spot(Star *s, const Json *v, Text what);                   // [x, y, z], a name, or "name^x,y,z"
Text opts_say(Star *s, const char *how, ...) __attribute__((format(printf, 2, 3)));      // printf, in the run's own room
Text opts_quoted(Star *s, Text t);                                     // as the Rust's {:?} has it
Text opts_json(Star *s, const Json *v);                                // as it is written
Text opts_listed(Star *s, const char *const *names, size_t n);         // a, b, c
double opts_short(float x);                                            // the double that has the fewest digits that say `x`, for %g
const char *opts_zero(Star *s, Text t);                                // ended by a zero
