shader_type spatial;
// Cloth with a nap (velvet, wool, silk), written by relay-art. Godot's own materials have none: their rim is as bright
// in shadow as in light. This is Godot's light, Lambert and GGX, and over it the nap as glTF has it (KHR_materials_sheen):
// bright where cloth is seen from the side.
render_mode blend_mix, depth_draw_opaque, cull_disabled;

uniform vec4 albedo : source_color = vec4(1.0);
uniform sampler2D albedo_texture : source_color, hint_default_white, filter_linear_mipmap, repeat_enable;
uniform float roughness : hint_range(0.0, 1.0) = 1.0;
uniform float metallic : hint_range(0.0, 1.0) = 0.0;
/** Occlusion in red, roughness in green, metal in blue. */
uniform sampler2D orm_texture : hint_default_white, filter_linear_mipmap, repeat_enable;
uniform sampler2D normal_texture : hint_normal, filter_linear_mipmap, repeat_enable;
uniform vec4 sheen : source_color = vec4(0.5, 0.5, 0.5, 1.0);
uniform float sheen_roughness : hint_range(0.05, 1.0) = 0.4;
uniform vec4 emission : source_color = vec4(0.0, 0.0, 0.0, 1.0);
uniform sampler2D emission_texture : source_color, hint_default_black, filter_linear_mipmap, repeat_enable;
uniform float emission_energy = 1.0;
uniform vec3 uv1_scale = vec3(1.0);

void vertex() {
	UV *= uv1_scale.xy;
}

void fragment() {
	vec3 orm = texture(orm_texture, UV).rgb;
	ALBEDO = albedo.rgb * texture(albedo_texture, UV).rgb;
	AO = orm.r;
	ROUGHNESS = orm.g * roughness;
	METALLIC = orm.b * metallic;
	NORMAL_MAP = texture(normal_texture, UV).rgb;
	EMISSION = (emission.rgb + texture(emission_texture, UV).rgb) * emission_energy;
}

float fresnel(float x) {
	float y = 1.0 - x;
	return y * y * y * y * y;
}

void light() {
	float nl = clamp(dot(NORMAL, LIGHT), 0.0, 1.0);
	float nv = max(dot(NORMAL, VIEW), 0.001);
	vec3 h = normalize(VIEW + LIGHT);
	float nh = clamp(dot(NORMAL, h), 0.0, 1.0);
	float lh = clamp(dot(LIGHT, h), 0.0, 1.0);
	// LIGHT_COLOR has PI in it, and Godot takes a metal's share off what is summed here.
	vec3 much = LIGHT_COLOR * ATTENUATION * nl;
	DIFFUSE_LIGHT += much / PI;
	float a = max(ROUGHNESS * ROUGHNESS, 0.002);
	float d = nh * nh * (a * a - 1.0) + 1.0;
	float ggx = a * a / (PI * d * d);
	float seen = 0.5 / max(mix(2.0 * nl * nv, nl + nv, a), 0.001);
	vec3 f0 = mix(vec3(0.04), ALBEDO, METALLIC);
	SPECULAR_LIGHT += much * ggx * seen * mix(f0, vec3(1.0), fresnel(lh)) * SPECULAR_AMOUNT;
	// Charlie's sheen: threads that stand up, and catch light at their sides.
	float thin = 1.0 / max(sheen_roughness * sheen_roughness, 0.0025);
	float threads = (2.0 + thin) * pow(max(1.0 - nh * nh, 0.0), thin * 0.5) / (2.0 * PI);
	SPECULAR_LIGHT += much * sheen.rgb * threads / (4.0 * (nl + nv - nl * nv));
}
