// A .gltf and what lies beside it, its numbers and its pictures, as the one .glb that all else here reads, and that said in the one way all readers here
// know. But for probe_gloss it leans on JSON alone (c/tree), so that whoever reads files may ask it.
#pragma once
#include "file/bytes.h"
#include "tree/tree.h"

/// `read`: a file beside it by its name; NULL or why not.
typedef struct { void *of; const char *(*read)(void *of, Mem *m, const char *name, Bytes *out); } ProbeFrom;
const char *probe_pack(Mem *m, const uint8_t *gltf, size_t n, ProbeFrom from, Bytes *out);
/// A .glb said plainly, so that each reader here knows all of it: without packing (meshopt), numbers that are changes to others (sparse), whole numbers for places,
/// ways and UVs, strips, copies (EXT_mesh_gpu_instancing), nodes outside its scene or hidden, nodes whose matrix leans, shapes that are on from the start, and a
/// second set of UVs. One that has none of these, and any this tool wrote, stays as it is. NULL or why it cannot be read: Draco, and
/// pictures nobody here reads (DDS, AVIF), unless it is wanted `bare`.
const char *probe_plain(Mem *m, Bytes *b, bool bare);
/// What is added to a list of a file goes last in it: a number past its end, which named nothing, would name that, and triangles be read as places. Each
/// such number is made one that no list is as long as, before anything is added; the file is none the other for it, and who refuses it still does.
void probe_astray(Mem *m, Tree *doc);
/// Materials of the older kind (KHR_materials_pbrSpecularGlossiness), which nothing here reads, as colour, roughness and metal, their pictures painted anew. It
/// leans on what reads pictures (c/ask).
const char *probe_gloss(Mem *m, Bytes *b);
/// What was read of `path`, one file where that is a .gltf or a .glb with files beside it, and then both of the above; what is no model stays as it is. NULL or why not.
const char *probe_whole(Mem *m, const char *path, Bytes *b);
/// A .glb of its JSON and its numbers.
const char *probe_bound(Mem *m, const Tree *doc, const Bytes *bin, Bytes *out);
bool probe_gltf(const char *path);               // a name that ends so
bool probe_file(const char *path);               // that of any model that is read: .glb .gltf .fbx .obj .ply .stl
