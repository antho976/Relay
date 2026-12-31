"""A stand-in for the running game, for film_record.py: three people at a table, real enough to be traced against, with one
fault of each kind put in at a known second. Boxes stand for meshes, and a line meets a box only from outside, as in Unreal.

    python3 film_world.py OUT [--seconds 8] [--good] [--pair] [--recorder other_film_record.py] [--shift 0.0] [--fur]

Writes OUT/joints.json and OUT/done.json as the recorder does, and prints how often the engine was asked. --good leaves the faults out,
--shift lifts Mara's right hand by so many cm in the middle second. --pair films another scene: one actor that holds a man in three
meshes, a giant, a crab and a sword its own code moves with the man's hand, beside a door he opens and a cup he only touches. --fur has hair
by the strand in the level, which the world must be held for."""
import collections, json, math, os, re, shutil, sys, types

HERE = os.path.dirname(os.path.abspath(__file__))
FPS = 30


class V(object):
    __slots__ = ("x", "y", "z")
    def __init__(s, x=0.0, y=0.0, z=0.0): s.x, s.y, s.z = float(x), float(y), float(z)
    def t(s): return (s.x, s.y, s.z)


Q = collections.namedtuple("Q", "x y z w")
Quat = lambda deg=0.0: Q(0.0, 0.0, math.sin(math.radians(deg) / 2), math.cos(math.radians(deg) / 2))


class Transform(object):
    def __init__(s, at, q=Quat(), scale=(1, 1, 1)): s.translation, s.rotation, s.scale3d = V(*at), q, V(*scale)


# name: low corner, high corner. The table is 3 cm thick, 75 cm high; the bottle hangs 1.8 cm above it.
BOXES = {"SM_Floor": ((-500, -500, -20), (500, 500, 0)), "SM_Table": ((-60, -90, 72), (60, 90, 75)), "SM_Glass": ((-21, 8, 75), (-14, 15, 88)),
         "SM_Bottle": ((-4, 60, 76.8), (4, 68, 104))}
COUNT = collections.Counter()


def meet(start, end, radius):
    """The first box a ball meets on its way, from outside or already touching its surface; (share of the way, name, point, normal)."""
    best = None
    d = [b - a for a, b in zip(start, end)]
    for name, (lo, hi) in BOXES.items():
        inside = all(l < s < h for s, l, h in zip(start, lo, hi))
        near = [min(max(s, l), h) for s, l, h in zip(start, lo, hi)]
        depth = min(min(s - l, h - s) for s, l, h in zip(start, lo, hi)) if inside else -math.dist(start, near)
        if radius > 1 and -radius < depth < radius: return (0.0, name, tuple(near), (0.0, 0.0, 1.0))
        if inside: continue
        t0, t1, face = 0.0, 1.0, None
        for i in range(3):
            l, h = lo[i] - radius, hi[i] + radius
            if abs(d[i]) < 1e-9:
                if not l < start[i] < h: t0 = 2.0
                continue
            a, b = (l - start[i]) / d[i], (h - start[i]) / d[i]
            if a > b: a, b = b, a
            if a > t0: t0, face = a, i
            t1 = min(t1, b)
        if t0 <= t1 and face is not None and (best is None or t0 < best[0]):
            n = [0.0, 0.0, 0.0]; n[face] = -1.0 if d[face] > 0 else 1.0
            p = [s + t0 * x for s, x in zip(start, d)]; p[face] -= n[face] * radius
            best = (t0, name, tuple(p), tuple(n))
    return best


class Hit(object):
    def __init__(s, got): s.got = got
    def to_dict(s):
        _, name, point, normal = s.got
        return {"hit_actor": SCENE, "hit_component": THINGS[name], "impact_point": V(*point), "impact_normal": V(*normal), "blocking_hit": True}


class Named(object):
    def __init__(s, name): s.name = name
    def get_name(s): return s.name
    def get_path_name(s): return "/Game/Map." + s.name


class Mesh(Named):
    def __init__(s, name, extent=(4, 4, 5)): s.name, s.extent = name, extent
    def get_bounds(s): return types.SimpleNamespace(origin=V(), box_extent=V(*s.extent))
    def get_all_morph_target_names(s): return []


class MeshComponent(Named): pass


class StaticMeshComponent(MeshComponent):
    turn, solid, moves, owner, corner, lit = None, True, True, None, None, True
    def __init__(s, name, extent=(4, 4, 5), at=None, socket=None, parent=None): s.name, s.mesh, s.at, s.sock, s.up = name, Mesh(name, extent), at, socket, parent
    def get_editor_property(s, what): return {"static_mesh": s.mesh, "relative_scale3d": V(1, 1, 1), "mobility": "ComponentMobility.MOVABLE" if s.moves else "ComponentMobility.STATIC"}[what]
    def get_collision_enabled(s): return "CollisionEnabled.QUERY_AND_PHYSICS" if s.solid else "CollisionEnabled.NO_COLLISION"
    def get_owner(s): return s.owner
    def get_attach_socket_name(s): return s.sock or "None"
    def get_attach_parent(s): return s.up
    def get_world_transform(s): return Transform(s.at(), s.turn() if s.turn else Quat())
    def is_visible(s): return s.lit


THINGS = dict((n, StaticMeshComponent(n, tuple((h - l) / 2 for l, h in zip(lo, hi)), at=lambda c=tuple((h + l) / 2 for l, h in zip(lo, hi)): c)) for n, (lo, hi) in BOXES.items())
for thing in THINGS.values(): thing.moves = False


class Scene(Named):
    def get_components_by_class(s, cls): return list(THINGS.values()) if cls is StaticMeshComponent else []
    def get_class(s): return Named("SceneActor")


SCENE = Scene("Scene_0")
FINGERS = ("thumb", "index", "middle", "ring", "pinky")
BONES = [("root", None), ("pelvis", "root"), ("spine_01", "pelvis"), ("spine_03", "spine_01"), ("spine_05", "spine_03"), ("neck_01", "spine_05"), ("head", "neck_01")]
for s in "lr":
    BONES += [(b + s, p if p in ("spine_05", "pelvis") else p + s) for b, p in (("clavicle_", "spine_05"), ("upperarm_", "clavicle_"), ("lowerarm_", "upperarm_"), ("hand_", "lowerarm_"), ("thigh_", "pelvis"), ("calf_", "thigh_"), ("foot_", "calf_"), ("ball_", "foot_"))]
    BONES += [("%s_0%d_%s" % (f, i, s), "hand_" + s if i == 1 else "%s_0%d_%s" % (f, i - 1, s)) for f in FINGERS for i in (1, 2, 3)]


class Person(Named):
    """Sits at x (left or right of the table) or stands, facing the table; `dy` along it."""
    def __init__(s, name, x, dy, good):
        s.name, s.x, s.dy, s.good, s.way = name, x, dy, good, 1.0 if x < 0 else -1.0
        s.comp = Body(s); s.items = []
        if name == "Mara": s.items = [StaticMeshComponent("SM_Cup", (4, 4, 5), at=lambda: tuple(a + b for a, b in zip(s.place("hand_l"), (8 * s.way, 0, 3 if good or not 5 <= now() < 5.5 else -6))), socket="cup", parent=s.comp)]
    # As in a real level: the object is a number, and the name is only its label.
    def get_name(s): return "BP_Person_C_%d" % ("Elias", "Mara", "Lily").index(s.name)
    def get_actor_label(s): return s.name
    def get_class(s): return Named("BP_Person_C")
    def get_components_by_class(s, cls): return [s.comp] if cls is SkeletalMeshComponent else s.items if cls is StaticMeshComponent else []
    def get_attached_actors(s, *_): return []

    def rest(s, bone):
        """Forward, to the person's right, up; seated on a chair 45 cm high."""
        side = 1.0 if bone.endswith("_r") else -1.0
        if bone == "root": return (0, 0, 0)
        body = {"pelvis": (0, 0, 52), "spine_01": (0, 0, 60), "spine_03": (2, 0, 76), "spine_05": (3, 0, 96), "neck_01": (4, 0, 110), "head": (6, 0, 120)}
        if bone in body: return body[bone]
        limb = {"clavicle": (3, 3, 104), "upperarm": (3, 17, 102), "lowerarm": (12, 24, 80), "hand": (36, 18, 78.3), "thigh": (4, 10, 50), "calf": (44, 10, 48), "foot": (42, 10, 9), "ball": (56, 10, 2.5)}
        name, _, _ = bone.partition("_")
        if name in limb: a, b, c = limb[name]; return (a, side * b, c)
        k, i = FINGERS.index(name), int(bone.split("_")[1])
        if name == "thumb": return (36 + 3 * i, side * (18 - 3 - 1.5 * i), 78 - 0.7 * i)
        return (36 + 8 + 2.6 * i, side * (18 - 4 + 2 * k - 2), 78.2 - (0.8, 1.4, 1.9)[i - 1])

    def place(s, bone):
        t = now(); f, r, u = s.rest(bone); hand = bone[:4] == "hand" or bone.split("_")[0] in FINGERS
        # Alive: breath, a slow sway, one hand that talks.
        sway = 0.6 * math.sin(1.7 * t + s.dy) if "foot" not in bone and "ball" not in bone and not hand else 0.0
        f += sway; u += 0.3 * math.sin(1.9 * t) if not hand and u > 60 else 0.0
        if s.name == "Mara" and hand and bone.endswith("_r"): talk = max(0.0, math.sin(1.1 * t)) if t < 6 else 0.0; u += 14 * talk; f += 3 * talk
        if not s.good:
            if s.name == "Elias" and t >= 1 and hand and bone.endswith("_r") and 2 <= t < 2.5: r += 11.5; f += 2.0; u += 4            # into the glass
            if s.name == "Elias" and hand and bone.endswith("_l"): u += 2.6                                                              # hovers
            if s.name == "Lily" and hand and bone.endswith("_r"): u += 5.5 if bone[:4] == "hand" else 2.5 if bone[:5] == "thumb" else 5.5 * (1 - 0.33 * int(bone[-3]))  # a spider
            if s.name == "Lily" and bone in ("foot_l", "ball_l") and 3 <= t < 4: f -= 9 * (t - 3)                                        # slides
            if s.name == "Lily" and bone in ("foot_l", "ball_l") and t >= 4: f -= 9
            if s.name == "Mara" and bone in ("foot_l", "foot_r", "ball_l", "ball_r"): u += 2.4                                           # stands too high
        if SHIFT and s.name == "Mara" and hand and bone.endswith("_r") and 3 <= t < 4: u += SHIFT
        if s.name == "Mara" and bone.startswith("lowerarm_l") and not s.good and 6 <= t < 7.2:                                           # a straight arm
            a, b = s.rest("upperarm_l"), s.rest("hand_l"); f, r, u = [(p + q) / 2 for p, q in zip(a, b)]
        return (s.x + s.way * f, s.dy + s.way * r, u)

    def turn(s, bone):
        t = now()
        if not s.good and s.name == "Lily" and 5 <= t < 7.5: t = 5.0                                                                     # stands still
        wobble = 0.0 if bone.startswith(("foot", "ball")) else 5 * math.sin(2.1 * t + len(bone))
        if not s.good and s.name == "Elias" and bone == "head" and now() >= 7: wobble += 35                                              # jumps
        return Quat(wobble)


class SkeletalMeshComponent(MeshComponent): pass


class Body(SkeletalMeshComponent):
    """One mesh of a person: `leader` is the mesh whose pose it takes, `bones` how many of the joints it has, `late` frames it lags."""
    def __init__(s, who, name="Mesh", mesh="SKM", leader=None, up=None, bones=None, late=0, lit=lambda: True):
        s.who, s.name, s.mesh, s.leader, s.up, s.names, s.late, s.lit = who, name, Mesh(mesh), leader, up, bones or [b for b, _ in BONES], late, lit
    def get_path_name(s): return "/Game/Map.%s.%s" % (s.who.get_name(), s.name)
    def get_owner(s): return s.who
    def get_editor_property(s, what): return {"leader_pose_component": s.leader}[what]
    def get_attach_parent(s): return s.up
    def get_attach_socket_name(s): return "None"
    def is_visible(s): return s.lit()
    def get_num_bones(s): return len(s.names)
    def get_bone_name(s, i): return s.names[i]
    def get_parent_bone(s, bone): return dict(BONES).get(bone) or "None"
    def get_skeletal_mesh_asset(s): return s.mesh
    def get_socket_bone_name(s, name): return "hand_l" if name == "cup" else name
    def get_socket_transform(s, bone, _space): COUNT["joints"] += 1; return s.lag(lambda: Transform(s.who.place(bone), s.who.turn(bone)))
    def lag(s, ask):
        STATE.frame -= s.late
        try: return ask()
        finally: STATE.frame += s.late
    def get_world_transform(s): return Transform((s.who.x, s.who.dy, 0))
    def get_ref_pose_transform(s, i):
        bone, up = BONES[i]; a, b = s.who.rest(bone), s.who.rest(up) if up else (0, 0, 0)
        return Transform(tuple(p - q for p, q in zip(a, b)))
    def get_morph_target(s, _): return 0.0
    def get_anim_instance(s): return s
    def get_all_curve_names(s): return ["CTRL_expressions_jawOpen", "CTRL_expressions_browRaiseInL", "CTRL_expressions_mouthCornerPullL", "CTRL_expressions_eyeCheekRaiseL", "FootPhase"]
    def get_curve_value(s, name):
        t, bad = now(), not s.who.good and s.who.name == "Elias"
        if name.endswith("jawOpen"): return 0.35 * abs(math.sin(9 * t)) if 1 <= t % 8 < 4 else 0.0
        if name.endswith("browRaiseInL"): return 0.9 + 0.03 * math.sin(t) if bad else 0.2 + 0.2 * math.sin(3 * t)
        if name.endswith("mouthCornerPullL"): return 0.7 if 4 <= t % 8 < 6 else 0.0
        if name.endswith("eyeCheekRaiseL"): return 0.0 if bad else 0.3 if 4 <= t % 8 < 6 else 0.0
        return 0.0


class Man(Person):
    """Stands still but for his hands: the right one takes the sword at 2 s and swings it until 5 s, a frame ahead of what moves it, then
    leaves it in the air; the left one touches a cup at 1 s, and at 3 s opens a door. The giant is he again, 4 m behind."""
    def __init__(s, x=-62):
        Person.__init__(s, "Elias", x, 0, True); s.dy = 0.0
    def get_name(s): return "PenitentScene_0"
    def get_actor_label(s): return "Scene"
    def get_class(s): return Named("PenitentScene")
    def place(s, bone):
        t = now(); at = Person.place(s, bone); hand = bone[:4] == "hand" or bone.split("_")[0] in FINGERS
        if hand and bone.endswith("_r") and 2 <= t < 5: k = math.sin(1.5 * (t - 2)); return (at[0] - 12 * k, at[1] + 25 * k, at[2] + 30 * abs(k))
        if hand and bone.endswith("_r") and t >= 5: return (at[0] - 40 * min(1, 2 * (t - 5)), at[1], at[2] + 20)
        if hand and bone.endswith("_l"):
            if t < 2: return (at[0], at[1] - 20 * abs(math.sin(math.pi * t / 2)) + 20, at[2] + 12)
            if t >= 3: return tuple(a + b - c for a, b, c in zip(at, door_at(DOOR_GRIP), door_at(DOOR_GRIP, 0.0)))
        return at
    def turn(s, bone):
        hand = bone[:4] == "hand" or bone.split("_")[0] in FINGERS
        return Quat(20 * math.sin(1.5 * (now() - 2))) if hand and bone.endswith("_r") and 2 <= now() < 5 else Quat(open_by()) if hand and bone.endswith("_l") else Person.turn(s, bone)


class Giant(Man):
    # Made where the man is, as the bodies of one actor are, and in its own place from the fourth frame.
    def place(s, bone): return Person.place(s, bone) if STATE.frame < 4 else tuple(2.8 * a + b for a, b in zip(Person.place(s, bone), (-400, 200, 0)))
    def turn(s, bone): return Person.turn(s, bone)


# A door by his left hand: its hinge stands, its edge goes round.
DOOR, DOOR_GRIP = (-30, -100, 90), (0, 66, 0)
def open_by(): return 40 * max(0.0, min(1.0, (now() - 3) / 2))
def door_at(p, turn=None):
    a = math.radians(open_by() if turn is None else turn); return (DOOR[0] + p[0] * math.cos(a) - p[1] * math.sin(a), DOOR[1] + p[0] * math.sin(a) + p[1] * math.cos(a), DOOR[2] + p[2])


class Prop(Named):
    def __init__(s, name, *parts):
        s.name, s.parts = name + "_0", list(parts)
        for part in parts: part.owner = s
    def get_components_by_class(s, cls): return s.parts if cls is StaticMeshComponent else []
    def get_actor_label(s): return s.name
    def get_attached_actors(s, *_): return []


def pair():
    """The scene's actor and the others. The sword hangs on nothing: the scene's own code puts it where the hand was a frame ago."""
    man, giant = Man(), Giant(); giant.x = man.x
    body = Body(man, "Body", "MHC_Man_Body"); upper = [b for b, _ in BONES if b.startswith(("spine", "neck", "head", "clavicle", "upperarm", "lowerarm", "hand"))]
    man.meshes = [body, Body(man, "Clothes", "SK_Man", leader=body, up=body), Body(man, "Face", "SKM_Face", up=body, bones=upper, late=1), Body(giant, "Giant", "SK_Giant"),
                  Body(giant, "Ghost", "SK_Ghost", lit=lambda: False), Body(giant, "Crab", "SKM_Crab", bones=["leg_%d" % k for k in range(8)] + ["Bone%d" % k for k in range(9)])]
    giant.get_name = man.get_name; giant.get_attached_actors = man.get_attached_actors
    man.meshes[4].who = types.SimpleNamespace(place=lambda b: (0, 900, 0), turn=lambda b: Quat(), get_name=man.get_name)

    def taken():
        STATE.frame -= 1
        try:
            t = now(); hold = STATE.frame; STATE.frame = min(STATE.frame, 5 * FPS - 2) if t >= 2 else 2 * FPS
            try: v, q = man.place("hand_r"), man.turn("hand_r")
            finally: STATE.frame = hold
            return v, q
        finally: STATE.frame += 1
    rot = lambda q, p: (p[0] * (1 - 2 * q.z ** 2) - p[1] * 2 * q.z * q.w, p[0] * 2 * q.z * q.w + p[1] * (1 - 2 * q.z ** 2), p[2])
    sword = StaticMeshComponent("SM_Sword", (3, 50, 2), at=lambda: tuple(a + b for a, b in zip(taken()[0], rot(taken()[1], (9, 38, -2)))))
    sword.turn = lambda: taken()[1]; sword.solid = False; sword.owner = man; man.items = [sword]
    man.get_components_by_class = lambda cls: man.meshes if cls is SkeletalMeshComponent else man.items if cls is StaticMeshComponent else []
    # Round his wrist and turned with his arm: worn, not held.
    cuff = StaticMeshComponent("SM_Cuff", (4, 4, 1.5), at=lambda: tuple(w - 0.15 * (w - e) for w, e in zip(man.place("hand_r"), man.place("lowerarm_r")))); cuff.owner = man; man.items.append(cuff)
    # A guard as a MetaHuman is made: what is seen follows a mesh that is not, and the coat is an actor of its own.
    guard = Man(); guard.dy = 300.0; guard.get_name, guard.get_actor_label, guard.get_class = (lambda: "BP_Guard_C_0"), (lambda: "Guard"), (lambda: Named("BP_Guard_C"))
    driver = Body(guard, "CharacterMesh0", "SKM_Driver", lit=lambda: False)
    guard.meshes = [driver, Body(guard, "Torso", "SKM_Torso", leader=driver, up=driver, bones=upper), Body(guard, "Legs", "SKM_Legs", leader=driver, up=driver, bones=[b for b, _ in BONES if b.startswith(("pelvis", "thigh", "calf", "foot", "ball"))])]
    coat = Prop("Coat"); coat.meshes = [Body(guard, "Mesh", "SK_Coat", bones=upper)]; coat.get_attach_parent_actor = lambda: guard
    coat.get_components_by_class = lambda cls: coat.meshes if cls is SkeletalMeshComponent else []
    guard.get_components_by_class = lambda cls: guard.meshes if cls is SkeletalMeshComponent else []
    door = StaticMeshComponent("SM_Door", (3, 35, 90), at=lambda: door_at((0, 35, 0))); door.turn = lambda: Quat(open_by())
    handle = StaticMeshComponent("SM_Handle", (3, 6, 2), at=lambda: door_at(DOOR_GRIP), parent=door); handle.turn = door.turn
    cup = StaticMeshComponent("SM_Mug", (4, 4, 5), at=lambda: (-14, -20, 80)); altar = StaticMeshComponent("SM_Altar", (20, 20, 40), at=lambda: (-20, 18, 38)); altar.solid = altar.moves = False
    return [man, guard, coat, Prop("Door", door, handle), Prop("Mug", cup), Prop("Altar", altar)]


STATE = types.SimpleNamespace(frame=0, seconds=8)
SHIFT = 0.0
def now(): return STATE.frame / FPS


def shot(t):
    """Three places of the camera, each kept for two to three seconds."""
    k = int(t / 2.6) % 3
    return [((-190, -20, 150), -12, 5), ((150, -150, 120), -8, 135), ((-20, 210, 130), -10, 265)][k]


def world_module(people):
    u = types.ModuleType("unreal")
    u.Vector, u.Rotator = V, None
    u.World, u.Actor, u.SkeletalMeshComponent, u.StaticMeshComponent, u.MeshComponent = type("World", (), {}), Named, SkeletalMeshComponent, StaticMeshComponent, MeshComponent
    u.RelativeTransformSpace = types.SimpleNamespace(RTS_WORLD=0)
    u.TraceTypeQuery = types.SimpleNamespace(ECC_VISIBILITY=0)
    u.DrawDebugTrace = types.SimpleNamespace(NONE=0)
    u.ObjectIterator = lambda _cls: [u.World()]
    camera = types.SimpleNamespace(get_camera_location=lambda: V(*shot(now())[0]), get_camera_rotation=lambda: types.SimpleNamespace(pitch=shot(now())[1], yaw=shot(now())[2], roll=0.0), get_fov_angle=lambda: 60.0)
    player = types.SimpleNamespace(get_viewport_size=lambda: (1280, 720))

    def screen(_player, v, _rel):
        COUNT["screen"] += 1
        at, pitch, yaw = shot(now()); p, y = math.radians(pitch), math.radians(yaw); d = [a - b for a, b in zip(v.t(), at)]
        fwd = (math.cos(p) * math.cos(y), math.cos(p) * math.sin(y), math.sin(p)); right = (-math.sin(y), math.cos(y), 0); up = (-math.sin(p) * math.cos(y), -math.sin(p) * math.sin(y), math.cos(p))
        z, x, h = [sum(a * b for a, b in zip(d, axis)) for axis in (fwd, right, up)]
        if z < 1: return None
        k = 640 / math.tan(math.radians(30)); return types.SimpleNamespace(x=640 + k * x / z, y=360 - k * h / z)
    u.GameplayStatics = types.SimpleNamespace(get_player_controller=lambda *_: player, get_player_camera_manager=lambda *_: camera, project_world_to_screen=screen,
                                              get_all_actors_of_class=lambda *_: [SCENE] + people)

    def trace(_world, a, b, radius, *_):
        COUNT["traces"] += 1
        got = meet(a.t(), b.t(), radius); return Hit(got) if got else None

    def bounds(c):
        lo, hi = BOXES.get(c.name) or tuple(tuple(p + k * h for p, h in zip(c.at(), c.mesh.extent)) for k in (-1, 1))
        return V(*[(h + l) / 2 for l, h in zip(lo, hi)]), V(*[(h - l) / 2 for l, h in zip(lo, hi)]), 10.0

    def near(_world, at, radius, _types, cls, _ignore):
        COUNT["overlaps"] += 1
        return [THINGS[n] for n, (lo, hi) in BOXES.items() if math.dist(at.t(), [min(max(p, l), h) for p, l, h in zip(at.t(), lo, hi)]) < radius]
    u.ObjectTypeQuery = types.SimpleNamespace(OBJECT_TYPE_QUERY1=1, OBJECT_TYPE_QUERY2=2)
    u.SystemLibrary = types.SimpleNamespace(sphere_trace_single=trace, sphere_overlap_components=near, execute_console_command=console,
                                            get_component_bounds=bounds)
    u.AudioMixerLibrary = types.SimpleNamespace(start_recording_output=lambda *_: None, stop_recording_output=lambda *_: None)
    u.AudioRecordingExportType = types.SimpleNamespace(WAV_FILE=0)
    u.Paths = types.SimpleNamespace(screen_shot_dir=lambda: "/nowhere", project_content_dir=lambda: "/nowhere", convert_relative_path_to_full=lambda p: p)
    # The disk says how frames are kept (film_record.py, picture), so it is the test's and not the machine's.
    shutil.disk_usage = lambda _path: types.SimpleNamespace(free=0 if DISK == "tight" else 1e15)
    ticks = []
    u.register_slate_post_tick_callback = ticks.append
    u.register_python_shutdown_callback = lambda _f: None
    return u, ticks


DISK, DUMPS, SHOTS = "tight", [], []
FUR, PAUSED, HELD, CLOCK = False, [], [], [0.0]


class Groom(Named):
    def get_editor_property(s, _name): return Named("GR_Beast")


def console(_world, command):
    """The engine's: a picture asked for by name is written under it, unless this one does not hear names."""
    asked = re.match(r'Shot filename="(.+)" -nosuffix$', command)
    if asked:
        SHOTS.append(os.path.basename(asked.group(1)))
        if DISK == "plenty":
            open(asked.group(1), "w").close()
    elif command.startswith("r.DumpingMovie"):
        DUMPS.append(command)


def run(out, seconds, good, recorder, two=False, people=None):
    if good: BOXES["SM_Bottle"] = ((-4, 60, 75), (4, 68, 102))
    only, people = people, pair() if two else [Person("Elias", -62, -20, good), Person("Mara", 62, 30, good), Person("Lily", -62, 40, good)]
    unreal, ticks = world_module(people); sys.modules["unreal"] = unreal
    args = {"out": out, "fps": FPS, "from": 0, "to": seconds, "width": 1280, "height": 720, "sound": False, "people": only}
    code = "ARGS = %r\n%s" % (args, open(recorder).read()); scope = {"__name__": "film"}
    if FUR:
        unreal.GroomComponent, unreal.GameplayStatics.set_game_paused = Groom, lambda _world, on: PAUSED.append(on) or True
        SCENE.get_components_by_class = lambda cls, was=SCENE.get_components_by_class: [Groom("Groom")] if cls is Groom else was(cls)
    exec(compile(code, recorder, "exec"), scope)
    if FUR: scope["time"] = types.SimpleNamespace(time=lambda: CLOCK[0], perf_counter=lambda: CLOCK[0])
    for STATE.frame in range(-1, int(seconds * FPS) + 3 * FPS):
        if os.path.exists(os.path.join(out, "done.json")): break
        for tick in ticks: tick(1 / FPS)
        # Held, the clock goes on and the world does not.
        while PAUSED[-1:] == [True] and len(HELD) < 1000:
            HELD.append(1); CLOCK[0] += .1
            for tick in ticks: tick(1 / FPS)


if __name__ == "__main__":
    import argparse, time
    a = argparse.ArgumentParser(); a.add_argument("out"); a.add_argument("--seconds", type=float, default=8); a.add_argument("--good", action="store_true"); a.add_argument("--pair", action="store_true"); a.add_argument("--people", nargs="*")
    a.add_argument("--recorder", default=os.path.join(os.path.dirname(HERE), "film_record.py")); a.add_argument("--shift", type=float, default=0.0); a.add_argument("--disk", default="tight", choices=("tight", "plenty", "deaf")); a.add_argument("--fur", action="store_true"); a = a.parse_args(); DISK, FUR = a.disk, a.fur
    SHIFT = a.shift; os.makedirs(a.out, exist_ok=True); began = time.time(); run(a.out, a.seconds, a.good, a.recorder, a.pair, a.people)
    done = json.load(open(os.path.join(a.out, "done.json")))
    if done.get("error"): sys.exit(done["error"])
    print(json.dumps({"seconds": round(time.time() - began, 2), "frames": done["frames"], "asked": dict(COUNT), "notes": done["notes"], "shots": SHOTS, "dumps": DUMPS, "paused": PAUSED, "held": len(HELD)}))
