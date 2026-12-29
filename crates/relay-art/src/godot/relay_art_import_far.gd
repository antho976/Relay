@tool
extends "relay_art_import.gd"
## Written by relay-art beside what stands for others far away (far.*), as the import script of those models alone. What
## it adds to every model's: each is drawn from where it takes over (`metres`), and a picture that turns, which goes out
## of the box of its mesh at rest, has a box it stays in. SM_X_Far.tscn holds the thing itself with it, and shows the
## one or the other.


func _post_import(scene: Node) -> Object:
	super(scene)
	var said: Dictionary = _read(get_source_file()).get("extras", {}).get("relay", {}).get("far", {})
	if said.is_empty():
		return scene
	for shown: MeshInstance3D in scene.find_children("*", "MeshInstance3D", true, false):
		shown.visibility_range_begin = said.metres
		shown.visibility_range_begin_margin = said.metres * 0.05
		if said.has("reach"):
			var far: float = maxf(said.reach, said.get("high", said.reach)) * 1.5
			var mid := Vector3(said.mid[0], said.mid[2], -said.mid[1])
			shown.custom_aabb = AABB(mid - Vector3.ONE * far, Vector3.ONE * 2.0 * far)
	return scene
