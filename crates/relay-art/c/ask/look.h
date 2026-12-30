// What things are made of, as whoever draws them has it: a file's materials with their pictures, a good guess where there is only a name,
// and what an ask says of one laid over it. The C of `of_look`, `by_name` and `Picture::read` of src/render/material.rs, and of
// `MatAsk::onto` of ask.rs.
//
// Handed in: where the pictures of an ask come from (LookFrom).
#pragma once
#include "ask/ask.h"
#include "render/material.h"

/// A picture on a surface, whatever file it is in. False: what is wrong with it, as `Picture::read` says it.
bool look_picture(Mem *m, const void *file, size_t n, Picture *out, const char **why);
/// The same as a material holds it: tight where that saves enough (render/material.h).
bool look_held(Mem *m, const void *file, size_t n, unsigned threads, Picture *out, const char **why);

typedef struct { const uint8_t *p; size_t n; } LookImage;
LIST(LookImage, LookImages);
/// Of a material of a file: which are a guess, for they are a name and nothing more, is told beside it. `ao`: its picture of what lies in the shade of
/// itself, in the red, which the light here does not go by; in a file that no other picture lies in it is `ao_file`, not read. `both`: seen from both sides.
typedef struct { Material mat; bool guessed, both; MatLaid ao; LookImage ao_file; } LookMat;
LIST(LookMat, LookMats);
LookMat look_by_name(Mem *m, const char *name);
bool look_knows(Mem *m, const char *name);                          // whether any stuff or colour is in it: what is of none is drawn plain
bool look_named(const char *word, V3 *out);              // a colour by its word, in linear light
void look_hex(V3 c, char out[8]);                        // a colour of light as one writes it

/// Materials and pictures as the file has them. `materials` and `textures`: lists of its JSON, or null.
typedef struct { const Json *materials, *textures; LookImages images; } Look;
typedef struct { uint8_t key[32]; const Picture *is; } LookSeen;
typedef struct { Mem *m; void *shelf; uint64_t coats[4]; unsigned threads; struct LookSeens { LookSeen *p; size_t n, cap; } *seen; } LookKit;        // `shelf`: a GrainShelf; `coats`: fx_tiles; `seen`: the pictures unpacked so far
void look_kit(LookKit *k, Mem *m, void *shelf, unsigned threads);
/// Its materials by the names there are; what could not be read is a note.
LookMats look_of(const LookKit *k, const Look *look, const char *const *names, size_t n, Notes *notes);
/// The normal pictures of a .glb's materials, in its order, turned over where the file's own tangents lie against its UVs, as an engine reads them
/// (frame.c). Of another kind of file they stay as they are.
LIST(MatLaid *, LookReliefs);
void look_by_tangents(Mem *m, const void *file, size_t n, LookReliefs mats);

/// A tile of the recipe: its colour, normal, roughness and light, each null where there is none; its side in metres; the fine tiles over it, going over it once.
typedef struct { const Picture *maps[4]; float metres; GrainAt grain; } LookTile;
typedef struct {
    void *of;
    bool (*picture)(void *of, const char *path, const Picture **out, const char **why);        // one of the worktree
    bool (*tile)(void *of, const char *name, LookTile *out, const char **why);
} LookFrom;
/// The fine tiles over a picture, from the picture that says which lies where; `metres`: how far that goes. False: it is no such picture.
/// How a file lays its fine tiles, past what a recipe's says (stuff/grain.h, GrainLaid), and its own tiles as PNGs, so many metres large.
typedef struct { bool second, rests; const void *png[2]; size_t n[2]; float size[2][2]; } LookOwn;
bool look_grain_own(const LookKit *k, const void *png, size_t n, float metres, float strength, const LookOwn *mine, GrainAt *out);
bool look_grain(const LookKit *k, const void *png, size_t n, float metres, float strength, GrainAt *out);
/// What an ask says of a material, laid over what it is. False: a picture that could not be had.
bool look_onto(Mem *m, const MatAsk *ask, const LookMat *was, const LookFrom *from, LookMat *out, const char **why);

// ---- for the files of c/ask
const char *ask_say(Mem *m, const char *how, ...) __attribute__((format(printf, 2, 3)));
/// jpeg.c: a JPEG as the crate zune-jpeg gives it.
bool look_jpeg(Mem *m, const uint8_t *p, size_t n, Picture *out, const char **why);
