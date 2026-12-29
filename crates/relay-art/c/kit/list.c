// The pieces there are, what each is of, where bodies stop and where others go.
#include "kit/in.h"
#include "world/built.h"

const char *const snap_STYLES[3] = {"castle", "station", "townhouse"};
enum { C = 1, S = 2, H = 4, ALL = 7 };
static const struct { SnapPiece p; int in; } LIST_[P_MANY] = {
    [P_WALL] = {{"Wall", SNAP_WALL, "a wall, one cell long"}, ALL}, [P_WALL2] = {{"Wall2", SNAP_WALL, "another, so that they do not repeat"}, ALL},
    [P_WINDOW] = {{"Window", SNAP_WALL, "a wall with a window"}, ALL}, [P_WINDOW2] = {{"Window2", SNAP_WALL, "with another window: a slit, a porthole, shutters"}, ALL},
    [P_DOOR] = {{"Door", SNAP_WALL, "a wall with a doorway; DoorLeaf goes in it"}, ALL}, [P_ARCH] = {{"Arch", SNAP_WALL, "a wall that is one wide opening"}, ALL},
    [P_ROUND] = {{"Round", SNAP_ROUND, "a round corner of a cell's radius, in place of two walls"}, C | S},
    [P_CORNER_OUT] = {{"CornerOut", SNAP_POST, "outside where two walls meet"}, ALL}, [P_CORNER_IN] = {{"CornerIn", SNAP_POST, "the edge where walls turn into the room"}, ALL},
    [P_END_LEFT] = {{"EndLeft", SNAP_END, "shuts a wall's open left end"}, ALL}, [P_END_RIGHT] = {{"EndRight", SNAP_END, "its right end"}, ALL}, [P_PILLAR] = {{"Pillar", SNAP_ALONE, "stands on a grid point"}, ALL},
    [P_BASE] = {{"Base", SNAP_WALL, "the ground storey's wall"}, H}, [P_BASE_WINDOW] = {{"BaseWindow", SNAP_WALL, "with a shop's window"}, H}, [P_BASE_DOOR] = {{"BaseDoor", SNAP_WALL, "with a doorway"}, H},
    [P_BASE_OUT] = {{"BaseOut", SNAP_POST, "CornerOut of the ground storey"}, H}, [P_BASE_IN] = {{"BaseIn", SNAP_POST, "CornerIn of the ground storey"}, H},
    [P_FLOOR] = {{"Floor", SNAP_FLOOR, "a cell's floor, the ceiling of the one below"}, ALL}, [P_FLOOR2] = {{"Floor2", SNAP_FLOOR, "another"}, ALL}, [P_FLOOR_ROUND] = {{"FloorRound", SNAP_FLOOR, "for a Round on side n; its boards run on into the next cell's, so each side has its own"}, C | S},
    [P_FLOOR_ROUND_E] = {{"FloorRoundE", SNAP_FLOOR, "for a Round on side e"}, C | S}, [P_FLOOR_ROUND_S] = {{"FloorRoundS", SNAP_FLOOR, "on side s"}, C | S}, [P_FLOOR_ROUND_W] = {{"FloorRoundW", SNAP_FLOOR, "on side w"}, C | S},
    [P_STAIRS] = {{"Stairs", SNAP_STAIRS, "up one storey along +y"}, ALL}, [P_RAIL] = {{"Rail", SNAP_FLOOR, "along a floor's open side"}, ALL}, [P_RAIL_POST] = {{"RailPost", SNAP_POST, "where two rails meet round the corner of a stairwell"}, ALL},
    [P_TRIM] = {{"Trim", SNAP_TOP, "along the outside of a wall, at any height"}, ALL}, [P_TRIM_OUT] = {{"TrimOut", SNAP_TOP, "round a CornerOut"}, ALL}, [P_TRIM_ROUND] = {{"TrimRound", SNAP_TOP, "along a Round"}, C | S},
    [P_TOP] = {{"Top", SNAP_TOP, "what a wall under the sky ends with"}, C | S}, [P_TOP_OUT] = {{"TopOut", SNAP_TOP, "over a CornerOut"}, C | S}, [P_TOP_IN] = {{"TopIn", SNAP_TOP, "over a CornerIn"}, C | S}, [P_TOP_ROUND] = {{"TopRound", SNAP_TOP, "over a Round"}, C | S},
    [P_ROOF] = {{"Roof", SNAP_ROOF, "one cell of a slope, up along +y; a station's is flat"}, ALL}, [P_ROOF_PEAK] = {{"RoofPeak", SNAP_ROOF, "a cell with the ridge along its middle, for an odd number across"}, C | H},
    [P_ROOF_HIP] = {{"RoofHip", SNAP_ROOF, "where two slopes meet at an outer corner"}, C | H}, [P_ROOF_VALLEY] = {{"RoofValley", SNAP_ROOF, "at an inner corner"}, C | H},
    [P_EAVE] = {{"Eave", SNAP_ROOF, "a slope's foot over the wall"}, C | H}, [P_EAVE_IN_LEFT] = {{"EaveInLeft", SNAP_ROOF, "the same where an inner corner is at its left: cut aslant to meet the other wall's"}, C | H}, [P_EAVE_IN_RIGHT] = {{"EaveInRight", SNAP_ROOF, "at its right"}, C | H}, [P_EAVE_IN_BOTH] = {{"EaveInBoth", SNAP_ROOF, "at both ends"}, C | H},
    [P_EAVE_HIP] = {{"EaveHip", SNAP_ROOF, "over a CornerOut below a hip"}, C | H}, [P_EAVE_LEFT] = {{"EaveLeft", SNAP_ROOF, "over a CornerOut below a gable"}, C | H}, [P_EAVE_RIGHT] = {{"EaveRight", SNAP_ROOF, "the same at the right"}, C | H},
    [P_VERGE_LEFT] = {{"VergeLeft", SNAP_ROOF, "a slope's rim over a gable"}, C | H}, [P_VERGE_RIGHT] = {{"VergeRight", SNAP_ROOF, "the same at the right"}, C | H}, [P_VERGE_PEAK] = {{"VergePeak", SNAP_ROOF, "RoofPeak's rim"}, C | H},
    [P_RIDGE] = {{"Ridge", SNAP_ROOF, "along the upper side of a slope's last cell"}, C | H}, [P_RIDGE_END] = {{"RidgeEnd", SNAP_ROOF, "its end over a gable"}, C | H},
    [P_GABLE] = {{"Gable", SNAP_GABLE, "a wall as high as a roof rises a cell"}, C | H}, [P_GABLE_LEFT] = {{"GableLeft", SNAP_GABLE, "the same cut to the slope, rising to the right"}, C | H}, [P_GABLE_RIGHT] = {{"GableRight", SNAP_GABLE, "rising to the left"}, C | H}, [P_GABLE_PEAK] = {{"GablePeak", SNAP_GABLE, "under RoofPeak"}, C | H},
    [P_CONE] = {{"RoofCone", SNAP_ROOF, "a quarter of a pointed roof, over a Round"}, C}, [P_LEAF] = {{"DoorLeaf", SNAP_ALONE, "the door itself, its origin on its hinge"}, ALL},
    [P_PANE] = {{"WindowPane", SNAP_ALONE, "Window's glass, by itself so that the wall can be Nanite"}, ALL}, [P_PANE2] = {{"Window2Pane", SNAP_ALONE, "Window2's glass"}, S | H}, [P_BASE_PANE] = {{"BasePane", SNAP_ALONE, "BaseWindow's glass"}, H},
};
size_t snap_many(void) { return P_MANY; }
const SnapPiece *snap_piece(size_t i) { return &SPOT(LIST_, i).p; }
size_t snap_which(Text what) { size_t i = 0; while (i < P_MANY && !(LIST_[i].p.name && recipe_is(what, LIST_[i].p.name))) i++; return i; }
static size_t style_of(Text style) { size_t i = 0; while (i < 3 && !IS(style, snap_STYLES[i])) i++; return i; }
bool snap_has(Text style, size_t piece) { size_t i = style_of(style); return i < 3 && piece < P_MANY && LIST_[piece].in >> i & 1; }
SnapUsual snap_usual(Text style) {
    if (IS(style, "castle")) return (SnapUsual){4., 0.70, 4., 3.4, 0.30};
    if (IS(style, "station")) return (SnapUsual){4., 0.44, 4., 0., 0.20};
    return (SnapUsual){2., 0.26, 2.8, 2.1, 0.35};
}
double snap_deep(const RSnap *s) { return within(s->size.c[2] * 0.085, 0.22, 0.42); }
static const char *const STUFFS[3][9] = {{"Stone", "Mortar", "Slate", "Wood", "Iron", "Glass"}, {"Hull", "Frame", "Deck", "Accent", "Light", "Glass", "Steel"}, {"Plaster", "Beam", "Stone", "Mortar", "Tile", "Wood", "Paint", "Glass", "Iron"}};
const char *snap_stuff(Text style, size_t part) { size_t i = style_of(style); return i < 3 && part < 9 ? STUFFS[i][part] : NULL; }

// ---- one piece, whole
static Why odd(const RSnap *s, size_t *is) {
    *is = snap_which(s->what);
    if (style_of(s->style) == 3) return "a kit is of a castle, a station or a townhouse";
    if (!snap_has(s->style, *is)) return "this kit has no such piece";
    if (!(s->size.c[0] >= 1. && s->size.c[0] <= 12.) || !(s->size.c[1] >= 0.1 && s->size.c[1] <= s->size.c[0] * 0.35) || !(s->size.c[2] >= 2. && s->size.c[2] <= 12.)) return "a cell is 1 to 12 m wide, its walls 0.1 m to a third of that thick and 2 to 12 m high";
    if (!(s->rise >= 0. && s->rise <= s->size.c[0] * 3.) || !(s->age >= 0. && s->age <= 1.)) return "a roof rises up to three times its cell, and age is from 0 to 1";
    return NULL;
}
Bench snap_bench(Mem *m, const RSnap *s, uint8_t level) {
    size_t is = snap_which(s->what);
    Bench b = {.s = s, .c = s->size.c[0], .t = s->size.c[1], .h = s->size.c[2], .rise = s->rise, .age = s->age, .set = s->seed * 1000003u + 17, .own = (s->seed * 1000003u + 17) * 131u + is + 1, .is = (Piece)is};
    b.w = mason_new(m, b.own, 1, level, 9);
    return b;
}
static Why made(Mem *m, const RSnap *s, uint8_t level, Bench *b) {
    size_t is; Why why = odd(s, &is);
    if (why) return why;
    *b = snap_bench(m, s, level);
    size_t i = style_of(s->style);
    if (!(i == 0 ? snap_castle_make(b) : i == 1 ? snap_station_make(b) : snap_house_make(b))) return "this kit has no such piece: its roof is flat";
    SnapIs as = LIST_[b->is].p.is;
    if (as == SNAP_WALL || as == SNAP_GABLE || as == SNAP_END || b->is == P_CORNER_OUT || b->is == P_BASE_OUT) snap_aslant(b);
    snap_tidy(b);
    return NULL;
}
Why snap_parts(Mem *m, const RSnap *s, Ids *out) {
    Bench b; Why why = made(m, s, 0, &b);
    *out = (Ids){0};
    for (size_t i = 0; !why && i < b.w.n; i++) if (b.w.parts[i].tris.n) PUSH(m, *out, (uint32_t)i);
    return why;
}
Why snap_grow(Mem *m, const RSnap *s, uint8_t part, uint8_t level, Mesh *out) {
    Bench b; Why why = made(m, s, level > 3 ? 3 : level, &b);
    if (why) return why;
    *out = part < b.w.n && b.w.parts[part].tris.n ? mason_lent(&b.w, part) : mesh_of_tris(m, (V3s){0}, (Tris){0});
    return NULL;
}

static Why whole_(Mem *m, const void *of, uint8_t level, const WorldNeeds *needs, Meshes *out) {
    Bench b; Why why = made(m, of, level > 3 ? 3 : level, &b); (void)needs;
    for (size_t i = 0; !why && i < b.w.n; i++) { Mesh one = b.w.parts[i].tris.n ? mason_lent(&b.w, i) : mesh_of_tris(m, (V3s){0}, (Tris){0}); PUSH(m, *out, one); }
    return why;
}
Why snap_grown(Mem *m, const RGrown *g, const WorldNeeds *needs, Mesh *out) {
    const RSnap *s = &g->what.snap;
    if (!needs->kept || g->part >= 9) return snap_grow(m, s, g->part, g->level, out);
    Text said = recipe_debug(m, recipe_way_RSnap(), s); const char *name = wild_why(m, "%d %.*s", g->level, WHY_TEXT(said));
    return last_part(m, needs, (Text){name, strlen(name)}, g->part, g->level, whole_, s, out);
}

// ---- bodies and sockets
static double turned_(double a) { return a * 180. / PI64; }
static bool hole_in(Bench *b, Hole *o) { size_t i = style_of(b->s->style); return i == 0 ? snap_castle_hole(b, o) : i == 1 ? snap_station_hole(b, o) : snap_house_hole(b, o); }
static bool hinge_in(Bench *b, D3 *at) { size_t i = style_of(b->s->style); return i == 0 ? snap_castle_hinge(b, at) : i == 1 ? snap_station_hinge(b, at) : snap_house_hinge(b, at); }
static void box(Mem *m, SnapBoxes *o, double x0, double y0, double z0, double x1, double y1, double z1) { if (x1 - x0 > 1e-3 && y1 - y0 > 1e-3 && z1 - z0 > 1e-3) PUSH(m, *o, ((SnapBox){d3(x1 - x0, y1 - y0, z1 - z0), xf_move(d3((x0 + x1) / 2., (y0 + y1) / 2., (z0 + z1) / 2.))})); }
/// A box turned about z: `r` from the origin, one flat side of a quarter circle.
static void bent_boxes(Mem *m, SnapBoxes *o, double r0, double r1, double z0, double z1) {
    enum { N = 6 };
    for (int i = 0; i < N; i++) { double a = 90. * (i + 0.5) / (double)N, half = r1 * tan(HALF_PI / (double)N / 2.); PUSH(m, *o, ((SnapBox){d3(half * 2., r1 - r0, z1 - z0), xf_at(d3((r0 + r1) / 2. * sin(radians(a)), (r0 + r1) / 2. * cos(radians(a)), (z0 + z1) / 2.), d3(0., 0., -a))})); }
}
static void slope_box(Mem *m, SnapBoxes *o, const RSnap *s, double x0, double x1, double y0, double y1, bool turned) {
    double g = s->rise / s->size.c[0], lift = s->size.c[1] * g + 0.075, l = hypot(1., g), y = (y0 + y1) / 2., t = 0.16; Xf at = xf_at(d3((x0 + x1) / 2., y + t / 2. * g / l * 0.2, lift + y * g - t * 0.4 * l), d3(turned_(atan(g)), 0., 0.));
    if (turned) { Xf q = xf_at(d3(0., 0., 0.), d3(0., 0., -90.)), f = xf_scale(d3(-1., 1., 1.)); (void)f; Xf by = xf_after(&q, &at); PUSH(m, *o, ((SnapBox){d3(x1 - x0, (y1 - y0) * l, t), by})); return; }
    PUSH(m, *o, ((SnapBox){d3(x1 - x0, (y1 - y0) * l, t), at}));
}
SnapBoxes snap_boxes(Mem *m, const RSnap *s) {
    SnapBoxes o = {0}; Bench b = snap_bench(m, s, 0); double c = b.c, t = b.t, h = b.h, d = snap_deep(s), r = s->rise, side = slope_side(&b), eave = b.t + 0.3; Hole q;
    if (snap_which(s->what) >= P_MANY) return o;
    switch (b.is) {
        case P_WALL: case P_WALL2: case P_BASE: box(m, &o, 0., 0., 0., c, t, h); break;
        case P_WINDOW: case P_WINDOW2: case P_DOOR: case P_ARCH: case P_BASE_WINDOW: case P_BASE_DOOR:
            // A window with glass in it stops whoever comes; a doorway does not.
            if (!hole_in(&b, &q) || q.z > 0.02) { box(m, &o, 0., 0., 0., c, t, h); break; }
            box(m, &o, 0., 0., 0., q.x - q.w / 2., t, h); box(m, &o, q.x + q.w / 2., 0., 0., c, t, h); box(m, &o, q.x - q.w / 2., 0., q.arch ? q.h - q.w * 0.12 : q.h, q.x + q.w / 2., t, h);
            break;
        case P_ROUND: bent_boxes(m, &o, c, c + t, 0., h); break;
        case P_CORNER_OUT: case P_BASE_OUT: box(m, &o, 0., 0., 0., t, t, h); break;
        case P_CORNER_IN: case P_BASE_IN: box(m, &o, -0.03, -0.03, 0., t * 0.5, t * 0.5, h); break;
        case P_END_LEFT: box(m, &o, -most(t * 0.86, 0.3), 0., 0., 0., t, h); break;
        case P_END_RIGHT: box(m, &o, 0., 0., 0., most(t * 0.86, 0.3), t, h); break;
        case P_PILLAR: box(m, &o, -t * 0.5, -t * 0.5, 0., t * 0.5, t * 0.5, h); break;
        case P_FLOOR: case P_FLOOR2: box(m, &o, 0., 0., -d, c, c, 0.); break;
        case P_FLOOR_ROUND: case P_FLOOR_ROUND_E: case P_FLOOR_ROUND_S: case P_FLOOR_ROUND_W: box(m, &o, 0., 0., -d, c * 0.7071, c * 0.7071, 0.); box(m, &o, c * 0.7071, 0., -d, c * 0.924, c * 0.3827, 0.); box(m, &o, 0., c * 0.7071, -d, c * 0.3827, c * 0.924, 0.); break;
        case P_STAIRS: {
            // A ramp through the edges of its steps, and what is at its sides.
            double run = (double)snap_run(s) * c, l = hypot(run, h), a = atan2(h, run), n = 0.2;
            PUSH(m, o, ((SnapBox){d3(c, l, n), xf_at(d3(c / 2., run / 2. + n / 2. * sin(a), h / 2. - n / 2. * cos(a)), d3(turned_(a), 0., 0.))}));
            for (int e = 0; e < 2; e++) PUSH(m, o, ((SnapBox){d3(0.12, l, 0.9), xf_at(d3(e ? c - 0.1 : 0.1, run / 2. - 0.45 * sin(a), h / 2. + 0.45 * cos(a)), d3(turned_(a), 0., 0.))}));
            break;
        }
        case P_RAIL: box(m, &o, 0., -0.24, 0., c, -0.04, 1.); break;
        case P_RAIL_POST: box(m, &o, -0.26, -0.26, 0., -0.02, -0.02, 1.1); break;
        case P_TOP: box(m, &o, 0., t * 0.45, 0., c, t, 1.5); break;
        case P_TOP_OUT: case P_TOP_IN: box(m, &o, 0., 0., 0., t, t, 1.9); break;
        case P_TOP_ROUND: bent_boxes(m, &o, c + t * 0.45, c + t, 0., 1.5); break;
        case P_ROOF: if (r <= 0.) { box(m, &o, 0., 0., -d, c, c, 0.); break; } slope_box(m, &o, s, 0., c, 0., c, false); break;
        case P_EAVE: case P_EAVE_IN_LEFT: case P_EAVE_IN_RIGHT: case P_EAVE_IN_BOTH: slope_box(m, &o, s, 0., c, -eave, 0., false); break;
        case P_VERGE_LEFT: slope_box(m, &o, s, -side, 0., 0., c, false); break;
        case P_VERGE_RIGHT: slope_box(m, &o, s, c, c + side, 0., c, false); break;
        case P_GABLE: box(m, &o, 0., 0., 0., c, t, r); break;
        // The rest are shaped as no few boxes are: their own form, in convex pieces, or nothing where nobody comes.
        default: break;
    }
    return o;
}
SnapSockets snap_sockets(Mem *m, const RSnap *s) {
    SnapSockets o = {0}; size_t is = snap_which(s->what);
    if (is >= P_MANY) return o;
    Bench b = snap_bench(m, s, 0); double c = b.c, t = b.t, h = b.h, r = s->rise; SnapIs as = LIST_[is].p.is;
#define AT_(n, x, y, z, yaw_) PUSH(m, o, ((SnapSocket){n, d3(x, y, z), yaw_}))
    if (as == SNAP_WALL || as == SNAP_GABLE) {
        // The next wall goes at its right end; a corner post at either; the storey over it.
        AT_("Next", c, 0., 0., 0.); AT_("Up", 0., 0., is >= P_GABLE && is <= P_GABLE_PEAK ? r : h, 0.);
        if (as == SNAP_WALL) { AT_("CornerRight", c, 0., 0., 0.); AT_("CornerLeft", 0., 0., 0., 90.); }
    }
    if (is == P_DOOR || is == P_BASE_DOOR) { D3 at; if (hinge_in(&b, &at)) AT_("DoorLeaf", at.c[0], at.c[1], at.c[2], 0.); }
    if (as == SNAP_ROUND) { AT_("Next", c, 0., 0., -90.); AT_("Up", 0., 0., h, 0.); }
    if (is == P_CORNER_OUT || is == P_BASE_OUT) { AT_("Next", 0., 0., 0., -90.); AT_("Up", 0., 0., h, 0.); }
    if (is == P_CORNER_IN || is == P_BASE_IN || is == P_PILLAR) AT_("Up", 0., 0., h, 0.);
    if (is == P_FLOOR || is == P_FLOOR2) { AT_("North", 0., c, 0., 0.); AT_("East", c, c, 0., -90.); AT_("South", c, 0., 0., 180.); AT_("West", 0., 0., 0., 90.); }
    if (is == P_STAIRS) AT_("Up", 0., (double)snap_run(s) * c, h, 0.);
    if (is == P_ROOF && r > 0.) { AT_("Next", c, 0., 0., 0.); AT_("Up", 0., c, r, 0.); }
    if (is == P_EAVE || is == P_RIDGE || is == P_TRIM || is == P_TOP || is == P_RAIL) AT_("Next", c, 0., 0., 0.);
    (void)t;
    return o;
}
