// The colour and roughness of a cover's stuff on the whole: a tile of it, 48 pixels wide. src/tex/cover.rs, `mean`.
#include "make/in.h"
#include "stuff/cover.h"

void make_mean(void *of, const RLayers *layers, double metres, double out[4]);
void make_mean(void *of, const RLayers *layers, double metres, double out[4]) {
    MakeTool *t = make_tool(of);
    Mem own;
    mem_open(&own);
    // Four numbers, found by unpacking whole scans: a recipe is read anew in every call, so they lie on the disk whatever they took.
    JsonOut j = json_out(&own, false);
    recipe_json(&j, recipe_way_RLayers(), layers);
    ShelfKey key = shelf_key(&metres, sizeof metres);
    key = shelf_key_with(&key, j.to.p, j.to.n);
    Bytes there;
    if (shelf_get(&own, &t->shelf, "mean", &key, &there) && there.n == 4 * sizeof *out) { memcpy(out, there.p, there.n); mem_close(&own); return; }
    TileAsk a = {.name = "mean", .size = 48, .metres = metres, .coats = stuff_coats(&own, layers, &t->kit), .green = GREEN_UNREAL, .out = OUT_PNG};
    SheetWith with = {.stuffs = &t->stuffs, .kept = t->kept, .threads = t->threads};
    Maps maps;
    Png color = {0}, orm = {0};
    Wrong w;
    const bool is = sheet_tile(&own, &a, &with, &maps);
    for (size_t i = 0; is && i < maps.files.n; i++) {
        const Pic *p = &maps.files.p[i];
        if (p->is == PIC_COLOR && !png_rgba(&own, p->png.p, p->png.n, &color, &w)) color.px.p = NULL;
        if (p->is == PIC_ORM && !png_rgba(&own, p->png.p, p->png.n, &orm, &w)) orm.px.p = NULL;
    }
    cover_mean(color.px.p, orm.px.p, 48 * 48, out);
    if (is && color.px.p && orm.px.p) shelf_put(&t->shelf, "mean", &key, &(Bytes){(uint8_t *)out, 4 * sizeof *out, 4 * sizeof *out});
    mem_close(&own);
}
