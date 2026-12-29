#include <ctype.h>
#include <stdio.h>
#include "stuff/cover.h"
#include "stuff/made.h"
#include "stuff/covers.h"

const CoverReady *cover_ready(Text kind) { for (int i = 0; i < COVER_KINDS; i++) if (recipe_is(kind, READY[i].name)) return &READY[i]; return NULL; }
bool cover_along(Text k) { return (k.n >= 4 && !memcmp(k.p + k.n - 4, "bark", 4)) || recipe_is(k, "old wood") || recipe_is(k, "old beams") || recipe_is(k, "mine timber") || recipe_is(k, "kerb") || recipe_is(k, "slabs") || recipe_is(k, "setts") || recipe_is(k, "road paint"); }
double cover_dries(Text word) { return recipe_is(word, "turf") ? 0.6 : recipe_is(word, "moss") ? 0.3 : 0.; }
static const char *const LAID[COVER_LAID][3] = {{"masonry", "hewn", "#9c9280"}, {"brick", "clay", "#8a4a35"}, {"cobbles", "hewn", "#6f6a63"}};
const char *cover_laid(Text word) { for (int i = 0; i < COVER_LAID; i++) if (recipe_is(word, LAID[i][0])) return LAID[i][0]; return NULL; }
RCoat cover_coat(double metres, D2 up) { return (RCoat){.tile = T(""), .metres = metres, .up = up, .share = 1., .patch = 6., .ragged = 0.5}; }

static const RTile *tile_of(const RRecipe *r, Text name) { for (size_t i = 0; i < r->tiles.n; i++) if (recipe_alike(AT(r->tiles, i).name, name)) return &AT(r->tiles, i); return NULL; }
/// `T_OakBark`, or with a number behind it if that is taken. The word is one of ours: plain letters.
static Text free_name(Mem *m, const RRecipe *r, Text word) {
    Bytes b = {0};
    bytes_put(m, &b, "T_", 2);
    bool begins = true;
    for (size_t i = 0; i < word.n; i++) {
        uint8_t c = (uint8_t)word.p[i];
        if (c < 128 && !isalnum(c)) { begins = true; continue; }
        PUSH(m, b, begins && c < 128 ? (uint8_t)toupper(c) : c);
        begins = false;
    }
    size_t base = b.n;
    for (unsigned i = 2; tile_of(r, (Text){(const char *)b.p, b.n}); i++) {
        char t[12];
        b.n = base;
        bytes_put(m, &b, t, (size_t)snprintf(t, sizeof t, "%u", i));
    }
    return (Text){(const char *)b.p, b.n};
}
void cover_settle(Mem *m, RRecipe *r, const RCover *of, const CoverStuff *stuffs, size_t n, uint32_t size, const CoverHelp *h) {
    RCover c = *of;
    for (size_t i = 0; i < n; i++) {
        const CoverStuff *s = &stuffs[i];
        double metres = s->coat.metres;
        const RTile *had = NULL;
        for (size_t k = 0; k < r->tiles.n && !had; k++) {
            const RTile *t = &AT(r->tiles, k);
            if (!t->decal && t->metres == metres && t->size == size && recipe_same(recipe_way_RLayers(), &t->layers, &s->layers)) had = t;
        }
        Text name = had ? had->name : free_name(m, r, s->word);
        if (!had) PUSH(m, r->tiles, (RTile){.name = name, .size = size, .metres = metres, .layers = s->layers, .green = GREEN_UNREAL, .out = TEX_OUT_PNG, .span = c.span});
        const RCoat *known = NULL;
        for (size_t k = 0; k < c.coats.n && !known; k++) if (recipe_alike(AT(c.coats, k).tile, name)) known = &AT(c.coats, k);
        for (size_t j = 0; j < r->covers.n && !known; j++) {
            const RCoats *laid = &AT(r->covers, j).coats;
            for (size_t k = 0; k < laid->n && !known; k++) if (recipe_alike(AT(*laid, k).tile, name)) known = &AT(*laid, k);
        }
        RCoat coat = s->coat;
        coat.tile = name;
        if (known) coat.mean = known->mean; else h->mean(h->of, &s->layers, metres, coat.mean.c);
        // What stands as walls. A stone's own rock is laid finer, and no larger than the stone.
        coat.far = recipe_is(s->word, "crag") && metres >= 3. ? 1. : 0.;
        PUSH(m, c.coats, coat);
    }
    PUSH(m, r->covers, c);
}
void cover_unlaid(Mem *m, RRecipe *r, const CoverHelp *h) {
    // Those it adds are looked at by none: their blocks are gone, and the Rust counts before it starts.
    for (size_t i = 0, many = r->covers.n; i < many; i++) {
        if (!AT(r->covers, i).blocks.is) continue;
        const Text word = AT(r->covers, i).blocks.v.a, name = AT(r->covers, i).name;
        const RD3Opt own = AT(r->covers, i).blocks.v.b;
        bool some = false, all = true;
        for (size_t a = 0; a < r->assets.n; a++) {
            const RAssetRecipe *x = &AT(r->assets, a);
            for (size_t p = 0; !x->texture && p < x->parts.n; p++) if (recipe_alike(AT(x->parts, p).mat, name)) { if (h->in_blocks(h->of, &AT(x->parts, p).shape)) some = true; else all = false; }
        }
        if (!some) continue;
        int k = 0;
        while (k < COVER_LAID && !recipe_is(word, LAID[k][0])) k++;
        if (k == COVER_LAID) give_up("a cover of blocks that are none");
        RLayers layers = {0};
        if (!h->made(h->of, m, LAID[k][1], own.is ? own.v : made_hex(LAID[k][2]), AT(r->covers, i).seed, &layers)) continue;
        RCover c = AT(r->covers, i);
        const RCoats was = c.coats;
        const RCoat old = AT(was, 0);
        const RTile *t = tile_of(r, old.tile);
        uint32_t had = t ? t->size : 1024;
        c.coats = (RCoats){0};
        c.blocks = (RTextD3OptOpt){0};
        if (!all) {
            // Both: what is of blocks gets a material of its own.
            Bytes b = {0};
            bytes_put(m, &b, name.p, name.n);
            bytes_put(m, &b, "Hewn", 4);
            c.name = (Text){(const char *)b.p, b.n};
            for (size_t a = 0; a < r->assets.n; a++) {
                RParts *of = &AT(r->assets, a).parts;
                for (size_t p = 0; p < of->n; p++) if (recipe_alike(AT(*of, p).mat, name) && h->in_blocks(h->of, &AT(*of, p).shape)) AT(*of, p).mat = c.name;
            }
        }
        CoverStuff s = {layers, recipe_words(LAID[k][1]), old};
        s.coat.metres = least(old.metres, 2.2);
        cover_settle(m, r, &c, &s, 1, had, h);
        RCover laid = AT(r->covers, r->covers.n - 1);
        r->covers.n--;
        for (size_t p = 1; p < was.n; p++) PUSH(m, laid.coats, AT(was, p));
        if (all) AT(r->covers, i) = laid; else PUSH(m, r->covers, laid);
        bool worn = false;
        for (size_t j = 0; j < r->covers.n; j++) for (size_t p = 0; p < AT(r->covers, j).coats.n; p++) worn |= recipe_alike(AT(AT(r->covers, j).coats, p).tile, old.tile);
        if (worn) continue;
        size_t kept = 0;
        for (size_t p = 0; p < r->tiles.n; p++) if (!recipe_alike(AT(r->tiles, p).name, old.tile)) { AT(r->tiles, kept) = AT(r->tiles, p); kept++; }
        r->tiles.n = kept;
    }
}
void cover_plain(const RCover *c, double out[4]) {
    double n = (double)c->coats.n;
    for (int k = 0; k < 4; k++) {
        out[k] = -0.;
        for (size_t i = 0; i < c->coats.n; i++) out[k] += AT(c->coats, i).mean.c[k] * (n == 1. ? 1. : i == 0 ? 0.55 : 0.45 / (n - 1.));
    }
}
void cover_said(JsonOut *o, const RCover *c) {
    double p[4];
    cover_plain(c, p);
    JsonOut whole = json_out(o->m, false);
    recipe_json(&whole, recipe_way_RCover(), c);
    // Its own words, and two more before they close.
    JsonOut more = json_out(o->m, false);
    json_open(&more, '[');
    for (int k = 0; k < 3; k++) json_real(&more, p[k]);
    json_close(&more, ']');
    Bytes b = whole.to;
    b.n--;
    bytes_put(o->m, &b, ",\"color\":", 9);
    bytes_put(o->m, &b, more.to.p, more.to.n);
    bytes_put(o->m, &b, ",\"rough\":", 9);
    JsonOut rough = json_out(o->m, false);
    json_real(&rough, p[3]);
    bytes_put(o->m, &b, rough.to.p, rough.to.n);
    bytes_put(o->m, &b, "}", 1);
    json_raw(o, b.p, b.n);
}
void cover_mean(const uint8_t *color, const uint8_t *orm, size_t pixels, double out[4]) {
    for (size_t k = 0; k < 3; k++) {
        double sum = -0.;
        for (size_t i = 0; color && i < pixels; i++) {
            float c = (float)color[4 * i + k] / 255.f;
            sum += (double)(c <= 0.04045f ? c / 12.92f : powf((c + 0.055f) / 1.055f, 2.4f));
        }
        out[k] = color ? round(sum / (double)pixels * 1e4) / 1e4 : 0.4;
    }
    double sum = -0.;
    for (size_t i = 0; orm && i < pixels; i++) sum += (double)orm[4 * i + 1] / 255.;
    out[3] = orm ? round(sum / (double)pixels * 1e4) / 1e4 : 0.85;
}
