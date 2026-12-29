shader_type spatial;
// Many fish in one mesh, written by relay-art. Nothing of them has a bone and no script runs: what moves them is worked
// out here for each point, from the time and four marks of the point: how far along its fish it is and its fish's own
// moment in UV2, another number of that fish and how far out on a wing in the third UV, which Godot keeps in CUSTOM0.
render_mode blend_mix, depth_draw_opaque, cull_back;

uniform vec4 albedo : source_color = vec4(1.0);
uniform sampler2D albedo_texture : source_color, hint_default_white, filter_linear_mipmap, repeat_enable;
uniform float roughness : hint_range(0.0, 1.0) = 1.0;
uniform float metallic : hint_range(0.0, 1.0) = 0.0;
/** Occlusion in red, roughness in green, metal in blue. */
uniform sampler2D orm_texture : hint_default_white, filter_linear_mipmap, repeat_enable;
uniform sampler2D normal_texture : hint_normal, filter_linear_mipmap, repeat_enable;
/** How often a second a tail goes there and back. */
uniform float beat = 2.0;
/** How many waves are along one fish. */
uniform float waves = 1.0;
/** How far its line swings at the snout, in the middle and at the tail, metres. */
uniform vec3 swing = vec3(0.01, 0.005, 0.03);
/** How far the tips of its wings go up and down, metres: a ray's. */
uniform float wing = 0.0;
/** How long one of them is, metres. */
uniform float body = 0.3;
/** Radians a second that all of them go round; 0 for a school that goes straight on. */
uniform float around = 0.0;
/** How far each wanders about its place, metres. */
uniform float drift = 0.05;
/** 1 for what swings its tail up and down, as a dolphin. */
uniform float upright = 0.0;
/** Faster or slower, all of it. */
uniform float pace = 1.0;

varying float shade;

// The same sum as shoal_point in relay-art's own fish/shoal.c, there with y to the front and z up.
float line(float s) {
	float near = max(0.3 - s, 0.0) / 0.3;
	float far = min(pow(max(s - 0.3, 0.0) / 0.7, 1.6), 1.5);
	return swing.y + (swing.x - swing.y) * near * near + (swing.z - swing.y) * far;
}

void vertex() {
	float t = TIME * pace;
	vec4 marks = vec4(UV2, CUSTOM0.xy);
	float s = marks.x * 1.25;
	float q = beat * (0.85 + 0.3 * marks.z) * t + marks.y * 7.0;
	vec2 out_ = VERTEX.xz / max(length(VERTEX.xz), 0.0001);
	bool round_ = around != 0.0;
	vec3 ahead = round_ ? vec3(out_.y, 0.0, -out_.x) : vec3(0.0, 0.0, 1.0);
	vec3 side = upright > 0.5 ? vec3(0.0, 1.0, 0.0) : (round_ ? vec3(out_.x, 0.0, out_.y) : vec3(1.0, 0.0, 0.0));
	float bent = line(s) * sin(TAU * (waves * s - q));
	float next = line(s + 0.02) * sin(TAU * (waves * (s + 0.02) - q));
	float lift = wing * pow(marks.w, 1.2);
	vec3 at = VERTEX + side * bent + vec3(0.0, lift * sin(TAU * (q - waves * s - 0.12 * marks.w)), 0.0);
	float a = TAU * marks.y;
	float x = t * (0.5 + 0.4 * marks.z) / sqrt(max(body, 0.05));
	at += ahead * drift * sin(x * 0.9 + a) + vec3(0.0, 0.45 * drift * sin(x * 0.7 + a * 3.0), 0.0);
	// What faces sideways turns with the line, which leans by so much there.
	float lean = (next - bent) / (0.02 * max(body, 0.001));
	vec3 way = normalize(NORMAL + ahead * lean * dot(NORMAL, side) - side * lean * dot(NORMAL, ahead));
	float turn = around * t, c = cos(turn), n = sin(turn);
	mat3 spin = mat3(vec3(c, 0.0, -n), vec3(0.0, 1.0, 0.0), vec3(n, 0.0, c));
	VERTEX = spin * at;
	NORMAL = spin * way;
	TANGENT = spin * TANGENT;
	BINORMAL = spin * BINORMAL;
	// No two are of quite the same tone.
	shade = 0.82 + 0.30 * marks.z;
}

void fragment() {
	vec3 orm = texture(orm_texture, UV).rgb;
	ALBEDO = albedo.rgb * texture(albedo_texture, UV).rgb * shade;
	AO = orm.r;
	ROUGHNESS = orm.g * roughness;
	METALLIC = orm.b * metallic;
	NORMAL_MAP = texture(normal_texture, UV).rgb;
}
