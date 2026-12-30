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
	ALBEDO = face * 0.50;
	BACKLIGHT = face * 0.34;
}
