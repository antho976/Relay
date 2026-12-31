// Cloth, taut lines and rays as they are asked for in words: by the command line, by MCP and in a recipe the same (ask.c). It has no names of others.
#pragma once
#include "file/bytes.h"
#include "file/json.h"

/// A file's bytes by the path that was said, or why not.
typedef struct { const char *(*read)(void *of, Mem *m, const char *path, Bytes *out); bool (*go_on)(void *of); void *of; unsigned threads; } DrapeAsker;
/// One thing that is wrong: in words, at which of the maker's points, and where that is. The worst first.
typedef struct { const char *what; uint32_t point; double at[3]; } DrapeWrong;
LIST(DrapeWrong, DrapeWrongs);
typedef struct { Bytes file; size_t given, points, solved; double seconds, stretched; DrapeWrongs wrong; } DrapeAnswer;
/// {"path", "on": [..], "data", "fabric", "rough", "thick", "finer", "gap", "friction", "gravity", "floor", "points", "time", "folds", "scale", "up"}.
const char *drape_asked(Mem *m, const Json *ask, const DrapeAsker *by, DrapeAnswer *out);
/// {"through": [[x, y, z], ..], "on", "wide", "gap", "closed", "step", "way", "scale", "up"}. `file`: an .npz of p, n, off, along.
typedef struct { size_t n; const float *at, *out, *off; float long_; Bytes file; } DrapeLine;
const char *drape_line_asked(Mem *m, const Json *ask, const DrapeAsker *by, DrapeLine *out);
/// {"path": an .npz of o and d, "on", "far", "scale", "up"}. `file`: an .npz of t, p, n, body, face.
typedef struct { size_t n, hit; Bytes file; } DrapeSeen;
const char *drape_rays_asked(Mem *m, const Json *ask, const DrapeAsker *by, DrapeSeen *out);
