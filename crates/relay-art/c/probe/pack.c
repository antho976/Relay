// See pack.h.
#include <limits.h>
#include <stdlib.h>
#include <strings.h>
#include "probe/pack.h"
#include "others/brought.h"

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

const char *probe_bound(Mem *m, const Tree *doc, const Bytes *bin, Bytes *out) {
    const Text t = jot_text(m, doc, false);
    const size_t text = (t.n + 3) & ~(size_t)3, long_ = 20 + text + (bin->n ? 8 + bin->n : 0);
    if (text > MOST || bin->n > MOST || long_ > MOST) return "it is larger than 1 GB";
    *out = (Bytes){0};
    bytes_put(m, out, "glTF", 4);
    bytes_u32(m, out, 2);
    bytes_u32(m, out, (uint32_t)long_);
    bytes_u32(m, out, (uint32_t)text);
    bytes_u32(m, out, 0x4E4F534A);
    bytes_put(m, out, t.p, t.n);
    while (out->n < 20 + text) PUSH(m, *out, ' ');
    if (bin->n) { bytes_u32(m, out, (uint32_t)bin->n); bytes_u32(m, out, 0x004E4942); bytes_put(m, out, bin->p, bin->n); }
    return NULL;
}
/// `own`: the numbers a .glb has in itself, which are those of its first buffer when that names no file.
static const char *packed(Mem *m, Tree *doc, const uint8_t *own, size_t many_own, ProbeFrom from, Bytes *out) {
    probe_astray(m, doc);
    Bytes bin = {0};
    struct { size_t *p, n, cap; } begins = {0}, sizes = {0};
    const Tree *buffers = jot_get(doc, "buffers");
    for (size_t i = 0; buffers->kind == JSON_LIST && i < buffers->n; i++) {
        Text uri;
        Bytes b = {0};
        const char *why;
        const Tree *x = jot_get(buffers->p[i].is, "extensions");
        // One that stands for what is packed, for readers that cannot unpack it, need not be there.
        const bool spare = jot_yes(jot_get(jot_get(x, "EXT_meshopt_compression"), "fallback")) || jot_yes(jot_get(jot_get(x, "KHR_meshopt_compression"), "fallback"));
        if (spare) {}
        else if (jot_word(jot_get(buffers->p[i].is, "uri"), &uri)) { if ((why = get(m, uri, from, &b))) return why; }
        else if (!i && own) bytes_put(m, &b, own, many_own);
        else return "it names no file for its numbers";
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
        // What is packed says where by itself: the other place is the spare one's.
        for (int k = 0; k < 2; k++) {
            Tree *x = jot_there(v, "extensions");
            if (x && x->kind == JSON_OBJECT) x = jot_there(x, k ? "KHR_meshopt_compression" : "EXT_meshopt_compression");
            if (!x || x->kind != JSON_OBJECT) continue;
            jot_set(m, v, "buffer", jot_copy(m, jot_get(x, "buffer")));
            jot_set(m, v, "byteOffset", jot_copy(m, jot_get(x, "byteOffset")));
            jot_set(m, v, "byteLength", jot_copy(m, jot_get(x, "byteLength")));
            v = x;
            break;
        }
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
    return probe_bound(m, doc, &bin, out);
}
const char *probe_pack(Mem *m, const uint8_t *gltf, size_t n, ProbeFrom from, Bytes *out) {
    JsonWrong w;
    Tree *doc = jot_read(m, (Text){(const char *)gltf, n}, &w);
    if (!doc) return jot_fmt(m, "its JSON is broken: %s", w.why);
    if (doc->kind != JSON_OBJECT) return "it is no glTF";
    return packed(m, doc, NULL, 0, from, out);
}

bool probe_file(const char *path) { const size_t n = strlen(path); return probe_gltf(path) || brought_is(path) || (n >= 4 && (!strcasecmp(path + n - 4, ".glb") || !strcasecmp(path + n - 4, ".fbx") || !strcasecmp(path + n - 4, ".npz"))); }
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
/// Whether a .glb has some of its numbers or pictures in files of their own.
static Tree *parted(Mem *m, const Bytes *b, const uint8_t **own, size_t *n) {
    JsonWrong w;
    if (b->n < 20 || memcmp(b->p, "glTF", 4)) return NULL;
    const size_t long_ = (size_t)b->p[12] | (size_t)b->p[13] << 8 | (size_t)b->p[14] << 16 | (size_t)b->p[15] << 24;
    if (long_ > b->n - 20 || !memmem(b->p + 20, long_, "\"uri\"", 5)) return NULL;
    Tree *doc = jot_read(m, (Text){(const char *)b->p + 20, long_}, &w);
    Text by;
    // This tool leaves its pictures beside a .glb on purpose, and knows where they are.
    if (!doc || doc->kind != JSON_OBJECT || (jot_word(jot_get(jot_get(doc, "asset"), "generator"), &by) && jot_starts(by, "relay-art"))) return NULL;
    static const char *const LISTS[] = {"buffers", "images"};
    bool any = false;
    for (int k = 0; k < 2; k++) { const Tree *l = jot_get(doc, LISTS[k]); for (size_t i = 0; l->kind == JSON_LIST && i < l->n; i++) any |= jot_get(l->p[i].is, "uri")->kind == JSON_TEXT; }
    *own = b->p + 20 + long_;
    *n = 0;
    if (b->n - 20 - long_ >= 8) {
        const uint8_t *p = *own;
        const size_t says = (size_t)p[0] | (size_t)p[1] << 8 | (size_t)p[2] << 16 | (size_t)p[3] << 24, there = b->n - 28 - long_;
        *own = p + 8;
        *n = says < there ? says : there;
    }
    return any ? doc : NULL;
}
static const char *whole_file(Mem *m, const char *path, Bytes *b);
const char *probe_whole(Mem *m, const char *path, Bytes *b) {
    const char *why = whole_file(m, path, b);
    if (!why) why = probe_plain(m, b, false);
    return why ? why : probe_gloss(m, b);
}
static const char *whole_file(Mem *m, const char *path, Bytes *b) {
    char is[PATH_MAX];
    const uint8_t *own = NULL;
    size_t many_own = 0;
    const bool other = brought_is(path);
    Tree *doc = other || probe_gltf(path) ? NULL : parted(m, b, &own, &many_own);
    if (!other && !probe_gltf(path) && !doc) return NULL;
    if (!realpath(path, is)) return "there is no such file";
    char *cut = strrchr(is, '/');
    if (!cut) return "it lies in no folder";
    *cut = 0;
    Bytes out;
    const char *why = other ? brought_glb(m, path, b->p, b->n, (ProbeFrom){is, beside}, &out) : doc ? packed(m, doc, own, many_own, (ProbeFrom){is, beside}, &out) : probe_pack(m, b->p, b->n, (ProbeFrom){is, beside}, &out);
    if (!why) *b = out;
    return why;
}
