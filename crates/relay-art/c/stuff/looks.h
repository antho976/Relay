// The coats of bodies in C: `body` of src/tex/skin.rs, `face` of src/tex/visage.rs, `coats` of src/hide/coats.rs, and `body` of
// src/tex/hide.rs. They know a body by plain numbers (`LooksPerson`, `LooksBeast`), handed in by the part that makes bodies.
#pragma once
#include "recipe/recipe.h"
#include "globe/globe.h"

/// What a recipe says of a body's looks (`skin::Looks`): `fine_brows`: they are there as strands, so only their shade is painted; `scalp`: how
/// much hair is painted on it; `under`: the underwear's colour; `top`: whether it has one; `quilted`: an arming doublet.
typedef struct {
    D3 skin, eyes, hair;
    RD3Opt lips, brows;
    bool fine_brows;
    double blush, stubble, freckles, scalp, rough;
    D3 under;
    bool top, quilted;
    uint32_t seed;
} LooksSkin;

/// Of src/rig/human: a finger's joints and tip, the way out of its nail, how thick it is (hand::digits).
typedef struct { V3 at[4], nail; float thick; } LooksDigit;
typedef struct {
    double masc, weight, age;
    float old, young, brow_of, brow_full, eye_fold;    // HumanRecipe::old and young, growth::brow_of and brow_full, face("eye_fold")
    uint32_t own;                                      // HumanRecipe::own
    bool brute, scanned, caged, trunk, belly, close;   // brute::of, scan::scanned, cast::caged; not `without` a trunk; fat of more than .6 on its belly; a face with the 52 shapes
    const RHumanFace *face;
    float scale;                                       // body::scale
    // Bones, the left ones.
    V3 hand, lowerarm, upperarm, thigh, calf, foot, ball, neck, pelvis, spine, finger[5][3];     // spine_01; thumb, index, middle, ring and pinky _01 to _03
    LooksDigit digits[5];
    struct { V3 wrist, side, along, up; float k; } palm;                                         // hand::Frame: `along` is its `long`
    struct { V3 ankle; float k; V3 toes[5][4]; } sole;                                           // foot::Frame
} LooksPerson;
/// `made("skin", ..)` of src/tex/mats.rs, whose part comes after this one; false when it has none.
typedef struct { D3 color; double wear, dirt, rough, scale; uint32_t seed; } LooksPlain;
typedef struct { void *of; bool (*skin)(void *of, Mem *m, const LooksPlain *how, RLayers *out); } LooksHelp;

/// Every material of a body that `human()` made, painted, put behind those in `out`; false where `skin` was.
bool looks_person(Mem *m, const LooksPerson *r, const LooksSkin *k, const LooksHelp *help, RTextMats *out);
/// The coats of a face made from the cage, over its plain skin, which is in `out`. `cm`: its centimetre in metres.
void looks_face(Mem *m, const LooksPerson *r, const LooksSkin *k, double cm, RLayers *out);
/// The coats that show a skin's marks, put behind what is in `out`; and the one where a thick hide is worn.
void looks_marks(Mem *m, uint32_t seed, double size, RLayers *out);
void looks_leathery(Mem *m, double size, RLayers *out);
RUnder looks_under(const LooksPerson *r, bool top, bool lap);
/// More pixels where one looks (`DENSE`): how many times as many a metre for a material of a person or a beast, 0 for no word of it.
double looks_person_dense(Text mat);
double looks_beast_dense(Text mat);

// ---- beasts
/// What a recipe says of a beast's looks (`hide::Looks`): `coat`: a word its kind knows, or none and `dye` a colour that the rest is made from.
typedef struct { Text coat, pattern; RD3Opt dye, eyes, nose, mane, horn; RTexts marks; RRealOpt rough; uint32_t seed; } LooksPelt;
typedef enum { LOOKS_PAW, LOOKS_TALON, LOOKS_HOOF, LOOKS_CLOVEN, LOOKS_BARE } LooksFoot;
/// What covers it, as `BeastCover` in beast/beast.h has it.
typedef enum { LOOKS_COAT, LOOKS_WRINKLED, LOOKS_SLICK, LOOKS_WOOL, LOOKS_PLATED, LOOKS_SHELLED } LooksCover;
/// Of src/rig/beast: `of` is what a field of its hide holds (FIELD_PELT). `ear`: skull.ear_size[0], 0 for what has scales; `ball`: Head::ball;
/// `horned`: whether its kind has horns, `brush` whether its tail has a brush.
typedef struct {
    RBeast of;
    Text kind;
    double height, fur;
    float ear, old, ball, whisk, claws, horns, mane;
    LooksFoot foot;
    bool horned, winged, brush;
    LooksCover cover;
    GlobeEye eye; GlobeStand eye_at;                   // the left one
} LooksBeast;
void looks_beast(Mem *m, const LooksBeast *r, const LooksPelt *k, RTextMats *out);
/// The coats a kind may be asked for by name, its usual one first; ends with a NULL.
const char *const *looks_coats(Text kind);
extern const char *const looks_patterns[8], *const looks_beast_marks[5];
