shader_type spatial;
// Glass whose clearness is painted (dust, grime, a wiped place), written by relay-art. Godot's own material has one word
// for all of a glass. Where it is clear this is Godot's own refraction; where it is not, a plain surface of its colour.
render_mode blend_mix, depth_draw_opaque, cull_back;

/** What its glass lays over what is behind it, and how much of that. */
uniform vec4 through : source_color = vec4(1.0, 1.0, 1.0, 0.1);
/** The colour of what is no glass. */
uniform vec4 albedo : source_color = vec4(1.0);
uniform sampler2D albedo_texture : source_color, hint_default_white, filter_linear_mipmap, repeat_enable;
uniform float roughness : hint_range(0.0, 1.0) = 1.0;
uniform float metallic : hint_range(0.0, 1.0) = 0.0;
/** Occlusion in red, roughness in green, metal in blue. */
uniform sampler2D orm_texture : hint_default_white, filter_linear_mipmap, repeat_enable;
uniform sampler2D normal_texture : hint_normal, filter_linear_mipmap, repeat_enable;
uniform vec4 emission : source_color = vec4(0.0, 0.0, 0.0, 1.0);
uniform sampler2D emission_texture : source_color, hint_default_black, filter_linear_mipmap, repeat_enable;
uniform float emission_energy = 1.0;
/** How much of it is glass: all of it, times the red of its picture. */
uniform float glass : hint_range(0.0, 1.0) = 1.0;
uniform sampler2D clear_texture : hint_default_white, filter_linear_mipmap, repeat_enable;
uniform float refraction : hint_range(-1.0, 1.0) = 0.05;
uniform float specular : hint_range(0.0, 1.0) = 0.5;
uniform vec3 uv1_scale = vec3(1.0);
uniform sampler2D screen_texture : hint_screen_texture, repeat_disable, filter_linear_mipmap;

void vertex() {
	UV *= uv1_scale.xy;
}

void fragment() {
	vec3 orm = texture(orm_texture, UV).rgb;
	vec3 own = texture(albedo_texture, UV).rgb;
	float clear = glass * texture(clear_texture, UV).r;
	float past = clear * (1.0 - through.a);
	AO = orm.r;
	ROUGHNESS = orm.g * roughness;
	METALLIC = orm.b * metallic;
	SPECULAR = specular;
	NORMAL_MAP = texture(normal_texture, UV).rgb;
	vec3 behind = textureLod(screen_texture, SCREEN_UV - NORMAL.xy * refraction, ROUGHNESS * 8.0).rgb;
	ALBEDO = mix(albedo.rgb * own, through.rgb * own, clear) * (1.0 - past);
	EMISSION = (emission.rgb + texture(emission_texture, UV).rgb) * emission_energy + behind * past;
}
