#pragma once
#include "mesh/mesh.h"

// ---- layers, short
static inline void set_f32(Mem *mem, Mesh *m, const char *name, By by, Floats v) { Data d = {.kind = OF_F32, .f32 = v}; if (!mesh_set(mem, m, name, by, &d)) give_up("a layer that does not fit its mesh"); }
static inline void set_v2(Mem *mem, Mesh *m, const char *name, By by, V2s v) { Data d = {.kind = OF_V2, .v2 = v}; if (!mesh_set(mem, m, name, by, &d)) give_up("a layer that does not fit its mesh"); }
static inline void set_v3(Mem *mem, Mesh *m, const char *name, By by, V3s v) { Data d = {.kind = OF_V3, .v3 = v}; if (!mesh_set(mem, m, name, by, &d)) give_up("a layer that does not fit its mesh"); }
static inline void set_u32(Mem *mem, Mesh *m, const char *name, By by, Ids v) { Data d = {.kind = OF_U32, .u32 = v}; if (!mesh_set(mem, m, name, by, &d)) give_up("a layer that does not fit its mesh"); }
/// A layer's values if it is there and of that kind, whatever it is by (as the Rust's `f32s` and its like); else NULL.
static inline Floats *f32s(const Mesh *m, const char *name) { Layer *l = mesh_layer(m, name); return l && l->data.kind == OF_F32 ? &l->data.f32 : NULL; }
static inline V2s *v2s(const Mesh *m, const char *name) { Layer *l = mesh_layer(m, name); return l && l->data.kind == OF_V2 ? &l->data.v2 : NULL; }
static inline V3s *v3s(const Mesh *m, const char *name) { Layer *l = mesh_layer(m, name); return l && l->data.kind == OF_V3 ? &l->data.v3 : NULL; }
static inline Ids *u32s(const Mesh *m, const char *name) { Layer *l = mesh_layer(m, name); return l && l->data.kind == OF_U32 ? &l->data.u32 : NULL; }
