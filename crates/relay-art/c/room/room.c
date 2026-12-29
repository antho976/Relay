// Which piece it is, and its parts. The C of src/world/room/mod.rs.
#include "room/pieces.h"
#include "world/built.h"
#include "kit/kit.h"

/// How its boards are planed.
static Cut cut_of(const RRoomPiece *p) {
    double a = p->age; Text of = p->with.n ? p->with.p[0] : (Text){"", 0};
    if (IS(of, "stone") || IS(of, "flagstone") || IS(of, "timber")) return CUT(0.012 + 0.006 * a, 0.006 + 0.004 * a, 0.010, 0, 0.06 + 0.16 * a);
    if (IS(p->style, "medieval")) return CUT(0.0032 + 0.002 * a, 0.0010 + 0.0012 * a, 0., 0, 0.05 + 0.25 * a);
    if (IS(p->style, "worn")) return CUT(0.0022, 0.0007 + 0.0008 * a, 0., 0, 0.05 + 0.25 * a);
    return CUT(0.0012, 0., 0., 0, 0.);
}
static const struct { const char *what; void (*put)(Shop *s, const RRoomPiece *p); } PIECES[] = {
    {"seat", seat_seat}, {"table", desk_table}, {"desk", desk_table}, {"shelf", store_store}, {"cupboard", store_store}, {"bed", soft_bed}, {"rug", soft_rug}, {"lamp", lit_lamp}, {"things", trinket_things},
    {"wall", bare_wall}, {"floor", bare_floor}, {"ceiling", bare_ceiling}, {"door", bare_door}, {"window", bare_window}, {"corner", bare_corner}};
static Shop built(Mem *m, const RRoomPiece *p, RShopOnly only, uint8_t level, bool lit) {
    double large = most(most(most(0., p->size.c[0]), p->size.c[1]), p->size.c[2]); size_t i = 0;
    Shop s = joiner_new(m, p->seed, (uint8_t)lower_n((size_t)p->detail + level, 4), only, p->open, large * 8e-6);
    s.cut = cut_of(p);
    s.lit = lit;
    while (i < COUNT(PIECES) && !IS(p->what, PIECES[i].what)) i++;
    if (i < COUNT(PIECES)) PIECES[i].put(&s, p); else cook_kitchen(&s, p);
    return s;
}

static RoomParts parts_of(Mem *m, const Shop *s) {
    RoomParts o = {0};
    for (size_t i = 0; i < SHOP_MOST; i++) {
        if (!joiner_has(s, i)) continue;
        RoomPart a = {.part = (uint8_t)i, .mat = s->groups.p[i].mat, .mover = s->groups.p[i].mover}; const Skin *k = &s->w.parts[i];
        for (int c = 0; c < 3; c++) { a.lo.c[c] = 1.7976931348623157e308; a.hi.c[c] = -1.7976931348623157e308; }
        for (size_t j = 0; j < k->p.n; j++) for (int c = 0; c < 3; c++) { a.lo.c[c] = least(a.lo.c[c], (double)k->p.p[j].c[c]); a.hi.c[c] = most(a.hi.c[c], (double)k->p.p[j].c[c]); }
        PUSH(m, o, a);
    }
    return o;
}
/// What no piece can be: a size that is no number, or one so large that it never ends.
static Why odd(const RRoomPiece *p) {
    for (int k = 0; k < 3; k++) if (!(p->size.c[k] > 0. && p->size.c[k] <= 1000.)) return "a piece of a room is over 0 and up to 1000 m each way";
    if (!(p->age >= 0. && p->age <= 1.) || !(p->fill >= 0. && p->fill <= 1.) || !isfinite(p->open)) return "its age and how full it is are from 0 to 1";
    return NULL;
}
Why room_split(Mem *m, const RRoomPiece *p, RoomWhole *out) {
    Why why = odd(p);
    if (why) return why;
    Shop s = built(m, p, (RShopOnly){.is = SHOP_ONLY_ALL}, 0, false);
    *out = (RoomWhole){parts_of(m, &s), s.movers};
    return NULL;
}
Why room_mats(Mem *m, const RRoomPiece *p, RoomParts *out) {
    Why why = odd(p);
    if (why) return why;
    Shop s = built(m, p, p->only, 0, false);
    *out = parts_of(m, &s);
    return NULL;
}
Why room_lights(Mem *m, const RRoomPiece *p, RoomLights *out) {
    Why why = odd(p);
    if (why) return why;
    Shop s = built(m, p, (RShopOnly){.is = SHOP_ONLY_ALL}, 0, true);
    *out = s.lights;
    return NULL;
}

static Mesh nothing(Mem *m) { return mesh_of_tris(m, (V3s){0}, (Tris){0}); }
static Why whole_(Mem *m, const void *of, uint8_t level, const WorldNeeds *needs, Meshes *out) {
    const RRoomPiece *p = of;
    (void)needs;
    Shop s = built(m, p, p->only, level, false);
    for (size_t i = 0; i < SHOP_MOST; i++) { Mesh one = joiner_has(&s, i) ? mason_lent(&s.w, i) : nothing(m); PUSH(m, *out, one); }
    return NULL;
}
Why room_grow(Mem *m, const RGrown *g, const WorldNeeds *needs, Mesh *out) {
    if (g->what.is == GROWN_KIND_SNAP) return snug_grown(m, g, needs, out);
    if (g->what.is != GROWN_KIND_ROOM) return wild_grow(m, g, needs, out);
    const RRoomPiece *p = g->what.room; Why why = odd(p);
    if (why) return why;
    if (g->part >= SHOP_MOST) { *out = nothing(m); return NULL; }
    if (!needs->kept) {
        Shop s = built(m, p, p->only, g->level, false);
        *out = joiner_has(&s, g->part) ? mason_lent(&s.w, g->part) : nothing(m);
        return NULL;
    }
    Text said = recipe_debug(m, recipe_way_RRoomPiece(), p); const char *name = wild_why(m, "%d %.*s", g->level, WHY_TEXT(said));
    return last_part(m, needs, (Text){name, strlen(name)}, g->part, g->level, whole_, p, out);
}
