// Pictures for agents of what was made, drawn on the processor: one sheet of four views (front, side, top and three-quarter) at one scale,
// coloured by material, wear, dirt or part, with what each view measures beside it as numbers. The C of src/view.rs, with what it takes of
// src/gltf.rs (`write_preview`) and of crates/relay-solid (draw.rs, shadow.rs, mesh.rs: a mesh that stands still and has no picture on it).
#pragma once
#include "file/bytes.h"
#include "mesh/mesh.h"
#include "stuff/doc.h"

typedef enum { VIEW_MATERIALS, VIEW_WEAR, VIEW_DIRT, VIEW_PARTS, VIEW_OVERLAYS } ViewOverlay;
extern const char *const view_overlays[VIEW_OVERLAYS];
/// VIEW_SHEET: front, side, top and three-quarter, two by two. VIEW_SOLID: three-quarter, in depth.
typedef enum { VIEW_SHEET, VIEW_FRONT, VIEW_SIDE, VIEW_TOP, VIEW_SOLID, VIEW_VIEWS } ViewOf;
extern const char *const view_views[VIEW_VIEWS];
/// What a view shows across and up, in metres, where `flat`; `area`: left, top, width and height in the picture.
typedef struct { const char *view; bool flat; float across, up; uint32_t area[4]; } ViewPane;
LIST(ViewPane, ViewPanes);
typedef struct { uint32_t wide, high; Bytes rgba; ViewPanes panes; } ViewSheet;

/// `mesh`: of triangles, with the layers a finished model has (normal, color, mat, part). `turn`, `tilt`: of the three-quarter view, in
/// degrees; 35 and 25 are usual. `size` is held to 64 to 4096. False: it has no triangles, or more corners than are drawn.
bool view_picture(Mem *m, const Mesh *mesh, const char *const *mats, size_t many, ViewOverlay overlay, ViewOf views, uint32_t size, float turn, float tilt, unsigned threads, ViewSheet *out);
/// Two versions side by side, what differs marked on the right one; gives the share of what is drawn that differs.
float view_compare(Mem *m, const ViewSheet *a, const ViewSheet *b, ViewSheet *out);
Bytes view_png(Mem *m, const ViewSheet *s, unsigned threads);
/// A PNG scaled down until neither side is over `side`; false when it fits already, or is none that is read.
bool view_fit(Mem *m, const void *png, size_t n, uint32_t side, unsigned threads, Bytes *out, uint32_t size[2]);
uint32_t view_tokens(uint32_t wide, uint32_t high);
Doc *view_base64(Mem *m, const Bytes *b);          // as an answer has a picture in its words
