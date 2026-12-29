// Recorded faces, read and played (take.h). The file is anybody's: every number in it may be anything.
#include <stdlib.h>
#include "talk/in.h"
#include "talk/take.h"

LIST(double, Doubles);
enum { NOTHING = -1, LOOKS = SPEAK_SHAPES, TIME = SPEAK_SHAPES + 3, FRAME, COLUMNS = 512, LINES = 216000 };     // LINES: an hour of 60 a second
typedef struct { const uint8_t *p; size_t n; } Cell;
typedef struct { const uint8_t *p, *end; uint8_t by; } Rows;

/// The next line, without what ends it. False: there is none.
static bool line_of(Rows *r, Cell *out) {
    if (r->p >= r->end) return false;
    const uint8_t *a = r->p;
    while (r->p < r->end && *r->p != '\n' && *r->p != '\r') r->p++;
    *out = (Cell){a, (size_t)(r->p - a)};
    if (r->p < r->end && *r->p == '\r') r->p++;
    if (r->p < r->end && *r->p == '\n' && (r->p == a || r->p[-1] == '\r' || r->p == a + out->n)) r->p++;
    return true;
}
/// The next cell of a line, bare of quotes and of the space about it.
static bool cell_of(Cell *line, uint8_t by, Cell *out) {
    if (!line->p) return false;
    const uint8_t *a = line->p, *end = a + line->n, *b = a;
    while (b < end && *b != by) b++;
    *line = b < end ? (Cell){b + 1, (size_t)(end - b - 1)} : (Cell){NULL, 0};
    while (a < b && (*a <= ' ' || *a == '"')) a++;
    while (b > a && (b[-1] <= ' ' || b[-1] == '"')) b--;
    *out = (Cell){a, (size_t)(b - a)};
    return true;
}
static bool number_of(Cell c, double *out) {
    char t[48], *end;
    if (!c.n || c.n >= sizeof t) return false;
    memcpy(t, c.p, c.n);
    t[c.n] = 0;
    *out = strtod(t, &end);
    return end == t + c.n && isfinite(*out);
}
/// What a column is by its name in any case: a shape of the 52, with its side written out or as one letter.
static int column_of(Cell c) {
    static const char *const HEAD[3] = {"headyaw", "headpitch", "headroll"}, *const WHEN[5] = {"timecode", "time", "seconds", "timestamp", "t"};
    char is[40];
    size_t n = 0;
    for (size_t i = 0; i < c.n; i++) {
        uint8_t x = c.p[i];
        if (x >= 'A' && x <= 'Z') x += 32;
        if (!((x >= 'a' && x <= 'z') || (x >= '0' && x <= '9'))) continue;
        if (n + 6 >= sizeof is) return NOTHING;
        is[n++] = (char)x;
    }
    is[n] = 0;
    for (int go = 0; go < 2; go++) {
        for (int k = 0; k < SPEAK_SHAPES; k++) {
            const char *a = speak_NAMES[k], *b = is;
            while (*a && *b && (*a >= 'A' && *a <= 'Z' ? *a + 32 : *a) == *b) { a++; b++; }
            if (!*a && !*b) return k;
        }
        // eyeBlink_L is eyeBlinkLeft.
        if (go || !n || (is[n - 1] != 'l' && is[n - 1] != 'r')) break;
        memcpy(is + n - 1, is[n - 1] == 'l' ? "left" : "right", is[n - 1] == 'l' ? 5 : 6);
    }
    is[n] = 0;
    for (int k = 0; k < 3; k++) if (!strcmp(is, HEAD[k])) return LOOKS + k;
    for (int k = 0; k < 5; k++) if (!strcmp(is, WHEN[k])) return TIME;
    return !strcmp(is, "frame") || !strcmp(is, "frameindex") ? FRAME : NOTHING;
}
/// "15:23:45:12.345" is hours, minutes, seconds and frames; "0:01.5" minutes and seconds; "1.5" seconds. `frames`: those past the second, or -1.
static bool time_of(Cell c, double *seconds, double *frames) {
    double at[4];
    size_t k = 0, from = 0;
    *frames = -1.;
    for (size_t i = 0; i <= c.n; i++) if (i == c.n || c.p[i] == ':' || c.p[i] == ';') {
        if (k == 4 || !number_of((Cell){c.p + from, i - from}, &at[k]) || at[k] < 0. || at[k] > 1e7) return false;
        k++;
        from = i + 1;
    }
    *seconds = 0.;
    for (size_t i = 0; i < k && i < 3; i++) *seconds = *seconds * 60. + SPOT(at, i);
    if (k == 4) *frames = at[3];
    return true;
}
/// How many pictures a second a timecode counts: what is usual, no less than the highest it came to.
static double rate_of(double highest) {
    static const double USUAL[6] = {24., 25., 30., 50., 60., 120.};
    for (int i = 0; i < 6; i++) if (highest < USUAL[i]) return USUAL[i];
    return 240.;
}
bool take_read(Mem *m, const uint8_t *p, size_t n, double fps, Take *out, const char **why) {
    *out = (Take){0};
    Rows r = {p, p + n, ','};
    if (n >= 3 && p[0] == 0xEF && p[1] == 0xBB && p[2] == 0xBF) r.p += 3;
    int is[COLUMNS];
    size_t many = 0, when = SIZE_MAX, count = SIZE_MAX;
    Cell line, cell;
    // The names are in the first line that has any: some tools write what they are above it.
    for (int tries = 0; !out->is && tries < 20 && line_of(&r, &line); tries++) {
        size_t tabs = 0, semis = 0, commas = 0;
        for (size_t i = 0; i < line.n; i++) { tabs += line.p[i] == '\t'; semis += line.p[i] == ';'; commas += line.p[i] == ','; }
        r.by = commas ? ',' : tabs ? '\t' : semis ? ';' : ',';
        many = 0;
        when = count = SIZE_MAX;
        out->turns = false;
        while (many < COLUMNS && cell_of(&line, r.by, &cell)) {
            int k = column_of(cell);
            if (k >= 0 && k < SPEAK_SHAPES) out->is |= 1ull << k;
            if (k >= LOOKS && k < TIME) out->turns = true;
            if (k == TIME) when = many;
            if (k == FRAME) count = many;
            SPOT(is, many) = k;
            many++;
        }
    }
    if (!out->is) { *why = "it has no column named as a shape of face capture (jawOpen, eyeBlinkLeft ..): it is to be the .csv that Live Link Face writes"; return false; }
    Doubles frames = {0};
    double highest = 0.;
    float widest = 0.f;
    while (out->lines.n < LINES && line_of(&r, &line)) {
        TakeLine one = {0};
        double frame = -1., t = 0., x;
        bool any = false, timed = false;
        for (size_t k = 0; k < many && cell_of(&line, r.by, &cell); k++) {
            int to = SPOT(is, k);
            if (k == when) { timed = time_of(cell, &t, &frame); continue; }
            if (k == count && when == SIZE_MAX) { if (number_of(cell, &x) && fabs(x) < 1e9) frame = x; continue; }
            if (to < 0 || to >= TIME || !number_of(cell, &x)) continue;
            any = true;
            if (to < LOOKS) SPOT(one.by, to) = withinf((float)x, 0.f, 1.f);
            else { SPOT(one.head, to - LOOKS) = withinf((float)x, -180.f, 180.f); widest = mostf(widest, fabsf(SPOT(one.head, to - LOOKS))); }
        }
        if (!any) continue;                                  // a line cut short, or an empty one
        if (when != SIZE_MAX && !timed) continue;
        one.t = t;
        PUSH(m, out->lines, one);
        PUSH(m, frames, frame);
        if (when != SIZE_MAX) highest = most(highest, frame);
    }
    size_t all = out->lines.n;
    if (!all) { *why = "it names the shapes and has no line of numbers under them"; return false; }
    // Said in radians, unless one is larger than those are.
    if (widest <= 3.2f) for (size_t i = 0; i < all; i++) for (int k = 0; k < 3; k++) AT(out->lines, i).head[k] = to_degrees(AT(out->lines, i).head[k]);
    out->fps = fps > 0. ? fps : highest > 0. ? rate_of(highest) : 60.;
    double first = 0., last = 0.;
    for (size_t i = 0; i < all; i++) {
        TakeLine *l = &AT(out->lines, i);
        double t = when == SIZE_MAX && AT(frames, i) < 0. ? (double)i / out->fps : l->t + most(AT(frames, i), 0.) / out->fps;
        if (!i) first = t;
        t -= first;
        // Past midnight, or one that says no time twice over: a picture after the one before.
        if (i && !(t > last && t < last + 3600.)) { first -= last + 1. / out->fps - t; t = last + 1. / out->fps; }
        l->t = last = t;
    }
    return true;
}

/// Which old shape stands in for one of the 52, and how much of it, on a face that has only those.
static size_t stands_in(Mem *m, const Figure *f, int shape, float *by) {
    const char *name = speak_NAMES[shape];
    for (size_t i = 0; i < f->morphs.n; i++) if (!strcmp(f->morphs.p[i].name, name)) { *by = 1.f; return i; }
    return talk_less(m, f, name, by);
}
bool take_play(Mem *m, const Figure *f, Clip *c, const RFaceAct *a, const Take *take, const char **why) {
    const TakeLines l = take->lines;
    if (!l.n) { *why = "there is nothing in it"; return false; }
    double whole = (double)clip_length(c), long_ = l.p[l.n - 1].t, from = a->start, to = a->end.is ? a->end.v : from + long_, fade = a->fade;
    size_t to_[SPEAK_SHAPES];
    float by[SPEAK_SHAPES];
    bool any = false;
    for (int k = 0; k < SPEAK_SHAPES; k++) { SPOT(to_, k) = take->is >> k & 1 ? stands_in(m, f, k, &SPOT(by, k)) : NO_BONE; any |= SPOT(to_, k) != NO_BONE; }
    if (!any) { *why = talk_none(m, f, "a recorded face"); return false; }
    size_t head = talk_bone(m, f, "head"), neck = talk_bone(m, f, "neck_01"), eyes[2] = {talk_bone(m, f, "eye_l"), talk_bone(m, f, "eye_r")}, at = 0;
    const bool close = talk_close(f);
    const float much = (float)a->much, turns = take->turns ? a->head.is ? (float)a->head.v : 1.f : 0.f;
    Pose rest = rig_stands(m, f);
    for (size_t i = 0; i < c->frames.n; i++) {
        double t = at_frame(c, i);
        if (t < from - 1e-6 || t > to + 1e-6) continue;
        float on = (from <= 0. || fade <= 0. ? 1.f : quick((float)((t - from) / fade))) * (to >= whole - 1e-6 || fade <= 0. ? 1.f : quick((float)((to - t) / fade)));
        t -= from;
        while (at + 1 < l.n && l.p[at + 1].t <= t) at++;
        const TakeLine *x = &AT(l, at), *y = &AT(l, at + 1 < l.n ? at + 1 : at);
        float k = y->t > x->t ? withinf((float)((t - x->t) / (y->t - x->t)), 0.f, 1.f) : 0.f, look[2][2] = {{0.f}};
        for (int s = 0; s < SPEAK_SHAPES; s++) {
            float v = (x->by[s] + (y->by[s] - x->by[s]) * k) * on, yaw, up;
            for (int e = 0; e < 2; e++) if (speak_look(s, !e, &yaw, &up)) { SPOT(look, e)[0] += yaw * v; SPOT(look, e)[1] += up * v; }
            // The face is the recording's as long as it lasts: what was there before gives way.
            if (SPOT(to_, s) == NO_BONE || i >= c->morphs.n) continue;
            float *is = &AT(c->morphs.p[i], SPOT(to_, s));
            v = withinf(v * much * SPOT(by, s), 0.f, 1.f);
            *is = close ? *is * (1.f - on) + v : mostf(*is, v);
        }
        // An eye of a face with few shapes is turned by its bone alone.
        for (int e = 0; e < 2 && !close; e++) if (SPOT(eyes, e) != NO_BONE) member_give(rest, c->frames.p[i], SPOT(eyes, e), quat_mul(quat_axis(ZWAY, to_radians(SPOT(look, e)[0])), quat_axis(XWAY, to_radians(-SPOT(look, e)[1]))));
        if (turns == 0.f || head == NO_BONE) continue;
        // As ARKit has a face: up is Y and it looks along Z, its own left is X. Yaw to its left, pitch down, roll to its right. The neck has its share.
        float d[3];
        for (int s = 0; s < 3; s++) SPOT(d, s) = withinf((SPOT(x->head, s) + (SPOT(y->head, s) - SPOT(x->head, s)) * k) * turns, -80.f, 80.f) * on;
        for (int s = 0; s < 2; s++) {
            size_t j = s ? head : neck;
            float share_ = neck == NO_BONE ? 1.f : s ? 0.65f : 0.35f;
            if (j != NO_BONE) member_give(rest, c->frames.p[i], j, quat_mul(quat_axis(ZWAY, to_radians(d[0] * share_)), quat_mul(quat_axis(XWAY, to_radians(d[1] * share_)), quat_axis(YWAY, to_radians(-d[2] * share_)))));
        }
    }
    if (from + long_ > whole + 0.05 && !a->end.is) ADDED(m, c->notes, rig_words(m, "capture() goes on until %.1f s and the clip ends at %.1f s: give the clip %.1f s for all of it", from + long_, whole, from + long_));
    JsonPairs o = {0};
    member_tell(m, &o, "seconds", member_real(m, limb_near(long_, 100.)));
    member_tell(m, &o, "fps", member_real(m, take->fps));
    member_tell(m, &o, "shapes", member_real(m, (double)__builtin_popcountll(take->is)));
    member_did(m, c, "capture", limb_object(o));
    return true;
}
