// Modelling by faces, edges and points, as by hand in Blender: some of them are chosen by a rule, a place or a name, and only those are drawn
// out, set in, rounded, cut, bridged .. What a step makes has the step's name, so that the next can choose it. No Rust had this.
//
//   EditMesh e; Why why = edit_open(&mem, &mesh, &e);                   // any mesh: triangles that lie flat are faces of as many sides as they had
//   why = edit_step(&mem, &e, &step);                                   // one after another; NULL is well
//   Mesh m = edit_closed(&mem, &e);
//
// A step that cannot be done says why and leaves the mesh as it was, or half done: it is not to be used after it.
#pragma once
#include "solid/solid.h"

LIST(const char *, EditWords);

/// What is chosen. `of`: names steps gave, and words: "top", "sharp", "open", "all" .. together; the rest narrows it down, in this order.
typedef struct {
    EditWords of, but;                      // but: without these
    Ids ids;                                // or by number, as edit_list has them
    bool boxed;                             // wholly in the box `lo` to `hi`
    D3 lo, hi;
    bool faces; D3 facing; double lean;     // looks no more than `lean` degrees off `facing`
    bool runs; D3 along;                    // an edge that runs that way, or back, within 30 degrees
    D3s near;                               // of those the nearest to each of these
    bool loop, ring;                        // edges: on through each point where four meet, or by the only other sharp one; across each face of four sides
    uint32_t grow;                          // so many rounds of neighbours more
} EditChoice;

typedef enum {
    EDIT_PICK, EDIT_EXTRUDE, EDIT_INSET, EDIT_BEVEL, EDIT_LOOP, EDIT_CUT, EDIT_BRIDGE, EDIT_SLIDE, EDIT_MOVE, EDIT_FLATTEN, EDIT_ROUND, EDIT_WARP, EDIT_DISSOLVE,
    EDIT_DELETE, EDIT_KEEP, EDIT_FILL, EDIT_MERGE, EDIT_WELD, EDIT_CREASE, EDIT_SMOOTH, EDIT_SPLIT, EDIT_MIRROR, EDIT_ARRAY, EDIT_ADD, EDIT_INSIDE, EDIT_MARK, EDIT_KINDS
} EditIs;
extern const char *const EDIT_NAMES[EDIT_KINDS];        // what a recipe calls each

typedef struct EditMesh EditMesh;
/// One step. What a kind does not name it does not look at.
typedef struct {
    EditIs is;
    uint32_t line;                          // of the recipe, for a mistake; 0: none
    EditChoice what, to;                    // to: BRIDGE's other end
    const char *name;                       // of what it makes; NULL: only "last"
    double by;                              // EXTRUDE how far, INSET, BEVEL how wide, SLIDE, MOVE along the normals, CREASE 0 to 1, WELD how near, WARP how much
    double deep;                            // INSET: then so far in, with walls
    double size, turn;                      // EXTRUDE: how large its end is, and turned by how many degrees; ROUND: its radius, 0 as large as it was
    double round;                           // BRIDGE: how far it bows, 0 straight, 1 as a bent pipe
    double soft;                            // MOVE: what is so near goes along, less and less
    D3s path;                               // EXTRUDE: through these places
    bool has_way, has_about;
    D3 way, about;                          // EXTRUDE, CUT, SLIDE, FLATTEN; MOVE, about what it is turned and sized
    Xf xf;                                  // MOVE, and what is added on for each copy of ARRAY
    Reals at;                               // LOOP: where along the edge, 0 to 1; CUT: where along `way`
    uint32_t n, axis;                       // steps, pieces, copies; WARP, MIRROR
    int32_t twist;                          // BRIDGE: so many points round
    bool each;                              // EXTRUDE, INSET, MOVE: each face by itself
    bool above;                             // MIRROR: the side that stays
    WarpHow warp;
    bool has_from, has_to;
    double from, until;
    const EditMesh *with;                   // ADD
} EditStep;

/// A face: its points `from` on in `c`. `label`: which names it has. `wear`, `inner`: as a solid's faces have them.
typedef struct { uint32_t from, n, label; float wear, inner; } EditFace;
LIST(EditFace, EditFaces);
/// An edge something was said of, a < b.
typedef struct { uint32_t a, b, label; float crease; } EditMark;
LIST(EditMark, EditMarks);
typedef struct { const char *name; Floats v; } EditLayer;
LIST(EditLayer, EditLayers);
LIST(Ids, EditSets);
struct EditMesh {
    D3s at;
    Ids label;                              // of each point
    EditFaces f;
    Ids c;
    EditMarks e;
    EditWords names;
    EditSets sets;                          // what a label stands for: places in `names`; the first is none
    EditLayers layers;                      // marks of points that came along
    Ids shown;                              // places in `names`: a mark for paint each: layers "mark:rim" by point and, of faces, "face:rim"
};

Why edit_open(Mem *mem, const Mesh *m, EditMesh *out);
Why edit_step(Mem *mem, EditMesh *e, const EditStep *step);
Mesh edit_closed(Mem *mem, const EditMesh *e);
EditMesh edit_copy(Mem *mem, const EditMesh *e);

/// What a choice comes to, for whoever wrote the recipe: each face, edge or point of it.
typedef struct { uint32_t id; D3 at, way; double size; uint32_t n; } EditSeen;     // way: a face's, a point's normal, an edge's run; size: area or length; n: sides
LIST(EditSeen, EditSeens);
/// `kind` is 0 for faces, 1 edges, 2 points.
Why edit_list(Mem *mem, const EditMesh *e, const EditChoice *what, uint32_t *kind, EditSeens *out);
/// The middle of what is chosen, z out of it, y as far up as it goes; `each`: of every piece that hangs together.
LIST(Xf, EditXfs);
Why edit_places(Mem *mem, const EditMesh *e, const EditChoice *what, bool each, EditXfs *out);
