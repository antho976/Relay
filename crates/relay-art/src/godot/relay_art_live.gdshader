shader_type spatial;
// Light that changes, written by relay-art: a tube that flickers, a lamp that blinks, a core that swells and falls. All else is as in a
// StandardMaterial3D. SEEN_THROUGH is defined in the one for holograms and fields.
#ifdef SEEN_THROUGH
render_mode blend_mix, depth_draw_never, cull_disabled, shadows_disabled;
#else
render_mode blend_mix, depth_draw_opaque, cull_back;
#endif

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
uniform vec3 uv1_scale = vec3(1.0);
/** 1 blink, 2 strobe, 3 pulse, 4 flicker, 5 by steps. 0 is steady: set it from a script to stop it. */
uniform int live = 0;
/** Seconds a round takes, and how far on it begins. */
uniform float every = 1.0;
uniform float late = 0.0;
/** From which second of a round it is how bright. */
uniform vec2 steps[8];
uniform int step_count = 0;

varying flat float bright;

float luck(float n) {
	return fract(sin(n * 12.9898) * 43758.5453);
}

float now(float t) {
	float x = (t + late) / max(every, 0.001);
	float turn = floor(x);
	x -= turn;
	if (live == 1) {
		return x < 0.5 ? 1.0 : 0.0;
	}
	if (live == 2) {
		return x < 0.1 || (x >= 0.2 && x < 0.3) ? 1.0 : 0.0;
	}
	if (live == 3) {
		return 0.6 + 0.4 * cos(x * TAU);
	}
	if (live == 4) {
		turn = mod(turn, 64.0);
		float cell = floor((x - 0.25 - 0.45 * luck(turn + 1.0)) * 40.0);
		if (cell < 0.0 || cell >= 10.0) {
			return 0.96 + 0.04 * cos(x * every * 60.0);
		}
		float k = luck(cell + 17.0 * turn + 5.0);
		return k < 0.45 ? 0.08 : (k < 0.7 ? 0.5 : 1.0);
	}
	if (live == 5 && step_count > 0) {
		float much = steps[step_count - 1].y;
		for (int i = 0; i < step_count; i++) {
			if (x * every >= steps[i].x) {
				much = steps[i].y;
			}
		}
		return much;
	}
	return 1.0;
}

void vertex() {
	UV *= uv1_scale.xy;
	bright = now(TIME);
}

void fragment() {
	vec3 orm = texture(orm_texture, UV).rgb;
	vec4 face = texture(albedo_texture, UV);
	ALBEDO = albedo.rgb * face.rgb;
	AO = orm.r;
	ROUGHNESS = orm.g * roughness;
	METALLIC = orm.b * metallic;
	NORMAL_MAP = texture(normal_texture, UV).rgb;
	EMISSION = (emission.rgb + texture(emission_texture, UV).rgb) * emission_energy * bright;
#ifdef SEEN_THROUGH
	// Thin stuff hides more from the side.
	ALPHA = 1.0 - pow(1.0 - albedo.a * face.a, 1.0 / max(abs(dot(NORMAL, VIEW)), 0.08));
#endif
}
