shader_type spatial;
// Gauze, a veil, a curtain, written by relay-art: threads with room between them. Of the light its threads stop a part goes on through, so
// its back is lit too; looked at from the side more threads are in the way.
render_mode blend_mix, depth_prepass_alpha, cull_disabled;

/** Its colour, and how much of what is behind it hides. */
uniform vec4 albedo : source_color = vec4(1.0, 1.0, 1.0, 0.5);
uniform sampler2D albedo_texture : source_color, hint_default_white, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D orm_texture : hint_default_white, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D normal_texture : hint_normal, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D emission_texture : source_color, hint_default_white, filter_linear_mipmap, repeat_enable;
uniform float roughness : hint_range(0.0, 1.0) = 1.0;
/** How much of the light that its threads stop goes on through. */
uniform float through : hint_range(0.0, 1.0) = 0.45;
uniform vec4 emission : source_color = vec4(0.0, 0.0, 0.0, 1.0);
uniform float emission_energy = 1.0;
uniform vec3 uv1_scale = vec3(1.0);

void vertex() {
	UV = UV * uv1_scale.xy;
}

void fragment() {
	vec4 face = albedo * texture(albedo_texture, UV);
	NORMAL_MAP = texture(normal_texture, UV).rgb;
	ALBEDO = face.rgb;
	ALPHA = 1.0 - pow(max(1.0 - face.a, 0.0), 1.0 / max(abs(dot(NORMAL, VIEW)), 0.08));
	ROUGHNESS = texture(orm_texture, UV).g * roughness;
	SPECULAR = 0.2;
	EMISSION = emission.rgb * texture(emission_texture, UV).rgb * emission_energy;
}

void light() {
	float nl = dot(NORMAL, LIGHT);
	DIFFUSE_LIGHT += LIGHT_COLOR * ATTENUATION / PI * (nl > 0.0 ? (1.0 - through) * nl : through * -nl);
}
