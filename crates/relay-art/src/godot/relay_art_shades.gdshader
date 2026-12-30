shader_type spatial;
// What is of two colours, written by relay-art: each stone, slate or board lies between them by a number of its own (CUSTOM0.x).
render_mode blend_mix, depth_draw_opaque, cull_back;

uniform vec4 albedo : source_color = vec4(1.0);
/** The other colour, times the first. */
uniform vec3 other = vec3(1.0);
uniform sampler2D albedo_texture : source_color, hint_default_white, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D orm_texture : hint_default_white, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D normal_texture : hint_normal, filter_linear_mipmap_anisotropic, repeat_enable;
uniform float roughness : hint_range(0.0, 1.0) = 1.0;
uniform float metallic : hint_range(0.0, 1.0) = 0.0;
uniform vec3 uv1_scale = vec3(1.0);

varying float own;

void vertex() {
	own = CUSTOM0.x;
	UV = UV * uv1_scale.xy;
}

void fragment() {
	vec3 orm = texture(orm_texture, UV).rgb;
	ALBEDO = albedo.rgb * texture(albedo_texture, UV).rgb * mix(vec3(1.0), other, own);
	AO = orm.r;
	ROUGHNESS = orm.g * roughness;
	METALLIC = orm.b * metallic;
	NORMAL_MAP = texture(normal_texture, UV).rgb;
}
