// One walk that writes a thing as bytes or reads it back, so that the two cannot come apart: for what is larger than a few lists on the shelf
// (built/said.c a finished asset, fig/kept.c a whole figure). What is read may be anything: `ok` is false from the first thing on that cannot be so.
#pragma once
#include "paint/shelf.h"
#include "mesh/mesh.h"

typedef struct { Mem *m; Bytes *to; ShelfRead from; bool ok; } Io;      // `to` NULL: it is read
static inline void bytes_io(Io *o, void *p, size_t n) {
    if (o->to) bytes_put(o->m, o->to, p, n);
    else if (o->ok) o->ok = shelf_that(&o->from, p, n);
}
#define ONE_IO(o, x) bytes_io(o, &(x), sizeof(x))
/// Any list of plain numbers.
#define LIST_IO(o, list) do { if ((o)->to) SHELF_LIST((o)->m, (o)->to, list); else if ((o)->ok) (o)->ok = SHELF_NEXT((o)->m, &(o)->from, list); } while (0)
/// How many there are of what is walked one by one: each takes a byte at least, so no more than are left.
static inline size_t many_io(Io *o, size_t n) { uint64_t k = n; ONE_IO(o, k); if (!o->to && (!o->ok || k > o->from.n)) { o->ok = false; return 0; } return (size_t)k; }
static inline void flag_io(Io *o, bool *b) { uint8_t x = *b; ONE_IO(o, x); if (!o->to) { if (x > 1) o->ok = false; *b = x == 1; } }
static inline void size_io(Io *o, size_t *n) { uint64_t x = *n; ONE_IO(o, x); if (!o->to) *n = (size_t)x; }
static inline void word_io(Io *o, const char **w) {
    Bytes b = {0};
    uint8_t there = *w != NULL;
    ONE_IO(o, there);
    if (!o->to && there > 1) o->ok = false;
    if (!there || !o->ok) { if (!o->to) *w = NULL; return; }
    if (o->to) { if (*w) shelf_list(o->m, o->to, *w, strlen(*w) + 1, 1); return; }
    LIST_IO(o, b);
    if (!o->ok) return;
    if (!b.n || b.p[b.n - 1] || strlen((const char *)b.p) + 1 != b.n) { o->ok = false; return; }
    *w = (const char *)b.p;
}
static inline void mesh_io(Io *o, Mesh *m) {
    const bool writes = o->to != NULL;                                 // asked once: gcc's analyzer thinks it might change on the way
    LIST_IO(o, m->at);
    LIST_IO(o, m->from);
    LIST_IO(o, m->corners);
    size_t n = many_io(o, m->layers.n);
    if (writes) n = m->layers.n; else m->layers = (Layers){0};
    for (size_t i = 0; i < n && o->ok; i++) {
        Layer l = {0};
        if (writes) l = m->layers.p[i];
        word_io(o, &l.name);
        ONE_IO(o, l.by);
        ONE_IO(o, l.data.kind);
        if (!o->ok || !l.name) { o->ok = false; return; }
        switch (l.data.kind) {
            case OF_F32: LIST_IO(o, l.data.f32); break;
            case OF_V2: LIST_IO(o, l.data.v2); break;
            case OF_V3: LIST_IO(o, l.data.v3); break;
            case OF_RGBA8: LIST_IO(o, l.data.rgba); break;
            case OF_U32: LIST_IO(o, l.data.u32); break;
            default: o->ok = false; return;
        }
        if (!o->to && o->ok) PUSH(o->m, m->layers, l);
    }
    if (!o->to && o->ok && (mesh_wrong(m) || !mesh_as_named(m))) o->ok = false;
    // A point at no place is in none that was written (make/asset.c, nowhere): of one of them its size and its share of the triangles are no numbers.
    if (!o->to) for (size_t i = 0; o->ok && i < m->at.n; i++) for (int c = 0; c < 3; c++) if (!isfinite(m->at.p[i].c[c])) o->ok = false;
    // A part's or a slot's number says how much room its reader asks for: past a million no recipe goes, only a file that was spoilt (sixteen million took gigabytes).
    if (!o->to) for (size_t i = 0; o->ok && i < m->layers.n; i++) {
        const Layer *l = &m->layers.p[i];
        if (l->data.kind == OF_U32 && (!strcmp(l->name, "part") || !strcmp(l->name, "mat"))) for (size_t k = 0; k < l->data.u32.n; k++) if (l->data.u32.p[k] >> 20) { o->ok = false; break; }
    }
}
