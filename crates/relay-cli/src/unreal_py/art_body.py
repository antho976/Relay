# A figure's ragdoll as its export says it (relay-art's manifest.json, `ragdoll`), made the mesh's own Physics
# Asset: bodies of the right shape, place and weight on the right bones, joints that bend as far as the file
# says and the way it says, and what passes through what. Runs before import_art.py and uses its words.
#
# Unreal 5.9 has PhysicsAssetEditorSubsystem for this; 5.8.2 has nothing Python reaches, and says so. Two
# things of it (PhysicsAssetEditorSubsystem.cpp, PhysicsConstraintTemplate.cpp, 5.9.0):
# - a joint is written to disk by its profile, and what the subsystem sets does not go into the profile: its
#   limits are 45 degrees again after a restart. ConstraintInstanceBlueprintLibrary's setters do;
# - what that takes (pa.get_constraint_by_name) calls back into the asset when Python lets go of it. Held on
#   while the asset is loaded again, it takes the editor down.
#
# relay-art's space is right-handed with Z up, in metres; Unreal's left-handed, in centimetres. Each bone's
# own space is the other seen in a mirror across Y: a place loses the sign of its y, and a turn by an angle
# about an axis is the same angle about the mirrored axis pointing the other way.


def mirrored(p):
    return (p[0], -p[1], p[2])


def mirrored_turn(q):
    return (-q[0], q[1], -q[2], q[3])


def turn_back(q):
    return (-q[0], -q[1], -q[2], q[3])


def turned_by(v):
    """The turn whose axis is `v` and whose angle is its length, in radians."""
    much = length(v)
    return (0.0, 0.0, 0.0, 1.0) if much < 1e-9 else mul(v, math.sin(much / 2) / much) + (math.cos(much / 2),)


def up_to(axis):
    """A turn that brings +Z to an axis: a capsule stands along its own Z."""
    a = normalize(axis)
    q = (-a[1], a[0], 0.0, 1.0 + a[2])
    long = math.sqrt(sum(x * x for x in q))
    return (1.0, 0.0, 0.0, 0.0) if long < 1e-6 else tuple(x / long for x in q)


def rotator(q):
    """A turn as the engine's three angles. Not by its own Quat.rotator(): that takes the turn for one of unit length,
    and a few millionths off are a tenth of a degree where X points nearly straight up, as in the joints of a tail held
    level; and within a twelfth of a degree of straight up it says straight up."""
    long = math.sqrt(sum(c * c for c in q))
    x, y, z, w = (c / long for c in q)
    side, ahead, up = 2 * (w * z + x * y), 1 - 2 * (y * y + z * z), 2 * (z * x - w * y)
    level = math.hypot(side, ahead)
    if level < 1e-7:
        yaw, roll = math.copysign(2, up) * math.atan2(x, w), 0.0
    else:
        yaw, roll = math.atan2(side, ahead), math.atan2(-2 * (w * x + y * z), 1 - 2 * (x * x + y * y))
    return unreal.Rotator(roll=math.degrees(roll), pitch=math.degrees(math.atan2(up, level)), yaw=math.degrees(yaw))


def apart_deg(a, b):
    """How many degrees one turn is from another. By what is between them, not by their product: that one is
    1 to eight places for a tenth of a degree."""
    near = min(math.sqrt(sum((x - y * way) ** 2 for x, y in zip(a, b))) for way in (1, -1))
    return math.degrees(4 * math.asin(min(1.0, near / 2)))


# A joint's axes in the file: X is what it bends about, Y the way it leans, Z along the limb. In a
# constraint of Unreal's X is the twist, Y the second swing and Z the first.
AXES = (-0.5, 0.5, 0.5, 0.5)
BOX, CAPSULE = "box", "capsule"


def body_as_unreals(said):
    """{shape, at, turn, size, kg}: a box by its whole sides, a capsule by its radius and the length of its
    straight part along its own Z."""
    if said["shape"] == "capsule":
        a, b = mirrored(said["from"]), mirrored(said["to"])
        out = {"shape": CAPSULE, "at": mul(add(a, b), 50.0), "turn": up_to(sub(b, a)), "size": [said["radius"] * 100, length(sub(b, a)) * 100]}
    else:
        out = {"shape": BOX, "at": mul(mirrored(said["at"]), 100.0), "turn": (0.0, 0.0, 0.0, 1.0), "size": [x * 200 for x in said["half"]]}
    return dict(out, kg=said["mass_kg"])


def joint_as_unreals(said, rest):
    """{on, at, own, up, limits}: where its bone hangs in the other's space, the joint's axes in each, and how
    far it goes to either side of its middle: first swing, second swing, twist. A constraint's limits are the
    same both ways, and a knee's are not: the middle of what the file allows is turned into the parent's axes."""
    child, parent = rest[said["bone"]], rest[said["on"]]
    back = turn_back(parent[1])
    own = qmul(mirrored_turn(tuple(said["frame"])), AXES)
    spans = [said["twist"], said["bend"], said["side"]]
    middle = turned_by(tuple(math.radians((least + most) / 2) for least, most in spans))
    twist, bend, side = [(most - least) / 2 for least, most in spans]
    return {"on": said["on"], "at": qrot(back, sub(child[0], parent[0])), "own": own, "up": qmul(qmul(qmul(back, child[1]), own), middle), "limits": [side, bend, twist]}


def rounded(value):
    if isinstance(value, dict):
        return dict((k, rounded(v)) for k, v in value.items())
    if isinstance(value, (list, tuple)):
        return [rounded(v) for v in value]
    return round(value, 5) + 0.0 if isinstance(value, float) else value


def same(a, b):
    """Whether what stands in the asset is this: to a tenth of a millimetre, a hundredth of a kilogram, a tenth
    of a degree. The engine keeps a turn of a shape as three angles and most numbers short."""
    if a is None or b is None or set(a) != set(b):
        return a is b
    for key in a:
        if key in ("turn", "own", "up"):
            if apart_deg(a[key], b[key]) > 0.1:
                return False
        elif isinstance(a[key], (list, tuple)):
            if len(a[key]) != len(b[key]) or any(abs(x - y) > (0.1 if key == "limits" else 0.01) for x, y in zip(a[key], b[key])):
                return False
        elif isinstance(a[key], float):
            if abs(a[key] - b[key]) > 0.01:
                return False
        elif a[key] != b[key]:
            return False
    return True


class Bodies(object):
    """A physics asset as bones and pairs of bones: the engine counts both, and the counts move."""
    KINDS = ("SPHERE", "BOX", "SPHYL", "CONVEX", "TAPERED_CAPSULE", "LEVEL_SET", "SKINNED_LEVEL_SET", "ML_LEVEL_SET", "SKINNED_TRIANGLE_MESH")

    def __init__(self, asset, by):
        self.asset, self.by = asset, by
        self.kinds = [getattr(unreal.AggCollisionShape, name) for name in self.KINDS if hasattr(unreal.AggCollisionShape, name)]

    def bones(self):
        return [str(name) for name in self.by.get_all_body_names(self.asset)]

    def joints(self):
        """{(bone, the one it hangs on): its place in the list}"""
        out = {}
        for at in range(self.by.get_constraint_count(self.asset)):
            bone, on = self.by.get_constraint_bone_names(self.asset, at)
            out[(str(bone), str(on))] = at
        return out

    def body(self, bone):
        """What stands on a bone, as `body_as_unreals` says it; other shapes by how many there are."""
        at = self.by.find_body_index(self.asset, bone)
        if at < 0:
            return None
        A = unreal.AggCollisionShape
        many = [self.by.get_primitive_count(self.asset, at, kind) for kind in self.kinds]
        kg = float(self.by.get_body_mass_override(self.asset, at)) if self.by.is_body_mass_override_enabled(self.asset, at) else 0.0
        if sum(many) == 1 and self.by.get_primitive_count(self.asset, at, A.BOX) == 1:
            place, turn, x, y, z = self.by.get_box_properties(self.asset, at, 0)
            return {"shape": BOX, "at": vec(place), "turn": quat_of_rotator(turn), "size": [x, y, z], "kg": kg}
        if sum(many) == 1 and self.by.get_primitive_count(self.asset, at, A.SPHYL) == 1:
            place, turn, radius, long = self.by.get_capsule_properties(self.asset, at, 0)
            return {"shape": CAPSULE, "at": vec(place), "turn": quat_of_rotator(turn), "size": [radius, long], "kg": kg}
        return {"shape": "other", "at": (0.0, 0.0, 0.0), "turn": (0.0, 0.0, 0.0, 1.0), "size": [float(n) for n in many], "kg": kg}

    def put_body(self, bone, want):
        at = self.by.find_body_index(self.asset, bone)
        if at < 0:
            at = self.by.create_empty_body(self.asset, bone)
        for kind in self.kinds:
            for one in reversed(range(self.by.get_primitive_count(self.asset, at, kind))):
                self.by.delete_primitive(self.asset, at, kind, one)
        place, turn = unreal.Vector(*want["at"]), rotator(want["turn"])
        if want["shape"] == BOX:
            # Its header calls these half sizes; they go as they are into FKBoxElem, whose sides are whole.
            self.by.add_box_to_body(self.asset, at, place, turn, unreal.Vector(*want["size"]))
        else:
            self.by.add_capsule_to_body(self.asset, at, place, turn, *want["size"])
        self.by.set_body_mass_override(self.asset, at, want["kg"])
        if vec(self.by.get_body_inertia_tensor_scale(self.asset, at)) == (1.0, 1.0, 1.0):  # else a person's own
            # A slim limb is turned by the push at its joint past where the solver's sums of that step hold, and under a
            # body's weight an arm rests there. More steps would hold it too, but the component writes its own count over an
            # asset's (SkeletalMeshComponentPhysics.cpp:1044). Of some 250 falls each, the farthest at rest is 5.8 degrees past
            # its limit with 1, 3.6 with 2 and 2.1 with 3. With 5 it is 1.3, and limbs swing a quarter slower.
            self.by.set_body_inertia_tensor_scale(self.asset, at, unreal.Vector(3.0, 3.0, 3.0))

    def joint(self, bone, on):
        at = self.joints().get((bone, on))
        if at is None:
            return None
        F = unreal.ConstraintFrame
        own, up = [from_ue(self.by.get_constraint_ref_frame(self.asset, at, frame)) for frame in (F.FRAME1, F.FRAME2)]
        M = unreal.AngularConstraintMotion
        how = self.by.get_constraint_angular_motion(self.asset, at)
        limits = [{M.ACM_LOCKED: 0.0, M.ACM_FREE: 180.0}.get(motion, float(limit)) for motion, limit in zip(how, self.by.get_constraint_angular_limits(self.asset, at))]
        return {"on": on, "at": sub(up[0], qrot(qmul(up[1], turn_back(own[1])), own[0])), "own": own[1], "up": up[1], "limits": limits}

    def put_joint(self, bone, want):
        """Where it is and how far it goes. A person's own motors and springs on it stay."""
        by, on = self.by, want["on"]
        at = self.joints().get((bone, on))
        new = at is None
        if new:
            at = by.create_constraint(self.asset, bone, on)
        F, M, L = unreal.ConstraintFrame, unreal.AngularConstraintMotion, unreal.LinearConstraintMotion
        by.set_constraint_ref_frame(self.asset, at, F.FRAME1, unreal.Transform(rotation=rotator(want["own"])))
        by.set_constraint_ref_frame(self.asset, at, F.FRAME2, unreal.Transform(location=unreal.Vector(*want["at"]), rotation=rotator(want["up"])))
        library = unreal.ConstraintInstanceBlueprintLibrary
        held = self.asset.get_constraint_by_bone_names(bone, on)
        spans = []
        for limit in want["limits"]:
            spans += [M.ACM_FREE if limit >= 180 else M.ACM_LOCKED if limit < 0.05 else M.ACM_LIMITED, limit]
        library.set_angular_limits(held, *spans)
        if new:
            library.set_linear_limits(held, L.LCM_LOCKED, L.LCM_LOCKED, L.LCM_LOCKED, 0.0)
            # A new joint's limits are springs, and a body's weight pulls a knee well past them.
            library.set_angular_soft_swing_limit_params(held, False, 50.0, 5.0, 0.0, 1.0)
            library.set_angular_soft_twist_limit_params(held, False, 50.0, 5.0, 0.0, 1.0)
            # A joint past its limits is turned a little of the way back each step: over fifteen falls none
            # rests more than 2.3 degrees past, and 6.7 without. More than this and a light foot is thrown about.
            library.set_projection_params(held, True, 1.0, 0.3)
        del held  # and with it goes what was set into the profile

    def drop_joint(self, bone, on):
        at = self.joints().get((bone, on))
        if at is not None:
            self.by.delete_constraint(self.asset, at)

    def drop_body(self, bone):
        at = self.by.find_body_index(self.asset, bone)
        if at >= 0:
            self.by.delete_body(self.asset, at)

    def meets(self, a, b, whether=None):
        """Whether two bodies push each other away; None when one is not there."""
        a, b = self.by.find_body_index(self.asset, a), self.by.find_body_index(self.asset, b)
        if a < 0 or b < 0:
            return None
        if whether is not None:
            self.by.set_collision_between(self.asset, a, b, whether)
        return bool(self.by.is_collision_enabled_between(self.asset, a, b))


def ragdoll(mesh, facts, fresh):
    """The file's ragdoll in the mesh's physics asset. What a person changed stays, body by body and joint by
    joint, until the figure's own changes there."""
    said = facts.get("ragdoll")
    if not said:
        return
    asset = mesh.get_editor_property("physics_asset")
    own = "%s_PhysicsAsset" % package(mesh)
    unreal.load_module("PhysicsAssetEditor")  # the class is there only once its editor has been wanted
    by = unreal.get_editor_subsystem(unreal.PhysicsAssetEditorSubsystem) if hasattr(unreal, "PhysicsAssetEditorSubsystem") else None
    if by is None:
        say("notes", "%s keeps the bodies the engine guessed: this Unreal has no way for a script to write them, 5.9 has. The file's are under ragdoll in its manifest.json" % (short(package(asset)) if asset else short(own)))
        return
    if asset is None:
        if not fresh:
            return  # somebody took it off
        asset = by.create_physics_asset(own, mesh)
        mesh.set_editor_property("physics_asset", asset)
        say("new", short(own))
    before = json.loads(tag(asset, "RelayBodies") or "null")
    guessed = short(package(asset)) in answer["new"]
    if before and before.get("of") != facts["name"] or not before and not guessed and not (ARGS.get("all") and tag(asset, "RelayPart")):
        say("notes", "%s was not made from %s's ragdoll and stays as it is%s" % (short(package(asset)), facts["name"], "" if before or not tag(asset, "RelayPart") else ". all: true puts the figure's own bodies and joints in it"))
        return
    rest = (lambda skeleton: skeleton.component_pose(skeleton.ref_local))(Skeleton(mesh))
    lost = sorted(set(one[key] for one in said["bodies"] + said["constraints"] for key in ("bone", "on") if one.get(key) and one[key] not in rest))
    if lost:
        wrong(mesh, "the ragdoll of its file is on bones it does not have: %s" % ", ".join(lost[:6]))
        return
    want = {"bodies": dict((one["bone"], rounded(body_as_unreals(one))) for one in said["bodies"]), "joints": dict((one["bone"], rounded(joint_as_unreals(one, rest))) for one in said["constraints"])}
    joined = [sorted([one["bone"], one["on"]]) for one in said["constraints"]]
    # An export of before relay-art said which pairs lie in each other has only the joints' own.
    want["pass"] = sorted(joined + [sorted(pair) for pair in said.get("pass") or [] if sorted(pair) not in joined])
    bodies = Bodies(asset, by)
    clean = package(asset) not in hold.unsaved
    whole = not before or bool(ARGS.get("all"))  # all of the figure's own put in, whatever stands there
    was = before or {"bodies": {}, "joints": {}, "pass": []}
    looked = was.get("looked") or {"bodies": {}, "joints": {}}
    news, over, kept = [], [], []
    with unreal.ScopedEditorTransaction("Relay: the ragdoll of %s" % facts["name"]):
        if not before:
            # The engine's own guess: capsules on other bones, each joint 45 degrees every way.
            for bone, on in bodies.joints():
                bodies.drop_joint(bone, on)
            for bone in bodies.bones():
                bodies.drop_body(bone)
        for bone, joint in was["joints"].items():
            if want["joints"].get(bone, {}).get("on") != joint["on"]:
                bodies.drop_joint(bone, joint["on"])
                news.append(bone)
        for bone in was["bodies"]:
            if bone not in want["bodies"]:
                bodies.drop_body(bone)
                news.append(bone)
        made = set()
        for what, has, put in (("bodies", bodies.body, bodies.put_body), ("joints", lambda bone: bodies.joint(bone, want["joints"][bone]["on"]), bodies.put_joint)):
            for bone, one in want[what].items():
                now, meant = has(bone), one == was[what].get(bone)
                # Against what stood there when we were done, not what we asked for: the engine rounds.
                by_hand = bone in was[what] and not same(now, looked[what].get(bone))
                if not whole and meant:
                    if by_hand:
                        kept.append("%s%s" % (bone, "" if what == "bodies" else "'s joint"))
                    continue
                if by_hand and not whole:
                    over.append(bone)
                if now is None and what == "bodies":
                    made.add(bone)
                put(bone, one)
                news.append(bone)
        apart, were = set(map(tuple, want["pass"])), set(map(tuple, was["pass"]))
        names = sorted(want["bodies"])
        for at, a in enumerate(names):
            for b in names[at + 1:]:
                if (whole or a in made or b in made or ((a, b) in apart) != ((a, b) in were)) and bodies.meets(a, b) == ((a, b) in apart):
                    bodies.meets(a, b, (a, b) not in apart)
                    news.append(a)
    if kept:
        say("kept", "%s: %s, changed in Unreal. all: true puts the figure's own back" % (short(package(asset)), ", ".join(sorted(kept))))
    if over:
        say("notes", "%s: %s had been changed in Unreal, and the figure's own changed since: the figure's is in it now" % (short(package(asset)), ", ".join(sorted(set(over)))))
    if news or not before:
        # What a person changed and we left is not what we left: it is still theirs the next time.
        held = lambda what, bone, now: looked[what].get(bone) if not whole and want[what][bone] == was[what].get(bone) else now
        want["looked"] = {"bodies": dict((bone, rounded(held("bodies", bone, bodies.body(bone)))) for bone in want["bodies"]), "joints": dict((bone, rounded(held("joints", bone, bodies.joint(bone, one["on"])))) for bone, one in want["joints"].items())}
        tag(asset, "RelayBodies", json.dumps(dict(want, of=facts["name"]), sort_keys=True))
        if clean:
            touch(asset)
        else:
            say("notes", "%s had changes nobody had saved before this import, so it was not saved either: save it yourself" % package(asset))
        if short(package(asset)) not in answer["new"]:
            say("renewed", short(package(asset)))
    else:
        say("unchanged", short(package(asset)))
    check_bodies(asset, bodies, want, kept)


def check_bodies(asset, bodies, want, kept):
    """What stands in it against what the file says, but for what a person changed."""
    off = ["the body on %s" % bone for bone, one in want["bodies"].items() if bone not in kept and not same(bodies.body(bone), one)]
    off += ["the joint of %s" % bone for bone, one in want["joints"].items() if bone + "'s joint" not in kept and not same(bodies.joint(bone, one["on"]), one)]
    if off:
        wrong(asset, "%s %s not as the file has it" % (", ".join(off[:6]), "is" if len(off) == 1 else "are"))
    names = bodies.bones()
    checked[asset.get_name()] = {"bodies": len(names), "joints": len(bodies.joints()), "kg": round(sum(bodies.body(bone)["kg"] for bone in names), 1)}
