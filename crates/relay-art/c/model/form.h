// The steps of a solid, each on meshes: what work.c calls.
#pragma once
#include "model/in.h"
#include "mesh/bvh.h"

Mesh form_joined(Mem *mem, const Mesh *of, size_t n);
void form_box(Flats f, D2 *lo, D2 *hi);
Why form_scatter(Mem *mem, const Scatter *s, const Mesh *of, size_t n, const Mesh *on, const Makers *by, Mesh *out);
Why form_studs(Mem *mem, const Studs *s, const Mesh *of, const Mesh *on, const Flatwork *flat, unsigned threads, Mesh *out);
Why form_lattice(Mem *mem, const Lattice *s, const Mesh *m, unsigned threads, Mesh *out);
Why form_follow(Mem *mem, const Follow *s, const Mesh *m, unsigned threads, Mesh *out);
Why form_wrap(Mem *mem, const Wrap *s, const Mesh *m, const Mesh *on, unsigned threads, Mesh *out);
Why form_panel(Mem *mem, const SetIn *s, const Mesh *m, const Flatwork *flat, const Makers *by, Mesh *out);
Why form_grooves(Mem *mem, const Grooves *s, const Mesh *m, const Flatwork *flat, const Makers *by, Mesh *out);
Why form_greeble(Mem *mem, const Greeble *s, const Mesh *on, const Flatwork *flat, const Makers *by, Mesh *out);
Why form_fuse(Mem *mem, const Fuse *s, const Mesh *of, size_t n, unsigned threads, Mesh *out);
Why form_edges(Mem *mem, const FormEdges *how, const Mesh *m, unsigned threads, Mesh *out);
Why form_press(Mem *mem, const Press *s, const Mesh *m, const Mesh *seat, unsigned threads, Mesh *out);
Why form_hollow(Mem *mem, const FormHollow *s, const Mesh *m, unsigned threads, Mesh *out);
Why form_lean(Mem *mem, const FormLean *s, const Mesh *m, unsigned threads, Mesh *out);
