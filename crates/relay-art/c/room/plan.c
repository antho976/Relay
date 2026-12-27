// Whole rooms, laid out on a grid of 2 m from the pieces of this folder, with lights and cameras to look at them from. The C of
// src/world/room/plan.rs.
#include "room/pieces.h"
#include "room/plan.h"

#define THICK 0.24
#define W(x) recipe_words(x)
#define CALLED(...) joiner_say(m, __VA_ARGS__).p
/// The sides of a room, each run along from its left as one looks at it from inside.
typedef enum { NORTH, EAST, SOUTH, WEST } Side;
typedef struct { Mem *m; double w, d, h; uint64_t seed; const char *style; RoomItems items; JsonOut lights; } Plan;

D2 room_least(Text k) { return IS(k, "tavern") || IS(k, "laboratory") ? d2(8., 6.) : IS(k, "cell") ? d2(4., 4.) : d2(6., 4.); }
static double years(const char *style) { return IS(W(style), "medieval") ? 0.35 : IS(W(style), "modern") ? 0.05 : IS(W(style), "worn") ? 0.75 : 0.15; }
static bool of_a_shell(Text w) { return IS(w, "wall") || IS(w, "floor") || IS(w, "ceiling") || IS(w, "door") || IS(w, "window") || IS(w, "corner"); }
RRoomPiece room_plain(const char *what_, const char *kind_, const char *style_) {
    Text what = W(what_), kind = W(kind_), style = W(style_);
    D3 size = IS(what, "seat") ? seat_usual(kind, style) : IS(what, "table") || IS(what, "desk") ? desk_usual(what, kind, style) : IS(what, "shelf") || IS(what, "cupboard") ? store_usual(what, kind, style)
        : IS(what, "bed") || IS(what, "rug") ? soft_usual(what, kind, style) : IS(what, "things") ? trinket_usual(kind) : of_a_shell(what) ? d3(2., THICK, 3.) : lit_usual(kind, style);
    return (RRoomPiece){.what = what, .kind = kind, .style = style, .size = size, .fill = IS(what, "bed") ? 1. : 0.7, .age = years(style_), .seed = 1, .only = {.is = SHOP_ONLY_ALL}};
}
RoomLooks room_looks(const RRoomPiece *p) {
    return (RoomLooks){.style = p->style, .age = p->age, .seed = (uint32_t)(p->seed % 1000), .half = d2(p->size.c[0] / 2., p->size.c[1] / 2.), .kind = IS(p->what, "wall") || IS(p->what, "floor") || IS(p->what, "ceiling") ? p->what : p->kind};
}

static RReal4 at(double x, double y, double z, double yaw) { return (RReal4){{x, y, z, yaw}}; }
/// A place `u` along a side and `out` metres into the room, and the yaw of what stands with its back to it.
static RReal4 by(const Plan *p, Side s, double u, double out) { return s == NORTH ? at(u, p->d - out, 0., 0.) : s == EAST ? at(p->w - out, p->d - u, 0., -90.) : s == SOUTH ? at(p->w - u, out, 0., 180.) : at(out, u, 0., 90.); }
static RRoomPiece piece(const Plan *p, const char *what, const char *kind) { RRoomPiece o = room_plain(what, kind, p->style); o.seed = p->seed + p->items.n; return o; }
static RRoomPiece sized(RRoomPiece o, double x, double y, double z) { o.size = d3(x, y, z); return o; }
static RRoomPiece many(RRoomPiece o, uint32_t n) { o.n = n; return o; }
/// Puts a piece in; what gives light in it lights the room.
static RoomItem *put(Plan *p, const char *name, RRoomPiece o, const RReal4 *of, size_t n, uint32_t size) {
    RoomItem it = {.name = W(name), .piece = o, .looks = room_looks(&o), .size = size};
    for (size_t i = 0; i < n; i++) PUSH(p->m, it.at, of[i]);
    PUSH(p->m, p->items, it);
    return &p->items.p[p->items.n - 1];
}
#define PUTS(name, o, size, ...) ({ const RReal4 of_[] = {__VA_ARGS__}; put(p, name, o, of_, COUNT(of_), size); })
/// A piece with its back on a wall.
static void stand(Plan *p, const char *name, RRoomPiece o, Side s, double u, double gap, uint32_t size) { double deep = o.size.c[1] / 2.; PUTS(name, o, size, by(p, s, u, deep + gap)); }
/// Something on a wall, `z` up.
static RReal4 up(const Plan *p, Side s, double u, double z) { RReal4 a = by(p, s, u, 0.); a.c[2] = z; return a; }

/// A passage outside the east wall, behind its hole `k`, with a light in it: what is seen through bars.
static void more(Plan *p, const char *name, RReal4 a) { for (size_t i = 0; i < p->items.n; i++) if (IS(p->items.p[i].name, name)) { PUSH(p->m, p->items.p[i].at, a); return; } }
static void passage(Plan *p, size_t k) {
    Mem *m = p->m; double w = p->w + THICK, d = p->d, h = p->h; size_t i = 0;
    for (int j_ = -1; j_ < 2; j_++) {
        size_t j = k + (size_t)j_;
        if (j >= 9) continue;
        double y = d - 2. * (double)(j + 1);
        more(p, CALLED("Wall%zu", i % 3 + 1), at(w + 2., y + 2., 0., -90.));
        more(p, CALLED("Floor%zu", i % 3 + 1), at(w, y, 0., 0.));
        more(p, CALLED("Ceiling%zu", i % 2 + 1), at(w, y, h, 0.));
        i++;
    }
    PUTS("Sconce", piece(p, "lamp", "wall"), 1024, at(w + 2., d - 2. * (double)k - 0.35, 1.62, -90.));
}

typedef struct { Side side; size_t k; const char *of; } Hole;
static RTexts words(Mem *m, const char *a, const char *b) { RTexts o = {0}; PUSH(m, o, W(a)); if (b) PUSH(m, o, W(b)); return o; }
static RRoomPiece wall(const Plan *p, const char *made, const char *kind, const char *hole, uint64_t seed) { RRoomPiece o = sized(room_plain("wall", kind, p->style), 2., THICK, p->h); o.with = words(p->m, made, hole); o.seed = seed; return o; }
static bool a_door(const char *of) { Text t = W(of); return IS(t, "plank") || IS(t, "bars") || IS(t, "flush") || IS(t, "glazed") || IS(t, "slide"); }
/// Walls round it, a floor and a ceiling. `holes`: the side, which 2 m of it, and the door or window there.
static void shell(Plan *p, const char *walls, const char *floor_, const char *roof, const Hole *holes, size_t n, RD3Opt tint) {
    Mem *m = p->m; RReal4s solid = {0};
    for (Side s = NORTH; s <= WEST; s++) for (size_t k = 0; k < many_of(round((s == NORTH || s == SOUTH ? p->w : p->d) / 2.)); k++) {
        bool open = false;
        for (size_t i = 0; i < n; i++) open |= holes[i].side == s && holes[i].k == k;
        if (!open) PUSH(m, solid, by(p, s, 2. * (double)k, 0.));
    }
    // Three of them, so that no two alike stand side by side.
    for (size_t v = 0; v < 3; v++) {
        RReal4s of = {0};
        for (size_t i = v; i < solid.n; i += 3) PUSH(m, of, solid.p[i]);
        if (of.n) put(p, CALLED("Wall%zu", v + 1), wall(p, walls, "solid", "", p->seed * 7 + v + 1), of.p, of.n, 2048)->looks.color = tint;
    }
    // Each door and window once, by its name.
    const char *last = "";
    for (;;) {
        const char *of = NULL; RReal4s where = {0};
        for (size_t i = 0; i < n; i++) if (strcmp(holes[i].of, last) > 0 && (!of || strcmp(holes[i].of, of) < 0)) of = holes[i].of;
        if (!of) break;
        last = of;
        bool door = a_door(of); const char *what = door ? "door" : "window", *cap = door ? "Door" : "Window";
        for (size_t i = 0; i < n; i++) if (!strcmp(holes[i].of, of)) PUSH(m, where, by(p, holes[i].side, 2. * (double)holes[i].k, 0.));
        put(p, door ? "WallDoor" : "WallWindow", wall(p, walls, what, of, p->seed * 7 + 11), where.p, where.n, 2048)->looks.color = tint;
        RRoomPiece o = room_plain(what, of, p->style);
        o.with = words(m, of, NULL);
        put(p, cap, o, where.p, where.n, 2048);
    }
    for (int c = 0; c < 2; c++) {
        size_t of_ = c ? 2 : 3; const char *what = c ? "ceiling" : "floor";
        for (size_t v = 0; v < of_; v++) {
            RReal4s of = {0};
            for (size_t i = 0; i < many_of(p->w / 2.); i++) for (size_t j = 0; j < many_of(p->d / 2.); j++) { double x = 2. * (double)i, y = 2. * (double)j; if (many_of((x + y * 2.) / 2.) % of_ == v) PUSH(m, of, at(x, y, c ? p->h : 0., 0.)); }
            if (!of.n) continue;
            RRoomPiece o = sized(room_plain(what, what, p->style), 2., 2., 0.12);
            o.with = words(m, c ? roof : floor_, NULL);
            o.seed = p->seed * 5 + v;
            RoomItem *it = put(p, CALLED("%s%zu", c ? "Ceiling" : "Floor", v + 1), o, of.p, of.n, 2048);
            if (c) it->looks.color = tint;
        }
    }
    RRoomPiece o = sized(room_plain("corner", "corner", p->style), THICK, THICK, p->h);
    o.with = words(m, walls, NULL);
    PUTS("Corner", o, 1024, at(p->w, p->d, 0., 0.), at(p->w, 0., 0., -90.), at(0., 0., 0., 180.), at(0., p->d, 0., 90.))->looks.color = tint;
}

// ---- what is asked of a render, as JSON
static void reals(JsonOut *o, const char *key, const double *x, size_t n) { json_key(o, key); json_open(o, '['); for (size_t i = 0; i < n; i++) json_real(o, x[i]); json_close(o, ']'); }
static void real(JsonOut *o, const char *key, double x) { json_key(o, key); json_real(o, x); }
typedef struct { D3 at; double w; bool fire; } Lit;
LIST(Lit, Lits);
/// Lights where the lamps and candles of it shine, the strongest first; `flame` and `lamp` times as strong as they are.
static void lit(Plan *p, double flame, double lamp, size_t most_) {
    Mem *m = p->m; Lits all = {0};
    for (size_t i = 0; i < p->items.n; i++) {
        RoomItem *it = &p->items.p[i]; RRoomPiece o = it->piece; RoomLights l = {0};
        o.detail = 0;
        room_lights(m, &o, &l);
        for (size_t k = 0; k < it->at.n; k++) {
            const double *a = it->at.p[k].c; Xf x = xf_at(d3(a[0], a[1], a[2]), d3(0., 0., a[3]));
            for (size_t j = 0; j < l.n; j++) {
                Lit one = {joiner_go(&x, l.p[j].at), l.p[j].watts * (l.p[j].flame ? flame : lamp), l.p[j].flame};
                for (int c = 0; c < 3; c++) one.at.c[c] = round(one.at.c[c] * 1e3) / 1e3;
                size_t to = all.n;
                PUSH(m, all, one);
                for (; to > 0 && all.p[to - 1].w < one.w; to--) all.p[to] = all.p[to - 1];
                all.p[to] = one;
            }
        }
    }
    for (size_t i = 0; i < all.n && i < most_; i++) {
        Lit q = all.p[i]; D3 c = q.fire ? d3(1., 0.56, 0.24) : IS(W(p->style), "scifi") ? d3(0.86, 0.95, 1.) : d3(1., 0.78, 0.54); JsonOut *o = &p->lights;
        json_open(o, '{');
        reals(o, "ball", q.at.c, 3);
        real(o, "r", q.fire ? 0.014 : 0.03);
        real(o, "power", round(q.w * 100.) / 100.);
        reals(o, "color", c.c, 3);
        json_close(o, '}');
    }
}
/// Daylight or moonlight that comes in at a window `k` along a side.
static void sky(Plan *p, Side s, size_t k, const char *of, double power, D3 color) {
    // It leans down into the room, and stays on this side of the glass.
    D3 hole = bare_hole(W(of)); double z0 = hole.c[1], z1 = hole.c[2], z = (z0 + z1) / 2.; JsonOut *o = &p->lights;
    RReal4 a = by(p, s, 2. * (double)k + 1., 0.05 + 0.17 * (z1 - z0)), b = by(p, s, 2. * (double)k + 1., 2.); double size[2] = {hole.c[0], z1 - z0};
    D3 from = d3(a.c[0], a.c[1], z), to = d3(b.c[0], b.c[1], z - 0.7);
    json_open(o, '{');
    reals(o, "area", from.c, 3);
    reals(o, "to", to.c, 3);
    reals(o, "size", size, 2);
    real(o, "power", power);
    reals(o, "color", color.c, 3);
    json_key(o, "seen");
    json_word(o, "false");
    json_close(o, '}');
}
typedef struct { const char *top, *horizon, *ground; double power; } Env;
static const Env NIGHT = {"#0b1424", "#1f3350", "#0a0c10", 0.6}, DAY = {"#7fa6d8", "#dfe9f2", "#8a8a80", 3.2}, EVENING = {"#8f9bb0", "#ffd9a8", "#6b5c4c", 1.3};
/// What all renders of a room have; `haze` 0: none.
typedef struct { Env env; double exposure, bloom, haze; } All;
typedef struct { const char *name; D3 from, to; double lens, exposure; } Cam;     // exposure 0: the room's
static void done(Plan *p, All all, const Cam *cams, RoomPlan *out) {
    json_close(&p->lights, ']');
    for (int i = 0; i < 3; i++) {
        JsonOut o = json_out(p->m, false); const Cam *c = &cams[i];
        json_open(&o, '{');
        json_key(&o, "background");
        json_say(&o, "env");
        json_key(&o, "env");
        json_open(&o, '{');
        json_key(&o, "top");
        json_say(&o, all.env.top);
        json_key(&o, "horizon");
        json_say(&o, all.env.horizon);
        json_key(&o, "ground");
        json_say(&o, all.env.ground);
        real(&o, "power", all.env.power);
        json_close(&o, '}');
        json_key(&o, "tone");
        json_say(&o, "agx");
        real(&o, "exposure", c->exposure < 0. ? c->exposure : all.exposure);
        real(&o, "bloom", all.bloom);
        json_key(&o, "size");
        json_open(&o, '[');
        json_whole(&o, 1600);
        json_whole(&o, 1000);
        json_close(&o, ']');
        if (all.haze > 0.) real(&o, "haze", all.haze);
        json_key(&o, "lights");
        json_raw(&o, p->lights.to.p, p->lights.to.n);
        json_key(&o, "camera");
        json_open(&o, '{');
        reals(&o, "from", c->from.c, 3);
        reals(&o, "to", c->to.c, 3);
        real(&o, "lens", c->lens);
        json_close(&o, '}');
        json_close(&o, '}');
        PUSH(p->m, out->renders, ((RoomAsk){W(c->name), {(const char *)o.to.p, o.to.n}}));
    }
    out->items = p->items;
}

static void tavern(Plan *p, RoomPlan *out) {
    double w = p->w, d = p->d; const Hole holes[] = {{WEST, 1, "leaded"}, {SOUTH, 0, "plank"}, {EAST, 0, "leaded"}};
    shell(p, "timber", "flagstone", "beams", holes, 3, (RD3Opt){0});
    RRoomPiece hearth = room_plain("kitchen", "run", "medieval");
    hearth.with = words(p->m, "stove", "stove");
    hearth.size = cook_size(hearth.with, W("medieval"));
    hearth.fill = 0.6;
    stand(p, "Hearth", hearth, NORTH, 2.6, 0., 2048);
    RRoomPiece table = piece(p, "table", "dining"), bench = piece(p, "seat", "bench"); double bl = 0.86 / 2. + bench.size.c[1] / 2. + 0.02, tx = w - 2.4, ty = d - 2.1, th = table.size.c[2];
    PUTS("Table", table, 2048, at(tx, ty, 0., 0.), at(2.4, 1.75, 0., 4.));
    PUTS("Bench", bench, 2048, at(tx, ty - bl, 0., 0.), at(tx + 0.05, ty + bl, 0., 180.), at(2.4, 1.75 - bl, 0., 6.), at(2.35, 1.75 + bl, 0., 183.));
    PUTS("Supper", many(sized(piece(p, "things", "supper"), 1.75, 0.56, 0.30), 4), 2048, at(tx, ty, th, 0.), at(2.4, 1.75, th, 184.));
    RRoomPiece disc = piece(p, "table", "round"); double rh = disc.size.c[2];
    PUTS("RoundTable", disc, 2048, at(w - 1.7, 1.45, 0., 20.));
    PUTS("Stool", piece(p, "seat", "stool"), 1024, at(w - 2.55, 1.2, 0., 80.), at(w - 1.5, 0.62, 0., 200.), at(w - 0.85, 1.85, 0., -60.));
    PUTS("Supper2", many(sized(piece(p, "things", "supper"), 0.62, 0.50, 0.30), 2), 1024, at(w - 1.7, 1.45, rh, 30.));
    RRoomPiece shelf = piece(p, "shelf", "wall"); D3 sh = shelf.size; double top = 1.72 + sh.c[2] * 0.45 + 0.036;
    shelf.fill = 0.;
    PUTS("Shelf", shelf, 1024, up(p, NORTH, 4.9, 1.72), up(p, NORTH, 6.6, 1.72));
    RReal4 a = by(p, NORTH, 4.9, sh.c[1] * 0.55), b = by(p, NORTH, 6.6, sh.c[1] * 0.55);
    PUTS("Bottles", sized(piece(p, "things", "bottles"), sh.c[0] * 0.86, 0.18, 0.30), 1024, at(a.c[0], a.c[1], top, 0.), at(b.c[0], b.c[1], top, 0.));
    PUTS("Barrel", piece(p, "things", "barrel"), 1024, at(w - 0.42, d - 0.42, 0., 15.), at(w - 1.10, d - 0.40, 0., 80.), at(0.45, d - 0.48, 0., 140.));
    stand(p, "Chest", piece(p, "cupboard", "chest"), WEST, 3.9 + 0.75, 0.03, 1024);
    PUTS("Hide", piece(p, "rug", "hide"), 2048, at(2.6, d - 1.75, 0.004, 12.));
    PUTS("Armchair", piece(p, "seat", "armchair"), 2048, at(1.35, d - 1.75, 0., 118.));
    PUTS("Chandelier", piece(p, "lamp", "ceiling"), 1024, at(tx - 0.2, ty - 0.35, p->h - 0.17, 20.), at(2.6, 1.9, p->h - 0.17, 50.));
    PUTS("Sconce", piece(p, "lamp", "wall"), 1024, up(p, SOUTH, w - 4.4, 1.62), up(p, NORTH, 3.95, 1.62), up(p, EAST, 3.0, 1.62));
    PUTS("Banner", piece(p, "things", "banner"), 1024, up(p, EAST, 4.0 + 0.55, 0.98));
    PUTS("Straw", piece(p, "things", "straw"), 512, at(w - 1.2, d - 1.3, 0., 0.));
    lit(p, 1.5, 1., 10);
    sky(p, WEST, 1, "leaded", 90., d3(0.42, 0.60, 1.));
    sky(p, EAST, 0, "leaded", 60., d3(0.42, 0.60, 1.));
    done(p, (All){NIGHT, 0.5, 0.35, 0.}, (const Cam[]){{"Tavern", d3(0.55, 0.45, 1.62), d3(w * 0.60, d * 0.72, 1.02), 19., 0.}, {"Tavern_Hearth", d3(4.5, d - 3.3, 1.45), d3(2.2, d - 0.3, 0.95), 27., 0.}, {"Tavern_Table", d3(tx - 1.5, ty - 1.35, 1.35), d3(tx + 0.1, ty, 0.80), 32., 0.}}, out);
}
static void bedroom(Plan *p, RoomPlan *out) {
    double w = p->w, d = p->d; const Hole holes[] = {{EAST, 0, "casement"}, {SOUTH, 0, "flush"}};
    shell(p, "panelled", "planks", "plaster", holes, 2, (RD3Opt){true, {{0.36, 0.40, 0.37}}});
    RRoomPiece bed = piece(p, "bed", "double"); double bw = bed.size.c[0], c = w / 2. - 0.4;
    stand(p, "Bed", bed, NORTH, c, 0.03, 2048);
    RRoomPiece side = piece(p, "table", "side"); double sd = side.size.c[1], sh = side.size.c[2], n0 = c - bw / 2. - 0.36, n1 = c + bw / 2. + 0.36;
    PUTS("Nightstand", side, 1024, at(n0, d - sd / 2. - 0.03, 0., 0.), at(n1, d - sd / 2. - 0.03, 0., 0.));
    PUTS("Lamp", piece(p, "lamp", "table"), 1024, at(n0, d - sd / 2. - 0.02, sh, 0.), at(n1, d - sd / 2. - 0.02, sh, 0.));
    PUTS("Rug", sized(piece(p, "rug", "woven"), 2.9, 2.0, 0.014), 2048, at(c, d - 1.95, 0., 0.));
    stand(p, "Wardrobe", piece(p, "cupboard", "wardrobe"), WEST, d - 1.15, 0.02, 2048);
    PUTS("Armchair", piece(p, "seat", "armchair"), 2048, at(w - 0.85, 1.05, 0., -40. - 90.));
    PUTS("FloorLamp", piece(p, "lamp", "floor"), 1024, at(w - 0.38, 0.38, 0., 30.));
    RRoomPiece chest = piece(p, "cupboard", "drawers"); D3 ch = chest.size;
    stand(p, "Drawers", chest, WEST, 0.95, 0.02, 2048);
    PUTS("Plant", piece(p, "things", "plant"), 1024, at(w - 0.45, d - 0.42, 0., 0.));
    PUTS("Picture", sized(piece(p, "things", "picture"), 1.05, 0.04, 0.72), 1024, up(p, NORTH, c, 1.52));
    PUTS("Curtain", piece(p, "things", "curtain"), 2048, up(p, EAST, 1.0, 0.));
    RReal4 a = by(p, WEST, 0.95, ch.c[1] / 2. + 0.02);
    PUTS("Papers", many(sized(piece(p, "things", "papers"), 0.42, 0.34, 0.12), 2), 1024, at(a.c[0], a.c[1], ch.c[2], 78.));
    lit(p, 1., 0.55, 6);
    sky(p, EAST, 0, "casement", 420., d3(0.92, 0.95, 1.));
    done(p, (All){DAY, 0.15, 0.25, 0.}, (const Cam[]){{"Bedroom", d3(0.75, 0.35, 1.50), d3(w * 0.56, d * 0.80, 0.86), 20., 0.}, {"Bedroom_Bed", d3(c - 1.9, d - 2.7, 1.35), d3(c + 0.1, d - 0.7, 0.68), 32., 0.}, {"Bedroom_Window", d3(c - 0.6, 0.6, 1.40), d3(w - 0.4, d * 0.52, 0.95), 26., 0.}}, out);
}
static void cell(Plan *p, RoomPlan *out) {
    double w = p->w, d = p->d; const Hole holes[] = {{NORTH, 0, "barred"}, {EAST, 1, "bars"}};
    shell(p, "stone", "flagstone", "stone", holes, 2, (RD3Opt){0});
    passage(p, 1);
    RRoomPiece bed = piece(p, "bed", "pallet"); double bd = bed.size.c[0] / 2.;
    bed.fill = 1.;
    PUTS("Pallet", bed, 2048, at(bd + 0.06, d - 1.15, 0., 0.));
    PUTS("Bucket", piece(p, "things", "bucket"), 1024, at(1.45, d - 0.36, 0., 40.));
    PUTS("Chains", piece(p, "things", "chains"), 1024, up(p, NORTH, w - 1.15, 0.98), up(p, WEST, 1.0, 0.98));
    PUTS("Stool", piece(p, "seat", "stool"), 1024, at(w - 1.35, d - 1.35, 0., 20.));
    PUTS("Straw", sized(piece(p, "things", "straw"), 2.2, 2.0, 0.05), 512, at(1.35, d - 1.5, 0., 0.));
    PUTS("Lantern", piece(p, "lamp", "lantern"), 1024, at(w - 1.35, d - 1.35, 0.46, 70.));
    lit(p, 6., 1., 6);
    sky(p, NORTH, 0, "barred", 120., d3(0.60, 0.74, 1.));
    done(p, (All){NIGHT, 0.8, 0.35, 0.05}, (const Cam[]){{"Cell", d3(w - 0.35, 0.40, 1.55), d3(w * 0.36, d * 0.78, 0.92), 19., 0.}, {"Cell_Bed", d3(2.3, d - 2.6, 1.15), d3(0.55, d - 0.9, 0.42), 28., 0.}, {"Cell_Door", d3(0.8, d - 0.9, 1.45), d3(w - 0.1, 1.0, 1.00), 24., 0.}}, out);
}
static void laboratory(Plan *p, RoomPlan *out) {
    double w = p->w, d = p->d; const Hole holes[] = {{WEST, 1, "slide"}, {EAST, 1, "slit"}};
    shell(p, "panel", "deck", "deck", holes, 2, (RD3Opt){0});
    RRoomPiece desk = piece(p, "desk", "work"); double dw = desk.size.c[0], dd = desk.size.c[1], u0 = 1.4, u1 = 1.4 + dw + 0.25;
    PUTS("Desk", desk, 2048, at(u0, d - dd / 2. - 0.05, 0., 0.), at(u1, d - dd / 2. - 0.05, 0., 0.));
    PUTS("Chair", piece(p, "seat", "office"), 2048, at(u0 - 0.1, d - 1.30, 0., 165.), at(u1 + 0.1, d - 1.40, 0., 205.));
    PUTS("Tank", piece(p, "things", "tank"), 2048, at(w - 1.15, d - 1.15, 0., 0.));
    RRoomPiece bench = sized(piece(p, "table", "counter"), 2.4, 0.86, 0.92); double bh = bench.size.c[2];
    PUTS("Bench", bench, 2048, at(w / 2. + 0.3, d / 2. - 0.35, 0., 0.));
    PUTS("Glassware", piece(p, "things", "glassware"), 1024, at(w / 2. - 0.25, d / 2. - 0.38, bh, 0.), at(w / 2. + 0.95, d / 2. - 0.28, bh, 180.));
    RRoomPiece locker = piece(p, "cupboard", "locker"); D3 ld = locker.size;
    PUTS("Locker", locker, 2048, by(p, SOUTH, 1.0 + (ld.c[0] + 0.02) * 0., ld.c[1] / 2. + 0.06), by(p, SOUTH, 1.0 + (ld.c[0] + 0.02) * 1., ld.c[1] / 2. + 0.06));
    stand(p, "Rack", piece(p, "shelf", "rack"), EAST, d - 1.1, 0.06, 2048);
    PUTS("Stool", piece(p, "seat", "stool"), 1024, at(w / 2. - 0.2, d / 2. - 1.15, 0., 10.), at(w / 2. + 1.05, d / 2. + 0.42, 0., 190.));
    lit(p, 1., 0.50, 14);
    done(p, (All){NIGHT, 0.45, 0.50, 0.}, (const Cam[]){{"Laboratory", d3(0.50, 0.45, 1.62), d3(w * 0.66, d * 0.76, 1.05), 19., 0.}, {"Laboratory_Bench", d3(w / 2. - 1.3, d / 2. - 1.6, 1.50), d3(w / 2. + 0.35, d / 2. - 0.3, 0.98), 30., 0.}, {"Laboratory_Tank", d3(w - 3.4, d - 2.9, 1.45), d3(w - 1.0, d - 0.9, 1.05), 27., 0.}}, out);
}
static void office(Plan *p, RoomPlan *out) {
    double w = p->w, d = p->d; const Hole holes[] = {{NORTH, 1, "sash"}, {EAST, 1, "glazed"}, {NORTH, 0, "sash"}};
    shell(p, "brick", "planks", "plaster", holes, 3, (RD3Opt){0});
    RRoomPiece desk = piece(p, "desk", "work"); double dh = desk.size.c[2], x = w / 2. - 0.1, y = d - 1.95;
    PUTS("Desk", desk, 2048, at(x, y, 0., 180.));
    PUTS("Chair", piece(p, "seat", "office"), 2048, at(x + 0.05, y + 0.72, 0., 12.));
    PUTS("Visitor", piece(p, "seat", "chair"), 1024, at(x - 0.5, y - 0.95, 0., 200.), at(w - 1.9, 0.45, 0., 170.));
    PUTS("Papers", sized(piece(p, "things", "papers"), 0.80, 0.50, 0.12), 1024, at(x + 0.27, y + 0.04, dh, 176.));
    PUTS("DeskLamp", piece(p, "lamp", "table"), 1024, at(x + 0.60, y - 0.20, dh, 200.));
    PUTS("Computer", piece(p, "things", "monitor"), 1024, at(x - 0.31, y + 0.02, dh, 191.));
    stand(p, "Bookcase", piece(p, "shelf", "bookcase"), WEST, d - 0.75, 0.03, 2048);
    stand(p, "Drawers", piece(p, "cupboard", "drawers"), NORTH, w - 0.75, 0.04, 1024);
    stand(p, "Sofa", many(sized(piece(p, "seat", "sofa"), 1.55, 0.88, 0.82), 2), WEST, 1.15, 0.06, 2048);
    PUTS("Rug", piece(p, "rug", "woven"), 2048, at(x - 0.2, y - 0.7, 0., 3.));
    PUTS("Curtain", sized(piece(p, "things", "curtain"), 1.75, 0.15, 2.50), 2048, up(p, NORTH, 1.0, 0.), up(p, NORTH, 3.0, 0.));
    PUTS("CeilingLamp", piece(p, "lamp", "ceiling"), 1024, at(x, y - 0.6, p->h, 0.));
    PUTS("Picture", sized(piece(p, "things", "picture"), 0.80, 0.04, 0.60), 1024, up(p, WEST, 1.15, 1.42));
    lit(p, 1., 0.7, 8);
    for (size_t k = 0; k < 2; k++) sky(p, NORTH, k, "sash", 300., d3(1., 0.80, 0.58));
    done(p, (All){EVENING, 0.5, 0.30, 0.03}, (const Cam[]){{"Office", d3(w - 0.40, 0.35, 1.60), d3(w * 0.36, d * 0.78, 0.94), 20., 0.}, {"Office_Desk", d3(x + 0.95, y + 1.35, 1.55), d3(x - 0.02, y - 0.05, 0.86), 27., -0.75}, {"Office_Sofa", d3(3.1, 0.55, 1.35), d3(0.4, 1.55, 0.66), 26., 0.}}, out);
}
void room_whole(Mem *m, Text kind, D2 size, uint64_t seed, RoomPlan *out) {
    static const struct { const char *kind, *style; void (*put)(Plan *p, RoomPlan *out); } KINDS[] = {{"tavern", "medieval", tavern}, {"bedroom", "modern", bedroom}, {"cell", "medieval", cell}, {"laboratory", "scifi", laboratory}, {NULL, "worn", office}};
    size_t i = 0;
    while (KINDS[i].kind && !IS(kind, KINDS[i].kind)) i++;
    Plan p = {.m = m, .w = size.c[0], .d = size.c[1], .h = 3., .seed = seed, .style = KINDS[i].style, .lights = json_out(m, false)};
    *out = (RoomPlan){0};
    json_open(&p.lights, '[');
    KINDS[i].put(&p, out);
}
