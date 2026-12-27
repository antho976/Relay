// A person, or something built like one, made whole: a skeleton, a skin over an anatomy with a face that opens its eyes and mouth, weights
// that suit each joint, and shapes for its face. The C of src/rig/human. flesh.h is what the skin is the surface of, make.h what the files
// here say to each other.
#pragma once
#include "human/flesh.h"

enum { FACE_SLIDERS = 43, BODY_SLIDERS = 12, HUMAN_KINDS = 10 };
extern const char *const human_FACE[FACE_SLIDERS];                  // every slider of a face: 0 is the kind's usual
extern const char *const human_KINDS[HUMAN_KINDS];
typedef struct { const char *name; double least, most; } BodySlider;
extern const BodySlider human_BODY[BODY_SLIDERS];

typedef struct { const char *style, *mat; bool has_color; D3 color; double long_, thick; uint32_t seed; double beard; uint32_t tris; } HumanHair;
/// For a place of its own: inside the body, the way out of it, how wide and how far down it hangs.
typedef struct { D3 from, way; double wide, drop; bool both; } HumanLobe;
/// Flesh laid on past its weight (`fat()`). at: one of the places there are, `all`, or empty with `lobe`. much: 1 is as heavy as people
/// get. sag: 0 firm, 1 hanging. line: where the recipe says it, for an error's words.
typedef struct { const char *at; double much, sag; bool has_folds; uint32_t folds; bool has_lobe; HumanLobe lobe; uint32_t line; } HumanFat;
LIST(HumanFat, HumanFats);

typedef struct {
    const char *kind;
    double height, masc, muscle, weight, age, legs, arms, shoulders, hips, head, neck, hands, feet, hunch;
    uint32_t tris;
    double face[FACE_SLIDERS];
    bool brows;                     // lashes and eyebrows as hair, not only paint
    uint32_t seed;                  // another person of the same kind for each number
    bool bare_brow, bare_lid;       // those of `groom()` grow in place of its brows, and of its lashes
    bool has_hair; HumanHair hair;
    Words shapes;                   // face shapes ready made, by name
    HumanFats fat;
    Words without;                  // head, arms, trunk (which takes both along)
} HumanRecipe;

/// Something the recipe adds to the body, melted into its skin: a bar from bar[0] to bar[1], or an egg.
typedef struct { bool is_bar; V3 bar[2], at, r, turn[3]; const char *bone; float melt; const char *mat; bool hollow; } HumanMore;
LIST(HumanMore, HumanMores);

/// How far each point goes for a ready shape of the face.
typedef struct { const char *name; V3s by; } HumanMove;
LIST(HumanMove, HumanMoves);
/// Triangles not joined to those of another group. up: how each point faces, off the skin before it was made of few triangles; still: on a
/// head made from the cage or the scans what each point is on the usual one, as visage's marks have them; empty for the rest.
typedef struct { V3s at; Tris tris; Words mats; SharesList hang; HumanMoves moves; V3s up; Sixes still; } HumanGroup;
LIST(HumanGroup, HumanGroups);
/// The skin first. What a point hangs on is a place in `names`.
typedef struct { HumanGroups parts; Words names; } Human;

// ---- build.c
bool human_of(const char *kind, HumanRecipe *out);                  // a kind's usual body; false: there is no such kind
bool human_has(const HumanRecipe *h, const char *part);             // whether it has its head, or its arms
bool human_lacks(const HumanRecipe *h, const char *part);           // whether `without` names it
bool human_keeps(const HumanRecipe *h, const char *bone);           // whether a bone is one of those it is made with
float human_face(const HumanRecipe *h, const char *slider);
uint32_t human_own(const HumanRecipe *h);                           // a number of its own
float human_born(const HumanRecipe *h, const char *slider);
float human_young(const HumanRecipe *h);                            // 1 for a small child, 0 once grown
float human_old(const HumanRecipe *h);                              // 0 until forty, 1 at eighty
bool human_bones(Mem *m, const HumanRecipe *h, SkelBones *out, const char **why);
/// Does to a body what words say; `aged`: whether an age was among them. `near` for "did you mean".
bool human_say(Mem *m, HumanRecipe *h, const char *text, NearAsk near, bool *aged, const char **why);
void human_someone(HumanRecipe *h, uint32_t seed);
double human_off(const char *slider, int32_t of, uint32_t seed);
Words human_words(Mem *m);                                          // all that can be said
