// The files that say where each picture of a set lies. See deck.h.
#include "sheet2d/deck.h"
#include "ask/look.h"
#include "render/material.h"

// ---- for anybody
static void pair(JsonOut *o, const char *k, const char *a, size_t x, const char *b, size_t y) { json_key(o, k); json_open(o, '{'); json_key(o, a); json_whole(o, x); json_key(o, b); json_whole(o, y); json_close(o, '}'); }
static void corner(JsonOut *o, const char *k, const size_t at[2], const size_t size[2]) {
    json_key(o, k);
    json_open(o, '{');
    json_key(o, "x"); json_whole(o, at[0]);
    json_key(o, "y"); json_whole(o, at[1]);
    json_key(o, "w"); json_whole(o, size[0]);
    json_key(o, "h"); json_whole(o, size[1]);
    json_close(o, '}');
}
static double rounded(float x, double by) { return round((double)x * by) / by; }
Bytes deck_json(Mem *m, const DeckTold *t) {
    JsonOut o = json_out(m, true);
    json_open(&o, '{');
    json_key(&o, "frames");
    json_open(&o, '{');
    for (size_t i = 0; i < t->cells->n; i++) {
        const DeckCell *c = &t->cells->p[i];
        json_key(&o, c->name);
        json_open(&o, '{');
        corner(&o, "frame", c->at, c->cut);
        json_key(&o, "rotated"); json_word(&o, "false");
        json_key(&o, "trimmed"); json_word(&o, c->cut[0] != c->size[0] || c->cut[1] != c->size[1] ? "true" : "false");
        corner(&o, "spriteSourceSize", c->off, c->cut);
        pair(&o, "sourceSize", "w", c->size[0], "h", c->size[1]);
        json_key(&o, "pivot");
        json_open(&o, '{');
        json_key(&o, "x"); json_real(&o, rounded(c->pivot[0] / (float)c->size[0], 1e5));
        json_key(&o, "y"); json_real(&o, rounded(c->pivot[1] / (float)c->size[1], 1e5));
        json_close(&o, '}');
        if (c->ground[0]) { json_key(&o, "corners"); json_open(&o, '['); for (int k = 0; k < 4; k++) json_say(&o, AT(t->grounds, c->ground[k] - 1)); json_close(&o, ']'); }
        json_close(&o, '}');
    }
    json_close(&o, '}');
    if (t->clips.n) {
        json_key(&o, "animations");
        json_open(&o, '{');
        for (size_t k = 0; k < t->clips.n; k++) {
            json_key(&o, t->clips.p[k].name);
            json_open(&o, '[');
            for (size_t i = 0; i < t->cells->n; i++) if (t->cells->p[i].clip && !strcmp(t->cells->p[i].clip, t->clips.p[k].name)) json_say(&o, t->cells->p[i].name);
            json_close(&o, ']');
        }
        json_close(&o, '}');
    }
    json_key(&o, "meta");
    json_open(&o, '{');
    json_key(&o, "app"); json_say(&o, "relay-art");
    json_key(&o, "target"); json_say(&o, "paper2d");
    json_key(&o, "version"); json_say(&o, "1.0");
    json_key(&o, "image"); json_say(&o, t->image);
    json_key(&o, "format"); json_say(&o, "RGBA8888");
    pair(&o, "size", "w", t->size[0], "h", t->size[1]);
    json_key(&o, "scale"); json_say(&o, "1");
    json_key(&o, "kind"); json_say(&o, deck_kinds[t->ask->kind]);
    if (t->metre > 0.f) { json_key(&o, "pixels_per_metre"); json_real(&o, rounded(t->metre, 1e3)); }
    if (t->tile[0]) pair(&o, "tile", "w", t->tile[0], "h", t->tile[1]);
    if (t->clips.n) {
        json_key(&o, "clips");
        json_open(&o, '{');
        for (size_t k = 0; k < t->clips.n; k++) {
            json_key(&o, t->clips.p[k].name);
            json_open(&o, '{');
            json_key(&o, "fps"); json_real(&o, rounded(t->clips.p[k].fps, 1e3));
            json_key(&o, "loop"); json_word(&o, t->clips.p[k].loop ? "true" : "false");
            json_close(&o, '}');
        }
        json_close(&o, '}');
    }
    if (t->palette.n) {
        json_key(&o, "palette");
        json_open(&o, '[');
        for (size_t i = 0; i < t->palette.n; i++) { char c[8]; look_hex(t->palette.p[i], c); json_say_n(&o, c, 7); }
        json_close(&o, ']');
    }
    for (size_t i = 0; t->more && i < t->more->of.n; i++) { json_key_n(&o, t->more->of.p[i].key, t->more->of.p[i].len); stuff_doc_put(&o, t->more->of.p[i].is); }
    if (t->marks) { json_key(&o, "places"); stuff_doc_put(&o, t->marks); }
    json_close(&o, '}');
    json_close(&o, '}');
    return o.to;
}

// ---- for Godot 4
static void put(Mem *m, Bytes *b, const char *s) { bytes_put(m, b, s, strlen(s)); }
#define SAY(...) put(m, &b, ask_say(m, __VA_ARGS__))
static bool still(const DeckTold *t) { return !t->clips.n; }
Bytes deck_tres(Mem *m, const DeckTold *t) {
    Bytes b = {0};
    if (t->ask->kind == DECK_TILES) {
        const DeckCell *first = &AT(*t->cells, 0);
        const size_t step[2] = {first->size[0] + t->ask->gap, first->size[1] + t->ask->gap};
        SAY("[gd_resource type=\"TileSet\" load_steps=3 format=3]\n\n[ext_resource type=\"Texture2D\" path=\"%s\" id=\"1\"]\n\n[sub_resource type=\"TileSetAtlasSource\" id=\"tiles\"]\n", t->image);
        SAY("resource_name = \"%s\"\ntexture = ExtResource(\"1\")\nmargins = Vector2i(%u, %u)\nseparation = Vector2i(%u, %u)\ntexture_region_size = Vector2i(%zu, %zu)\nuse_texture_padding = false\n", t->name, t->ask->gap, t->ask->gap, t->ask->gap, t->ask->gap, first->size[0], first->size[1]);
        for (size_t i = 0; i < t->cells->n; i++) {
            const DeckCell *c = &t->cells->p[i];
            const size_t x = (c->at[0] - t->ask->gap) / step[0], y = (c->at[1] - t->ask->gap) / step[1];
            SAY("%zu:%zu/0 = 0\n", x, y);
            // Godot puts the middle of the picture on the middle of the cell; this is how far that is from where it belongs.
            const long ox = lroundf(c->pivot[0] - (float)c->size[0] / 2.f), oy = lroundf(c->pivot[1] - (float)c->size[1] / 2.f);
            if (ox || oy) SAY("%zu:%zu/0/texture_origin = Vector2i(%ld, %ld)\n", x, y, ox, oy);
            if (c->ground[0]) {
                // The brush of its editor takes the tile whose corners fit.
                static const char *const ISO[4] = {"top_corner", "right_corner", "bottom_corner", "left_corner"}, *const FLAT[4] = {"top_left_corner", "top_right_corner", "bottom_right_corner", "bottom_left_corner"};
                int of[2] = {c->ground[0], 0};
                for (int k = 0; k < 4; k++) of[1] += c->ground[k] == of[0];
                if (of[1] < 2) for (int k = 1; k < 4; k++) if (c->ground[k] != of[0]) of[0] = c->ground[k], k = 4;
                SAY("%zu:%zu/0/terrain_set = 0\n%zu:%zu/0/terrain = %d\n", x, y, x, y, of[0] - 1);
                for (int k = 0; k < 4; k++) SAY("%zu:%zu/0/terrains_peering_bit/%s = %d\n", x, y, t->ask->grid == DECK_ISO ? SPOT(ISO, k) : SPOT(FLAT, k), c->ground[k] - 1);
            }
            SAY("%zu:%zu/0/custom_data_0 = \"%s\"\n", x, y, c->name);
        }
        SAY("\n[resource]\ntile_shape = %d\n", t->ask->grid == DECK_ISO ? 1 : t->ask->grid == DECK_HEXES ? 3 : 0);
        if (t->ask->grid == DECK_ISO) SAY("tile_layout = 5\n");
        if (t->grounds.n) SAY("terrain_set_0/mode = 1\n");
        for (size_t i = 0; i < t->grounds.n; i++) { const V3 q = t->tones.p[i]; SAY("terrain_set_0/terrain_%zu/name = \"%s\"\nterrain_set_0/terrain_%zu/color = Color(%.3f, %.3f, %.3f, 1)\n", i, t->grounds.p[i], i, (double)material_to_srgb(q.c[0]), (double)material_to_srgb(q.c[1]), (double)material_to_srgb(q.c[2])); }
        SAY("tile_size = Vector2i(%zu, %zu)\ncustom_data_layer_0/name = \"name\"\ncustom_data_layer_0/type = 4\nsources/0 = SubResource(\"tiles\")\n", t->tile[0], t->tile[1]);
        return b;
    }
    SAY("[gd_resource type=\"SpriteFrames\" load_steps=%zu format=3]\n\n[ext_resource type=\"Texture2D\" path=\"%s\" id=\"1\"]\n", t->cells->n + 2, t->image);
    for (size_t i = 0; i < t->cells->n; i++) {
        const DeckCell *c = &t->cells->p[i];
        SAY("\n[sub_resource type=\"AtlasTexture\" id=\"f%zu\"]\natlas = ExtResource(\"1\")\nregion = Rect2(%zu, %zu, %zu, %zu)\n", i, c->at[0], c->at[1], c->cut[0], c->cut[1]);
        if (c->cut[0] != c->size[0] || c->cut[1] != c->size[1]) SAY("margin = Rect2(%zu, %zu, %zu, %zu)\n", c->off[0], c->off[1], c->size[0] - c->cut[0], c->size[1] - c->cut[1]);
        SAY("filter_clip = true\n");
    }
    SAY("\n[resource]\nanimations = [");
    const size_t many = still(t) ? t->cells->n : t->clips.n;
    for (size_t k = 0; k < many; k++) {
        const char *name = still(t) ? t->cells->p[k].name : t->clips.p[k].name;
        bool any = false;
        SAY("%s{\n\"frames\": [", k ? ", " : "");
        for (size_t i = 0; i < t->cells->n; i++) {
            if (still(t) ? i != k : !t->cells->p[i].clip || strcmp(t->cells->p[i].clip, name)) continue;
            SAY("%s{\n\"duration\": 1.0,\n\"texture\": SubResource(\"f%zu\")\n}", any ? ", " : "", i);
            any = true;
        }
        SAY("],\n\"loop\": %s,\n\"name\": &\"%s\",\n\"speed\": %.3f\n}", still(t) || t->clips.p[k].loop ? "true" : "false", name, still(t) ? 5. : (double)t->clips.p[k].fps);
    }
    SAY("]\n");
    return b;
}
Bytes deck_tscn(Mem *m, const DeckTold *t, const char *frames) {
    Bytes b = {0};
    if (still(t) || !t->cells->n) return b;
    // Of a doll a node for each of its layers, one over the other: what stands before the first - of its animations.
    DeckNames layers = {0};
    for (size_t k = 0; k < t->clips.n && t->ask->kind == DECK_DOLL; k++) {
        const char *name = t->clips.p[k].name, *to = strchr(name, '-');
        const char *l = to ? ask_say(m, "%.*s", (int)(to - name), name) : name;
        bool had = false;
        for (size_t i = 0; i < layers.n; i++) had |= !strcmp(layers.p[i], l);
        if (!had) PUSH(m, layers, l);
    }
    const DeckCell *c = &t->cells->p[0];
    SAY("[gd_scene load_steps=2 format=3]\n\n[ext_resource type=\"SpriteFrames\" path=\"%s\" id=\"1\"]\n\n[node name=\"%s\" type=\"Node2D\"]\n%s", frames, t->name, t->ask->pixel.is ? "texture_filter = 1\n" : "");
    for (size_t k = 0; k < (layers.n ? layers.n : 1); k++) {
        const char *first = t->clips.p[0].name;
        for (size_t i = 0; layers.n && i < t->clips.n; i++) if (!strncmp(t->clips.p[i].name, layers.p[k], strlen(layers.p[k])) && t->clips.p[i].name[strlen(layers.p[k])] == '-') { first = t->clips.p[i].name; break; }
        SAY("\n[node name=\"%s\" type=\"AnimatedSprite2D\" parent=\".\"]\nsprite_frames = ExtResource(\"1\")\nanimation = &\"%s\"\nautoplay = \"%s\"\ncentered = false\noffset = Vector2(%ld, %ld)\n", layers.n ? layers.p[k] : "Sprite", first, first, -lroundf(c->pivot[0]), -lroundf(c->pivot[1]));
    }
    return b;
}
