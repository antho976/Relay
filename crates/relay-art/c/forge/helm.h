// A helmet as an armourer builds one: a skull with a comb, a visor on its pivots with sights and breaths, a bevor, each plate over or under
// the next with a gap between them. The form is drawn as an outline from the front and from the side and fitted to the head that wears
// it; each plate is a patch laid over that form. The C of src/forge/helm.rs.
#pragma once
#include "forge/sheet.h"

extern const char *const HELM_KINDS[5];                                     // armet, sallet, bascinet, barbute, great
/// How large a head is and where: its middle at the height of its eyes, and how far from there it goes.
/// `skin`: the points it was measured by, none of which may come through.
typedef struct { V3 at; float up, down, fore, back, side; V3s skin; } Skull;
/// Measured by the points of it, from the crown down to the chin; `neck` is where its bone begins.
const char *helm_skull(Mem *m, V3s pts, V3 neck, Skull *out);

typedef struct {
    const char *kind, *plate;                                               // which of its plates: "" is the skull
    float open;                                                             // how far its visor stands open, degrees
    float thick, roll, roped, border, step;
    uint32_t rivets; SheetHead head;
    float fine;
    uint32_t mat, trim;
    bool few;                                                               // whether a game's make of it is wanted too
} HelmAsk;
/// `ends`: two places on its upper edge and at its sides, where it turns; `low`: the middle of its lower edge. The two are what c/rig's
/// Frame of a lame wants (top, sides, low); the rest of that is empty for a helmet.
typedef struct { Mesh mesh, light; bool has_light; Tri3s outer; V3s rim; V3 ends[2], low; } HelmMade;
/// Makes one plate of a helmet.
const char *helm_make(Mem *m, const HelmAsk *a, const Skull *h, unsigned threads, HelmMade *out);
/// The names of the plates a kind has, in the order they go on: its skull has none. And whether a plate of it turns on pivots.
size_t helm_plates(const char *kind, const char *out[4]);
bool helm_turns(const char *kind, const char *plate);
