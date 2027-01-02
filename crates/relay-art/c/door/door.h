// One door for a maker's own code: arrays in, one job done to them, arrays back. relay_art.py (beside this) is the other side of it: it lays its arrays
// in the worktree as numpy's .npz, asks `door` over the daemon's socket, and reads the .npz that is answered. What a job does is done by the part whose
// work it is; here is only how arrays become what those take, and what became of each triangle and point.
//
//   {"op": "door", "root": .., "do": "bake", "of": ["low.npz", "high.npz"], "size": 2048} -> {"ok": true, "out": ".relay-art/door/x.npz", ..}
//
// The arrays of a mesh: v (n, 3) metres, Z up; f (m, 3); by corner uv (m, 3, 2), v up, and n (m, 3, 3), ways; by triangle mat (m), a number of the
// names `mats` of the ask has.
#pragma once
#include "mesh/bvh.h"
#include "mesh/mesh.h"
#include "model/npz.h"
#include "tree/tree.h"

typedef struct { const char *file; ImportArrays all; Mesh mesh; Bytes raw; } DoorIn;       // raw: the file; mesh: of triangles, with its layers "uv", "normal", "mat"
LIST(DoorIn, DoorIns);
LIST(const char *, DoorNames);
typedef struct {
    Mem *m;
    const Tree *req;
    const char *root;
    void *tool;                             // the MakeTool of the call
    unsigned threads;
    DoorIns in;
    ImportArrays out;
    Bytes glb;                              // what has pictures or a stuff of its own is answered as a file
    Tree *say;                              // the answer
    const char *fix;                        // what to do instead, where the part that refused says so
    bool (*go_on)(void *of); void *of;      // false: nobody waits any more
} Door;

/// A file of arrays read into `d->in`, and its mesh where it has one. Why not, with the array, the row and the number; NULL: well.
const char *door_read(Door *d, const char *file, const void *bytes, size_t n, bool mesh);
/// One of a file's arrays with `each` numbers a place (`deep` places a row); NULL with `*why` NULL: it is not there, or not such a one.
const ImportArray *door_array(Mem *m, const DoorIn *of, const char *name, size_t rows, size_t deep, size_t each, const char **why);
void door_give(Door *d, const char *name, const void *p, size_t rows, size_t deep, size_t each, char kind, size_t size);
/// A mesh as arrays: v, f, and those of its layers uv, n and mat that there are. It is cut into triangles.
void door_give_mesh(Door *d, const Mesh *of);
void door_note(Door *d, const char *key, const char *text);                     // one more line of a list of the answer
DoorNames door_names(Door *d, const char *key);                                 // a list of words of the ask
double door_real(const Door *d, const char *key, double usual);

Text door_module(void);                      // files.c: relay_art.py

/// Everything the call does but reading and writing files: `files` are those `names` names, which are what is told of. `glb`: what "write" makes.
const char *door_do(Door *d, const char *job, const DoorNames *names, const Bytes *files, Bytes *glb);

// ---- the jobs, each NULL or why not
const char *door_make(Door *d);             // make.c: `say`, a recipe's own words over the meshes m0, m1 ..: what comes of it
/// Lays edges of triangles eight times as long as high the other way, where they get wider by it and the skin goes no farther
/// than `off` by that (0: a small share of what is there is long). slim.c
void door_slim(Mesh *s, float off, unsigned threads);
typedef struct { uint32_t at[2], of; } DoorLine;       // an edge along a line that was drawn, and which line
LIST(DoorLine, DoorLines);
/// `of` with `tris` triangles, more of them where `keep`, a number a point or NULL, is higher; its points lie on its skin, not where one was. Edges along `lines`, or NULL, stay along
/// them and are answered in `kept`; there may be more triangles then. False: it has a picture or ways by corner, or does not go down that far. less.c
bool door_less(Mem *m, const Mesh *of, size_t tris, const Floats *keep, const DoorLines *lines, DoorLines *kept, unsigned threads, Mesh *out);
const char *door_fewer(Door *d);            // make.c
const char *door_unwrap(Door *d);           // lay.c
const char *door_tailored(Door *d);         // tailored.c: the flat pieces of cloth a form is cut from
const char *door_onto(Door *d);             // onto.c: reads a photograph's camera in `root`
const char *door_outlined(Door *d);         // outlined.c: no mesh, but what each pixel of a field's picture met
const char *door_sheet(Door *d);            // sheet.c: no mesh, but lines and how long ways are
const char *door_drawn(Door *d);            // drawn.c: reads photographs in `root`
const char *door_bake(Door *d);
const char *door_ways(Door *d);             // model.c
/// The way each corner faces, edges sharper than so many degrees left sharp; of a triangle without area its own way, or none. model.c
V3s door_ways_of(Mem *m, const Mesh *of, double sharp, unsigned threads);
const char *door_far(Door *d);              // far.c: sparser versions for far away
const char *door_collide(Door *d);
const char *door_bones(Door *d);            // bones.c
const char *door_hung(Door *d);             // hung.c: where on the first mesh the second hangs
/// Of each triangle the first of its loose piece. Those with an edge at one place are of one piece, however often the file has its points; two strips of fur
/// that only touch are two. hung.c
Ids door_loose(Mem *m, const Mesh *of);
V3 door_shares(const Tri3 *t, V3 p);        // how much of each corner of `t` there is at `p`, a place on it
const char *door_worn(Door *d);             // worn.c: what of the first mesh is seen under the second, in poses
const char *door_heap(Door *d);             // heap.c
const char *door_shown(Door *d);
const char *door_taut(Door *d);            // tight.c: drawn tight round the first mesh, and how that presses it in
const char *door_cords(Door *d);           // cords.c: lines drawn tight round the meshes that come after them in `of`
const char *door_grasp(Door *d);           // grasp.c: chains of joints, fingers or a tentacle, closed round the meshes
const char *door_broken(Door *d);           // breaks.c
LIST(Mesh, DoorMeshes);
const char *door_each(Door *d, const DoorIn *of, DoorMeshes *out);      // the meshes that lie one behind another in a file, as its `each` cuts them
const char *door_onebody(Door *d);          // onebody.c
const char *door_turned(Door *d);           // turned.c: parts led along their ways, and where they meet
const char *door_cracks(Door *d);           // cracks.c: how a layer on the mesh cracks as it shrinks
const char *door_coat(Door *d);             // coat.c
const char *door_swaths(Door *d);           // coat.c
const char *door_sunk(Door *d);             // sunk.c
const char *door_under(Door *d);            // under.c: what of a coat lies on the skin itself
struct GroomOver;
void door_sunken(Door *d, const Mesh *skin, const struct GroomOver *hair);     // sunk.c: says which lines of the skin these hairs hide
const char *door_groom(Door *d, Bytes *abc);           // coat.c: strands that door_coat answered, as the file an engine takes them from
/// A sheet over a skin put out until none of that comes through it; the way out at each of its points. coat.c
V3s door_above(Mem *m, Mesh *s, const Bvh *over, unsigned threads);
bool door_sparser(Mem *m, const Mesh *of, size_t tris, Mesh *out);         // model.c: a mesh with about so many triangles
const char *door_write(Door *d, Bytes *glb);           // write.c: a still thing
const char *door_parted(Door *d, Bytes *glb);          // the strips that stand for its hairs as a mesh of their own
const char *door_faded(Door *d, Bytes *glb);           // what is seen through as far as its picture says, and not cut out by it
const char *door_write_boned(Door *d, Bytes *glb);     // boned.c: one with bones, clips and shapes of its skin
/// The pictures handed in beside a mesh, as PNG files, by the number of their material among `mats`. pics.c
typedef enum { DOOR_COLOR, DOOR_NORMAL, DOOR_ORM, DOOR_GLOW, DOOR_CLEAR, DOOR_PICS } DoorPicIs;
typedef struct { bool any; uint32_t size; Bytes file[DOOR_PICS]; } DoorPic;
LIST(DoorPic, DoorPics);
const char *door_pics(Door *d, size_t mats, DoorPics *out);
/// One of the arrays of any file handed in; NULL: there is none of that name.
const ImportArray *door_any(const Door *d, const char *name);
const char *door_pixels(Door *d, const void *png, size_t n);
/// What `material(..)` lines of the ask say of its materials beyond their pictures, said by a recipe's own call: put into the .glb. write.c
const char *door_dressed(Door *d, const Bytes *bare, Bytes *out);
