// Every part a prop is made by, in one file's reach. Some of them have the same words for things of their own: what is not c/solid's or
// c/model's goes by another name here. (Each header is read once, so this one comes first in a file.)
#pragma once
#define COLLIDE_BALL R_COLLIDE_BALL
#define COLLIDE_BOX R_COLLIDE_BOX
#define COLLIDE_BOXES R_COLLIDE_BOXES
#define COLLIDE_CAPSULE R_COLLIDE_CAPSULE
#define COLLIDE_CONVEX R_COLLIDE_CONVEX
#define COLLIDE_HULL R_COLLIDE_HULL
#define COLLIDE_MESH R_COLLIDE_MESH
#define COLLIDE_NO R_COLLIDE_NO
#define OP_CHAIN R_OP_CHAIN
#define OP_CLAY R_OP_CLAY
#define OP_COPIES R_OP_COPIES
#define OP_EDGES R_OP_EDGES
#define OP_FASTEN R_OP_FASTEN
#define OP_FIT R_OP_FIT
#define OP_FLAT R_OP_FLAT
#define OP_FOLLOW R_OP_FOLLOW
#define OP_FORGED R_OP_FORGED
#define OP_FUSE R_OP_FUSE
#define OP_GREEBLE R_OP_GREEBLE
#define OP_GROOVES R_OP_GROOVES
#define OP_GROWN R_OP_GROWN
#define OP_HALVES R_OP_HALVES
#define OP_HAT R_OP_HAT
#define OP_HOLLOW R_OP_HOLLOW
#define OP_SADDLE R_OP_SADDLE
#define OP_LATTICE R_OP_LATTICE
#define OP_LEAN R_OP_LEAN
#define OP_MEND R_OP_MEND
#define OP_PANEL R_OP_PANEL
#define OP_PRESS R_OP_PRESS
#define OP_REMESH R_OP_REMESH
#define OP_ROPE R_OP_ROPE
#define OP_SCATTER R_OP_SCATTER
#define OP_SEATS R_OP_SEATS
#define OP_STUDS R_OP_STUDS
#define OP_SWEEP R_OP_SWEEP
#define OP_THREAD R_OP_THREAD
#define OP_TIED R_OP_TIED
#define OP_TRIM R_OP_TRIM
#define OP_VEHICLE R_OP_VEHICLE
#define OP_WRAP R_OP_WRAP
#define SHAPE_BOX R_SHAPE_BOX
#define SHAPE_LATHE R_SHAPE_LATHE
#define SHAPE_LOFT R_SHAPE_LOFT
#define SHAPE_MESH R_SHAPE_MESH
#define SHAPE_SHEET R_SHAPE_SHEET
#define SHAPE_SOLID R_SHAPE_SOLID
#define SHAPE_TUBE R_SHAPE_TUBE
#define SIDE_ALL R_SIDE_ALL
#define SIDE_SIDES R_SIDE_SIDES
#define SIDE_WAY R_SIDE_WAY
#define STEP_CHIPS R_STEP_CHIPS
#define STEP_CRACKS R_STEP_CRACKS
#define STEP_DENTS R_STEP_DENTS
#define STEP_DRIPS R_STEP_DRIPS
#define STEP_MARK R_STEP_MARK
#define STEP_PITS R_STEP_PITS
#define STEP_PUSH R_STEP_PUSH
#define STEP_SNAP R_STEP_SNAP
#define STEP_TOOLED R_STEP_TOOLED
#define STEP_WEATHER R_STEP_WEATHER
#define STEP_WORN R_STEP_WORN
#include "stuff/said.h"
#undef COLLIDE_BALL
#undef COLLIDE_BOX
#undef COLLIDE_BOXES
#undef COLLIDE_CAPSULE
#undef COLLIDE_CONVEX
#undef COLLIDE_HULL
#undef COLLIDE_MESH
#undef COLLIDE_NO
#undef OP_CHAIN
#undef OP_CLAY
#undef OP_COPIES
#undef OP_EDGES
#undef OP_FASTEN
#undef OP_FIT
#undef OP_FLAT
#undef OP_FOLLOW
#undef OP_FORGED
#undef OP_FUSE
#undef OP_GREEBLE
#undef OP_GROOVES
#undef OP_GROWN
#undef OP_HALVES
#undef OP_HAT
#undef OP_HOLLOW
#undef OP_SADDLE
#undef OP_LATTICE
#undef OP_LEAN
#undef OP_MEND
#undef OP_PANEL
#undef OP_PRESS
#undef OP_REMESH
#undef OP_ROPE
#undef OP_SCATTER
#undef OP_SEATS
#undef OP_STUDS
#undef OP_SWEEP
#undef OP_THREAD
#undef OP_TIED
#undef OP_TRIM
#undef OP_VEHICLE
#undef OP_WRAP
#undef SHAPE_BOX
#undef SHAPE_LATHE
#undef SHAPE_LOFT
#undef SHAPE_MESH
#undef SHAPE_SHEET
#undef SHAPE_SOLID
#undef SHAPE_TUBE
#undef SIDE_ALL
#undef SIDE_SIDES
#undef SIDE_WAY
#undef STEP_CHIPS
#undef STEP_CRACKS
#undef STEP_DENTS
#undef STEP_DRIPS
#undef STEP_MARK
#undef STEP_PITS
#undef STEP_PUSH
#undef STEP_SNAP
#undef STEP_TOOLED
#undef STEP_WEATHER
#undef STEP_WORN
#include "call/call.h"
#include "mats/mats.h"
#include "vehicle/vehicle.h"
#include "model/model.h"
#include "flat/flat.h"
#define Words OrnWords
#define Loops OrnLoops
#define Strokes OrnStrokes
#include "orn/orn.h"
#undef Words
#undef Loops
#undef Strokes
#define Shape TexShape
#define Shapes TexShapes
#define Wrap TexWrap
#define Frame TexFrame
#define Frames TexFrames
#define Put TexPut
#define Puts TexPuts
#define Done TexDone
#include "stuff/coats.h"
#include "stuff/stuff.h"
#include "stuff/water.h"
#include "stuff/cover.h"
#include "paint/apply.h"
#undef Shape
#undef Shapes
#undef Wrap
#undef Frame
#undef Frames
#undef Put
#undef Puts
#undef Done
#define V3 GlbV3
#define Way GlbWay
#define Rgba GlbRgba
#define V3s GlbV3s
#define Rgbas GlbRgbas
#define Floats GlbFloats
#define Moves GlbMoves
#define Skin GlbSkin
#define Skins GlbSkins
#define Runs GlbRuns
#define Run GlbRun
#define Name GlbName
#define Face3 GlbFace3
#define Faces GlbFaces
#define Track GlbTrack
#define Tracks GlbTracks
#define Texture GlbTexture
#define Textures GlbTextures
#include "file/glb.h"
#undef V3
#undef Way
#undef Rgba
#undef V3s
#undef Rgbas
#undef Floats
#undef Moves
#undef Skin
#undef Skins
#undef Runs
#undef Run
#undef Name
#undef Face3
#undef Faces
#undef Track
#undef Tracks
#undef Texture
#undef Textures
