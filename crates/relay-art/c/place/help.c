// What c/call asks of rooms, of skies and of places, answered by c/room, c/ask and here.
#include "place/place.h"
#include <stddef.h>
#include "ask/ask.h"
#include "cave/help.h"
#include "room/paint.h"
#include "room/plan.h"
#include "room/pieces.h"

#define STORE(s) ((CallStore *)star_of(s))
_Static_assert(sizeof(CallLooks) == sizeof(RoomLooks) && offsetof(CallLooks, kind) == offsetof(RoomLooks, kind) && offsetof(CallLooks, half) == offsetof(RoomLooks, half), "looks differ");
static RoomLooks looks(const CallLooks *l) { return (RoomLooks){l->style, l->color, l->cloth, l->glow, l->age, l->seed, l->half, l->kind}; }

/// The corners of all of it, or of one thing that moves.
static void reach(const RoomWhole *w, int mover, D3 *lo, D3 *hi) {
    for (int k = 0; k < 3; k++) { lo->c[k] = 1.7976931348623157e308; hi->c[k] = -1.7976931348623157e308; }
    for (size_t i = 0; i < w->parts.n; i++) {
        const RoomPart *p = &w->parts.p[i];
        if (mover >= 0 && p->mover != mover) continue;
        for (int k = 0; k < 3; k++) { lo->c[k] = least(lo->c[k], p->lo.c[k]); hi->c[k] = most(hi->c[k], p->hi.c[k]); }
    }
}
static void room(Star *s, const RRoomPiece *of, CallRoom *out) {
    Mem *m = STORE(s)->m;
    RoomWhole w = {0}; RoomParts mats = {0}; RShape cover;
    *out = (CallRoom){0};
    Why why = room_split(m, of, &w);
    if (!why) why = room_mats(m, of, &mats);
    if (why) { star_fail(s, "%s", why); return; }
    for (size_t i = 0; i < w.parts.n; i++) PUSH(m, out->parts, (CallRoomPart){w.parts.p[i].part, recipe_words(w.parts.p[i].mat), w.parts.p[i].mover});
    for (size_t i = 0; i < mats.n; i++) PUSH(m, out->mats, (CallRoomPart){mats.p[i].part, recipe_words(mats.p[i].mat), -1});
    for (size_t i = 0; i < w.movers.n; i++) {
        const RoomMover *o = &w.movers.p[i];
        CallMover c = {.name = o->name, .at = o->at, .axis = o->axis, .slides = o->slides, .most = o->most};
        reach(&w, (int)i, &c.lo, &c.hi);
        PUSH(m, out->movers, c);
    }
    if (soft_covers(m, of, &cover)) PUSH(m, out->covers, (CallPart){recipe_words("Blanket"), cover});
    reach(&w, -1, &out->lo, &out->hi);
}
static bool room_stuffs(Star *s, Text name, const CallLooks *l, RStuff *out) { RoomLooks k = looks(l); return room_stuff(STORE(s)->m, name, &k, out); }
static bool room_layers(Star *s, Text name, const CallLooks *l, RLayers *out) { RoomLooks k = looks(l); *out = (RLayers){0}; return room_coats(STORE(s)->m, name, &k, out); }
static bool room_shine(Star *s, Text name, RStuff *out) { (void)s; return room_sheen(name, out); }
static void whole_room(Star *s, Text kind, D2 size, uint64_t seed, CallWhole *out) {
    Mem *m = STORE(s)->m;
    RoomPlan p = {0};
    room_whole(m, kind, size, seed, &p);
    *out = (CallWhole){0};
    for (size_t i = 0; i < p.items.n; i++) {
        const RoomItem *o = &p.items.p[i]; const RoomLooks *l = &o->looks;
        PUSH(m, out->items, (CallItem){o->name, o->piece, {l->style, l->color, l->cloth, l->glow, l->age, l->seed, l->half, l->kind}, o->at, o->size});
    }
    for (size_t i = 0; i < p.renders.n; i++) PUSH(m, out->renders, (CallAsk){p.renders.p[i].name, p.renders.p[i].ask});
}
static bool sky(Star *s, const Json *ask) { SkyAsk out; return ask_sky(s, ask, &out); }
void stead_help(CallHelp *h) {
    h->room = room; h->room_stuff = room_stuffs; h->room_coats = room_layers; h->room_sheen = room_shine; h->room_whole = whole_room;
    h->sky = sky;
    h->cavern = cavern_help; h->crypt = crypt_parts;
    h->grow = stead_grow;
}
