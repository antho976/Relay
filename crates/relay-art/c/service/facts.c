#include "service/facts.h"
#include "file/glb.h"
#include <stdio.h>
#include <string.h>

typedef struct { uint64_t a, b; bool said; } PartKey;
LIST(PartKey, PartKeys);
static const char *name_of(Mem *m, const char *p, size_t n) { size_t cap = 0; char *o = mem_grow(m, NULL, &cap, n + 1, 1); copy(o, p, n); return o; }
static const Json *get(const Json *j, const char *key) { return j ? json_get(j, key) : NULL; }
static const Json *at(const Json *j, uint64_t i) { return j ? json_at(j, i) : NULL; }
static const char *text(Mem *m, const Json *j) { return j && j->kind == JSON_TEXT ? name_of(m, j->text, j->n) : ""; }
static bool whole(const Json *j, uint64_t *out) { return j && json_u64(j, out); }
static bool starts(Name n, const char *with) { size_t k = strlen(with); return n.n >= k && !memcmp(n.p, with, k); }

const char *service_facts(Mem *m, const void *file, size_t n, ShownFacts *out) {
    static const char *const SOLID[] = {"UCX_", "UBX_", "USP_", "UCP_"};
    enum { MOST_PARTS = 65534 };
    Glb g;
    Wrong w = {{0}};
    PartKeys keys = {0};
    *out = (ShownFacts){0};
    if (!glb_read(m, file, n, true, DECODE_PNG, &g, &w)) return name_of(m, w.why, strlen(w.why));
    if (!g.faces.n) return "the file has no triangles";
    const Json *meshes = get(&g.json, "meshes"), *mats = get(&g.json, "materials"), *said = get(get(get(&g.json, "asset"), "extras"), "parts");
    size_t start = 0;
    for (size_t i = 0; i < g.pieces.n; i++) {
        const GlbPiece *p = &g.pieces.p[i];
        bool solid = false;
        for (int k = 0; k < 4; k++) solid |= starts(p->name, SOLID[k]);
        size_t left = p->until - start;
        start = p->until;
        if (solid) continue;
        out->tris += left;
        const Json *prims = get(at(meshes, p->mesh), "primitives"), *surface = at(prims, p->surface), *runs = get(get(surface, "extras"), "parts");
        uint64_t mat = 0, of, count;
        bool has = whole(get(surface, "material"), &mat);
        const char *called = has ? text(m, get(at(mats, mat), "name")) : "";
        size_t many = runs && runs->kind == JSON_LIST ? runs->n : 0;
        for (size_t r = 0; r <= many; r++) {
            const Json *one = NULL;
            PartKey key = {p->mesh + 1, has ? mat + 1 : 0, false};
            if (r < many) {
                if (!whole(at(at(runs, r), 0), &of) || !whole(at(at(runs, r), 1), &count)) continue;
                left -= count < left ? count : left;
                one = at(said, of);
                if (one && one->kind == JSON_OBJECT) key = (PartKey){0, of, true}; else one = NULL;
            } else if (!left) break;
            size_t k = 0;
            while (k < keys.n && (keys.p[k].a != key.a || keys.p[k].b != key.b)) k++;
            if (k < keys.n) continue;
            PUSH(m, keys, key);
            if (out->parts.n >= MOST_PARTS) continue;
            const Json *name = get(one, "name");
            PUSH(m, out->parts, name && name->kind == JSON_TEXT ? text(m, name) : prims && prims->kind == JSON_LIST && prims->n > 1 && *called ? called : name_of(m, p->name.p, p->name.n));
        }
    }
    if (!out->tris) return "the file has nothing in it but collision";
    if (!g.rig.is) return NULL;
    for (size_t i = 0; i < g.rig.clips.n; i++) PUSH(m, out->clips, name_of(m, g.rig.clips.p[i].name.p, g.rig.clips.p[i].name.n));
    // The bones of the skins, each after the one it hangs on.
    const Json *nodes = get(&g.json, "nodes");
    for (size_t b = 0; b < g.rig.bones.n; b++) {
        bool is = false;
        for (size_t s = 0; s < g.rig.skins.n && !is; s++) for (size_t k = 0; k < g.rig.skins.p[s].n && !is; k++) is = g.rig.skins.p[s].joint[k] == b;
        const char *name = "";
        for (size_t i = 0; is && nodes && nodes->kind == JSON_LIST && i < nodes->n; i++) if (g.bone_of[i] == b) name = text(m, get(at(nodes, i), "name"));
        if (is) PUSH(m, out->bones, name);
    }
    return NULL;
}
