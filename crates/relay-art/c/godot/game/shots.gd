extends SceneTree
## Each picture of shots.json as Godot draws it, under the same lamp, air and lens as shots.py asks of the tool: one sun of 3 W/m2 and
## an even grey all round, no tone. Taken twice: before one colour nothing else has, so that shots.py knows what is the thing, and before
## the grey, which is what glass and gauze let through.

const BEHIND := Color(1, 0, 1)
const SIDE := Vector2i(480, 360)


func ours(p: Array) -> Vector3:
	return Vector3(p[0], p[2], -p[1])


func _initialize() -> void:
	root.size = SIDE
	root.content_scale_size = SIDE
	await process_frame
	var lit := DirectionalLight3D.new()
	root.add_child(lit)
	lit.look_at_from_position(Vector3.ZERO, -ours([0.4, -0.6, 0.8]))
	lit.light_energy = 3.0 / PI
	lit.light_angular_distance = 0.53
	lit.shadow_enabled = true
	lit.directional_shadow_max_distance = 60.0
	var flat := Gradient.new()
	flat.offsets = [0.0]
	flat.colors = [Color("#808080")]
	var grey := GradientTexture2D.new()
	grey.gradient = flat
	var round_ := PanoramaSkyMaterial.new()
	round_.panorama = grey
	var air := Environment.new()
	air.background_mode = Environment.BG_COLOR
	air.background_color = BEHIND
	air.sky = Sky.new()
	air.sky.sky_material = round_
	air.ambient_light_source = Environment.AMBIENT_SOURCE_SKY
	air.reflected_light_source = Environment.REFLECTION_SOURCE_SKY
	air.tonemap_mode = Environment.TONE_MAPPER_LINEAR
	air.ssao_enabled = true
	var world := WorldEnvironment.new()
	world.environment = air
	root.add_child(world)
	var eye := Camera3D.new()
	eye.keep_aspect = Camera3D.KEEP_WIDTH
	eye.near = 0.02
	eye.far = 4000.0
	root.add_child(eye)
	var only := OS.get_environment("ONLY").split(",", false)
	for shot: Dictionary in JSON.parse_string(FileAccess.get_file_as_string("res://shots.json")):
		if only and not only.has(shot.name):
			continue
		var path := "res://art/%s/%s" % [shot.of, shot.scene + ".tscn" if shot.has("scene") else shot.file + ".glb"]
		if not ResourceLoader.exists(path):
			print("left %s: no %s" % [shot.name, path])
			continue
		var thing := (load(path) as PackedScene).instantiate() as Node3D
		var own: bool = shot.get("own", false) or shot.get("eye", false)
		if own:
			root.remove_child(world)
			lit.visible = false
		root.add_child(thing)
		for one: GeometryInstance3D in thing.find_children("*", "GeometryInstance3D", true, false):
			one.visibility_range_begin = 0.0
		if shot.has("clip"):
			var player: AnimationPlayer = thing.find_children("*", "AnimationPlayer", true, false)[0]
			player.play(shot.clip)
			player.seek(shot.time, true)
			player.pause()
		if shot.get("eye", false):
			(thing.get_node("Eye") as Camera3D).make_current()
		else:
			eye.make_current()
			eye.fov = rad_to_deg(2.0 * atan(18.0 / shot.lens))
			eye.look_at_from_position(ours(shot.from), ours(shot.to))
		for behind: String in ["", "-grey"] if not own else [""]:
			air.background_color = Color("#808080") if behind else BEHIND
			for i in 3 if behind else 12:
				await process_frame
			await RenderingServer.frame_post_draw
			root.get_texture().get_image().save_png("res://shots/%s%s.png" % [shot.name, behind])
		thing.free()
		if own:
			root.add_child(world)
			lit.visible = true
	quit()
