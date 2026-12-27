// See film.h.
#include "view/film.h"
#include "file/png.h"
#include "file/json.h"
#include <stdarg.h>
#include <stdio.h>
#include <math.h>

static const char *say(Mem *m, const char *how, ...) __attribute__((format(printf, 2, 3)));
static const char *say(Mem *m, const char *how, ...) {
    va_list a;
    char *o = NULL;
    size_t cap = 0;
    va_start(a, how);
    int n = vsnprintf(NULL, 0, how, a);
    va_end(a);
    if (n < 0) give_up("words that cannot be written");
    o = mem_grow(m, NULL, &cap, (size_t)n + 1, 1);
    va_start(a, how);
    vsnprintf(o, (size_t)n + 1, how, a);
    va_end(a);
    return o;
}
static size_t from(const FilmOf *f) { return f->size[0] * f->size[1] * 3; }

// ---- a PNG that moves
static void be32(uint8_t *p, uint32_t x) { for (int i = 0; i < 4; i++) p[i] = (uint8_t)(x >> (24 - 8 * i)); }
static uint32_t at32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
/// `lead`: a number before what is in it, for a frame past the first.
static void part(Mem *m, Bytes *out, const Crc *c, const char *name, const uint32_t *lead, const uint8_t *p, size_t n) {
    size_t at = out->n, all = n + (lead ? 4 : 0);
    if (all > INT32_MAX) give_up("a frame of over 2 GB");
    be32(bytes_more(m, out, 4), (uint32_t)all);
    bytes_put(m, out, name, 4);
    if (lead) be32(bytes_more(m, out, 4), *lead);
    bytes_put(m, out, p, n);
    uint32_t sum = file_crc(c, 0, &AT(*out, at + 4), all + 4);
    be32(bytes_more(m, out, 4), sum);
}
typedef struct { const FilmOf *f; Bytes *one; Mem *mem; } Frames;
static void frame_some(void *of, size_t a, size_t b) {
    Frames *w = of;
    PngAsk ask = {.wide = (uint32_t)w->f->size[0], .high = (uint32_t)w->f->size[1], .kind = PNG_RGB, .bits = 8, .how = PNG_SMALL};
    Wrong wrong;
    for (size_t i = a; i < b; i++) if (!png_write(&w->mem[i], &ask, w->f->frames[i], from(w->f), &w->one[i], &wrong)) give_up(wrong.why);
}
LIST(Mem, Mems);
LIST(Bytes, Files);
Bytes film_moving(Mem *m, const FilmOf *f, unsigned threads) {
    Mem own;
    mem_open(&own);
    Mems mems = {0};
    Files one = {0};
    Bytes out = {0};
    Crc sums;
    crc_open(&sums);
    SIZED(&own, mems, f->n);
    SIZED(&own, one, f->n);
    for (size_t i = 0; i < f->n; i++) mem_open(&mems.p[i]);
    share(f->n, 1, threads, frame_some, &(Frames){f, one.p, mems.p});
    float r = roundf(f->fps * 100.f);
    uint32_t seq = 0, by = r >= 1.f ? r > 65535.f ? 65535 : (uint32_t)r : 1;
    for (size_t i = 0; i < f->n; i++) {
        const Bytes *b = &one.p[i];
        uint8_t head[26] = {0};
        if (!i) {
            bytes_put(m, &out, b->p, 33);                          // the sign and how large it is
            uint8_t many[8] = {0};
            be32(many, (uint32_t)f->n);
            part(m, &out, &sums, "acTL", NULL, many, 8);
        }
        be32(head, seq++);
        be32(head + 4, (uint32_t)f->size[0]);
        be32(head + 8, (uint32_t)f->size[1]);
        head[21] = 100;
        head[22] = (uint8_t)(by >> 8);
        head[23] = (uint8_t)by;
        part(m, &out, &sums, "fcTL", NULL, head, 26);
        for (size_t at = 33; at + 12 <= b->n;) {
            size_t n = at32(b->p + at);
            if (!memcmp(b->p + at + 4, "IDAT", 4)) { part(m, &out, &sums, i ? "fdAT" : "IDAT", i ? &seq : NULL, &AT(*b, at + 8), n); if (i) seq++; }
            at += n + 12;
        }
    }
    part(m, &out, &sums, "IEND", NULL, NULL, 0);
    for (size_t i = 0; i < f->n; i++) mem_close(&mems.p[i]);
    mem_close(&own);
    return out;
}

// ---- by a program
FilmWords film_words(Mem *m, const FilmOf *f, const char *codec, const char *const *how, const char *end, const char *to) {
    FilmWords o = {0};
    char fps[REAL_ROOM];
    fps[real32_text(f->fps, fps)] = 0;
    size_t n = strlen(fps);
    if (n > 2 && !strcmp(fps + n - 2, ".0")) fps[n - 2] = 0;                 // 24, not 24.0
    const char *a[] = {"ffmpeg", "-hide_banner", "-loglevel", "error", "-nostdin", "-y", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", say(m, "%zux%zu", f->size[0], f->size[1]), "-r", say(m, "%s", fps), "-i", "pipe:0", "-an",
        // Colours said as well as made: a player that guesses would show it paler. Half the colour wants even sides.
        "-vf", "pad=ceil(iw/2)*2:ceil(ih/2)*2,scale=out_color_matrix=bt709:out_range=tv,format=yuv420p", "-colorspace", "bt709", "-color_primaries", "bt709", "-color_trc", "bt709", "-color_range", "tv", "-c:v", codec};
    static const char *const LAST[] = {"-map_metadata", "-1", "-fflags", "+bitexact", "-flags:v", "+bitexact"};
    for (size_t i = 0; i < sizeof a / sizeof *a; i++) PUSH(m, o, a[i]);
    for (; *how; how++) PUSH(m, o, *how);
    for (size_t i = 0; i < 6; i++) PUSH(m, o, LAST[i]);
    if (!strcmp(end, ".mp4")) { PUSH(m, o, "-movflags"); PUSH(m, o, "+faststart"); }
    PUSH(m, o, to);
    PUSH(m, o, NULL);
    return o;
}
FilmMade film_encode(Mem *m, const FilmOf *f, bool webm, const FilmBy *by, unsigned threads) {
    static const struct { const char *codec, *how[13]; } WAYS[4] = {
        {"libvpx-vp9", {"-crf", "24", "-b:v", "0", "-row-mt", "1", "-deadline", "good", "-cpu-used", "3"}},
        {"libx264", {"-preset", "medium", "-crf", "16", "-tune", "animation"}}, {"libopenh264", {"-b:v", "12M"}}, {"mpeg4", {"-q:v", "2"}},
    };
    const char *end = webm ? ".webm" : ".mp4", *why = "no ffmpeg on the PATH";
    for (size_t i = webm ? 0 : 1; by && by->through && i < (webm ? 1 : 4); i++) {
        Bytes b = {0};
        const char *no = "";
        FilmCame came = by->through(by->of, m, f, WAYS[i].codec, WAYS[i].how, end, &b, &no);
        if (came == FILM_DONE) return (FilmMade){b, end, NULL};
        if (came == FILM_NONE) break;
        why = no;
    }
    return (FilmMade){film_moving(m, f, threads), ".png", say(m, "%s: an animated .png was written instead of %s", why, end)};
}

// ---- side by side
typedef struct { const uint8_t *from; uint8_t *to; const uint8_t *on; } Flat;
static void flat_some(void *of, size_t a, size_t b) {
    const Flat *f = of;
    for (size_t i = a; i < b; i++) for (size_t k = 0; k < 3; k++) { uint32_t l = f->from[i * 4 + 3]; f->to[i * 3 + k] = (uint8_t)((f->from[i * 4 + k] * l + f->on[k] * (255 - l) + 127) / 255); }
}
Bytes film_flat(Mem *m, const uint8_t *rgba, size_t pixels, const uint8_t on[3], unsigned threads) {
    Bytes out = {0};
    SIZED(m, out, pixels * 3);
    share(pixels, 4096, threads, flat_some, &(Flat){rgba, out.p, on});
    return out;
}
Bytes film_strip(Mem *m, const FilmOf *f, size_t most, size_t wide, size_t size[2]) {
    size_t n = f->n < most ? f->n : most, W = f->size[0], H = f->size[1];
    if (!n) n = 1;
    size_t cols = n > 4 ? (n + 1) / 2 : n, rows = (n + cols - 1) / cols, w = wide / cols < W ? wide / cols : W;
    if (!w) w = 1;
    size_t h = H * w / (W ? W : 1);
    if (!h) h = 1;
    Bytes out = {0};
    size[0] = cols * w;
    size[1] = rows * h;
    SIZED(m, out, size[0] * size[1] * 3);
    FILL(out, 0);
    for (size_t k = 0; k < n; k++) {
        if (!f->n) break;
        const uint8_t *p = f->frames[n > 1 ? k * f->n / n : 0];
        for (size_t y = 0; y < h; y++) for (size_t x = 0; x < w; x++) {
            // The mean of what a pixel stands for.
            size_t x0 = x * W / w, x1 = (x + 1) * W / w, y0 = y * H / h, y1 = (y + 1) * H / h;
            uint32_t s[3] = {0};
            if (x1 < x0 + 1) x1 = x0 + 1;
            if (y1 < y0 + 1) y1 = y0 + 1;
            for (size_t j = y0; j < y1; j++) for (size_t i = x0; i < x1; i++) for (size_t c = 0; c < 3; c++) s[c] += p[(j * W + i) * 3 + c];
            size_t at = ((k / cols * h + y) * size[0] + k % cols * w + x) * 3;
            for (size_t c = 0; c < 3; c++) AT(out, at + c) = (uint8_t)(s[c] / (uint32_t)((x1 - x0) * (y1 - y0)));
        }
    }
    return out;
}
Bytes film_png(Mem *m, const uint8_t *rgb, const size_t size[2]) {
    PngAsk ask = {.wide = (uint32_t)size[0], .high = (uint32_t)size[1], .kind = PNG_RGB, .bits = 8, .how = PNG_SMALL};
    Bytes out;
    Wrong w;
    if (!png_write(m, &ask, rgb, size[0] * size[1] * 3, &out, &w)) give_up(w.why);
    return out;
}
