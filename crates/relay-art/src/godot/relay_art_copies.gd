@tool
extends Node3D
## Written by relay-art: many of one thing, strewn over a place (grass, stones, trees). It draws them in squares of `square` metres, so
## that what is behind one is left out and what is far off is drawn with fewer triangles. Its copies are made when it comes into a scene and
## are not saved with it. Those of `solid` things can be bumped into.

@export var of: PackedScene
## Ten numbers a copy: where it is, how it is turned (a quaternion), how large, and how much lighter and warmer it is than the next.
@export var copies: PackedByteArray
@export_range(4.0, 512.0, 1.0, "suffix:m") var square := 32.0
## Whether they are in one's way. Grass is not: a thing under `least_solid` metres has nothing to bump into.
@export var solid := true
@export_range(0.0, 10.0, 0.05, "suffix:m") var least_solid := 0.5


func _ready() -> void:
	if of == null or copies.is_empty():
		return
	for old in get_children(true):
		if old.has_meta(&"relay_art"):
			old.free()
	var numbers := copies.to_float32_array()
	var one := of.instantiate()
	var squares := {}
	for i in range(0, numbers.size() - 9, 10):
		var at := Vector2i(floori(numbers[i] / square), floori(numbers[i + 2] / square))
		if not squares.has(at):
			squares[at] = PackedInt32Array()
		squares[at].append(i)
	for shown: MeshInstance3D in one.find_children("*", "MeshInstance3D", true, false):
		var own := _within(shown, one)
		for at: Vector2i in squares:
			var mid := Vector3((at.x + 0.5) * square, 0.0, (at.y + 0.5) * square)
			var many := MultiMesh.new()
			many.transform_format = MultiMesh.TRANSFORM_3D
			many.use_custom_data = true
			many.mesh = shown.mesh
			many.instance_count = squares[at].size()
			for n in many.instance_count:
				var i: int = squares[at][n]
				many.set_instance_transform(n, Transform3D(Basis.IDENTITY, -mid) * _put(numbers, i) * own)
				many.set_instance_custom_data(n, Color(numbers[i + 8], numbers[i + 9], 0.0, 0.0))
			var drawn := MultiMeshInstance3D.new()
			drawn.multimesh = many
			drawn.position = mid
			drawn.cast_shadow = shown.cast_shadow
			drawn.set_meta(&"relay_art", true)
			add_child(drawn, false, Node.INTERNAL_MODE_BACK)
	if solid and not Engine.is_editor_hint():
		_solid(one, numbers)
	one.free()


func _put(numbers: PackedFloat32Array, i: int) -> Transform3D:
	var turn := Quaternion(numbers[i + 3], numbers[i + 4], numbers[i + 5], numbers[i + 6]).normalized()
	return Transform3D(Basis(turn).scaled(Vector3.ONE * numbers[i + 7]), Vector3(numbers[i], numbers[i + 1], numbers[i + 2]))


## Where a part of the thing is in it: it is in no scene, so it cannot be asked.
func _within(part: Node3D, one: Node) -> Transform3D:
	var at := part.transform
	var up := part.get_parent()
	while up != null and up != one:
		if up is Node3D:
			at = up.transform * at
		up = up.get_parent()
	return at


func _solid(one: Node, numbers: PackedFloat32Array) -> void:
	var shapes := one.find_children("*", "CollisionShape3D", true, false)
	var high := 0.0
	for shown: MeshInstance3D in one.find_children("*", "MeshInstance3D", true, false):
		high = maxf(high, shown.mesh.get_aabb().size.y)
	if shapes.is_empty() or high < least_solid:
		return
	var body := StaticBody3D.new()
	body.set_meta(&"relay_art", true)
	for i in range(0, numbers.size() - 9, 10):
		for shape: CollisionShape3D in shapes:
			# A hull has a size of its own in the physics: one that is larger is another hull.
			var put := _put(numbers, i) * _within(shape, one)
			var it := CollisionShape3D.new()
			it.shape = shape.shape
			it.transform = put
			body.add_child(it)
	add_child(body, false, Node.INTERNAL_MODE_BACK)
