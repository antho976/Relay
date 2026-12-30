// src/tex/skin.rs (the numbers it gives), and what src/rig/human/head.rs answers of a face, in C: where on a face made of plain solids its
// lips, lids, brows, beard and hair are, so that a wider mouth has wider lips painted on it. The face itself (`RHumanFace`: places in the
// model, see c/recipe/said.def) is handed in by the part that makes bodies.
#pragma once
#include "globe/globe.h"
#include "recipe/recipe.h"

#define FACE_IRIS 0.50f        // IRIS of head.rs: how far round the ball an iris reaches that is of no scanned head

// ---- src/rig/human/head.rs
V3 facial_cm(const RHumanFace *f, V3 p);                 // a place of the model in the head's centimetres
/// Its eye (c/globe) and where the left one stands: as wide an iris as the face was made for, and a cornea its lids close over.
GlobeEye facial_globe(const RHumanFace *f);
GlobeStand facial_globe_at(const RHumanFace *f);
V3 facial_at_eye(const RHumanFace *f, V3 p);             // across, up and ahead of the left eye's middle, in lid radii
V2 facial_rims(const RHumanFace *f, float x);            // the rims of the upper and lower lid over a place across the eye
float facial_in_eye(const RHumanFace *f, V3 p);          // how far inside the opening of the lids, metres, about; less than 0 outside
float facial_lips_at(const RHumanFace *f, float x);      // the height of the line between the lips
V2 facial_lip_high(const RHumanFace *f, float x);        // how high the red of the upper and lower lip is
float facial_on_lips(const RHumanFace *f, V3 p);         // 0 between them, 1 at the upper one's edge, -1 at the lower's
float facial_hairline(V3 at);                            // how far above where hair begins a place is, all in the head's centimetres
/// A list of (x, y) in order, read straight between them (src/rig/human/cast.rs, `read`).
float facial_read(V2s line, float x);

// ---- src/tex/skin.rs
/// FACE_IS_LIPS: 1 on the red of the lips. PARTING: metres from the line between them. IRIS: how far round the eyeball from its front, in radians.
/// LID, UPPER: metres from the edge of the lids; the same of the upper one alone. BROW, BEARD, SCALP: 1 where those grow. TEETH: 0 between two.
/// THREADS: those of an iris. UNDER: in the shadow of the lids. INNER: 1 in the corner by the nose.
float facial_is(const RHumanFace *f, RFaceIs is, V3 p);
void facial_run(const RHumanFace *f, RFaceIs is, V3s p, Floats out);
/// Hairs of a beard a day or a few old, each `length` metres: how much of a pixel `px` metres wide they hide.
void facial_hairs(const RHumanFace *f, float much, float length, uint32_t seed, V3s p, V3s n, float px, Floats out);
/// Metres in from the edge of the underwear; less than 0 off it.
void facial_under(const RUnder *u, V3s p, Floats out);
