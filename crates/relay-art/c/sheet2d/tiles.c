// Tiles that fit: each pixel of a grid is one tile's, whatever an edge's softness would have made of it. See set.h.
//
// A tile's picture is `size` for its ground, more above for what stands on it. What fills its cell (its foot as wide as the cell) is cut along the
// cell's own outline, which leaves out no pixel and gives none to two; what stands in the middle of it keeps its soft edges.
#include "sheet2d/in.h"

/// One tile to be drawn. `ground`: a repeating picture of the recipe laid on the cell, `part` of `of` by `of` cells it is `metres` wide over.
typedef struct { DeckThing thing; const char *name; float way, metres; bool ground, fills; uint32_t part[2], of; float mid[2]; float top, low, left, right; uint32_t rise; } Tile_;
LIST(Tile_, Tiles_);
typedef struct { uint8_t grid; long w, h; } Cell_;
/// Whether the middle of a pixel is on the cell's ground, whose picture is `w` by `h`. No middle lies on an edge, or the edges that would share one go
/// to one side of the cell alone.
static bool on_ground(const Cell_ *c, long x, long y) {
    if (x < 0 || y < 0 || x >= c->w || y >= c->h) return false;
    const long u = labs(2 * x + 1 - c->w), v = labs(2 * y + 1 - c->h);
    if (c->grid == DECK_FLAT) return true;
    if (c->grid == DECK_ISO) { const long k = u * c->h + v * c->w; return k < c->w * c->h || (k == c->w * c->h && 2 * y + 1 < c->h); }
    // A hexagon with a point at the top: its slopes go down a quarter of its height.
    const long k = u * c->h + 2 * v * c->w;
    return k < 2 * c->w * c->h || (k == 2 * c->w * c->h && 2 * y + 1 < c->h);
}
/// The same for what stands on all of it, `rise` pixels high.
static bool on_block(const Cell_ *c, uint32_t rise, long x, long y) { for (uint32_t s = 0; s <= rise; s++) if (on_ground(c, x, y + (long)s)) return true; return false; }
/// Each pixel near the outline is wholly there or not at all; one that a rounded edge leaves open has the colour of what is next to it. `alone`: nothing
/// goes past the outline anywhere. How many stay open, with nothing near them.
static size_t fitted(Mem *m, Print *p, const Cell_ *c, uint32_t rise, const long at[2], bool alone) {
    enum { NEAR = 4 };
    const long w = (long)p->size[0], h = (long)p->size[1];
    size_t lost = 0;
    const Print was = deck_set_part(m, p, 0, 0, p->size[0], p->size[1]);
    for (long y = 0; y < h; y++) for (long x = 0; x < w; x++) {
        const bool in = on_block(c, rise, x - at[0], y - at[1]);
        bool edge = false;
        RenderPixel *q = &AT(p->px, (size_t)(y * w + x));
        if (!in && alone) { *q = (RenderPixel){{0.f}}; continue; }
        for (long k = 1; k <= NEAR && !edge; k++) {
            if (!in && k > 2) break;
            edge = on_block(c, rise, x - at[0] - k, y - at[1]) != in || on_block(c, rise, x - at[0] + k, y - at[1]) != in || on_block(c, rise, x - at[0], y - at[1] - k) != in || on_block(c, rise, x - at[0], y - at[1] + k) != in;
        }
        if (!edge) continue;
        if (!in) { if (q->c[3] < .8f) *q = (RenderPixel){{0.f}}; continue; }
        if (q->c[3] < .5f) {
            // The nearest that is there, in one of a few ways round it.
            long best = NEAR * NEAR + 1;
            for (long j = -NEAR; j <= NEAR; j++) for (long i = -NEAR; i <= NEAR; i++) {
                if (x + i < 0 || y + j < 0 || x + i >= w || y + j >= h || i * i + j * j >= best) continue;
                const RenderPixel *o = &AT(was.px, (size_t)((y + j) * w + x + i));
                if (o->c[3] >= .9f) { best = i * i + j * j; *q = *o; }
            }
        }
        if (q->c[3] < .15f) { lost++; continue; }
        const float by = 1.f / q->c[3];
        for (int k = 0; k < 4; k++) q->c[k] *= by;
    }
    return lost;
}

/// A piece of ground with nothing on it, for a repeating picture to lie on: larger than a cell, its picture's middle at `from` metres.
static Bytes ground(Mem *m, float half, const float from[2]) {
    const float at[4][2] = {{-half, -half}, {half, -half}, {half, half}, {-half, half}};
    float bin[4 * 8];
    const uint32_t corner[6] = {0, 1, 2, 0, 2, 3};
    for (int i = 0; i < 4; i++) {
        const float v[8] = {at[i][0], 0.f, -at[i][1], 0.f, 1.f, 0.f, at[i][0] + from[0], -(at[i][1] + from[1])};
        memcpy(bin + i * 8, v, sizeof v);
    }
    const char *json = ask_say(m, "{\"asset\":{\"version\":\"2.0\"},\"scene\":0,\"scenes\":[{\"nodes\":[0]}],\"nodes\":[{\"mesh\":0,\"name\":\"Ground\"}],\"materials\":[{\"name\":\"Ground\"}],"
        "\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0,\"NORMAL\":1,\"TEXCOORD_0\":2},\"indices\":3,\"material\":0}]}],"
        "\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"count\":4,\"type\":\"VEC3\",\"min\":[%.6f,0,%.6f],\"max\":[%.6f,0,%.6f]},{\"bufferView\":0,\"byteOffset\":12,\"componentType\":5126,\"count\":4,\"type\":\"VEC3\"},"
        "{\"bufferView\":0,\"byteOffset\":24,\"componentType\":5126,\"count\":4,\"type\":\"VEC2\"},{\"bufferView\":1,\"componentType\":5125,\"count\":6,\"type\":\"SCALAR\"}],"
        "\"bufferViews\":[{\"buffer\":0,\"byteLength\":128,\"byteStride\":32},{\"buffer\":0,\"byteOffset\":128,\"byteLength\":24}],\"buffers\":[{\"byteLength\":152}]}", (double)-half, (double)-half, (double)half, (double)half);
    const uint32_t n = (uint32_t)strlen(json), pad = (4 - n % 4) % 4;
    Bytes b = {0};
    bytes_put(m, &b, "glTF", 4);
    bytes_u32(m, &b, 2);
    bytes_u32(m, &b, 12 + 8 + n + pad + 8 + 152);
    bytes_u32(m, &b, n + pad);
    bytes_put(m, &b, "JSON", 4);
    bytes_put(m, &b, json, n);
    bytes_put(m, &b, "   ", pad);
    bytes_u32(m, &b, 152);
    bytes_put(m, &b, "BIN\0", 4);
    bytes_put(m, &b, bin, sizeof bin);
    bytes_put(m, &b, corner, sizeof corner);
    return b;
}
/// How many metres a repeating picture of the recipe goes over; 0: there is none of that name.
static float tile_metres(DeckJob *j, const Json *of) {
    const RRecipe *r = of->kind == JSON_TEXT ? deck_set_recipe(j, j->rel) : NULL;
    for (size_t i = 0; r && i < r->tiles.n; i++) if (r->tiles.p[i].name.n == of->n && !memcmp(r->tiles.p[i].name.p, of->text, of->n)) return (float)r->tiles.p[i].metres;
    return 0.f;
}
static float to_half(float x, float c) { return roundf(x / (c * .5f)) * c * .5f; }

bool deck_set_on(const DeckJob *j, long x, long y) { const Cell_ c = {j->a->grid, (long)j->told.tile[0], (long)j->told.tile[1]}; return on_ground(&c, x, y); }

bool deck_set_tiles(DeckJob *j) {
    const DeckAsk *a = j->a;
    Mem *m = j->m;
    const DeckThings all = deck_set_things(j);
    const float c = a->cell;
    if (!all.n) return deck_set_failed(j, "say which tiles: of=[\"T_Grass\", \"SM_Wall\"], repeating pictures (tex.tile) and assets a cell large");
    if (json_get(j->said, "size")->kind == JSON_NUMBER) j->size[1] = a->grid == DECK_ISO ? j->size[0] / 2 : j->size[0];
    else if (!deck_set_said(j, "size")) { j->size[0] = a->grid == DECK_ISO ? 128 : 64; j->size[1] = 64; }
    const long w = (long)j->size[0], h = (long)j->size[1];
    if (w % 2 || h % 2 || (a->grid == DECK_HEXES && h % 4) || w < 8 || h < 4 || w > 1024 || h > 1024)
        return deck_set_failed(j, ask_say(m, "a tile of %ld by %ld pixels has no whole halves to lie beside another: size=[wide, high] even, from 8 by 4 to 1024%s", w, h, a->grid == DECK_HEXES ? ", a hexagon's height by fours" : ""));
    // How steeply it is looked at goes by how much flatter than wide its ground is drawn.
    const float deep = a->grid == DECK_ISO ? 1.f : a->grid == DECK_HEXES ? 2.f / sqrtf(3.f) : 1.f, flat = (float)h / ((float)w * deep);
    if (flat > 1.0001f) return deck_set_failed(j, ask_say(m, "%ld by %ld: seen from right above a cell is %ld by %ld, and lower the flatter it is looked at", w, h, w, lroundf((float)w * deep)));
    const float tilt = flat >= .9999f ? 90.f : asinf(flat) * 180.f / 3.14159265f, turn = a->grid == DECK_ISO ? 45.f : 0.f;
    const float metre = (float)w / (a->grid == DECK_ISO ? c * sqrtf(2.f) : c), up = cosf(tilt * 3.14159265f / 180.f) * metre;
    const Cell_ cell = {a->grid, w, h};
    Floats ways = a->ways;
    if (!ways.n) PUSH(m, ways, 0.f);
    j->told.metre = metre;
    j->told.tile[0] = (size_t)w;
    j->told.tile[1] = (size_t)h;

    View v = eye_view();
    V3 look[3];
    v.turn = turn;
    v.tilt = tilt;
    eye_ways(&v, v3(0.f, 0.f, 0.f), look);
    Tiles_ tiles = {0};
    float top = 0.f, low = 0.f, side = 0.f;                  // pixels past the ground's own picture
    for (size_t i = 0; i < all.n; i++) {
        const DeckThing *t = &all.p[i];
        const float metres = tile_metres(j, t->is->kind == JSON_OBJECT ? json_get(t->is, "of") : t->is);
        if (metres > 0.f) {
            const float n = metres / c;
            const uint32_t of = (uint32_t)withinf(roundf(n), 1.f, 8.f);
            if (fabsf(n - roundf(n)) > .002f && fabsf(c / metres - roundf(c / metres)) > .002f) deck_set_note(j, &j->findings, ask_say(m, "%s repeats every %g m, which is no whole number of cells of %g m, so a seam is seen: metres=%g", t->name, (double)metres, (double)c, (double)(roundf(mostf(n, 1.f)) * c)));
            if (n > 8.002f) deck_set_note(j, &j->notes, ask_say(m, "%s is %g m: only 8 by 8 cells of it are drawn", t->name, (double)metres));
            for (uint32_t y = 0; y < of; y++) for (uint32_t x = 0; x < of; x++) PUSH(m, tiles, ((Tile_){.thing = *t, .name = of > 1 ? ask_say(m, "%s_%u_%u", t->name, x, y) : t->name, .metres = metres, .ground = true, .fills = true, .part = {x, y}, .of = of}));
            continue;
        }
        Mem own;
        DeckSeen seen;
        mem_open(&own);
        const bool good = deck_set_seen(j, &own, deck_set_ask(j, &own, t), &seen);
        for (size_t k = 0; good && k < ways.n; k++) {
            V3 lo = v3(FLT_MAX, FLT_MAX, FLT_MAX), hi = v3(-FLT_MAX, -FLT_MAX, -FLT_MAX);
            const Xf round_ = xf_turn(2, (double)ways.p[k]);
            for (size_t p = 0; p < seen.points.n; p++) { const V3 q = xf_point(&round_, seen.points.p[p]); lo = lower(lo, q); hi = upper(hi, q); }
            Tile_ o = {.thing = *t, .name = ways.n > 1 ? ask_say(m, "%s_%ld", t->name, lroundf(ways.p[k])) : t->name, .way = ways.p[k], .of = 1};
            // Made about the middle of its cell, or from its corner on.
            for (int q = 0; q < 2; q++) o.mid[q] = to_half((lo.c[q] + hi.c[q]) / 2.f, c);
            const float over = c * .02f;
            o.fills = a->grid != DECK_HEXES ? fabsf(hi.c[0] - lo.c[0] - c) < over && fabsf(hi.c[1] - lo.c[1] - c) < over : fabsf(hi.c[0] - lo.c[0] - c) < over && fabsf(hi.c[1] - lo.c[1] - c * deep) < over * deep;
            o.rise = (uint32_t)place((double)roundf(mostf(hi.c[2], 0.f) * up));
            for (size_t p = 0; p < seen.points.n; p++) {
                const V3 q = sub(xf_point(&round_, seen.points.p[p]), v3(o.mid[0], o.mid[1], 0.f));
                const float x = dot(q, look[0]) * metre, y = dot(q, look[1]) * metre;
                o.top = mostf(o.top, y - (float)h / 2.f); o.low = mostf(o.low, -y - (float)h / 2.f);
                o.right = mostf(o.right, x - (float)w / 2.f); o.left = mostf(o.left, -x - (float)w / 2.f);
            }
            if (o.top > 4096.f || o.low > 4096.f || o.right > 4096.f || o.left > 4096.f) { deck_set_failed(j, ask_say(m, "%s is far larger than a cell of %g m: cell= is how many metres a tile has", t->name, (double)c)); mem_close(&own); return false; }
            top = mostf(top, o.top); low = mostf(low, o.low); side = mostf(side, mostf(o.left, o.right));
            if (fabsf(ways.p[k] - ways.p[0]) > .01f || !k) PUSH(m, tiles, o);
        }
        mem_close(&own);
        if (!good) return false;
    }
    // All of one size, so that a game cuts them out by rows; the ground's middle at a whole pixel.
    const float soft = a->line.is ? ceilf(a->line.width) + 1.f : 1.f;
    const size_t over = top > .02f ? place((double)ceilf(top + soft)) : 0, under = low > .02f ? place((double)ceilf(low + soft)) : 0, beside = side > .02f ? place((double)ceilf(side + soft)) : 0;
    const size_t full[2] = {(size_t)w + 2 * beside, (size_t)h + over + under};
    const float pivot[2] = {(float)full[0] / 2.f, (float)over + (float)h / 2.f};
    const size_t by = deck_set_by(j, full[0] > full[1] ? full[0] : full[1]);
    for (size_t i = 0; i < tiles.n; i++) {
        const Tile_ *t = &tiles.p[i];
        Mem own;
        DeckDrawn d;
        mem_open(&own);
        Doc *ask = deck_set_ask(j, &own, &t->thing), *l = stuff_doc_get(ask, "of");
        const char *why;
        if (t->ground) {
            const char *file = ask_say(&own, ".relay-art/sets/%s/%s.ground.glb", j->name, t->name);
            const float from[2] = {((float)t->part[0] + .5f) * c, ((float)t->part[1] + .5f) * c};
            const Bytes b = ground(&own, c * 2.f, from);
            if (!folder_write(&own, j->t->root, file, b.p, b.n, &why)) { deck_set_failed(j, ask_say(m, "%s", why)); mem_close(&own); return false; }
            Doc *thing = deck_set_thing(&own, &t->thing), *mats = stuff_doc_object(&own), *mat = stuff_doc_object(&own);
            stuff_doc_set(&own, mat, "tile", stuff_doc_get(thing, "of"));
            stuff_doc_set(&own, mats, "Ground", mat);
            stuff_doc_set(&own, thing, "of", stuff_doc_text(&own, file));
            stuff_doc_set(&own, thing, "mats", mats);
            l = stuff_doc_list(&own);
            stuff_doc_add(&own, l, thing);
            stuff_doc_set(&own, ask, "of", l);
        } else {
            Doc *thing = AT(l->of, 0).is;
            // It stays where it is said to be in its cell: only one that begins at its corner is moved to the middle.
            float at[3] = {-t->mid[0], -t->mid[1], 0.f}, yaw = t->way;
            double x;
            for (size_t k = 0; k < 3; k++) if (json_f64(json_at(json_get(t->thing.is, "at"), k), &x)) at[k] += (float)x;
            if (json_f64(json_get(t->thing.is, "yaw"), &x)) yaw += (float)x;
            deck_set_nums(&own, thing, "at", at, 3);
            if (t->way != 0.f) deck_set_num(&own, thing, "yaw", (double)yaw);
            // Ground is lit and shaded as it is among its like, which are there and not seen.
            for (int y = -1; y <= 1 && t->fills && t->rise < 3 && t->low < 1.f; y++) for (int x_ = -1; x_ <= 1; x_++) {
                if (!x_ && !y) continue;
                Doc *near = stuff_doc_copy(&own, thing);
                const float to[3] = {at[0] + ((float)x_ + (a->grid == DECK_HEXES && y ? .5f : 0.f)) * c, at[1] + (float)y * c * (a->grid == DECK_HEXES ? .8660254f : 1.f), at[2]};
                deck_set_nums(&own, near, "at", to, 3);
                stuff_doc_set(&own, near, "seen", stuff_doc_true(&own, false));
                stuff_doc_add(&own, l, near);
            }
        }
        const size_t big[2] = {full[0] * by, full[1] * by};
        deck_set_flat(&own, ask, turn, tilt, big, (float[2]){pivot[0] * (float)by, pivot[1] * (float)by}, metre * (float)by);
        deck_set_sun(j, &own, ask, turn);
        deck_set_nums(&own, ask, "size", (float[2]){(float)big[0], (float)big[1]}, 2);
        const bool good = deck_set_drawn(j, &own, ask, by, t->name, t->name, &d);
        if (good) {
            deck_set_cell(j, &own, &d, by, t->thing.own, t->name, NULL, 0, pivot);
            if (t->fills) {
                const long at[2] = {(long)beside, (long)over};
                DeckCell *o = &j->cells.p[j->cells.n - 1];
                Print one = o->pic;
                if (a->pixel.is) {
                    // Whether a pixel of pixel art is there is told the same way, before it has its colour.
                    DeckCel *q = &j->cels.p[j->cels.n - 1];
                    one = print_empty(&own, full[0], full[1]);
                    for (size_t k = 0; k < one.px.n; k++) { const V3 l = deck_unlab(AT(q->lab, k)); const float is = AT(q->there, k); one.px.p[k] = (RenderPixel){{l.c[0] * is, l.c[1] * is, l.c[2] * is, is}}; }
                    const size_t lost = fitted(&own, &one, &cell, t->rise, at, t->ground);
                    for (size_t k = 0; k < one.px.n; k++) { const RenderPixel *o_ = &one.px.p[k]; const float by_ = o_->c[3] > 1e-6f ? 1.f / o_->c[3] : 0.f; q->there.p[k] = o_->c[3]; q->lab.p[k] = deck_lab(v3(o_->c[0] * by_, o_->c[1] * by_, o_->c[2] * by_)); }
                    if (lost) deck_set_note(j, &j->findings, ask_say(m, "%s leaves %zu pixels of its cell's edge open, so what is behind shows there: make it a full %g m", t->name, lost, (double)c));
                } else if (!a->line.is) {
                    const size_t lost = fitted(&own, &one, &cell, t->rise, at, t->ground);
                    if (lost) deck_set_note(j, &j->findings, ask_say(m, "%s leaves %zu pixels of its cell's edge open, so what is behind shows there: make it a full %g m", t->name, lost, (double)c));
                }
            }
        }
        mem_close(&own);
        if (!good) return false;
    }
    if (a->blend) {
        DeckGrounds ones = {0};
        for (size_t i = 0; i < tiles.n; i += tiles.p[i].ground ? tiles.p[i].of * tiles.p[i].of : 1) if (tiles.p[i].ground) {
            const Json *is = tiles.p[i].thing.is, *of = is->kind == JSON_OBJECT ? json_get(is, "of") : is;
            PUSH(m, ones, ((DeckGround){ask_say(m, "%.*s", (int)of->n, of->text), tiles.p[i].thing.name, tiles.p[i].of, i}));
        }
        const float step[2][2] = {{look[0].c[0] * c * metre, -look[1].c[0] * c * metre}, {look[0].c[1] * c * metre, -look[1].c[1] * c * metre}};
        if (!deck_set_blends(j, &ones, step, (long[2]){(long)beside, (long)over})) return false;
    }
    // What a step in the world is on the screen, for whoever puts tiles where a level says.
    Doc *more = j->told.more = stuff_doc_object(m), *steps = stuff_doc_object(m);
    const float cx[2] = {look[0].c[0] * c * metre, -look[1].c[0] * c * metre}, cy[2] = {-look[0].c[1] * c * metre, look[1].c[1] * c * metre}, cz[2] = {0.f, -up};
    const float *const to[3] = {cx, cy, cz};
    static const char *const STEP[3] = {"+X", "-Y", "+Z a metre"};
    for (int i = 0; i < 3; i++) { const float r[2] = {roundf(to[i][0] * 100.f) / 100.f, roundf(to[i][1] * 100.f) / 100.f}; deck_set_nums(m, steps, STEP[i], r, 2); }
    stuff_doc_set(m, more, "step", steps);
    deck_set_num(m, more, "tilt", round((double)tilt * 100.) / 100.);
    return true;
}
