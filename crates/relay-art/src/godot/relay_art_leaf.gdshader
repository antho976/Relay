shader_type spatial;
// Leaves, needles, fern and grass, written by relay-art. Each leaf lies between two colours by a number of its own, is darker the deeper
// in the crown it hangs, lets light through from behind, and moves with the wind as far as its points say.
render_mode blend_mix, depth_draw_opaque, cull_disabled;

uniform vec4 albedo : source_color = vec4(1.0);
/** The other colour, times the first. */
uniform vec3 other = vec3(1.0);
uniform sampler2D albedo_texture : source_color, hint_default_white, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D normal_texture : hint_normal, filter_linear_mipmap_anisotropic, repeat_enable;
uniform float cut : hint_range(0.0, 1.0) = 0.4;
uniform float roughness : hint_range(0.0, 1.0) = 0.55;
/** How much light comes through from behind. */
uniform float through : hint_range(0.0, 1.0) = 0.45;
/** How far its tips go in the wind, metres, and how strong that is: 0 stills it. */
uniform float sway = 0.05;
uniform float wind = 1.0;
/** How dark it is where it hangs deepest. */
uniform float deep = 0.22;

varying vec3 own;
varying flat vec2 copy;

void vertex() {
	vec3 at = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
	own = vec3(CUSTOM0.x, UV2.y, CUSTOM0.y);
	copy = INSTANCE_CUSTOM.x > 0.0 ? INSTANCE_CUSTOM.xy : vec2(1.0);
	// A gust goes over the land; what is thin swings, and leaves shake by themselves.
	vec2 way = vec2(0.9, 0.44);
	float gust = 0.5 + 0.5 * sin(dot(at.xz, way) * 0.13 - TIME * 0.8) * (0.65 + 0.35 * sin(dot(at.xz, vec2(-0.07, 0.17)) + TIME * 0.37));
	float swing = sin(TIME * 1.7 + dot(at.xz, vec2(0.61, 0.43)));
	vec3 shake = sin(TIME * vec3(5.3, 6.1, 7.7) + at * 4.3 + own.x * 31.0);
	vec2 goes = way * (0.55 * gust + 0.22 * swing);
	vec3 to = sway * own.z * wind * (vec3(goes.x, -0.12 * gust, goes.y) + 0.13 * (0.3 + 0.7 * gust) * shake);
	VERTEX += (inverse(MODEL_MATRIX) * vec4(to, 0.0)).xyz;
}

void fragment() {
	vec4 leaf = texture(albedo_texture, UV);
	vec3 face = albedo.rgb * mix(vec3(1.0), other, own.x) * leaf.rgb * copy.x * vec3(copy.y, 1.0, 2.0 - copy.y) * mix(1.0, deep, own.y);
	ALPHA = leaf.a;
	ALPHA_SCISSOR_THRESHOLD = cut;
	ALBEDO = face;
	// Little of the sky gets in where it hangs deep.
	AO = 1.0 - 0.8 * own.y;
	NORMAL_MAP = texture(normal_texture, UV).rgb;
	ROUGHNESS = roughness;
	// A sheet with needles on it would mirror the sky as one pane, and white: each needle looks another way.
	SPECULAR = 0.18;
}

/// A leaf sends a part of a lamp's light back and lets a part through. Godot's own BACKLIGHT is as bright whichever way a leaf hangs, and is
/// times its colour twice where that is told to it, so what comes through is summed here.
void light() {
	float nl = dot(NORMAL, LIGHT), nv = max(dot(NORMAL, VIEW), 0.001);
	vec3 much = LIGHT_COLOR * ATTENUATION;
	DIFFUSE_LIGHT += much / PI * (nl > 0.0 ? (1.0 - through) * nl : through * -nl);
	if (nl > 0.0) {
		vec3 h = normalize(VIEW + LIGHT);
		float nh = clamp(dot(NORMAL, h), 0.0, 1.0), lh = 1.0 - clamp(dot(LIGHT, h), 0.0, 1.0);
		float a = max(ROUGHNESS * ROUGHNESS, 0.002), d = nh * nh * (a * a - 1.0) + 1.0;
		float shine = 0.08 * 0.18;
		SPECULAR_LIGHT += much * nl * (a * a / (PI * d * d)) * (0.5 / max(mix(2.0 * nl * nv, nl + nv, a), 0.001)) * mix(shine, min(25.0 * shine, 1.0), pow(lh, 5.0)) * SPECULAR_AMOUNT;
	}
}
