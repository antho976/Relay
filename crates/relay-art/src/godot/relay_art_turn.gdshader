shader_type spatial;
render_mode cull_disabled;
// Written by relay-art beside what turns to whoever looks (far.turning): one upright card, on it the picture of the side
// that is seen, and of the moment. Each copy begins at a moment of its own, by where it stands; in a MultiMesh its
// custom data's x is put to that. The same arithmetic is in c/far/see.c and unreal_py/art_far.py.

uniform sampler2D albedo_texture : source_color, filter_linear_mipmap_anisotropic, repeat_disable;
uniform sampler2D normal_texture : hint_normal, filter_linear_mipmap, repeat_disable;
uniform sampler2D orm_texture : hint_default_white, filter_linear_mipmap, repeat_disable;
uniform sampler2D emission_texture : source_color, hint_default_black, filter_linear_mipmap, repeat_disable;
uniform float emission_energy = 0.0;
/// Sides it was drawn from, moments of its clip, and how many pictures lie side by side on the sheet.
uniform int sides = 16;
uniform int frames = 1;
uniform int wide = 16;
/// How much of the sheet a picture is wide and high.
uniform vec2 cell = vec2(0.0625, 0.0625);
/// How long its clip is, seconds, and how fast it goes by.
uniform float seconds = 0.0;
uniform float speed = 1.0;
uniform vec3 mid = vec3(0.0);
/// Half a picture's width and height, metres, and from how far above it was drawn, radians.
uniform float reach = 1.0;
uniform float high = 1.0;
uniform float tilt = 0.0;
uniform float cut : hint_range(0.0, 1.0) = 0.4;
uniform float through : hint_range(0.0, 0.43) = 0.0;

varying vec2 on;
varying flat vec2 which;
varying flat vec3 right;
// How it stands in the world: of one of many in a MultiMesh only vertex() knows it.
varying flat vec3 model_x;
varying flat vec3 model_y;
varying flat vec3 model_z;

vec3 ours(vec3 p) { return vec3(p.x, -p.z, p.y); }
vec3 godots(vec3 p) { return vec3(p.x, p.z, -p.y); }

void vertex() {
	model_x = MODEL_MATRIX[0].xyz;
	model_y = MODEL_MATRIX[1].xyz;
	model_z = MODEL_MATRIX[2].xyz;
	mat4 back = inverse(MODEL_MATRIX);
	vec3 to = PROJECTION_MATRIX[3][3] > 0.5 ? ours((back * vec4(INV_VIEW_MATRIX[2].xyz, 0.0)).xyz) : ours((back * vec4(INV_VIEW_MATRIX[3].xyz, 1.0)).xyz) - mid;
	float turn = atan(to.x, -to.y);
	right = vec3(cos(turn), sin(turn), 0.0);
	vec2 corner = UV2.x > 1.5 ? vec2(0.5) : step(0.5, vec2(UV2.x, 1.0 - UV2.y));
	on = vec2(corner.x, 1.0 - corner.y);
	VERTEX = godots(mid + right * (corner.x * 2.0 - 1.0) * reach + vec3(0.0, 0.0, (corner.y * 2.0 - 1.0) * high));
	int side = int(floor(turn / TAU * float(sides) + 0.5 + float(sides))) % sides;
	float begun = fract(sin(dot(MODEL_MATRIX[3].xz, vec2(12.9898, 78.233))) * 43758.5453) + INSTANCE_CUSTOM.x;
	int moment = seconds > 0.0 ? int(floor(fract(TIME * speed / seconds + begun) * float(frames))) % frames : 0;
	int at = moment * sides + side;
	which = vec2(float(at % wide), float(at / wide));
	NORMAL = godots(vec3(sin(turn), -cos(turn), 0.0));
}

void fragment() {
	vec2 uv = (which + clamp(on, 0.002, 0.998)) * cell;
	vec4 c = texture(albedo_texture, uv), orm = texture(orm_texture, uv);
	vec3 t = vec3(texture(normal_texture, uv).xy * 2.0 - 1.0, 0.0);
	t.z = sqrt(max(1.0 - dot(t.xy, t.xy), 0.0));
	vec3 way = vec3(right.y * cos(tilt), -right.x * cos(tilt), sin(tilt)), up = cross(way, right);
	ALBEDO = c.rgb;
	ALPHA = c.a;
	ALPHA_SCISSOR_THRESHOLD = cut;
	AO = orm.r;
	AO_LIGHT_AFFECT = 0.5;
	ROUGHNESS = orm.g;
	METALLIC = orm.b;
	SPECULAR = 0.5 * (1.0 - 2.3 * through);
	EMISSION = texture(emission_texture, uv).rgb * emission_energy;
	NORMAL = normalize(mat3(VIEW_MATRIX) * (mat3(model_x, model_y, model_z) * godots(right * t.x + up * t.y + way * t.z)));
	// Off its own shadow, which falls from a card that faces the light.
	LIGHT_VERTEX = VERTEX + VIEW * reach;
}

/// A leaf sends a part of a lamp's light back and lets a part through. Godot's own BACKLIGHT is as bright whichever way a leaf hangs, and is
/// times its colour twice where that is told to it, so what comes through is summed here.
void light() {
	float nl = dot(NORMAL, LIGHT), nv = max(dot(NORMAL, VIEW), 0.001);
	vec3 much = LIGHT_COLOR * ATTENUATION;
	DIFFUSE_LIGHT += much / PI * (nl > 0.0 ? 1.0 * nl : through * -nl);
	if (nl > 0.0) {
		vec3 h = normalize(VIEW + LIGHT);
		float nh = clamp(dot(NORMAL, h), 0.0, 1.0), lh = 1.0 - clamp(dot(LIGHT, h), 0.0, 1.0);
		float a = max(ROUGHNESS * ROUGHNESS, 0.002), d = nh * nh * (a * a - 1.0) + 1.0;
		vec3 shine = mix(vec3(0.04 * (1.0 - 2.3 * through)), ALBEDO, METALLIC);
		SPECULAR_LIGHT += much * nl * (a * a / (PI * d * d)) * (0.5 / max(mix(2.0 * nl * nv, nl + nv, a), 0.001)) * mix(shine, min(25.0 * shine, vec3(1.0)), pow(lh, 5.0)) * SPECULAR_AMOUNT;
	}
}
