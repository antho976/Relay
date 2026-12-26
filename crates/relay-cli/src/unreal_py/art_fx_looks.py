# How a recipe's effects (relay-art's `effect("Orb", "orb")`) look in the game: one material for each thing they are
# made of, under /Game/Relay, drawn here node by node. What burns in them is the render's own arithmetic, over the
# pictures the export brings beside them (T_FX_*). Runs before art_fx.py and import_art.py and uses the latter's words.
#
# Every one takes its colours from the particle, so that one material does for all effects: Particle Color is what most
# of it is (its alpha how much of it is there now), Dynamic Parameter 0 the core and how bright, 1 the edge and a number
# by chance, 2 what the kind needs. They are unlit and give their light through the eye's own exposure: a glow of 1
# looks the same in a cave and at noon.

FX = "/Game/Relay/"
FX_WIRED = "16"  # raised when how the nodes below are put together changes; the code in them is counted by itself

# Before the code of each: colours by heat, as fx/glow.rs `heat`; a way folded onto a square, as fx/noise.rs `Skin`.
FX_WORDS = """struct FFx {
  float3 C, M, E;
  float S(float a, float b, float x) { float t = saturate((x - a) / (b - a)); return t * t * (3 - 2 * t); }
  float3 Heat(float h) {
    h = clamp(h, 0, 2.5);
    float a = S(0.05, 0.5, h), b = S(0.55, 1.05, h), low = h * 0.9;
    float3 c = E * low + (M * (0.35 + h * 1.35) - E * low) * a * min(h * 2, 1);
    return c + (C * 3.2 * h * h - c) * b;
  }
  float Lit(float x) { return x * x * 4; }
  float3 Lit3(float3 x) { return x * x * 4; }
  float Of(float x) { return (x - 0.5) / 0.35; }
  float2 Fold(float3 d) {
    d /= max(abs(d.x) + abs(d.y) + abs(d.z), 1e-6);
    float2 p = d.z >= 0 ? d.xy : (1 - abs(d.yx)) * float2(d.x >= 0 ? 1 : -1, d.y >= 0 ? 1 : -1);
    return p * 0.5 + 0.5;
  }
  float3 Turn(float3 q, float a, int k) {
    float s, c; sincos(a, s, c);
    return k == 0 ? float3(q.x * c - q.y * s, q.x * s + q.y * c, q.z) : k == 1 ? float3(q.x, q.y * c - q.z * s, q.y * s + q.z * c) : float3(q.x * c + q.z * s, q.y, q.z * c - q.x * s);
  }
};
FFx X; X.C = Core.rgb; X.M = Main.rgb; X.E = Edge.rgb;
float Glow = Core.a * Main.a, Luck = Edge.a;
"""

# A ball looked at by the ray through this pixel. P: from its middle; Eye: from its middle to the eye; More: its radius
# in cm, how wild, how fast, its rims.
FX_ORB = """float3 W = normalize(Eye), p = P / More.x, side = p - dot(p, W) * W;
float off = length(side), px = max(fwidth(off), 1e-4), wild = More.y, t = Clock * More.z, lod = log2(max(px * 260, 1)), hides = 0;
// As it is seen from here: aside and up. All of it goes one way round, and out as it does.
float3 along = normalize(float3(W.y, -W.x, 0) + float3(1e-4, 0, 0)), high = W.yzx * along.zxy - W.zxy * along.yzx;
float2 at = float2(dot(side, along), dot(side, high)); float round_ = atan2(at.y, at.x);
float there = saturate((Behind - Ahead) / (0.1 * More.x) + 0.5), on_ = 1 / max(off, 1e-3);
// It is no glass ball: its outline heaves and is pulled out here and there, slowly, as something thick that turns.
float bent = 0.030 * X.Of(Texture2DSampleLevel(Flow, FlowSampler, at * on_ * 0.13 + float2(t * 0.020, Luck), 1).g) + 0.012 * X.Of(Texture2DSampleLevel(Flow, FlowSampler, at * on_ * 0.42 + float2(Luck, t * 0.034), 1).r) - 0.012;
float body = saturate((0.945 + bent - off) / max(px * 1.5, 0.012));
float3 sum = 0;
if (off < 0.96) {
  // Dense and dark, with what is hot in it seen through where it tears: three skins of it, the inner ones faster.
  static const float3 Size = float3(0.95, 0.74, 0.5), Front = float3(0.55, 0.8, 1.0), Spin = float3(0.8, 1.3, 2.1);
  [loop] for (int k = 0; k < 3; k++) {
    float s = Size[k]; if (off >= s) continue;
    float z = sqrt(s * s - off * off), edge = saturate(z / s * 3);
    float3 q = X.Turn((side + W * z) / s, t * 0.8 * Spin[k] + k * 2.1 + Luck * 6.28, 0);
    float3 air = float3(Texture2DSampleLevel(Flow, FlowSampler, q.xy * 0.16 + t * 0.021, 0).rg, Texture2DSampleLevel(Flow, FlowSampler, q.zx * 0.16 - t * 0.017, 0).r) - 0.5;
    float a = frac(t * 0.35 + k * 0.37), b = frac(a + 0.5), w = X.S(0.2, 0.8, abs(2 * a - 1));
    float4 v = lerp(Texture2DSampleLevel(Skin, SkinSampler, X.Fold(normalize(q + air * (a - 0.5) * 1.1 * wild)), lod), Texture2DSampleLevel(Skin, SkinSampler, X.Fold(normalize(q.yzx + air.yzx * (b - 0.5) * 1.1 * wild)), lod), w);
    float torn = X.S(0.15, 0.95, X.Of(v.r) + 0.5 * X.Lit(v.b) - 0.35 * v.g);
    sum += X.Heat(0.02 + 0.70 * torn * torn + 0.9 * X.Lit(v.b) * torn) * Front[k] * edge * (1 - hides);
    hides = 1 - (1 - hides) * (1 - 0.55 * edge * (1 - torn));
  }
  // Its heart: small, white and sharp, drawn by numbers alone, so that no pixel of a picture is in it; and threads that beat out of it.
  float pulse = 1 + 0.10 * sin(t * 5.1) * sin(t * 3.3), rag = off / pulse * (1 + 0.05 * sin(round_ * 3 + t * 2.1) + 0.06 * sin(round_ * 7 - t * 3.4 + 1) + 0.025 * sin(round_ * 16 + t * 5.2));
  float heart = X.S(0.140, 0.070, rag), thread = pow(saturate(0.5 + 0.5 * sin(round_ * 7 + 3 * sin(round_ * 2 + t) + 9 * off - t * 4)), 14) + pow(saturate(0.5 + 0.5 * sin(round_ * 5 - 2 * sin(round_ * 3 - t * 0.7) + 13 * off - t * 5)), 18);
  float shows = saturate((Behind - Ahead) / (0.3 * More.x) + 0.5) * (1 - 0.35 * hides * (1 - heart));
  sum = lerp(sum, lerp(X.C, 1, 0.8) * 9, heart * shows) + shows * (lerp(X.C, 1, 0.25) * 4.5 * exp(-pow(rag / 0.135, 2)) + X.C * 1.5 * exp(-pow(rag / 0.21, 2)) + X.M * 0.9 * exp(-pow(off / 0.36, 2)) + lerp(X.C, X.M, 0.5) * thread * 0.9 * exp(-pow(off / 0.36, 2)));
}
// Its skin seen along: a line that swells, thins and goes out as it is torn, and a fainter one within; and hoops that came off it.
float lit = X.Of(Texture2DSampleLevel(Flow, FlowSampler, at * on_ * 0.10 + float2(Luck, t * 0.03), 1).b) + 0.55 * X.Of(Texture2DSampleLevel(Flow, FlowSampler, at * on_ * 0.31 + float2(t * 0.05, Luck), 1).r);
lit = 0.05 + 1.5 * pow(saturate(0.42 + 0.42 * lit), 2.6);
float line_ = max(0.003 + 0.012 * lit, px * 0.8), y = (off - 0.955 - bent) / line_, in_ = (off - 0.90 - bent * 1.4) / (line_ * 1.6);
sum += (X.Heat(0.95) * exp(-y * y) * 1.2 + X.Heat(0.45) * (0.5 * exp(-in_ * in_) + (off < 0.955 ? 0.55 * exp((off - 0.955) / 0.05) : 0))) * lit * there;
[loop] for (int j = 1; j < min(int(More.w), 4); j++) {
  float rough = X.Of(Texture2DSampleLevel(Flow, FlowSampler, at / max(off, 1e-3) * (0.07 + 0.012 * j) + float2(j * 0.293 + Luck, t * 0.012), 1).r) * (0.012 + 0.04 * j);
  float wide = max(0.005, px * 0.7), d = (off - (0.99 + 0.035 * j + rough * min(wild, 1.4))) / wide;
  sum += X.Heat(0.6) * exp(-d * d) * 0.005 / wide * lit * lit * there / (1 + 0.5 * j);
}
// Wisps that leave it, thin as smoke from a wick, one way round and out: ridges of the air, drawn long. There is no edge to them.
if (off > 0.9) {
  float far = log(max(off, 0.9) / 0.93), veil = 0, wisp = 0;
  [loop] for (int m = 0; m < 3; m++) {
    float turn = round_ - (1.5 + 0.35 * m) * far + t * (0.55 + 0.12 * m) + m * 2.4 + Luck * 6.28; float2 c; sincos(turn, c.y, c.x);
    float2 o = c * (0.10 + 0.035 * m) * (1 + 0.55 * far) + float2(0.31 * m, 0.17 * m - t * 0.018);
    float4 n = Texture2DSampleLevel(Flow, FlowSampler, o + (Texture2DSampleLevel(Flow, FlowSampler, o * 2.3 + t * 0.013, 1).gr - 0.5) * 0.05 * wild, 0);
    float ridge = 1 - saturate(abs(X.Of(n.r) + 0.45 * X.Of(n.g)) / (0.10 + 0.22 * far)), reach = (0.22 + 0.34 * saturate(0.5 + 0.7 * X.Of(n.b))) * sqrt(wild) * (0.6 + 0.4 * frac(More.w) * 2);
    float dies = exp(-far / (reach * 0.55)) * (1 - X.S(1.7, 2.15, off));
    wisp += ridge * ridge * dies; veil += saturate(0.45 + 0.6 * X.Of(n.r)) * dies * dies;
  }
  float out_ = X.S(0.9, 0.98, off) * there;
  float many_ = saturate(frac(More.w) * 4);
  wisp *= many_; veil *= many_;
  sum += (X.Heat(0.62) * wisp * 0.62 + X.E * veil * 0.30) * out_ + X.E * 0.28 * exp(-far / 0.22) * out_ * (1 - X.S(1.5, 2.15, off));
  hides = max(hides, 0) + (1 - body) * saturate(0.9 * wisp + 0.22 * veil) * out_;
}
hides = lerp(saturate(hides), 1, body * 0.985);
return float4(sum * Glow, saturate(hides) * lerp(there, 1, body) * saturate(Main.a));"""

# A ball of cells. More: radius, how wild, how fast, how much strikes it by itself. Hit: from where it was struck last
# (its way out from the middle), and how many seconds ago.
FX_SHIELD = """float3 W = normalize(Eye), p = P / More.x, side = p - dot(p, W) * W;
float off = length(side), px = max(fwidth(off), 1e-4), t = Clock * More.z;
float3 sum = 0;
if (off < 1) {
  float z = sqrt(1 - off * off), rim = pow(1 - z, 3), lod = log2(max(px * 260, 1));
  [loop] for (int back = 0; back < 2; back++) {
    float gap = Behind - (Ahead + (back ? z : -z) * More.x), on = saturate(gap / (0.01 * More.x) + 1) * (back ? 0.45 : 1);
    if (on <= 0) continue;
    float3 q = side + W * (back ? -z : z);
    float4 v = Texture2DSampleLevel(Cells, CellsSampler, X.Fold(q), lod);
    float edge = v.r * 0.5, thin = max(0.05, px * 5), cloud = X.Of(Texture2DSampleLevel(Flow, FlowSampler, q.xy * 0.1 + q.zz * 0.04 - float2(0, t * 0.012), 1).r), c = X.S(-0.7, 0.9, cloud);
    float line_ = (exp(-pow(edge / thin, 2)) * 0.05 / thin + 0.16 * exp(-pow(edge / 0.22, 2))) * v.a;
    // Which of sixteen sorts a cell is, whatever the compression made of it; it lights up in its own time.
    float sort = floor(Texture2DSampleLevel(Cells, CellsSampler, X.Fold(q), 0).g * 16), cell = X.S(0.8, 0.97, 0.5 + 0.5 * sin(6.2832 * (frac(sort * 0.618) + t * (0.1 + 0.2 * frac(sort * 0.381))))) * v.a;
    float hit = 0, hurt = 0;
    [loop] for (int i = 0; i < min(int(More.w), 4) + 1; i++) {
      // The first is what the game says; the rest come by themselves.
      float age = i ? frac(t * 0.42 + i * 0.317) : Hit.w / 1.1, n = floor(t * 0.42 + i * 0.317) + i * 7.3 + Luck * 31;
      // Off to one side of what stands in it and not before its face.
      float3 a = frac(sin(float3(n * 12.99, n * 78.23, n * 37.7)) * 43758.5) * 2 - 1, right = normalize(cross(W, float3(0, 0, 1)) + 1e-4);
      a -= W * dot(a, W); a = normalize(float3(a.xy, a.z * 0.45) + right * (frac(n * 0.377) < 0.5 ? -0.5 : 0.5));
      float3 h = i ? normalize(W * 0.62 + a * 0.85) : Hit.xyz;
      if (age < 0 || age >= 1 || dot(h, h) < 0.5) continue;
      float far = acos(clamp(dot(q, normalize(h)), -1, 1)), front = 0.12 + 1.5 * pow(age, 0.7), k = pow(1 - age, 2) * (i ? 1 : 1.8);
      hurt += k * exp(-pow(far / (0.22 + 0.34 * sqrt(age)), 2));
      hit += k * (exp(-pow((far - front) / 0.06, 2)) + 0.45 * exp(-pow((far - front * 0.8) / 0.12, 2)) + 1.3 * exp(-far * far / 0.02 / (0.3 + age)) * pow(1 - age, 2));
    }
    // All but clear where one looks straight through it: its pattern is seen at its rim and where it is struck. It thins
    // out before what it goes into, and is brighter there in shreds, so that it ends nowhere in a line.
    float flow = X.S(0.05, 0.6, X.Of(Texture2DSampleLevel(Flow, FlowSampler, q.yx * 0.06 + q.zz * 0.09 - float2(0, t * 0.02) + 0.37, 1).r));
    float deep = max(gap, 0) / More.x, ends = 0.2 + 0.8 * X.S(0, 0.16, deep), along = min(1 / max(z, 0.22), 2.5);
    hurt = min(hurt, 1);
    // It clears where one looks straight in, and before what stands in it; light streams up and round in it at its sides.
    float open_ = X.S(0.08, 0.34, 1 - z) * (back ? 1 : 0.3 + 0.7 * X.S(0.95, 1.7, deep)), stream = X.S(0.16, 0.75, 1 - z) * flow * (0.25 + 0.75 * c) * ends;
    hit *= 0.06 + 0.94 * open_;
    float show = min(X.S(0.35, 0.95, 1 - z) * (0.3 + 0.7 * c) + hurt * hurt * open_ * (0.3 + 0.7 * c), 1.2) * ends;
    sum += X.E * on * stream * 0.3 + X.M * on * (0.002 + 0.07 * stream + (0.03 + 0.1 * cell) * show * (0.3 + c)) * along + X.Heat(0.55) * on * line_ * show * (0.55 + 0.7 * rim + 0.35 * cell)
         + X.Heat(0.5) * on * rim * ends * (0.2 + 0.75 * c * c) + X.Heat(0.8) * on * hit * (0.2 + 1.3 * line_)
         + X.Heat(0.7) * (back ? 0.4 : 1) * (1.3 * exp(-pow(deep / 0.014, 2)) * c * c + 0.26 * exp(-pow(deep / 0.07, 2)) * (0.2 + c * flow));
  }
}
float there = saturate((Behind - Ahead) / (0.1 * More.x) + 0.5), wide = max(0.0035, px * 0.7);
sum += (X.Heat(0.85) * 1.5 * exp(-pow((off - 0.998) / wide, 2)) * 0.0035 / wide + X.M * 0.22 * exp(-abs(off - 0.998) / 0.025) * (1 - X.S(1.04, 1.1, off))) * there;
return float4(sum * Glow, 0);"""

# Along a ribbon UV.x from its start to its end, UV.y across. More: how many times as long as wide, how wild, how fast,
# how many threads. The ribbon is Wide times as wide as the thing.
FX_BEAM = """float s = UV.x, y0 = (UV.y * 2 - 1) * 2.4, slim = More.x, wild = More.y, t = Clock * More.z, px = max(fwidth(y0), 1e-4);
float ends_ = X.S(0, 0.12, s) * X.S(0, 0.12, 1 - s), tip = X.S(0, 0.03, s) * X.S(0, 0.03, 1 - s), thins = 1 - 0.45 * s;
float shake = 1 + 0.12 * wild * X.Of(Texture2DSampleLevel(Flow, FlowSampler, float2(t * 0.9 + Luck, 0.3), 0).a);
float wave = (0.8 + 0.2 * X.Of(Texture2DSampleLevel(Flow, FlowSampler, float2(s * slim * 0.02 - t * 0.11, Luck), 1).r)) * shake;
float y = y0 - X.Of(Texture2DSampleLevel(Flow, FlowSampler, float2(s * slim * 0.014 + Luck, t * 0.05), 1).r) * 0.14 * ends_ * wild;
#define LINE(w) (exp(-pow(y / max(w, px * 0.6), 2)) * w / max(w, px * 0.6))
float3 sum = X.E * 0.26 * wave * thins * exp(-pow(y / 1.5, 2)) * (1 - X.S(1.9, 2.4, abs(y0))) + X.M * 0.34 * wave * thins * LINE(0.42);
sum += X.Heat(0.85) * 1.4 * wave * thins * LINE(0.16) + X.C * 7 * wave * thins * LINE(0.06);
// Threads that wind round it, two sheaves that go at their own speeds, and wide veils; the picture is 4 long to 1 across.
float2 g = float2(s * slim / 5.2, y / (0.5 + 0.75 * ends_ + 0.05) / 2.3 + 0.5);
float jig = X.Of(Texture2DSampleLevel(Flow, FlowSampler, float2(s * slim * 0.09, t * 0.13 + Luck), 1).g) * 0.03 * wild;
float a = X.Lit(Texture2DSample(Threads, ThreadsSampler, g * float2(1, 1) + float2(-t * 0.55, jig)).r), b = X.Lit(Texture2DSample(Threads, ThreadsSampler, float2(g.x * 0.73, 1 - g.y) + float2(-t * 0.38 + 0.37, jig)).g);
float veil = X.Lit(Texture2DSample(Threads, ThreadsSampler, float2(g.x * 0.31 - t * 0.1, y0 / 4.4 + 0.5)).b);
float in_ = step(abs(g.y - 0.5), 0.5) * tip;
sum += (X.Heat(0.42 + 0.35 * a) * a + X.Heat(0.42 + 0.35 * b) * b) * 1.5 * More.w * shake * in_ + X.Heat(0.36) * veil * 0.75 * More.w * tip * thins * (1 - X.S(1.9, 2.4, abs(y0)));
return float4(sum * Glow * saturate((Behind - Ahead) / 12), 0);"""

FX_STREAM = """float s = UV.x, y0 = (UV.y * 2 - 1) * 2.0, slim = More.x, wild = More.y, t = Clock * More.z;
float wide = (0.35 + 0.65 * X.S(0, 0.3, s)) * (1 - 0.45 * X.S(0.7, 1, s)), e = X.S(0, 0.1, s) * X.S(0, 0.12, 1 - s), hot = exp(-s * 3.2);
float sway = X.Of(Texture2DSampleLevel(Flow, FlowSampler, float2(s * slim * 0.028 - t * 0.03, Luck), 1).r) * 0.3 * wild;
float y = y0 / wide - sway * 0.8, px = max(fwidth(y), 1e-4);
float3 sum = X.E * 0.24 * e * exp(-pow(y / 0.95, 2));
// Its body: soft strands that go over and under each other, hot where it begins.
[loop] for (int i = 0; i < 4; i++) {
  float at = 0.34 * cos(i * 1.7 + s * slim * (0.5 + 0.13 * i) + X.Of(Texture2DSampleLevel(Flow, FlowSampler, float2(s * slim * 0.03 + i * 0.23, t * 0.03), 1).g));
  float run = X.S(-0.55, 0.6, X.Of(Texture2DSampleLevel(Flow, FlowSampler, float2(s * slim * 0.032 - t * 0.12, i * 0.31 + Luck), 1).r));
  float w = 0.13, thin = max(0.036, px * 0.7);
  sum += (X.Heat(0.32 + 0.4 * hot + 0.2 * run) * (0.2 + 0.4 * run + 0.5 * hot) * exp(-pow((y - at) / w, 2)) + X.Heat(0.7 + 0.3 * hot) * (0.25 + 1.1 * run + 1.6 * hot) * exp(-pow((y - at * 0.8) / thin, 2)) * 0.036 / thin) * X.S(0, 0.02, s) * X.S(0, 0.12, 1 - s);
}
float2 g = float2(s * slim / 5.2, y / 2.5 + 0.5);
float a = X.Lit(Texture2DSample(Threads, ThreadsSampler, g + float2(-t * 0.23, 0)).r), b = X.Lit(Texture2DSample(Threads, ThreadsSampler, float2(g.x * 0.8 - t * 0.33 + 0.4, 1 - g.y)).g), c = X.Lit(Texture2DSample(Threads, ThreadsSampler, float2(g.x * 0.55 - t * 0.17 + 0.7, (g.y - 0.5) * 0.7 + 0.5)).r);
float in_ = step(abs(g.y - 0.5), 0.5);
sum += (X.Heat(0.3 + 0.4 * a) * a + X.Heat(0.3 + 0.4 * b) * b + X.Heat(0.25 + 0.3 * c) * c * 0.7) * 1.25 * More.w * in_ * e;
return float4(sum * Glow * saturate((Behind - Ahead) / 12), 0);"""

# UV.y from the hand to the point; More.x: how long ago it was drawn, 0 to 1; More.y: whether it moves at all.
FX_TRAIL = """float x = saturate(More.x), v = saturate(UV.y + 0.06 * x * x);
float2 far = float2(0.21 + 0.03 * Luck, v);
float stroke = X.Lit(Texture2DSample(Threads, ThreadsSampler, float2(x * 0.7, v)).a) * (0.1 + 0.9 * pow(v, 1.7)), long_ = 0.45 + 0.55 * max(Texture2DSample(Threads, ThreadsSampler, float2(0.37, v)).a, v * v);
float left = saturate(1 - x / long_), px = max(fwidth(UV.y), 1e-4);
float3 sum = X.Heat(0.95 * left * (0.45 + 0.55 * v) + 0.1) * 1.6 * stroke * pow(left, 1.5);
float lit = pow(1 - x, 2.2), thin = max(0.0045 * (1.3 - x), px * 0.7), d = (1 - UV.y - 0.02);
sum += X.C * 5.5 * lit * exp(-pow(d / thin, 2)) * 0.0045 / thin * 1.3 + X.M * 0.9 * lit * exp(-pow(d / 0.03, 2));
return float4(sum * Glow * More.y * X.S(0, 0.015, UV.y) * saturate((Behind - Ahead) / 6), 0);"""

# One of the four bolts of the picture, or its other side: More.x says which.
FX_BOLT = """float n = floor(More.x * 15.99), k = fmod(n, 4);
float2 q = float2(UV.y, UV.x); q.y = n >= 8 ? 1 - q.y : q.y; q = clamp(q, 0.002, 0.998);
float3 c = X.Lit3(Texture2DSample(Bolts, BoltsSampler, (q + float2(fmod(k, 2), floor(k / 2))) * 0.5).rgb);
return float4((X.C * c.r * 2.2 + X.M * c.g + X.E * c.b / 3) * Glow * saturate((Behind - Ahead) / 12), 0);  // its edge is kept three times as bright"""

# Seen from its front, UV (0, 0) its upper left. More: how wild, how fast.
FX_RING = """float2 p = (UV - 0.5) * 2.12; float r = length(p), t = Clock * More.y, wild = More.x, turn = 0.38 * t, ang = atan2(p.y, p.x) / 6.28318;
#define SWEEP(way) (0.45 + 0.75 * exp(-3.2 * frac(ang + t * (way))) + 0.2 * wild * X.Of(Texture2DSampleLevel(Flow, FlowSampler, p * 0.09 + t * 0.011, 1).r))
float one = SWEEP(0.25), two = SWEEP(-0.2);
float s, c; sincos(turn, s, c);
float2 a = mul(float2x2(c, -s, s, c), p) / 2.12 + 0.5, b = mul(float2x2(c, s, -s, c), p) / 2.12 + 0.5;
float runes = X.Lit(Texture2DSample(Signs, SignsSampler, a).r), star = X.Lit(Texture2DSample(Signs, SignsSampler, b).g), hoops = X.Lit(Texture2DSample(Signs, SignsSampler, UV).b), marks = X.Lit(Texture2DSample(Signs, SignsSampler, b).a);
float gutter = X.S(-0.1, 0.6, X.Of(Texture2DSampleLevel(Flow, FlowSampler, (a - 0.5) * 0.4 + 0.07 * t, 1).g));
runes *= 0.45 + 0.75 * gutter + 0.35 * one; star *= 0.55 + 0.6 * X.S(0.2, 1, sin(6.28318 * (r * 1.3 - t * 0.5))); hoops *= lerp(one, two, 0.4); marks *= two;
float all = runes + star * 0.9 + hoops * 1.3 + marks;
float3 sum = X.M * all * 1.15 + X.C * X.S(0.5, 1.6, all) * all * 0.9 + X.M * (0.42 * one * exp(-pow((r - 0.97) / 0.075, 2)) + 0.16 * two * exp(-pow((r - 0.8) / 0.16, 2)));
return float4(sum * Glow * (1 - X.S(1.03, 1.06, r)) * saturate((Behind - Ahead) / 2 + 0.2), 0);"""

# What stands on a ring: UV.x round it, UV.y up. More: how wild, how fast.
FX_CURTAIN = """float t = Clock * More.y, u = UV.x, up = 1 - UV.y;
float high = (0.3 + 0.7 * X.S(-0.4, 0.8, X.Of(Texture2DSampleLevel(Flow, FlowSampler, float2(u, t * 0.07), 1).r))) , k = saturate(1 - up / high);
float rays = 0.35 + 0.65 * X.S(-0.3, 0.9, X.Of(Texture2DSampleLevel(Flow, FlowSampler, float2(u * 3 + t * 0.02, t * 0.05 + up * 0.03), 0).a));
return float4(X.M * 0.75 * rays * k * k * Glow * (0.45 + 0.75 * exp(-3.2 * frac(u + t * 0.25))) * saturate((Behind - Ahead) / 5), 0);"""

# Somewhere too bright to look at, with rays, and a long streak across the lens. More: how fast, how much of the streak.
FX_STAR = """float2 p = (UV - 0.5) * 2; float r = length(p), t = Clock * More.x, a = atan2(p.y, p.x) / 6.28318;
float edge = 1 - X.S(0.75, 1, r);
float3 sum = X.E * 0.8 * exp(-pow(r / 0.42, 2)) + X.M * 1.2 * exp(-pow(r / 0.19, 2)) + X.C * 8 * exp(-pow(r / 0.075, 2));
float n = X.Of(Texture2DSampleLevel(Flow, FlowSampler, float2(a, 0.13 + t * 0.06 + Luck), 0).a), long_ = 0.2 + 0.5 * X.S(-0.2, 0.9, X.Of(Texture2DSampleLevel(Flow, FlowSampler, float2(a, 0.61 - t * 0.05 + Luck), 1).r));
sum += X.Heat(0.75) * 1.5 * pow(saturate(0.5 + 0.6 * n), 4) * exp(-pow(r / long_, 2) * 2.2) * X.S(0.02, 0.1, r);
sum += X.Heat(0.6) * 1.1 * More.y * exp(-pow(p.y / max(0.012, fwidth(p.y)), 2)) * exp(-abs(p.x) * 2.8);
return float4(sum * Glow * edge * saturate((Behind - Ahead) / 12 + 0.25), 0);"""

# One of the eight wisps, its foot at the lower edge: it comes from there, and goes out from there. More.x: how old, 0 to 1.
FX_WISP = """float n = floor(Luck * 15.99), age = More.x;
float2 q = float2(n >= 8 ? 1 - UV.x : UV.x, UV.y);
q += (Texture2DSampleLevel(Flow, FlowSampler, q * 0.12 + float2(Luck, Clock * 0.05), 1).rg - 0.5) * 0.12 * (1 - q.y);
q = clamp(q, 0.004, 0.996);
float3 c = X.Lit3(Texture2DSample(Wisps, WispsSampler, (q + float2(fmod(n, 4), floor(fmod(n, 8) / 4))) / float2(4, 2)).rgb);
float up = 1 - UV.y, on = X.S(up - 0.35, up, age * 1.9 - 0.1) * X.S(up + 0.7, up - 0.1, age * 1.9 - 0.75);
return float4((X.C * c.r + X.M * c.g + X.E * c.b) * 1.2 * on * Glow * saturate((Behind - Ahead) / 6 + 0.3), 0);"""

FX_SPARK = """float r = length(UV - 0.5) * 2;
// Half as wide as it is, in the world: so near to what is behind it, it is gone, and a large one is not cut on a line.
float half_ = Ahead / (ResolvedView.ViewToClip[0][0] * ResolvedView.ViewSizeAndInvSize.x) / max(length(float2(ddx(UV.x), ddy(UV.x))), 1e-6), soft = saturate((Behind - Ahead) / max(half_, 0.05) + 0.02);
return soft * float4(lerp(X.M, X.C, 0.55 * exp(-r * r * 9)) * 3 * exp(-r * r * 5) * (1 - X.S(0.8, 1, r)) * Glow, 0);"""

# The film of a flame, its foot at More.z of the card's height. More: how far through its film it is, how much wider the
# card is than a picture of it, and whether its foot is blue as fire's is. Lean: how far aside its tip is, in cm.
FX_FLAME = """float v = 1 - UV.y, up = saturate((v - More.z) / (1 - More.z));
// What of the world one step across the card is: so the lean is seen as it is from here.
float2 du = float2(ddx(UV.x), ddy(UV.x)), dv = float2(ddx(UV.y), ddy(UV.y));
float3 across = (ddx(P) * dv.y - ddy(P) * dv.x) / max(abs(du.x * dv.y - du.y * dv.x), 1e-9) * sign(du.x * dv.y - du.y * dv.x);
float x = (UV.x - 0.5 - dot(Lean.xyz, across) / max(dot(across, across), 1e-6) * pow(up, 1.3)) * More.y + 0.5;
if (x <= 0 || x >= 1) return 0;
float at = frac(More.x) * 64, one = floor(at), two = fmod(one + 1, 64);
float2 q = clamp(float2(x, UV.y), 0.006, 0.994);
float4 a = Texture2DSample(Film, FilmSampler, (q + float2(fmod(one, 8), floor(one / 8))) / 8), b = Texture2DSample(Film, FilmSampler, (q + float2(fmod(two, 8), floor(two / 8))) / 8);
float4 k = lerp(a * a, b * b, at - one) * float4(5, 3, 0.6, 0.8);  // the film_full of its facts
float3 blue = More.w > 0.5 ? float3(0.05, 0.2, 1) : X.E * 1.3;
float soft = saturate((Behind - Ahead) / max(length(across) * 0.03, 0.2));
return float4((X.C * k.r + X.M * k.g + X.E * k.b + blue * k.a) * Glow * soft, (1 - exp(-0.8 * (k.r * 0.3 + k.g + k.b))) * soft);"""

# A torn fire, by a film of one that was let burn: between two of its pictures what is seen goes on from where it was, by the
# picture of how it goes, and is not two at once. More: how far through its film it is, how many times as wide as high in steps of 1 a
# picture is, how high its foot is in it, and whether it is turned round, by its sign, and how wild the air tears it finer yet.
FX_BLAZE = """float2 q = UV; float v = 1 - UV.y, up = saturate((v - More.z) / (1 - More.z));
float2 du = float2(ddx(UV.x), ddy(UV.x)), dv = float2(ddx(UV.y), ddy(UV.y));
float3 across = (ddx(P) * dv.y - ddy(P) * dv.x) / max(abs(du.x * dv.y - du.y * dv.x), 1e-9) * sign(du.x * dv.y - du.y * dv.x);
q.x = (q.x - 0.5 - dot(Lean.xyz, across) / max(dot(across, across), 1e-6) * pow(up, 1.3)) * More.y + 0.5;
if (More.w < 0) q.x = 1 - q.x;
if (q.x <= 0.002 || q.x >= 0.998) return 0;
// Finer than its pictures are, for an eye that is close.
q += (Texture2DSample(Flow, FlowSampler, float2(q.x, q.y + Clock * 0.45) * float2(0.55, 0.3) + Luck * 3.7).rg - 0.5) * 0.030 * abs(More.w) * X.S(0, 0.25, up);
float at = frac(More.x) * 64, one = floor(at), two = fmod(one + 1, 64), t = at - one;
float2 a = float2(fmod(one, 8), floor(one / 8)), b = float2(fmod(two, 8), floor(two / 8));
#define CELL(p, c, e) ((clamp(p, e, 1 - e) + c) / 8)
float2 ga = (Texture2DSample(Way, WaySampler, CELL(q, a, 0.01)).rg - 0.50196) * 0.32, gb = (Texture2DSample(Way, WaySampler, CELL(q, b, 0.01)).rg - 0.50196) * 0.32;  // twice the way of its facts
ga.y = -ga.y; gb.y = -gb.y;
float4 A = Texture2DSample(Film, FilmSampler, CELL(q - ga * t, a, 0.003)), B = Texture2DSample(Film, FilmSampler, CELL(q + gb * (1 - t), b, 0.003));
float4 k = float4(lerp(A.rgb * A.rgb, B.rgb * B.rgb, t) * float3(5, 3, 0.6), lerp(A.a, B.a, t));  // the film_full of its facts
float2 round_ = lerp(Texture2DSample(Way, WaySampler, CELL(q, a, 0.01)).ba, Texture2DSample(Way, WaySampler, CELL(q, b, 0.01)).ba, t);
// Its foot is not one line on the ground, and where little of it burns it is redder.
bool apart = Lean.w > 1;
float soft = saturate((Behind - Ahead) / max(length(across) * 0.02, 0.2)) * X.S(0, 0.05 + (apart ? Lean.w - 1 : Lean.w), up + (apart ? 0.5 : 0.16) * (Texture2DSample(Flow, FlowSampler, float2(UV.x * 0.4 + Luck * 5.1, UV.y * 0.6 + Luck + Clock * 0.2)).r - 0.36));
// One over several logs is not one flame: between its tongues there is air, that opens and shuts and climbs with them.
if (apart) {
  float airy = Texture2DSample(Flow, FlowSampler, float2(q.x * 0.62 + Luck * 2.3, q.y * 0.16 + Clock * 0.11 + Luck)).b + 0.35 * (Texture2DSample(Flow, FlowSampler, float2(q.x * 1.7, q.y * 0.5 + Clock * 0.3) + Luck * 7.1).g - 0.5);
  float open_ = X.S(0.36, 0.62, airy + 0.10 * up);
  k *= float4(open_ * open_, open_, sqrt(open_), open_); round_ *= open_;
}
// White where it is deepest. It is thin at its edges, and light on a bright sky there was a lilac: it hides as much of that as it shines.
float3 fire = (X.C * k.r * 2.6 + lerp(X.C, dot(X.C, 0.4).xxx * float3(1.25, 1.05, 0.8), 0.7) * pow(saturate(k.r * 1.15), 3) * 7 + X.M * lerp(float3(1, 0.5, 0.3), 1, saturate(k.g * 1.1)) * k.g * (0.75 + 1.25 * k.g) + X.E * k.b * 1.2 + X.M * round_.x * round_.x * 0.12) * Glow;
fire *= lerp(float3(1, 0.5, 0.2), 1, soft);
return float4(fire * soft, max(saturate(k.a * 1.04), 1 - exp(-18 * max(fire.r, max(fire.g, fire.b)))) * soft * saturate(Main.a));
#undef CELL"""

# One of the eight balls of folded smoke the export brings: which, by chance, and which way round; as it grows old it is
# bent by the air and eaten into from its thin places. R from above, G from below, B how deep a fold is, A how much.
FX_PUFFS = """float n = floor(Luck * 15.99); float2 p = (UV - 0.5) * 2, o = float2(Luck * 7.3, Luck * 3.1), c = UV;
float2 bend = float2(X.Of(Texture2DSample(Flow, FlowSampler, UV * 0.11 + o + float2(0, Clock * 0.012)).r), X.Of(Texture2DSample(Flow, FlowSampler, UV * 0.11 - o + float2(Clock * 0.01, 0)).g));
c = saturate(c + bend * 0.07 * (0.4 + More.x)); if (n >= 8) c.x = 1 - c.x;
float4 T = Texture2DSample(Puffs, PuffsSampler, (clamp(c, 0.006, 0.994) + float2(fmod(n, 4), floor(fmod(n, 8) / 4))) / float2(4, 2));
float eaten = saturate(More.x * 0.75 + 0.22 * X.Of(Texture2DSample(Flow, FlowSampler, UV * 0.33 + o).g) * More.x);
float there = saturate((T.a - eaten * 0.7) / max(1 - eaten * 0.7, 0.1)); T.rg *= T.rg;
"""
# A puff of a fire's smoke, which the game lights; and what it has of the fire under it, that shines into its folds from
# below and is lost as it climbs. More: how old, how much of it.
FX_SMOKE = FX_PUFFS + """float a = there * X.S(0, 0.10, More.x) * pow(1 - More.x, 1.7) * saturate(More.y * 0.62) * X.S(0, 1, (Behind - Ahead) / 14);
return float4(lerp(float3(0.10, 0.09, 0.085), float3(0.34, 0.33, 0.32), saturate(More.x * 1.6)) * (0.35 + 1.1 * T.r) * (1 - 0.45 * T.b), a);"""
FX_SMOKE_FIRE = FX_PUFFS + """return X.M * (0.5 * pow(1 - More.x, 6) + 0.02 * (1 - More.x)) * (0.12 + 1.3 * T.g) * (1 - 0.4 * T.b) * Glow;"""

# The cloud of an explosion, a film of 64 pictures that go by quickly at first: how much light from the eye gets to it, its
# own light hot and warm, and how much of it is there; and how much light gets to it from the right, from above, from the
# left and from behind. The game lights its smoke, which shades itself by where the sun stands, and what burns in it gives
# its own light. More: how far along it is, the power its pictures go by, and within how many cm of the ground it goes,
# which would cut it on a line; and how thick it is from its card to the eye: what stands in it is in it, and a wall it goes off
# beside does not cut it, for the card alone would be half in that.
FX_BOOM = """float at = pow(saturate(More.x), 1 / abs(More.y)) * 63, turned = More.y < 0 ? -1 : 1, k = floor(at), t = at - k; float2 near_ = float2(turned < 0 ? 1 - UV.x : UV.x, UV.y) + (Texture2DSample(Flow, FlowSampler, UV * 1.7 + Luck * 3 + Clock * 0.02).rg - 0.5) * 0.014, ka = float2(fmod(k, 8), floor(k / 8)), kb = float2(fmod(min(k + 1, 63), 8), floor(min(k + 1, 63) / 8));
// Between two pictures what is seen goes on from where it was, by the picture of how it goes.
float2 c = clamp(near_, 0.01, 0.99), ga = (Texture2DSample(Way, WaySampler, (ka + c) / 8).rg - 0.50196) * float2(0.16, -0.16), gb = (Texture2DSample(Way, WaySampler, (kb + c) / 8).rg - 0.50196) * float2(0.16, -0.16);
float2 one = (ka + clamp(near_ - ga * t, 0.003, 0.997)) / 8, two = (kb + clamp(near_ + gb * (1 - t), 0.003, 0.997)) / 8;
float4 T = lerp(Texture2DSample(Film, FilmSampler, one), Texture2DSample(Film, FilmSampler, two), t);
// From white in its first moment and deep in its folds over yellow and orange to a red that goes out: most of it is orange.
// Its folds are cooler where they turn away, and have their round form by that.
float first = exp(-More.x * 60), late = X.S(0.09, 0.22, More.x), form = lerp(lerp(0.30, 1.15, T.r), 1, max(first, late)), hot = T.g * T.g * form;
float3 fire = (lerp(X.C, X.M, 0.35) * hot * T.g * (1.0 + 2 * first) + X.M * (T.b * T.b * (1.5 + 0.8 * late) * lerp(0.45, 1, form) + hot * 1.1)) * 1.5; fire *= fire * 1.3 / (fire + 0.35);  // red and dark where it cools
fire = (fire + lerp(X.C, dot(X.C, 0.3333).xxx * 1.3, 0.55) * (pow(T.g, 9) * 1.6 * T.r + pow(T.g, 5) * 11 * first)) * Glow;
"""
FX_BLAST = FX_BOOM + """float glows = 1 - exp(-1.2 * max(fire.r, max(fire.g, fire.b)));
float4 S = lerp(Texture2DSample(Sides, SidesSampler, one), Texture2DSample(Sides, SidesSampler, two), t);
// The game's sun or moon as this card sees it: to the right, up, and away. With none, light comes from all round.
float3 sun = mul(float4(ResolvedView.AtmosphereLightDirection[0].xyz, 0), ResolvedView.TranslatedWorldToView).xyz;
float there = any(ResolvedView.AtmosphereLightIlluminanceOnGroundPostTransmittance[0].rgb > 0) ? 1 : 0;
sun.x *= turned; float3 to = sun * sun;
float round_ = S.g * 0.45 + (S.r + S.b) * 0.18 + T.r * 0.14 + S.a * 0.05, straight = to.x * (sun.x > 0 ? S.r : S.b) + to.y * (sun.y > 0 ? S.g : S.r * 0.3) + to.z * (sun.z > 0 ? S.a : T.r);
// Soot, and hardly greyer as it thins out: what burns fuel in the open smokes black.
float3 soot = lerp(float3(0.030, 0.026, 0.024), float3(0.055, 0.051, 0.049), X.S(0.2, 0.8, More.x));
// It outgrows its picture: it is torn away before that ends, and what climbs on is the pall.
float2 rim = min(UV, 1 - UV); float within = X.S(0.02, 0.17, min(rim.x, min(UV.y, rim.y + 0.12)) + 0.10 * X.Of(Texture2DSample(Flow, FlowSampler, UV * 0.55 + Luck * 5).b));
return float4(saturate(soot * 1.7 * lerp(round_, straight * 1.15 + round_ * 0.2, there * 0.8)), max(1 - pow(saturate(1 - T.a), lerp(3, 1.2, saturate(More.x * 2.5))), glows) * within * X.S(0, 1, (Behind - Ahead + More.w * T.a) / More.z));"""
FX_BLAST_FIRE = FX_BOOM + "return fire * X.S(0, 1, (Behind - Ahead + More.w * T.a) / More.z);"
# Smoke or dust that something draws behind it or throws up: a soft card, torn at its edge, that the game lights. More: how
# old it is.
FX_PUFF = FX_PUFFS + """return float4(Main.rgb * (0.45 + 0.75 * T.r) * (1 - 0.35 * T.b), there * Main.a * X.S(0, 1, (Behind - Ahead) / 14));"""

# Over the skin and clothes of a body, as the Overlay Material of the mesh: flame that climbs what faces aside.
FX_AURA = """float t = Clock * Speed, rim = 1 - saturate(abs(dot(Normal, normalize(Eye))));
float3 q = P / Thick, w = pow(abs(Normal), 3); w /= w.x + w.y + w.z;
#define AIR(o, k) (Texture2DSample(Flow, FlowSampler, float2(q.x + q.y * 0.3, -q.z * 0.42) * (o) + float2(0, t * (k))) * w.y + Texture2DSample(Flow, FlowSampler, float2(q.y - q.x * 0.3, -q.z * 0.42) * (o) + float2(0.37, t * (k))) * (w.x + w.z))
float4 a = AIR(0.045, 0.2), b = AIR(0.021, 0.11);
float tongue = saturate(a.b), cloud = X.Of(b.r);
float k = X.S(0.25, 1.05, rim + 0.4 * tongue + 0.18 * cloud - 0.12);
float3 sum = X.Heat(k * (0.22 + 1.1 * pow(tongue, 3)) * 1.1) * k + X.M * 0.35 * pow(rim, 4) + X.C * 0.9 * X.S(0.85, 1, rim) * X.S(0, 0.6, cloud + tongue);
return float4(sum * Core.a, 0);"""

# name: what it is drawn on, the pictures it reads, and its code. "over" covers what is behind; the rest only adds.
# What is a thing and no light: the code says its colour and how much of it there is, and the game lights it.
FX_LEAF = """float n = floor(Luck * 15.99); float4 T = Texture2DSample(Shapes, ShapesSampler, (float2(fmod(n, 4), floor(n / 4)) + saturate(UV)) * 0.25);
return float4(T.rgb * T.rgb * lerp(0.75, 1.25, frac(Luck * 7.31)) * Main.rgb, T.a * Main.a);"""

# More: how wide it is, cm. One thinner than a picture point would be lost between them: it is drawn as wide as FX_SEEN of
# them, and fainter by the root of that, which an eye takes for as much.
FX_FLECK = """float r = length(UV - 0.5) * 2, near = saturate((Ahead - 12) / 60), thin = saturate(More.x / (FX_SEEN * Ahead * 2 / (ResolvedView.ViewToClip[0][0] * ResolvedView.ViewSizeAndInvSize.x)));
return float4(lerp(Main.rgb, Edge.rgb, frac(Luck * 7.31)), X.S(0, 0.55, 1 - r) * Main.a * near * sqrt(thin) * saturate((Behind - Ahead) / 8));""".replace("FX_SEEN", "2.4")
FX_WIDER = """float3 way = dot(Goes, Goes) > 0.25 ? normalize(Goes) : 0; float along = dot(P, way); bool streak = Long > 0.5;
float3 out_ = streak ? P - way * along : P; float half_ = streak ? length(out_) : length(P) * 0.7071;
float least = 0.5 * FX_SEEN * length(Eye) * 2 / (ResolvedView.ViewToClip[0][0] * ResolvedView.ViewSizeAndInvSize.x);
return out_ * (max(least / max(half_, 1e-4), 1) - 1);""".replace("FX_SEEN", "2.4")

# Water: the way its surface faces in the world, as long as light goes far through it there, and whether there is any. A
# card has the two ways across it from how the picture's coordinates and the place change from pixel to pixel.
FX_WET = """float3 Out = normalize(Eye), Place = P - Eye;
// From the eye and not from the particle, which goes along with a ribbon. The way it runs is the same in both flats of a
// piece, which the way its coordinate grows is not: that would show each flat.
float2 dx = ddx(UV), dy = ddy(UV); float3 px_ = ddx(Place), py_ = ddy(Place), Along = normalize((px_ * dy.y - py_ * dx.y) * (dx.x * dy.y - dy.x * dx.y < 0 ? -1 : 1)), Up = normalize(cross(Out, Along));
Up *= dot(Up, px_ * dx.y + py_ * dy.y) > 0 ? -1 : 1;
"""
# The card is 2.6 times as wide as the ribbon, for its waves: the render's own, by how many times its half width each is long.
FX_FLOW = FX_WET + """float s = UV.x, slim = More.x, far = s * slim, t = Clock * More.z * 1.83, turn = 6.2832 * (far / 34 - t * 0.14) + Luck;
float4 at = 6.2832 * (far / float4(26, 13, 7.3, 4.1) - t) + float4(1, 2.7, 4.1, 5.9) * (Luck + 1), much = float4(0.30, 0.20, 0.11, 0.05) * More.y;
float full = pow(max(saturate(far / 9) * saturate((1 - s) * slim / 5), 1e-4), 0.45), flat = length(float2(cos(turn) * 1.25, sin(turn) * 0.72));
float wide = full * flat * max(1 + dot(sin(at), much), 0.25), leans = full * flat * dot(cos(at) * 6.2832 / float4(26, 13, 7.3, 4.1), much);
float x = ((1 - UV.y * 2) * 2.6 - 0.45 * More.y * full * sin(6.2832 * (far / 31 - t * 0.14) + Luck * 9)) / max(wide, 0.02), in_ = saturate((1 - abs(x)) / max(fwidth(x), 0.001) + 0.5);
float round_ = sqrt(saturate(1 - x * x)), th = asin(clamp(x, -1, 1));
float2 skin = float2(cos(at.y * 1.0 + th * 2 + 1.7), cos(at.z + th * 3)) * float2(0.35, 0.25) * More.y;
return float4(normalize(Up * (x + (skin.x + skin.y) * round_) + Along * (-leans * (0.4 + abs(x)) + (skin.x - skin.y) * 0.5 * round_) + Out * max(round_, 0.05)) * clamp(round_ * flat * full, 0.05, 1.3), in_);"""
FX_DROP = FX_WET + """float2 p = float2(UV.x * 2 - 1, 1 - UV.y * 2); float r = dot(p, p), deep = sqrt(saturate(1 - r));
return float4(normalize(Along * p.x + Up * p.y + Out * max(deep, 0.05)) * max(deep * 0.6, 0.05), saturate((1 - r) / max(fwidth(r), 0.001)) * Main.a);"""
FX_CROWN = FX_WET + """float at = saturate(More.x) * 63, k = floor(at), b = frac(at); float2 c = saturate(UV);
float4 A = Texture2DSample(Film, FilmSampler, (float2(fmod(k, 8), floor(k / 8)) + c) / 8), B = Texture2DSample(Film, FilmSampler, (float2(fmod(min(k + 1, 63), 8), floor(min(k + 1, 63) / 8)) + c) / 8), T = lerp(A, B, b);
float2 n = T.rg * 2 - 1;
return float4(normalize(Along * n.x + Up * n.y + Out * sqrt(max(1 - dot(n, n), 0.04))) * max(T.b, 0.05), T.a * Main.a);"""
FX_RIPPLE = FX_WET + """float2 p = float2(UV.x * 2 - 1, 1 - UV.y * 2); float r = length(p), x = (r - 0.8) / 0.16, high = saturate(1 - x * x);
return float4(normalize(float3(0, 0, 1) + (Along * p.x + Up * p.y) / max(r, 0.01) * x * high * 1.6 * Main.a) * max(high * 0.25, 0.05), high * saturate(Main.a * 1.5));"""

# What a wood fire does to what is under it and round it, laid on whatever that is as a decal (src/fx/char.rs): wood is
# black and split into blocks, which are laid in the world and not along the wood, it glows deep in the cracks on the side
# the fire is on, and has ash on top; stones farther out are black with soot. P is from its foot; Paint: its colour, and how
# far out it goes, cm. Gives how hot, how charred, how sooty, how bright what is burnt there is without a light of its own.
FX_COALS = """float R = max(Paint.a * 0.5, 1), H = Paint.a * 1.5, block = 2.4 * pow(R / 30, 0.55); float3 q = P, face = normalize(cross(ddy(P), ddx(P)));
if (dot(face, Eye) < 0) face = -face;
#define FLOW(v, f, o) X.Of(Texture2DSampleLevel(Flow, FlowSampler, ((v).xy + float2(0.5, 0.8) * (v).z) * (f) / 17 + (o), 0))
float4 broad = FLOW(q / R, 1.6, 0.24), mid_ = FLOW(q / block, 0.55, 0.61), fine = FLOW(q / block, 2.6, 0.1);
float uneven = broad.x, puff = mid_.x + 0.4 * fine.y, breath = 0.8 + 0.2 * sin(Clock * 1.1 + 3.1 * puff), wall[2], parted[2], own = 0;
float3 bent = q / block * float3(1, 1, 0.62) + float3(mid_.y, mid_.z, mid_.w) * 0.30 + float3(fine.y, fine.z, fine.x) * 0.10;
[loop] for (int k = 0; k < 2; k++) {
  float3 g = k ? bent * 2.7 : bent, c = floor(g), pa = 0, pb = 0; float a = 9, b = 9, la = 0, lb = 0;
  [loop] for (int i = 0; i < 27; i++) {
    float3 n = c + float3(i % 3, i / 3 % 3, i / 9) - 1, luck = frac(sin(float3(dot(n, float3(127.1, 311.7, 74.7)), dot(n, float3(269.5, 183.3, 246.1)), dot(n, float3(113.5, 271.9, 124.6))) + k * 7) * 43758.5);
    float3 to = n + 0.12 + 0.76 * luck - g; float d = dot(to, to);
    if (d < a) { b = a; pb = pa; lb = la; a = d; pa = to; la = luck.x; if (k == 0) own = frac(luck.x * 7.3); } else if (d < b) { b = d; pb = to; lb = luck.x; }
  }
  // Not every two blocks are parted: what is joined here and there is wood that split, and not a net thrown over it.
  parted[k] = X.S(0.42, 0.62, frac((la + lb) * 37.7)); wall[k] = (b - a) * 0.5 / max(length(pb - pa), 1e-4) + 0.5 * (1 - parted[k]);
}
float rho = length(q.xy) / R, z = q.z / H, faces = dot(face, normalize(float3(0, 0, 0.3 * H) - q)), near_ = X.S(0.8, 0.3, rho);
float side = lerp(0.12 + 0.88 * X.S(-0.3, 0.5, faces), 1, near_);
float burnt = X.S(-0.75, 0.05, q.z / R + 0.2 * uneven) * X.S(1.05, 0.6, z + 0.12 * uneven) * X.S(1.6, 1.1, rho + 0.15 * uneven);
float hot = X.S(-0.1, 0.45, q.z / R) * X.S(0.62, 0.12, z + 0.1 * uneven) * X.S(1.2, 0.35, rho) * side;
float black = X.S(0.1, 0.62, burnt + 0.14 * (own - 0.5) + 0.03 * puff), wide_ = 0.012 + 0.034 * saturate(0.5 + 0.5 * puff);
float crack = X.S(wide_, 0.25 * wide_, wall[0]), thin = X.S(0.10, 0.02, wall[1]);
float deep = 0.85 * crack * X.S(0.62, 1.2, 0.85 * hot + 0.62 * puff + 0.3 * broad.w + 0.12 * (own - 0.5)) * X.S(-0.15, 0.45, 0.6 * fine.w + 0.8 * broad.y) * breath, g_ = max(deep, exp(-wall[0] / 0.09) * X.S(0.6, 1.1, hot + 0.45 * puff) * 0.10);
// On the ground under it lie coals: the gaps between them glow, and some of them through and through.
float low = X.S(0.6, 0.9, face.z) * X.S(0.5, 0.15, abs(q.z) / R) * X.S(1.25, 0.35, rho + 0.2 * uneven), alight = X.S(-0.8, 0.3, broad.z + 0.4 * puff);
g_ = max(g_, low * alight * (0.8 * X.S(0.2, 0.02, wall[0]) + 0.75 * X.S(0.35, 0.8, own + 0.4 * fine.x) + 0.2 * thin) * breath);
float ash = min(0.75 * X.S(0.3, 1, face.z + 0.4 * puff) * X.S(0.1, 0.6, burnt) * X.S(-0.35, 0.5, puff + 0.5 * fine.z) + 0.25 * X.S(0.17, 0.05, wall[0]) * X.S(0.35, 0.8, hot), 0.9) * (1 - crack);
float soot = X.S(2.4, 0.9, rho + 0.35 * uneven) * X.S(-1.1, 0, q.z / R) * X.S(1.25, 0.7, z) * (0.3 + 0.7 * X.S(-0.35, 0.5, faces));
return float4(g_ * black, black, soot, lerp((0.006 + 0.012 * own) * (1 - 0.75 * crack) * (1 - 0.4 * thin), 0.13, ash));"""
FX_COALS_GLOW = """float3 M = Paint.rgb, deep = M * M * float3(1, 0.7, 0.5), white = lerp(M, 1, 0.45) * max(M.r, max(M.g, M.b)); float h = 0.16 + 0.5 * Coals.x;
return (h < 0.5 ? lerp(deep, M, h * 2) : lerp(M, white, h * 2 - 1)) * 6 * Coals.x * sqrt(Coals.x);"""

# The head of a torch, which burns on all of itself: a crust with fire under it, that shows in lines that creep and in patches, most
# where the flame sits. And the soot its smoke leaves on whatever stands over it, a wall or a roof. The four that FX_COALS gives.
FX_RAG = """float R = max(Paint.a, 1); float3 q = P / R, w = pow(abs(normalize(q * float3(1, 1, 0.5) + 0.001)), 3); w /= w.x + w.y + w.z;  // by the rag as a whole: by its own small faces, every thread is another patch
#define ON(f, o) (Texture2DSample(Flow, FlowSampler, q.xy * (f) + (o)) * w.z + Texture2DSample(Flow, FlowSampler, q.yz * (f) + (o) + 0.37) * w.x + Texture2DSample(Flow, FlowSampler, q.xz * (f) + (o) + 0.71) * w.y)
float4 broad = ON(0.16, Clock * 0.003), fine = ON(0.42, 0.2);
float in_ = X.S(1.25, 0.75, length(q.xy)) * X.S(-1.9, -0.9, q.z + 0.35 * X.Of(broad.g)) * X.S(1.6, 1.2, q.z), hot = X.S(-1.5, 0.4, q.z + 0.4 * X.Of(broad.r));
float line_ = X.S(0.20, 0.02, abs(X.Of(broad.b) + 0.35 * X.Of(fine.r) + 0.25 * sin(Clock * 0.35))), patch_ = X.S(0.05, 0.9, X.Of(fine.g) * 0.7 + X.Of(broad.a) * 0.6 + hot * 0.55 - 0.15);
float glow = in_ * hot * (0.14 + 0.40 * line_ + 0.62 * patch_) * (0.85 + 0.15 * sin(Clock * 2.3 + 9 * broad.r));
return float4(glow, in_, 0, lerp(0.010, 0.07, X.S(0.4, 1, X.Of(fine.b)) * (1 - glow)));"""
FX_SOOT = """float H = max(Paint.a, 1); float3 q = P / H + float3(0, 0, 1.55);
float4 broad = Texture2DSample(Flow, FlowSampler, float2(q.x + q.y, q.z * 0.45) * 0.17), fine = Texture2DSample(Flow, FlowSampler, float2(q.x + q.y, q.z * 0.35) * 0.8 + 0.3);
float wide = 0.34 + 0.24 * q.z + 0.14 * X.Of(broad.r), far = length(q.xy) / max(wide, 0.05);
float soot = exp(-far * far * 0.75) * X.S(0.35, 1.15, q.z + 0.2 * X.Of(broad.g)) * X.S(3.05, 1.5, q.z + 0.35 * X.Of(broad.b)) * saturate(0.85 + 0.35 * X.Of(fine.r));
soot *= X.S(0.94, 0.55, max(abs(q.x), abs(q.y))) * X.S(3.08, 2.6, q.z);  // gone before its box ends, which would cut it on a line
return float4(0, 0, saturate(soot * 1.5) * Paint.r, 0.012);"""

# A lump of charcoal, or of what was blown to pieces: a ball of the engine's, whose skin is drawn in to the nearest of a few planes by
# chance, so that each has faces and edges of its own. The planes stand in the world, and it is seen from its middle.
# Dynamic Parameter 0 is how large it is (cm), a number by chance, how hot it is, how much ash lies on it; Paint what it glows in.
FX_LUMP = """float3 d = normalize(P); float near_ = 9, next_ = 9; float3 N = d, M_ = d;
[loop] for (int i = 0; i < 11; i++) {
  float z = 1 - 2 * (i + 0.5) / 11, a = i * 2.39996 + Luck * 91; float2 c; sincos(a, c.y, c.x);
  float3 n = normalize(float3(c * sqrt(1 - z * z), z) + 0.55 * sin(float3(12.9, 78.2, 37.7) * (i + 1 + Luck * 17)));
  float far = (0.62 + 0.34 * frac(sin((i + 1) * 57.3 + Luck * 311) * 437.5)) / max(dot(d, n), 0.05);
  if (far < near_) { next_ = near_; M_ = N; near_ = far; N = n; } else if (far < next_) { next_ = far; M_ = n; }
}
near_ = min(near_, 1.25);
"""
FX_LUMP_OUT = FX_LUMP + "return d * near_ * Size - P;"
FX_LUMP_FACE = FX_LUMP + """float3 q = P / 9 + Luck * 7; float edge = saturate((next_ - near_) / 0.10);
float3 fine = float3(Texture2DSample(Flow, FlowSampler, q.xy * 0.9).r, Texture2DSample(Flow, FlowSampler, q.yz * 0.9).g, Texture2DSample(Flow, FlowSampler, q.zx * 0.9).b) - 0.5;
return normalize(lerp(normalize(N + M_), N, 0.5 + 0.5 * edge) + fine * 0.9);"""
FX_LUMP_SKIN = """float3 q = P / 9 + Luck * 7, w = pow(abs(N), 3); w /= w.x + w.y + w.z;
#define ON(f, o) (Texture2DSample(Flow, FlowSampler, q.xy * (f) + (o)) * w.z + Texture2DSample(Flow, FlowSampler, q.yz * (f) + (o)) * w.x + Texture2DSample(Flow, FlowSampler, q.zx * (f) + (o)) * w.y)
float4 broad = ON(0.35, 0.1), fine = ON(1.7, 0.4);
// It glows from under and from its sides, where another lies against it, in patches that breathe; what looks up has gone grey.
float deep = saturate(0.55 - 0.75 * N.z), breath = 0.82 + 0.18 * sin(Clock * (0.9 + Luck) + Luck * 40);
float crack = X.S(0.16, 0.02, abs(X.Of(broad.b) + 0.3 * X.Of(fine.r))), glow = Hot * breath * saturate(X.S(0.1, 1.1, deep + 0.55 * X.Of(broad.r) + 0.9 * (Hot - 0.5)) + 0.7 * crack * X.S(0.2, 0.7, Hot));
float ash = Ash * X.S(0.0, 0.8, N.z + 0.5 * X.Of(broad.g)) * X.S(-0.5, 0.5, X.Of(fine.g) + 0.4 * X.Of(broad.a)) * (1 - 0.8 * glow);
return float4(glow, ash, 0, lerp(0.014 + 0.012 * saturate(X.Of(fine.b)), 0.20, ash));"""

# What an explosion leaves on the ground: soot, thick in the middle and thrown out in rays, some of it still alight at first.
# The four that FX_COALS gives.
FX_SCORCH = """float3 face = normalize(cross(ddy(P), ddx(P))); float R = max(Paint.a, 1), flat_ = X.S(0.5, 0.8, abs(face.z)), rho = length(P.xy) / R, a = atan2(P.y, P.x) / 6.28318;
float4 broad = Texture2DSampleLevel(Flow, FlowSampler, P.xy / R * 0.23, 0), fine = Texture2DSampleLevel(Flow, FlowSampler, P.xy / R * 1.3 + 0.4, 0), rays = Texture2DSampleLevel(Flow, FlowSampler, float2(a, 0.31 + rho * 0.02), 0);
float reach = 0.55 + 0.40 * X.Of(rays.r) + 0.18 * X.Of(broad.g), soot = X.S(reach + 0.30, reach * 0.25, rho + 0.16 * X.Of(fine.g)) * X.S(0.98, 0.8, rho), grain = saturate(0.72 + 0.5 * X.Of(fine.r));
float alight = X.S(0.62, 0.95, X.Of(fine.b) + 0.45 * X.Of(broad.r)) * X.S(0.55, 0.1, rho) * flat_;
return float4(alight * 0.35, X.S(0.4, 0.05, rho + 0.2 * X.Of(broad.b)) * 0.7 * grain * flat_, soot * grain * lerp(0.45, 1, flat_), 0.012);"""

FX_LOOKS = {"Leaf": ("sprite lit leaf", ["Shapes"], FX_LEAF), "Fleck": ("sprite lit fleck", [], FX_FLECK),
            "Flow": ("ribbon lit wet", ["Flow"], FX_FLOW), "Drop": ("sprite lit wet", [], FX_DROP), "Crown": ("sprite lit wet", ["Film"], FX_CROWN), "Ripple": ("sprite lit wet", [], FX_RIPPLE),
            "Orb": ("sprite over through", ["Skin", "Flow"], FX_ORB), "Shield": ("sprite through hit", ["Cells", "Flow"], FX_SHIELD), "Beam": ("ribbon", ["Threads", "Flow"], FX_BEAM), "Stream": ("ribbon", ["Threads", "Flow"], FX_STREAM),
            "Trail": ("ribbon", ["Threads"], FX_TRAIL), "Bolt": ("sprite", ["Bolts"], FX_BOLT), "Ring": ("sprite", ["Signs", "Flow"], FX_RING), "Curtain": ("ribbon", ["Flow"], FX_CURTAIN), "Star": ("sprite", ["Flow"], FX_STAR),
            "Wisp": ("sprite", ["Wisps", "Flow"], FX_WISP), "Spark": ("sprite", [], FX_SPARK), "Flame": ("sprite over lean", ["Film"], FX_FLAME), "Blaze": ("sprite over lean", ["Film", "Way", "Flow"], FX_BLAZE), "Smoke": ("sprite lit burns", ["Puffs", "Flow"], FX_SMOKE, FX_SMOKE_FIRE),
            "Aura": ("mesh", ["Flow"], FX_AURA), "Blast": ("sprite lit burns through", ["Film", "Sides", "Way", "Flow"], FX_BLAST, FX_BLAST_FIRE), "Puff": ("sprite lit puff", ["Puffs", "Flow"], FX_PUFF), "Coals": ("decal", ["Flow"], FX_COALS, FX_COALS_GLOW), "Scorch": ("decal", ["Flow"], FX_SCORCH, FX_COALS_GLOW), "Lump": ("solid", ["Flow"], FX_LUMP_SKIN, FX_COALS_GLOW, FX_LUMP_OUT, FX_LUMP_FACE), "Rag": ("decal", ["Flow"], FX_RAG, FX_COALS_GLOW), "Soot": ("decal", ["Flow"], FX_SOOT, FX_COALS_GLOW)}


# How far off a look of water takes what is behind it, in the height of its card.
FX_LENS = {"Flow": 0.3, "Drop": 0.8, "Crown": 0.08, "Ripple": 0.05}


def fx_mark(look):
    """What a look is drawn from, as a word: another one after a change here, so that a game with the older gets it."""
    return hashlib.md5(repr((FX_WIRED, FX_WORDS, FX_LOOKS[look])).encode()).hexdigest()[:12]


def fx_lit(m, look, on, new, link, rgb, alpha, given, raw):
    """What the game lights: a leaf that light comes through, a fleck of snow, or water, which is all shine and what is behind it."""
    P = unreal.MaterialProperty
    number = lambda name, value, y: new(unreal.MaterialExpressionScalarParameter, -200, y, parameter_name=name, default_value=value)
    def said(called, code, y, kind=unreal.CustomMaterialOutputType.CMOT_FLOAT3, **into):
        e = new(unreal.MaterialExpressionCustom, -100, y, code=code, output_type=kind, description=called)
        pins = [unreal.CustomInput() for _ in into]
        [pin.set_editor_property("input_name", key) for pin, key in zip(pins, into)]
        e.set_editor_property("inputs", pins)
        [link(*(node if isinstance(node, tuple) else (node, "")), e, key) for key, node in into.items()]
        return e

    if "wet" not in on:
        edit.connect_material_property(rgb, "", P.MP_BASE_COLOR)
        if "burns" in on or "puff" in on:
            edit.connect_material_property(number("Roughness", 1.0, 450), "", P.MP_ROUGHNESS)
            edit.connect_material_property(alpha, "", P.MP_OPACITY)
            if "burns" in on:
                # As bright to look at whatever the light, as all that glows here.
                eye = new(unreal.MaterialExpressionEyeAdaptationInverse, 100, 700)
                link(said("Burns", FX_WORDS + FX_LOOKS[look][3], 700, **given), "", eye, "LightValueInput")
                link(number("SameInAnyLight", 1.0, 850), "", eye, "AlphaInput")
                edit.connect_material_property(eye, "", P.MP_EMISSIVE_COLOR)
            return
        edit.connect_material_property(number("Roughness", 0.6, 450), "", P.MP_ROUGHNESS)
        if "leaf" not in on:
            edit.connect_material_property(alpha, "", P.MP_OPACITY)
            edit.connect_material_property(said("Wider", FX_WIDER, 700, P=given["P"], Eye=given["Eye"], Goes=new(unreal.MaterialExpressionParticleDirection, -450, 800), Long=(raw["More"], "MoreG")), "", P.MP_WORLD_POSITION_OFFSET)
            return
        edit.connect_material_property(alpha, "", P.MP_OPACITY_MASK)
        through = new(unreal.MaterialExpressionMultiply, 0, 550)
        link(rgb, "", through, "A")
        link(number("Through", 0.7, 550), "", through, "B")
        edit.connect_material_property(through, "", P.MP_SUBSURFACE_COLOR)
        return
    # Clear all through: what is behind it comes in its colour, deeper where light goes further, and it shines on that. What
    # is behind is bent here, for the engine's own way (its refraction) pulls thin things to pieces.
    tint = new(unreal.MaterialExpressionParticleColor, -450, 700)

    edit.connect_material_property(said("Faces", "return normalize(N);", 0, N=rgb), "", P.MP_NORMAL)
    edit.connect_material_property(number("Milky", 0.04, 600), "", P.MP_BASE_COLOR)
    edit.connect_material_property(number("Roughness", 0.12, 450), "", P.MP_ROUGHNESS)
    edit.connect_material_property(number("Shine", 1.0, 520), "", P.MP_SPECULAR)
    edit.connect_material_property(alpha, "", P.MP_OPACITY)
    # As a drop does: upside down, from as far off as it is large.
    lens = said("Lens", """float3 side = mul(float4(normalize(N), 0), ResolvedView.TranslatedWorldToView).xyz;
float high = 1 / max(length(float2(ddx(UV.y), ddy(UV.y))), 1e-5);
return float2(-side.x, side.y) * high * Much * ResolvedView.ViewSizeAndInvSize.zw;""", 1050, unreal.CustomMaterialOutputType.CMOT_FLOAT2, N=rgb, UV=given["UV"], Much=number("Lens", FX_LENS[look], 1100))
    behind = new(unreal.MaterialExpressionSceneColor, 100, 1050, input_mode=unreal.MaterialSceneAttributeInputMode.OFFSET_FRACTION)
    link(lens, "", behind, "")
    edit.connect_material_property(said("Through", """float side = 1 - abs(dot(normalize(N), normalize(Eye)));
return Behind * pow(clamp(Tint, 0.004, 0.995), length(N) * Deep) * (1 - 0.5 * side * side);""", 700, N=rgb, Eye=given["Eye"], Tint=tint, Behind=behind, Deep=number("Deep", 1.0, 800)), "", P.MP_EMISSIVE_COLOR)


def fx_laid(m, look, pictures, new, link):
    """What is laid on what is there: it darkens that, and glows."""
    P = unreal.MaterialProperty
    away = new(unreal.MaterialExpressionSubtract, -900, 0)
    link(new(unreal.MaterialExpressionWorldPosition, -1100, 0), "", away, "A")
    link(new(unreal.MaterialExpressionObjectPositionWS, -1100, 100), "", away, "B")
    paint, clock = new(unreal.MaterialExpressionDecalColor, -900, 200), new(unreal.MaterialExpressionTime, -900, 500)
    flow = new(unreal.MaterialExpressionTextureObjectParameter, -900, 600, parameter_name="Flow", sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    flow.set_editor_property("texture", pictures["Flow"])
    all_ = new(unreal.MaterialExpressionAppendVector, -700, 250)
    link(paint, "", all_, "A"), link(paint, "A", all_, "B")

    def said(called, code, y, kind, **into):
        e = new(unreal.MaterialExpressionCustom, -450 if called == look else -100, y, code=code, output_type=kind, description=called)
        pins = [unreal.CustomInput() for _ in into]
        [pin.set_editor_property("input_name", key) for pin, key in zip(pins, into)]
        e.set_editor_property("inputs", pins)
        [link(node, "", e, key) for key, node in into.items()]
        return e

    one, three, four = unreal.CustomMaterialOutputType.CMOT_FLOAT1, unreal.CustomMaterialOutputType.CMOT_FLOAT3, unreal.CustomMaterialOutputType.CMOT_FLOAT4
    # The words all looks share ask for a particle's three colours; a decal has the one.
    eyes = new(unreal.MaterialExpressionCameraVectorWS, -900, 350)
    lies = said("M_FX_" + look, "float4 Core = Paint, Main = Paint, Edge = Paint;\n" + FX_WORDS + FX_LOOKS[look][2], 0, four, P=away, Eye=eyes, Paint=all_, Clock=clock, Flow=flow)
    eye = new(unreal.MaterialExpressionEyeAdaptationInverse, 100, 300)
    link(said("Glows", FX_LOOKS[look][3], 300, three, Coals=lies, Paint=all_), "", eye, "LightValueInput")
    link(new(unreal.MaterialExpressionScalarParameter, -100, 450, parameter_name="SameInAnyLight", default_value=1.0), "", eye, "AlphaInput")
    edit.connect_material_property(said("Burnt", "return lerp(0.012, Coals.w, Coals.y).xxx * float3(1, 0.98, 0.96);", 0, three, Coals=lies), "", P.MP_BASE_COLOR)
    edit.connect_material_property(new(unreal.MaterialExpressionConstant, 100, 150, r=0.95), "", P.MP_ROUGHNESS)
    # Soot has no shine: that of any other thing is brighter than soot is.
    edit.connect_material_property(new(unreal.MaterialExpressionConstant, 100, 220, r=0.05), "", P.MP_SPECULAR)
    edit.connect_material_property(eye, "", P.MP_EMISSIVE_COLOR)
    fade = new(unreal.MaterialExpressionMultiply, 100, 600)
    link(said("Covers", "return saturate(1 - (1 - 0.97 * Coals.y) * (1 - 0.88 * Coals.z));", 600, one, Coals=lies), "", fade, "A")
    link(new(unreal.MaterialExpressionDecalLifetimeOpacity, -100, 750), "", fade, "B")
    edit.connect_material_property(fade, "", P.MP_OPACITY)


def fx_look(look, pictures):
    """M_FX_<look>: made, or drawn anew where it stands when it is of an older make and nobody changed it."""
    on, reads, code = FX_LOOKS[look][:3]
    name = "M_FX_" + look
    path = FX + name
    m = load(path, "material") if asset_exists(path) else None
    if path in looked_over:
        return m
    looked_over.add(path)
    if m is not None:
        drawn = tag(m, "RelayDrawn").split(" ")
        if drawn[0] == fx_mark(look) and not (ARGS.get("all") and drawn[1:] != [drawing(m)]):
            answer["unchanged"].append(name)
            return m
        if (len(drawn) < 2 or drawn[1] != drawing(m)) and not ARGS.get("all"):
            say("notes", "%s is of an older make and was changed in Unreal, so it stays: all: true draws it anew" % name)
            return m
        edit.delete_all_material_expressions(m)
        answer["renewed"].append(name)
    else:
        m = tools.create_asset(name, FX.rstrip("/"), unreal.Material, unreal.MaterialFactoryNew())
        tag(m, "RelayBorn", os.urandom(6).hex())  # what wore one of this name that is gone is to wear this one
        say("new", name)
    P = unreal.MaterialProperty
    if on == "solid":
        for key, value in (("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT), ("blend_mode", unreal.BlendMode.BLEND_OPAQUE), ("tangent_space_normal", False), ("used_with_niagara_mesh_particles", True), ("used_with_static_lighting", False)):
            m.set_editor_property(key, value)

        def node(cls, x, y, into=(), **have):
            e = edit.create_material_expression(m, cls, x, y)
            for key, value in have.items():
                e.set_editor_property(key, value)
            for a, pin, onto in into:
                if not edit.connect_material_expressions(a, pin, e, onto):
                    say("wrong", "%s: nothing goes into a pin %s of %s in this engine" % (name, onto, e.get_class().get_name()))
            return e

        def said(called, words, y, many, **into):
            pins = [unreal.CustomInput() for _ in into]
            [pin.set_editor_property("input_name", key) for pin, key in zip(pins, into)]
            e = node(unreal.MaterialExpressionCustom, -300, y, code=words, output_type=getattr(unreal.CustomMaterialOutputType, "CMOT_FLOAT%d" % many), description=called)
            e.set_editor_property("inputs", pins)
            [edit.connect_material_expressions(*(a if isinstance(a, tuple) else (a, "")), e, key) for key, a in into.items()]
            return e
        middle, told = node(unreal.MaterialExpressionParticlePositionWS, -1100, 100), node(unreal.MaterialExpressionDynamicParameter, -900, 400, parameter_index=0, param_names=["Size", "Luck", "Hot", "Ash"])
        whole = node(unreal.MaterialExpressionSubtract, -900, 0, [(node(unreal.MaterialExpressionWorldPosition, -1100, 0), "", "A"), (middle, "", "B")])
        bare = node(unreal.MaterialExpressionSubtract, -900, 200, [(node(unreal.MaterialExpressionWorldPosition, -1100, 200, world_position_shader_offset=unreal.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS), "", "A"), (middle, "", "B")])
        flow = node(unreal.MaterialExpressionTextureObjectParameter, -900, 700, parameter_name="Flow", sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR, texture=pictures["Flow"])
        of = dict(Luck=(told, "Luck"))
        edit.connect_material_property(said("Lump", FX_LOOKS[look][4], 0, 3, P=bare, Size=(told, "Size"), **of), "", P.MP_WORLD_POSITION_OFFSET)
        face = said("Faces", FX_LOOKS[look][5], 200, 3, P=whole, Flow=flow, **of)
        edit.connect_material_property(face, "", P.MP_NORMAL)
        paint = node(unreal.MaterialExpressionParticleColor, -900, 900)
        skin = said(name, "float4 Core = float4(Paint, 1), Main = Core, Edge = float4(Paint, Lot);\n" + FX_WORDS.replace("Main.rgb", "Paint").replace("Core.rgb", "Paint").replace("Edge.rgb", "Paint") + code, 400, 4, P=whole, N=face, Clock=node(unreal.MaterialExpressionTime, -900, 1000), Hot=(told, "Hot"), Ash=(told, "Ash"), Flow=flow, Paint=paint, Lot=of["Luck"])
        edit.connect_material_property(said("Burnt", "return Coals.w * float3(1, 0.98, 0.95);", 500, 3, Coals=skin), "", P.MP_BASE_COLOR)
        edit.connect_material_property(node(unreal.MaterialExpressionConstant, 0, 600, r=0.82), "", P.MP_ROUGHNESS)
        eye = node(unreal.MaterialExpressionEyeAdaptationInverse, 0, 700, [(said("Glows", FX_LOOKS[look][3].replace("Paint.rgb", "Paint"), 700, 3, Coals=skin, Paint=paint), "", "LightValueInput"), (node(unreal.MaterialExpressionScalarParameter, -200, 850, parameter_name="SameInAnyLight", default_value=1.0), "", "AlphaInput")])
        edit.connect_material_property(eye, "", P.MP_EMISSIVE_COLOR)
        bad = edit.recompile_material(m)
        if bad:
            say("wrong", "%s does not compile: %s" % (name, "; ".join(str(b) for b in bad)[:600]))
        tag(m, "RelayDrawn", "%s %s" % (fx_mark(look), drawing(m)))
        touch(m)
        return m
    mesh, lit, laid = on == "mesh", "lit" in on, on == "decal"
    for key, value in (("material_domain", unreal.MaterialDomain.MD_DEFERRED_DECAL if laid else unreal.MaterialDomain.MD_SURFACE), ("shading_model", unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE if "leaf" in on else unreal.MaterialShadingModel.MSM_DEFAULT_LIT if lit or laid else unreal.MaterialShadingModel.MSM_UNLIT),
                       ("blend_mode", unreal.BlendMode.BLEND_MASKED if "leaf" in on else unreal.BlendMode.BLEND_TRANSLUCENT if lit or laid else unreal.BlendMode.BLEND_ALPHA_COMPOSITE if "over" in on else unreal.BlendMode.BLEND_ADDITIVE),
                       ("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING if "wet" in on else unreal.TranslucencyLightingMode.TLM_VOLUMETRIC_NON_DIRECTIONAL),
                       ("tangent_space_normal", "wet" not in on), ("two_sided", not mesh and not laid),
                       ("disable_depth_test", "through" in on), ("enable_responsive_aa", "fleck" in on), ("used_with_niagara_sprites", not mesh and not laid), ("used_with_niagara_ribbons", "ribbon" in on), ("used_with_skeletal_mesh", mesh), ("used_with_static_lighting", False)):
        if has(m, key):
            m.set_editor_property(key, value)

    def new(cls, x, y, **have):
        e = edit.create_material_expression(m, cls, x, y)
        for key, value in have.items():
            e.set_editor_property(key, value)
        return e

    def link(a, pin, b, onto):
        if not edit.connect_material_expressions(a, pin, b, onto):
            say("wrong", "%s: nothing of %s goes into a pin %s of %s in this engine" % (name, a.get_class().get_name(), onto or "at all", b.get_class().get_name()))

    def less(a, b, y):
        e = new(unreal.MaterialExpressionSubtract, -900, y)
        link(a, "", e, "A")
        link(b, "", e, "B")
        return e

    def finished():
        bad = edit.recompile_material(m)
        if bad:
            say("wrong", "%s does not compile: %s" % (name, "; ".join(str(b) for b in bad)[:600]))
        tag(m, "RelayDrawn", "%s %s" % (fx_mark(look), drawing(m)))
        touch(m)
        return m

    if laid:
        fx_laid(m, look, pictures, new, link)
        return finished()
    into_, raw, y = [], {}, -900
    burn = new(unreal.MaterialExpressionCustom, -450, 0, code=FX_WORDS + code, output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT4, description=name)

    def give(called, node, pin=""):
        into_.append((called, node, pin))

    if mesh:
        # On a body there is no particle: its colours are the material's own, for an instance to set.
        for called, value in (("Core", (1, 0.95, 0.8, 1)), ("Main", (1, 0.66, 0.2, 1)), ("Edge", (0.85, 0.26, 0.03, 1))):
            c = new(unreal.MaterialExpressionVectorParameter, -900, y, parameter_name={"Main": "Color"}.get(called, called), default_value=unreal.LinearColor(*value))
            all_ = new(unreal.MaterialExpressionAppendVector, -650, y)
            link(c, "", all_, "A")
            link(new(unreal.MaterialExpressionScalarParameter, -900, y + 90, parameter_name="Glow", default_value=1.0) if called == "Core" else new(unreal.MaterialExpressionConstant, -900, y + 90, r=1.0), "", all_, "B")
            give(called, all_)
            y += 200
        for called, value in (("Thick", 12.0), ("Speed", 1.0)):
            give(called, new(unreal.MaterialExpressionScalarParameter, -900, y, parameter_name=called, default_value=value))
            y += 100
        middle = new(unreal.MaterialExpressionObjectPositionWS, -1100, y)
        give("Normal", new(unreal.MaterialExpressionPixelNormalWS, -900, y))
    else:
        for called, node in (("Main", unreal.MaterialExpressionParticleColor), ("Core", 0), ("Edge", 1), ("More", 2)):
            if node is unreal.MaterialExpressionParticleColor:
                node = new(node, -900, y)
            else:
                node = new(unreal.MaterialExpressionDynamicParameter, -900, y, parameter_index=node, param_names=["%sR" % called, "%sG" % called, "%sB" % called, "%sA" % called])
            # Their first pin is three numbers or one, by the engine's version; four are put together here.
            rgb, all_ = new(unreal.MaterialExpressionAppendVector, -700, y), new(unreal.MaterialExpressionAppendVector, -600, y)
            if called == "Main":
                link(node, "", all_, "A")
                link(node, "A", all_, "B")
            else:
                raw[called] = node
                link(node, "%sR" % called, rgb, "A")
                link(node, "%sG" % called, rgb, "B")
                two = new(unreal.MaterialExpressionAppendVector, -650, y + 80)
                link(rgb, "", two, "A")
                link(node, "%sB" % called, two, "B")
                link(two, "", all_, "A")
                link(node, "%sA" % called, all_, "B")
            give(called, all_)
            y += 220
        middle = new(unreal.MaterialExpressionParticlePositionWS, -1100, y)
        give("UV", new(unreal.MaterialExpressionTextureCoordinate, -900, y + 80))
        if "leaf" not in on:  # what is cut out hides what is behind it, and may not ask how far that is
            give("Behind", new(unreal.MaterialExpressionSceneDepth, -900, y + 160))
        give("Ahead", new(unreal.MaterialExpressionPixelDepth, -900, y + 240))
    if mesh or "through" in on or "lean" in on or "wet" in on or "fleck" in on:
        give("P", less(new(unreal.MaterialExpressionWorldPosition, -1100, y + 320), middle, y + 320))
        give("Eye", less(new(unreal.MaterialExpressionCameraPositionWS, -1100, y + 400), middle, y + 400))
    if "hit" in on or "lean" in on:
        d = new(unreal.MaterialExpressionDynamicParameter, -900, y + 480, parameter_index=3, param_names=["HitX", "HitY", "HitZ", "HitAge"])
        a, b, c = [new(unreal.MaterialExpressionAppendVector, -700 + 60 * i, y + 480) for i in range(3)]
        link(d, "HitX", a, "A"), link(d, "HitY", a, "B"), link(a, "", b, "A"), link(d, "HitZ", b, "B"), link(b, "", c, "A"), link(d, "HitAge", c, "B")
        give("Hit" if "hit" in on else "Lean", c)
    give("Clock", new(unreal.MaterialExpressionTime, -900, y + 560))
    for i, called in enumerate(reads):
        # The instance of an effect that has its own names it; what is the same for all stands in here.
        t = new(unreal.MaterialExpressionTextureObjectParameter, -900, y + 640 + 120 * i, parameter_name=called, sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
        t.set_editor_property("texture", pictures[called])
        give(called, t)
    pins = []
    for called, _, _ in into_:
        pin = unreal.CustomInput()
        pin.set_editor_property("input_name", called)
        pins.append(pin)
    burn.set_editor_property("inputs", pins)
    for called, node, pin in into_:
        link(node, pin, burn, called)
    rgb, alpha = new(unreal.MaterialExpressionComponentMask, -200, 0, r=True, g=True, b=True, a=False), new(unreal.MaterialExpressionComponentMask, -200, 150, r=False, g=False, b=False, a=True)
    link(burn, "", rgb, "")
    link(burn, "", alpha, "")
    if lit:
        fx_lit(m, look, on, new, link, rgb, alpha, {called: node for called, node, _ in into_}, raw)
    # As bright to look at whatever the light; SameInAnyLight 0 gives its light as it is, in the engine's own measure.
    eye, much = new(unreal.MaterialExpressionEyeAdaptationInverse, -50, 0), new(unreal.MaterialExpressionScalarParameter, -200, 300, parameter_name="SameInAnyLight", default_value=1.0)
    link(rgb, "", eye, "LightValueInput")
    link(much, "", eye, "AlphaInput")
    if lit:
        [edit.delete_material_expression(m, e) for e in (eye, much)]
    else:
        edit.connect_material_property(eye, "", P.MP_EMISSIVE_COLOR)
    if "over" in on:
        edit.connect_material_property(alpha, "", P.MP_OPACITY)
    return finished()
