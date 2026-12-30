# The materials a place of a recipe's is made of (relay-art's covers, water, falls, leaves and its sky): what
# M_Art_Cover, M_Art_Plant, M_Art_Water, M_Art_Falls and M_Art_Sky are. Runs before import_art.py, which makes them.
#
# The arithmetic is relay-art's own, line for line, so that a place looks here as it does in its renders:
#   COVER   crates/relay-art/src/render/cover.rs `lies`, tex/noise.rs `smooth`
#   WATER   crates/relay-art/src/render/water.rs `top` and `there`, moved along the UVs by the clock
#   SKY     crates/relay-art/src/render/light.rs `way_of`
# A change to one is a change to the other. `cargo test -p relay-cli hlsl` compiles these.
#
# relay-art has Y the other way and metres; its pictures' green points down, V too. A mesh says by its second and
# third UVs how worn (x) and dirty (y) it is, and its own number, or how wet or fast (x), and how it moves (y).

GRAIN = """struct FLaid
{
    float Corner(int3 C, float3 F, uint Seed)
    {
        uint H = (uint(C.x) * 0x8da6b343u) ^ (uint(C.y) * 0xd8163841u) ^ (uint(C.z) * 0xcb1ab31fu) ^ (Seed * 0x9e3779b9u);
        H ^= H >> 15; H *= 0x2c1b3c6du; H ^= H >> 12; H *= 0x297a2d39u; H ^= H >> 15; H &= 15u;
        float A = H < 8u ? F.x : F.y, B = H < 4u ? F.y : (H == 12u || H == 14u) ? F.x : F.z;
        return ((H & 1u) == 0u ? A : -A) + ((H & 2u) == 0u ? B : -B);
    }
    float Smooth(float3 P, uint Seed)
    {
        int3 I = int3(floor(P));
        float3 F = P - floor(P), W = F * F * F * (F * (F * 6.0 - 15.0) + 10.0);
        float2 L[2];
        for (int K = 0; K < 2; K++)
        {
            L[K] = lerp(float2(Corner(I + int3(0, 0, K), F - float3(0, 0, K), Seed), Corner(I + int3(0, 1, K), F - float3(0, 1, K), Seed)),
                        float2(Corner(I + int3(1, 0, K), F - float3(1, 0, K), Seed), Corner(I + int3(1, 1, K), F - float3(1, 1, K), Seed)), W.x);
        }
        return lerp(lerp(L[0].x, L[0].y, W.y), lerp(L[1].x, L[1].y, W.y), W.z);
    }
    float Fine(float3 P, uint Seed, float Close)
    {
        float H = 0.30 * Smooth(P * 17.0, Seed + 80u) + 0.50 * Smooth(P * 47.0, Seed + 81u);
        BRANCH if (Close > 0) { H += Close * (0.60 * Smooth(P * 137.0, Seed + 82u) + 0.45 * Smooth(P * 390.0, Seed + 83u)); }
        return H;
    }
    float Step(float A, float B, float X) { float T = saturate((X - A) / (B - A)); return T * T * (3.0 - 2.0 * T); }
"""

COVER = GRAIN + """    float3 P, X, Y, W;
    // How light a large reading is there, of its whole: never its colour, or one red leaf reddens the ground for a pace.
    float Light(float3 C, float3 Mean) { return clamp((C.x + 2.0 * C.y + C.z) / max(Mean.x + 2.0 * Mean.y + Mean.z, 0.04), 0.3, 2.2) - 1.0; }
    // One tile from one side, small and 7.3 times as large: the large one hides that the small one repeats.
    void Side(Texture2D C, Texture2D N, Texture2D O, SamplerState S, float2 At, float2 DX, float2 DY, float Much, float K, float Off, float Wide, float Soft, float Far, float3 Mean, inout float3 Color, inout float2 RO, inout float2 Lean, inout float3 Tone)
    {
        float2 A = At * K + float2(Off, Off * 1.7), B = At * K / 7.3 + float2(Wide, Wide * 1.7);
        // The way they change turns with them: else a sampler that looks along a slant looks along the wrong one, and draws all that is seen aslant out into streaks.
        A.y = -A.y; B.y = -B.y;
        // Where a picture is drawn small and made large again the engine asks for more of a texture than one look at it covers; a sampler told how far to look does not know that by itself.
        float More = View.MaterialTextureDerivativeMultiply * 0.7, Seen = max(length(DX), length(DY)) * K;
        DX *= float2(K, -K) * More; DY *= float2(K, -K) * More;
        // A blade of grass seven times as long is a stick: of what grows the large reading has the tufts alone.
        float Fine = max(Seen * More / 7.3, 1e-6);
        float2 GX = DX / 7.3 * max(Soft / Fine, 1.0), GY = DY / 7.3 * max(Soft / Fine, 1.0);
        // Its relief is for what is far off, where the small one has gone flat: near, it makes a bank a crumpled cloth.
        float Afar = Step(1.0 / 700.0, 1.0 / 90.0, Seen);
        float3 Large = Texture2DSampleGrad(C, S, B, GX, GY).rgb;
        Color += Much * Texture2DSampleGrad(C, S, A, DX, DY).rgb * (1.0 + (0.18 + 0.37 * Afar) * Light(Large, Mean));
        float2 NA = Texture2DSampleGrad(N, S, A, DX, DY).rg, NB = Texture2DSampleGrad(N, S, B, GX, GY).rg;
        Lean += Much * (float2(NA.x * 2.0 - 1.004, 0.996 - NA.y * 2.0) + 0.8 * Afar * float2(NB.x * 2.0 - 1.004, 0.996 - NB.y * 2.0));
        // A third time, fifty times as large: what tells a mountain's wall from a sheet.
        Far *= Afar;
        BRANCH if (Far > 0)
        {
            float Third = 0.25 + Off / 0.31 * 0.23;
            float2 E = At * K / 53.29 + float2(Third, Third * 1.7);
            E.y = -E.y;
            float2 NE = Texture2DSampleGrad(N, S, E, DX / 53.29, DY / 53.29).rg;
            Lean += Much * Far * 0.9 * float2(NE.x * 2.0 - 1.004, 0.996 - NE.y * 2.0);
            Tone += Much * clamp(Texture2DSampleGrad(C, S, E, DX / 53.29, DY / 53.29).rgb / max(Mean, 0.01), 0.35, 1.8);
        }
        float2 OA = Texture2DSampleGrad(O, S, A, DX, DY).rg;
        RO += Much * float2(OA.g, lerp(OA.r, Texture2DSampleGrad(O, S, B, GX, GY).r, 0.45 * Afar));
    }
    // The rings that drops make on water that stands, one in some squares and elsewhere each time, and the breath of air over it: which way its face leans there.
    float3 Ringed(float3 Q, uint Dice, float Clock)
    {
        float2 At = floor(Q.xy / 0.31);
        float3 G = float3(At.x * 0.731, At.y * 0.617, 0.5);
        float Turn = Smooth(G, Dice + 73u) * 19.7 + Clock, Age = frac(Turn);
        G.z += 0.377 * floor(Turn);
        float2 Own = frac(float2(Smooth(G + float3(3.1, -3.1, 0), Dice + 73u), Smooth(G + float3(7.7, -7.7, 0), Dice + 73u)) * 19.7);
        float2 D = Q.xy - (At + 0.22 + 0.56 * Own) * 0.31;
        float Far = max(length(D), 0.0001), Off = (Far - Age * 0.055) / 0.0075;
        float There = frac(Smooth(G + float3(5.3, -5.3, 0), Dice + 73u) * 19.7) < 0.45 ? 0.30 : 0.0;
        float3 Air = float3(Q.x / 0.19, Q.y / 0.13, 0.4 + 0.3 * Clock);
        return float3(D / Far * (There * (1.0 - Age) * exp(-Off * Off * 0.5) * sin(Off * 2.2)) + 0.022 * float2(Smooth(Air, Dice + 74u), Smooth(Air + float3(9.7, 0, 0), Dice + 74u)), 0);
    }
    // What grows, gone over to straw or to deep green.
    float3 Aged(float3 C, float Much, float Age)
    {
        float3 Straw = lerp(C, C.g * float3(1.42, 1.12, 0.42), Step(-0.02, 0.42, Age) * Much);
        return lerp(Straw, Straw * float3(0.42, 0.66, 0.62), Step(0.05, 0.50, -Age) * Much * 0.75);
    }
    // Colour, roughness and openness, and how it leans.
    void Tile(Texture2D C, Texture2D N, Texture2D O, SamplerState S, float Metres, float Dry, float Far, float3 Mean, out float3 Color, out float2 RO, out float3 Lean)
    {
        float K = 1.0 / max(Metres, 0.01), Soft = Dry > 0 ? 1.0 / 64.0 : 0.0;
        float3 Tone = 0;
        Color = 0; RO = 0; Lean = 0;
        BRANCH if (W.x > 0) { Side(C, N, O, S, P.yz, X.yz, Y.yz, W.x, K, 0.0, 0.5, Soft, Far, Mean, Color, RO, Lean.yz, Tone); }
        BRANCH if (W.y > 0) { Side(C, N, O, S, P.xz, X.xz, Y.xz, W.y, K, 0.31, 0.67, Soft, Far, Mean, Color, RO, Lean.xz, Tone); }
        BRANCH if (W.z > 0) { Side(C, N, O, S, P.xy, X.xy, Y.xy, W.z, K, 0.62, 0.84, Soft, Far, Mean, Color, RO, Lean.xy, Tone); }
        if (Far > 0) { Color *= 1.0 + 0.6 * Far * Step(1.0 / 700.0, 1.0 / 90.0, max(length(X), length(Y)) * K) * (Tone - 1.0); }
    }
};
FLaid R;
uint Dice = uint(Seed + 0.5);
float3 P = World * float3(0.01, -0.01, 0.01), N = normalize(Facing * float3(1, -1, 1));
R.P = P; R.X = AcrossX * float3(0.01, -0.01, 0.01); R.Y = AcrossY * float3(0.01, -0.01, 0.01);
R.W = N * N; R.W *= R.W; R.W /= R.W.x + R.W.y + R.W.z;
R.W = float3(R.W.x < 0.04 ? 0.0 : R.W.x, R.W.y < 0.04 ? 0.0 : R.W.y, R.W.z < 0.04 ? 0.0 : R.W.z); R.W /= R.W.x + R.W.y + R.W.z;
SamplerState S = BaseBCSampler; // one for all: a material has sixteen
float Wide = max(BaseMetres, 0.01);
float A = R.Smooth(P / (Wide * 0.9), Dice + 1u), B = R.Smooth(P / (Wide * 4.1), Dice + 2u), D = R.Smooth(P / (Wide * 17.0), Dice + 3u);
// A land with water or paths says so by a last number of a half at most.
bool Land = Marks2.y < 0.55;
float Damp = Land ? Marks2.x : 0.0, Trod = Land ? min(Marks2.y * 2.0, 1.0) : 0.0;
float3 Color, Lean; float2 RO;
BRANCH if (Along > 0.5)
{
    float K = 1.0 / Wide;
    float2 U = float2(UV.x, 1.0 - UV.y) * K, DX = UVX * K * View.MaterialTextureDerivativeMultiply * 0.7, DY = UVY * K * View.MaterialTextureDerivativeMultiply * 0.7, V = U / 7.3 + float2(0.5, 0.3);
    U.y = -U.y; V.y = -V.y;
    Color = Texture2DSampleGrad(BaseBC, S, U, DX, DY).rgb * (1.0 + 0.4 * R.Light(Texture2DSampleGrad(BaseBC, S, V, DX / 7.3, DY / 7.3).rgb, BaseMean));
    float2 G = Texture2DSampleGrad(BaseN, S, U, DX, DY).rg;
    RO = Texture2DSampleGrad(BaseORM, S, U, DX, DY).gr;
    Lean = (Parameters.TangentToWorld[0] * (G.x * 2.0 - 1.004) + Parameters.TangentToWorld[1] * (G.y * 2.0 - 0.996)) * float3(1, -1, 1);
}
else
{
    R.Tile(BaseBC, BaseN, BaseORM, S, BaseMetres, BaseDry, BaseFar, BaseMean, Color, RO, Lean);
}
float Rough0 = RO.x, Age = 0;
// Less of the sky's light gets down into a cleft than onto a ridge.
Color *= 0.30 + 0.82 * RO.y;
BRANCH if (BaseDry + Over1Dry + Over2Dry + Over3Dry > 0)
{
    Age = 0.45 * R.Smooth(P / (Wide * 47.0), Dice + 4u) + 0.40 * D + 0.28 * B + 0.10 * A;
    Color = R.Aged(Color, BaseDry, Age);
}
BRANCH if (Bands > 0)
{
    float Q = P.z / max(Band, 0.01) + A * 0.10 + B * 0.45;
    float L = R.Smooth(float3(0.37, 0.61, Q), Dice + 11u) * 1.3 + R.Smooth(float3(0.13, 0.7, Q * 3.1), Dice + 12u) * 0.8;
    float K = 1.0 + Bands * clamp(L, -1.0, 1.0) * 0.75, Warm = Bands * R.Smooth(float3(0.9, 0.2, Q * 0.6), Dice + 13u) * 0.35;
    Color *= K * float3(1.0 + Warm, 1.0, 1.0 - Warm);
}
float Piece = Damp + Trod > 0 ? 0.0 : Marks2.x - 0.5;
Color *= max(1.0 + Uneven * (0.18 * A + 0.38 * B + 0.42 * D + 0.9 * Piece), 0.15);
float Steep = 1.0 - R.Step(0.30, 0.70, abs(N.z));
BRANCH if (Streaks > 0 && Steep > 0)
{
    float3 J = float3(A * 0.25, 0, 0);
    float L1 = R.Smooth(float3(P.xy, P.z / 16.0) / (Wide * 0.55) + J, Dice + 21u), L2 = R.Smooth(float3(P.xy, P.z / 16.0) / (Wide * 0.17) + J, Dice + 22u), L3 = R.Smooth(float3(P.xy, P.z / 16.0) / (Wide * 0.35) + J, Dice + 23u);
    float Dark = R.Step(0.05, 0.62, L1 + 0.6 * L2) * R.Step(-0.35, 0.35, B * 0.6 + D * 0.7 + 0.1) * Steep * Streaks;
    Color = lerp(Color, Color * min(Stain * 2.6, 1.0), Dark * 0.85);
    Rough0 -= 0.15 * Dark;
    float Pale = R.Step(0.30, 0.75, L3) * R.Step(0.0, 0.5, D - B * 0.5) * Steep * Streaks;
    Color = lerp(Color, min(Color * 1.5 + 0.05, 0.8), Pale * 0.45);
}
Color = lerp(Color, min(Color * 1.55 + 0.02, 0.85), Marks1.x * Wear * 0.7);
Color *= 1.0 - float3(0.70, 0.76, 0.83) * Marks1.y * Dirt;
float Up = N.z * 0.6 + normalize(N + Lean * 0.5).z * 0.4;
"""

# What lies over it, once for each: `#` is its name, `%` its place in the list.
OVER = """BRANCH if (#Metres > 0)
{
    float T = R.Step(min(#From, #To), max(#From, #To), Up + #Ragged * (0.10 * A + 0.12 * B));
    T = #From > #To ? 1.0 - T : T;
    T = min(T + #Low * R.Step(0.25, 0.85, Marks1.y + 0.2 * A), 1.0);
    if (#Below != #Above)
    {
        float Z = P.z + #Ragged * clamp(abs(#Above - #Below), 1.0, 30.0) * 0.4 * (A * 0.5 + B);
        float H = R.Step(min(#Below, #Above), max(#Below, #Above) + 0.001, Z);
        T *= #Below > #Above ? 1.0 - H : H;
    }
    BRANCH if (#Share < 1 && T > 0)
    {
        float3 Q = P / max(#Patch, 0.01);
        float G = R.Smooth(Q, Dice + %u + 31u) + 0.5 * R.Smooth(Q * 3.1, Dice + %u + 41u), Cut = (0.5 - #Share) * 1.3;
        // Its ragged edge is worked out only where there is one.
        BRANCH if (abs(G - Cut) < 1.05) { G += 0.42 * R.Smooth(Q * 9.7, Dice + %u + 51u) + 0.30 * R.Smooth(Q * 29.0, Dice + %u + 61u); }
        T *= R.Step(Cut - 0.30, Cut + 0.30, G);
    }
    if (#Bed > 0 && Damp > 0) { T = max(T, #Bed * R.Step(0.60, 0.80, Up + 0.08 * B) * R.Step(0.30, 0.62, Damp + 0.22 * A + 0.14 * B)); }
    if (#Path > 0 && Trod > 0) { T = max(T, #Path * R.Step(0.30, 0.62, Trod + 0.22 * A + 0.14 * B)); }
    BRANCH if (T > 0.004)
    {
        T = R.Step(0.30, 0.70, T + (0.5 - saturate((RO.y - 0.55) / 0.45)) * 0.55 * (1.0 - abs(2.0 * T - 1.0)));
        BRANCH if (T > 0.004)
        {
            float3 C2, L2; float2 RO2;
            R.Tile(#BC, #N, #ORM, S, #Metres, #Dry, #Far, #Mean, C2, RO2, L2);
            C2 = R.Aged(C2, #Dry, Age);
            Color = lerp(Color, C2 * max(1.0 + Uneven * (0.15 * A + 0.30 * B + 0.25 * D), 0.2) * (0.70 + 0.30 * RO2.y), T);
            Rough0 = lerp(Rough0, RO2.x, T);
            Lean = lerp(Lean, L2, T);
        }
    }
}
"""

COVERED = """// Nearer than the pictures are fine, what they have no room for: pits and grains of centimetres down to millimetres.
float Dot = max(length(R.X), length(R.Y)), Close = saturate(1.7 - Dot * 750.0), Closer = saturate(1.7 - Dot * 200.0);
BRANCH if (Closer > 0)
{
    float H = R.Fine(P, Dice, Close);
    float3 G = float3(R.Fine(P + float3(0.0011, 0, 0), Dice, Close), R.Fine(P + float3(0, 0.0011, 0), Dice, Close), R.Fine(P + float3(0, 0, 0.0011), Dice, Close)) - H;
    Color *= 1.0 + 0.75 * Closer * clamp(H, -1.0, 1.0);
    Lean -= Closer * 4.5 * (G - N * dot(G, N));
    Rough0 += 0.08 * Closer * H;
}
if (WetOn > 0.5)
{
    float K = 1.0 - R.Step(Wet, Wet + 1.6, P.z + 0.8 * A);
    Color *= 1.0 - 0.5 * K; Rough0 = lerp(Rough0, 0.28, 0.8 * K);
}
if (Damp > 0)
{
    float K = R.Step(0.35, 0.95, Damp + 0.15 * A);
    Color *= 1.0 - 0.45 * K; Rough0 = lerp(Rough0, 0.30, 0.75 * K);
}
float Least = 0.12;
BRANCH if (Rain > 0)
{
    // What faces the sky is wet through, and a wall down which it runs nearly so; what is rough drinks and darkens.
    float K = min(Rain * 1.6, 1.0) * R.Step(-0.55, 0.45, N.z + 0.25 * A), Level = R.Step(0.90, 0.985, N.z);
    Color *= 1.0 - 0.52 * K * clamp(Rough0, 0.2, 1.0);
    Rough0 = lerp(Rough0, 0.24, 0.70 * K);
    // The film on it lies smoother than what it is on.
    Lean *= 1.0 - (0.38 + 0.16 * Level) * K;
    BRANCH if (Level > 0)
    {
        // It stands in the joints first, then in the hollows, then wide.
        float Pool = 0.80 * R.Smooth(P / 2.7, Dice + 71u) + 0.35 * R.Smooth(P / 0.75, Dice + 72u), Deep = 0.5 - saturate((RO.y - 0.55) / 0.45);
        float Water = R.Step(0.0, 0.055, Pool + 0.62 * Deep + 0.5 * Marks1.y + 1.5 * (Rain - 0.93)) * Level;
        BRANCH if (Water > 0)
        {
            Color *= 1.0 - 0.45 * Water;
            Rough0 = lerp(Rough0, 0.035, Water);
            Lean = lerp(Lean, R.Ringed(P, Dice, Clock), Water);
            Least = 0.12 - 0.09 * Water;
        }
    }
}
Rough = clamp(Rough0, Least, 1.0);
Way = normalize(N + Lean) * float3(1, -1, 1);
return clamp(Color, 0.002, 0.92) * Tint * Copy;"""

COATS = ("Base", "Over1", "Over2", "Over3")
A_COAT = (("Metres", 0.0), ("Dry", 0.0), ("Far", 0.0), ("From", 0.0), ("To", 1.0), ("Share", 1.0), ("Patch", 6.0), ("Ragged", 0.5), ("Low", 0.0), ("Bed", 0.0), ("Path", 0.0), ("Below", 0.0), ("Above", 0.0))
A_COVER = (("Along", 0.0), ("Bands", 0.0), ("Band", 6.0), ("Streaks", 0.3), ("Uneven", 0.5), ("Wear", 0.4), ("Dirt", 0.6), ("Wet", 0.0), ("WetOn", 0.0), ("Seed", 1.0), ("Rain", 0.0))


def cover_code():
    return COVER + "".join(OVER.replace("#", name).replace("%u", "%du" % at) for at, name in enumerate(COATS) if at) + COVERED


# A gust goes over the land; what is thin swings, and leaves shake by themselves. `Sway` is how many cm its tips go.
WIND = """float2 At = World.xy * 0.01, Way = float2(0.9, -0.44);
float Gust = 0.5 + 0.5 * sin(dot(At, Way) * 0.13 - Time * 0.8) * (0.65 + 0.35 * sin(dot(At, float2(-0.07, 0.17)) + Time * 0.37));
float Swing = sin(Time * 1.7 + dot(At, float2(0.61, 0.43)));
float3 Shake = sin(Time * float3(5.3, 6.1, 7.7) + World * 0.043 + Own * 31.0);
return Sway * Much * Wind * (float3(Way * (0.55 * Gust + 0.22 * Swing), -0.12 * Gust) + 0.13 * (0.3 + 0.7 * Gust) * Shake);"""

# Many fish in one mesh, each point where its own fish has it by now: the same sum as shoal_point in relay-art's fish/shoal.c
# and its shader for Godot. In relay-art's metres, x to the left of a fish, y behind it and z up; red of a point is how
# far along its fish it is, green its fish's own moment, blue another number of that fish, alpha how far out on a wing.
SWIMS = """float3 P = float3(Local.x, -Local.y, Local.z) * 0.01, N = float3(Way.x, -Way.y, Way.z);
float S = Marks.x * 1.25, T = Time * Pace, Q = Beat * (0.85 + 0.3 * Marks.z) * T + Marks.y * 7.0, Turn = 6.2831853;
float2 Out = P.xy / max(length(P.xy), 0.0001);
bool Round = Around != 0.0;
float3 Ahead = Round ? float3(-Out.y, Out.x, 0) : float3(0, -1, 0);
float3 Side = Upright > 0.5 ? float3(0, 0, 1) : (Round ? float3(Out, 0) : float3(1, 0, 0));
float2 At = float2(S, S + 0.02), Near = max(0.3 - At, 0.0) / 0.3, Far = min(pow(max(At - 0.3, 0.00001) / 0.7, 1.6), 1.5);
float2 Bent = (Middle + (Snout - Middle) * Near * Near + (Tail - Middle) * Far) * sin(Turn * (Waves * At - Q));
float A = Turn * Marks.y, X = T * (0.5 + 0.4 * Marks.z) / sqrt(max(Long, 0.05));
float3 To = P + Side * Bent.x + float3(0, 0, Wing * pow(max(Marks.w, 0.00001), 1.2) * sin(Turn * (Q - Waves * S - 0.12 * Marks.w)));
To += Ahead * Drift * sin(X * 0.9 + A) + float3(0, 0, 0.45 * Drift * sin(X * 0.7 + A * 3.0));
float Lean = (Bent.y - Bent.x) / (0.02 * max(Long, 0.001));
N = normalize(N + Ahead * Lean * dot(N, Side) - Side * Lean * dot(N, Ahead));
float C = cos(Around * T), K = sin(Around * T);
To = float3(To.x * C - To.y * K, To.x * K + To.y * C, To.z) - P;
N = float3(N.x * C - N.y * K, N.x * K + N.y * C, N.z);
Facing = float3(N.x, -N.y, N.z);
return float3(To.x, -To.y, To.z) * 100.0;"""
A_SHOAL = (("Beat", 2.0), ("Waves", 1.0), ("Snout", 0.01), ("Middle", 0.005), ("Tail", 0.03), ("Wing", 0.0), ("Long", 0.3), ("Around", 0.0), ("Drift", 0.05), ("Upright", 0.0), ("Pace", 1.0))


def swim(g, normal):
    """What moves a shoal, and the way its pixels face when it has. `normal`: a node and its pin, by the UVs."""
    P = unreal.MaterialProperty
    place, one, other = g.new(unreal.MaterialExpressionLocalPosition, -1500, g.down()), g.uvs(1), g.uvs(2)
    # Where a point was before anything moved it: else the pixels would ask what the points were given.
    offsets = getattr(unreal, "PositionIncludedOffsets", None)
    if offsets is not None:
        place.set_editor_property("included_offsets", offsets.EXCLUDE_OFFSETS)
    marks = g.new(unreal.MaterialExpressionAppendVector, -1300, g.down())
    g.link(one, "", marks, "A")
    g.link(other, "", marks, "B")
    V, S = unreal.MaterialVectorCoordTransform, unreal.MaterialVectorCoordTransformSource

    def turned(node, pin, source, to):
        out = g.new(unreal.MaterialExpressionTransform, -700, g.down(), transform_source_type=source, transform_type=to)
        g.link(node, pin, out, "")
        return out

    numbers = dict((name, (g.number(name, value), "")) for name, value in A_SHOAL)
    time = (g.new(unreal.MaterialExpressionTime, -1500, g.down()), "")
    up = g.new(unreal.MaterialExpressionConstant3Vector, -1500, g.down(), constant=unreal.LinearColor(0, 0, 1, 1))
    goes = g.hlsl(SWIMS, 3, "Where each fish has this point by now", (("Facing", 3),), Local=(place, ""), Marks=(marks, ""), Way=(up, ""), Time=time, **numbers)
    g.onto(turned(goes, "", S.TRANSFORMSOURCE_LOCAL, V.TRANSFORM_WORLD), "", P.MP_WORLD_POSITION_OFFSET)
    faces = g.hlsl(SWIMS, 3, "Which way its skin faces by now", (("Facing", 3),), Local=(place, ""), Marks=(marks, ""), Way=(turned(normal[0], normal[1], S.TRANSFORMSOURCE_TANGENT, V.TRANSFORM_LOCAL), ""), Time=time, **numbers)
    g.m.set_editor_property("tangent_space_normal", False)
    g.onto(turned(faces, "Facing", S.TRANSFORMSOURCE_LOCAL, V.TRANSFORM_WORLD), "", P.MP_NORMAL)
    # How far it may take them: Nanite would else cut off what goes out of its box. Round and round is across all of it.
    g.m.set_editor_property("max_world_position_offset_displacement", 6000.0)
    # No two are of quite the same tone.
    own = g.new(unreal.MaterialExpressionComponentMask, -1300, g.down(), r=True, g=False, b=False, a=False)
    g.link(other, "", own, "")
    tone = g.new(unreal.MaterialExpressionConstantBiasScale, -900, g.down(), bias=2.7333, scale=0.3)
    g.link(own, "", tone, "")
    return tone


# The top of a stream at one moment of its flow. Two such, each fading in and out, hide that both start again.
WATER = """struct FTop
{
    float Step(float A, float B, float X) { float T = saturate((X - A) / (B - A)); return T * T * (3.0 - 2.0 * T); }
    // One train of ripples: `Cross` over the others, else along.
    float2 Train(Texture2D N, SamplerState S, float2 At, float2 DX, float2 DY)
    {
        float2 G = Texture2DSampleGrad(N, S, float2(At.x, -At.y), DX, DY).rg;
        return float2(G.x * 2.0 - 1.004, 0.996 - G.y * 2.0);
    }
    float2 Lean(Texture2D N, SamplerState S, float2 U, float2 DX, float2 DY, float K, float Long, float Clock)
    {
        float2 V = float2(K, K * Long);
        float2 A = Train(N, S, U * V + Clock * float2(0.013, 0.021), DX * V, DY * V);
        float2 B = Train(N, S, U.yx * V.yx * 2.3 + float2(0.37, 0.61) + Clock * float2(-0.034, 0.019), DX.yx * V.yx * 2.3, DY.yx * V.yx * 2.3);
        float2 C = Train(N, S, U * V * 5.7 + float2(0.13, 0.29) + Clock * float2(0.055, -0.041), DX * V * 5.7, DY * V * 5.7);
        return A + 0.45 * B.yx + 0.40 * C;
    }
    float Read(Texture2D T, SamplerState S, float2 At, float2 DX, float2 DY) { return Texture2DSampleGrad(T, S, float2(At.x, -At.y), DX, DY).r; }
};
FTop R;
SamplerState S = WhiteSampler;
// How small a water it is: a brook has no waves as long as a river's. Past a half it is a film over a step.
float Small = min(Marks1.y * 2.0, 1.0), Film = max(Marks1.y * 2.0 - 1.0, 0.0);
float Fast = Marks2.x, Long = 1.0 / (1.15 + 0.7 * Fast), W0 = (1.0 + 0.9 * Small) / WhiteMetres, Drop = R.Step(0.55, 0.95, Fast);
float2 DX = UVX * View.MaterialTextureDerivativeMultiply, DY = UVY * View.MaterialTextureDerivativeMultiply, W = W0 * float2(1, Long);
float2 Phase = frac(Time / 2.6 + float2(0, 0.5)), Part = 1.0 - abs(2.0 * Phase - 1.0), Lean = 0;
float Net = 0, Thick = 0;
for (int I = 0; I < 2; I++)
{
    float2 U = float2(UV.x, 1.0 - UV.y - Fast * Speed * ((I == 0 ? Phase.x : Phase.y) - 0.5) * 2.6) + I * float2(0.37, 1.31);
    float Much = I == 0 ? Part.x : Part.y;
    Lean += Much * R.Lean(Ripples, S, U, DX, DY, (1.0 + 1.6 * Small) / RippleMetres, Long, Time);
    Net += Much * (R.Read(White, S, U * W, DX * W, DY * W) * 0.6 + R.Read(White, S, U * W * 2.7 + float2(0.2, 0.7), DX * W * 2.7, DY * W * 2.7) * 0.4);
    BRANCH if (Drop > 0)
    {
        float2 T1 = W0 * float2(0.8, 0.088), T2 = W0 * float2(2.3, 0.253);
        Thick += Much * (R.Read(White, S, U * T1 + float2(0.13, 0.221), DX * T1, DY * T1) * 0.6 + R.Read(White, S, U * T2 + float2(0.57, 0.969), DX * T2, DY * T2) * 0.4);
    }
}
// Two pictures one through the other are flatter than either: as much of it as they lost is given back, so that foam keeps its edge while one goes over into the other.
float Back = 1.0 / sqrt(dot(Part, Part));
Net = 0.42 + (Net - 0.42) * Back; Thick = 0.42 + (Thick - 0.42) * Back; Lean *= Back;
// Only where it breaks: lines of it drawn out down a calm river were scratches on it.
float Much = min(Marks1.x * Foam, 1.0);
float Lies = R.Step(0.0, 0.20, Net * 0.95 + Much * 0.98 - 0.90) * R.Step(0.02, 0.2, Much);
float3 Color = float3(0.84, 0.88, 0.90);
if (Drop > 0)
{
    Lies = lerp(Lies, R.Step(0.02, 0.42, Thick * 1.1 + Much * 0.62 - 0.62), Drop);
    Color *= lerp(1.0, pow(0.50 + 0.50 * R.Step(0.15, 0.75, Thick), float3(1.25, 1.05, 0.95)), Drop);
}
// White on what is under it: clear water, or a film of it, which darkens what it wets and shines.
Foamy = Lies + (1.0 - Lies) * 0.78 * Film;
float White1 = Lies / max(Foamy, 0.001);
Lean *= Ripple * (0.14 + 0.95 * Fast);
Way = normalize(float3(Lean.x, -Lean.y, 1));
// Ripples too small to be seen one by one are a duller mirror, not a smooth one.
float Dot = max(length(UVX), length(UVY));
Rough = lerp(Roughness + (0.05 + 0.22 * R.Step(0.002, 0.10, Dot)) * saturate(Ripple * (0.3 + 2.0 * Fast)), 0.6, Lies);
return lerp(0.012, Color, White1);"""

FALLS = """SamplerState S = WhiteSampler;
float K = 1.0 / WhiteMetres;
float2 U = float2(UV.x, -(1.0 - UV.y - Time * Speed)) * K, DX = UVX * K * View.MaterialTextureDerivativeMultiply, DY = UVY * K * View.MaterialTextureDerivativeMultiply;
float2 G = Texture2DSampleGrad(WhiteN, S, U, DX, DY).rg;
float4 C = Texture2DSampleGrad(White, S, U, DX, DY);
// No two breadths of it are alike.
float Some = Texture2DSampleGrad(White, S, float2(UV.x * K * 0.23 + 0.41, -((1.0 - UV.y - Time * Speed) * K * 0.11 + 0.67)), DX * 0.23, DY * 0.23).a;
float T = saturate((C.a * 1.75 + Marks1.x * 0.80 * min(Foam, 1.5) - 1.94 + 0.62 * Some) / 0.55);
// Where it lies on a step and does not fall it is a thin film with some white in it.
float Lies = saturate((abs(Parameters.TangentToWorld[2].z) - 0.55) / 0.35);
There = T * T * (3.0 - 2.0 * T) * (1.0 - 0.80 * Lies * Lies);
// Under it the step is wet: dark, and smooth.
float Film = 0.55 * Lies * saturate((Some + Marks1.x * 0.5 - 0.35) / 0.35);
float All = There + Film * (1.0 - There), White1 = There / max(All, 0.001);
There = All; Rough = lerp(0.12, 0.5, White1);
Way = normalize(float3((G.x * 2.0 - 1.004) * Ripple, (G.y * 2.0 - 0.996) * Ripple, 1));
return C.rgb * lerp(0.05, 1.0, White1);"""

# The picture of all that is round about, its middle column +Y of the recipe, and the sun's own disc: that not in
# what the sky light and mirrors take in, since the sun shines by itself.
SKY = """float3 D = normalize(-Parameters.CameraVector) * float3(1, -1, 1);
float2 At = float2(frac(atan2(-D.x, -D.y) / 6.2831853), acos(clamp(D.z, -1.0, 1.0)) / 3.14159265);
float3 L = Texture2DSampleLevel(Sky, SkySampler, float2(At.x, clamp(At.y, 0.0005, 0.9995)), 0).rgb;
float Off = length(D - normalize(Sun) * float3(1, -1, 1)), K = saturate((0.0050 - Off) / 0.0007);
return (L + Disc * K * K * (3.0 - 2.0 * K) * (1.0 - saturate(ResolvedView.RenderingReflectionCaptureMask + ResolvedView.RealTimeReflectionCapture))) * Bright;"""


class Graph(object):
    """What the makers below draw with: `new`, `link` and `number` are our_parent's."""
    def __init__(self, m, name, new, link):
        self.m, self.name, self.new, self.link, self.y = m, name, new, link, -1400

    def down(self):
        self.y += 90
        return self.y

    def number(self, name, value):
        return self.new(unreal.MaterialExpressionScalarParameter, -900, self.down(), parameter_name=name, default_value=float(value))

    def color(self, name, value):
        return self.new(unreal.MaterialExpressionVectorParameter, -900, self.down(), parameter_name=name, default_value=unreal.LinearColor(*(list(value) + [1.0])))

    def picture(self, name, kind_="color"):
        S = unreal.MaterialSamplerType
        path, sampler = {"color": ("/Engine/EngineResources/WhiteSquareTexture", S.SAMPLERTYPE_COLOR), "normal": ("/Engine/EngineMaterials/FlatNormal", S.SAMPLERTYPE_NORMAL),
                         "orm": ("/Engine/EngineMaterials/DefaultDiffuse_TC_Masks", S.SAMPLERTYPE_MASKS), "light": ("/Engine/EngineResources/WhiteSquareTexture", S.SAMPLERTYPE_COLOR)}[kind_]
        return self.new(unreal.MaterialExpressionTextureObjectParameter, -900, self.down(), parameter_name=name, texture=load(path, "engine texture"), sampler_type=sampler)

    def uvs(self, at):
        return self.new(unreal.MaterialExpressionTextureCoordinate, -1500, self.down(), coordinate_index=at)

    def over(self, node):
        """How it changes from one pixel to the next, across and down."""
        out = []
        for cls in (unreal.MaterialExpressionDDX, unreal.MaterialExpressionDDY):
            out.append(self.new(cls, -1200, self.down()))
            self.link(node, "", out[-1], "")
        return out

    def world(self):
        """A place in the world, and the same as plain numbers: those of a large world an HLSL node does not take."""
        at = self.new(unreal.MaterialExpressionWorldPosition, -1500, self.down())
        if not hasattr(unreal, "MaterialExpressionTruncateLWC"):
            return at, at
        out = self.new(unreal.MaterialExpressionTruncateLWC, -1300, self.y)
        self.link(at, "", out, "")
        return at, out

    def hlsl(self, code, gives, said, more=(), **inputs):
        """One node of HLSL: `more` are what it gives besides, [(name, numbers)]."""
        kinds = {1: unreal.CustomMaterialOutputType.CMOT_FLOAT1, 3: unreal.CustomMaterialOutputType.CMOT_FLOAT3}
        pins, outs = [], []
        for name in inputs:
            pins.append(unreal.CustomInput())
            pins[-1].set_editor_property("input_name", name)
        for name, many in more:
            outs.append(unreal.CustomOutput())
            outs[-1].set_editor_property("output_name", name)
            outs[-1].set_editor_property("output_type", kinds[many])
        node = self.new(unreal.MaterialExpressionCustom, -300, 0, code=code, inputs=pins, output_type=kinds[gives], additional_outputs=outs, description=said)
        for name, (from_, pin) in inputs.items():
            self.link(from_, pin, node, name)
        return node

    def times(self, a, pin, b, other=""):
        node = self.new(unreal.MaterialExpressionMultiply, 0, self.down())
        self.link(a, pin, node, "A")
        self.link(b, other, node, "B")
        return node

    def copy(self):
        """How much lighter and warmer one of many copies is than the next."""
        light, warm = [self.new(unreal.MaterialExpressionPerInstanceCustomData, -1100, self.down(), data_index=at, const_default_value=1.0) for at in (0, 1)]
        cool = self.new(unreal.MaterialExpressionConstantBiasScale, -900, self.down(), bias=-2.0, scale=-1.0)  # 2 - warm
        self.link(warm, "", cool, "")
        two = self.new(unreal.MaterialExpressionAppendVector, -800, self.down())
        one = self.new(unreal.MaterialExpressionConstant, -900, self.down(), r=1.0)
        self.link(warm, "", two, "A")
        self.link(one, "", two, "B")
        three = self.new(unreal.MaterialExpressionAppendVector, -700, self.down())
        self.link(two, "", three, "A")
        self.link(cool, "", three, "B")
        return self.times(three, "", light)

    def onto(self, node, pin, prop):
        if not edit.connect_material_property(node, pin, prop):
            say("wrong", "%s: nothing of its %s goes into %s in this engine" % (self.name, pin or "first", prop))


def grow_cover(g):
    P = unreal.MaterialProperty
    (at, world), uv = g.world(), g.uvs(0)
    (x, y), (ux, uy) = g.over(at), g.over(uv)
    pins = {"World": world, "AcrossX": x, "AcrossY": y, "Facing": g.new(unreal.MaterialExpressionVertexNormalWS, -1500, g.down()),
            "UV": uv, "UVX": ux, "UVY": uy, "Marks1": g.uvs(1), "Marks2": g.uvs(2), "Copy": g.copy()}
    for at, coat in enumerate(COATS):
        for name, kind_ in (("BC", "color"), ("N", "normal"), ("ORM", "orm")):
            pins[coat + name] = g.picture(coat + name, kind_)
        for name, value in A_COAT[:3] if at == 0 else A_COAT:
            pins[coat + name] = g.number(coat + name, 2.0 if at == 0 and name == "Metres" else value)
        pins[coat + "Mean"] = g.color(coat + "Mean", (0.3, 0.3, 0.3))
    for name, value in A_COVER:
        pins[name] = g.number(name, value)
    # Rings on puddles come and go.
    pins["Clock"] = g.times(g.new(unreal.MaterialExpressionTime, -1700, g.down()), "", g.number("RingsEachSecond", 1.6))
    pins["Stain"], pins["Tint"] = g.color("Stain", (0.07, 0.06, 0.05)), g.color("Tint", (1, 1, 1))
    # It gives the way it faces in the world: it lies on by that, whichever way the mesh's UVs go.
    g.m.set_editor_property("tangent_space_normal", False)
    node = g.hlsl(cover_code(), 3, "What lies on it, by how it faces", (("Rough", 1), ("Way", 3)), **dict((name, (e, "")) for name, e in pins.items()))
    g.onto(node, "", P.MP_BASE_COLOR)
    g.onto(node, "Rough", P.MP_ROUGHNESS)
    g.onto(node, "Way", P.MP_NORMAL)


def grow_plant(g):
    M, P = unreal.MaterialShadingModel, unreal.MaterialProperty
    marks, color, other = g.uvs(2), g.color("Color", (0.1, 0.15, 0.02)), g.color("Other", (0.16, 0.19, 0.03))
    own, moves = [g.new(unreal.MaterialExpressionComponentMask, -1300, g.down(), r=at == 0, g=at == 1, b=False, a=False) for at in (0, 1)]
    for node in (own, moves):
        g.link(marks, "", node, "")
    # Each leaf lies between two colours, by its own number.
    between = g.new(unreal.MaterialExpressionLinearInterpolate, -500, g.down())
    for a, onto in ((color, "A"), (other, "B"), (own, "Alpha")):
        g.link(a, "", between, onto)
    # Needles and veins are a picture on it, which says too where a strip of needles is not; without one it is white and whole.
    S = unreal.MaterialSamplerType
    leaf, lies = [g.new(unreal.MaterialExpressionTextureSampleParameter2D, -900, g.down(), parameter_name=name, texture=load(path, "engine texture"), sampler_type=kind_)
                  for name, path, kind_ in (("LeafMap", "/Engine/EngineResources/WhiteSquareTexture", S.SAMPLERTYPE_COLOR), ("LeafWay", "/Engine/EngineMaterials/FlatNormal", S.SAMPLERTYPE_NORMAL))]
    for node in (leaf, lies):
        g.link(g.uvs(0), "", node, "UVs")
        # A picture made small runs its needles together: one step finer than the engine would take, whose own smoothing over time stills it.
        node.set_editor_property("mip_value_mode", unreal.TextureMipValueMode.TMVM_MIP_BIAS)
        node.set_editor_property("const_mip_value", -1)
    drawn = g.new(unreal.MaterialExpressionMultiply, -400, g.down())
    g.link(between, "", drawn, "A")
    g.link(leaf, "RGB", drawn, "B")
    g.onto(leaf, "A", P.MP_OPACITY_MASK)
    g.onto(lies, "RGB", P.MP_NORMAL)
    # Deep in a crown, and at a fern's foot, it is dark: the mesh says how shut in each place of it is.
    shut = g.new(unreal.MaterialExpressionComponentMask, -1300, g.down(), r=False, g=True, b=False, a=False)
    g.link(g.uvs(1), "", shut, "")
    dark = g.new(unreal.MaterialExpressionLinearInterpolate, -500, g.down(), const_a=1.0)
    g.link(g.number("Deep", 0.22), "", dark, "B")
    g.link(shut, "", dark, "Alpha")
    face = g.times(g.times(drawn, "", g.copy()), "", dark)
    g.m.set_editor_property("two_sided", True)
    # Cut hard. Dithered, far firs stand bare, since what covers a tenth of a pixel is left out nine times of ten.
    g.m.set_editor_property("dither_opacity_mask", False)
    g.m.set_editor_property("shading_model", M.MSM_TWO_SIDED_FOLIAGE)
    g.onto(g.times(face, "", g.number("Front", 0.6)), "", P.MP_BASE_COLOR)
    g.onto(g.times(face, "", g.number("Through", 0.45)), "", P.MP_SUBSURFACE_COLOR)
    g.onto(g.number("Roughness", 0.55), "", P.MP_ROUGHNESS)
    # A sheet with needles on it would mirror the sky as one pane, and white: each needle looks another way.
    g.onto(g.number("Shine", 0.18), "", P.MP_SPECULAR)
    wind = g.hlsl(WIND, 3, "Wind", World=(g.world()[1], ""), Time=(g.new(unreal.MaterialExpressionTime, -900, g.down()), ""), Much=(moves, ""), Own=(own, ""), Sway=(g.number("Sway", 0.0), ""), Wind=(g.number("Wind", 1.0), ""))
    g.onto(wind, "", P.MP_WORLD_POSITION_OFFSET)
    # How far wind may take it: Nanite would else cut off what goes out of its box.
    g.m.set_editor_property("max_world_position_offset_displacement", 60.0)


def moving(g):
    uv = g.uvs(0)
    ux, uy = g.over(uv)
    out = {"UV": uv, "UVX": ux, "UVY": uy, "Marks1": g.uvs(1), "Time": g.new(unreal.MaterialExpressionTime, -900, g.down())}
    for name, value in (("WhiteMetres", 2.5), ("Ripple", 1.0), ("Foam", 1.0), ("Speed", 1.6)):
        out[name] = g.number(name, value)
    out["White"] = g.picture("White")
    return out


def grow_water(g):
    M, P = unreal.MaterialShadingModel, unreal.MaterialProperty
    pins = moving(g)
    pins.update(Roughness=g.number("Roughness", 0.04), Marks2=g.uvs(2), RippleMetres=g.number("RippleMetres", 4.0), Ripples=g.picture("Ripples", "normal"))
    node = g.hlsl(WATER, 3, "Ripples and foam, down its UVs", (("Foamy", 1), ("Rough", 1), ("Way", 3)), **dict((name, (e, "")) for name, e in pins.items()))
    # The node first: without it the engine says at once that this way of shading does not compile.
    deep = g.new(unreal.MaterialExpressionSingleLayerWaterMaterialOutput, 0, 900)
    for name, value, names in (("Scatter", (0.0005, 0.0008, 0.0008), ("ScatteringCoefficients", "Scattering Coefficients (1/cm)", "Scattering Coefficients")),
                               ("Absorb", (0.004, 0.0015, 0.002), ("AbsorptionCoefficients", "Absorption Coefficients (1/cm)", "Absorption Coefficients"))):
        it = g.color(name, value)
        if not any(edit.connect_material_expressions(it, "", deep, pin) for pin in names):
            say("wrong", "%s: %s goes into no pin of SingleLayerWaterMaterialOutput in this engine" % (g.name, name))
    g.m.set_editor_property("shading_model", M.MSM_SINGLE_LAYER_WATER)
    g.onto(node, "", P.MP_BASE_COLOR)
    g.onto(node, "Foamy", P.MP_OPACITY)  # how much of a dry thing lies on the water
    g.onto(node, "Way", P.MP_NORMAL)
    g.onto(node, "Rough", P.MP_ROUGHNESS)
    g.onto(g.new(unreal.MaterialExpressionConstant, 100, g.down(), r=0.25), "", P.MP_SPECULAR)


def grow_falls(g):
    M, P = unreal.MaterialShadingModel, unreal.MaterialProperty
    pins = moving(g)
    pins["WhiteN"] = g.picture("WhiteN", "normal")
    node = g.hlsl(FALLS, 3, "Threads of falling water", (("There", 1), ("Way", 3), ("Rough", 1)), **dict((name, (e, "")) for name, e in pins.items()))
    g.m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    g.m.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
    g.m.set_editor_property("translucency_pass", unreal.MaterialTranslucencyPass.MTP_BEFORE_DOF)
    g.m.set_editor_property("two_sided", True)
    g.m.set_editor_property("shading_model", M.MSM_TWO_SIDED_FOLIAGE)
    # Light goes through it as well as back from it.
    for much, onto in ((0.50, P.MP_BASE_COLOR), (0.34, P.MP_SUBSURFACE_COLOR)):
        g.onto(g.times(node, "", g.new(unreal.MaterialExpressionConstant, -100, g.down(), r=much)), "", onto)
    g.onto(node, "There", P.MP_OPACITY)
    g.onto(node, "Way", P.MP_NORMAL)
    g.onto(node, "Rough", P.MP_ROUGHNESS)


def grow_sky(g):
    g.m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    g.m.set_editor_property("two_sided", True)
    g.m.set_editor_property("is_sky", True)
    node = g.hlsl(SKY, 3, "All that is round about", Sky=(g.picture("Sky", "light"), ""), Sun=(g.color("Sun", (0, 0, 1)), ""), Disc=(g.color("Disc", (0, 0, 0)), ""), Bright=(g.number("Bright", 1.0), ""))
    g.onto(node, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)


GROWS = {"Cover": grow_cover, "Plant": grow_plant, "Water": grow_water, "Falls": grow_falls, "Sky": grow_sky}


def grown_mesh(mesh, facts):
    """What a mesh of a place needs besides, the first time: leaves that keep their mass when Nanite thins them, and
    water whose UVs, metres along a whole stream, are not rounded to centimetres and more."""
    kinds = set((m.get("special") or {}).get("kind") for m in facts["materials"])
    by = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    if "Plant" in kinds:
        n = mesh.get_editor_property("nanite_settings")
        if n.get_editor_property("enabled"):
            for key, value in (("shape_preservation", lambda: unreal.NaniteShapePreservation.PRESERVE_AREA), ("preserve_area", lambda: True)):
                if has(n, key):
                    n.set_editor_property(key, value())
                    by.set_nanite_settings(mesh, n, True)
                    break
    # So are those a tile of threads lies by (relay-art's `fine`): half a millimetre, metres from where they begin.
    if kinds & {"Water", "Falls", "Decal", "DecalGlow"} or any((m.get("grain") or {}).get("second") for m in facts["materials"]):
        build = by.get_lod_build_settings(mesh, 0)
        build.set_editor_property("use_full_precision_u_vs", True)
        by.set_lod_build_settings(mesh, 0, build)
