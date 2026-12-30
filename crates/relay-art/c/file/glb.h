// Binary glTF 2.0 files (.glb): written for Unreal as relay-art's exports are, the same bytes; and read as a model that stands at
// rest, with its bones and clips, as relay-solid reads them for its pictures.
#pragma once
#include "file/json.h"

// ---- written

/// Triangles as they are made here: Z up, metres. Lists that are not there are null. `n` corners, three a face.
typedef struct {
    const float (*at)[3];            // `many` places
    const uint32_t *corner;          // which place each corner is at
    size_t many, n;
    const float (*normal)[3], (*uv)[2], (*uv2)[2], (*tangent)[3], *tangent_w;   // one for each corner; tangents only with their w
    const uint8_t (*color)[4];
    const uint32_t *mat, *part;      // one for each face
} GlbMesh;

typedef enum { MAP_COLOR, MAP_NORMAL, MAP_ORM, MAP_GLOW, MAP_GRAIN, MAP_CLEAR, MAP_KINDS } MapKind;
/// The pictures one material is painted with, as PNG files; `p` null for one there is not.
typedef struct {
    const char *material;
    bool within, over;               // they go in the .glb: if not, it names the material alone; over: a sheet of marks, which melts into what is under it
    bool marked;                     // the colours of its points are marks for a material that moves them: they stay beside the pictures
    struct { const uint8_t *p; size_t n; } file[MAP_KINDS];
    bool grained;
    float metres, strength;          // of its grain
} GlbMaps;

/// A place on it with a name, where a game puts something: an empty node, SOCKET_<name>. `turn`: a quaternion, x y z w.
typedef struct { const char *name; float at[3], turn[4]; } GlbSocket;
typedef enum { GLB_GAME, GLB_MATERIALS, GLB_WEAR, GLB_DIRT, GLB_PARTS } GlbLook;   // all but the first: for a picture
typedef struct {
    const char *name;
    GlbMesh mesh;
    const char *const *mats;         // names, UTF-8
    size_t n_mats;
    const GlbMesh *collision;        // `at` and `corner` of them alone
    size_t n_collision;
    const GlbMaps *maps;
    size_t n_maps;
    const GlbSocket *sockets;
    size_t n_sockets;
} GlbAsk;
bool glb_write(Mem *m, const GlbAsk *ask, GlbLook look, Bytes *out, Wrong *w);

// ---- read

typedef struct { float v[3]; } V3;
typedef struct { V3 x, y, z, by; } Place3;      // three columns, and moved by
typedef struct { int16_t v[3]; } Way;           // a direction, 32767 long
typedef struct { uint8_t v[4]; } Rgba;
typedef struct { float v[2]; } Uv;
typedef struct { uint32_t v[3]; } Face3;
LIST(V3, V3s);
LIST(Way, Ways);
LIST(Rgba, Rgbas);
LIST(Uv, Uvs);
LIST(Face3, Faces);
LIST(Place3, Places);
LIST(float, Floats);

typedef struct { const char *p; size_t n; } Name;
enum { NONE16 = 65536 };
/// One surface of a mesh of the file: its triangles end before `until`, its first corner is `from`.
typedef struct { Name name; bool open; uint32_t texture; size_t until, mesh, surface, from; } GlbPiece;
LIST(GlbPiece, GlbPieces);
/// A picture and its half-size copies; none wider or higher than 1024 but the last.
typedef struct { size_t wide, high; const Rgba *px; } Level;
typedef struct { Level level[32]; size_t n; } Texture;
LIST(Texture, Textures);

typedef struct { uint32_t parent; V3 by; float turn[4]; V3 size; bool is_fixed; Place3 fixed; } Bone;
LIST(Bone, Bones);
typedef enum { MOVES_BY, MOVES_TURN, MOVES_SIZE } Moves;
typedef enum { GO_STEP, GO_LINE, GO_CURVE } Between;
typedef struct { uint16_t bone; uint8_t moves, between; Floats times, values; } Track;
LIST(Track, Tracks);
typedef struct { Name name; float length; Tracks tracks; } Clip;
LIST(Clip, Clips);
typedef struct { uint16_t *joint; Place3 *inverse; size_t n; } Skin;
LIST(Skin, Skins);
/// Corners up to `end` hang on a bone, or on a skin, its first corner's joints at `first`.
typedef struct { bool skinned; uint16_t of; size_t first, end; } Run;
LIST(Run, Runs);
typedef struct { uint16_t v[4]; } Joints;
typedef struct { float v[4]; } Weights;
LIST(Joints, JointList);
LIST(Weights, WeightList);
typedef struct { bool is; Bones bones; Clips clips; Skins skins; Runs runs; V3s at; Ways facing; JointList joints; WeightList weights; } Rig;

typedef struct {
    V3s at;
    Ways facing;
    Rgbas color;
    Uvs uv;               // none, or one for each corner
    Faces faces;
    GlbPieces pieces;
    Textures textures;
    Rig rig;
    Json json;            // points into the file
    uint32_t *bone_of;    // each node's bone, or NONE16
} Glb;

/// Reads a picture's bytes into rows of four bytes a pixel, no matter how it is packed; false if it cannot.
typedef struct { bool (*read)(void *of, Mem *m, const uint8_t *p, size_t n, uint32_t *wide, uint32_t *high, Bytes *rgba); void *of; } Decode;
extern const Decode DECODE_PNG;

/// `bare`: without its pictures, and with its bones though no clip moves them. What is read lives in `m`; `json` of it in the
/// file's own bytes too.
///
/// Limits: 1 million triangles, 3 million corners, 12 million numbers in one place, 40 million in clips, 64 clips, 65535 bones, nodes
/// 64 deep (256 with bones). A file may say numbers it does not hold, which are zeros, so a small one can take what a full one does:
/// some 600 MB. Two limits the Rust lacks, where it would go on for hours: 1 million surfaces and 1000 million numbers in all.
bool glb_read(Mem *m, const void *file, size_t n, bool bare, Decode decode, Glb *out, Wrong *w);
