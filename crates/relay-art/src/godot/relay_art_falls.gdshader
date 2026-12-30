shader_type spatial;
// Falling water, written by relay-art: threads of white that run down its UVs, which are metres. How much of it there is stands in UV2.
// The same arithmetic is c/render/water.c and unreal_py/art_grown.py.
render_mode blend_mix, depth_draw_opaque, cull_disabled;

uniform sampler2D white : source_color, hint_default_white, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D white_normal : hint_normal, filter_linear_mipmap_anisotropic, repeat_enable;
uniform float white_metres = 5.0;
uniform float ripple = 1.0;
uniform float foam = 1.0;
/** Metres a second it falls. */
uniform float speed = 6.0;

varying vec2 marks;
varying float up;

void vertex() {
	marks = UV2;
	up = normalize(MODEL_NORMAL_MATRIX * NORMAL).y;
}

void fragment() {
	float k = 1.0 / white_metres;
	vec2 u = vec2(UV.x, -(1.0 - UV.y - TIME * speed)) * k, dx = dFdx(UV) * k, dy = dFdy(UV) * k;
	vec2 g = textureGrad(white_normal, u, dx, dy).rg * 2.0 - 1.004;
	vec4 c = textureGrad(white, u, dx, dy);
	// No two breadths of it are alike.
	float some = textureGrad(white, vec2(UV.x * k * 0.23 + 0.41, -((1.0 - UV.y - TIME * speed) * k * 0.11 + 0.67)), dx * 0.23, dy * 0.23).a;
	float t = clamp((c.a * 1.75 + marks.x * 0.80 * min(foam, 1.5) - 1.94 + 0.62 * some) / 0.55, 0.0, 1.0);
	// Where it lies on a step and does not fall it is a thin film with some white in it.
	float lies = clamp((abs(up) - 0.55) / 0.35, 0.0, 1.0);
	float there = t * t * (3.0 - 2.0 * t) * (1.0 - 0.80 * lies * lies);
	// Under it the step is wet: dark, and smooth.
	float film = 0.55 * lies * clamp((some + marks.x * 0.5 - 0.35) / 0.35, 0.0, 1.0);
	float all = there + film * (1.0 - there), much = there / max(all, 0.001);
	ALPHA = all;
	ROUGHNESS = mix(0.12, 0.5, much);
	NORMAL_MAP = vec3(clamp(0.5 + 0.5 * g * ripple, 0.0, 1.0), 1.0);
	// Light goes through it as well as back from it.
	vec3 face = c.rgb * mix(0.05, 1.0, much);
	ALBEDO = face * 0.84;
}

/// A leaf sends a part of a lamp's light back and lets a part through. Godot's own BACKLIGHT is as bright whichever way a leaf hangs, and is
/// times its colour twice where that is told to it, so what comes through is summed here.
void light() {
	float nl = dot(NORMAL, LIGHT), nv = max(dot(NORMAL, VIEW), 0.001);
	vec3 much = LIGHT_COLOR * ATTENUATION;
	DIFFUSE_LIGHT += much / PI * (nl > 0.0 ? (0.50 / 0.84) * nl : (0.34 / 0.84) * -nl);
	if (nl > 0.0) {
		vec3 h = normalize(VIEW + LIGHT);
		float nh = clamp(dot(NORMAL, h), 0.0, 1.0), lh = 1.0 - clamp(dot(LIGHT, h), 0.0, 1.0);
		float a = max(ROUGHNESS * ROUGHNESS, 0.002), d = nh * nh * (a * a - 1.0) + 1.0;
		float shine = 0.08 * 0.5;
		SPECULAR_LIGHT += much * nl * (a * a / (PI * d * d)) * (0.5 / max(mix(2.0 * nl * nv, nl + nv, a), 0.001)) * mix(shine, min(25.0 * shine, 1.0), pow(lh, 5.0)) * SPECULAR_AMOUNT;
	}
}
