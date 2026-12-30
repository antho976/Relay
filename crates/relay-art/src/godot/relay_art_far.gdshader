shader_type spatial;
render_mode cull_disabled;
// Written by relay-art beside what stands for others far away (far.impostor): one square that faces whoever looks, and
// on it the three pictures of the sheet that were seen from nearest there, each looked up where its own depth says.
// The same arithmetic, line for line, is c/far/see.c and unreal_py/art_far.py: a change to one is a change to all.
// A copy may be moved, turned and made larger, alone or in a MultiMesh.

uniform sampler2D albedo_texture : source_color, filter_linear_mipmap_anisotropic, repeat_disable;
uniform sampler2D normal_texture : hint_normal, filter_linear_mipmap, repeat_disable;
uniform sampler2D orm_texture : hint_default_white, filter_linear_mipmap, repeat_disable;
uniform sampler2D emission_texture : source_color, hint_default_black, filter_linear_mipmap, repeat_disable;
uniform float emission_energy = 0.0;
/// Pictures a side of the sheet, and how much of the sheet one is wide.
uniform int views = 12;
uniform float cell = 0.0833;
/// Whether it was seen from below too.
uniform bool all_round = false;
/// The middle of all pictures and half their width, metres, with z up as the recipe has it.
uniform vec3 mid = vec3(0.0);
uniform float reach = 1.0;
uniform float cut : hint_range(0.0, 1.0) = 0.4;
/// How much light comes through from behind: leaves.
uniform float through : hint_range(0.0, 0.43) = 0.0;

varying vec3 eye;
varying vec3 spot;
// How it stands in the world: of one of many in a MultiMesh only vertex() knows it.
varying flat vec3 model_x;
varying flat vec3 model_y;
varying flat vec3 model_z;

vec3 ours(vec3 p) { return vec3(p.x, -p.z, p.y); }
vec3 godots(vec3 p) { return vec3(p.x, p.z, -p.y); }
void ways(vec3 way, out vec3 right, out vec3 up) {
	right = abs(way.z) > 0.9999 ? vec3(1.0, 0.0, 0.0) : normalize(cross(vec3(0.0, 0.0, 1.0), way));
	up = cross(way, right);
}

void vertex() {
	model_x = MODEL_MATRIX[0].xyz;
	model_y = MODEL_MATRIX[1].xyz;
	model_z = MODEL_MATRIX[2].xyz;
	mat4 back = inverse(MODEL_MATRIX);
	// A lamp's shadow looks along its light, which has no place.
	if (PROJECTION_MATRIX[3][3] > 0.5) {
		eye = mid + normalize(ours((back * vec4(INV_VIEW_MATRIX[2].xyz, 0.0)).xyz)) * reach * 1000.0;
	} else {
		eye = ours((back * vec4(INV_VIEW_MATRIX[3].xyz, 1.0)).xyz);
	}
	// At rest three pictures stand crossed: the first is the one that turns, the others are left out.
	vec3 to = eye - mid;
	float far = max(length(to), reach * 1.05);
	vec3 right, up;
	ways(to / max(length(to), 1e-6), right, up);
	vec2 corner = UV2.x > 1.5 ? vec2(0.0) : (step(0.5, vec2(UV2.x, 1.0 - UV2.y)) * 2.0 - 1.0) * min(far / sqrt(far * far - reach * reach), 2.0);
	spot = mid + (right * corner.x + up * corner.y) * reach;
	VERTEX = godots(spot);
	NORMAL = godots(to / max(length(to), 1e-6));
}

vec3 way_of(vec2 at) {
	vec2 e = 2.0 * at / float(views - 1) - 1.0;
	vec2 p = all_round ? e : vec2(e.x + e.y, e.x - e.y) * 0.5;
	float z = 1.0 - abs(p.x) - abs(p.y);
	if (z < 0.0 && all_round) {
		p = (1.0 - abs(p.yx)) * vec2(p.x < 0.0 ? -1.0 : 1.0, p.y < 0.0 ? -1.0 : 1.0);
	}
	return normalize(vec3(p, all_round ? z : max(z, 0.0)));
}
vec2 place_of(vec3 v) {
	if (!all_round) {
		v.z = max(v.z, 0.0);
	}
	vec2 p = v.xy / (abs(v.x) + abs(v.y) + abs(v.z));
	if (all_round && v.z < 0.0) {
		p = (1.0 - abs(p.yx)) * vec2(p.x < 0.0 ? -1.0 : 1.0, p.y < 0.0 ? -1.0 : 1.0);
	}
	vec2 e = all_round ? p : vec2(p.x + p.y, p.x - p.y);
	return clamp(e * 0.5 + 0.5, 0.0, 1.0) * float(views - 1);
}

void look(vec2 at, float much, vec3 from, vec3 dir, vec3 to, vec2 dx, vec2 dy, inout vec4 color, inout vec3 n, inout vec4 orm, inout vec3 glow, inout vec4 sure, inout float surest) {
	vec3 way = way_of(at), right, up;
	ways(way, right, up);
	float slant = min(dot(dir, way), -0.05), high = 0.0;
	vec2 uv = vec2(0.5);
	vec3 p = vec3(0.0);
	for (int i = 0; i < 3; i++) {
		p = from + dir * ((dot(mid - from, way) + high) / slant) - mid;
		uv = vec2(0.5 + 0.5 * dot(p, right) / reach, 0.5 - 0.5 * dot(p, up) / reach);
		if (i < 2) {
			high = (textureGrad(orm_texture, (at + clamp(uv, 0.002, 0.998)) * cell, dx, dy).a * 2.0 - 1.0) * reach;
		}
	}
	if (any(lessThan(uv, vec2(0.0))) || any(greaterThan(uv, vec2(1.0)))) {
		return;
	}
	vec2 on = (at + uv) * cell;
	vec4 c = textureGrad(albedo_texture, on, dx, dy);
	vec3 t = vec3(textureGrad(normal_texture, on, dx, dy).xy * 2.0 - 1.0, 0.0);
	t.z = sqrt(max(1.0 - dot(t.xy, t.xy), 0.0));
	vec4 o = textureGrad(orm_texture, on, dx, dy);
	// Where its own depth is not the one it was looked up by, the ray went past an edge: that picture knows less of it.
	float more = (o.a * 2.0 - 1.0) * reach - high, side = dot(dir, way), off = more * sqrt(max(1.0 - side * side, 0.0)) / (reach * 0.016);
	// How far out it lies on the way to the eye, not on this picture's own.
	vec3 there = p + way * more;
	o.a = dot(there, to);
	float w = much * c.a / (1.0 + off * off);
	if (w > surest) {
		surest = w;
		sure = vec4(there, 1.0 / (1.0 + off * off));
	}
	color += vec4(c.rgb * w, w);
	n += (right * t.x + up * t.y + way * t.z) * w;
	orm += o * w;
	glow += textureGrad(emission_texture, on, dx, dy).rgb * w;
}

// How much of it a picture has at a place of the thing.
float has(vec2 at, vec3 p, vec2 dx, vec2 dy) {
	vec3 way = way_of(at), right, up;
	ways(way, right, up);
	vec2 uv = vec2(0.5 + 0.5 * dot(p, right) / reach, 0.5 - 0.5 * dot(p, up) / reach);
	return textureGrad(albedo_texture, (at + clamp(uv, 0.002, 0.998)) * cell, dx, dy).a;
}

void fragment() {
	vec3 dir = normalize(spot - eye), to = normalize(eye - mid);
	vec2 at = place_of(to), first = min(floor(at), vec2(float(views - 2))), in_ = at - first;
	// Three of the four round it, by how near each is; what is nearest counts for more than its share.
	vec3 much = vec3(min(1.0 - in_.x, 1.0 - in_.y), abs(in_.x - in_.y), min(in_.x, in_.y));
	much *= much;
	much /= much.x + much.y + much.z;
	vec2 dx = vec2(length(dFdx(spot)), 0.0) / (2.0 * reach) * cell, dy = vec2(0.0, length(dFdy(spot))) / (2.0 * reach) * cell;
	vec4 color = vec4(0.0), orm = vec4(0.0);
	vec3 n = vec3(0.0), glow = vec3(0.0);
	// Where the picture that is surest finds it, from the middle, and how sure that is.
	vec4 sure = vec4(0.0);
	float surest = 0.004;
	vec2 second = first + (in_.x > in_.y ? vec2(1.0, 0.0) : vec2(0.0, 1.0));
	look(first, much.x, eye, dir, to, dx, dy, color, n, orm, glow, sure, surest);
	look(second, much.y, eye, dir, to, dx, dy, color, n, orm, glow, sure, surest);
	look(first + vec2(1.0), much.z, eye, dir, to, dx, dy, color, n, orm, glow, sure, surest);
	float a = max(color.a, 1e-4);
	ALBEDO = color.rgb / a;
	// What is there is there from all sides: where one picture has nothing at that place, the others only seemed to meet something.
	ALPHA = 0.0;
	if (surest > 0.004) {
		ALPHA = (much.x * has(first, sure.xyz, dx, dy) + much.y * has(second, sure.xyz, dx, dy) + much.z * has(first + vec2(1.0), sure.xyz, dx, dy)) * min(3.0 * sure.w, 1.0);
	}
	ALPHA_SCISSOR_THRESHOLD = cut;
	orm /= a;
	AO = orm.r;
	// What lies deep in a crown is dark in the sun too.
	AO_LIGHT_AFFECT = 0.5;
	ROUGHNESS = orm.g;
	METALLIC = orm.b;
	// What lies deep in a crown mirrors no sky.
	SPECULAR = 0.5 * (1.0 - 2.3 * through);
	EMISSION = glow / a * emission_energy;
	mat3 model = mat3(model_x, model_y, model_z);
	NORMAL = normalize(mat3(VIEW_MATRIX) * (model * godots(n)));
	// Where it really is before the square: for its own shadow, and for what it stands in.
	vec3 there = eye + dir * ((dot(mid - eye, to) + orm.a) / min(dot(dir, to), -0.05));
	vec3 seen = VERTEX + mat3(VIEW_MATRIX) * (model * godots(there - spot));
	LIGHT_VERTEX = seen;
	// Two pictures of it, one from the eye and one from the sun, do not agree to a leaf's breadth where it is: with its shadow as near as it is
	// itself half of a crown lies in shadow that should not. A sun looks as a flat eye does.
	float sinks = PROJECTION_MATRIX[3][3] > 0.5 ? 0.2 * reach : 0.0;
	vec4 screen = PROJECTION_MATRIX * vec4(seen - vec3(0.0, 0.0, sinks), 1.0);
#if CURRENT_RENDERER == RENDERER_COMPATIBILITY
	DEPTH = screen.z / screen.w * 0.5 + 0.5;
#else
	DEPTH = screen.z / screen.w;
#endif
}

/// A leaf sends a part of a lamp's light back and lets a part through. Godot's own BACKLIGHT is as bright whichever way a leaf hangs, and is
/// times its colour twice where that is told to it, so what comes through is summed here.
void light() {
	float nl = dot(NORMAL, LIGHT), nv = max(dot(NORMAL, VIEW), 0.001);
	vec3 much = LIGHT_COLOR * ATTENUATION;
	DIFFUSE_LIGHT += much / PI * (nl > 0.0 ? 1.0 * nl : through * -nl);
	if (nl > 0.0) {
		vec3 h = normalize(VIEW + LIGHT);
		float nh = clamp(dot(NORMAL, h), 0.0, 1.0), lh = 1.0 - clamp(dot(LIGHT, h), 0.0, 1.0);
		float a = max(ROUGHNESS * ROUGHNESS, 0.002), d = nh * nh * (a * a - 1.0) + 1.0;
		vec3 shine = mix(vec3(0.04 * (1.0 - 2.3 * through)), ALBEDO, METALLIC);
		SPECULAR_LIGHT += much * nl * (a * a / (PI * d * d)) * (0.5 / max(mix(2.0 * nl * nv, nl + nv, a), 0.001)) * mix(shine, min(25.0 * shine, vec3(1.0)), pow(lh, 5.0)) * SPECULAR_AMOUNT;
	}
}
