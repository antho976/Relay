// See pack.h.
#include <limits.h>
#include <stdlib.h>
#include <strings.h>
#include "probe/pack.h"

enum { MOST = 1 << 30 };
static int sixty_four(uint8_t c) { return c >= 'A' && c <= 'Z' ? c - 'A' : c >= 'a' && c <= 'z' ? c - 'a' + 26 : c >= '0' && c <= '9' ? c - '0' + 52 : c == '+' || c == '-' ? 62 : c == '/' || c == '_' ? 63 : -1; }
static int sixteen(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }
static const char *get(Mem *m, Text uri, ProbeFrom from, Bytes *out) {
    if (jot_starts(uri, "data:")) {
        const size_t at = jot_find(uri, ";base64,");
        if (at == SIZE_MAX) return "its data: is not in base64";
        uint32_t held = 0;
        int bits = 0;
        for (size_t i = at + 8; i < uri.n; i++) {
            const int x = sixty_four((uint8_t)uri.p[i]);
            if (x < 0) continue;
            held = held << 6 | (uint32_t)x;
            if ((bits += 6) >= 8) { bits -= 8; PUSH(m, *out, (uint8_t)(held >> bits)); }
        }
        return NULL;
    }
    // %20 and the like. Only what lies beside it or below: never up, never from the root or from the net.
    Bytes name = {0};
    for (size_t i = 0; i < uri.n; i++) {
        int c = (uint8_t)uri.p[i];
        if (c == '%' && uri.n - i > 2 && sixteen(uri.p[i + 1]) >= 0 && sixteen(uri.p[i + 2]) >= 0) { c = sixteen(uri.p[i + 1]) * 16 + sixteen(uri.p[i + 2]); i += 2; }
        if (!c) return "a file beside it has a name that cannot be";
        PUSH(m, name, (uint8_t)c);
    }
    const Text is = {(const char *)name.p, name.n};
    if (!is.n || is.p[0] == '/' || is.p[0] == '\\' || jot_find(is, "..") != SIZE_MAX || jot_find(is, "://") != SIZE_MAX) return jot_fmt(m, "it names a file that is not beside it: %.*s", TREE_T(is));
    const char *why = from.read ? from.read(from.of, m, jot_word_of(m, is), out) : "it is not read";
    return why ? jot_fmt(m, "%.*s, which it names: %s", TREE_T(is), why) : NULL;
}
static bool pad(Mem *m, Bytes *b, uint8_t with) { while (b->n % 4) PUSH(m, *b, with); return b->n <= MOST; }

const char *probe_pack(Mem *m, const uint8_t *gltf, size_t n, ProbeFrom from, Bytes *out) {
    JsonWrong w;
    Tree *doc = jot_read(m, (Text){(const char *)gltf, n}, &w);
    if (!doc) return jot_fmt(m, "its JSON is broken: %s", w.why);
    if (doc->kind != JSON_OBJECT) return "it is no glTF";
    Bytes bin = {0};
    struct { size_t *p, n, cap; } begins = {0}, sizes = {0};
    const Tree *buffers = jot_get(doc, "buffers");
    for (size_t i = 0; buffers->kind == JSON_LIST && i < buffers->n; i++) {
        Text uri;
        Bytes b = {0};
        const char *why;
        if (!jot_word(jot_get(buffers->p[i].is, "uri"), &uri)) return "it names no file for its numbers";
        if ((why = get(m, uri, from, &b))) return why;
        PUSH(m, begins, bin.n);
        PUSH(m, sizes, b.n);
        if (b.n > MOST - bin.n) return "it is larger than 1 GB";
        bytes_put(m, &bin, b.p, b.n);
        if (!pad(m, &bin, 0)) return "it is larger than 1 GB";
    }
    Tree *views = jot_there(doc, "bufferViews"), *images = jot_there(doc, "images");
    for (size_t i = 0; views && views->kind == JSON_LIST && i < views->n; i++) {
        Tree *v = views->p[i].is;
        uint64_t of = 0, off = 0, many;
        jot_u64(jot_get(v, "buffer"), &of);
        jot_u64(jot_get(v, "byteOffset"), &off);
        if (v->kind != JSON_OBJECT || of >= begins.n || !jot_u64(jot_get(v, "byteLength"), &many) || off > sizes.p[of] || many > sizes.p[of] - off) return "it is cut short";
        jot_set(m, v, "buffer", jot_whole(m, 0));
        jot_set(m, v, "byteOffset", jot_whole(m, (int64_t)(begins.p[of] + off)));
    }
    if (!views || views->kind != JSON_LIST) { views = jot_list(m); jot_set(m, doc, "bufferViews", views); }
    for (size_t i = 0; images && images->kind == JSON_LIST && i < images->n; i++) {
        Tree *im = images->p[i].is, *v = jot_object(m);
        Text uri;
        Bytes b = {0};
        if (im->kind != JSON_OBJECT || !jot_word(jot_get(im, "uri"), &uri)) continue;
        // A picture that is not there does not keep the shape from being read: it is told as one that is missing.
        if (get(m, uri, from, &b) || b.n < 12) continue;
        if (b.n > MOST - bin.n) return "it is larger than 1 GB";
        jot_set(m, v, "buffer", jot_whole(m, 0));
        jot_set(m, v, "byteOffset", jot_whole(m, (int64_t)bin.n));
        jot_set(m, v, "byteLength", jot_whole(m, (int64_t)b.n));
        jot_drop(im, "uri");
        jot_set(m, im, "bufferView", jot_whole(m, (int64_t)views->n));
        if (!jot_word(jot_get(im, "mimeType"), &uri)) jot_set(m, im, "mimeType", jot_words(m, jot_t(b.p[0] == 0xff ? "image/jpeg" : !memcmp(b.p + 8, "WEBP", 4) ? "image/webp" : "image/png")));
        jot_push(m, views, v);
        bytes_put(m, &bin, b.p, b.n);
        if (!pad(m, &bin, 0)) return "it is larger than 1 GB";
    }
    Tree *one = jot_object(m), *l = jot_list(m);
    jot_set(m, one, "byteLength", jot_whole(m, (int64_t)bin.n));
    if (bin.n) jot_push(m, l, one);
    jot_set(m, doc, "buffers", l);
    const Text t = jot_text(m, doc, false);
    Bytes text = {0};
    bytes_put(m, &text, t.p, t.n);
    if (!pad(m, &text, ' ')) return "it is larger than 1 GB";
    *out = (Bytes){0};
    bytes_put(m, out, "glTF", 4);
    bytes_u32(m, out, 2);
    bytes_u32(m, out, (uint32_t)(20 + text.n + (bin.n ? 8 + bin.n : 0)));
    bytes_u32(m, out, (uint32_t)text.n);
    bytes_u32(m, out, 0x4E4F534A);
    bytes_put(m, out, text.p, text.n);
    if (bin.n) { bytes_u32(m, out, (uint32_t)bin.n); bytes_u32(m, out, 0x004E4942); bytes_put(m, out, bin.p, bin.n); }
    return NULL;
}

bool probe_gltf(const char *path) { const size_t n = strlen(path); return n >= 5 && !strcasecmp(path + n - 5, ".gltf"); }
/// Of the folder it lies in, and nowhere else, whatever a link there says.
static const char *beside(void *of, Mem *m, const char *name, Bytes *out) {
    char is[PATH_MAX];
    const char *dir = of;
    Wrong w = {{0}};
    if (!realpath(jot_fmt(m, "%s/%s", dir, name), is)) return "there is no such file";
    const size_t n = strlen(dir);
    if (strncmp(is, dir, n) || is[n] != '/') return "it lies outside its folder";
    return file_load(m, is, MOST, out, &w) ? NULL : jot_fmt(m, "%s", w.why);
}
const char *probe_whole(Mem *m, const char *path, Bytes *b) {
    char is[PATH_MAX];
    if (!probe_gltf(path)) return NULL;
    if (!realpath(path, is)) return "there is no such file";
    char *cut = strrchr(is, '/');
    if (!cut) return "it lies in no folder";
    *cut = 0;
    Bytes out;
    const char *why = probe_pack(m, b->p, b->n, (ProbeFrom){is, beside}, &out);
    if (!why) *b = out;
    return why;
}
