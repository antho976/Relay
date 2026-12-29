// Where one ground goes over into another. See in.h.
//
// Of a cell each corner is of one ground or of the other, and the two that share a side with a neighbour are the same in both: so any map of corners is
// laid with these sixteen, and nothing has to fit but them. Where the border runs within the cell goes by how near each corner is and by an unevenness
// that comes round again after a cell, so along each side it is where the neighbour has it.
#include "sheet2d/in.h"

static float mixed(uint32_t x, uint32_t y, uint32_t seed) {
    uint32_t h = x * 374761393u + y * 668265263u + seed * 2147483647u;
    h = (h ^ h >> 13) * 1274126177u;
    return (float)((h ^ h >> 16) & 0xffffu) / 65535.f * 2.f - 1.f;
}
/// Unevenness from -1 to 1 that comes round after 1 both ways.
static float uneven(float u, float v) {
    static const uint32_t WAVES[3] = {3, 7, 13};
    static const float MUCH[3] = {.55f, .3f, .15f};
    float sum = 0.f;
    u -= floorf(u);
    v -= floorf(v);
    for (int i = 0; i < 3; i++) {
        const uint32_t n = WAVES[i];
        const float x = u * (float)n, y = v * (float)n, fx = smooth3(x - floorf(x)), fy = smooth3(y - floorf(y));
        const uint32_t ix = (uint32_t)x % n, iy = (uint32_t)y % n, jx = (ix + 1) % n, jy = (iy + 1) % n;
        sum += MUCH[i] * ((mixed(ix, iy, n) * (1.f - fx) + mixed(jx, iy, n) * fx) * (1.f - fy) + (mixed(ix, jy, n) * (1.f - fx) + mixed(jx, jy, n) * fx) * fy);
    }
    return sum;
}
/// `corner`: whether the corners at (0,0), (1,0), (1,1), (0,1) are the first ground's. Over 0 it is that.
static float over(const bool corner[4], float u, float v) {
    const float a = (float)corner[0] * (1.f - u) * (1.f - v) + (float)corner[1] * u * (1.f - v) + (float)corner[2] * u * v + (float)corner[3] * (1.f - u) * v;
    return a - .5f + uneven(u, v) * .16f;
}
/// A ground's own picture, whatever it was made ready for.
static Print picture(DeckJob *j, Mem *m, size_t i) {
    if (!j->a->pixel.is) return AT(j->cells, i).pic;
    const DeckCel *c = &AT(j->cels, i);
    Print p = print_empty(m, c->size[0], c->size[1]);
    for (size_t k = 0; k < p.px.n; k++) { const V3 q = deck_unlab(AT(c->lab, k)); const float a = AT(c->there, k); p.px.p[k] = (RenderPixel){{q.c[0] * a, q.c[1] * a, q.c[2] * a, a}}; }
    return p;
}
static size_t number(DeckJob *j, const DeckGround *g) {
    for (size_t i = 0; i < j->told.grounds.n; i++) if (!strcmp(j->told.grounds.p[i], g->name)) return i + 1;
    PUSH(j->m, j->told.grounds, g->name);
    // Its mean colour, which an editor shows it by.
    Mem own;
    mem_open(&own);
    const Print p = picture(j, &own, g->first);
    V3 sum = {{0.f}};
    float all = 0.f;
    for (size_t i = 0; i < p.px.n; i++) { for (int k = 0; k < 3; k++) sum.c[k] += p.px.p[i].c[k]; all += p.px.p[i].c[3]; }
    PUSH(j->m, j->told.tones, mul(sum, 1.f / mostf(all, 1e-6f)));
    mem_close(&own);
    return j->told.grounds.n;
}
bool deck_set_blends(DeckJob *j, const DeckGrounds *ones, const float step[2][2], const long at[2]) {
    Mem *m = j->m;
    DeckBlends pairs = j->a->blends;
    if (ones->n < 2) return deck_set_failed(j, "blend is between two grounds: of=[\"T_Grass\", \"T_Sand\"], each a tex.tile of the recipe");
    for (size_t i = 0; !j->a->blends.n && i + 1 < ones->n; i++) PUSH(m, pairs, ((DeckBlend){{ones->p[i].of, ones->p[i + 1].of}}));
    const float turn = step[0][0] * step[1][1] - step[1][0] * step[0][1];
    // Which corner of the cell is at the top of its picture (or at the top left), and on clockwise.
    static const float CORNER[4][2] = {{0.f, 0.f}, {1.f, 0.f}, {1.f, 1.f}, {0.f, 1.f}};
    size_t first = 0;
    float best = FLT_MAX;
    for (size_t i = 0; i < 4; i++) {
        const float x = (CORNER[i][0] - .5f) * step[0][0] + (CORNER[i][1] - .5f) * step[1][0], y = (CORNER[i][0] - .5f) * step[0][1] + (CORNER[i][1] - .5f) * step[1][1], far = j->a->grid == DECK_ISO ? y : x + y;
        if (far < best) best = far, first = i;
    }
    // Picture rows go down, so the corners counted against the clock in the world go against it here too.
    for (size_t i = 0; i < ones->n; i++) { const uint8_t n = (uint8_t)number(j, &ones->p[i]); for (uint32_t k = 0; k < ones->p[i].parts * ones->p[i].parts; k++) for (int q = 0; q < 4; q++) AT(j->cells, ones->p[i].first + k).ground[q] = n; }
    for (size_t b = 0; b < pairs.n; b++) {
        const DeckGround *g[2] = {NULL, NULL};
        for (int k = 0; k < 2; k++) {
            for (size_t i = 0; i < ones->n; i++) if (!strcmp(ones->p[i].of, pairs.p[b].of[k])) g[k] = &ones->p[i];
            if (!g[k]) return deck_set_failed(j, ask_say(m, "blend: %s is no ground of this set: it goes into `of` too, and is a tex.tile of the recipe", pairs.p[b].of[k]));
        }
        const uint32_t n = g[0]->parts % g[1]->parts == 0 ? g[0]->parts : g[1]->parts % g[0]->parts == 0 ? g[1]->parts : g[0]->parts * g[1]->parts;
        if (n > 4) return deck_set_failed(j, ask_say(m, "blend: %s and %s come round together only after %u cells, %u pictures: give both tiles the same metres", g[0]->name, g[1]->name, n, n * n * 14));
        const uint8_t id[2] = {(uint8_t)number(j, g[0]), (uint8_t)number(j, g[1])};
        for (uint32_t y = 0; y < n; y++) for (uint32_t x = 0; x < n; x++) {
            Mem own;
            mem_open(&own);
            const Print a = picture(j, &own, g[0]->first + (y % g[0]->parts) * g[0]->parts + x % g[0]->parts), c = picture(j, &own, g[1]->first + (y % g[1]->parts) * g[1]->parts + x % g[1]->parts);
            const size_t w = a.size[0], h = a.size[1];
            const DeckCell like = AT(j->cells, g[0]->first);
            for (uint32_t bits = 1; bits < 15; bits++) {
                bool corner[4];
                char say[5] = {0};
                DeckCell o = like;
                for (size_t k = 0; k < 4; k++) {
                    // `say` and `ground` from the top on clockwise, which is against the way the world counts.
                    const bool is = bits >> (3 - k) & 1;
                    corner[(first + 4 - k) % 4] = is;
                    SPOT(say, k) = is ? '1' : '0';
                    o.ground[k] = id[!is];
                }
                Print p = print_empty(m, w, h);
                for (size_t py = 0; py < h; py++) for (size_t px = 0; px < w; px++) {
                    if (!deck_set_on(j, (long)px - at[0], (long)py - at[1])) continue;
                    float in = 0.f, shade = 0.f;
                    enum { FINE = 4 };
                    for (int q = 0; q < FINE * FINE; q++) {
                        const float sx = (float)px + ((float)(q % FINE) + .5f) / (float)FINE - like.pivot[0], sy = (float)py + ((float)(q / FINE) + .5f) / (float)FINE - like.pivot[1];
                        const float u = (sx * step[1][1] - sy * step[1][0]) / turn + .5f, v = (sy * step[0][0] - sx * step[0][1]) / turn + .5f;
                        in += over(corner, u, v) > 0.f;
                        // The upper ground throws a little shade on the lower, to where the light goes: down at the right.
                        const float dx = sx - 1.6f, dy = sy - 1.6f, u2 = (dx * step[1][1] - dy * step[1][0]) / turn + .5f, v2 = (dy * step[0][0] - dx * step[0][1]) / turn + .5f;
                        shade += over(corner, u2, v2) > 0.f;
                    }
                    in /= (float)(FINE * FINE);
                    shade /= (float)(FINE * FINE);
                    if (j->a->pixel.is) in = in >= .5f;
                    const size_t i = py * w + px;
                    const RenderPixel *top = &AT(a.px, i), *low = &AT(c.px, i);
                    RenderPixel *to = &AT(p.px, i);
                    for (int k = 0; k < 3; k++) to->c[k] = top->c[k] * in + low->c[k] * (1.f - in) * (1.f - .42f * mostf(shade - in, 0.f));
                    to->c[3] = 1.f;
                }
                o.name = n > 1 ? ask_say(m, "%s_%s_%s_%u_%u", g[0]->name, g[1]->name, say, x, y) : ask_say(m, "%s_%s_%s", g[0]->name, g[1]->name, say);
                if (j->a->pixel.is) PUSH(m, j->cels, deck_cel(m, &p, 1)); else o.pic = p;
                PUSH(m, j->cells, o);
            }
            mem_close(&own);
        }
    }
    return true;
}
