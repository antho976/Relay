// A whole place put together from parts, each held as a few numbers. src/place/mod.rs `lay`.
#include "place/lie.h"
#include "base/sort.h"
#include "road/road.h"
#include <stdarg.h>
#include <stdio.h>

LIST(Own, Owns);
static Text text_v(Mem *m, const char *how, va_list a) {
    va_list b;
    va_copy(b, a);
    int n = vsnprintf(NULL, 0, how, b);
    va_end(b);
    Bytes o = {0};
    SIZED(m, o, (size_t)(n < 0 ? 0 : n) + 1);
    if (n > 0) vsnprintf((char *)o.p, o.n, how, a);
    return (Text){(char *)o.p, (size_t)(n < 0 ? 0 : n)};
}
bool stead_bad(Laying *l, const RSpan *at, const char *fix, const char *how, ...) {
    va_list a;
    va_start(a, how);
    *l->wrong = (PlaceWrong){*at, text_v(l->m, how, a), recipe_words(fix)};
    va_end(a);
    return false;
}
static Text say(Mem *m, const char *how, ...) __attribute__((format(printf, 2, 3)));
static Text say(Mem *m, const char *how, ...) { va_list a; va_start(a, how); Text t = text_v(m, how, a); va_end(a); return t; }
#define SAID(t) (int)(t).n, (t).p
static double rounded(double x) { return round(x * 1e4) / 1e4; }

static void tell_put(Laying *l, Text mesh, Text note);
bool stead_need(Laying *l, Text mesh, const RSpan *at, PlaceBuilt *out) {
    if (l->needs->built(l->needs->of, mesh, out)) return true;
    Text t = recipe_debug(l->m, recipe_way_Text(), &mesh);
    return stead_bad(l, at, "end it with .done()", "the place has %.*s, which the recipe does not finish", SAID(t));
}
const Own *stead_own(Laying *l, Text mesh, const PlaceBuilt *b) {
    for (size_t i = 0; i < l->owns.n; i++) if (recipe_alike(l->owns.p[i].mesh, mesh)) return l->owns.p[i].own;
    const Mesh *of = b->mesh; const Layer *slot = mesh_layer(of, "mat");
    // Nothing stands on water or in a fall.
    Flags out = {0}; bool any = false;
    for (size_t i = 0; i < b->mats.n; i++) { uint8_t w = lie_in(&l->wet, b->mats.p[i]); PUSH(l->m, out, w); any |= w; }
    if (slot && slot->data.kind != OF_U32) slot = NULL;
    Own o = {.mesh = of, .many = of->corners.n / 3};
    if (any && slot) {
        Ids left = {0};
        for (size_t t = 0; t < o.many; t++) if (!(t < slot->data.u32.n && slot->data.u32.p[t] < out.n && out.p[slot->data.u32.p[t]])) PUSH(l->m, left, (uint32_t)t);
        if (left.n < o.many) { o.which = left; o.many = left.n; }
    }
    V3 lo = v3(FLT_MAX, FLT_MAX, FLT_MAX), hi = mul(lo, -1.f);
    for (size_t i = 0; i < of->at.n; i++) { lo = lower(lo, of->at.p[i]); hi = upper(hi, of->at.p[i]); }
    o.mid = mul(add(lo, hi), 0.5f);
    for (size_t i = 0; i < of->at.n; i++) o.far = mostf(o.far, len(sub(of->at.p[i], o.mid)));
    // A place asks for all its trees at once, so each is kept as large as it is and no larger.
    Mem own;
    mem_open(&own);
    Tri3s tris = {0};
    SIZED(&own, tris, o.many);
    for (size_t i = 0; i < o.many; i++) tris.p[i] = own_tri(&o, i);
    const Wide tree = bvh_wide_over(&own, tris, l->needs->threads);
    SIZED(l->m, o.tree.nodes, tree.nodes.n);
    copy(o.tree.nodes.p, tree.nodes.p, tree.nodes.n * sizeof *tree.nodes.p);
    SIZED(l->m, o.tree.leaves, tree.leaves.n);
    copy(o.tree.leaves.p, tree.leaves.p, tree.leaves.n * sizeof *tree.leaves.p);
    mem_close(&own);
    Owns box = {0};
    PUSH(l->m, box, o);
    PUSH(l->m, l->owns, (Stood){mesh, box.p, xf_none()});
    return box.p;
}
static Many many_new(Laying *l, const Own *own, const Twins *twins, float reach) {
    Many o = {.own = own}; float widest = 0.f;
    for (size_t i = 0; i < twins->n; i++) {
        Xf x = xf_of(&twins->p[i].xf); Ball b = {xf_point(&x, own->mid), own->far * (float)stead_scale(&x)};
        PUSH(l->m, o.xfs, x); PUSH(l->m, o.balls, b);
        widest = mostf(widest, b.r);
    }
    o.cell = mostf(widest + reach, 0.05f);
    for (size_t i = 0; i < o.balls.n; i++) { V3 c = o.balls.p[i].at; Cell at = {{int32_of(floorf(c.c[0] / o.cell)), int32_of(floorf(c.c[1] / o.cell)), 0}}; stead_net_put(l->m, &o.net, at); }
    return o;
}

// ---- rows
/// Where the line is after `s` metres, and which way it goes there.
static D2 row_at(const D2s *line, double s, D2 *way) {
    double left = s; D2 at = AT(*line, 0);
    *way = (D2){{1., 0.}};
    for (size_t i = 0; i + 1 < line->n; i++) {
        D2 a = line->p[i], b = line->p[i + 1]; double x = b.c[0] - a.c[0], y = b.c[1] - a.c[1], l = hypot(x, y);
        *way = (D2){{x / l, y / l}};
        at = (D2){{a.c[0] + way->c[0] * left, a.c[1] + way->c[1] * left}};
        if (left <= l) break;
        left -= l;
    }
    return at;
}
/// The line its fronts stand on, half its width to one side.
static D2s row_beside(Mem *m, const RPlaceRow *r, double sign) {
    D2s o = {0};
    for (size_t i = 0; i < r->line.n; i++) {
        D2 a = r->line.p[i ? i - 1 : 0], b = r->line.p[i + 1 < r->line.n ? i + 1 : r->line.n - 1], p = r->line.p[i];
        double l = most(hypot(b.c[0] - a.c[0], b.c[1] - a.c[1]), 1e-9);
        PUSH(m, o, (D2){{p.c[0] - (b.c[1] - a.c[1]) / l * sign * r->wide / 2., p.c[1] + (b.c[0] - a.c[0]) / l * sign * r->wide / 2.}});
    }
    return o;
}
/// Along x at its foot, as high as a man; and its front there.
static bool foot(Laying *l, Text mesh, const RSpan *at, double out[3]) {
    PlaceBuilt b;
    if (!stead_need(l, mesh, at, &b)) return false;
    float some[3] = {0};
    for (int all = 0; all < 2; all++) {
        float lo = all ? -FLT_MAX : 0.25f, hi = all ? FLT_MAX : 2.2f;
        some[0] = FLT_MAX; some[1] = -FLT_MAX; some[2] = FLT_MAX;
        for (size_t i = 0; i < b.mesh->at.n; i++) {
            V3 p = b.mesh->at.p[i];
            if (!(p.c[2] >= lo && p.c[2] <= hi)) continue;
            some[0] = leastf(some[0], p.c[0]); some[1] = mostf(some[1], p.c[0]); some[2] = leastf(some[2], p.c[1]);
        }
        if (some[1] > some[0]) break;
    }
    out[0] = (double)some[0]; out[1] = (double)some[1]; out[2] = (double)-some[2];
    return true;
}
typedef struct { RPlaceItem is; bool own, crowd; } Doing;    // own: it was put by itself, and not by a row; crowd: it is one of many alike, held as those that are strewn
LIST(Doing, Doings);
static bool row_puts(Laying *l, const RPlaceRow *r, Doings *out) {
    Mem *m = l->m; const double whole_ = stead_long(r); size_t count = 0;
    for (int side = 0; side < 2; side++) {
        if (!r->sides.c[side]) continue;
        const double sign = side ? -1. : 1.;
        // Side by side along a line that bends: front corner to front corner along that side of it, so that no wall gapes there.
        D2s curb = {0};
        if (!r->every.is && r->wide > 0. && r->line.n > 2) curb = row_beside(m, r, sign);
        double long_ = whole_, s = 0.;
        if (curb.n) { RPlaceRow on = *r; on.line = curb; long_ = stead_long(&on); }
        size_t last = SIZE_MAX; const size_t n = r->things.n;
        for (size_t i = 0;; i++) {
            // Never the same beside itself, where there are others.
            size_t k = place((double)(luck(i, 20 + side, r->seed) * (float)n)) % n;
            if (k == last) k = (k + 1 + place((double)(luck(i, 22, r->seed) * (float)(n - 1)))) % n;
            double f[3];
            if (!foot(l, r->things.p[k], &r->span, f)) return false;
            const double w = f[1] - f[0], front = f[2], mid = r->every.is ? s : s + w / 2., shift = -(f[0] + f[1]) / 2.;
            if (mid > long_ + 1e-6 || (!r->every.is && s + w > long_ + w * 0.25) || count >= 4000) break;
            // Its front looks to -y: over the line from either side, or along beside it where it stands on that.
            const double turn = r->wide <= 0. || !side ? 0. : 180., off = r->wide <= 0. ? 0. : r->wide / 2. + front;
            RPlacePut p = {.mesh = r->things.p[k], .high = {.is = PLACE_HIGH_ON, .on = {.sink = r->sink}}, .kind = r->kind, .props = {.kind = JSON_OBJECT}, .span = r->span};
            D2 way; double yaw;
            if (curb.n) {
                D2 a = row_at(&curb, s, &way), b; double t = w;
                for (int e = 0; e < 8; e++) { b = row_at(&curb, s + t, &way); t += w - hypot(b.c[0] - a.c[0], b.c[1] - a.c[1]); }
                b = row_at(&curb, s + t, &way);
                way = (D2){{(b.c[0] - a.c[0]) / w, (b.c[1] - a.c[1]) / w}};
                yaw = degrees(atan2(way.c[1], way.c[0])) + turn;
                double sn = sin(radians(yaw)), cs = cos(radians(yaw));
                p.at = (D2){{(a.c[0] + b.c[0]) / 2. - way.c[1] * sign * front + cs * shift, (a.c[1] + b.c[1]) / 2. + way.c[0] * sign * front + sn * shift}};
                s += t + r->gap;
            } else {
                D2 q = row_at(&r->line, mid, &way);
                yaw = degrees(atan2(way.c[1], way.c[0])) + turn;
                double sn = sin(radians(yaw)), cs = cos(radians(yaw));
                p.at = (D2){{q.c[0] + -way.c[1] * sign * off + cs * shift, q.c[1] + way.c[0] * sign * off + sn * shift}};
                s += most(r->every.is ? r->every.v : w + r->gap, 0.05);
            }
            p.rot = d3(0., 0., yaw);
            PUSH(m, *out, (Doing){{.is = PLACE_ITEM_PUT, .put = p}, false, false});
            count++;
            last = k;
        }
    }
    return true;
}

// ---- a town
/// What stands along the streets of the land, each put as if it had been told by itself.
static bool town_puts(Laying *l, const RPlaceTown *t, Doings *out) {
    const RAssetRecipe *a = place_asset(l->recipe, l->place->land); Mem *m = l->m; const RTexts *all[ROAD_GOODS] = {&t->houses, &t->lamps, &t->trees, &t->signs}; RoadFeet feet[ROAD_GOODS] = {{0}}; const RPart *p = place_part(a, GROWN_KIND_LAND); const Ground *g; int held;
    if (!p || !place_kind(p, GROWN_KIND_LAND)->land.marks.roads.n) return stead_bad(l, &t->span, "land = world.terrain(300, 8, \"hills\", roads=[{\"at\": (0, 0), \"kind\": \"town\"}])", "p.town() stands along a land's roads, and %.*s has none", SAID(l->place->land));
    for (int i = 0; i < ROAD_GOODS; i++) for (size_t k = 0; k < all[i]->n; k++) {
        double f[3]; PlaceBuilt b;
        if (!foot(l, all[i]->p[k], &t->span, f) || !stead_need(l, all[i]->p[k], &t->span, &b)) return false;
        PUSH(m, feet[i], (RoadFoot){f[0], f[1], f[2], (double)b.hi.c[1]});
    }
    Why why = terra_of(m, &place_kind(p, GROWN_KIND_LAND)->land, l->needs->world, &g, &held);
    if (why) return stead_bad(l, &t->span, "", "%s", why);
    const RoadSpots spots = road_plots(m, g, feet, t->gap, t->every, t->seed); const V3 by = xf_point(&p->xf, v3(0.f, 0.f, 0.f)); size_t n[ROAD_GOODS] = {0};
    terra_done(l->needs->world, held);
    for (size_t i = 0; i < spots.n; i++) {
        const RoadSpot *q = &spots.p[i];
        size_t same = 0;
        for (size_t k = 0; k < spots.n; k++) same += spots.p[k].of == q->of && spots.p[k].which == q->which;
        n[q->of < ROAD_GOODS ? q->of : 0]++;
        PUSH(m, *out, (Doing){{.is = PLACE_ITEM_PUT, .put = {.mesh = AT(*all[q->of], q->which), .at = d2(q->at.c[0] + (double)by.c[0], q->at.c[1] + (double)by.c[1]), .high = {.is = PLACE_HIGH_AT, .at = q->at.c[2] + (double)by.c[2]}, .rot = d3(0., 0., q->yaw), .kind = t->kind, .props = {.kind = JSON_OBJECT}, .span = t->span}}, false, q->of != ROAD_LAMPS && same > 3});
    }
    if (t->houses.n && !n[ROAD_HOUSES]) return stead_bad(l, &t->span, "roads=[{.., \"kind\": \"street\", \"plots\": 14}]", "p.town() found no room for a house: say \"plots\", metres of level ground beside a road, or a \"town\"");
    tell_put(l, l->place->land, say(m, "p.town(): %zu houses, %zu lamps, %zu trees, %zu signs", n[ROAD_HOUSES], n[ROAD_LAMPS], n[ROAD_TREES], n[ROAD_SIGNS]));
    return true;
}

// ---- what is put
/// Where an asset's own water throws up spray, put there.
static Why thrown(Laying *l, Text asset, const Xf *put) {
    const RAssetRecipe *a = place_asset(l->recipe, asset); Mem *m = l->m;
    PlaceSprays all = {0};
    for (size_t i = 0; a && i < a->parts.n; i++) {
        const RGrownKind *k = place_kind(&a->parts.p[i], GROWN_KIND_WATER);
        if (!k) continue;
        PlaceSprays some = {0};
        const RGrownWater *w = k->water;
        if (w->is == GROWN_WATER_FALLS) {
            Splashes feet = {0}; Why why = falls_feet(m, &w->falls, l->needs->world, &feet);
            if (why) return why;
            for (size_t j = 0; j < feet.n; j++) PUSH(m, some, (PlaceSpray){feet.p[j].at, feet.p[j].high, feet.p[j].half});
        } else if (w->is == GROWN_WATER_OF) {
            const Ground *g; int held; Why why = terra_of(m, &w->of, l->needs->world, &g, &held);
            if (why) return why;
            for (size_t j = 0; j < g->feet.n; j++) { Splash f = g->feet.p[j]; PUSH(m, some, (PlaceSpray){f.at, f.half * 1.1f + f.high * 0.55f, leastf(f.high * f.high * 0.06f, 0.8f)}); }
            terra_done(l->needs->world, held);
        } else if (w->is == GROWN_WATER_DOWN) {
            const RDown *d = &w->down; float z = (float)(d->pool.is ? d->pool.v : -d->low);
            PUSH(m, some, (PlaceSpray){v3((float)d->at, -0.25f, z + 0.12f), (float)d->wide * 0.42f, (float)least(d->size.c[2] / (double)(d->n ? d->n : 1) * 0.55 + d->low * 0.1, 0.35)});
        }
        for (size_t j = 0; j < some.n; j++) { some.p[j].at = xf_point(put, xf_point(&a->parts.p[i].xf, some.p[j].at)); PUSH(m, all, some.p[j]); }
    }
    for (size_t j = 0; j < all.n; j++) PUSH(m, l->out->spray, all.p[j]);
    return NULL;
}
/// Degrees round X, Y and Z of a turn, as `xf_at` takes them.
static D3 angles(const Turned *r) {
    float y = asinf(withinf(-r->r[2].c[0], -1.f, 1.f)), x, z = 0.f;
    if (cosf(y) > 1e-5f) { x = atan2f(r->r[2].c[1], r->r[2].c[2]); z = atan2f(r->r[1].c[0], r->r[0].c[0]); } else x = atan2f(-r->r[1].c[2], r->r[1].c[1]);
    return d3(degrees((double)x), degrees((double)y), degrees((double)z));
}
LIST(uint64_t, Keys);
static void sort_floats(Mem *m, Floats *l) {
    Keys k = {0};
    for (size_t i = 0; i < l->n; i++) PUSH(m, k, (uint64_t)((int64_t)rank(l->p[i]) + 2147483648) << 32 | i);
    sort_numbers(k.p, k.n);
    Floats o = {0};
    for (size_t i = 0; i < k.n; i++) PUSH(m, o, l->p[(uint32_t)k.p[i]]);
    *l = o;
}
/// On the highest of these at a place; the last of two as high.
static bool top_of(const Stoods *floor_, double x, double y, float *z) {
    bool any = false; float o;
    for (size_t i = 0; i < floor_->n; i++) if (stead_top(&floor_->p[i], x, y, &o, NULL) && (!any || rank(o) >= rank(*z))) { any = true; *z = o; }
    return any;
}
static const PlacePlaced *last_placed(const Laying *l, Text n) { for (size_t i = l->out->placed.n; i--;) if (recipe_alike(l->out->placed.p[i].mesh, n)) return &l->out->placed.p[i]; return NULL; }
static const Stood *stood_there(const Laying *l, Text n, bool last) {
    const Stood *o = NULL;
    for (size_t i = 0; i < l->there.n && (last || !o); i++) if (recipe_alike(l->there.p[i].mesh, n)) o = &l->there.p[i];
    return o;
}
/// How high it stands under another: that one's own rim, or under all of it where it is far deeper.
static bool put_under(Laying *l, const RPlacePut *p, const PlaceBuilt *b, double *z) {
    Text of = p->high.under; const Stood *o = stood_there(l, of, false);
    if (!o) return stead_bad(l, &p->span, "put() it first", "%.*s is not there", SAID(of));
    float lo[2] = {FLT_MAX, FLT_MAX}, hi[2] = {-FLT_MAX, -FLT_MAX}, least_ = FLT_MAX; const Own *t = o->own;
#define CORNERS(q) for (size_t i_ = 0; i_ < t->many * 3; i_++) for (const Tri3 q_ = own_tri(t, i_ / 3), *w_ = &q_; w_; w_ = NULL) for (const V3 *q = &q_.p[i_ % 3]; q; q = NULL)
    CORNERS(q) { for (int k = 0; k < 2; k++) { lo[k] = leastf(lo[k], q->c[k]); hi[k] = mostf(hi[k], q->c[k]); } least_ = leastf(least_, q->c[2]); }
    float near = (hi[0] - lo[0]) * 0.02f, mid = 0.f, best = 0.f; Floats rim = {0};
    CORNERS(q) if (q->c[0] < lo[0] + near || q->c[0] > hi[0] - near || q->c[1] < lo[1] + near || q->c[1] > hi[1] - near) PUSH(l->m, rim, q->c[2]);
    sort_floats(l->m, &rim);
    // Where its water leaves it the rim is far lower: that is not what is seen of it.
    float low = rim.n ? rim.p[rim.n / 12] : 0.f;
    for (size_t i = 0; i < b->mesh->at.n; i++) { V3 q = b->mesh->at.p[i]; float d = hypotf(q.c[0], q.c[1]); if (!i || rank(d) < rank(best)) { best = d; mid = q.c[2]; } }
    // Over a floor that is deeper than the rim it would lie like a lid, and whoever stands there sees neither sky nor sun: then it goes under all of it.
    double under = 0., whole = 0.;
    for (size_t i = 0; i < t->many; i++) {
        const Tri3 q3 = own_tri(t, i); const V3 *q = q3.p;
        double wide = fabs((double)(q[1].c[0] - q[0].c[0]) * (double)(q[2].c[1] - q[0].c[1]) - (double)(q[2].c[0] - q[0].c[0]) * (double)(q[1].c[1] - q[0].c[1]));
        whole += wide;
        if ((q[0].c[2] + q[1].c[2] + q[2].c[2]) / 3.f < low) under += wide;
    }
    if (under > whole * 0.005) low = least_ - 1.f;
    *z = rounded((double)(low - mid) - 0.25);
    return true;
}
/// In a hollow that was cut into a rock.
static bool put_into(Laying *l, RPlacePut *p, const PlaceBuilt *b, D3 *rot, double *z) {
    Text of = p->high.into.of; const PlacePlaced *o = last_placed(l, of);
    if (!o) return stead_bad(l, &p->span, "put() that first", "put() of %.*s into=%.*s, which is not there yet", SAID(p->mesh), SAID(of));
    const RAssetRecipe *a = place_asset(l->recipe, of); size_t many = 0; const RReal5 *h = NULL; const Xf *own = NULL;
    for (size_t i = 0; a && i < a->parts.n; i++) {
        const RGrownKind *k = place_kind(&a->parts.p[i], GROWN_KIND_MASSIF);
        for (size_t j = 0; k && j < k->massif.hollows.n; j++) if (many++ == p->high.into.nth) { h = &k->massif.hollows.p[j]; own = &a->parts.p[i].xf; }
    }
    if (!h) return stead_bad(l, &p->span, "cut it one: world.rock(200, \"tower\", hollow=the door), or {\"width\": 12, \"height\": 20, \"depth\": 10}", "%.*s has %zu hollows, so nothing goes into its %zu", SAID(of), many, p->high.into.nth + 1);
    double face = h->c[0], floor_ = h->c[1], high = h->c[3], deep = h->c[4], turn = radians(face - 90.);
    Xf at = xf_at(o->at, o->rot), xf = xf_after(&at, own);
    float up = (float)(floor_ + high * 0.4); V3 mid = xf_point(&xf, v3(0.f, 0.f, up)), way = unit(sub(xf_point(&xf, v3((float)cos(turn), (float)sin(turn), up)), mid));
    // Its back is where a way in from outside ends.
    const Stood *rock = stood_there(l, of, true); Met m;
    if (!rock) return stead_bad(l, &p->span, "put() it first", "%.*s is not there", SAID(of));
    double back = stead_first(rock, add(mid, mul(way, 6000.f)), mul(way, -1.f), 6000.f, &m) ? (double)(6000.f - m.t) : 0.;
    // Its deepest place stands a step before that, clear of what the rock does there, and it looks out.
    double out_by = back + least((double)b->hi.c[1], deep) + deep * 0.12;
    p->at = (D2){{(double)mid.c[0] + (double)way.c[0] * out_by + p->at.c[0], (double)mid.c[1] + (double)way.c[1] * out_by + p->at.c[1]}};
    rot->c[2] += o->rot.c[2] + face;
    *z = o->at.c[2] + floor_ - p->high.into.sink;
    return true;
}
static bool put_on(Laying *l, const RPlacePut *p, const PlaceBuilt *b, D3 *rot, double *z) {
    const RTexts *on = &p->high.on.on; Stoods floor_ = {0}; float mid;
    for (size_t i = 0; i < l->there.n; i++) if (on->n ? lie_in(on, l->there.p[i].mesh) : recipe_alike(l->there.p[i].mesh, l->place->land)) PUSH(l->m, floor_, l->there.p[i]);
    if (!floor_.n) {
        Bytes t = {0};
        for (size_t i = 0; i < on->n; i++) { if (i) bytes_put(l->m, &t, ", ", 2); bytes_put(l->m, &t, on->p[i].p, on->p[i].n); }
        return stead_bad(l, &p->span, "put() that first: on= is an asset put before this one", "put() of %.*s on %.*s, which is not there yet", SAID(p->mesh), (int)t.n, (const char *)t.p);
    }
    double x = p->at.c[0], y = p->at.c[1];
    if (!top_of(&floor_, x, y, &mid)) return stead_bad(l, &p->span, "say a place on the land (size metres about its middle), a smaller far=, or z= an exact height", "there is no ground at (%.1f, %.1f) for %.*s", x, y, SAID(p->mesh));
    if (p->lean > 0.) {
        // How the ground lies over all it stands on, not at one place.
        double r = (double)mostf(b->hi.c[0] - b->lo.c[0], b->hi.c[1] - b->lo.c[1]) / 2.; const double by[4][2] = {{-r, 0.}, {r, 0.}, {0., -r}, {0., r}};
        float h[4];
        for (int k = 0; k < 4; k++) if (!top_of(&floor_, x + by[k][0], y + by[k][1], &h[k])) h[k] = mid;
        Xf own = xf_at(d3(0., 0., 0.), *rot); Turned t;
        for (int i = 0; i < 3; i++) for (int k = 0; k < 3; k++) t.r[i].c[k] = (float)own.m[i][k];
        t = stead_turn_both(stead_turn_to(unit(v3(h[0] - h[1], h[2] - h[3], 2.f * (float)r)), (float)p->lean), t);
        *rot = angles(&t);
    }
    // On the lowest of what is under its foot, so that no side of it hangs in the air. What is made to reach under its own ground (roots, a
    // foundation) does, unless it was tipped over.
    Xf xf = xf_at(d3(x, y, 0.), *rot); V3s points = {0}, under = {0}; float lo = FLT_MAX, hi = -FLT_MAX, least_ = FLT_MAX, o;
    for (size_t i = 0; i < b->mesh->at.n; i++) { V3 q = xf_point(&xf, b->mesh->at.p[i]); PUSH(l->m, points, q); lo = leastf(lo, q.c[2]); hi = mostf(hi, q.c[2]); }
    const bool own = rot->c[0] == 0. && rot->c[1] == 0.; const float from = own ? mostf(lo, 0.f) : lo;
    for (size_t i = 0; i < points.n; i++) if (points.p[i].c[2] <= from + (hi - from) * 0.06f) PUSH(l->m, under, points.p[i]);
    size_t step = under.n ? (under.n - 1) / 400 + 1 : 1;
    for (size_t i = 0; i < under.n; i += step) if (top_of(&floor_, (double)under.p[i].c[0], (double)under.p[i].c[1], &o)) least_ = leastf(least_, o - (own ? 0.f : under.p[i].c[2]));
    // One wider than the slope it stands on would go under: half its height at most.
    least_ = least_ == FLT_MAX ? mid : mostf(least_, mid - from - (hi - lo) * 0.5f);
    // A stone on the land lies in it, unless it was said how deep or stood on its edge.
    double high, bed = 0.;
    if (stead_stone(l->recipe, p->mesh, &high) && p->high.on.sink == 0. && !on->n && own) bed = high * (double)BEDDED;
    *z = rounded((double)least_ - (p->high.on.sink + bed));
    return true;
}
static bool put(Laying *l, const RPlacePut *said) {
    PlaceBuilt b; RPlacePut p = *said; D3 rot = p.rot; double z = 0.;
    if (!stead_need(l, p.mesh, &p.span, &b)) return false;
    switch (p.high.is) {
    case PLACE_HIGH_AT: z = p.high.at; break;
    case PLACE_HIGH_UNDER: if (!put_under(l, &p, &b, &z)) return false; break;
    case PLACE_HIGH_SAME: {
        const PlacePlaced *o = last_placed(l, p.high.same);
        if (!o) return stead_bad(l, &p.span, "put() that first", "put() of %.*s same=%.*s, which is not there yet", SAID(p.mesh), SAID(p.high.same));
        // What was moved from there is moved so far.
        p.at = (D2){{p.at.c[0] + o->at.c[0], p.at.c[1] + o->at.c[1]}};
        for (int k = 0; k < 3; k++) rot.c[k] = rot.c[k] + o->rot.c[k];
        z = o->at.c[2];
        break;
    }
    case PLACE_HIGH_INTO: if (!put_into(l, &p, &b, &rot, &z)) return false; break;
    default: if (!put_on(l, &p, &b, &rot, &z)) return false;
    }
    D3 at = d3(rounded(p.at.c[0]), rounded(p.at.c[1]), z); Xf xf = xf_at(at, rot);
    PUSH(l->m, l->there, (Stood){p.mesh, stead_own(l, p.mesh, &b), xf});
    Why why = thrown(l, p.mesh, &xf);
    if (why) return stead_bad(l, &p.span, "see art_spec(\"water\")", "%s", why);
    PUSH(l->m, l->out->placed, (PlacePlaced){p.mesh, at, d3(rounded(rot.c[0]), rounded(rot.c[1]), rounded(rot.c[2])), p.kind, p.props, p.span});
    return true;
}

// ---- what is strewn
const RCover *stead_turf(const RRecipe *r, const RPlace *p) {
    const RAssetRecipe *land = place_asset(r, p->land);
    for (size_t i = 0; land && i < r->covers.n; i++) for (size_t k = 0; k < land->parts.n; k++) if (recipe_alike(land->parts.p[k].mat, r->covers.p[i].name)) return r->covers.p[i].coats.n && r->covers.p[i].coats.p[0].dry > 0. ? &r->covers.p[i] : NULL;
    return NULL;
}
static void waters_of(Laying *l) {
    const RAssetRecipe *a = place_asset(l->recipe, l->place->land);
    for (size_t i = 0; a && i < a->parts.n && !l->waters.is; i++) {
        const RGrownKind *k = place_kind(&a->parts.p[i], GROWN_KIND_LAND); const Ground *g; int held;
        if (!k || brook_none(&k->land.marks) || terra_of(l->m, &k->land, l->needs->world, &g, &held)) continue;
        V3 at = xf_point(&a->parts.p[i].xf, v3(0.f, 0.f, 0.f));
        l->waters = (Waters){true, g->n, g->step, {at.c[0], at.c[1]}, brook_off(l->m, g->wet, g->n, g->step), brook_off(l->m, g->way, g->n, g->step)};
        terra_done(l->needs->world, held);
    }
}
/// How far from the eye what is strewn is kept, in metres.
#define CLEAR 0.7f
static bool strewn(Laying *l, const RStrew *s, size_t *all) {
    Mem *m = l->m; PlaceLaid *out = l->out; LieList things = {0};
    for (size_t i = 0; i < s->things.n; i++) {
        PlaceBuilt b;
        if (!stead_need(l, s->things.p[i].a, &s->span, &b)) return false;
        PUSH(m, things, (Lie){.wide = mostf(b.hi.c[0] - b.lo.c[0], b.hi.c[1] - b.lo.c[1]), .high = b.hi.c[2] - b.lo.c[2]});
    }
    const RCover *turf = s->on.n ? NULL : stead_turf(l->recipe, l->place);
    // What was strewn before and is named here.
    Nameds copies = {0};
    for (size_t i = 0; i < s->on.n + s->near.n + s->off.n; i++) {
        const RTextReal *t = i < s->on.n ? NULL : i < s->on.n + s->near.n ? &s->near.p[i - s->on.n] : &s->off.p[i - s->on.n - s->near.n];
        Text n = t ? t->a : s->on.p[i]; float reach = t ? (float)t->b : 0.f; const PlaceStrewn *x = NULL; Named *had = NULL;
        for (size_t k = 0; k < out->strewn.n && !x; k++) if (recipe_alike(out->strewn.p[k].mesh, n)) x = &out->strewn.p[k];
        if (!x) continue;
        for (size_t k = 0; k < copies.n; k++) if (recipe_alike(copies.p[k].name, n)) had = &copies.p[k];
        if (had && had->many.cell >= reach + 0.05f) continue;
        PlaceBuilt b;
        if (!stead_need(l, n, &s->span, &b)) return false;
        for (size_t k = 0; k < s->near.n; k++) if (recipe_alike(s->near.p[k].a, n)) reach = mostf(reach, (float)s->near.p[k].b);
        for (size_t k = 0; k < s->off.n; k++) if (recipe_alike(s->off.p[k].a, n)) reach = mostf(reach, (float)s->off.p[k].b);
        Many many = many_new(l, stead_own(l, n, &b), &x->twins, reach);
        if (had) had->many = many; else PUSH(m, copies, (Named){n, many});
    }
    // Trees end where it is too high for them, unless it was said how high they go: two fifths up a mountain, give or take.
    const RAssetRecipe *land = place_asset(l->recipe, l->place->land); const RLand *high = NULL; float line = 0.f;
    for (size_t i = 0; land && !s->height.is && i < land->parts.n && !high; i++) { const RGrownKind *k = place_kind(&land->parts.p[i], GROWN_KIND_LAND); if (k && k->land.high > 120. && !recipe_is(k->land.kind, "canyon")) high = &k->land; }
    if (high) {
        float low = FLT_MAX; const Stood *t = &l->there.p[0];
        for (size_t i = 0; i < t->own->many; i++) low = leastf(low, own_tri(t->own, i).p[0].c[2]);
        line = low + (float)t->xf.m[2][3] + 0.42f * (float)high->high;
    }
    for (size_t i = 0; i < things.n; i++) {
        Lie *o = &things.p[i]; const RAssetRecipe *a = place_asset(l->recipe, s->things.p[i].a); double stone;
        for (size_t k = 0; a && k < a->parts.n; k++) {
            const RGrownKind *g = place_kind(&a->parts.p[k], GROWN_KIND_PLANT), *t = place_kind(&a->parts.p[k], GROWN_KIND_TREE);
            if (g) { Text is = g->plant.kind; o->skin |= recipe_is(is, "moss"); o->lawn |= recipe_is(is, "grass") || recipe_is(is, "reed") || recipe_is(is, "moss") || recipe_is(is, "fern"); }
            o->tree |= t && t->tree.high > 4.;
        }
        if (stead_stone(l->recipe, s->things.p[i].a, &stone)) { o->bed = true; o->stone = (float)stone; }
        o->lined = high && o->tree && !s->on.n; o->line = line;
    }
    TwinRows got = {0};
    if (!s->round.n) { if (!stead_strew(l, s, &copies, turf, &things, PLACE_MOST - *all, &got)) return false; }
    else {
        Stoods feet = {0};
        for (size_t i = 0; i < l->there.n; i++) if (lie_in(&s->round, l->there.p[i].mesh)) PUSH(m, feet, l->there.p[i]);
        for (size_t i = 0; i < out->strewn.n; i++) {
            const PlaceStrewn *x = &out->strewn.p[i]; PlaceBuilt b;
            if (!lie_in(&s->round, x->mesh)) continue;
            if (!stead_need(l, x->mesh, &s->span, &b)) return false;
            const Own *own = stead_own(l, x->mesh, &b);
            for (size_t k = 0; k < x->twins.n; k++) PUSH(m, feet, (Stood){{0}, own, xf_of(&x->twins.p[k].xf)});
        }
        stead_about(l, s, &feet, turf, &things, &got);
    }
    // The eye stands in none of them, nor with its nose to one.
    const RPlaceEyes eyes = stead_eyes(l->place);
    for (size_t e = 0; e < eyes.n; e++) {
        float z = 0.f;
        if (eyes.p[e].z.is) z = (float)eyes.p[e].z.v; else if (stead_top(&l->there.p[0], eyes.p[e].at.c[0], eyes.p[e].at.c[1], &z, NULL)) z += (float)eyes.p[e].up; else z = 0.f;
        V3 eye = v3((float)eyes.p[e].at.c[0], (float)eyes.p[e].at.c[1], z);
        for (size_t i = 0; i < got.n; i++) {
            PlaceBuilt b; Twins *t = &got.p[i]; const Own *own = NULL; size_t n = 0;
            if (!stead_need(l, s->things.p[i].a, &s->span, &b)) return false;
            V3 mid = mul(add(b.lo, b.hi), 0.5f); float r = len(sub(b.hi, b.lo)) * 0.5f;
            for (size_t k = 0; k < t->n; k++) {
                Stood one = {{0}, NULL, xf_of(&t->p[k].xf)};
                if (len(sub(xf_point(&one.xf, mid), eye)) < r * (float)stead_scale(&one.xf) + CLEAR) {
                    one.own = own = own ? own : stead_own(l, s->things.p[i].a, &b);
                    if (stead_near(&one, eye, CLEAR) || stead_inside(&one, eye)) continue;
                }
                t->p[n++] = t->p[k];
            }
            t->n = n;
        }
    }
    size_t n = 0;
    for (size_t i = 0; i < got.n; i++) n += got.p[i].n;
    *all += n;
    // What came by itself is no fault of any line.
    if (!place_starts(s->things.p[0].a, "SM_Near")) {
        JsonOut o = json_out(m, false); Bytes names = {0};
        for (size_t i = 0; i < s->things.n; i++) { if (i) bytes_put(m, &names, ", ", 2); bytes_put(m, &names, s->things.p[i].a.p, s->things.p[i].a.n); }
        json_open(&o, '{');
        json_key(&o, "strew"); json_say_n(&o, (const char *)names.p, names.n);
        json_key(&o, "n"); json_whole(&o, n);
        if ((s->n.is && (double)n < (double)s->n.v * 0.98) || !n) {
            Text many = s->n.is ? say(m, "%u", s->n.v) : recipe_words("any");
            Text t = say(m, "%.*s:%u: %zu of %.*s found room: a wider slope=, height= or near=, less keep=, or clump= nearer 0", SAID(s->span.file), s->span.line, n, SAID(many));
            json_key(&o, "note"); json_say_n(&o, t.p, t.n);
        }
        json_close(&o, '}');
        PUSH(m, out->said, (Text){(const char *)o.to.p, o.to.n});
    }
    for (size_t i = 0; i < got.n; i++) {
        PlaceStrewn *x = NULL;
        if (!got.p[i].n) continue;
        for (size_t k = 0; k < out->strewn.n && !x; k++) if (recipe_alike(out->strewn.p[k].mesh, s->things.p[i].a)) x = &out->strewn.p[k];
        if (!x) { PUSH(m, out->strewn, (PlaceStrewn){s->things.p[i].a, got.p[i]}); continue; }
        for (size_t k = 0; k < got.p[i].n; k++) PUSH(m, x->twins, got.p[i].p[k]);
    }
    return true;
}

// ---- what the eye sees of it
/// What share of some points is seen from a place over the land.
static double shows(const Stood *land, D3 from, const V3s *some) {
    V3 o = v3((float)from.c[0], (float)from.c[1], (float)from.c[2]); size_t n = 0; Met h;
    for (size_t i = 0; i < some->n; i++) { V3 d = sub(some->p[i], o); float l = len(d); n += !stead_first(land, o, mul(d, 1.f / l), l * 0.995f, &h); }
    return (double)n / (double)(some->n ? some->n : 1);
}
/// Points of a thing's upper half that are in the picture: a foot in a dip is nothing to speak of.
static V3s upper_half(Laying *l, const RPlaceEye *e, const PlacePlaced *p, const PlaceBuilt *b) {
    V3s o = {0}; Xf xf = xf_at(p->at, p->rot); float half = (b->lo.c[2] + b->hi.c[2]) / 2.f; double far;
    size_t many = b->mesh->at.n, step = many ? (many - 1) / 600 + 1 : 1;
    for (size_t i = 0; i < many && o.n < 160; i += step) {
        if (!(b->mesh->at.p[i].c[2] >= half)) continue;
        V3 q = xf_point(&xf, b->mesh->at.p[i]);
        if (stead_sees(e, (double)q.c[0], (double)q.c[1], &far)) PUSH(l->m, o, q);
    }
    return o;
}
/// Says when the ground hides a thing that was put into the picture, and from how high it would be seen.
static bool behind(Laying *l, const RPlaceEye *e, const PlacePlaced *p, const V3s *some, Text *note) {
    static const double UP[] = {2., 4., 7., 11., 16., 24., 35., 50., 80., 120.};
    const Stood *land = &l->there.p[0]; D3 from = l->out->eye;
    if (some->n < 12) return false;
    double now = shows(land, d3(from.c[0], from.c[1], from.c[2] + 0.), some);
    if (now > 0.12) return false;
    Text fix = recipe_words("an eye somewhere else sees it");
    for (size_t i = 0; i < COUNT(UP); i++) if (shows(land, d3(from.c[0], from.c[1], from.c[2] + UP[i]), some) > 0.6) {
        double u = e->up + UP[i];
        fix = say(l->m, "up=%s sees it", wild_shown(l->m, u < 10. ? ceil(u * 2.) / 2. : ceil(u)));
        break;
    }
    *note = say(l->m, "%.*s:%u: the ground hides %.*s from the eye (%.0f%% of its upper half shows): %.*s, or lay the land lower there (world.terrain plan=, pads=)", SAID(p->span.file), p->span.line, SAID(p->mesh), now * 100., SAID(fix));
    return true;
}
LIST(V3s, V3sRows);
/// The nearest place to stand from which all that was put is seen over the ground, looking the same way.
static bool aside(Laying *l, const RPlaceEye *e, const V3sRows *all, double out[2]) {
    static const double FAR[] = {0.02, 0.04, 0.07, 0.11, 0.16, 0.22}, ROUND[] = {90., -90., 45., -45., 135., -135., 180., 0.};
    const Stood *land = &l->there.p[0]; const double far = hypot(e->look.c[0] - e->at.c[0], e->look.c[1] - e->at.c[1]); float t; Met h;
    if (!stead_top(land, e->at.c[0], e->at.c[1], &t, NULL)) return false;
    const double up = l->out->eye.c[2] - (double)t; const LookWays w = look_ways(e);
    for (size_t i = 0; i < COUNT(FAR); i++) for (size_t k = 0; k < COUNT(ROUND); k++) {
        // To the sides first, then back, then on.
        double r = FAR[i] * far, a = radians(ROUND[k]), sn = sin(a), cs = cos(a);
        for (int j = 0; j < 2; j++) out[j] = round(e->at.c[j] + r * (cs * w.f.c[j] + sn * w.r.c[j]));
        if (!stead_top(land, out[0], out[1], &t, NULL)) continue;
        double z = (double)t + up;
        // Not with its nose to a slope either.
        V3 level = unit(v3((float)(out[0] + w.f.c[0]) - (float)out[0], (float)(out[1] + w.f.c[1]) - (float)out[1], 0.05f));
        if (stead_first(land, v3((float)out[0], (float)out[1], (float)z), level, (float)(far * 0.12), &h)) continue;
        bool sees = true;
        for (size_t j = 0; j < all->n && sees; j++) sees = shows(land, d3(out[0], out[1], z), &all->p[j]) > 0.5;
        if (sees) return true;
    }
    return false;
}

// ---- its sun
typedef struct { const Stoods *by; const V3s *points; V3 way; uint8_t *lit; } Reached_;
static void reached(void *of, size_t a, size_t b) {
    Reached_ *r = of; Met h;
    for (size_t i = a; i < b; i++) { r->lit[i] = 1; for (size_t k = 0; k < r->by->n && r->lit[i]; k++) r->lit[i] = !stead_first(&r->by->p[k], r->points->p[i], r->way, 2e4f, &h); }
}
/// What share of some points a light from there reaches past these.
static float lit(Laying *l, const Stoods *by, const V3s *points, V3 way) {
    Flags f = {0}; size_t n = 0;
    SIZED(l->m, f, points->n);
    share(points->n, 8, l->needs->threads, reached, &(Reached_){by, points, way, f.p});
    for (size_t i = 0; i < f.n; i++) n += f.p[i];
    return (float)n / (float)points->n;
}
static V3 way_with(const SkyAsk *ask, float a, float b) { SkyAsk k = *ask; k.sun[0] = a; k.sun[1] = b; return sky_way(&k); }
/// A low sun that a hill hides from all the eye looks at lights nothing: it goes to the nearest place from which it reaches some of that, for
/// the picture, its mist and the engine alike. `hold=True` leaves it. Trees are not asked: they let some by.
static PlaceTwo risen(Laying *l) {
    static const double FAR[] = {12., 25., 45., 75., 120., 190.}, TO[] = {-0.45, -0.2, 0., 0.2, 0.45};
    const SkyAsk *ask = l->needs->sky; const RPlaceEye *e = l->place->eye; const PlaceTwo none = {0};
    if (!ask || !e || ask->hold || !(ask->sun[1] >= 0.5f && ask->sun[1] <= 20.f) || !strcmp(ask->kind, "night")) return none;
    Stoods hills = {0}; V3s points = {0}; const LookWays w = look_ways(e); float z;
    for (size_t i = 0; i < l->there.n; i++) {
        const RAssetRecipe *a = place_asset(l->recipe, l->there.p[i].mesh); bool is = false;
        for (size_t k = 0; a && k < a->parts.n; k++) { const RGrown *g = recipe_grown(&a->parts.p[k].shape); is |= g && ((g->what.is == GROWN_KIND_LAND && g->what.land.high > 20.) || g->what.is == GROWN_KIND_MASSIF); }
        if (is) PUSH(l->m, hills, l->there.p[i]);
    }
    if (!hills.n) return none;
    for (size_t i = 0; i < COUNT(FAR); i++) for (size_t k = 0; k < COUNT(TO); k++) {
        double x = e->at.c[0] + (w.f.c[0] + w.r.c[0] * TO[k]) * FAR[i], y = e->at.c[1] + (w.f.c[1] + w.r.c[1] * TO[k]) * FAR[i];
        if (stead_top(&l->there.p[0], x, y, &z, NULL)) PUSH(l->m, points, v3((float)x, (float)y, z + 1.5f));
    }
    if (points.n < 6 || lit(l, &hills, &points, sky_way(ask)) >= 0.25f) return none;
    struct { float key, v[2]; } all[6 * 37], one;
    size_t n = 0;
    for (int h = 0; h <= 5; h++) for (int a = -18; a <= 18; a++) {
        float high = (float)h * 2.f, to = (float)a * 5.f; size_t at = n++;
        one.key = fabsf(to) / 12.f + high * 0.5f; one.v[0] = ask->sun[0] + to; one.v[1] = ask->sun[1] + high;
        for (; at && rank(all[at - 1].key) > rank(one.key); at--) all[at] = all[at - 1];
        all[at] = one;
    }
    for (size_t i = 0; i < n; i++) if (lit(l, &hills, &points, way_with(ask, all[i].v[0], all[i].v[1])) >= 0.4f) return (PlaceTwo){true, {all[i].v[0], all[i].v[1]}};
    return none;
}
static bool open_share(Laying *l, D2 f, D2 side, double wide_, V3 way, float *out) {
    const RPlaceEye *e = l->place->eye; const AirAsk *air = &l->needs->sky->air; V3s points = {0}; float z;
    for (int i = 0; i < 240; i++) {
        double u = ((double)i + 0.5) / 240., v = (double)i * 0.618034, k = (double)i * 0.754878;
        v = (v - trunc(v)) * 2. - 1.; k = k - trunc(k);
        double d = 8. * pow(most((double)air->far * 0.5 / 8., 2.), u);
        double x = e->at.c[0] + (f.c[0] + side.c[0] * v * wide_) * d, y = e->at.c[1] + (f.c[1] + side.c[1] * v * wide_) * d;
        if (stead_top(&l->there.p[0], x, y, &z, NULL)) PUSH(l->m, points, v3((float)x, (float)y, z + 1.5f + (float)k * mostf(air->mist * 1.5f, (float)d * 0.1f)));
    }
    if (points.n < 24) return false;
    *out = lit(l, &l->there, &points, way);
    return true;
}
/// How much of the low air the eye looks through the sun reaches: an engine's fog has one colour for all of it, and under a hill or between
/// houses it is not a lit one.
static PlaceTwo open_(Laying *l) {
    const SkyAsk *ask = l->needs->sky; const RPlaceEye *e = l->place->eye; PlaceTwo o = {0};
    if (!ask || !ask->aired || !e) return o;
    V3 way = l->out->sun.is ? way_with(ask, l->out->sun.v[0], l->out->sun.v[1]) : sky_way(ask);
    if (way.c[2] <= 0.f) return o;
    float flat = mostf(hypotf(way.c[0], way.c[1]), 1e-6f); D2 to = {{(double)(way.c[0] / flat), (double)(way.c[1] / flat)}}; const LookWays w = look_ways(e);
    if (!open_share(l, w.f, w.r, 0.6, way, &o.v[0])) return o;
    if (!open_share(l, to, (D2){{-to.c[1], to.c[0]}}, 0.25, way, &o.v[1])) o.v[1] = 1.f;
    o.is = true;
    return o;
}

// ---- all of it
static void tell_put(Laying *l, Text put_, Text note) {
    JsonOut o = json_out(l->m, false);
    json_open(&o, '{');
    json_key(&o, "put"); json_say_n(&o, put_.p, put_.n);
    json_key(&o, "note"); json_say_n(&o, note.p, note.n);
    json_close(&o, '}');
    PUSH(l->m, l->out->said, (Text){(const char *)o.to.p, o.to.n});
}
/// What was put last is one of many alike: an engine draws a hundred houses at once where they are one thing in a hundred places.
static void crowded(Laying *l) {
    PlaceLaid *out = l->out; const PlacePlaced p = LAST(out->placed); const Xf xf = xf_at(p.at, p.rot); size_t i = 0; Twin one = {.tint = {{255, 255, 255, 255}}};
    for (int r = 0; r < 3; r++) for (int c = 0; c < 4; c++) one.xf.m[r][c] = (float)xf.m[r][c];
    out->placed.n--;
    while (i < out->strewn.n && !recipe_alike(out->strewn.p[i].mesh, p.mesh)) i++;
    if (i == out->strewn.n) PUSH(l->m, out->strewn, (PlaceStrewn){.mesh = p.mesh});
    PUSH(l->m, out->strewn.p[i].twins, one);
}
static bool laid_in(Mem *m, const RRecipe *r, const PlaceNeeds *needs, PlaceLaid *out, PlaceWrong *wrong) {
    const RPlace *p = r->place;
    if (!p) give_up("a recipe without a place is to be laid");
    *out = (PlaceLaid){0}; *wrong = (PlaceWrong){0};
    Laying own = {.m = m, .place = p, .recipe = r, .needs = needs, .out = out, .wrong = wrong}, *l = &own;
    PlaceBuilt b; float z; size_t all = 0; Doings items = {0}; Ids named = {0};
    for (size_t i = 0; i < r->waters.n; i++) PUSH(m, l->wet, r->waters.p[i].name);
    if (!stead_need(l, p->land, &p->span, &b)) return false;
    PUSH(m, l->there, (Stood){p->land, stead_own(l, p->land, &b), xf_none()});
    PUSH(m, out->placed, (PlacePlaced){p->land, d3(0., 0., 0.), d3(0., 0., 0.), recipe_words("Static"), {.kind = JSON_OBJECT}, p->span});
    waters_of(l);
    const RPlaceEye *e = p->eye;
    if (e) {
        double up = e->z.is ? e->z.v : (stead_top(&l->there.p[0], e->at.c[0], e->at.c[1], &z, NULL) ? (double)z : 0.) + e->up;
        out->seen = true; out->lens = e->lens;
        out->eye = d3(e->at.c[0], e->at.c[1], up);
        out->look = d3(e->look.c[0], e->look.c[1], e->look_z.is ? e->look_z.v : up);
    }
    for (size_t i = 0; i < p->items.n; i++) if (p->items.p[i].is == PLACE_ITEM_ROW) { if (!row_puts(l, &p->items.p[i].row, &items)) return false; } else if (p->items.p[i].is == PLACE_ITEM_TOWN) { if (!town_puts(l, &p->items.p[i].town, &items)) return false; } else PUSH(m, items, (Doing){p->items.p[i], true, false});
    for (size_t i = 0; i < items.n; i++) {
        const RPlaceItem *t = &items.p[i].is;
        if (t->is == PLACE_ITEM_PUT) {
            if (!put(l, &t->put)) return false;
            if (items.p[i].own) PUSH(m, named, (uint32_t)(out->placed.n - 1));
            if (items.p[i].crowd) crowded(l);
        } else if (t->is == PLACE_ITEM_STREW) { if (!strewn(l, &t->strew, &all)) return false; }
        else if (t->is == PLACE_ITEM_MIST) {
            const RMist *a = &t->mist; double at = a->z.is ? a->z.v : -DBL_MAX;
            for (size_t k = 0; !a->z.is && k < l->there.n; k++) if (stead_top(&l->there.p[k], a->at.c[0], a->at.c[1], &z, NULL)) at = most(at, (double)z);
            if (at > -DBL_MAX) PUSH(m, out->spray, (PlaceSpray){v3((float)a->at.c[0], (float)a->at.c[1], (float)at + (float)a->r * 0.25f), (float)a->r, (float)a->much});
        }
    }
    bool hid = false; V3sRows seen = {0}; double to[2];
    for (size_t i = 0; e && i < named.n; i++) {
        const PlacePlaced *q = &out->placed.p[named.p[i]]; Text note;
        if (!stead_need(l, q->mesh, &q->span, &b)) return false;
        V3s some = upper_half(l, e, q, &b);
        if (behind(l, e, q, &some, &note)) { tell_put(l, q->mesh, note); hid = true; }
        if (some.n >= 12) PUSH(m, seen, some);
    }
    // Up is one way to see them; a few steps aside is most often the better one.
    if (hid && aside(l, e, &seen, to)) tell_put(l, p->land, say(m, "%.*s:%u: eye=(%s, %s) sees all that was put, from as high over the ground there", SAID(p->span.file), p->span.line, wild_shown(m, to[0]), wild_shown(m, to[1])));
    out->sun = risen(l);
    out->open = open_(l);
    stead_told(l);
    return true;
}
/// The trees of all that stands there go when it is laid.
bool stead_lay(Mem *m, const RRecipe *r, const PlaceNeeds *needs, PlaceLaid *out, PlaceWrong *wrong) {
    Mem own;
    mem_open(&own);
    const bool fine = laid_in(&own, r, needs, out, wrong);
    MEM_KEEP(m, &own, MEM_ROOT(*out), MEM_ROOT(*wrong));
    return fine;
}
