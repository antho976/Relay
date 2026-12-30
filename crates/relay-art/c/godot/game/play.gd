extends SceneTree
## The small game of c/godot/game: what an export is for, done with it. A line for each thing tried: ok or BAD, and why.

var art := {}          # file name -> path of every file that was exported
var ground: StaticBody3D


func say(good: bool, what: String, more = "") -> void:
	print("%s %s%s" % ["ok " if good else "BAD", what, ": " + str(more) if str(more) != "" else ""])


func made(file: String) -> Node3D:
	if not art.has(file):
		print("left %s: not among the exports" % file)
		return null
	var scene := load(art[file]) as PackedScene
	if scene == null:
		say(false, file, "does not load")
		return null
	var node := scene.instantiate() as Node3D
	root.add_child(node)
	return node


func first(of: Node, kind: String) -> Node:
	var all := of.find_children("*", kind, true, false)
	return all[0] if all else null


func box(of: Node3D) -> AABB:
	var all := AABB()
	var begun := false
	for m: MeshInstance3D in of.find_children("*", "MeshInstance3D", true, false):
		var b := m.global_transform * m.get_aabb()
		all = all.merge(b) if begun else b
		begun = true
	return all


func frames(n: int) -> void:
	for i in n:
		await physics_frame


func _initialize() -> void:
	await process_frame
	for d in DirAccess.get_directories_at("res://art"):
		for f in ResourceLoader.list_directory("res://art/" + d):
			if not f.ends_with("/"):
				art[f] = "res://art/%s/%s" % [d, f]
	ground = StaticBody3D.new()
	var flat := CollisionShape3D.new()
	flat.shape = WorldBoundaryShape3D.new()
	ground.add_child(flat)
	root.add_child(ground)
	for t in [everything, props, walks, strikes, falls, speaks, drives, swims, waves, stages, far, levels, drops, sets, burns, phone]:
		await t.call()
	quit()


## Each file there is loads, wears materials of its own and no slot is empty.
func everything() -> void:
	var n := 0
	for f: String in art:
		if f.ends_with(".import") or f.ends_with(".gdshaderinc"):
			continue
		var it: Resource = load(art[f]) if ResourceLoader.exists(art[f]) else null
		if it == null:
			if not f.ends_with(".json") and not f.ends_with(".exr"):
				say(false, art[f], "is nothing to Godot")
			continue
		n += 1
		if f.ends_with(".gdshader") and (it as Shader).get_shader_uniform_list().is_empty():
			say(false, f, "has no uniforms: it does not compile")
		if f.ends_with(".gd") and not (it as GDScript).can_instantiate() and not (it as GDScript).is_tool():
			say(false, f, "does not run")
		if not (it is PackedScene):
			continue
		var node: Node = it.instantiate()
		for m: MeshInstance3D in node.find_children("*", "MeshInstance3D", true, false):
			for i in m.mesh.get_surface_count():
				var on := m.get_active_material(i)
				if on == null:
					say(false, art[f], "%s wears nothing on surface %d" % [m.name, i])
				elif (on.resource_path == "" or on.resource_path.contains("::")) and not art[f].contains("/phone/"):
					say(false, art[f], "%s wears a material of the .glb's own, %s, not a .tres" % [m.name, on.resource_name])
		node.free()
	say(n > 0, "everything loads", "%d files" % n)


## A crate falls no further than the ground, a body meets it, and one walks through the arch and not through its side.
func props() -> void:
	var crate := made("SM_Crate.glb")
	if crate == null:
		return
	var body := first(crate, "StaticBody3D") as StaticBody3D
	say(body != null, "SM_Crate has a body to bump into")
	var b := box(crate)
	say(absf(b.size.y - 0.51) < 0.03 and absf(b.position.y) < 0.02, "SM_Crate stands on the ground at its size", b)
	await frames(2)
	var space := crate.get_world_3d().direct_space_state
	var down := space.intersect_ray(PhysicsRayQueryParameters3D.create(Vector3(0, 3, 0), Vector3(0, -1, 0)))
	say(not down.is_empty() and absf(down.position.y - 0.5) < 0.03, "one stands on top of SM_Crate", down.get("position"))
	crate.free()
	var arch := made("SM_Arch.glb")
	if arch:
		await frames(2)
		var through := space.intersect_ray(PhysicsRayQueryParameters3D.create(Vector3(0, 1, 3), Vector3(0, 1, -3)))
		var into := space.intersect_ray(PhysicsRayQueryParameters3D.create(Vector3(0.95, 1, 3), Vector3(0.95, 1, -3)))
		say(through.is_empty(), "one walks through SM_Arch", through.get("position", ""))
		say(not into.is_empty(), "and not through its side")
		arch.free()


## A person walks by the blend space, its feet land and are told, and none slides.
func walks() -> void:
	for file in ["SK_Hero.glb", "SK_Wolf.glb", "SK_Walker.glb", "SK_Village_01.glb"]:
		var who := made(file)
		if who == null:
			continue
		var sk := first(who, "Skeleton3D") as Skeleton3D
		var player := first(who, "AnimationPlayer") as AnimationPlayer
		var steps := [0]
		var ear := who.get_node_or_null("Events")
		if ear:
			ear.happened.connect(func(event, _bone, _long): if event == &"footstep": steps[0] += 1)
		say(player.has_animation("Walk"), "%s can walk" % file, player.get_animation_list().size())
		if not player.has_animation("Walk"):
			who.free()
			continue
		var clip := player.get_animation("Walk")
		say(clip.loop_mode != Animation.LOOP_NONE, "%s: Walk goes round" % file)
		player.play("Walk")
		var least := INF
		var foot := sk.find_bone("foot_l")
		var swing := [INF, -INF]
		for i in 120:
			await process_frame
			sk.force_update_all_bone_transforms()
			for n in sk.get_bone_count():
				least = minf(least, sk.get_bone_global_pose(n).origin.y)
			if foot >= 0:
				var z := sk.get_bone_global_pose(foot).origin.z
				swing = [minf(swing[0], z), maxf(swing[1], z)]
		say(least > -0.05, "%s: no bone goes into the ground" % file, "%.3f" % least)
		say(foot < 0 or swing[1] - swing[0] > 0.1, "%s: its feet go to and fro" % file, swing)
		say(ear != null and steps[0] >= 2, "%s: its steps are told" % file, steps[0])
		who.free()
	var hero := made("SK_Hero.glb")
	if hero:
		var tree := hero.get_node_or_null("Locomotion") as AnimationTree
		say(tree != null, "SK_Hero has a blend space")
		if tree:
			tree.active = true
			var sk := first(hero, "Skeleton3D") as Skeleton3D
			var hip := sk.find_bone("pelvis")
			var worst := 0.0
			var was := Vector3.INF
			for i in 180:
				tree.set("parameters/blend_position", Vector2(0, i / 180.0 * 4.0) if tree.tree_root is AnimationNodeBlendSpace2D else i / 180.0 * 4.0)
				await process_frame
				var at := sk.get_bone_global_pose(hip).origin
				if was.is_finite():
					worst = maxf(worst, at.distance_to(was))
				was = at
			say(worst < 0.08 and worst > 0.0005, "SK_Hero goes from standing to a run with no jump", "%.3f m a frame at most" % worst)
		hero.free()


## A blow hits when it is told to, and a hand holds what it holds.
func strikes() -> void:
	var who := made("SK_Hero.glb")
	if who == null:
		return
	var player := first(who, "AnimationPlayer") as AnimationPlayer
	var heard := []
	who.get_node("Events").happened.connect(func(event, bone, _long): heard.append([event, bone]))
	player.play("Strike")
	var t := 0.0
	while player.is_playing() and t < 6.0:
		await process_frame
		t += 1.0 / 60.0
	say(heard.any(func(e): return e[0] == &"hit"), "SK_Hero: its blow hits", heard)
	say(player.get_animation("Strike").has_marker("hit"), "and a marker says when")
	var socket := who.find_child("grip_r", true, false) as BoneAttachment3D
	say(socket != null and socket.bone_idx >= 0, "SK_Hero has its socket", socket)
	who.free()


## Let go, a body falls, lies still and stays whole.
func falls() -> void:
	for file in ["SK_Hero.glb", "SK_Wolf.glb"]:
		var who := made(file)
		if who == null:
			continue
		var all := first(who, "PhysicalBoneSimulator3D") as PhysicalBoneSimulator3D
		var sk := first(who, "Skeleton3D") as Skeleton3D
		say(all != null, "%s has a ragdoll" % file)
		if all == null:
			who.free()
			continue
		who.position.y = 0.3
		await frames(2)
		all.active = true
		all.physical_bones_start_simulation()
		var parts := all.find_children("*", "PhysicalBone3D", true, false)
		var fast := 0.0
		for i in 360:
			await physics_frame
			for p: PhysicalBone3D in parts:
				fast = maxf(fast, p.linear_velocity.length())
		var far := 0.0
		var low := INF
		var still := 0.0
		for p: PhysicalBone3D in parts:
			far = maxf(far, Vector2(p.global_position.x, p.global_position.z).length())
			low = minf(low, p.global_position.y)
			still = maxf(still, p.linear_velocity.length())
		say(far < 3.0 and fast < 15.0, "%s falls where it stands" % file, "%.2f m away, %.1f m/s at most" % [far, fast])
		say(low > -0.1, "%s lies on the ground" % file, "%.3f" % low)
		say(still < 0.5, "%s comes to rest in six seconds" % file, "%.2f m/s" % still)
		var worst := 0.0
		for n in sk.get_bone_count():
			var up := sk.get_bone_parent(n)
			if up >= 0:
				worst = maxf(worst, absf(sk.get_bone_global_pose(n).origin.distance_to(sk.get_bone_global_pose(up).origin) - sk.get_bone_global_rest(n).origin.distance_to(sk.get_bone_global_rest(up).origin)))
		say(worst < 0.08, "%s: no joint comes apart" % file, "%.3f m" % worst)
		who.free()


## A face moves in its clip.
func speaks() -> void:
	var who := made("SK_Hero.glb")
	if who == null:
		return
	var player := first(who, "AnimationPlayer") as AnimationPlayer
	var moved := {}
	player.play("Talk")
	for i in 240:
		await process_frame
		for m: MeshInstance3D in who.find_children("*", "MeshInstance3D", true, false):
			for k in m.get_blend_shape_count():
				if m.get_blend_shape_value(k) > 0.2:
					moved[str(m.mesh.get_blend_shape_name(k))] = true
	say(moved.size() >= 3, "SK_Hero speaks with its face", moved.keys())
	who.free()


## Wheels turn as far as the car goes, and a door opens.
func drives() -> void:
	var car := made("SK_Car.glb")
	if car == null:
		return
	var player := first(car, "AnimationPlayer") as AnimationPlayer
	var sk := first(car, "Skeleton3D") as Skeleton3D
	var wheel := sk.find_bone("wheel_front_l")
	say(player.has_animation("drive") and wheel >= 0, "SK_Car can drive", player.get_animation_list())
	if player.has_animation("drive"):
		player.play("drive")
		var turned := 0.0
		var was := sk.get_bone_pose_rotation(wheel)
		for i in 60:
			await process_frame
			var now := sk.get_bone_pose_rotation(wheel)
			turned += was.angle_to(now)
			was = now
		say(turned > 1.0, "its wheels turn", "%.1f radians a second" % turned)
	player.play("open_doors")
	player.advance(player.get_animation("open_doors").length)
	sk.force_update_all_bone_transforms()
	var door := sk.find_bone("door_front_l")
	say(sk.get_bone_pose_rotation(door).angle_to(sk.get_bone_rest(door).basis.get_rotation_quaternion()) > 0.4, "its door opens")
	var seats := car.find_children("seat_*", "BoneAttachment3D", true, false)
	say(seats.size() >= 2, "it has seats", seats.size())
	say(box(car).size.z > box(car).size.x, "it faces along z", box(car).size)
	car.free()


## A shoal's points have the marks its shader reads.
func swims() -> void:
	var shoal := made("SM_Shoal.glb")
	if shoal == null:
		return
	var m := first(shoal, "MeshInstance3D") as MeshInstance3D
	var a := m.mesh.surface_get_arrays(0)
	say(a[Mesh.ARRAY_TEX_UV2] != null and a[Mesh.ARRAY_CUSTOM0] != null, "SM_Shoal has its marks")
	say(m.get_active_material(0) is ShaderMaterial, "and its shader", m.get_active_material(0))
	shoal.free()


func waves() -> void:
	var flag := made("SK_Flag.glb")
	if flag == null:
		return
	var player := first(flag, "AnimationPlayer") as AnimationPlayer
	var sk := first(flag, "Skeleton3D") as Skeleton3D
	var clip: String = player.get_animation_list()[0]
	player.play(clip)
	var end := sk.get_bone_count() - 1
	var much := AABB(sk.get_bone_global_pose(end).origin, Vector3.ZERO)
	for i in 120:
		await process_frame
		much = much.expand(sk.get_bone_global_pose(end).origin)
	say(much.size.length() > 0.05, "SK_Flag waves", much.size)
	flag.free()


## One state at a time is seen and met.
func stages() -> void:
	var it := made("SM_Box_damage.tscn")
	if it == null:
		return
	await frames(2)
	for state in it.get_child_count():
		it.state = state
		await frames(2)
		var seen := 0
		var met := 0
		for one: Node3D in it.get_children():
			seen += int(one.visible)
			met += int(one.find_children("*", "CollisionShape3D", true, false).any(func(s): return not s.disabled))
		say(seen == 1 and met == 1, "SM_Box in state %d" % state, "%d seen, %d met" % [seen, met])
	it.free()


## What stands for a thing far away takes over, and not both are drawn.
func far() -> void:
	for file in ["SM_Oak_Far.tscn", "SM_Oak_Cards.tscn", "SM_Walker_Far.tscn", "SM_Group_Far.tscn"]:
		var it := made(file)
		if it == null:
			continue
		var stand := it.get_node("Far")
		var near := it.get_node("Near")
		var a := first(stand, "GeometryInstance3D") as GeometryInstance3D
		say(a != null and absf(a.visibility_range_begin - it.metres) < 0.01, "%s takes over at its metres" % file, it.metres)
		var all := near.find_children("*", "GeometryInstance3D", true, false)
		say(all.size() > 0 and all.all(func(g): return g.get_node_or_null(g.visibility_parent) == a), "%s: what stands near goes when it comes" % file, all.size())
		it.free()


## A place, or what a recipe put down: every thing of it is there, and one stands on its ground.
func levels() -> void:
	var any := false
	for f: String in art:
		if not f.ends_with(".tscn"):
			continue
		var words: String = FileAccess.get_file_as_string(art[f])
		if not words.contains("[node name=\"Things\""):
			continue
		any = true
		var it := made(f)
		await frames(3)
		var copies := 0
		for of: Node in it.get_node("Copies").get_children() if it.has_node("Copies") else []:
			# What it draws is made as it comes in and is not of the scene.
			for m: Node in of.get_children(true):
				if m is MultiMeshInstance3D:
					copies += m.multimesh.instance_count
		say(it.get_child_count() > 0, "%s stands" % f, "%d things, %d copies" % [it.get_child_count(), copies])
		var down := it.get_world_3d().direct_space_state.intersect_ray(PhysicsRayQueryParameters3D.create(Vector3(1, 200, 1), Vector3(1, -50, 1), 0xffffffff, [ground.get_rid()]))
		say(not down.is_empty(), "%s: one stands on it" % f, down.get("position", ""))
		it.free()
	if not any:
		print("left levels: no export has a scene of its place")


func drops() -> void:
	var glass := made("SM_Bottle.glb")
	if glass:
		var m := first(glass, "MeshInstance3D") as MeshInstance3D
		say((m.get_active_material(0) as ShaderMaterial).shader.resource_path.contains("glass"), "SM_Bottle is seen through")
		glass.free()


## Sheets of sprites and tiles.
func sets() -> void:
	for f: String in art:
		if art[f].contains("/sets/") and f.ends_with(".tres"):
			var it := load(art[f])
			if it is SpriteFrames:
				say(it.get_animation_names().size() > 0 and it.get_frame_count(it.get_animation_names()[-1]) > 0, "%s has its frames" % f, it.get_animation_names().size())
			elif it is TileSet:
				say(it.get_source_count() > 0, "%s has its tiles" % f, it.get_source_count())


## A flipbook burns with the words its .json has for Godot.
func burns() -> void:
	if not art.has("T_Fire.json"):
		return
	var it := fire()
	root.add_child(it)
	await frames(30)
	say(it.emitting and it.lifetime > 1.0, "a flipbook burns", "%.2f s, %d by %d" % [it.lifetime, it.draw_pass_1.surface_get_material(0).particles_anim_h_frames, it.draw_pass_1.surface_get_material(0).particles_anim_v_frames])
	it.free()


func fire() -> GPUParticles3D:
	var said: Dictionary = JSON.parse_string(FileAccess.get_file_as_string(art["T_Fire.json"])).godot
	var wears := StandardMaterial3D.new()
	var goes := ParticleProcessMaterial.new()
	var it := GPUParticles3D.new()
	goes.gravity = Vector3.ZERO
	goes.anim_speed_min = said.anim_speed
	goes.anim_speed_max = said.anim_speed
	it.amount = 1
	it.lifetime = said.lifetime
	wears.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	wears.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	wears.billboard_mode = BaseMaterial3D.BILLBOARD_PARTICLES
	wears.albedo_texture = load(art["T_Fire.png"])
	for k: String in said:
		if k.begins_with("particles_"):
			say(k in wears, "Godot knows %s" % k)
			wears.set(k, said[k])
	var card := QuadMesh.new()
	card.size = Vector2(0.5, 1.0)
	card.material = wears
	it.process_material = goes
	it.draw_pass_1 = card
	return it


## What is made small for a phone wears what it wore, also in its sparser versions, and moves.
func phone() -> void:
	for f: String in ["SK_PhoneFox.glb", "SK_PhoneFox_LOD1.glb", "SM_PhoneChest_LOD1.glb"]:
		var it := made(f)
		if it == null:
			return
		var on := (first(it, "MeshInstance3D") as MeshInstance3D).get_active_material(0) as BaseMaterial3D
		say(on != null and on.albedo_texture != null, "%s wears its picture" % f)
		it.free()
