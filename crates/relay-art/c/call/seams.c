// src/star_lines.rs in C: lines drawn on a body by the places they pass, and the seams a tailor would sew, by name.
#include "call/figure.h"

static D3 on(D3 a, D3 b, double by) { return d3(a.c[0] + b.c[0] * by, a.c[1] + b.c[1] * by, a.c[2] + b.c[2] * by); }
static D3 one_long(D3 a) { double l = most(sqrt(ddot(a, a)), 1e-12); return d3(a.c[0] / l, a.c[1] / l, a.c[2] / l); }
static double radians(double x) { return x * (3.14159265358979323846264338327950288 / 180.); }

static const char *near_star(void *of, const char *name, const char *const *names, size_t n) { return star_nearest(of, recipe_words(name), names, n); }
NearAsk call_near(Star *s) { return (NearAsk){s, near_star}; }
#define WHY(r, ...) ((r)->why = rig_words((r)->m, __VA_ARGS__), false)
static const char *ended(Mem *m, Text t) { size_t cap = 0; char *o = mem_grow(m, NULL, &cap, t.n + 1, 1); copy(o, t.p, t.n); o[t.n] = 0; return o; }
static const char *quoted(Mem *m, Text t) { return ended(m, recipe_debug(m, recipe_way_Text(), &t)); }

static const RBoneRecipe *find(const RBoneRecipes *bones, Text name) { for (size_t i = 0; i < bones->n; i++) if (recipe_alike(bones->p[i].name, name)) return &bones->p[i]; return NULL; }
/// Where a bone of the recipe's own is.
static bool bone(CallRead *r, const RBoneRecipes *bones, Text name, uint32_t deep, D3 *out) {
    const RBoneRecipe *b = find(bones, name);
    if (!b) {
        const char **names, *z = ended(r->m, name), *near; size_t cap = 0;
        names = mem_grow(r->m, NULL, &cap, bones->n + 1, sizeof *names);
        for (size_t i = 0; i < bones->n; i++) names[i] = ended(r->m, bones->p[i].name);
        near = r->near.near ? r->near.near(r->near.of, z, names, bones->n) : NULL;
        if (near) return WHY(r, "no bone named %s; did you mean %s?", z, near);
        // The names of a body are known; one that is left out of this one (without="head") is told so.
        static const char *const PARTS[] = {"head", "neck_01", "jaw", "hand_l", "hand_r", "lowerarm_l", "lowerarm_r", "upperarm_l", "upperarm_r", "clavicle_l", "clavicle_r", "thigh_l", "thigh_r", "calf_l", "calf_r", "foot_l", "foot_r", "ball_l", "ball_r", "pelvis", "spine_01", "spine_05"};
        for (size_t i = 0; find(bones, T("root")) && i < COUNT(PARTS); i++) if (recipe_is(name, PARTS[i])) return WHY(r, "this body has no %s", z);
        return WHY(r, "this knows only bones the recipe made, not %s; a place on a file's bone can be given by name", z);
    }
    if (b->at.is == SPOT_AT) { *out = b->at.at; return true; }
    if (deep >= 20) return WHY(r, "%.*s and %.*s stand on each other", TX(name), TX(b->at.on));
    CallLine l;
    if (!call_line_place(r, bones, b->at.on, deep + 1, &l)) return false;
    *out = l.at;
    return true;
}
static int64_t order(double x) { int64_t b; memcpy(&b, &x, 8); return b ^ (int64_t)((uint64_t)(b >> 63) >> 1); }          // `total_cmp`
/// The bone a bone goes on to: one in the middle of the body to the next in the middle, any other to the farthest that hangs on it.
static bool next(CallRead *r, const RBoneRecipes *bones, Text name, D3 at, uint32_t deep, bool *is, D3 *out) {
    D3s all = {0}; bool middle = fabs(at.c[0]) < 1e-4, any = false; int64_t far = 0;
    for (size_t i = 0; i < bones->n; i++) {
        const RBoneRecipe *b = &bones->p[i]; D3 p;
        if (!b->parent.is || !recipe_alike(b->parent.v, name) || b->socket) continue;
        if (!bone(r, bones, b->name, deep + 1, &p)) return false;
        PUSH(r->m, all, p);
    }
    for (size_t i = 0; i < all.n; i++) any |= fabs(AT(all, i).c[0]) < 1e-4;
    *is = false;
    for (size_t i = 0; i < all.n; i++) {
        D3 d = dsub(AT(all, i), at); int64_t f = order(ddot(d, d));
        if ((middle && any && !(fabs(AT(all, i).c[0]) < 1e-4)) || (*is && f < far)) continue;
        far = f; *out = AT(all, i); *is = true;
    }
    return true;
}
static bool space(char c) { return c == ' ' || (c >= '\t' && c <= '\r'); }
/// `parse` without a `trim`.
static bool real_tight(Text t, double *x) { return t.n && !space(t.p[0]) && !space(t.p[t.n - 1]) && call_real_in(t, x); }
bool call_split(Text *t, char c, Text *after) { const char *p = t->n ? memchr(t->p, c, t->n) : NULL; if (!p) return false; *after = (Text){p + 1, t->n - (size_t)(p - t->p) - 1}; t->n = (size_t)(p - t->p); return true; }

static bool stood(CallRead *r, const RBoneRecipes *bones, Text name, double share, bool has_round, double round, uint32_t deep, CallLine *out) {
    D3 at, axis = d3(0., 0., 1.), along = axis; bool level = false;
    if (!bone(r, bones, name, deep, &at)) return false;
    double side = at.c[0] < -1e-4 ? -1. : 1.;
    if (share != 0. || has_round) {
        bool is; D3 to = {{0., 0., 0.}}, e = d3(0., 0., 0.1); const RBoneRecipe *own = find(bones, name);
        if (!next(r, bones, name, at, deep, &is, &to)) return false;
        if (is) e = dsub(to, at);
        // The last bone of a line goes on as the one before it did; a head goes up.
        else if (own && own->parent.is && fabs(at.c[0]) > 1e-4) { D3 p; if (!bone(r, bones, own->parent.v, deep + 1, &p)) return false; e = dsub(at, p); }
        if (fabs(at.c[0]) > 1e-4 && ddot(e, e) > 1e-10) axis = one_long(e);
        // A person's back goes up, whatever its bones do in it; what is put round a beast's goes round it as it lies.
        else if (is && fabs(e.c[2]) < 0.8 * sqrt(ddot(e, e))) { level = true; along = one_long(e); }
        at = on(at, e, share);
    }
    *out = (CallLine){at, axis, side, has_round, round, level, along};
    return true;
}
bool call_line_place(CallRead *r, const RBoneRecipes *bones, Text said_, uint32_t deep, CallLine *out) {
    Text name = said_, turn, off, part; double round = 0., share = 0.;
    if (said_.n && memchr(said_.p, '^', said_.n)) return WHY(r, "%s: ^ is how far off in the world's axes while a bone moves: in a clip, a picture or an effect. On the body as it stands say +", quoted(r->m, said_));
    bool has_round = call_split(&name, '@', &turn);
    if (has_round && !call_real_in(turn, &round)) return WHY(r, "%s: after the @ go degrees round the bone, 0 in front, 90 outside, 180 behind", quoted(r->m, said_));
    bool has_off = call_split(&name, '+', &off);
    if (call_split(&name, ':', &part) && !real_tight(part, &share)) return WHY(r, "%s: after the : goes how far along the bone, such as 0.5", quoted(r->m, said_));
    if (!stood(r, bones, name, share, has_round, round, deep, out)) return false;
    if (has_off) {
        double v[3] = {0}, x; size_t n = 0; Text one, rest = off; bool more = true;
        while (more) { one = rest; more = call_split(&one, ',', &rest); if (call_real_in(one, &x)) { if (n < 3) v[n] = x; n++; } }
        if (n != 3) return WHY(r, "%s: after the + go three numbers, in metres", quoted(r->m, said_));
        out->at = on(out->at, d3(v[0], v[1], v[2]), 1.);
    }
    return true;
}
/// The way out of a bone at so many degrees: 0 the front (of a foot, its top), 90 outside.
static D3 way(D3 axis, double side, double degrees) {
    D3 front = on(d3(0., -1., 0.), axis, -ddot(d3(0., -1., 0.), axis));
    if (ddot(front, front) < 0.1) front = on(d3(0., 0., 1.), axis, -ddot(d3(0., 0., 1.), axis));
    front = one_long(front);
    D3 out = dcross(axis, front);
    if (out.c[0] * side + out.c[2] * 1e-3 < 0.) out = d3(-out.c[0], -out.c[1], -out.c[2]);
    double a = radians(degrees), si = sin(a), co = cos(a); D3 o;
    for (int k = 0; k < 3; k++) o.c[k] = front.c[k] * co + out.c[k] * si;
    return o;
}
static double round_of(const CallLine *p) { return p->has_round ? p->round : 0.; }
static RReal6 both(D3 a, D3 d) { return (RReal6){{a.c[0], a.c[1], a.c[2], d.c[0], d.c[1], d.c[2]}}; }
static RReal6 rounded(RReal6 a) { for (int k = 0; k < 6; k++) a.c[k] = round(a.c[k] * 1e5) / 1e5; return a; }
bool call_line_look(CallRead *r, const RBoneRecipes *bones, Text said_, RReal6 *out) {
    CallLine p;
    if (!call_line_place(r, bones, said_, 0, &p)) return false;
    *out = both(p.at, way(p.axis, p.side, round_of(&p)));
    return true;
}
bool call_line_says(CallRead *r, const RBoneRecipes *bones, const char *name, D3 p, const char **out) {
    CallLine a, b; char share_[REAL_ROOM], round_[REAL_ROOM];
    if (!call_line_place(r, bones, recipe_words(rig_words(r->m, "%s:0@0", name)), 0, &a) || !call_line_place(r, bones, recipe_words(rig_words(r->m, "%s:1@0", name)), 0, &b)) return false;
    const D3 e = dsub(b.at, a.at);
    const double along = ddot(e, a.axis);
    if (fabs(along) < 1e-6) return false;
    const double share = round(ddot(dsub(p, a.at), a.axis) / along * 1e3) / 1e3;
    const D3 off = dsub(p, on(a.at, e, share));
    const double turn = atan2(ddot(off, way(a.axis, a.side, 90.)), ddot(off, way(a.axis, a.side, 0.))) * (180. / 3.14159265358979323846264338327950288);
    size_t n = real_text(share, share_), k = real_text(round(turn * 10.) / 10., round_);
    if (n > 2 && !memcmp(share_ + n - 2, ".0", 2)) n -= 2;
    if (k > 2 && !memcmp(round_ + k - 2, ".0", 2)) k -= 2;
    *out = rig_words(r->m, "%s:%.*s@%.*s", name, (int)n, share_, (int)k, round_);
    return true;
}
typedef struct { NearAsk near; const RBoneRecipes *bones; } Asked;
static bool ask_look(void *of, Mem *m, const char *at, D3 *from, D3 *to, const char **why) {
    const Asked *a = of; RReal6 l; CallRead r = {m, a->near, NULL};
    if (!call_line_look(&r, a->bones, recipe_words(at), &l)) { *why = r.why; return false; }
    *from = d3(l.c[0], l.c[1], l.c[2]); *to = d3(l.c[3], l.c[4], l.c[5]);
    return true;
}
PlaceAsk call_line_ask(CallRead *r, const RBoneRecipes *bones) { size_t cap = 0; Asked *a = mem_grow(r->m, NULL, &cap, 1, sizeof *a); *a = (Asked){r->near, bones}; return (PlaceAsk){a, ask_look}; }
bool call_line_at(Star *s, const RBoneRecipes *bones, Text said_, CallLine *out) {
    CallRead r = {store(s)->m, call_near(s), NULL};
    if (BAD) return false;
    if (call_line_place(&r, bones, said_, 0, out)) return true;
    star_fail(s, "%s", r.why);
    return false;
}

// ---- lines
typedef struct { double c[7]; } Seven;
LIST(Seven, Sevens);
static const double LEAP = 0.0305;                       // farther than this between two looks of a line, in metres, is from one bone to another
void call_line_through(Mem *m, const CallCorner *p, size_t n, CallLooked *out) {
    Sevens all = {0}; D3s outs = {0};
    // Round every bone the same way, and along each the way the one before went: a back goes up and a thigh down, and halfway between those
    // two would be no way at all.
    for (size_t i = 0; i < n; i++) {
        const CallLine *q = &p[i].p; double r = round_of(q) * q->side;
        Seven v = {{q->at.c[0], q->at.c[1], q->at.c[2], q->axis.c[0], q->axis.c[1], q->axis.c[2], r}};
        PUSH(m, all, v); PUSH(m, outs, way(q->axis, q->side, round_of(q)));
    }
    for (size_t i = 1; i < n; i++) {
        double same = 0.; Seven *q = &AT(all, i); const Seven *b = &AT(all, i - 1);
        for (int k = 3; k < 6; k++) same += q->c[k] * b->c[k];
        if (same < 0.) for (int k = 3; k < 6; k++) q->c[k] = -q->c[k];
    }
    for (size_t i = 0; i + 1 < n; i++) {
        // From an arm to a chest, degrees round what lies between two bones mean nothing: it goes straight over the skin there, which is known
        // only where it is laid (rig/panel.rs, LEAP).
        const Seven *a = &AT(all, i), *b = &AT(all, i + 1); double same = 0.; D3 by = dsub(p[i + 1].p.at, p[i].p.at);
        for (int k = 3; k < 6; k++) same += a->c[k] * b->c[k];
        bool apart = same < 0.94 && ddot(AT(outs, i), AT(outs, i + 1)) > 0.2; double far = sqrt(ddot(by, by));
        size_t steps = apart && far > LEAP ? 1 : (size_t)whole(within(ceil(most(far / 0.03, fabs(b->c[6] - a->c[6]) / 10.)), 2., 72.));
        const Seven *g[4] = {&AT(all, i ? i - 1 : 0), a, b, &AT(all, i + 2 < n ? i + 2 : n - 1)};
        for (size_t k = i > 0; k <= steps; k++) {
            double t = (double)k / (double)steps; Seven v;
            for (int j = 0; j < 7; j++) { double w = g[0]->c[j], x = g[1]->c[j], y = g[2]->c[j], z = g[3]->c[j]; v.c[j] = 0.5 * (2. * x + (y - w) * t + (2. * w - 5. * x + 4. * y - z) * t * t + (3. * x - w - 3. * y + z) * t * t * t); }
            PUSH(m, *out, rounded(both(d3(v.c[0], v.c[1], v.c[2]), way(one_long(d3(v.c[3], v.c[4], v.c[5])), 1., v.c[6]))));
        }
    }
}
void call_line_ring(Mem *m, const CallLine *p, double tilt, double turn, CallLooked *out) {
    const D3 axis = p->level ? p->along : p->axis;
    for (int k = 0; k <= 48; k++) {
        double a = (double)(k % 48) * 7.5;
        PUSH(m, *out, rounded(both(on(p->at, axis, tilt * cos(radians(a - turn))), way(axis, p->side, a))));
    }
}
CallLooked call_line_other(Mem *m, const CallLooked *l) {
    CallLooked o = {0};
    for (size_t i = 0; i < l->n; i++) { RReal6 p = l->p[i]; p.c[0] = -p.c[0]; p.c[3] = -p.c[3]; PUSH(m, o, p); }
    return o;
}

// ---- the seams
/// LINE: bone, how far along it, degrees round it, and metres up from there on a body 1.8 m tall, on both sides. MIDDLE: the same in the middle
/// of the body, once. ROUND: how far along it, metres up from there, how much farther along it is on one side, and which side, in degrees. FACE:
/// round the face: metres up from the head's bone to its middle, half its height, and degrees to each side. OVER: over the head, from the front
/// to the back (`along`) or from ear to ear; degrees from and to.
typedef struct { const char *bone; double share, round, up; } Pass;
typedef struct { enum { NO_SEAM, LINE, MIDDLE, ROUND, FACE, OVER } is; Pass p[10]; double a, b; bool along; } Sewn;
#define L_(...) {.is = LINE, .p = {__VA_ARGS__}}
#define M_(...) {.is = MIDDLE, .p = {__VA_ARGS__}}
#define R_(bone, share, up, tilt, turn) {.is = ROUND, .p = {{bone, share, 0., up}}, .a = tilt, .b = turn}
static const struct { const char *name; Sewn of[2]; } SEAMS[] = {
    {"centre_front", {M_({"neck_01", 0., 0., -0.02}, {"spine_05", 0., 0., 0.}, {"spine_03", 0., 0., 0.}, {"spine_01", 0., 0., 0.}, {"pelvis", 0., 0., -0.07})}},
    {"centre_back", {M_({"neck_01", 0., 180., 0.}, {"spine_05", 0., 180., 0.}, {"spine_03", 0., 180., 0.}, {"spine_01", 0., 180., 0.}, {"pelvis", 0., 180., -0.06})}},
    {"princess", {L_({"spine_05", 0., 56., 0.05}, {"spine_04", 0., 40., 0.06}, {"spine_04", 0., 33., -0.01}, {"spine_02", 0., 34., 0.02}, {"pelvis", 0., 42., 0.02}, {"thigh_l", 0.18, 12., 0.}, {"thigh_l", 0.6, 16., 0.}, {"calf_l", 0.05, 30., 0.}, {"calf_l", 0.5, 60., 0.}, {"calf_l", 0.92, 80., 0.})}},
    {"princess_back", {L_({"spine_05", 0., 128., 0.04}, {"spine_04", 0., 148., 0.}, {"spine_02", 0., 154., 0.}, {"pelvis", 0., 146., 0.02}, {"thigh_l", 0.1, 172., 0.})}},
    {"side", {L_({"spine_04", 0., 88., 0.05}, {"spine_02", 0., 90., 0.}, {"pelvis", 0., 90., 0.}, {"thigh_l", 0.12, 90., 0.}, {"thigh_l", 0.6, 90., 0.}, {"calf_l", 0., 92., 0.}, {"calf_l", 0.5, 96., 0.}, {"calf_l", 0.92, 96., 0.})}},
    {"yoke", {L_({"neck_01", 0., 62., -0.035}, {"spine_05", 0., 34., 0.03}, {"spine_04", 0., 0., 0.045})}},
    {"bust", {L_({"spine_04", 0., 0., 0.012}, {"spine_04", 0., 30., -0.02}, {"spine_04", 0., 62., -0.005}, {"spine_04", 0., 92., 0.055})}},
    {"chevron", {L_({"spine_03", 0., 92., 0.05}, {"spine_02", 0., 48., 0.05}, {"spine_02", 0., 0., -0.05})}},
    {"basque", {L_({"spine_02", 0., 92., 0.}, {"spine_01", 0., 48., 0.02}, {"pelvis", 0., 0., -0.03})}},
    {"waist", {R_("spine_02", 0., 0.02, -0.012, 0.)}},
    {"belt", {R_("pelvis", 0., 0.045, -0.02, 0.)}},
    {"hips", {L_({"pelvis", 0., 92., 0.06}, {"pelvis", 0., 48., 0.}, {"pelvis", 0., 14., -0.07})}},
    {"neck", {R_("neck_01", 0., 0.042, -0.03, 0.)}},
    {"collar", {R_("neck_01", 0., 0.018, -0.038, 0.)}},
    {"throat", {R_("neck_01", 0., 0.072, -0.022, 0.)}},
    {"armhole", {R_("upperarm_l", 0.27, 0., 0.045, -90.)}},
    {"sleeve", {L_({"upperarm_l", 0.12, 75., 0.}, {"upperarm_l", 0.6, 70., 0.}, {"lowerarm_l", 0., 62., 0.}, {"lowerarm_l", 0.5, 66., 0.}, {"lowerarm_l", 0.94, 78., 0.})}},
    {"forearm", {L_({"lowerarm_l", 0.08, -20., 0.}, {"lowerarm_l", 0.45, 18., 0.}, {"lowerarm_l", 0.92, 56., 0.}), L_({"lowerarm_l", 0.08, 150., 0.}, {"lowerarm_l", 0.45, 122., 0.}, {"lowerarm_l", 0.92, 96., 0.})}},
    {"elbow", {R_("upperarm_l", 0.9, 0., 0.012, 0.), R_("lowerarm_l", 0.12, 0., 0.012, 0.)}},
    {"cuff", {R_("lowerarm_l", 0.7, 0., 0.02, 0.)}},
    {"wrist", {R_("lowerarm_l", 0.94, 0., 0., 0.)}},
    {"thigh", {R_("thigh_l", 0.24, 0., -0.03, 60.)}},
    {"stocking", {R_("thigh_l", 0.38, 0., 0.015, 0.)}},
    {"knee", {R_("thigh_l", 0.86, 0., 0.014, 0.), R_("calf_l", 0.14, 0., 0.014, 0.)}},
    {"kneecap", {L_({"thigh_l", 0.86, 0., 0.}, {"thigh_l", 0.95, 34., 0.}, {"calf_l", 0.03, 38., 0.}, {"calf_l", 0.14, 0., 0.}, {"calf_l", 0.03, -38., 0.}, {"thigh_l", 0.95, -34., 0.}, {"thigh_l", 0.86, 0., 0.})}},
    {"shin", {L_({"calf_l", 0.14, 0., 0.}, {"calf_l", 0.5, 0., 0.}, {"calf_l", 0.94, 0., 0.})}},
    {"calf", {R_("calf_l", 0.3, 0., 0.02, 0.)}},
    {"ankle", {R_("calf_l", 0.94, 0., 0., 0.)}},
    {"hood", {{.is = FACE, .p = {{"head", 0., 72., 0.13}}, .a = 0.13}}},
    {"face", {{.is = FACE, .p = {{"head", 0., 52., 0.12}}, .a = 0.105}}},
    {"crown", {{.is = OVER, .along = true, .a = 24., .b = 215.}}},
    {"ears", {{.is = OVER, .a = -85., .b = 85.}}},
    {"cheeks", {L_({"head", 0., 10., 0.235}, {"head", 0., 34., 0.17}, {"head", 0., 40., 0.11}, {"head", 0., 20., 0.045})}},
    {"brow", {M_({"head", 0., -78., 0.17}, {"head", 0., -38., 0.165}, {"head", 0., 0., 0.14}, {"head", 0., 38., 0.165}, {"head", 0., 78., 0.17})}}};
/// Several at once: a suit's own, and those of what is worn with it.
static const struct { const char *name, *of[14]; } SETS[] = {
    {"suit", {"centre_back", "princess", "princess_back", "side", "bust", "basque", "hips", "neck", "armhole", "sleeve", "wrist", "kneecap", "ankle"}},
    {"bodice", {"princess", "princess_back", "bust", "chevron", "basque", "yoke"}},
    {"sleeves", {"armhole", "sleeve", "forearm", "elbow", "wrist"}},
    {"legs", {"hips", "side", "thigh", "knee", "kneecap", "shin", "ankle"}},
    {"head", {"hood", "crown", "ears", "cheeks"}}};

bool call_line_is_ring(Text name) {
    for (size_t i = 0; i < COUNT(SEAMS); i++) if (recipe_is(name, SEAMS[i].name)) return SEAMS[i].of[0].is == ROUND && (SEAMS[i].of[1].is == ROUND || SEAMS[i].of[1].is == NO_SEAM);
    return false;
}
const char *call_line_names(Star *s) {
    const char *o = "";
    for (size_t i = 0; i < COUNT(SEAMS); i++) o = call_say(s, "%s%s%s", o, i ? ", " : "", SEAMS[i].name);
    for (size_t i = 0; i < COUNT(SETS); i++) o = call_say(s, "%s%s%s", o, i ? ", " : "; or sets of them: ", SETS[i].name);
    return o;
}
double call_size_of(const RFigureRecipe *f) {
    if (f->human) return f->human->height / 1.8;
    for (size_t i = 0; i < f->bones.n; i++) if (recipe_is(f->bones.p[i].name, "head")) { const RSpot *at = &f->bones.p[i].at; return at->is == SPOT_AT && at->at.c[2] > 0.1 ? at->at.c[2] / 1.545 : 1.; }
    return 1.;
}
typedef struct { Star *s; CallRead r; const RBoneRecipes *bones; double tall; } Sewing;
static bool pass(Sewing *w, const Pass *p, CallLine *out) {
    if (!stood(&w->r, w->bones, recipe_words(p->bone), p->share, true, p->round, 0, out)) { star_fail(w->s, "%s", w->r.why); return false; }
    out->at.c[2] += p->up * w->tall;
    return true;
}
static bool sew(Sewing *w, const Sewn *e, CallLookeds *out) {
    Mem *m = w->r.m; CallCorners p = {0}; CallLooked l = {0}; CallCorner one = {0};
    switch (e->is) {
        case NO_SEAM: return true;
        case LINE: case MIDDLE:
            for (size_t i = 0; i < COUNT(e->p) && e->p[i].bone; i++) { if (!pass(w, &e->p[i], &one.p)) return false; PUSH(m, p, one); }
            call_line_through(m, p.p, p.n, &l);
            if (e->is == LINE) PUSH(m, *out, call_line_other(m, &l));
            break;
        case ROUND: {
            size_t n = strlen(e->p->bone);
            if (!pass(w, e->p, &one.p)) return false;
            call_line_ring(m, &one.p, e->a * w->tall, e->b, &l);
            if (!strcmp(e->p->bone + n - 2, "_l")) PUSH(m, *out, call_line_other(m, &l));
            break;
        }
        case FACE: for (int k = 0; k <= 48; k++) {
            double a = radians((double)(k % 48) * 7.5), si = sin(a), co = cos(a), wide_ = e->p->round; Pass at = {"head", 0., wide_ * si, e->p->up + e->a * co};
            if (!pass(w, &at, &one.p)) return false;
            PUSH(m, l, both(one.p.at, way(one.p.axis, one.p.side, wide_ * si)));
        } break;
        case OVER: {
            Pass at = {"head", 0., 0., 0.13};
            if (!pass(w, &at, &one.p)) return false;
            for (int k = 0; k <= 40; k++) { double a = radians(e->a + (e->b - e->a) * (double)k / 40.), si = sin(a), co = cos(a); PUSH(m, l, both(one.p.at, e->along ? d3(0., -co, si) : d3(si, 0., co))); }
        }
    }
    PUSH(m, *out, l);
    return true;
}
void call_line_seams(Star *s, const RFigureRecipe *f, const RTexts *asked, CallLookeds *out) {
    Sewing w = {s, {store(s)->m, call_near(s), NULL}, &f->bones, call_size_of(f)}; bool had[COUNT(SEAMS)] = {0};
    for (size_t i = 0; i < asked->n; i++) {
        const char *const *of = NULL; Text a = asked->p[i];
        for (size_t k = 0; k < COUNT(SETS); k++) if (recipe_is(a, SETS[k].name)) of = SETS[k].of;
        for (size_t j = 0; of ? j < COUNT(SETS->of) && of[j] : !j; j++) {
            Text n = of ? recipe_words(of[j]) : a; size_t k = 0;
            while (k < COUNT(SEAMS) && !recipe_is(n, SEAMS[k].name)) k++;
            if (k == COUNT(SEAMS)) {
                const char *all[COUNT(SEAMS) + COUNT(SETS)], *near;
                for (size_t x = 0; x < COUNT(all); x++) all[x] = x < COUNT(SEAMS) ? SEAMS[x].name : SETS[x - COUNT(SEAMS)].name;
                near = star_nearest(s, n, all, COUNT(all));
                if (near) star_fail(s, "no seam %q; did you mean %q?", n, recipe_words(near)); else star_fail(s, "no seam %q; there are %s", n, call_line_names(s));
                return;
            }
            if (had[k]) continue;
            had[k] = true;
            for (int x = 0; x < 2; x++) if (!sew(&w, &SEAMS[k].of[x], out)) return;
        }
    }
}
