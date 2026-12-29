@tool
extends Node3D
## Written by relay-art beside a far version: what stands near and what stands for it far away, as one thing to put in a
## level. From `metres` off the one under Far is drawn, and all that is under Near is not. Both are in the picture for no
## more than one frame. What is far away casts its shadow too.

@export_range(1.0, 20000.0, 0.5, "suffix:m") var metres := 100.0:
	set(to):
		metres = to
		if is_inside_tree():
			_ranged()


func _ready() -> void:
	_ranged()


func _ranged() -> void:
	var far := get_node_or_null(^"Far")
	var near := get_node_or_null(^"Near")
	if far == null or near == null:
		return
	var first: GeometryInstance3D = null
	for shown: GeometryInstance3D in far.find_children("*", "GeometryInstance3D", true, false):
		shown.visibility_range_begin = metres
		# So that one who stands at the border does not see it change to and fro.
		shown.visibility_range_begin_margin = metres * 0.05
		if first == null:
			first = shown
	if first == null:
		return
	# A thing with a visibility parent is drawn only while that one is too near to be.
	for shown: GeometryInstance3D in near.find_children("*", "GeometryInstance3D", true, false):
		shown.visibility_parent = shown.get_path_to(first)
