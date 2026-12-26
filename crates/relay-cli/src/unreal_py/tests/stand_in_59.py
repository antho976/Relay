# What 5.9 alone has and run_art.py's stand-in editor needs: PhysicsAssetEditorSubsystem and
# LandscapeEditorSubsystem, as their sources have them (5.9.0), with the traps they hold:
#   a joint is saved by its profile, which the subsystem's setters leave as it was      PhysicsConstraintTemplate.cpp, Serialize
#   the way in that does write it calls back when Python lets go of it                 PhysicsAsset.cpp:903, ConstraintInstance.h:1286
#   a body's place in the list moves when one before it goes                           PhysicsAssetUtils.cpp, DestroyBody
#   a Landscape takes certain numbers of points and no others                          LandscapeEditorSubsystem.cpp:625
#   a turn as three angles is single numbers, and near straight up they are too few       UnrealMath.cpp, FQuat::Rotator
import math, struct, zlib


class Quat(object):
    def __init__(self, x, y, z, w):
        self.x, self.y, self.z, self.w = float(x), float(y), float(z), float(w)

    def rotator(self):
        return Rotator(self)


class Rotator(object):
    def __init__(self, q=None):
        self.q = q or Quat(0, 0, 0, 1)
        x, y, z, w = self.q.x, self.q.y, self.q.z, self.q.w
        up = 2 * (z * x - w * y)
        yaw, straight = math.atan2(2 * (w * z + x * y), 1 - 2 * (y * y + z * z)), abs(up) > 0.999999
        pitch = math.copysign(math.pi / 2, up) if straight else math.asin(up)
        roll = math.copysign(yaw, up) - 2 * math.atan2(x, w) if straight else math.atan2(-2 * (w * x + y * z), 1 - 2 * (x * x + y * y))
        self.angles = pitch, yaw, roll

    def quaternion(self):
        (sp, cp), (sy, cy), (sr, cr) = [(math.sin(a / 2), math.cos(a / 2)) for a in self.angles]
        return Quat(cr * sp * sy - sr * cp * cy, -cr * sp * cy - sr * cp * sy, cr * cp * sy - sr * sp * cy, cr * cp * cy + sr * sp * sy)


class Vector(object):
    def __init__(self, x=0.0, y=0.0, z=0.0):
        self.x, self.y, self.z = float(x), float(y), float(z)


class IntPoint(object):
    def __init__(self, x=0, y=0):
        assert type(x) is int and type(y) is int, "whole numbers"
        self.x, self.y = x, y


class Transform(object):
    def __init__(self, location=None, rotation=None):
        self.translation, self.rotation, self.scale3d = location or Vector(), (rotation or Rotator()).quaternion(), Vector(1, 1, 1)


class Names(object):
    def __init__(self, *names):
        self.__dict__.update((n, n) for n in names)


AggCollisionShape = Names("SPHERE", "BOX", "SPHYL", "CONVEX", "TAPERED_CAPSULE")
ConstraintFrame = Names("FRAME1", "FRAME2")
AngularConstraintMotion = Names("ACM_FREE", "ACM_LIMITED", "ACM_LOCKED")
LinearConstraintMotion = Names("LCM_LOCKED")


class Body(object):
    def __init__(self, bone):
        self.bone, self.shapes, self.kg, self.over, self.inertia = bone, [], 0.0, False, (1.0, 1.0, 1.0)


class Joint(object):
    def __init__(self, bone, on):
        self.bone, self.on, self.frames, self.held = bone, on, {"FRAME1": Transform(), "FRAME2": Transform()}, 0
        self.live = {"motion": ("ACM_FREE",) * 3, "limits": (45.0,) * 3, "soft": [True, True]}
        self.profile = dict(self.live, soft=[True, True])


class Accessor(object):
    def __init__(self, joint):
        self.joint = joint
        joint.held += 1

    def __del__(self):
        self.joint.held -= 1
        self.joint.profile = dict(self.joint.live, soft=list(self.joint.live["soft"]))


def guess(asset):
    """What the engine makes of a mesh it knows nothing of."""
    asset.bodies, asset.joints, asset.off = [Body("pelvis"), Body("spine_01")], [Joint("spine_01", "pelvis")], set()
    for body in asset.bodies:
        body.shapes = [("SPHYL", Vector(), Rotator(), 10.0, 20.0)]
    asset.get_constraint_by_bone_names = lambda bone, on: Accessor(next(j for j in asset.joints if (j.bone, j.on) == (bone, on)))


def reload(asset):
    """Read from the disk again."""
    for joint in asset.joints:
        assert not joint.held, "the editor would go down: somebody still holds a joint of an asset that is gone"
        joint.live = dict(joint.profile, soft=list(joint.profile["soft"]))


class PhysicsAssetEditorSubsystem(object):
    def get_all_body_names(self, a):
        return [b.bone for b in a.bodies]

    def find_body_index(self, a, bone):
        return next((n for n, b in enumerate(a.bodies) if b.bone == bone), -1)

    def create_empty_body(self, a, bone):
        a.bodies.append(Body(bone))
        return len(a.bodies) - 1

    def delete_body(self, a, at):
        bone = a.bodies.pop(at).bone
        a.joints = [j for j in a.joints if bone not in (j.bone, j.on)]
        a.off = set(p for p in a.off if bone not in p)
        return True

    def get_primitive_count(self, a, at, kind):
        return sum(s[0] == kind for s in a.bodies[at].shapes)

    def delete_primitive(self, a, at, kind, one):
        a.bodies[at].shapes.remove([s for s in a.bodies[at].shapes if s[0] == kind][one])
        return True

    def add_box_to_body(self, a, at, place, turn, size):
        a.bodies[at].shapes.append(("BOX", place, turn, size.x, size.y, size.z))

    def add_capsule_to_body(self, a, at, place, turn, radius, long):
        a.bodies[at].shapes.append(("SPHYL", place, turn, radius, long))

    def get_box_properties(self, a, at, one):
        return a.bodies[at].shapes[one][1:]

    get_capsule_properties = get_box_properties

    def set_body_mass_override(self, a, at, kg):
        a.bodies[at].kg, a.bodies[at].over = kg, True

    def get_body_mass_override(self, a, at):
        return a.bodies[at].kg

    def set_body_inertia_tensor_scale(self, a, at, scale):
        a.bodies[at].inertia = (scale.x, scale.y, scale.z)

    def get_body_inertia_tensor_scale(self, a, at):
        return Vector(*a.bodies[at].inertia)

    def is_body_mass_override_enabled(self, a, at):
        return a.bodies[at].over

    def get_constraint_count(self, a):
        return len(a.joints)

    def get_constraint_bone_names(self, a, at):
        return a.joints[at].bone, a.joints[at].on

    def create_constraint(self, a, bone, on):
        a.joints.append(Joint(bone, on))
        return len(a.joints) - 1

    def delete_constraint(self, a, at):
        a.joints.pop(at)
        return True

    def set_constraint_ref_frame(self, a, at, frame, t):
        a.joints[at].frames[frame] = t

    def get_constraint_ref_frame(self, a, at, frame):
        return a.joints[at].frames[frame]

    def set_constraint_angular_limits(self, a, at, *limits):
        a.joints[at].live.update(limits=limits, motion=("ACM_LIMITED",) * 3)

    def get_constraint_angular_limits(self, a, at):
        return a.joints[at].live["limits"]

    def get_constraint_angular_motion(self, a, at):
        return a.joints[at].live["motion"]

    def set_collision_between(self, a, one, other, whether):
        pair = frozenset((a.bodies[one].bone, a.bodies[other].bone))
        a.off = a.off - {pair} if whether else a.off | {pair}

    def is_collision_enabled_between(self, a, one, other):
        return frozenset((a.bodies[one].bone, a.bodies[other].bone)) not in a.off


class ConstraintInstanceBlueprintLibrary(object):
    @staticmethod
    def set_angular_limits(held, *spans):
        held.joint.live.update(motion=spans[::2], limits=spans[1::2])

    @staticmethod
    def set_linear_limits(held, x, y, z, limit):
        assert (x, y, z) == ("LCM_LOCKED",) * 3

    @staticmethod
    def set_angular_soft_swing_limit_params(held, soft, stiffness, damping, restitution, contact):
        held.joint.live["soft"][0] = soft

    @staticmethod
    def set_angular_soft_twist_limit_params(held, soft, stiffness, damping, restitution, contact):
        held.joint.live["soft"][1] = soft

    @staticmethod
    def set_projection_params(held, on, linear, angular):
        assert 0 <= angular <= 1


class ScopedEditorTransaction(object):
    def __init__(self, name):
        pass

    def __enter__(self):
        return self

    def __exit__(self, *error):
        return False


# ---- land

def gray(path):
    """A grey PNG: how wide, and its rows as the machine keeps them, 16 bits low byte first."""
    raw, at, packed = open(path, "rb").read(), 8, b""
    while at < len(raw):
        long, kind = struct.unpack(">I4s", raw[at:at + 8])
        if kind == b"IHDR":
            wide, high, bits, color = struct.unpack(">IIBB", raw[at + 8:at + 18])
        packed += raw[at + 8:at + 8 + long] if kind == b"IDAT" else b""
        at += 12 + long
    assert color == 0, "not grey"
    step, flat, before, out = bits // 8, zlib.decompress(packed), bytearray(wide * bits // 8), b""
    for y in range(high):
        way, row = flat[y * (len(before) + 1)], bytearray(flat[y * (len(before) + 1) + 1:(y + 1) * (len(before) + 1)])
        for x in range(len(row)):
            a, b, c = row[x - step] if x >= step else 0, before[x], before[x - step] if x >= step else 0
            near = min((abs(b - c), 0, a), (abs(a - c), 1, b), (abs(a + b - 2 * c), 2, c))[2]
            row[x] = (row[x] + (0, a, b, (a + b) // 2, near)[way]) & 255
        before, out = row, out + bytes(row)
    return wide, bits, out if bits == 8 else b"".join(out[n:n + 2][::-1] for n in range(0, len(out), 2))


class Landscape(object):
    def __init__(self, middle, scale, points, material):
        self.at, self.scale, self.points, self.label = Vector(middle.x - (points - 1) * scale.x / 2, middle.y - (points - 1) * scale.y / 2, middle.z), scale, points, "Landscape"
        self.tags, self.landscape_material, self.infos, self.values = [], material, {}, {None: struct.pack("<H", 32768) * points ** 2}

    def get_editor_property(self, key):
        return {"tags": self.tags, "landscape_material": self.landscape_material}[key]

    def set_editor_property(self, key, value):
        self.get_editor_property(key)
        assert key != "tags" or all(len(t) < 1024 for t in value), "a name is no longer than this"
        setattr(self, key, value)

    def get_edit_layers(self):
        return [type("LandscapeEditLayer", (), {"get_layer_name": lambda self: "Layer"})()]

    def get_target_layer_names(self):
        return list(self.infos)

    def add_target_layer(self, name, info=None):
        self.infos[name] = info

    def get_target_layer_info(self, name):
        return self.infos[name]

    set_target_layer_info = add_target_layer

    def get_actor_label(self):
        return self.label

    def set_actor_label(self, label):
        self.label = label

    def get_components_by_class(self, cls):
        return []

    def get_actor_location(self):
        return self.at

    def set_actor_location(self, at, sweep, teleport):
        self.at = at

    def get_actor_scale3d(self):
        return self.scale

    def set_actor_scale3d(self, scale):
        self.scale = scale


class LandscapeEditorSubsystem(object):
    def __init__(self, keep, info):
        self.all, self.keep, self.info = [], keep, info

    def get_landscapes(self):
        return list(self.all)

    def get_landscape_resolution(self, land):
        return IntPoint(land.points, land.points)

    def create_landscape(self, middle, turn, scale, components, sections, quads, material=None, grid=2):
        if quads not in (7, 15, 31, 63, 127, 255) or sections not in (1, 2) or components.x > 32:
            raise RuntimeError("the landscape configuration is not valid")
        self.all.append(Landscape(middle, scale, components.x * sections * quads + 1, material))
        return self.all[-1]

    def delete_landscape(self, land):
        self.all.remove(land)

    def create_target_layer_info(self, name, folder):
        return self.keep("%s/%s_LayerInfo" % (folder, name), self.info())

    def _put(self, land, mask, path, bits):
        wide, had, values = gray(path)
        if had != bits or wide != land.points:
            raise RuntimeError("%s is %d points a side of %d bits" % (path, wide, had))
        land.values[mask] = values

    def import_heightmap_from_file(self, land, layer, path):
        self._put(land, None, path, 16)

    def import_weightmap_from_file(self, land, layer, mask, path):
        if land.infos[mask] is None:
            raise RuntimeError("target layer %s has no layer info" % mask)
        self._put(land, mask, path, 8)

    def export_heightmap_to_file(self, land, layer, path):
        assert path.endswith(".r16")
        open(path, "wb").write(land.values[None])

    def export_weightmap_to_file(self, land, layer, mask, path):
        assert path.endswith(".r8")
        open(path, "wb").write(land.values.get(mask) or bytes(land.points ** 2))
