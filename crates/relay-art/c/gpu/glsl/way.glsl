// What a path of light is at (walk.glsl), and the place it has come to: the air and what shines on its way tell it theirs.

// ------------------------------------------------------------------ what a ray is asked for

layout(set = 0, binding = 1) uniform accelerationStructureEXT tlas;

const uint MASK_ALL = 1u;
const uint MASK_SEEN = 2u;
const uint MASK_GOES = 4u;
const uint MASK_GOES_SEEN = 8u;
// A ray that is asked after, in short: the triangle or box it is at, or with `true` the one it ended with.
#define Q_KIND(q, last) rayQueryGetIntersectionTypeEXT(q, last)
#define Q_INST(q, last) uint(rayQueryGetIntersectionInstanceCustomIndexEXT(q, last))
#define Q_PART(q, last) uint(rayQueryGetIntersectionGeometryIndexEXT(q, last))
#define Q_FACE(q, last) uint(rayQueryGetIntersectionPrimitiveIndexEXT(q, last))
#define Q_FAR(q, last) rayQueryGetIntersectionTEXT(q, last)
#define Q_AT(q, last) rayQueryGetIntersectionBarycentricsEXT(q, last)

const uint SOLID = 1u;
const uint NO_OPAQUE = 2u;
const uint FIRST_IS_ENOUGH = 4u;

// ------------------------------------------------------------------ a path on its way

const uint EYE = 1u;
const uint PAST = 2u;
const uint FIRST = 4u;
const uint TOLD = 8u;
const uint THROUGH = 16u;
/// Lights were aimed for where it comes from, by odds that knew which way that place faces, or not.
const uint LAST = 32u;
const uint LAST_N = 64u;
/// It comes from a hair, and what others leave of it is still to be told; and what it finds is little.
const uint COMBED = 128u;
const uint SHORT = 256u;
/// Clear glass before the eye threw it back.
const uint GLANCE = 512u;

struct Way {
    vec3 o; vec3 d; vec3 keep;
    /// The glass it is in, innermost last, sixteen bits each, one more than its material.
    uvec2 inside;
    uint flags;
    vec3 last_p; vec3 last_n; float last_pdf;
    float least; float apart; float parting; float veil;
    uint depth; uint bounced; uint splits;
    /// How far it has come from the eye.
    float gone;
    /// How much of what it says of the way a surface faces counts: cloth and what is behind it share a pixel.
    float tells;
    /// What each hair on its way leaves of it, as a power.
    vec3 combed;
};

/// What a sample found: all of it adds up, whatever number of ways it went.
struct Seen {
    vec3 light; float clear;
    vec3 color; float veil;
    vec3 normal; float subject;
    vec3 glow; vec2 shade;
    /// And how dull it is: its roughness.
    vec3 air; float dull;
    /// Of hair the way it goes in the picture, twice as far round (render/eye.c, `eye_along`).
    vec2 hair;
};

const uint REST = 0u;
const uint WALK = 1u;
const uint WANDER = 2u;
const uint SHADE = 3u;
const uint FALL = 4u;
const uint COMB = 5u;

Way t = {};
Seen brought = {};
/// What the path is doing.
uint what = 0u;

bool is(uint flag) { return (t.flags & flag) != 0u; }

// ------------------------------------------------------------------ a surface met

struct Point {
    vec3 at; bool front;
    vec3 ng; uint mat;
    vec3 ns; uint inst;
    vec3 a; uint face;
    /// `soft`: how far light wanders under it, in metres.
    vec3 b; float soft;
    vec3 lift; vec3 emit;
    /// The way its smooth side faces before a picture bends it; the flat one's of what is flat, clear, thin, or met from within;
    /// `wide` is nothing for those, and the longest side of the flat of all others.
    vec3 nv; float wide;
};

Point p = {};
