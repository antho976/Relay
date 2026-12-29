// Where each piece goes: on a side of a cell, and a whole building from a plan of letters.
#include "kit/in.h"

// ---- one piece on the grid
static const char SIDES[] = "nesw";
static size_t side_of(char c) { const char *p = c ? strchr(SIDES, c) : NULL; return p ? (size_t)(p - SIDES) : 0; }
static const double YAW[4] = {0., -90., 180., 90.};
/// A corner of a cell: 0 where a piece's own x and y begin when it is turned that way, going round.
static void at_corner(D3 *at, double c, size_t k) { static const double X[4] = {0., 0., 1., 1.}, Y[4] = {0., 1., 1., 0.}; at->c[0] += X[k % 4] * c; at->c[1] += Y[k % 4] * c; }
void snug_where(const RSnap *s, size_t piece, double x, double y, double storey, char side, D3 *at, double *yaw) {
    double c = s->size.c[0]; size_t k = side_of(side);
    *at = d3(x * c, y * c, storey * s->size.c[2]); *yaw = YAW[k];
    if (piece >= P_MANY) return;
    switch (snug_piece(piece)->is) {
        case SNUG_WALL: case SNUG_GABLE: case SNUG_END: at_corner(at, c, k + 1); break;                                  // the left end of that side, seen from within
        case SNUG_POST: at_corner(at, c, k + 2); break;
        case SNUG_TOP: at_corner(at, c, k + (piece == P_TOP_OUT || piece == P_TOP_IN || piece == P_TRIM_OUT ? 2 : piece == P_TOP_ROUND || piece == P_TRIM_ROUND ? 0 : 1)); break;
        case SNUG_ALONE: if (piece != P_PILLAR) at_corner(at, c, k + 1); break;
        default: at_corner(at, c, piece == P_RAIL ? k + 1 : k); break;
    }
    if (piece == P_END_RIGHT) { double a = radians(*yaw); at->c[0] += c * cos(a); at->c[1] += c * sin(a); }
}
size_t snug_sided(size_t piece, char side) { return piece == P_FLOOR_ROUND ? piece + side_of(side) : piece; }
/// What goes into a piece: the leaf of its door, the glass of its window. P_MANY: nothing.
size_t snug_filled(Mem *m, const RSnap *s, size_t piece, D3 *at) {
    size_t o = piece == P_WINDOW ? P_PANE : piece == P_WINDOW2 ? P_PANE2 : piece == P_BASE_WINDOW ? P_BASE_PANE : piece == P_DOOR || piece == P_BASE_DOOR ? P_LEAF : P_MANY;
    *at = d3(0., 0., 0.);
    if (o == P_MANY || !snug_has(s->style, o)) return P_MANY;
    if (o == P_LEAF) { RSnap one = *s; one.what = recipe_words(snug_piece(piece)->name); SnugSockets l = snug_sockets(m, &one); for (size_t i = 0; i < l.n; i++) if (!strcmp(l.p[i].name, "DoorLeaf")) *at = l.p[i].at; }
    return o;
}

// ---- a building
typedef struct { Mem *m; const RSnap *s; const SnugPlan *p; SnugPuts *out; int32_t w, h; char *cell; int32_t *high; Rolls d; } Site;
static char at_(const Site *t, int32_t x, int32_t y) { return x < 0 || y < 0 || x >= t->w || y >= t->h ? '.' : t->cell[y * t->w + x]; }
static bool in_(const Site *t, int32_t x, int32_t y) { return at_(t, x, y) != '.'; }
static const int32_t DX[4] = {0, 1, 0, -1}, DY[4] = {1, 0, -1, 0};                  // n e s w
static void put(Site *t, size_t piece, double x, double y, double storey, size_t side) {
    SnugPut o = {.piece = piece}; size_t like = piece < P_MANY ? piece : t->p->likes.p[piece - P_MANY];
    if (!snug_has(t->s->style, like)) return;
    snug_where(t->s, like, x, y, storey, SIDES[side % 4], &o.at, &o.yaw);
    PUSH(t->m, *t->out, o);
    D3 in; size_t fill = snug_filled(t->m, t->s, piece, &in);
    if (fill < P_MANY) { double a = radians(o.yaw); o.piece = fill; o.at = dadd(o.at, d3(in.c[0] * cos(a) - in.c[1] * sin(a), in.c[0] * sin(a) + in.c[1] * cos(a), in.c[2])); PUSH(t->m, *t->out, o); }
}
/// The same at a height of its own.
static void put_at(Site *t, size_t piece, double x, double y, double z, size_t side) { size_t n = t->out->n; put(t, piece, x, y, 0., side); for (size_t i = n; i < t->out->n; i++) t->out->p[i].at.c[2] = z; }
/// The side a round corner looks to: its outer walls are that one and the next. 4: it is none.
static size_t round_of(const Site *t, int32_t x, int32_t y) {
    size_t found = 4, open = 0;
    if (at_(t, x, y) != 'o') return 4;
    for (size_t k = 0; k < 4; k++) if (!in_(t, x + DX[k], y + DY[k])) { open++; if (!in_(t, x + DX[(k + 1) % 4], y + DY[(k + 1) % 4])) found = k; }
    return open == 2 ? found : 4;
}
static bool rounded(const Site *t, int32_t x, int32_t y, size_t side) { size_t r = round_of(t, x, y); return r < 4 && (side == r || side == (r + 1) % 4); }
static uint32_t run_up(const Site *t, int32_t x, int32_t y) { uint32_t n = (uint32_t)snug_run(t->s); for (uint32_t i = 0; i < n; i++) if (at_(t, x, y - (int32_t)i) == 'S') return i + 1; return 0; }

static void storey(Site *t, uint32_t at) {
    const RSnap *s = t->s; bool foot = at == 0 && snug_has(s->style, P_BASE), cone = IS(t->p->roof, "cone"); (void)cone;
    size_t last_side[2] = {P_MANY, P_MANY}; (void)last_side;
    for (int32_t y = 0; y < t->h; y++) for (int32_t x = 0; x < t->w; x++) {
        size_t r = round_of(t, x, y);
        if (!in_(t, x, y)) continue;
        bool hole = at > 0 && run_up(t, x, y);
        if (!hole) put(t, r < 4 ? P_FLOOR_ROUND + r : NEXT(t->d) < 0.25 ? P_FLOOR2 : P_FLOOR, x, y, at, r < 4 ? r : 0);
        if (at_(t, x, y) == 'S' && at + 1 < t->p->storeys) put(t, P_STAIRS, x, y, at, 0);
        if (r < 4) { put(t, P_ROUND, x, y, at, r); if (at) put(t, P_TRIM_ROUND, x, y, at, r); }
        for (size_t k = 0; k < 4; k++) {
            bool out = !in_(t, x + DX[k], y + DY[k]); double roll = NEXT(t->d), other = NEXT(t->d);
            if (!out) { if (at > 0 && !hole && run_up(t, x + DX[k], y + DY[k]) && !(k == 2 && run_up(t, x, y - 1) == snug_run(s))) put(t, P_RAIL, x, y, at, k); continue; }
            if (rounded(t, x, y, k)) continue;
            size_t is = roll < t->p->windows ? (other < 0.3 ? P_WINDOW2 : P_WINDOW) : other < 0.4 ? P_WALL2 : P_WALL;
            if (foot) is = roll < t->p->windows ? P_BASE_WINDOW : P_BASE;
            // Nobody looks out of a window amid the stairs.
            if (!foot && is != P_WALL && is != P_WALL2 && run_up(t, x, y)) is = P_WALL;
            for (size_t i = 0; i < t->p->marks.n; i++) { const SnugMark *q = &t->p->marks.p[i]; if (q->x == x && q->y == y && q->storey == at && side_of(q->side) == k) is = q->piece; }
            if (foot && is == P_DOOR) is = P_BASE_DOOR;
            put(t, is, x, y, at, k);
            if (at) put(t, P_TRIM, x, y, at, k);
        }
    }
    // Where walls meet: by the four cells round each point of the grid.
    for (int32_t y = 0; y <= t->h; y++) for (int32_t x = 0; x <= t->w; x++) for (size_t k = 0; k < 4; k++) {
        // The cell this point is that corner of, k: its north-east one, then on round.
        static const int32_t CX[4] = {-1, -1, 0, 0}, CY[4] = {-1, 0, 0, -1};
        int32_t cx = x + CX[k], cy = y + CY[k]; size_t a = k, b = (k + 1) % 4;
        // A stairwell's corner: two rails end there.
        if (at && run_up(t, cx, cy)) {
            size_t c = (k + 2) % 4; int32_t ox = x + CX[c], oy = y + CY[c], ax = cx + DX[a], ay = cy + DY[a], bx = cx + DX[b], by = cy + DY[b];
            if (in_(t, ox, oy) && in_(t, ax, ay) && in_(t, bx, by) && !run_up(t, ox, oy) && !run_up(t, ax, ay) && !run_up(t, bx, by) && !((k == 0 || k == 3) && run_up(t, cx, cy) == snug_run(s))) put(t, P_RAIL_POST, ox, oy, at, c);
        }
        if (in_(t, cx, cy)) {
            if (in_(t, cx + DX[a], cy + DY[a]) || in_(t, cx + DX[b], cy + DY[b]) || round_of(t, cx, cy) == k) continue;
            put(t, foot ? P_BASE_OUT : P_CORNER_OUT, cx, cy, at, k);
            if (at) put(t, P_TRIM_OUT, cx, cy, at, k);
        } else {
            // It is outside, and both its neighbours and the one across are not: seen from the one across.
            size_t c = (k + 2) % 4; int32_t ox = x + CX[c], oy = y + CY[c];
            if (in_(t, ox, oy) && in_(t, ox + DX[c], oy + DY[c]) && in_(t, ox + DX[(c + 1) % 4], oy + DY[(c + 1) % 4])) put(t, foot ? P_BASE_IN : P_CORNER_IN, ox, oy, at, c);
        }
    }
}
static Why flat(Site *t) {
    uint32_t top = t->p->storeys;
    for (int32_t y = 0; y < t->h; y++) for (int32_t x = 0; x < t->w; x++) {
        size_t r = round_of(t, x, y);
        if (!in_(t, x, y)) continue;
        put(t, r < 4 ? P_FLOOR_ROUND + r : snug_has(t->s->style, P_ROOF) && t->s->rise <= 0. ? P_ROOF : P_FLOOR, x, y, top, r < 4 ? r : 0);
        if (r < 4) put(t, P_TOP_ROUND, x, y, top, r);
        for (size_t k = 0; k < 4; k++) if (!in_(t, x + DX[k], y + DY[k]) && !rounded(t, x, y, k)) put(t, P_TOP, x, y, top, k);
    }
    for (int32_t y = 0; y <= t->h; y++) for (int32_t x = 0; x <= t->w; x++) for (size_t k = 0; k < 4; k++) {
        static const int32_t CX[4] = {-1, -1, 0, 0}, CY[4] = {-1, 0, 0, -1};
        int32_t cx = x + CX[k], cy = y + CY[k]; size_t a = k, b = (k + 1) % 4, c = (k + 2) % 4;
        if (in_(t, cx, cy)) { if (!in_(t, cx + DX[a], cy + DY[a]) && !in_(t, cx + DX[b], cy + DY[b]) && round_of(t, cx, cy) != k) put(t, P_TOP_OUT, cx, cy, top, k); }
        else { int32_t ox = x + CX[c], oy = y + CY[c]; if (in_(t, ox, oy) && in_(t, ox + DX[c], oy + DY[c]) && in_(t, ox + DX[(c + 1) % 4], oy + DY[(c + 1) % 4])) put(t, P_TOP_IN, ox, oy, top, c); }
    }
    return NULL;
}
static Why gabled(Site *t) {
    int32_t x0 = t->w, y0 = t->h, x1 = -1, y1 = -1; double top = t->p->storeys * t->s->size.c[2], rise = t->s->rise;
    for (int32_t y = 0; y < t->h; y++) for (int32_t x = 0; x < t->w; x++) if (in_(t, x, y)) { x0 = x < x0 ? x : x0; x1 = x > x1 ? x : x1; y0 = y < y0 ? y : y0; y1 = y > y1 ? y : y1; }
    for (int32_t y = y0; y <= y1; y++) for (int32_t x = x0; x <= x1; x++) if (!in_(t, x, y) || at_(t, x, y) == 'o') return "roof=\"gable\" goes over a plain rectangle of rooms; roof=\"hip\" goes over any other plan, roof=\"flat\" over round corners too";
    // The ridge runs the longer way. u runs along it, v across; `up` is the side the first slope rises to.
    bool along_x = x1 - x0 >= y1 - y0; int32_t far = along_x ? y1 - y0 + 1 : x1 - x0 + 1, len = along_x ? x1 - x0 + 1 : y1 - y0 + 1; size_t up = along_x ? 0 : 1;
#define CELL(u, v) (along_x ? x0 + (u) : x0 + (v)), (along_x ? y0 + (v) : y0 + (u))
    for (int32_t u = 0; u < len; u++) for (int32_t v = 0; v < far; v++) {
        bool first = v < far / 2, mid = far % 2 && v == far / 2; int32_t k = first ? v : far - 1 - v; size_t side = first || mid ? up : up + 2; double z = top + k * rise;
        // Seen up the slope, is the start of the run at its left?
        bool left_first = along_x == (side % 4 == 0 || side % 4 == 3); if (!along_x) left_first = side % 4 == 3;
        put_at(t, P_FLOOR, CELL(u, v), top, 0);
        put_at(t, mid ? P_ROOF_PEAK : P_ROOF, CELL(u, v), z, side);
        if (!k && !(mid && far > 1)) put_at(t, P_EAVE, CELL(u, v), z, side);
        if (mid && far == 1) put_at(t, P_EAVE, CELL(u, v), z, side + 2);
        if (first && far % 2 == 0 && v == far / 2 - 1) put_at(t, P_RIDGE, CELL(u, v), z, side);
        for (int e = 0; e < 2; e++) {
            if (u != (e ? len - 1 : 0)) continue;
            bool left = left_first == (e == 0); size_t wall = along_x ? (e ? 1u : 3u) : (e ? 0u : 2u);
            if (mid) { put_at(t, P_VERGE_PEAK, CELL(u, v), z, left ? side : side + 2); put_at(t, P_GABLE_PEAK, CELL(u, v), z, wall); }
            else { put_at(t, left ? P_VERGE_LEFT : P_VERGE_RIGHT, CELL(u, v), z, side); put_at(t, left ? P_GABLE_LEFT : P_GABLE_RIGHT, CELL(u, v), z, wall); }
            for (int32_t j = 0; j < k; j++) put_at(t, P_GABLE, CELL(u, v), top + j * rise, wall);
            if (!k) put_at(t, left ? P_EAVE_LEFT : P_EAVE_RIGHT, CELL(u, v), z, side);
            if (mid && far == 1) put_at(t, left ? P_EAVE_RIGHT : P_EAVE_LEFT, CELL(u, v), z, side + 2);
            if (far % 2 == 0 && (v == far / 2 - 1 || v == far / 2) && left) put_at(t, P_RIDGE_END, CELL(u, v), z, side);
        }
    }
    return NULL;
}
static int32_t high_(const Site *t, int32_t x, int32_t y) { return t->high[y * (t->w + 1) + x]; }
static Why hipped(Site *t) {
    double top = t->p->storeys * t->s->size.c[2], rise = t->s->rise;
    for (int32_t y = 0; y < t->h; y++) for (int32_t x = 0; x < t->w; x++) if (at_(t, x, y) == 'o') return "a round corner has no hip: roof=\"flat\" goes over it, or roof=\"cone\" where all four are round";
    // How far each point of the grid is from what is outside, in cells either way.
    for (int32_t y = 0; y <= t->h; y++) for (int32_t x = 0; x <= t->w; x++) {
        int32_t d = 0; bool in = true;
        while (in) { for (int32_t b = y - d - 1; b <= y + d && in; b++) for (int32_t a = x - d - 1; a <= x + d && in; a++) in = in_(t, a, b); d += in; }
        t->high[y * (t->w + 1) + x] = d;
    }
    for (int32_t y = 0; y < t->h; y++) for (int32_t x = 0; x < t->w; x++) {
        if (!in_(t, x, y)) continue;
        // Its corners from the south-west round: as a piece's own origin goes when it is turned to n, e, s, w.
        const int32_t at[4] = {high_(t, x, y), high_(t, x, y + 1), high_(t, x + 1, y + 1), high_(t, x + 1, y)}; int32_t lo = at[0], n = 0;
        for (int i = 1; i < 4; i++) lo = at[i] < lo ? at[i] : lo;
        for (int i = 0; i < 4; i++) n += at[i] == lo;
        double z = top + lo * rise; size_t side = 0;
        put_at(t, P_FLOOR, x, y, top, 0);
        if (n == 4) return "a hipped roof goes over parts that are an even number of cells wide; roof=\"gable\" goes over an odd number too";
        if (n == 3) { while (at[(side + 2) % 4] == lo) side++; put_at(t, P_ROOF_HIP, x, y, z, side); }
        else if (n == 1) { while (at[side] != lo) side++; put_at(t, P_ROOF_VALLEY, x, y, z, side); }
        else {
            if (at[0] == at[2]) return "two corners of this plan touch: no hipped roof goes over that";
            while (at[side] != lo || at[(side + 3) % 4] != lo) side++;
            put_at(t, P_ROOF, x, y, z, side);
        }
        for (size_t k = 0; k < 4; k++) {
            int32_t a = x + DX[k], b = y + DY[k];
            if (!in_(t, a, b)) {
                // Where the plan turns inward at one of its ends another eave comes to meet it.
                bool left = in_(t, a + DX[(k + 1) % 4], b + DY[(k + 1) % 4]), right = in_(t, a + DX[(k + 3) % 4], b + DY[(k + 3) % 4]);
                put_at(t, left && right ? P_EAVE_IN_BOTH : left ? P_EAVE_IN_LEFT : right ? P_EAVE_IN_RIGHT : P_EAVE, x, y, top, k + 2);
                if (!in_(t, x + DX[(k + 1) % 4], y + DY[(k + 1) % 4])) put_at(t, P_EAVE_HIP, x, y, top, k + 2);
                continue;
            }
            // Both slopes end at that side, as high as each other.
            int32_t p = at[(k + 1) % 4], q = at[(k + 2) % 4], other = p;
            if (p != q || p == lo || k >= 2) continue;
            for (int i = 0; i < 2; i++) for (int j = 0; j < 2; j++) { int32_t v = high_(t, a + i, b + j); other = v < other ? v : other; }
            if (other < p) put_at(t, P_RIDGE, x, y, z, k);
        }
    }
    return NULL;
}
static Why coned(Site *t) {
    double top = t->p->storeys * t->s->size.c[2];
    if (!snug_has(t->s->style, P_CONE)) return "only a castle has a pointed roof for a round tower";
    for (int32_t y = 0; y < t->h; y++) for (int32_t x = 0; x < t->w; x++) if (in_(t, x, y)) { size_t r = round_of(t, x, y); if (r == 4) return "roof=\"cone\" goes over a round tower: [\"oo\", \"oo\"]"; put_at(t, P_FLOOR_ROUND + r, x, y, top, r); put_at(t, P_CONE, x, y, top, r); }
    return NULL;
}
Why snug_lay(Mem *m, const RSnap *s, const SnugPlan *p, SnugPuts *out) {
    Site t = {.m = m, .s = s, .p = p, .out = out, .h = (int32_t)p->rows.n, .d = rolls_new(p->seed * 7919u + 5, 1)};
    if (!p->rows.n || p->rows.n > 64) return "a plan is 1 to 64 rows";
    if (!p->storeys || p->storeys > 32) return "a building has 1 to 32 storeys";
    for (size_t i = 0; i < p->rows.n; i++) { if (p->rows.p[i].n > 64) return "a row of a plan is at most 64 cells"; if ((int32_t)p->rows.p[i].n > t.w) t.w = (int32_t)p->rows.p[i].n; }
    Bytes cells = {0}; Ids high = {0};
    for (int32_t i = 0; i < t.w * t.h; i++) PUSH(m, cells, '.');
    for (int32_t i = 0; i < (t.w + 1) * (t.h + 1); i++) PUSH(m, high, 0);
    t.cell = (char *)cells.p; t.high = (int32_t *)high.p;
    bool any = false;
    for (int32_t y = 0; y < t.h; y++) {
        Text row = p->rows.p[(size_t)(t.h - 1 - y)];
        for (int32_t x = 0; x < (int32_t)row.n; x++) {
            char c = row.p[x];
            if (c != '#' && c != 'o' && c != 'S' && c != ' ' && c != '.') return "a plan is of # (a room), o (a round corner), S (where stairs begin, going north), and a space or a dot for outside";
            if (c != ' ') t.cell[y * t.w + x] = c;
            any |= c != ' ' && c != '.';
        }
    }
    if (!any) return "a plan with no room in it";
    for (int32_t y = 0; y < t.h; y++) for (int32_t x = 0; x < t.w; x++) {
        if (at_(&t, x, y) == 'o' && !snug_has(s->style, P_ROUND)) return "this style has no round corners";
        if (at_(&t, x, y) == 'o' && round_of(&t, x, y) == 4) return "a round corner (o) has rooms at two sides next to each other and nothing at the other two";
        if (at_(&t, x, y) != 'S') continue;
        for (int32_t i = 1; i <= (int32_t)snug_run(s); i++) if (!in_(&t, x, y + i) || (at_(&t, x, y + i) == 'o') || (at_(&t, x, y + i) == 'S')) return snug_run(s) > 1 ? "stairs (S) go two cells north and need a third to arrive at" : "stairs (S) go one cell north and need the next to arrive at";
    }
    for (size_t i = 0; i < p->marks.n; i++) { const SnugMark *q = &p->marks.p[i]; if (!in_(&t, q->x, q->y) || in_(&t, q->x + DX[side_of(q->side)], q->y + DY[side_of(q->side)]) || rounded(&t, q->x, q->y, side_of(q->side)) || q->storey >= p->storeys) return "a door or a window is said of a cell's side that has no straight outer wall: (column from the west, row from the south, side)"; }
    for (uint32_t i = 0; i < p->storeys; i++) storey(&t, i);
    if (IS(p->roof, "none")) return NULL;
    if (IS(p->roof, "flat")) return flat(&t);
    if (IS(p->roof, "cone")) return coned(&t);
    if (s->rise <= 0. || !snug_has(s->style, P_EAVE)) return "this style's roofs are flat";
    return IS(p->roof, "gable") ? gabled(&t) : IS(p->roof, "hip") ? hipped(&t) : "a roof is \"gable\", \"hip\", \"flat\", \"cone\" or \"none\"";
}
