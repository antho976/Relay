// What an export for Godot has beside its models, so that nothing there is left to set by hand: src/godot.rs, whose head says why it is done so.
// A .tres for each material, a .import for each file, and the script that puts them on, told by the .glb's own `extras`. What a person changed
// there is known by its hash in the manifest and left as it is. A figure's body (sockets, a ragdoll, clips) is body.h's.
#pragma once
#include "make/in.h"
#include "godot/body.h"
#include "tree/tree.h"

typedef struct { const char *name; Bytes b; } GodotFile;
LIST(GodotFile, GodotFiles);
typedef struct GodotKit GodotKit;
/// `dir`: the folder it is all for, whose manifest says what was put there before. `recipe`: which one this is.
GodotKit *godot_kit(Mem *m, const char *dir, const char *recipe);
/// A repeating picture as a material of its own, for walls and floors and for every slot of that name. A sheet of marks (`over`) is drawn over what it
/// lies on, the `nth` of a recipe over those before it.
void godot_tile(GodotKit *k, const char *name, const Maps *maps, double metres, size_t nth);
/// A slot whose material is made elsewhere (outdoors.h), as text; and any other file that belongs to the export.
void godot_laid(GodotKit *k, const char *slot, const char *text);
void godot_beside(GodotKit *k, const char *name, const void *p, size_t n);
#define GODOT_COPIES "relay_art_copies.gd"
/// Where a thing stands, metres and degrees of a recipe, as a Transform3D in Godot's words.
const char *godot_stands(Mem *m, D3 at, D3 rot, double size);
/// `far`: its sparser versions by the names of their files. `whole`: of a broken piece, the whole, whose pictures it wears. `body`: of a
/// figure, what is on its bones; NULL for what stands still. `front`: what its pictures' files are called by before the rest, T_SK_Pistol_BC for SK_, where
/// another model's are T_Pistol_BC already; NULL for nothing. `stands`: what far/said.h tells of it, where
/// it stands for others far away; or NULL.
typedef struct { const char *name; const Bytes *glb; GodotFiles far; const Maps *maps; const char *whole; const GodotBody *body; const char *front; const Tree *stands; } GodotModel;
/// Its files as Godot takes them, after those in `out`, and what its slots wear.
Tree *godot_model(GodotKit *k, const GodotModel *of, GodotFiles *out);
void godot_picture(GodotKit *k, const char *file);              // how it is imported, where nobody said so yet
/// What is to be written, with what a person changed left out, what is to go, and the manifest's list of it. `whole`: all the recipe makes is in
/// this export, so what it made before and not now goes, unless it was changed.
Tree *godot_done(GodotKit *k, bool whole, GodotFiles *write, Words *gone);
Words godot_kept(const GodotKit *k);
Words godot_notes(const GodotKit *k);
/// The Godot project a folder is in, from `root` down; NULL.
const char *godot_project(Mem *m, const char *root, const char *dir);
