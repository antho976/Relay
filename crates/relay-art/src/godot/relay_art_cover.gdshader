shader_type spatial;
// Ground and stone that wear up to four pictures by rule (tex.cover), written by relay-art: by how a place faces, how high it lies, what
// is worn, wet or trodden there. No UVs: it lies on from three sides by where it is in the world, so no two copies are alike.
// The same arithmetic, line for line, is c/render/cover.c and unreal_py/art_grown.py: a change to one is a change to all.
render_mode blend_mix, depth_draw_opaque, cull_back;

group_uniforms base;
uniform sampler2D base_color : source_color, hint_default_white, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D base_normal : hint_normal, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D base_orm : hint_default_white, filter_linear_mipmap_anisotropic, repeat_enable;
/** Metres one picture goes over, how much of it goes dry, how much larger it is read again far off, 1 along the UVs. */
uniform vec4 base_is = vec4(2.0, 0.0, 0.0, 0.0);
/** What it is on the whole, as light. */
uniform vec3 base_mean = vec3(0.3);
group_uniforms over_1;
uniform sampler2D over1_color : source_color, hint_default_white, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D over1_normal : hint_normal, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D over1_orm : hint_default_white, filter_linear_mipmap_anisotropic, repeat_enable;
/** Metres (0: there is none), dry, far. */
uniform vec4 over1_is = vec4(0.0);
/** From how upright to how upright it lies, on what share of that, in patches of so many metres. */
uniform vec4 over1_lies = vec4(0.0, 1.0, 1.0, 6.0);
/** How ragged its edge is, how much gathers low down, in a stream's bed, on a path. */
uniform vec4 over1_goes = vec4(0.5, 0.0, 0.0, 0.0);
/** Between which heights; none where both are one. */
uniform vec2 over1_high = vec2(0.0);
uniform vec3 over1_mean = vec3(0.3);
group_uniforms over_2;
uniform sampler2D over2_color : source_color, hint_default_white, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D over2_normal : hint_normal, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D over2_orm : hint_default_white, filter_linear_mipmap_anisotropic, repeat_enable;
uniform vec4 over2_is = vec4(0.0);
uniform vec4 over2_lies = vec4(0.0, 1.0, 1.0, 6.0);
uniform vec4 over2_goes = vec4(0.5, 0.0, 0.0, 0.0);
uniform vec2 over2_high = vec2(0.0);
uniform vec3 over2_mean = vec3(0.3);
group_uniforms over_3;
uniform sampler2D over3_color : source_color, hint_default_white, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D over3_normal : hint_normal, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D over3_orm : hint_default_white, filter_linear_mipmap_anisotropic, repeat_enable;
uniform vec4 over3_is = vec4(0.0);
uniform vec4 over3_lies = vec4(0.0, 1.0, 1.0, 6.0);
uniform vec4 over3_goes = vec4(0.5, 0.0, 0.0, 0.0);
uniform vec2 over3_high = vec2(0.0);
uniform vec3 over3_mean = vec3(0.3);
group_uniforms;
/** Layers in the stone and metres of one, streaks down it, how uneven. */
uniform float bands = 0.0;
uniform float band = 6.0;
uniform float streaks = 0.3;
uniform vec3 stain = vec3(0.07, 0.06, 0.05);
uniform float uneven = 0.5;
uniform float wear = 0.4;
uniform float dirt = 0.6;
/** Below that height it is wet. */
uniform bool wet_on = false;
uniform float wet = 0.0;
uniform float rain = 0.0;
uniform int seed = 1;
uniform float rings_each_second = 1.6;
uniform vec4 tint : source_color = vec4(1.0);

varying vec3 spot;
varying vec3 faces;
varying vec4 marks;
varying flat vec2 copy;

// The recipe's own axes: x, y ahead, z up.
vec3 ours(vec3 p) { return vec3(p.x, -p.z, p.y); }

void vertex() {
	spot = ours((MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz);
	faces = ours(normalize(MODEL_NORMAL_MATRIX * NORMAL));
	marks = vec4(UV2, CUSTOM0.xy);
	// Of one of many: how much lighter and warmer it is than the next.
	copy = INSTANCE_CUSTOM.x > 0.0 ? INSTANCE_CUSTOM.xy : vec2(1.0);
}

float corner(ivec3 c, vec3 f, uint dice) {
	uint h = (uint(c.x) * 2376512323u) ^ (uint(c.y) * 3625334849u) ^ (uint(c.z) * 3407524639u) ^ (dice * 2654435769u);
	h ^= h >> 15u; h *= 739982445u; h ^= h >> 12u; h *= 695872825u; h ^= h >> 15u; h &= 15u;
	float a = h < 8u ? f.x : f.y, b = h < 4u ? f.y : ((h == 12u || h == 14u) ? f.x : f.z);
	return ((h & 1u) == 0u ? a : -a) + ((h & 2u) == 0u ? b : -b);
}
float smooth_(vec3 p, uint dice) {
	ivec3 i = ivec3(floor(p));
	vec3 f = p - floor(p), w = f * f * f * (f * (f * 6.0 - 15.0) + 10.0);
	vec2 l[2];
	for (int k = 0; k < 2; k++) {
		l[k] = mix(vec2(corner(i + ivec3(0, 0, k), f - vec3(0.0, 0.0, float(k)), dice), corner(i + ivec3(0, 1, k), f - vec3(0.0, 1.0, float(k)), dice)),
				vec2(corner(i + ivec3(1, 0, k), f - vec3(1.0, 0.0, float(k)), dice), corner(i + ivec3(1, 1, k), f - vec3(1.0, 1.0, float(k)), dice)), w.x);
	}
	return mix(mix(l[0].x, l[0].y, w.y), mix(l[1].x, l[1].y, w.y), w.z);
}
float fine(vec3 p, uint dice, float close) {
	float h = 0.30 * smooth_(p * 17.0, dice + 80u) + 0.50 * smooth_(p * 47.0, dice + 81u);
	if (close > 0.0) {
		h += close * (0.60 * smooth_(p * 137.0, dice + 82u) + 0.45 * smooth_(p * 390.0, dice + 83u));
	}
	return h;
}
float ease(float a, float b, float x) { float t = clamp((x - a) / (b - a), 0.0, 1.0); return t * t * (3.0 - 2.0 * t); }

// How light a large reading is there, of its whole: never its colour, or one red leaf reddens the ground for a pace.
float light_of(vec3 c, vec3 mean) { return clamp((c.x + 2.0 * c.y + c.z) / max(mean.x + 2.0 * mean.y + mean.z, 0.04), 0.3, 2.2) - 1.0; }
vec2 leans(vec2 g) { return g * 2.0 - 1.004; }

// One tile from one side, small and 7.3 times as large: the large one hides that the small one repeats.
void side(sampler2D c, sampler2D n, sampler2D o, vec2 at, vec2 dx, vec2 dy, float much, float k, float off, float wide, float soft, float far, vec3 mean, inout vec3 color, inout vec2 ro, inout vec2 lean, inout vec3 tone) {
	vec2 a = at * k + vec2(off, off * 1.7), b = at * k / 7.3 + vec2(wide, wide * 1.7);
	a.y = -a.y; b.y = -b.y;
	float seen = max(length(dx), length(dy)) * k;
	dx *= vec2(k, -k) * 0.7; dy *= vec2(k, -k) * 0.7;
	// A blade of grass seven times as long is a stick: of what grows the large reading has the tufts alone.
	float small = max(seen * 0.7 / 7.3, 1e-6);
	vec2 gx = dx / 7.3 * max(soft / small, 1.0), gy = dy / 7.3 * max(soft / small, 1.0);
	// Its relief is for what is far off, where the small one has gone flat.
	float afar = ease(1.0 / 700.0, 1.0 / 90.0, seen);
	vec3 large = textureGrad(c, b, gx, gy).rgb;
	color += much * textureGrad(c, a, dx, dy).rgb * (1.0 + (0.18 + 0.37 * afar) * light_of(large, mean));
	lean += much * (leans(textureGrad(n, a, dx, dy).rg) + 0.8 * afar * leans(textureGrad(n, b, gx, gy).rg));
	// A third time, fifty times as large: what tells a mountain's wall from a sheet.
	far *= afar;
	if (far > 0.0) {
		float third = 0.25 + off / 0.31 * 0.23;
		vec2 e = at * k / 53.29 + vec2(third, third * 1.7);
		e.y = -e.y;
		lean += much * far * 0.9 * leans(textureGrad(n, e, dx / 53.29, dy / 53.29).rg);
		tone += much * clamp(textureGrad(c, e, dx / 53.29, dy / 53.29).rgb / max(mean, vec3(0.01)), 0.35, 1.8);
	}
	vec2 oa = textureGrad(o, a, dx, dy).rg;
	ro += much * vec2(oa.g, mix(oa.r, textureGrad(o, b, gx, gy).r, 0.45 * afar));
}
// Colour, roughness and openness, and how it leans. `is_`: metres, dry, far.
void tile(sampler2D c, sampler2D n, sampler2D o, vec3 p, vec3 x, vec3 y, vec3 w, vec3 is_, vec3 mean, out vec3 color, out vec2 ro, out vec3 lean) {
	float k = 1.0 / max(is_.x, 0.01), soft = is_.y > 0.0 ? 1.0 / 64.0 : 0.0;
	vec3 tone = vec3(0.0);
	vec2 one = vec2(0.0);
	color = vec3(0.0); ro = vec2(0.0); lean = vec3(0.0);
	if (w.x > 0.0) { side(c, n, o, p.yz, x.yz, y.yz, w.x, k, 0.0, 0.5, soft, is_.z, mean, color, ro, one, tone); lean.yz += one; one = vec2(0.0); }
	if (w.y > 0.0) { side(c, n, o, p.xz, x.xz, y.xz, w.y, k, 0.31, 0.67, soft, is_.z, mean, color, ro, one, tone); lean.xz += one; one = vec2(0.0); }
	if (w.z > 0.0) { side(c, n, o, p.xy, x.xy, y.xy, w.z, k, 0.62, 0.84, soft, is_.z, mean, color, ro, one, tone); lean.xy += one; }
	if (is_.z > 0.0) { color *= 1.0 + 0.6 * is_.z * ease(1.0 / 700.0, 1.0 / 90.0, max(length(x), length(y)) * k) * (tone - 1.0); }
}
// The rings that drops make on water that stands, one in some squares and elsewhere each time, and the breath of air over it.
vec3 ringed(vec3 q, uint dice, float clock) {
	vec2 at = floor(q.xy / 0.31);
	vec3 g = vec3(at.x * 0.731, at.y * 0.617, 0.5);
	float turn = smooth_(g, dice + 73u) * 19.7 + clock, age = fract(turn);
	g.z += 0.377 * floor(turn);
	vec2 own = fract(vec2(smooth_(g + vec3(3.1, -3.1, 0.0), dice + 73u), smooth_(g + vec3(7.7, -7.7, 0.0), dice + 73u)) * 19.7);
	vec2 d = q.xy - (at + 0.22 + 0.56 * own) * 0.31;
	float far = max(length(d), 0.0001), off = (far - age * 0.055) / 0.0075;
	float there = fract(smooth_(g + vec3(5.3, -5.3, 0.0), dice + 73u) * 19.7) < 0.45 ? 0.30 : 0.0;
	vec3 air = vec3(q.x / 0.19, q.y / 0.13, 0.4 + 0.3 * clock);
	return vec3(d / far * (there * (1.0 - age) * exp(-off * off * 0.5) * sin(off * 2.2)) + 0.022 * vec2(smooth_(air, dice + 74u), smooth_(air + vec3(9.7, 0.0, 0.0), dice + 74u)), 0.0);
}
// What grows, gone over to straw or to deep green.
vec3 aged(vec3 c, float much, float age) {
	vec3 straw = mix(c, c.g * vec3(1.42, 1.12, 0.42), ease(-0.02, 0.42, age) * much);
	return mix(straw, straw * vec3(0.42, 0.66, 0.62), ease(0.05, 0.50, -age) * much * 0.75);
}

struct Ground {
	vec3 color;
	vec3 lean;
	float rough;
	float open;
};
struct Here {
	vec3 p;
	vec3 x;
	vec3 y;
	vec3 w;
	float a;
	float b;
	float d;
	float up;
	float damp;
	float trod;
	float low;
	float age;
};

// How much of a coat there is at a place, before its own ragged edge is put on it.
float there_is(Here h, vec4 lies, vec4 goes, vec2 high, uint dice, uint nth) {
	float t = ease(min(lies.x, lies.y), max(lies.x, lies.y), h.up + goes.x * (0.10 * h.a + 0.12 * h.b));
	t = lies.x > lies.y ? 1.0 - t : t;
	t = min(t + goes.y * ease(0.25, 0.85, h.low + 0.2 * h.a), 1.0);
	if (high.x != high.y) {
		float z = h.p.z + goes.x * clamp(abs(high.y - high.x), 1.0, 30.0) * 0.4 * (h.a * 0.5 + h.b);
		float s = ease(min(high.x, high.y), max(high.x, high.y) + 0.001, z);
		t *= high.x > high.y ? 1.0 - s : s;
	}
	if (lies.z < 1.0 && t > 0.0) {
		vec3 q = h.p / max(lies.w, 0.01);
		float g = smooth_(q, dice + nth + 31u) + 0.5 * smooth_(q * 3.1, dice + nth + 41u), cut = (0.5 - lies.z) * 1.3;
		if (abs(g - cut) < 1.05) {
			g += 0.42 * smooth_(q * 9.7, dice + nth + 51u) + 0.30 * smooth_(q * 29.0, dice + nth + 61u);
		}
		t *= ease(cut - 0.30, cut + 0.30, g);
	}
	if (goes.z > 0.0 && h.damp > 0.0) {
		t = max(t, goes.z * ease(0.60, 0.80, h.up + 0.08 * h.b) * ease(0.30, 0.62, h.damp + 0.22 * h.a + 0.14 * h.b));
	}
	if (goes.w > 0.0 && h.trod > 0.0) {
		t = max(t, goes.w * ease(0.30, 0.62, h.trod + 0.22 * h.a + 0.14 * h.b));
	}
	return t;
}
void over(sampler2D c, sampler2D n, sampler2D o, Here h, vec4 is_, vec4 lies, vec4 goes, vec2 high, vec3 mean, uint dice, uint nth, inout Ground g) {
	if (is_.x <= 0.0) {
		return;
	}
	float t = there_is(h, lies, goes, high, dice, nth);
	if (t <= 0.004) {
		return;
	}
	t = ease(0.30, 0.70, t + (0.5 - clamp((g.open - 0.55) / 0.45, 0.0, 1.0)) * 0.55 * (1.0 - abs(2.0 * t - 1.0)));
	if (t <= 0.004) {
		return;
	}
	vec3 c2, l2;
	vec2 ro2;
	tile(c, n, o, h.p, h.x, h.y, h.w, is_.xyz, mean, c2, ro2, l2);
	c2 = aged(c2, is_.y, h.age);
	g.color = mix(g.color, c2 * max(1.0 + uneven * (0.15 * h.a + 0.30 * h.b + 0.25 * h.d), 0.2) * (0.70 + 0.30 * ro2.y), t);
	g.rough = mix(g.rough, ro2.x, t);
	g.lean = mix(g.lean, l2, t);
}

void fragment() {
	uint dice = uint(seed);
	Here h;
	Ground g;
	vec3 n = normalize(faces) * (FRONT_FACING ? 1.0 : -1.0);
	h.p = spot; h.x = dFdx(spot); h.y = dFdy(spot);
	h.w = n * n; h.w *= h.w; h.w /= h.w.x + h.w.y + h.w.z;
	h.w *= step(vec3(0.04), h.w); h.w /= h.w.x + h.w.y + h.w.z;
	float wide = max(base_is.x, 0.01);
	h.a = smooth_(h.p / (wide * 0.9), dice + 1u); h.b = smooth_(h.p / (wide * 4.1), dice + 2u); h.d = smooth_(h.p / (wide * 17.0), dice + 3u);
	// A land with water or paths says so by a last number of a half at most.
	bool land = marks.w < 0.55;
	h.damp = land ? marks.z : 0.0; h.trod = land ? min(marks.w * 2.0, 1.0) : 0.0; h.low = marks.y;
	vec2 ro;
	if (base_is.w > 0.5) {
		float k = 1.0 / wide;
		vec2 u = vec2(UV.x, 1.0 - UV.y) * k, dx = dFdx(UV) * k * 0.7, dy = dFdy(UV) * k * 0.7, v = u / 7.3 + vec2(0.5, 0.3);
		u.y = -u.y; v.y = -v.y;
		g.color = textureGrad(base_color, u, dx, dy).rgb * (1.0 + 0.4 * light_of(textureGrad(base_color, v, dx / 7.3, dy / 7.3).rgb, base_mean));
		vec2 l = leans(textureGrad(base_normal, u, dx, dy).rg);
		ro = textureGrad(base_orm, u, dx, dy).gr;
		// Along the UVs, worked out from how they change on the screen.
		vec3 across = h.x * dFdy(UV).y - h.y * dFdx(UV).y, along = h.y * dFdx(UV).x - h.x * dFdy(UV).x;
		float size = max(max(length(across), length(along)), 1e-12), turned = dFdx(UV).x * dFdy(UV).y - dFdx(UV).y * dFdy(UV).x < 0.0 ? -1.0 : 1.0;
		g.lean = (across * l.x - along * l.y) / size * turned;
	} else {
		tile(base_color, base_normal, base_orm, h.p, h.x, h.y, h.w, base_is.xyz, base_mean, g.color, ro, g.lean);
	}
	g.rough = ro.x; g.open = ro.y;
	// Less of the sky's light gets down into a cleft than onto a ridge.
	g.color *= 0.30 + 0.82 * ro.y;
	h.age = 0.0;
	if (base_is.y + over1_is.y + over2_is.y + over3_is.y > 0.0) {
		h.age = 0.45 * smooth_(h.p / (wide * 47.0), dice + 4u) + 0.40 * h.d + 0.28 * h.b + 0.10 * h.a;
		g.color = aged(g.color, base_is.y, h.age);
	}
	if (bands > 0.0) {
		float q = h.p.z / max(band, 0.01) + h.a * 0.10 + h.b * 0.45;
		float l = smooth_(vec3(0.37, 0.61, q), dice + 11u) * 1.3 + smooth_(vec3(0.13, 0.7, q * 3.1), dice + 12u) * 0.8;
		float warm = bands * smooth_(vec3(0.9, 0.2, q * 0.6), dice + 13u) * 0.35;
		g.color *= (1.0 + bands * clamp(l, -1.0, 1.0) * 0.75) * vec3(1.0 + warm, 1.0, 1.0 - warm);
	}
	float piece = h.damp + h.trod > 0.0 ? 0.0 : marks.z - 0.5;
	g.color *= max(1.0 + uneven * (0.18 * h.a + 0.38 * h.b + 0.42 * h.d + 0.9 * piece), 0.15);
	float steep = 1.0 - ease(0.30, 0.70, abs(n.z));
	if (streaks > 0.0 && steep > 0.0) {
		vec3 j = vec3(h.a * 0.25, 0.0, 0.0), q = vec3(h.p.xy, h.p.z / 16.0) / wide;
		float l1 = smooth_(q / 0.55 + j, dice + 21u), l2 = smooth_(q / 0.17 + j, dice + 22u), l3 = smooth_(q / 0.35 + j, dice + 23u);
		float dark = ease(0.05, 0.62, l1 + 0.6 * l2) * ease(-0.35, 0.35, h.b * 0.6 + h.d * 0.7 + 0.1) * steep * streaks;
		g.color = mix(g.color, g.color * min(stain * 2.6, vec3(1.0)), dark * 0.85);
		g.rough -= 0.15 * dark;
		float pale = ease(0.30, 0.75, l3) * ease(0.0, 0.5, h.d - h.b * 0.5) * steep * streaks;
		g.color = mix(g.color, min(g.color * 1.5 + 0.05, vec3(0.8)), pale * 0.45);
	}
	g.color = mix(g.color, min(g.color * 1.55 + 0.02, vec3(0.85)), marks.x * wear * 0.7);
	g.color *= 1.0 - vec3(0.70, 0.76, 0.83) * marks.y * dirt;
	h.up = n.z * 0.6 + normalize(n + g.lean * 0.5).z * 0.4;
	over(over1_color, over1_normal, over1_orm, h, over1_is, over1_lies, over1_goes, over1_high, over1_mean, dice, 1u, g);
	over(over2_color, over2_normal, over2_orm, h, over2_is, over2_lies, over2_goes, over2_high, over2_mean, dice, 2u, g);
	over(over3_color, over3_normal, over3_orm, h, over3_is, over3_lies, over3_goes, over3_high, over3_mean, dice, 3u, g);
	// Nearer than the pictures are fine, what they have no room for: pits and grains of centimetres down to millimetres.
	float dot_ = max(length(h.x), length(h.y)), close = clamp(1.7 - dot_ * 750.0, 0.0, 1.0), closer = clamp(1.7 - dot_ * 200.0, 0.0, 1.0);
	if (closer > 0.0) {
		float f = fine(h.p, dice, close);
		vec3 s = vec3(fine(h.p + vec3(0.0011, 0.0, 0.0), dice, close), fine(h.p + vec3(0.0, 0.0011, 0.0), dice, close), fine(h.p + vec3(0.0, 0.0, 0.0011), dice, close)) - f;
		g.color *= 1.0 + 0.75 * closer * clamp(f, -1.0, 1.0);
		g.lean -= closer * 4.5 * (s - n * dot(s, n));
		g.rough += 0.08 * closer * f;
	}
	if (wet_on) {
		float k = 1.0 - ease(wet, wet + 1.6, h.p.z + 0.8 * h.a);
		g.color *= 1.0 - 0.5 * k; g.rough = mix(g.rough, 0.28, 0.8 * k);
	}
	if (h.damp > 0.0) {
		float k = ease(0.35, 0.95, h.damp + 0.15 * h.a);
		g.color *= 1.0 - 0.45 * k; g.rough = mix(g.rough, 0.30, 0.75 * k);
	}
	float least = 0.12;
	if (rain > 0.0) {
		// What faces the sky is wet through, and a wall down which it runs nearly so; what is rough drinks and darkens.
		float k = min(rain * 1.6, 1.0) * ease(-0.55, 0.45, n.z + 0.25 * h.a), level = ease(0.90, 0.985, n.z);
		g.color *= 1.0 - 0.52 * k * clamp(g.rough, 0.2, 1.0);
		g.rough = mix(g.rough, 0.24, 0.70 * k);
		// The film on it lies smoother than what it is on.
		g.lean *= 1.0 - (0.38 + 0.16 * level) * k;
		if (level > 0.0) {
			// It stands in the joints first, then in the hollows, then wide.
			float pool = 0.80 * smooth_(h.p / 2.7, dice + 71u) + 0.35 * smooth_(h.p / 0.75, dice + 72u), deep = 0.5 - clamp((g.open - 0.55) / 0.45, 0.0, 1.0);
			float water = ease(0.0, 0.055, pool + 0.62 * deep + 0.5 * marks.y + 1.5 * (rain - 0.93)) * level;
			if (water > 0.0) {
				g.color *= 1.0 - 0.45 * water;
				g.rough = mix(g.rough, 0.035, water);
				g.lean = mix(g.lean, ringed(h.p, dice, TIME * rings_each_second), water);
				least = 0.12 - 0.09 * water;
			}
		}
	}
	vec3 way = normalize(n + g.lean);
	NORMAL = normalize((VIEW_MATRIX * vec4(way.x, way.z, -way.y, 0.0)).xyz);
	ROUGHNESS = clamp(g.rough, least, 1.0);
	METALLIC = 0.0;
	ALBEDO = clamp(g.color, 0.002, 0.92) * tint.rgb * copy.x * vec3(copy.y, 1.0, 2.0 - copy.y);
}
