shader_type spatial;
// Glass, water in a jar, gems, written by relay-art. What is behind it is seen through it in its colour, bent a little, and it throws back
// what glass does. Godot's own is a film laid over what is behind: red wine in a green bottle is green in it, and grey glass is a mist.
// It sees nothing else that is seen through: Godot has no picture with that in it.
render_mode blend_mix, depth_draw_opaque, cull_back;

/** The colour white light has when it is through. */
uniform vec4 tint : source_color = vec4(1.0);
uniform sampler2D albedo_texture : source_color, hint_default_white, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D orm_texture : hint_default_white, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D normal_texture : hint_normal, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D emission_texture : source_color, hint_default_white, filter_linear_mipmap, repeat_enable;
uniform sampler2D screen : hint_screen_texture, repeat_disable, filter_linear_mipmap;
uniform sampler2D depths : hint_depth_texture, repeat_disable, filter_nearest;
uniform float roughness : hint_range(0.0, 1.0) = 0.0;
uniform float shine : hint_range(0.0, 1.0) = 0.5;
/** How far it bends what is behind it, a share of the picture. */
uniform float bends : hint_range(0.0, 0.2) = 0.05;
uniform vec4 emission : source_color = vec4(0.0, 0.0, 0.0, 1.0);
uniform float emission_energy = 1.0;
uniform vec3 uv1_scale = vec3(1.0);

void vertex() {
	UV = UV * uv1_scale.xy;
}


void fragment() {
	NORMAL_MAP = texture(normal_texture, UV).rgb;
	ROUGHNESS = clamp(texture(orm_texture, UV).g * roughness, 0.0, 1.0);
	METALLIC = 0.0;
	SPECULAR = shine;
	float f0 = 0.16 * shine * shine;
	float turned = 1.0 - clamp(dot(NORMAL, VIEW), 0.0, 1.0);
	float back = f0 + (1.0 - f0) * pow(turned, 5.0);
	// What is before the glass is not seen in it.
	vec2 at = SCREEN_UV - NORMAL.xy * bends;
	vec4 there = INV_PROJECTION_MATRIX * vec4(at * 2.0 - 1.0, textureLod(depths, at, 0.0).r, 1.0);
#if CURRENT_RENDERER == RENDERER_COMPATIBILITY
	there = INV_PROJECTION_MATRIX * vec4(vec3(at, textureLod(depths, at, 0.0).r) * 2.0 - 1.0, 1.0);
#endif
	if (there.z / there.w > VERTEX.z) {
		at = SCREEN_UV;
	}
	vec3 behind = textureLod(screen, at, ROUGHNESS * 6.0).rgb;
	ALBEDO = vec3(0.0);
	EMISSION = behind * tint.rgb * texture(albedo_texture, UV).rgb * (1.0 - back) + emission.rgb * texture(emission_texture, UV).rgb * emission_energy;
	ALPHA = 1.0;
}
