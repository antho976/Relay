extends SceneTree
## Reads what Godot made of an export, and moves it: run by tests/godot.rs, which knows what it should be.
## Says one line of JSON after "READ ".

var out := {"scenes": {}}


func _initialize() -> void:
	go()


func go() -> void:
	await physics_frame
	for file in DirAccess.get_files_at("res://art"):
		if file.ends_with(".glb"):
			out.scenes[file.get_basename()] = scene(load("res://art/" + file))
	if ResourceLoader.exists("res://art/SK_Man.glb"):
		await figure()
	print("READ ", JSON.stringify(out))
	quit()


func scene(of: PackedScene) -> Dictionary:
	var s := of.instantiate()
	var said := {"root": s.name, "nodes": {}, "slots": {}, "clips": {}, "flat": []}
	for n: Node in [s] + s.find_children("*", "", true, false):
		said.nodes[str(s.get_path_to(n))] = n.get_class()
		if n is MeshInstance3D:
			for i in n.mesh.get_surface_count():
				var m: Material = n.mesh.surface_get_material(i)
				said.slots[n.mesh.surface_get_name(i)] = stuff(m)
				if not n.mesh.surface_get_format(i) & Mesh.ARRAY_FORMAT_TANGENT:
					said.flat.append(n.mesh.surface_get_name(i))
		if n is CollisionShape3D:
			said.nodes[str(s.get_path_to(n))] = n.shape.get_class()
		if n is AnimationPlayer:
			said.root_motion = str(n.root_motion_track)
			for c in n.get_animation_list():
				var a: Animation = n.get_animation(c)
				var calls := []
				for t in a.get_track_count():
					if a.track_get_type(t) == Animation.TYPE_METHOD:
						for k in a.track_get_key_count(t):
							calls.append([snappedf(a.track_get_key_time(t, k), 0.001), str(a.track_get_path(t))] + a.method_track_get_params(t, k).map(func(x): return str(x)))
				said.clips[c] = {"loop": a.loop_mode == Animation.LOOP_LINEAR, "seconds": snappedf(a.length, 0.001), "markers": Array(a.get_marker_names()), "calls": calls}
	s.free()
	return said


## What differs from a new material of its kind.
func stuff(m: Material) -> Dictionary:
	if m == null:
		return {"kind": "none"}
	var said := {"kind": m.get_class(), "file": m.resource_path.get_file()}
	var plain: Material = ClassDB.instantiate(m.get_class())
	for p in m.get_property_list():
		if p.usage & PROPERTY_USAGE_STORAGE and not p.name.begins_with("resource_") and p.name != "script":
			var v: Variant = m.get(p.name)
			if v != plain.get(p.name):
				said[p.name.trim_prefix("shader_parameter/")] = v.resource_path.get_file() if v is Resource else [v.r, v.g, v.b, v.a].map(func(x): return snappedf(x, 0.0001)) if v is Color else [v.x, v.y, v.z] if v is Vector3 else v
	if m is ShaderMaterial:
		said.uniforms = m.shader.get_shader_uniform_list().size()
	return said


## The lowest point of the skin as the bones stand, in millimetres.
func lowest(s: Node) -> float:
	var skeleton: Skeleton3D = s.get_node("Skeleton3D")
	var shown: MeshInstance3D = skeleton.find_children("*", "MeshInstance3D", true, false)[0]
	var bones := []
	for j in shown.skin.get_bind_count():
		var b := shown.skin.get_bind_bone(j)
		bones.append(skeleton.get_bone_global_pose(b if b >= 0 else skeleton.find_bone(shown.skin.get_bind_name(j))) * shown.skin.get_bind_pose(j))
	var low := INF
	for i in shown.mesh.get_surface_count():
		var a := shown.mesh.surface_get_arrays(i)
		var many: int = a[Mesh.ARRAY_BONES].size() / a[Mesh.ARRAY_VERTEX].size()
		for v in a[Mesh.ARRAY_VERTEX].size():
			var p := Vector3()
			for k in many:
				p += bones[a[Mesh.ARRAY_BONES][v * many + k]] * a[Mesh.ARRAY_VERTEX][v] * a[Mesh.ARRAY_WEIGHTS][v * many + k]
			low = minf(low, p.y)
	return snappedf(low * 1000, 0.01)


func figure() -> void:
	var s: Node3D = load("res://art/SK_Man.glb").instantiate()
	root.add_child(s)
	var player: AnimationPlayer = s.get_node("AnimationPlayer")
	var skeleton: Skeleton3D = s.get_node("Skeleton3D")
	out.sole = lowest(s)
	player.play("Idle")
	player.advance(1.0)
	out.sole_idle = lowest(s)
	var far: Node3D = load("res://art/SK_Man_LOD1.glb").instantiate()
	root.add_child(far)
	out.sole_far = lowest(far)
	far.free()
	# What is heard of a walk.
	var heard := []
	s.get_node("Events").happened.connect(func(event, bone, seconds): heard.append("%s %s" % [event, bone]))
	player.play("Walk")
	for k in 108:
		await process_frame
	out.heard = heard
	out.socket = skeleton.get_node("grip_r").position.distance_to(skeleton.get_bone_global_pose(skeleton.find_bone("grip_r")).origin)
	player.stop()
	await walks(s)
	# What cloth is kept out of lies on the limbs.
	var swing: SpringBoneSimulator3D = skeleton.get_node("Swing")
	out.swing = {"active": swing.active, "chains": swing.setting_count, "tail": swing.is_end_bone_extended(0), "limbs": {}}
	for c in swing.get_children():
		var at: Transform3D = skeleton.get_bone_global_rest(c.bone) * Transform3D(Basis(c.rotation_offset), c.position_offset)
		var half: Vector3 = at.basis.y * (c.height / 2 - c.radius)
		out.swing.limbs[c.bone_name] = [at.origin - half, at.origin + half].map(func(p): return [p.x, p.y, p.z])
	out.bones = {}
	for b in ["thigh_l", "calf_l", "foot_l"]:
		var p := skeleton.get_bone_global_rest(skeleton.find_bone(b)).origin
		out.bones[b] = [p.x, p.y, p.z]
	s.free()
	await ragdoll()


## Where the blend space takes the body, for a few ways of going.
func walks(s: Node3D) -> void:
	var tree: AnimationTree = s.get_node("Locomotion")
	out.tree = {"active": tree.active, "root_motion": str(tree.root_motion_track), "went": []}
	tree.callback_mode_process = AnimationMixer.ANIMATION_CALLBACK_MODE_PROCESS_MANUAL
	tree.active = true
	for asked in [Vector2(0, 0), Vector2(0, 0.7), Vector2(0, 1.4), Vector2(1, 0), Vector2(0, -0.9), Vector2(0, 3.6)]:
		tree.set("parameters/blend_position", asked)
		tree.advance(0.02)
		var went := Vector3()
		var most := 0.0
		for k in 600:
			tree.advance(0.02)
			went += tree.get_root_motion_position()
			most = maxf(most, tree.get_root_motion_position().length())
		out.tree.went.append([asked.x, asked.y, -went.x / 12, went.z / 12, most / 0.02])
	tree.active = false


## Its joints pushed both ways about each axis, and the whole of it dropped on a floor.
func ragdoll() -> void:
	var f := FileAccess.open("res://art/SK_Man.glb", FileAccess.READ)
	f.seek(12)
	var long := f.get_32()
	f.seek(20)
	var facts: Array = JSON.parse_string(f.get_buffer(long).get_string_from_utf8()).extras.relay.ragdoll
	out.ragdoll = {"engine": ProjectSettings.get_setting("physics/3d/physics_engine"), "limits": []}
	var s: Node3D = load("res://art/SK_Man.glb").instantiate()
	var all: PhysicalBoneSimulator3D = s.get_node("Skeleton3D/Ragdoll")
	out.ragdoll.active = all.active
	out.ragdoll.bodies = all.get_child_count()
	out.ragdoll.kilos = all.get_children().reduce(func(sum, b): return sum + b.mass, 0.0)
	root.add_child(s)
	for k in 3:
		await physics_frame
	var ray := PhysicsRayQueryParameters3D.create(Vector3(0, 1, 3), Vector3(0, 1, -3))
	out.ragdoll.met_when_off = not root.world_3d.direct_space_state.intersect_ray(ray).is_empty()
	s.free()
	for fact: Dictionary in facts:
		if fact.bone not in ["calf_l", "calf_r", "lowerarm_l", "neck_01", "thigh_r", "upperarm_l"]:
			continue
		for axis in 3:
			var went := []
			for way in [-1, 1]:
				went.append(await pushed(fact, axis, way))
			out.ragdoll.limits.append([fact.bone, "xyz"[axis], went[0], went[1], fact.joint.limits[axis][0], fact.joint.limits[axis][1]])
	var ground := StaticBody3D.new()
	var shape := CollisionShape3D.new()
	shape.shape = BoxShape3D.new()
	shape.shape.size = Vector3(20, 1, 20)
	ground.add_child(shape)
	ground.position.y = -0.5
	root.add_child(ground)
	s = load("res://art/SK_Man.glb").instantiate()
	root.add_child(s)
	all = s.get_node("Skeleton3D/Ragdoll")
	var skeleton: Skeleton3D = s.get_node("Skeleton3D")
	var head := [0.0]
	all.modification_processed.connect(func(): head[0] = skeleton.get_bone_global_pose(skeleton.find_bone("head")).origin.y)
	all.active = true
	all.physical_bones_start_simulation()
	for k in 360:
		await physics_frame
	var fast := 0.0
	var low := INF
	var apart := 0.0
	for b: PhysicalBone3D in all.get_children():
		fast = maxf(fast, b.linear_velocity.length())
		low = minf(low, b.global_position.y)
		var up := skeleton.get_bone_parent(skeleton.find_bone(b.name))
		while up >= 0 and not all.has_node(skeleton.get_bone_name(up)):
			up = skeleton.get_bone_parent(up)
		if up >= 0:
			var on: PhysicalBone3D = all.get_node(skeleton.get_bone_name(up))
			var hold := skeleton.get_bone_global_rest(up).affine_inverse() * skeleton.get_bone_global_rest(skeleton.find_bone(b.name)).origin
			apart = maxf(apart, (on.global_transform * on.body_offset.affine_inverse() * hold).distance_to((b.global_transform * b.body_offset.affine_inverse()).origin))
	out.ragdoll.fell = {"fastest": fast, "lowest": low, "head": head[0], "joints_apart": apart}
	s.free()


## How many degrees a limb goes about one axis of its joint when it is turned that way for a second and more.
func pushed(fact: Dictionary, axis: int, way: int) -> float:
	var s: Node3D = load("res://art/SK_Man.glb").instantiate()
	root.add_child(s)
	var skeleton: Skeleton3D = s.get_node("Skeleton3D")
	var all: PhysicalBoneSimulator3D = skeleton.get_node("Ragdoll")
	for b in all.get_children():
		b.get_node("Shape").disabled = true
	all.active = true
	var limb: PhysicalBone3D = all.get_node(fact.bone)
	limb.gravity_scale = 0
	var own := Basis(Quaternion(fact.joint.turn[0], fact.joint.turn[1], fact.joint.turn[2], fact.joint.turn[3]).normalized())
	var frame := skeleton.get_bone_global_rest(skeleton.find_bone(fact.bone)).basis.orthonormalized() * own
	all.physical_bones_start_simulation([fact.bone])
	await physics_frame
	var went := 0.0
	for k in 75:
		limb.angular_velocity = frame[axis] * way * 2.5
		await physics_frame
		var turn := (frame.inverse() * (limb.global_transform * limb.body_offset.affine_inverse()).basis.orthonormalized() * own).get_rotation_quaternion()
		went = wrapf(rad_to_deg(2 * atan2([turn.x, turn.y, turn.z][axis], turn.w)), -180, 180)
	s.free()
	return snappedf(went, 0.1)
