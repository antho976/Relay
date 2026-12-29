// Somebody's skin by points that everybody has in one order, and what lies on one body carried to another by them: a sleeve cut for one falls on
// the other as it did, longer where the arm is, wider where the chest is, and a face goes over from one to the next to the very eyelid.
//
//   if (!folk_like(&m, lore, who, threads, &like, &why)) ..       // once for each person, and for the body things were made on
//   FolkBase base = folk_base(&m, &like, threads);
//   FolkTies ties = folk_ties(&m, &base, mesh.at, close, threads);  // once for each thing
//   FolkGoes goes = folk_goes(&m, &base, &other, threads);          // once for each body it goes to
//   V3s at = folk_onto(&m, &goes, &ties, mesh.at, NULL, threads);
#pragma once
#include "recipe/recipe.h"
#include "rig/rig.h"

struct HeadLore;
/// Both halves, the left first, of the body below its neck and then of the head. up: how each faces. tris: of what is skin to be seen, by which base
/// it is asked of. eye: the left one's middle and how large the ball is; cm: a centimetre of its head, head: where that bone is.
typedef struct { V3s at, up; Tris tris; size_t body; SkelBones bones; V3 eye, head; float ball, cm; } FolkLike;
bool folk_like(Mem *m, const struct HeadLore *l, const RHumanRecipe *h, unsigned threads, FolkLike *out, const char **why);

typedef struct { uint32_t v; float by; } FolkShare;
LIST(FolkShare, FolkShares);
/// some: points of it a centimetre or so apart; nodes: of those, further apart, round each of which (`round`, from `from`) it is known how the body
/// is larger or turned from one person to the next.
typedef struct { const FolkLike *like; Ids some, nodes, from, round; } FolkBase;
FolkBase folk_base(Mem *m, const FolkLike *like, unsigned threads);

/// What each point goes with: of the skin (`on`, its places in the base's points, their shares one together) and of the nodes.
typedef struct { Ids from; FolkShares on; Ids node_from; FolkShares node; Flags close; } FolkTies;
/// `close`: the points that are the skin itself or lie on it as a brow does, each with the one place under it; the others with all that is about them,
/// so that a cloth stays as smooth as it was. An empty list is none of them.
/// head: all of it goes with the head, as hair does that hangs down a back.
FolkTies folk_ties(Mem *m, const FolkBase *base, V3s at, Flags close, bool head, unsigned threads);

typedef struct { float m[3][3]; } Folk3;
LIST(Folk3, Folk3s);
typedef struct { const FolkBase *base; const FolkLike *to; Folk3s by; } FolkGoes;
FolkGoes folk_goes(Mem *m, const FolkBase *base, const FolkLike *to, unsigned threads);
/// under: the place on the skin that each goes with; may be NULL.
V3s folk_onto(Mem *m, const FolkGoes *g, const FolkTies *t, V3s at, V3s *under, unsigned threads);
/// Which way something looks there that looked along `n` before, at point `v` of what was tied.
V3 folk_up(const FolkGoes *g, const FolkTies *t, size_t v, V3 n);
