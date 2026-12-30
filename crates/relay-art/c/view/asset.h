// The `view` call once it is known what is looked at: which picture is asked for, drawn and written, and what is said of it. The C of
// `op_view` and `textured` of src/service.rs. Finding the recipe, its effects and its names is c/ask's (`ask_view`).
#pragma once
#include "file/json.h"
#include "paint/shot.h"
#include "stuff/doc.h"
#include "view/view.h"

/// `mark`: folder_mark of the call, NULL for none, put behind the picture's name by whoever has a Mem. `show`: SHOT_KINDS when no picture of what texture() paints was asked for; `said`: whether an overlay was asked for at all.
typedef struct { bool said, sheeted, turned; uint32_t show; ViewOverlay overlay; ViewOf views; uint32_t size; ShotEye eye; bool inline_; const char *mark; } ViewAsk;
/// NULL, or why it is refused.
const char *view_ask(const Json *req, ViewAsk *out);
/// A tile laid twice each way, so its seams show if it has any.
Doc *view_tile(Mem *m, const char *root, unsigned threads, const ViewAsk *a, const char *name, double metres, const Maps *maps);
/// `f`: the finished model, as whoever makes it has it; `tris` as its report has them.
Doc *view_model(Mem *m, const char *root, unsigned threads, const ViewAsk *a, const char *name, const ShotOf *f, uint64_t tris);
