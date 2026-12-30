// A vehicle as it is put together: its moving parts, each with the place it turns about, and on each what it is made of, stuff by
// stuff. The C of src/vehicle/rig.rs. A part is made when it is first asked for, and in which order they were is part of the answer.
#pragma once
#include "vehicle/shell.h"
#include "vehicle/vehicle.h"

/// What its parts are of.
typedef enum { PAINT, TRIM, SECOND, METAL, STEEL, RUBBER, CABIN, SEAT, GLASS, LAMP, RED, AMBER, WOOD, DECK, SAIL, ROPE, GLOW, PLATE, BRASS, COAL, CLOTH, STONE, NO_STUFF } Stuff;
const char *craft_stuff(Stuff m);

/// `kept`: those of its triangles that a prop keeps however few it gets (a number plate's letters, shards at half their points).
typedef struct { const char *bone; Stuff of; Shell s; Ids kept; } Part;
typedef Part *PartAt;                                                      // it stays where it is as more are made
LIST(PartAt, Parts);
struct Craft {
    Mem *mem;
    VehicleBones bones;
    Parts parts;
    VehiclePoints points;
    double coarse;        // how coarse it is made: 1 as it is meant, 2 with points twice as far apart
    double share;         // which share of its triangles is kept in the end
    unsigned whole;       // stuffs that keep all they have, a bit for each
    bool rolls;           // of the later kinds, whose plain boxes are never thinned (wreck_boxes)
    float off;            // how far its skin may move where it is thinned much, in metres; 0: every part gives up the same share
    bool fallen;          // a wreck of what flies, or a prop: where thinning folds a face over, that face goes (wreck_sound)
    bool torn;            // a wreck of what rolls: its sheets have holes and linings, which thinning may turn over (wreck_sound)
};

Craft craft_new(Mem *mem, double coarse);
/// A name as `printf` writes it.
const char *craft_name(Mem *mem, const char *how, ...) __attribute__((format(printf, 2, 3)));
bool craft_is(const char *a, const char *b);
void craft_bone(Craft *k, const char *name, const char *parent, D3 at, D3 about);
void craft_point(Craft *k, const char *name, const char *bone, D3 at, D3 rot);
Shell *craft_on(Craft *k, const char *bone, Stuff m);
size_t craft_sides(const Craft *k, size_t n, size_t of);                       // how many sides something round gets, a multiple of `of`
double craft_step(const Craft *k, double s);
Lay craft_lay(const Craft *k, double step);
void craft_put(Craft *k, const Craft *o, Stand f, D3 s);                         // all of another, moved
/// What is on the left is made on the half, and both it and its mirror image, where `_l` in a name becomes `_r`, go on the whole.
Craft *craft_half(const Craft *k);
void craft_pair(Craft *k, const Craft *half);
D3 craft_at(const Craft *k, const char *bone);
size_t craft_tris(const Craft *k);
size_t craft_count(const Craft *k);                                            // how many it has in the end
double craft_share_of(const Craft *k, const Part *of);
