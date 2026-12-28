// `view` of any model, a file's too, the way one asks for it: what is to be seen (lit, clay, one of its pictures, how those lie on it, faces turned
// wrong), from where (a word, an axis, two angles, a photograph's camera), close to what (a place or a part, the camera found by itself), under
// which light, and as large as a game shows it from so many metres; several of each in one sheet, packed tight, each with its name; and in words
// what is amiss and where. All on the processor, tens of milliseconds a picture.
#pragma once
#include "file/json.h"
#include "review/match.h"

/// Whether a request is one for here: a file, or something only this one has.
bool sight_is(const Json *req);
/// The whole call, of a body made already.
Doc *sight_call(Mem *m, Star *s, const char *root, const Json *req, const BodyOf *b, unsigned threads);
