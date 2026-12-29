// cave.dungeon(): a plan in letters, a letter a bay, or one drawn from a seed. A piece is made once and stands wherever the plan has it (c/cave/crypt.c).
#include "call/in.h"
#include "call/house.h"

enum { BAYS = 64 };
typedef struct { char is; int level; bool seen; } Cell;           // `level`: how many stairs down its floor is; a stair's own is that of its upper end
typedef struct { Cell *c; int wide, high; double bay, up, drop, age; uint64_t seed; Text name; } Plan;
typedef struct { char is; D3 at; } Spotted;
typedef struct { Spotted *p; size_t n, cap; } Spots;
typedef struct { Text name; RTexts names, rows; Spots spots; D3s lamps; } Dungeon;
static const int DX[4] = {0, 1, 0, -1}, DY[4] = {1, 0, -1, 0};    // north, east, south, west: +y, +x, -y, -x
static const double YAW[4] = {0., -90., 180., 90.};               // of a wall there, whose face looks to -y

static Cell *cell(const Plan *p, int x, int y) { static Cell rock = {.is = '#'}; return x < 0 || y < 0 || x >= p->wide || y >= p->high ? &rock : &p->c[y * p->wide + x]; }     // y from the south
static bool open_(char c) { return c != '#'; }
/// Which way a stair goes down, 4: it is none.
static int apart_(int a, int b) { return a < b ? b - a : a - b; }
static int down_of(char c) { return c == '^' ? 0 : c == '>' ? 1 : c == 'v' ? 2 : c == '<' ? 3 : 4; }
static bool passage(char c) { return c == 'D' || c == 'G'; }
static D3 middle(const Plan *p, int x, int y, int level) { return d3(((double)x - (p->wide - 1) / 2.) * p->bay, ((double)y - (p->high - 1) / 2.) * p->bay, -p->drop * level); }
static const char *where(Star *s, const Plan *p, int x, int y) { return call_say(s, "row %d, letter %d", p->high - y, x + 1); }

/// The rows as they are said, the first the northernmost.
static bool read(Star *s, Val v, Plan *p) {
    static const char WHAT[] = "cave.dungeon() `plan`, its rows as a list of texts"; const Val *rows; size_t n = 0; RTexts all = {0}; size_t wide = 0;
    if (is_text(v)) { const Text t = said(v); size_t from = 0; for (size_t i = 0; i <= t.n; i++) if (i == t.n || t.p[i] == '\n') { if (i > from) ADD(all, ((Text){t.p + from, i - from})); from = i + 1; } }
    else { if (!star_a_list(s, v, WHAT, &rows, &n)) return false; for (size_t i = 0; i < n; i++) { if (!is_text(rows[i])) { star_fail(s, "%s, not %v", WHAT, rows[i]); return false; } ADD(all, said(rows[i])); } }
    for (size_t i = 0; i < all.n; i++) wide = all.p[i].n > wide ? all.p[i].n : wide;
    if (!all.n || !wide || all.n > BAYS || wide > BAYS) { star_fail(s, "a plan has 1 to %i rows of 1 to %i letters, not %i of %i", (int64_t)BAYS, (int64_t)BAYS, (int64_t)all.n, (int64_t)wide); return false; }
    p->wide = (int)wide; p->high = (int)all.n; p->c = star_room(s, wide * all.n * sizeof *p->c);
    for (int y = 0; y < p->high; y++) for (int x = 0; x < p->wide; x++) {
        const Text t = all.p[p->high - 1 - y]; const char c = (size_t)x < t.n ? t.p[x] : '#';
        if (!(c == ' ' || (c >= 'a' && c <= 'z') || strchr("#.EDGC<>^~", c)) || !c) { star_fail(s, "%q in %s of the plan is no letter of one: # rock, . floor, E the way in, D door, G gate, C prison cell, > < ^ v a stair that goes down that way, ~ a channel, any other small letter a floor with that name", ((Text){&t.p[x], 1}), recipe_words(where(s, p, x, y))); return false; }
        p->c[y * p->wide + x] = (Cell){.is = c == ' ' ? '#' : c};
    }
    return true;
}
/// Whether one gets from a bay to the one beside it: not through a stair's side.
static bool joined(const Plan *p, int x, int y, int d) {
    const Cell *a = cell(p, x, y), *b = cell(p, x + DX[d], y + DY[d]); const int s = down_of(a->is), t = down_of(b->is);
    return open_(a->is) && open_(b->is) && (s == 4 || s % 2 == d % 2) && (t == 4 || t % 2 == d % 2);
}
/// Its floors, from the way in on. False: told.
static bool levelled(Star *s, Plan *p) {
    int *queue = star_room(s, (size_t)(p->wide * p->high) * 2 * sizeof *queue), n = 0, first = -1;
    for (int k = 0; k < p->wide * p->high; k++) if (open_(p->c[k].is) && (first < 0 || (p->c[k].is == 'E' && p->c[first].is != 'E'))) first = k;
    if (first < 0) { star_fail(s, "that plan is all rock"); return false; }
    p->c[first].seen = true; queue[n++] = first;
    for (int i = 0; i < n; i++) {
        const int x = queue[i] % p->wide, y = queue[i] / p->wide; const Cell *a = cell(p, x, y); const int ad = down_of(a->is);
        for (int d = 0; d < 4; d++) {
            if (!joined(p, x, y, d)) continue;
            Cell *b = cell(p, x + DX[d], y + DY[d]); const int bd = down_of(b->is), at = a->level + (ad == d), to = bd == 4 ? at : bd == d ? at : at - 1;
            if (!b->seen) { b->seen = true; b->level = to; queue[n++] = (y + DY[d]) * p->wide + x + DX[d]; }
            else if (b->level != to) { star_fail(s, "%s and %s of the plan lie beside each other, and by its stairs their floors are %g metres apart: rock between them, or a stair less", recipe_words(where(s, p, x, y)), recipe_words(where(s, p, x + DX[d], y + DY[d])), fabs((b->level - to) * p->drop)); return false; }
        }
    }
    for (int y = 0; y < p->high; y++) for (int x = 0; x < p->wide; x++) {
        const Cell *a = cell(p, x, y); const int down = down_of(a->is);
        if (!open_(a->is)) continue;
        for (int d = 0; d < 4 && down < 4; d++) if (d % 2 != down % 2 && open_(cell(p, x + DX[d], y + DY[d])->is)) { star_fail(s, "the stair in %s of the plan has walls: rock at both its sides, and floor before and after it", recipe_words(where(s, p, x, y))); return false; }
        if (passage(a->is)) { const bool ns = joined(p, x, y, 0) && joined(p, x, y, 2), ew = joined(p, x, y, 1) && joined(p, x, y, 3); if (ns == ew) { star_fail(s, "the %s in %s of the plan is in a passage: floor at two sides across from each other, rock at the others", recipe_words(a->is == 'D' ? "door" : "gate"), recipe_words(where(s, p, x, y))); return false; } }
        if (!a->seen) ADD(store(s)->recipe.warnings, (RWarning){here(s), recipe_words(call_say(s, "%s of the plan is not reached from its way in", where(s, p, x, y))), T("floor, a door or a stair between them")});
    }
    return true;
}

// ---- drawn from a seed
static void drawn(Star *s, Plan *p, uint32_t rooms, int wide, int high) {
    CallDice d = call_dice(p->seed, 0xD06E); typedef struct { int x, y, w, h; } Rect; Rect r[24]; uint32_t n = 0;
    p->wide = wide; p->high = high; p->c = star_room(s, (size_t)(wide * high) * sizeof *p->c);
    for (int i = 0; i < wide * high; i++) p->c[i] = (Cell){.is = '#'};
    #define AT_(x, y) p->c[(y) * wide + (x)].is
    for (int k = 0; k < 400 && n < rooms; k++) {
        const double a = call_next(&d), b = call_next(&d), c = call_next(&d), e = call_next(&d); Rect q = {.w = 2 + (int)(a * 2.), .h = 2 + (int)(b * 2.)}; bool free = true;
        q.x = 1 + (int)(c * (wide - q.w - 1)); q.y = 1 + (int)(e * (high - q.h - 1));
        if (q.x + q.w > wide - 1 || q.y + q.h > high - 1) continue;
        for (uint32_t i = 0; i < n; i++) free &= q.x > r[i].x + r[i].w + 1 || r[i].x > q.x + q.w + 1 || q.y > r[i].y + r[i].h + 1 || r[i].y > q.y + q.h + 1;
        if (!free) continue;
        r[n++] = q;
        for (int y = q.y; y < q.y + q.h; y++) for (int x = q.x; x < q.x + q.w; x++) AT_(x, y) = '.';
    }
    // From each to the nearest of those before it, first across and then along.
    for (uint32_t i = 1; i < n; i++) {
        uint32_t best = 0; int far = 9999;
        for (uint32_t k = 0; k < i; k++) { const int l = apart_(r[k].x + r[k].w / 2 - r[i].x - r[i].w / 2, 0) + apart_(r[k].y + r[k].h / 2 - r[i].y - r[i].h / 2, 0); if (l < far) { far = l; best = k; } }
        int x = r[i].x + r[i].w / 2, y = r[i].y + r[i].h / 2; const int tx = r[best].x + r[best].w / 2, ty = r[best].y + r[best].h / 2;
        while (x != tx) { if (AT_(x, y) == '#') AT_(x, y) = '+'; x += x < tx ? 1 : -1; }
        while (y != ty) { if (AT_(x, y) == '#') AT_(x, y) = '+'; y += y < ty ? 1 : -1; }
    }
    // A door where a passage comes out of a room, a gate now and then; cells along a passage.
    for (int y = 1; y < high - 1; y++) for (int x = 1; x < wide - 1; x++) {
        if (AT_(x, y) != '+') continue;
        const bool o[4] = {AT_(x, y + 1) != '#', AT_(x + 1, y) != '#', AT_(x, y - 1) != '#', AT_(x - 1, y) != '#'}, ns = o[0] && o[2] && !o[1] && !o[3], ew = o[1] && o[3] && !o[0] && !o[2]; const double lot = call_next(&d);
        const bool room = ns ? AT_(x, y + 1) == '.' || AT_(x, y - 1) == '.' : ew && (AT_(x + 1, y) == '.' || AT_(x - 1, y) == '.');
        if (room && lot < 0.8) AT_(x, y) = lot < 0.6 ? 'D' : 'G';
    }
    uint32_t cells = 0;
    for (int y = 1; y < high - 1; y++) for (int x = 1; x < wide - 1; x++) {
        const double lot = call_next(&d); int near = 0, by = 0;
        if (AT_(x, y) != '#') continue;
        for (int k = 0; k < 4; k++) { const char c = AT_(x + DX[k], y + DY[k]); near += c != '#'; by += c == '+'; }
        if (near == 1 && by == 1 && lot < 0.5 && cells < 4) { AT_(x, y) = 'C'; cells++; }
    }
    // The way in: the southernmost bay that has rock to its south.
    for (int y = 0, in = 0; y < high && !in; y++) for (int x = 0; x < wide && !in; x++) if (AT_(x, y) == '.' && (!y || AT_(x, y - 1) == '#')) { AT_(x, y) = 'E'; in = 1; }
    for (int i = 0; i < wide * high; i++) if (p->c[i].is == '+') p->c[i].is = '.';
    #undef AT_
}

// ---- made
static void box(Star *s, RHullBoxs *to, double x0, double y0, double z0, double x1, double y1, double z1) { ADD(*to, (RHullBox){d3(x1 - x0, y1 - y0, z1 - z0), xf_move(d3((x0 + x1) / 2., (y0 + y1) / 2., (z0 + z1) / 2.))}); }
static RHullBoxs bodies(Star *s, const char *what, double r, double high, double drop) {
    RHullBoxs o = {0}; const double spring = high - r;
    if (!strcmp(what, "floor")) box(s, &o, -r, -r, -0.4, r, r, 0.);
    else if (!strcmp(what, "wall")) box(s, &o, -r, 0., -0.4, r, 0.4, high);
    else if (!strcmp(what, "vault")) { box(s, &o, -r, -r, high, r, r, high + 0.3); for (int i = 0; i < 4; i++) { const double x = i & 1 ? 1. : -1., y = i & 2 ? 1. : -1.; box(s, &o, least(x * r, x * (r - 0.4)), least(y * r, y * (r - 0.4)), spring, most(x * r, x * (r - 0.4)), most(y * r, y * (r - 0.4)), spring + 0.9); } }
    else if (!strcmp(what, "pier")) { box(s, &o, -0.36, -0.36, -0.1, 0.36, 0.36, 0.2); box(s, &o, -0.25, -0.25, 0.2, 0.25, 0.25, spring); }
    else if (!strcmp(what, "doorway")) { box(s, &o, -r, -0.28, -0.1, -0.62, 0.28, high); box(s, &o, 0.62, -0.28, -0.1, r, 0.28, high); box(s, &o, -0.62, -0.28, 2.0, 0.62, 0.28, high); }
    else if (!strcmp(what, "bars")) { box(s, &o, -r, -0.04, -0.1, -0.46, 0.04, high); box(s, &o, 0.46, -0.04, -0.1, r, 0.04, high); box(s, &o, -0.46, -0.04, 1.98, 0.46, 0.04, high); }
    else if (!strcmp(what, "channel")) { box(s, &o, -r, -r, -0.6, -0.62, r, 0.02); box(s, &o, 0.62, -r, -0.6, r, r, 0.02); box(s, &o, -0.62, -r, -0.8, 0.62, r, -0.42); }
    else if (!strcmp(what, "stairs")) {
        const double n = most(round(drop / 0.185), 1.), rise = drop / n, go = 2. * r / n;
        for (double i = 0.; i < n; i += 1.) box(s, &o, -r, -r + go * i, -rise * (i + 1.) - 0.5, r, -r + go * (i + 1.), -rise * (i + 1.));
        box(s, &o, -r - 0.3, -r, -drop - 0.4, -r, r, high); box(s, &o, r, -r, -drop - 0.4, r + 0.3, r, high);
        const Xf tilt = xf_at(d3(0., 0., high - drop / 2. + 0.12), d3(atan2(-drop, 2. * r) * 57.29577951308232, 0., 0.));
        ADD(o, (RHullBox){d3(2. * r, hypot(2. * r, drop), 0.2), tilt});
    }
    return o;
}
typedef struct { const char *what, *called; RReal4s at; } Made;
typedef struct { Made p[24]; size_t n; } All;
static void put(Star *s, All *all, const char *what, const char *called, D3 at, double yaw) {
    size_t i = 0;
    while (i < all->n && strcmp(all->p[i].called, called)) i++;
    if (i == all->n) { if (all->n == COUNT(all->p)) give_up("more kinds of a dungeon's pieces than there are"); all->p[all->n++] = (Made){.what = what, .called = called}; }
    ADD(all->p[i].at, (RReal4){{at.c[0], at.c[1], at.c[2], yaw}});
}
static D3 beside(D3 at, double yaw, double x, double y, double z) { const double a = yaw * 0.017453292519943295; return d3(at.c[0] + cos(a) * x - sin(a) * y, at.c[1] + sin(a) * x + cos(a) * y, at.c[2] + z); }
static Json turning(Star *s) {
    JsonOut o = json_out(store(s)->m, false); Json j = {0}; JsonWrong w;
    json_open(&o, '{'); json_key(&o, "axis"); json_open(&o, '['); json_real(&o, 0.); json_real(&o, 0.); json_real(&o, 1.); json_close(&o, ']'); json_key(&o, "turns"); json_real(&o, 100.); json_close(&o, '}');
    if (!json_read(store(s)->m, o.to.p, o.to.n, &j, &w)) give_up("a hinge that cannot be written");
    return j;
}
void call_room_stood(Star *s, Text name, const char *what, const char *kind, uint64_t seed, const RReal4s *at);      // room.c

static Text show_dungeon(Star *s, Val v) { const Dungeon *d = v.host->of; return recipe_words(call_say(s, "cave.dungeon(%.*s, %zu assets)", (int)d->name.n, d->name.p, d->names.n)); }
static Val triple(Star *s, D3 v) { return star_tuple(s, (const Val[]){star_num(v.c[0]), star_num(v.c[1]), star_num(v.c[2])}, 3); }
static Val texts(Star *s, const RTexts *t) { Val *p = star_room(s, (t->n + 1) * sizeof *p); for (size_t i = 0; i < t->n; i++) p[i] = star_text(s, t->p[i]); return star_list(s, p, t->n); }
static Val attr_dungeon(Star *s, Val v, Text name) {
    const Dungeon *d = v.host->of;
    if (recipe_is(name, "names")) return texts(s, &d->names);
    if (recipe_is(name, "plan")) return texts(s, &d->rows);
    if (recipe_is(name, "lamps")) { Val *p = star_room(s, (d->lamps.n + 1) * sizeof *p); for (size_t i = 0; i < d->lamps.n; i++) p[i] = triple(s, d->lamps.p[i]); return star_list(s, p, d->lamps.n); }
    return (Val){0};
}
CALL(dungeon_at) {
    UNUSED_;
    const Dungeon *d = self.host->of; const Text n = said(a[0]); const char *all = "";
    for (size_t i = 0; i < d->spots.n; i++) if (n.n == 1 && d->spots.p[i].is == n.p[0]) return triple(s, d->spots.p[i].at);
    for (size_t i = 0; i < d->spots.n; i++) all = call_say(s, "%s%s%c", all, i ? ", " : "", d->spots.p[i].is);
    STOP("at(): the plan has no floor named %v; there is %s", a[0], d->spots.n ? all : "none: a small letter in the plan names one");
}
static const Param NAME[] = {{"name", P_ANY}};
static const Native ON_DUNGEON[] = {{"at", dungeon_at, PARAMS(NAME), NULL, NULL}};
static const HostType DUNGEON = {.name = "dungeon", .methods = ON_DUNGEON, .n = COUNT(ON_DUNGEON), .attr = attr_dungeon, .show = show_dungeon};

Val call_dungeon(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "cave.dungeon", 1, "name", "plan", "seed", "rooms", "size", "bay", "high", "drop", "age", "open", "lamps", "dress");
    Plan p = {0}; Dungeon made = {.name = text(&b, "name", "")}; All all = {0};
    if (BAD) return WRONG_;
    for (size_t i = 0; i < made.name.n; i++) { const char c = made.name.p[i]; if (!((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_')) star_fail(s, "%s is a file name: letters, digits and _, not %q", call_what(&b, "name"), made.name); }
    if (!BAD && !made.name.n) star_fail(s, "%s is a file name, and there is none", call_what(&b, "name"));
    p.name = made.name; p.seed = call_seeded(&b); p.bay = real(&b, "bay", 3.); p.up = real(&b, "high", p.bay / 2. + 1.7); p.drop = real(&b, "drop", p.bay * 0.55); p.age = call_share(&b, "age", 0.4);
    if (BAD) return WRONG_;
    if (!among(p.bay, 2.4, 6.)) STOP("%s is how wide one letter of the plan is, 2.4 to 6 metres, not %g", call_what(&b, "bay"), p.bay);
    if (!among(p.up, p.bay / 2. + 1.3, p.bay / 2. + 5.)) STOP("%s is how high its vaults are in their middle; over bays of %g metres that is %g to %g, not %g", call_what(&b, "high"), p.bay, p.bay / 2. + 1.3, p.bay / 2. + 5., p.up);
    if (!among(p.drop, 0.3, p.bay * 0.8)) STOP("%s is how far one stair goes down, 0.3 to %g metres in a bay of %g, not %g", call_what(&b, "drop"), p.bay * 0.8, p.bay, p.drop);
    const double apart = real(&b, "lamps", 6.), ajar = call_share(&b, "open", 0.3), r = p.bay / 2.; const bool dress = flag(&b, "dress", true);
    if (has(&b, "plan")) { if (!read(s, got(&b, "plan"), &p)) return WRONG_; }
    else {
        const uint32_t rooms = count(&b, "rooms", 4, 1); D2 size = {{13., 11.}};
        if (has(&b, "size")) size = vec2(s, got(&b, "size"), call_what(&b, "size"));
        if (BAD) return WRONG_;
        if (rooms > 20 || !among(size.c[0], 5., BAYS) || !among(size.c[1], 5., BAYS)) STOP("a dungeon of its own has 1 to 20 rooms on 5 to %i bays each way, not %i on %g by %g", (int64_t)BAYS, (int64_t)rooms, size.c[0], size.c[1]);
        drawn(s, &p, rooms, (int)size.c[0], (int)size.c[1]);
    }
    if (!levelled(s, &p)) return WRONG_;
    CallDice d = call_dice(p.seed, 0xBA7); RReal4s torches = {0}, straw = {0}, chains = {0};
    static const char *const WALLS[] = {"Wall1", "Wall2", "Wall3"}, *const FLOORS[] = {"Floor1", "Floor2"}, *const VAULTS[] = {"Vault1", "Vault2"};
    for (int y = 0; y < p.high; y++) for (int x = 0; x < p.wide; x++) {
        const Cell *c = cell(&p, x, y); const D3 at = middle(&p, x, y, c->level); const int down = down_of(c->is);
        const double lot = call_next(&d), lot2 = call_next(&d);
        if (!open_(c->is)) continue;
        if (c->is == 'E' || (c->is >= 'a' && c->is <= 'z' && c->is != 'v')) ADD(made.spots, (Spotted){c->is, at});
        if (down < 4) { put(s, &all, "stairs", "Stairs", at, YAW[down]); continue; }
        if (c->is == '~') { const double yaw = cell(&p, x + 1, y)->is == '~' || cell(&p, x - 1, y)->is == '~' ? 90. : 0.; put(s, &all, "channel", "Channel", at, yaw); put(s, &all, "water", "Water", at, yaw); }
        else put(s, &all, "floor", FLOORS[lot < 0.5], at, 90. * floor(lot2 * 4.));
        put(s, &all, "vault", VAULTS[lot2 < 0.5], at, 90. * floor(lot * 4.));
        bool in = c->is == 'E';
        // Its way in is to the south where that is rock, else wherever it is.
        static const int FIRST[4] = {2, 3, 1, 0};
        for (int k = 0; k < 4; k++) {
            const int q = FIRST[k]; const Cell *n = cell(&p, x + DX[q], y + DY[q]); const D3 edge = d3(at.c[0] + DX[q] * r, at.c[1] + DY[q] * r, at.c[2]); const double pick = call_next(&d), pick2 = call_next(&d);
            if (!open_(n->is)) {
                if (in) { put(s, &all, "doorway", "Doorway", beside(edge, YAW[q], 0., 0.25, 0.), YAW[q]); in = false; continue; }
                put(s, &all, "wall", WALLS[(int)(pick * 3.)], edge, YAW[q]);
                bool dark = apart > 0. && c->is != 'C' && !passage(c->is);
                for (size_t i = 0; i < torches.n; i++) dark &= hypot(torches.p[i].c[0] - edge.c[0], torches.p[i].c[1] - edge.c[1]) >= apart || fabs(torches.p[i].c[2] - at.c[2] - 1.55) > 1.;
                if (dark) { ADD(torches, ((RReal4){{edge.c[0], edge.c[1], edge.c[2] + 1.55, YAW[q]}})); ADD(made.lamps, beside(edge, YAW[q], 0., -0.18, 2.1)); }
                if (dress && c->is == 'C' && pick2 < 0.5) ADD(chains, ((RReal4){{edge.c[0], edge.c[1], edge.c[2] + 0.75, YAW[q]}}));
            } else if (c->is == 'C' && n->is != 'C') {
                put(s, &all, "bars", "Bars", edge, YAW[q]);
                put(s, &all, "wicket", "Wicket", beside(edge, YAW[q], -0.46 + 0.02, 0., 0.), YAW[q] + 100. * ajar);
            }
        }
        if (dress && c->is == 'C') ADD(straw, ((RReal4){{at.c[0] + (lot - 0.5) * 0.8, at.c[1] + (lot2 - 0.5) * 0.8, at.c[2] + 0.005, lot * 360.}}));
        if (passage(c->is)) {
            const double yaw = joined(&p, x, y, 0) ? 0. : 90.;
            put(s, &all, "doorway", "Doorway", at, yaw);
            put(s, &all, c->is == 'D' ? "door" : "gate", c->is == 'D' ? "Door" : "Gate", beside(at, yaw, -0.62, 0., 0.), yaw + 100. * ajar);
        }
    }
    // Piers where bays meet, one at each height there is.
    for (int y = 0; y <= p.high; y++) for (int x = 0; x <= p.wide; x++) {
        int had[4], n = 0;
        for (int k = 0; k < 4; k++) {
            const int cx = x - (k & 1), cy = y - (k >> 1); const Cell *c = cell(&p, cx, cy); const int down = down_of(c->is);
            if (!open_(c->is)) continue;
            // A stair's lower end has the corners that lie its way.
            int l = c->level; bool there = false;
            if (down < 4) l += down == 0 ? y > cy : down == 1 ? x > cx : down == 2 ? y == cy : x == cx;
            for (int i = 0; i < n; i++) there |= had[i] == l;
            if (!there) { had[n++] = l; const D3 at = middle(&p, x, y, l); put(s, &all, "pier", "Pier", d3(at.c[0] - r, at.c[1] - r, at.c[2]), 0.); }
        }
    }
    static const char *const MATS[] = {"Stone", "Flags", "Mortar", "Iron", "Wood", "Water"};
    for (size_t i = 0; i < all.n && !BAD; i++) {
        const Made *o = &all.p[i]; const Text name = recipe_words(call_say(s, "SM_%.*s_%s", (int)p.name.n, p.name.p, o->called)); const bool moves = !strcmp(o->what, "door") || !strcmp(o->what, "gate") || !strcmp(o->what, "wicket"), water = !strcmp(o->what, "water");
        if (call_taken(s, name)) STOP("there is an asset %q already: give this dungeon another name", name);
        RCrypt what = {.what = recipe_words(o->what), .size = d3(p.bay, p.bay, p.up), .drop = p.drop, .age = p.age, .seed = p.seed * 31 + i}; const uint32_t parts = store(s)->help->crypt ? store(s)->help->crypt(what.what) : 1;
        RAssetRecipe one = {.name = name, .span = here(s)}; RDone done = {.collide = {.is = moves ? COLLIDE_BOX : water ? COLLIDE_NO : COLLIDE_BOXES}, .ao = 0.35, .sharp = 40.};
        for (uint8_t k = 0; k < COUNT(MATS); k++) if (parts >> k & 1) { const RShape shape = solid_of(s, (RSolid){.is = SOLID_MODEL, .model = NEW(ROp, (ROp){.is = OP_GROWN, .grown = {.what = {.is = GROWN_KIND_CRYPT, .crypt = what}, .part = k}})}); ADD(one.parts, (RPart){.shape = shape, .mat = recipe_words(MATS[k]), .xf = xf_none(), .uv = recipe_uv(&shape), .uvscale = 1., .span = here(s)}); }
        one.hulls = bodies(s, o->what, r, p.up, p.drop);
        ADD(done.lods, 0.);
        one.done = NEW(RDone, done);
        ADD(store(s)->recipe.assets, one); ADD(made.names, name);
        for (size_t k = 0; k < o->at.n; k++) { const double *q = o->at.p[k].c; ADD(store(s)->recipe.placed, ((RPlaced){.mesh = name, .at = d3(q[0], q[1], q[2]), .rot = d3(0., 0., q[3]), .kind = recipe_words(moves ? "Moves" : water ? "Water" : "Static"), .props = moves ? turning(s) : (Json){.kind = JSON_OBJECT}, .span = here(s)})); }
    }
    #define STOOD(called_, what_, kind_, list) if ((list).n && !BAD) { const Text n_ = recipe_words(call_say(s, "SM_%.*s_%s", (int)p.name.n, p.name.p, called_)); call_room_stood(s, n_, what_, kind_, p.seed, &(list)); ADD(made.names, n_); }
    STOOD("Torch", "lamp", "wall", torches)
    STOOD("Straw", "things", "straw", straw)
    STOOD("Chains", "things", "chains", chains)
    for (int y = p.high; y-- > 0;) { char *row = star_room(s, (size_t)p.wide + 1); for (int x = 0; x < p.wide; x++) row[x] = cell(&p, x, y)->is; row[p.wide] = 0; ADD(made.rows, ((Text){row, (size_t)p.wide})); }
    return BAD ? WRONG_ : star_host(s, &DUNGEON, NEW(Dungeon, made));
}
