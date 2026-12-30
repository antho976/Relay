// A mesh for whoever goes on with it in another program: faces of four as faces of four. A game's file knows triangles alone, so finished() in mesh.c lays a
// face's two side by side, both from the same corner, and nothing else so; here that is read back, and the mesh written as an .obj, which all of them read.
#include <stdarg.h>
#include <stdio.h>
#include "file/bytes.h"
#include "model/model.h"
#include "retopo/in.h"

/// Rows of `each` numbers: the first row that is the same as each, and those that are first in their order.
typedef struct { Ids of, first; } Named_;
static Named_ named(Mem *mem, const float *p, size_t each, size_t n) {
    Named_ o = {0};
    size_t room = 16;
    while (room < n * 2) room *= 2;
    Ids at = {0};
    SIZED(mem, at, room);
    FILL(at, NONE);
    SIZED(mem, o.of, n);
    for (size_t i = 0; i < n; i++) {
        uint32_t h = 0;
        for (size_t k = 0; k < each; k++) h = mixed(h * 31u + bits(p[i * each + k] + 0.f));
        size_t s = h & (room - 1);
        for (;; s = (s + 1) & (room - 1)) {
            if (AT(at, s) == NONE) { AT(at, s) = (uint32_t)o.first.n; PUSH(mem, o.first, (uint32_t)i); break; }
            const float *q = p + (size_t)AT(o.first, AT(at, s)) * each;
            bool same = true;
            for (size_t k = 0; k < each; k++) same &= bits(q[k] + 0.f) == bits(p[i * each + k] + 0.f);
            if (same) break;
        }
        AT(o.of, i) = AT(at, s);
    }
    return o;
}
bool retopo_pair(const uint32_t a[3], const uint32_t b[3]) { return a[0] == b[0] && a[2] == b[1] && a[1] != b[2]; }

static void say(Mem *mem, Bytes *b, const char *how, ...) __attribute__((format(printf, 3, 4)));
static void say(Mem *mem, Bytes *b, const char *how, ...) {
    char line[320];
    va_list v;
    va_start(v, how);
    const int n = vsnprintf(line, sizeof line, how, v);
    va_end(v);
    bytes_put(mem, b, line, n < 0 ? 0 : (size_t)n < sizeof line ? (size_t)n : sizeof line - 1);
}
/// A name as an .obj can say it: no spaces.
static const char *plain(char to[128], const char *p, size_t n) {
    size_t k = 0;
    for (; k < n && k < 127; k++) { const char c = p[k]; to[k] = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.' ? c : '_'; }
    to[k] = 0;
    return k ? to : "none";
}
Bytes retopo_obj(Mem *mem, const Mesh *m, const Names *mats, Named name, size_t *fours, size_t *threes) {
    Mem own;
    mem_open(&own);
    Bytes b = {0};
    const size_t faces = faces_of(m), n = faces * 3;
    const Layer *uv = mesh_layer(m, "uv"), *way = mesh_layer(m, "normal"), *mat = mesh_layer(m, "mat");
    if (uv && (uv->by != BY_CORNER || uv->data.kind != OF_V2 || uv->data.v2.n < n)) uv = NULL;
    if (way && (way->by != BY_CORNER || way->data.kind != OF_V3 || way->data.v3.n < n)) way = NULL;
    if (mat && (mat->by != BY_FACE || mat->data.kind != OF_U32 || mat->data.u32.n < faces)) mat = NULL;
    const Named_ p = named(&own, m->at.p->c, 3, m->at.n);
    Named_ t = {0}, w = {0};
    if (uv) t = named(&own, uv->data.v2.p->c, 2, n);
    if (way) w = named(&own, way->data.v3.p->c, 3, n);
    char word[128];
    say(mem, &b, "# relay-art: metres, Y up\no %s\n", plain(word, name.p, name.n));
    // Z up here, Y up in the file, as other programs expect of one.
    for (size_t i = 0; i < p.first.n; i++) { const V3 q = AT(m->at, AT(p.first, i)); say(mem, &b, "v %.7g %.7g %.7g\n", (double)q.c[0], (double)q.c[2], (double)-q.c[1]); }
    for (size_t i = 0; i < t.first.n; i++) { const V2 q = AT(uv->data.v2, AT(t.first, i)); say(mem, &b, "vt %.7g %.7g\n", (double)q.c[0], (double)q.c[1]); }
    for (size_t i = 0; i < w.first.n; i++) { const V3 q = AT(way->data.v3, AT(w.first, i)); say(mem, &b, "vn %.5g %.5g %.5g\n", (double)q.c[0], (double)q.c[2], (double)-q.c[1]); }
    uint32_t last = NONE;
    *fours = *threes = 0;
    for (size_t f = 0; f < faces; f++) {
        const uint32_t *c = m->corners.p + f * 3, stuff = mat ? AT(mat->data.u32, f) : NONE;
        const uint32_t a[3] = {AT(p.of, c[0]), AT(p.of, c[1]), AT(p.of, c[2])};
        bool four = false;
        if (f + 1 < faces && (!mat || AT(mat->data.u32, f + 1) == stuff)) {
            const uint32_t d[3] = {AT(p.of, c[3]), AT(p.of, c[4]), AT(p.of, c[5])};
            four = retopo_pair(a, d) && dot(face_way(m, f), face_way(m, f + 1)) > 0.f;
            // Parted across its middle in the picture it stays two.
            if (uv) four = four && AT(t.of, f * 3) == AT(t.of, f * 3 + 3) && AT(t.of, f * 3 + 2) == AT(t.of, f * 3 + 4);
        }
        if (mat && stuff != last) { say(mem, &b, "usemtl %s\n", mats && stuff < mats->n ? plain(word, AT(*mats, stuff).p, AT(*mats, stuff).n) : "none"); last = stuff; }
        const size_t at[4] = {f * 3, f * 3 + 1, f * 3 + 2, f * 3 + 5};
        say(mem, &b, "f");
        for (int k = 0; k < (four ? 4 : 3); k++) {
            say(mem, &b, " %u", AT(p.of, AT(m->corners, at[k])) + 1);
            if (uv && way) say(mem, &b, "/%u/%u", AT(t.of, at[k]) + 1, AT(w.of, at[k]) + 1);
            else if (uv) say(mem, &b, "/%u", AT(t.of, at[k]) + 1);
            else if (way) say(mem, &b, "//%u", AT(w.of, at[k]) + 1);
        }
        say(mem, &b, "\n");
        if (four) { f++; ++*fours; } else ++*threes;
    }
    mem_close(&own);
    return b;
}
const char *retopo_glb_obj(Mem *mem, const void *glb, size_t n, const char *name, Bytes *out, size_t *fours, size_t *threes) {
    Imported o = {0};
    const Why why = import_glb(mem, glb, n, (Named){name, strlen(name)}, &o);
    if (why) return why;
    const Mesh m = mesh_triangulate(mem, &o.mesh);
    if (!faces_of(&m)) return "no faces are in it";
    *out = retopo_obj(mem, &m, &o.mats, o.name, fours, threes);
    return NULL;
}
