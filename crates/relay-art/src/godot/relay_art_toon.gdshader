shader_type spatial;
// Drawn things, written by relay-art for look("toon"): light falls in a few steps, with a clean edge between them, and
// nothing shines. The line round a thing is no part of this: it is a shell of its own, of a material no light falls on.
render_mode blend_mix, depth_draw_opaque, cull_disabled, specular_disabled;

/** In how many tones light falls: 2 is lit or not. */
uniform int steps : hint_range(1, 8) = 3;
/** How soft the edge between two of them is. */
uniform float edge : hint_range(0.0, 0.5) = 0.04;
uniform vec4 albedo : source_color = vec4(1.0);
uniform sampler2D albedo_texture : source_color, hint_default_white, filter_linear_mipmap, repeat_enable;
uniform sampler2D normal_texture : hint_normal, filter_linear_mipmap, repeat_enable;
uniform vec4 emission : source_color = vec4(0.0, 0.0, 0.0, 1.0);
uniform sampler2D emission_texture : source_color, hint_default_white, filter_linear_mipmap, repeat_enable;
uniform float emission_energy = 1.0;
uniform vec3 uv1_scale = vec3(1.0);
/** Whether the points have the colour and the picture only light, as those of a crowd do. */
uniform bool dyed = false;

void vertex() {
	UV *= uv1_scale.xy;
}

void fragment() {
	ALBEDO = albedo.rgb * texture(albedo_texture, UV).rgb;
	if (dyed) {
		ALBEDO *= COLOR.rgb;
	}
	ROUGHNESS = 1.0;
	METALLIC = 0.0;
	NORMAL_MAP = texture(normal_texture, UV).rgb;
	EMISSION = emission.rgb * texture(emission_texture, UV).rgb * emission_energy;
}

float stepped(float lit) {
	if (steps < 2) {
		return 1.0;
	}
	float t = lit * float(steps) - 0.5;
	float k = floor(t);
	float over = smoothstep(0.5 - edge * float(steps), 0.5 + edge * float(steps), t - k);
	return clamp((k + over) / float(steps - 1), 0.0, 1.0);
}

void light() {
	// How far off a lamp is dims it as a whole; which way a side faces and what stands before it is what falls in steps.
	float lit = clamp(dot(NORMAL, LIGHT), 0.0, 1.0);
	DIFFUSE_LIGHT += LIGHT_COLOR / PI * (LIGHT_IS_DIRECTIONAL ? stepped(lit * ATTENUATION) : stepped(lit) * ATTENUATION);
}
