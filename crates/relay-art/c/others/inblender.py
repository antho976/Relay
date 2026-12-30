"""inblender.py write <folder>            the hut of foreign.py made in Blender and written by it as .glb, .gltf, .obj, .ply, .stl and .fbx; and an arm with two bones, a clip and a shape
inblender.py again <to> <.glb ..>   each read by Blender and written by it, as .glb and as .fbx with its pictures inside: foreign.py again reads them
inblender.py look <folder> <pictures>  every .glb there as Blender's own Cycles shows it, one picture each (pip install bpy)
What Blender reads out of our files, by its numbers, is held against them by godot/outside/inblender.py; this is what it writes, and how ours look to it."""
import math, os, sys
sys.path.insert(0, os.path.dirname(os.path.realpath(__file__)))
import bpy
from mathutils import Vector
import foreign


def empty(): bpy.ops.wm.read_factory_settings(use_empty=True)


def stuff(name, color, picture=None):
    m = bpy.data.materials.new(name); m.use_nodes = True
    b = m.node_tree.nodes["Principled BSDF"]; b.inputs["Base Color"].default_value = (*color, 1); b.inputs["Roughness"].default_value = .5
    if picture:
        t = m.node_tree.nodes.new("ShaderNodeTexImage"); t.image = bpy.data.images.load(picture); m.node_tree.links.new(t.outputs["Color"], b.inputs["Base Color"])
    return m


def write(d):
    empty(); os.makedirs(d, exist_ok=True)
    sign = os.path.join(d, "blender sign.png"); open(sign, "wb").write(foreign.sign())
    for name, mat, p, faces, uv in foreign.hut():
        m = bpy.data.meshes.new(name); m.from_pydata([tuple(map(float, x)) for x in p], [], [tuple(f) for f in faces])
        m.materials.append(stuff(mat, foreign.COLOR[mat], sign if mat == "Sign" else None))
        l = m.uv_layers.new(name="UVMap"); at = 0
        for f, q in zip(faces, uv or [[(0, 0)] * len(f) for f in faces]):
            for t in q: l.data[at].uv = t; at += 1
        # .ply knows no materials: the same colours at its corners.
        c = m.color_attributes.new("Col", "BYTE_COLOR", "CORNER"); at = 0
        for f in faces:
            for i in f:
                rgb = foreign.COLOR[mat] if mat != "Sign" else foreign.GREEN if p[i][2] > .6 else foreign.YELLOW
                c.data[at].color = (*rgb, 1); at += 1
        bpy.context.scene.collection.objects.link(bpy.data.objects.new(name, m))
    at = os.path.join(d, "blender")
    bpy.ops.export_scene.gltf(filepath=at + "_own.glb"); bpy.ops.export_scene.gltf(filepath=at + "_parts.gltf", export_format="GLTF_SEPARATE")
    bpy.ops.wm.obj_export(filepath=at + "_own.obj", path_mode="RELATIVE"); bpy.ops.wm.ply_export(filepath=at + "_own_bare.ply", export_colors="SRGB"); bpy.ops.wm.ply_export(filepath=at + "_text_bare.ply", ascii_format=True, export_colors="SRGB")
    bpy.ops.wm.stl_export(filepath=at + "_own_bare.stl"); bpy.ops.wm.stl_export(filepath=at + "_text_bare.stl", ascii_format=True); bpy.ops.export_scene.fbx(filepath=at + "_own_bare.fbx")      # as it comes: its picture is a file elsewhere
    bpy.ops.export_scene.fbx(filepath=at + "_own.fbx", path_mode="COPY", embed_textures=True)
    # What moves: read by rig and convert.
    empty(); m = bpy.data.meshes.new("Arm")
    m.from_pydata([(x * .1, y * .1, z * .5) for z in range(5) for x, y in ((-1, -1), (1, -1), (1, 1), (-1, 1))], [], [(3, 2, 1, 0), (16, 17, 18, 19)] + [(4 * k + i, 4 * k + (i + 1) % 4, 4 * k + 4 + (i + 1) % 4, 4 * k + 4 + i) for k in range(4) for i in range(4)])
    o = bpy.data.objects.new("Arm", m); bpy.context.scene.collection.objects.link(o); m.materials.append(stuff("Red", foreign.RED))
    a = bpy.data.armatures.new("Bones"); r = bpy.data.objects.new("Rig", a); bpy.context.scene.collection.objects.link(r); bpy.context.view_layer.objects.active = r
    bpy.ops.object.mode_set(mode="EDIT"); up = None
    for k, n in enumerate(("lower", "upper")): b = a.edit_bones.new(n); b.head, b.tail, b.parent = (0, 0, k), (0, 0, k + 1), up; up = b
    bpy.ops.object.mode_set(mode="POSE")
    for n, l in (("lower", range(0, 8)), ("upper", range(8, 20))): o.vertex_groups.new(name=n).add(list(l), 1, "REPLACE")
    o.parent = r; o.modifiers.new("Bones", "ARMATURE").object = r
    o.shape_key_add(name="Basis"); s = o.shape_key_add(name="Swell")
    for i in range(8, 12): s.data[i].co = m.vertices[i].co * 1.5
    p = r.pose.bones["upper"]; p.rotation_mode = "XYZ"
    for frame, turn in ((1, 0), (13, 90), (25, 0)): p.rotation_euler = (math.radians(turn), 0, 0); p.keyframe_insert("rotation_euler", frame=frame)
    r.animation_data.action.name = "Bend"; bpy.ops.object.mode_set(mode="OBJECT")
    os.makedirs(os.path.join(d, "moving"), exist_ok=True)
    bpy.ops.export_scene.gltf(filepath=os.path.join(d, "moving", "arm.glb")); bpy.ops.export_scene.fbx(filepath=os.path.join(d, "moving", "arm.fbx"), add_leaf_bones=False)
    print("Blender", bpy.app.version_string, "wrote", len(os.listdir(d)))


def again(to, files):
    os.makedirs(to, exist_ok=True)
    for f in files:
        empty(); bpy.ops.import_scene.gltf(filepath=f); at = os.path.join(to, os.path.basename(f)[:-4])
        for o in [o for o in bpy.data.objects if o.name.startswith("Icosphere")]: bpy.data.objects.remove(o)      # what its reader draws bones with
        bpy.ops.export_scene.gltf(filepath=at + ".glb"); bpy.ops.export_scene.fbx(filepath=at + ".fbx", path_mode="COPY", embed_textures=True, add_leaf_bones=False)


def look(top, to):
    os.makedirs(to, exist_ok=True)
    for at, _, names in sorted(os.walk(top)):
        for f in sorted(names):
            if not f.endswith(".glb") or "_LOD" in f: continue
            empty(); s = bpy.context.scene; bpy.ops.import_scene.gltf(filepath=os.path.join(at, f))
            for a in bpy.data.armatures: a.pose_position = "REST"
            for o in s.objects:
                if o.type == "MESH" and o.data.shape_keys: o.show_only_shape_key = True; o.active_shape_key_index = 0
            bpy.context.view_layer.update()
            seen = [o for o in s.objects if o.type == "MESH" and o.name != "Icosphere"]
            c = [o.matrix_world @ Vector(x) for o in seen for x in o.bound_box]
            if not c: print(f, "has nothing in it"); continue
            lo, hi = Vector([min(x[k] for x in c) for k in range(3)]), Vector([max(x[k] for x in c) for k in range(3)]); mid, long = (lo + hi) / 2, (hi - lo).length
            cam = bpy.data.objects.new("Eye", bpy.data.cameras.new("Eye")); s.collection.objects.link(cam); s.camera = cam; cam.data.angle = math.radians(30); cam.data.clip_start, cam.data.clip_end = long / 100, long * 100
            way = Vector((.55, -1, .35)).normalized(); cam.location = mid + way * long * 2.2; cam.rotation_euler = way.to_track_quat("Z", "Y").to_euler()
            sun = bpy.data.objects.new("Sun", bpy.data.lights.new("Sun", "SUN")); s.collection.objects.link(sun); sun.data.energy = 3; sun.data.angle = .1; sun.rotation_euler = Vector((-.5, -.8, 1)).to_track_quat("Z", "Y").to_euler()
            w = bpy.data.worlds.new("Sky"); s.world = w; w.use_nodes = True; w.node_tree.nodes["Background"].inputs[0].default_value = (.26, .28, .31, 1); w.node_tree.nodes["Background"].inputs[1].default_value = 1.6
            s.render.engine = "CYCLES"; s.cycles.samples = 24; s.cycles.use_denoising = False; s.view_settings.view_transform = "Standard"; s.render.resolution_x = s.render.resolution_y = 512
            s.render.filepath = os.path.join(to, os.path.relpath(os.path.join(at, f), top).replace(os.sep, "_")[:-3] + "blender.png"); bpy.ops.render.render(write_still=True)


if __name__ == "__main__":
    a = sys.argv[1:]
    if len(a) == 2 and a[0] == "write": write(a[1])
    elif len(a) > 2 and a[0] == "again": again(a[1], a[2:])
    elif len(a) == 3 and a[0] == "look": look(*a[1:])
    else: sys.exit(__doc__)
    sys.stdout.flush(); os._exit(0)      # Blender as a module may fall over when Python takes it down
