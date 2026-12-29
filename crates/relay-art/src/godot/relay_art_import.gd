@tool
extends EditorScenePostImport
## Written by relay-art beside the models it exports for Godot, and named as the import script in each model's
## .glb.import. It puts on an imported model what Godot's importer does not read: its materials (the .tres beside
## it), what happens in its clips and when, its sockets, its ragdoll, what swings on it and its blend space.
##
## It runs at every import, so what it makes is made anew each time. Change a look in its .tres, and the rest in a
## scene inherited from the model: neither is touched when the recipe is exported again. Nor is this file, once you
## have changed it.

const EVENTS := "relay_art_events.gd"


func _post_import(scene: Node) -> Object:
	var file := get_source_file()
	var doc := _read(file)
	var said: Dictionary = doc.get("extras", {}).get("relay", {})
	if said.is_empty():
		return scene
	var folder := file.get_base_dir()
	# The root and the mesh have one name in the file, and Godot then puts a number behind the root's.
	var plain := file.get_file().get_basename()
	if scene.name.begins_with(plain) and scene.name.substr(plain.length()).is_valid_int():
		scene.name = plain
	_dress(scene, said.get("materials", {}), folder)
	var skeletons := scene.find_children("*", "Skeleton3D", true, false)
	var players := scene.find_children("*", "AnimationPlayer", true, false)
	var skeleton: Skeleton3D = skeletons[0] if skeletons else null
	var player: AnimationPlayer = players[0] if players else null
	if player:
		_tell(scene, player, doc.get("animations", []), folder)
		# Off the bones and into get_root_motion_position(), for the game to move the body by.
		if skeleton and said.has("root_motion"):
			player.root_motion_track = NodePath("%s:%s" % [player.get_node(player.root_node).get_path_to(skeleton), said.root_motion])
	if skeleton:
		for bone in said.get("sockets", []):
			var socket := BoneAttachment3D.new()
			socket.bone_name = bone
			_put(socket, bone, skeleton, scene)
		if said.has("swing"):
			_swing(scene, skeleton, said.swing)
		if said.has("ragdoll"):
			_ragdoll(scene, skeleton, said.ragdoll)
	if player:
		for blend in said.get("blend_spaces", []):
			_blend(scene, player, blend, folder)
	if said.has("far"):
		_far(scene, said.far)
	return scene


## What stands for others is drawn from where it takes over (`metres`). A picture that turns goes out of the box of its
## mesh at rest. SM_X_Far.tscn has the thing itself with it, and shows the one or the other.
func _far(scene: Node, said: Dictionary) -> void:
	for shown: MeshInstance3D in scene.find_children("*", "MeshInstance3D", true, false):
		shown.visibility_range_begin = said.metres
		shown.visibility_range_begin_margin = said.metres * 0.05
		if said.has("reach"):
			var far: float = maxf(said.reach, said.get("high", said.reach)) * 1.5
			var mid := Vector3(said.mid[0], said.mid[2], -said.mid[1])
			shown.custom_aabb = AABB(mid - Vector3.ONE * far, Vector3.ONE * 2.0 * far)


## The file's own words: a .glb is a header and then a JSON text.
func _read(file: String) -> Dictionary:
	var f := FileAccess.open(file, FileAccess.READ)
	if f == null or f.get_buffer(4).get_string_from_ascii() != "glTF":
		return {}
	f.seek(12)
	var long := f.get_32()
	f.seek(20)
	var doc: Variant = JSON.parse_string(f.get_buffer(long).get_string_from_utf8())
	return doc if doc is Dictionary else {}


func _put(node: Node, called: String, under: Node, scene: Node) -> void:
	node.name = called
	under.add_child(node)
	node.owner = scene


## Each surface the .tres of its slot. One that was given another in the Advanced Import Settings keeps that.
func _dress(scene: Node, files: Dictionary, folder: String) -> void:
	for shown: MeshInstance3D in scene.find_children("*", "MeshInstance3D", true, false):
		for i in shown.mesh.get_surface_count():
			var now := shown.mesh.surface_get_material(i)
			if now == null or (now.resource_path != "" and not now.resource_path.contains("::")):
				continue
			var path := folder.path_join(files.get(now.resource_name, ""))
			if files.has(now.resource_name) and ResourceLoader.exists(path):
				var ours := load(path) as Material
				if ours:
					shown.mesh.surface_set_material(i, ours)


## Feet that land, blows that hit, cues: a call on the node Events, which is a signal a game connects to, and a
## marker, for play_section_with_markers() and get_marker_time().
func _tell(scene: Node, player: AnimationPlayer, clips: Array, folder: String) -> void:
	var ear: Node = null
	for said: Dictionary in clips:
		var called: String = said.get("name", "").trim_suffix("-loop")
		var events: Array = said.get("extras", {}).get("events", [])
		if events.is_empty() or not player.has_animation(called):
			continue
		if ear == null:
			ear = Node.new()
			ear.set_script(load(folder.path_join(EVENTS)))
			_put(ear, "Events", scene, scene)
		var clip := player.get_animation(called)
		var track := clip.add_track(Animation.TYPE_METHOD)
		clip.track_set_path(track, player.get_node(player.root_node).get_path_to(ear))
		clip.track_set_imported(track, true)
		# Godot keeps one key a moment: of two feet that land together the second would take the first one's place.
		var taken: Array[float] = []
		for e: Dictionary in events:
			var bone: String = e.get("bone", "")
			var long: float = e.get("long", 0.0)
			clip.track_insert_key(track, _free(taken, e.t, clip.length), {"method": &"tell", "args": [StringName(e.name), StringName(bone), long]})
			var mark: String = "%s_%s" % [e.name, bone] if e.name == "footstep" and bone else e.name
			_mark(clip, mark, e.t)
			if long > 0.0:
				_mark(clip, mark + "_end", e.t + long)
		# One saved to a file of its own was saved before this ran.
		if clip.resource_path != "" and not clip.resource_path.contains("::"):
			ResourceSaver.save(clip, clip.resource_path)


## A moment of its own for each, a thousandth of a second apart and none past the clip's end, where it would never come.
func _free(taken: Array[float], at: float, end: float) -> float:
	var t := minf(at, end)
	var by := 0.001 if t + 0.001 * taken.size() <= end else -0.001
	while taken.any(func(x: float) -> bool: return absf(x - t) < 0.0005):
		t += by
	taken.append(t)
	return t


## No two markers of a clip have one name: hit, hit_2, hit_3.
func _mark(clip: Animation, called: String, at: float) -> void:
	var name := called
	var n := 1
	while clip.has_marker(name):
		n += 1
		name = "%s_%d" % [called, n]
	clip.add_marker(name, minf(at, clip.length))


func _vector(of: Array) -> Vector3:
	return Vector3(of[0], of[1], of[2])


func _place(at: Array, turn: Array) -> Transform3D:
	return Transform3D(Basis(Quaternion(turn[0], turn[1], turn[2], turn[3]).normalized()), _vector(at))


## Its body as bodies with weights and limits. Off: nothing of it moves or is met. To let it fall:
##     var body := $Skeleton3D/Ragdoll
##     body.active = true
##     body.physical_bones_start_simulation()
## With `active` alone its bones go with the clips, and a ray finds which was hit.
func _ragdoll(scene: Node, skeleton: Skeleton3D, said: Array) -> void:
	var all := PhysicalBoneSimulator3D.new()
	all.active = false
	_put(all, "Ragdoll", skeleton, scene)
	for b: Dictionary in said:
		var body := PhysicalBone3D.new()
		body.set("bone_name", b.bone)
		body.mass = b.mass
		# On a layer of their own, and meeting what is on the first: neighbours overlap at a joint and would push each
		# other apart, and a body one walks with is not to stand in one's own way.
		body.collision_layer = 0
		body.set_collision_layer_value(32, true)
		body.body_offset = _place(b.at, b.turn)
		if b.has("joint"):
			body.joint_type = PhysicalBone3D.JOINT_TYPE_6DOF
			body.joint_offset = body.body_offset.affine_inverse() * _place([0, 0, 0], b.joint.turn)
			for axis in 3:
				var of := "joint_constraints/%s/" % "xyz"[axis]
				body.set(of + "linear_limit_enabled", true)
				body.set(of + "angular_limit_enabled", true)
				# In degrees, unlike the rest of Godot's physics, and a turn the way the axis has it counts down.
				body.set(of + "angular_limit_lower", -b.joint.limits[axis][1])
				body.set(of + "angular_limit_upper", -b.joint.limits[axis][0])
		_put(body, b.bone, all, scene)
		var shape := CollisionShape3D.new()
		if b.has("box"):
			shape.shape = BoxShape3D.new()
			shape.shape.size = _vector(b.box)
		else:
			shape.shape = CapsuleShape3D.new()
			shape.shape.height = b.capsule[1]
			shape.shape.radius = b.capsule[0]
		_put(shape, "Shape", body, scene)


## What swings, for a game that would rather move it itself: off, for the clips move it already.
func _swing(scene: Node, skeleton: Skeleton3D, said: Dictionary) -> void:
	var all := SpringBoneSimulator3D.new()
	all.active = false
	_put(all, "Swing", skeleton, scene)
	all.setting_count = said.chains.size()
	for i in said.chains.size():
		var chain: Dictionary = said.chains[i]
		all.set_root_bone_name(i, chain.bones[0])
		all.set_end_bone_name(i, chain.bones[-1])
		# By their numbers too, or it takes the two for one bone and keeps nothing of what follows.
		all.set_root_bone(i, skeleton.find_bone(chain.bones[0]))
		all.set_end_bone(i, skeleton.find_bone(chain.bones[-1]))
		# Its last bone has a length too, though no bone comes after it.
		all.set_extend_end_bone(i, true)
		all.set_end_bone_direction(i, SkeletonModifier3D.BONE_DIRECTION_FROM_PARENT)
		all.set_end_bone_length(i, chain.tail)
		all.set_radius(i, chain.radius)
		all.set_enable_all_child_collisions(i, true)
	for b: Dictionary in said.body:
		var limb := SpringBoneCollisionCapsule3D.new()
		_put(limb, b.bone, all, scene)
		limb.bone_name = b.bone
		# By its number too: until it knows its bone it does not keep how far off it stands.
		limb.bone = skeleton.find_bone(b.bone)
		limb.position_offset = _vector(b.at)
		limb.rotation_offset = Quaternion(b.turn[0], b.turn[1], b.turn[2], b.turn[3]).normalized()
		limb.height = b.capsule[1]
		limb.radius = b.capsule[0]


## Its walks and runs as one node that is told how fast the body goes and which way. Off, for it takes over the
## AnimationPlayer when it is on.
func _blend(scene: Node, player: AnimationPlayer, said: Dictionary, folder: String) -> void:
	var path := folder.path_join(said.file)
	if not ResourceLoader.exists(path):
		return
	var tree := AnimationTree.new()
	tree.active = false
	tree.tree_root = load(path)
	_put(tree, said.name, scene, scene)
	tree.anim_player = tree.get_path_to(player)
	tree.root_motion_track = player.root_motion_track
