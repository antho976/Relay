// What no other program takes in a figure's file. By itself, for rig.h's names and in.h's do not go together.
#include "rig/rig.h"
#include "fig/ask.h"
void make_sound(Mem *m, FigAll *of);                             // make/figure.h
void make_sound_mesh(Mem *m, Mesh *of);

/// The way a corner's own face looks; up where that has no area.
static V3 way_of(const Mesh *of, size_t t) {
    const V3 n = face_way(of, t);
    const float l = len(n);
    return l > 0.f && isfinite(l) ? v3(n.c[0] / l, n.c[1] / l, n.c[2] / l) : v3(0.f, 0.f, 1.f);
}
/// A normal that points nowhere and a UV that is no number are errors of a glTF file, and what makes tangents of such a UV makes them of all it touches: that
/// corner takes its face's own way, and 0. Where one comes from is to be mended there; none is to reach a file.
void make_sound_mesh(Mem *m, Mesh *of) {
    static const char *const NAME[3] = {"normal", "uv", "uv2"};
    const size_t corners = of->corners.n;
    if (faces_of(of) * 3 != corners) return;
    for (int k = 0; k < 3; k++) {
        const Layer *l = mesh_layer(of, NAME[k]);
        if (!l || l->by != BY_CORNER || l->data.kind != (k ? OF_V2 : OF_V3)) continue;
        Data d = {.kind = l->data.kind};
        bool own = false;
        for (size_t c = 0; c < corners; c++) {
            const V3 n = k ? v3(0.f, 0.f, 0.f) : AT(l->data.v3, c);
            const V2 at = k ? AT(l->data.v2, c) : (V2){{0.f, 0.f}};
            const float long_ = dot(n, n);
            if (k ? isfinite(at.c[0]) && isfinite(at.c[1]) : long_ > .25f && long_ < 4.f) continue;
            if (!own) {                                         // the list may be another figure's too
                if (k) { SIZED(m, d.v2, corners); memcpy(d.v2.p, l->data.v2.p, corners * sizeof *d.v2.p); }
                else { SIZED(m, d.v3, corners); memcpy(d.v3.p, l->data.v3.p, corners * sizeof *d.v3.p); }
                own = true;
            }
            if (k) AT(d.v2, c) = (V2){{isfinite(at.c[0]) ? at.c[0] : 0.f, isfinite(at.c[1]) ? at.c[1] : 0.f}}; else AT(d.v3, c) = way_of(of, c / 3);
        }
        if (!own) continue;
        Layers mine = {0};
        for (size_t i = 0; i < of->layers.n; i++) PUSH(m, mine, of->layers.p[i]);
        of->layers = mine;
        if (!mesh_set(m, of, NAME[k], BY_CORNER, &d)) give_up("a layer of another length");
    }
}
void make_sound(Mem *m, FigAll *of) {
    make_sound_mesh(m, &of->is->mesh);
    for (size_t i = 0; i < of->many; i++) make_sound_mesh(m, &of->lods[i].mesh);
}
