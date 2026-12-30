shader_type spatial;
// A stream, a lake or a pool (world.water, tex.water), written by relay-art. It flows down its UVs, which are metres; what is under it is
// seen through it, bent and coloured by how much water lies between. Its points say how much white there is and how small a water it is
// (UV2), and how fast it goes (CUSTOM0). The same arithmetic is c/render/water.c and unreal_py/art_grown.py.
render_mode blend_mix, depth_draw_always, cull_back;

uniform sampler2D ripples : hint_normal, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D white : source_color, hint_default_white, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D screen : hint_screen_texture, repeat_disable, filter_linear_mipmap;
uniform sampler2D depths : hint_depth_texture, repeat_disable, filter_nearest;
/** Metres one picture goes over. */
uniform float ripple_metres = 4.0;
uniform float white_metres = 2.5;
uniform float ripple = 1.0;
uniform float foam = 1.0;
/** Metres a second where it goes fastest. */
uniform float speed = 1.6;
uniform float least_rough = 0.04;
/** What a metre of it takes of the light, and what it sends back of itself. */
uniform vec3 absorb = vec3(0.4, 0.15, 0.2);
uniform vec3 scatter = vec3(0.05, 0.08, 0.08);
uniform float bends : hint_range(0.0, 0.2) = 0.05;

varying vec4 marks;

void vertex() {
	marks = vec4(UV2, CUSTOM0.xy);
}

float ease(float a, float b, float x) { float t = clamp((x - a) / (b - a), 0.0, 1.0); return t * t * (3.0 - 2.0 * t); }
// One train of ripples.
vec2 train(vec2 at, vec2 dx, vec2 dy) { return textureGrad(ripples, vec2(at.x, -at.y), dx, dy).rg * 2.0 - 1.004; }
vec2 leans(vec2 u, vec2 dx, vec2 dy, float k, float long_, float clock) {
	vec2 v = vec2(k, k * long_);
	vec2 a = train(u * v + clock * vec2(0.013, 0.021), dx * v, dy * v);
	vec2 b = train(u.yx * v.yx * 2.3 + vec2(0.37, 0.61) + clock * vec2(-0.034, 0.019), dx.yx * v.yx * 2.3, dy.yx * v.yx * 2.3);
	vec2 c = train(u * v * 5.7 + vec2(0.13, 0.29) + clock * vec2(0.055, -0.041), dx * v * 5.7, dy * v * 5.7);
	return a + 0.45 * b.yx + 0.40 * c;
}
float read(vec2 at, vec2 dx, vec2 dy) { return textureGrad(white, vec2(at.x, -at.y), dx, dy).r; }
float behind(vec2 at, mat4 back) {
	float d = texture(depths, at).r;
#if CURRENT_RENDERER == RENDERER_COMPATIBILITY
	vec4 v = back * vec4(vec3(at, d) * 2.0 - 1.0, 1.0);
#else
	vec4 v = back * vec4(at * 2.0 - 1.0, d, 1.0);
#endif
	return -v.z / v.w;
}

void fragment() {
	// How small a water it is: a brook has no waves as long as a river's. Past a half it is a film over a step.
	float small = min(marks.y * 2.0, 1.0), film = max(marks.y * 2.0 - 1.0, 0.0);
	float fast = marks.z, long_ = 1.0 / (1.15 + 0.7 * fast), w0 = (1.0 + 0.9 * small) / white_metres, drop = ease(0.55, 0.95, fast);
	vec2 dx = dFdx(UV), dy = dFdy(UV), w = w0 * vec2(1.0, long_);
	// Two moments of its flow, each fading in and out, hide that both start again.
	vec2 phase = fract(TIME / 2.6 + vec2(0.0, 0.5)), part = 1.0 - abs(2.0 * phase - 1.0), lean = vec2(0.0);
	float net = 0.0, thick = 0.0;
	for (int i = 0; i < 2; i++) {
		vec2 u = vec2(UV.x, 1.0 - UV.y - fast * speed * ((i == 0 ? phase.x : phase.y) - 0.5) * 2.6) + float(i) * vec2(0.37, 1.31);
		float much = i == 0 ? part.x : part.y;
		lean += much * leans(u, dx, dy, (1.0 + 1.6 * small) / ripple_metres, long_, TIME);
		net += much * (read(u * w, dx * w, dy * w) * 0.6 + read(u * w * 2.7 + vec2(0.2, 0.7), dx * w * 2.7, dy * w * 2.7) * 0.4);
		if (drop > 0.0) {
			vec2 t1 = w0 * vec2(0.8, 0.088), t2 = w0 * vec2(2.3, 0.253);
			thick += much * (read(u * t1 + vec2(0.13, 0.221), dx * t1, dy * t1) * 0.6 + read(u * t2 + vec2(0.57, 0.969), dx * t2, dy * t2) * 0.4);
		}
	}
	// Two pictures one through the other are flatter than either: as much of it as they lost is given back.
	float back = 1.0 / sqrt(dot(part, part));
	net = 0.42 + (net - 0.42) * back; thick = 0.42 + (thick - 0.42) * back; lean *= back;
	// Only where it breaks.
	float breaks = min(marks.x * foam, 1.0);
	float lies = ease(0.0, 0.20, net * 0.95 + breaks * 0.98 - 0.90) * ease(0.02, 0.2, breaks);
	vec3 color = vec3(0.84, 0.88, 0.90);
	if (drop > 0.0) {
		lies = mix(lies, ease(0.02, 0.42, thick * 1.1 + breaks * 0.62 - 0.62), drop);
		color *= mix(vec3(1.0), pow(vec3(0.50 + 0.50 * ease(0.15, 0.75, thick)), vec3(1.25, 1.05, 0.95)), drop);
	}
	// White on what is under it: clear water, or a film of it, which darkens what it wets and shines.
	float foamy = lies + (1.0 - lies) * 0.78 * film;
	color = mix(vec3(0.012), color, lies / max(foamy, 0.001));
	lean *= ripple * (0.14 + 0.95 * fast);
	// Along the UVs, worked out from how they change on the screen.
	vec3 sx = dFdx(VERTEX), sy = dFdy(VERTEX), across = sx * dy.y - sy * dx.y, along = sy * dx.x - sx * dy.x;
	float turned = dx.x * dy.y - dx.y * dy.x < 0.0 ? -1.0 : 1.0;
	vec3 level = NORMAL;
	NORMAL = normalize(level + (normalize(across + 1e-9) * lean.x - normalize(along + 1e-9) * lean.y) * turned);
	// Ripples too small to be seen one by one are a duller mirror, not a smooth one.
	ROUGHNESS = mix(least_rough + (0.05 + 0.22 * ease(0.002, 0.10, max(length(dx), length(dy)))) * clamp(ripple * (0.3 + 2.0 * fast), 0.0, 1.0), 0.6, lies);
	SPECULAR = 0.25;
	METALLIC = 0.0;
	// What is seen through it, moved by how it leans, never what stands before it.
	float here = -VERTEX.z;
	vec2 to = SCREEN_UV + (NORMAL.xy - level.xy) * bends * vec2(1.0, -1.0) / max(here * 0.2, 1.0);
	float deep = behind(to, INV_PROJECTION_MATRIX) - here;
	if (deep < 0.0) {
		to = SCREEN_UV;
		deep = max(behind(to, INV_PROJECTION_MATRIX) - here, 0.0);
	}
	// Along the ray, not straight into the picture.
	deep *= length(VERTEX) / max(here, 0.001);
	vec3 left = exp(-(absorb + scatter) * min(deep, 200.0));
	// What it sends back itself is lit as a dull thing is; what comes up from the ground has its light already.
	ALBEDO = mix((1.0 - left) * scatter / max(absorb + scatter, vec3(1e-4)), color, foamy);
	EMISSION = textureLod(screen, to, 0.0).rgb * left * (1.0 - foamy) * 0.96;
	// At its rim it goes over into the ground.
	ALPHA = clamp(deep / 0.03 + foamy, 0.0, 1.0);
}
