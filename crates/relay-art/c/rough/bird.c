#include "rough/in.h"
static RoughSliders none(Mem *m, const char *kind) { (void)m; (void)kind; return (RoughSliders){0}; }
static RoughNames poses(Mem *m, const char *kind) { (void)kind; RoughNames o = {0}; PUSH(m, o, "stand"); return o; }
static const char *const PARTS[] = {NULL};
static bool make(Mem *m, const RoughAsk *a, unsigned threads, RoughSteps *steps, RoughSpots *out, const char **why) { (void)m; (void)a; (void)threads; (void)steps; (void)out; *why = "not yet"; return false; }
const RoughWay rough_BIRD = {none, poses, PARTS, NULL, make}, rough_FISH = {none, poses, PARTS, NULL, make}, rough_PERSON = {none, poses, PARTS, NULL, make}, rough_SKULL = {none, poses, PARTS, NULL, make};
