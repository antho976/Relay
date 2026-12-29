extends SceneTree
# Loads all an export holds and says what Godot has of it, as JSON lines.
func v(x): return [x.x, x.y, x.z]
func _initialize():
	await process_frame
	var out := FileAccess.open(OS.get_environment("DUMP"), FileAccess.WRITE)
	var d := DirAccess.open("res://art")
	var files := d.get_files(); files.sort()
	for f in files:
		var p := "res://art/" + f
		if f.ends_with(".tres"):
			var r = load(p)
			var o := {"file": f, "kind": r.get_class() if r else "NOTHING"}
			if r is BaseMaterial3D:
				for k in ["albedo_texture", "normal_texture", "orm_texture", "emission_texture"]:
					var t = r.get(k)
					if t: o[k] = [t.resource_path.get_file(), t.get_width(), t.get_height()]
				o.metallic = r.metallic; o.roughness = r.roughness; o.color = [r.albedo_color.r, r.albedo_color.g, r.albedo_color.b, r.albedo_color.a]; o.cull = r.cull_mode; o.transparency = r.transparency
			elif r is ShaderMaterial:
				o.shader = r.shader.resource_path.get_file() if r.shader else null
				for k in ["albedo_texture", "normal_texture", "orm_texture"]:
					var t = r.get_shader_parameter(k)
					if t: o[k] = [t.resource_path.get_file(), t.get_width(), t.get_height()]
			elif r is AnimationNodeBlendSpace2D or r is AnimationNodeBlendSpace1D:
				o.points = []
				for i in r.get_blend_point_count(): o.points.append([str(r.get_blend_point_node(i).animation), str(r.get_blend_point_position(i))])
			out.store_line(JSON.stringify(o))
			continue
		if not f.ends_with(".glb"):
			if f.ends_with(".png") or f.ends_with(".dds"):
				var t = load(p)
				out.store_line(JSON.stringify({"file": f, "kind": t.get_class() if t else "NOTHING", "size": [t.get_width(), t.get_height()] if t else null}))
			continue
		var ps = load(p)
		if ps == null:
			out.store_line(JSON.stringify({"file": f, "kind": "NOTHING"})); continue
		var s: Node = ps.instantiate()
		root.add_child(s)
		var o := {"file": f, "kind": s.get_class(), "root": str(s.name), "nodes": [], "meshes": [], "shapes": [], "bones": [], "clips": {}}
		for n: Node in s.find_children("*", "", true, false): o.nodes.append([str(s.get_path_to(n)), n.get_class()])
		var lo := Vector3.INF; var hi := -Vector3.INF
		for n: MeshInstance3D in s.find_children("*", "MeshInstance3D", true, false):
			var m := n.mesh; var q := {"name": str(n.name), "surfaces": [], "shapes": [], "layers": n.gi_mode, "visible": n.visible}
			for i in m.get_blend_shape_count(): q.shapes.append(str(m.get_blend_shape_name(i)))
			for i in m.get_surface_count():
				var a := m.surface_get_arrays(i); var mat := m.surface_get_material(i)
				var tan: PackedFloat32Array = a[Mesh.ARRAY_TANGENT] if a[Mesh.ARRAY_TANGENT] else PackedFloat32Array()
				var pts: PackedVector3Array = a[Mesh.ARRAY_VERTEX]
				var nor: PackedVector3Array = a[Mesh.ARRAY_NORMAL] if a[Mesh.ARRAY_NORMAL] else PackedVector3Array()
				var box := AABB(pts[0], Vector3.ZERO) if pts.size() else AABB()
				for x in pts:
					box = box.expand(x)
				# faces that look the way their points say
				var idx: PackedInt32Array = a[Mesh.ARRAY_INDEX] if a[Mesh.ARRAY_INDEX] else PackedInt32Array()
				var agree := 0; var all := 0
				for t in range(0, idx.size() - 2, 3 * maxi(1, idx.size() / 3000)):
					var c := (pts[idx[t + 2]] - pts[idx[t]]).cross(pts[idx[t + 1]] - pts[idx[t]])
					if nor.size() and c.length() > 1e-12:
						all += 1
						if c.dot(nor[idx[t]] + nor[idx[t + 1]] + nor[idx[t + 2]]) > 0: agree += 1
				var g := n.global_transform * box
				if n.skeleton.is_empty() or n.skin == null: lo = lo.min(g.position); hi = hi.max(g.end)
				q.surfaces.append({"points": pts.size(), "faces": idx.size() / 3, "tangents": tan.size() / 4, "uv2": a[Mesh.ARRAY_TEX_UV2] != null, "color": a[Mesh.ARRAY_COLOR] != null, "weights": (a[Mesh.ARRAY_WEIGHTS].size() / maxi(1, pts.size())) if a[Mesh.ARRAY_WEIGHTS] else 0, "agree": agree, "of": all, "lo": v(box.position), "hi": v(box.end), "material": [mat.get_class(), mat.resource_path.get_file(), mat.resource_name] if mat else null})
			o.meshes.append(q)
		o.lo = v(lo) if lo.is_finite() else null; o.hi = v(hi) if hi.is_finite() else null
		for n: CollisionShape3D in s.find_children("*", "CollisionShape3D", true, false):
			var c := n.shape; var q := {"name": str(n.name), "is": c.get_class() if c else "NOTHING", "under": n.get_parent().get_class()}
			if c is ConvexPolygonShape3D:
				var b := AABB(n.global_transform * c.points[0], Vector3.ZERO) if c.points.size() else AABB()
				for x in c.points: b = b.expand(n.global_transform * x)
				q.points = c.points.size(); q.lo = v(b.position); q.hi = v(b.end)
			o.shapes.append(q)
		var sk: Skeleton3D = null
		for n: Skeleton3D in s.find_children("*", "Skeleton3D", true, false):
			sk = n
			for i in n.get_bone_count(): o.bones.append([n.get_bone_name(i), n.get_bone_name(n.get_bone_parent(i)) if n.get_bone_parent(i) >= 0 else "", v(n.get_bone_global_rest(i).origin)])
		var track_was := ""
		for n: AnimationPlayer in s.find_children("*", "AnimationPlayer", true, false):
			track_was = str(n.root_motion_track); n.root_motion_track = NodePath("")
			for c in n.get_animation_list():
				var a := n.get_animation(c); var e := {"long": a.length, "loop": a.loop_mode, "tracks": a.get_track_count(), "markers": a.get_marker_names(), "calls": 0, "lost": [], "at": {}}
				for t in a.get_track_count():
					if a.track_get_type(t) == Animation.TYPE_METHOD: e.calls = a.track_get_key_count(t)
					var w := n.get_node(n.root_node).get_node_or_null(NodePath(str(a.track_get_path(t)).split(":")[0]))
					if w == null: e.lost.append(str(a.track_get_path(t)))
				if sk:
					n.play(c); 
					for x in [0.0, 0.37, 0.8]:
						n.seek(a.length * x, true); n.advance(0)
						sk.force_update_all_bone_transforms()
						var at := []
						for i in sk.get_bone_count(): at.append(v(sk.get_bone_global_pose(i).origin))
						e.at[str(x)] = at
					n.stop()
				o.clips[c] = e
			o.root_motion = track_was
		s.free()
		out.store_line(JSON.stringify(o))
	out.close()
	quit()
