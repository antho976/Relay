# ue_film's recorder. It runs inside the game itself (the editor program with `-game`, no window),
# started by `py`, and needs no game code. At every filmed frame it writes down the camera and, for
# every person, where each joint is in the world and on the screen, how the face stands, which bones
# and held things pass through something, and what is under hands and feet. What that means is said
# afterwards by `unreal_motion.rs`, when the game is gone. The pictures are the engine's own frame
# dump (`r.DumpingMovie`) and the sound is the mixer's recording, both switched on and off from
# here, so picture, sound and joints are of the same frames of the same run.
#
# ARGS (a dict) comes before this file. Writes <out>/joints.json, then <out>/done.json last of all.
import collections
import json
import math
import os
import re
import shutil
import time
import traceback

import unreal

OUT = ARGS["out"]
FPS = float(ARGS["fps"])
FIRST = int(round(float(ARGS["from"]) * FPS))
LAST = int(round(float(ARGS["to"]) * FPS))
SIZE = [int(ARGS["width"]), int(ARGS["height"])]
PEOPLE = [p.lower() for p in ARGS.get("people") or []]
SOUND = ARGS.get("sound", True)
# The joints a viewer reads; helper bones are left out.
KEEP = re.compile(r"pelvis|hips|spine|neck|head|clavicle|shoulder|arm|hand|thumb|index|middle|ring|pinky|thigh|calf|leg|foot|ball", re.I)
SKIP = re.compile(r"^facial_|twist|correct|^ik_|_ik\b|bicep|tricep|metacarpal|_(in|out|fwd|bck|lat|pec|scap)_|string|spring", re.I)
FINGER = re.compile(r"(thumb|index|middle|ring|pinky)(?!toe)", re.I)  # a MetaHuman has an indextoe
LIMB_END = re.compile(r"hand|(thumb|index|middle|ring|pinky)(?!toe)|foot|ball", re.I)
FOOT_END = re.compile(r"ball|toe", re.I)
THIN = 0.3  # cm: a line inside the finger, so that a finger resting on a thing touches nothing
TIP = 0.85  # the last joint of a finger is not its end: that is so much of its bone before it further on
NEAR = float(os.environ.get("RELAY_FILM_NEAR") or 11.0)  # cm round a hand: with nothing there, its fingers are not looked at one by one
SAME = 0.15  # cm: a hand that has moved less since it was looked at touches what it touched
UNDER = 15.0  # cm looked down from a hand or a foot
SLOW = 10.0  # cm a second: a hand slower than this may be resting on something
JOINTS = 12  # fewer known joints than this are no body
PLACE = 6.0  # cm: two meshes whose joints of one name are this near are one body, the clothes on it or its face
REACH = 200.0  # cm round a hand: what can move in there is watched, since it may be taken up
WATCHED = 24  # things watched for one person, the nearest
HOLD_S = 0.4  # so long a thing keeps its place in a hand that moves before it is held
HOLD_MOVED = 5.0  # cm the hand goes meanwhile
HOLD_NEAR = 20.0  # cm from the fingers, past its own thickness: a sword that hangs that far off is still meant to be held
HOLD_SIZE = 45.0  # cm, half the middle side: a door or a table is not held
HAIR_MB_S = 75.0  # of a groom's file: so much of its hair is surely on the graphics card after a second of waiting
FACE = re.compile(r"^CTRL_expressions_|^(brow|eye|cheek|jaw|mouth|nose|tongue)[A-Z]")


def rnd(values, n=2):
    return [round(float(v), n) for v in values]


# ---- where the cuts are, without the engine

def axis(pitch, yaw):
    p, y = math.radians(pitch), math.radians(yaw)
    return (math.cos(p) * math.cos(y), math.cos(p) * math.sin(y), math.sin(p))


def shots(camera):
    """Where the camera is somewhere else from one frame to the next: `[first, last]` frames. A
    camera that moves fast does so in the frames beside it too."""
    steps = [(0.0, 0.0, 0.0)]
    for a, b in zip(camera, camera[1:]):
        dot = sum(p * q for p, q in zip(axis(a[3], a[4]), axis(b[3], b[4])))
        steps.append((math.dist(a[:3], b[:3]), math.degrees(math.acos(max(-1.0, min(1.0, dot)))), abs(a[6] - b[6])))
    cuts = [0]
    for k in range(1, len(steps)):
        beside = [steps[j] for j in (k - 1, k + 1) if 0 < j < len(steps)]
        for what, least in ((0, 40.0), (1, 12.0), (2, 5.0)):
            if steps[k][what] > max([least] + [4.0 * s[what] for s in beside]):
                cuts.append(k)
                break
    return [[a, b - 1] for a, b in zip(cuts, cuts[1:] + [len(camera)])] if camera else []


def turned(q, v):
    """A direction turned by a rotation."""
    x, y, z, w = q
    a, b, c = 2 * (y * v[2] - z * v[1]), 2 * (z * v[0] - x * v[2]), 2 * (x * v[1] - y * v[0])
    return (v[0] + w * a + y * c - z * b, v[1] + w * b + z * a - x * c, v[2] + w * c + x * b - y * a)


def down(v, cm):
    return (v[0], v[1], v[2] - cm)


def middle(values):
    return sorted(values)[len(values) // 2]


def placed(where, p):
    """A point of a thing in the world, by its (place, turn, size)."""
    v, q, k = where
    return tuple(a + b for a, b in zip(v, turned(q, [x * y for x, y in zip(p, k)])))


def in_hand(hand, p):
    """A point of the world as a hand sees it, by the hand's (place, turn)."""
    v, q = hand
    return turned((-q[0], -q[1], -q[2], q[3]), [a - b for a, b in zip(p, v)])


def from_line(p, a, b):
    """How far a point is from the line between two."""
    d = [y - x for x, y in zip(a, b)]
    long = sum(x * x for x in d)
    t = max(0.0, min(1.0, sum((x - y) * z for x, y, z in zip(p, a, d)) / long)) if long > 1e-9 else 0.0
    return math.dist(p, [x + t * y for x, y in zip(a, d)])


class Grip(object):
    """Whether one thing moves with one hand: its place as the hand sees it stays while the hand
    moves. A thing that code puts there may be a frame late, so it is held against the hand of the
    frame before too. A door follows a hand as well, but its hinge stays where it is."""

    def __init__(self):
        self.ref, self.first, self.held = None, None, False

    def let_go(self):
        self.ref, self.held = None, False

    def look(self, frame, hands, thing, ends, corners, near):
        """`hands`: the hand's (place, turn) now and a frame ago; `thing`: the thing's (place, turn,
        size); `ends` and `corners` in its own space. True while it is held; `first` says since when."""
        if not near:
            self.let_go()
            return False
        at = [placed(thing, e) for e in ends]
        seen = [[in_hand(h, p) for p in at] for h in hands]
        for n, now in enumerate(seen):
            # Turned a little in the hand, the far end of a long thing goes further.
            if self.ref and self.ref[n] and any(math.dist(p, r) > 2.5 + 0.06 * math.dist(r, (0, 0, 0)) for p, r in zip(now, self.ref[n])):
                self.ref[n] = None
        if not self.ref or not any(self.ref):
            self.ref, self.first, self.held = seen, (frame, hands[0][0], [placed(thing, c) for c in corners]), False
            return False
        if not self.held and (frame - self.first[0]) >= max(3, HOLD_S * FPS) and math.dist(self.first[1], hands[0][0]) >= HOLD_MOVED:
            moved = [math.dist(placed(thing, c), was) for c, was in zip(corners, self.first[2])]
            self.held = min(moved) > 0.15 * max(moved)
        return self.held


# ---- in the game

if not ARGS.get("test"):
    # Renamed in 5.9.
    VISIBLE = unreal.TraceTypeQuery.ECC_VISIBILITY if hasattr(unreal.TraceTypeQuery, "ECC_VISIBILITY") else unreal.TraceTypeQuery.TRACE_TYPE_QUERY1


class Film(object):
    def __init__(self):
        self.tick_no = -1  # frames since the game had a player
        self.world = None
        self.player = None
        self.people = {}  # by actor and mesh, "PenitentScene_0.Body"; `called` gives the names
        self.actors, self.meshes, self.groups, self.leads = {}, {}, {}, set()
        self.scanned, self.props = set(), {}
        self.passed_over, self.boundless, self.hollow, self.crowded, self.too_many = [], set(), set(), {}, False
        self.camera = []
        self.touches = []
        self.things, self.thing_no, self.loose, self.looked = [], {}, [], 0.0
        self.state = "waiting"
        self.recording = False
        self.furred, self.hold_until = set(), None
        self.notes = []
        self.began = time.time()
        self.handle = unreal.register_slate_post_tick_callback(self.tick)
        # A game that films its own scene may quit when the scene ends: what there is, is kept.
        unreal.register_python_shutdown_callback(self.closing)

    def console(self, command):
        unreal.SystemLibrary.execute_console_command(self.world, command)

    def find_world(self):
        for world in unreal.ObjectIterator(unreal.World):
            try:
                player = unreal.GameplayStatics.get_player_controller(world, 0)
            except Exception:
                player = None
            if player:
                return world, player
        return None, None

    def hold_for_hair(self):
        """Whether the world is still held for hair by the strand to load. The engine loads it by the clock, once it is
        to be drawn, and says nowhere that it is there; a film's seconds go by its frames, so a furred beast stood bald
        in the first of them."""
        if self.hold_until is None:
            mb = 0.0
            for actor in unreal.GameplayStatics.get_all_actors_of_class(self.world, unreal.Actor):
                for comp in actor.get_components_by_class(unreal.GroomComponent):
                    groom = comp.get_editor_property("groom_asset")
                    if groom is not None and groom.get_path_name() not in self.furred:
                        self.furred.add(groom.get_path_name())
                        file = groom.get_path_name().split(".")[0].replace("/Game/", unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()) + "/", 1) + ".uasset"
                        mb += os.path.getsize(file) / 1e6 if os.path.isfile(file) else 50.0
            if not mb or not unreal.GameplayStatics.set_game_paused(self.world, True):
                return False
            self.hold_until = time.time() + 1.0 + mb / HAIR_MB_S
        if time.time() < self.hold_until:
            return True
        self.hold_until = None
        unreal.GameplayStatics.set_game_paused(self.world, False)
        return False

    # -- who is there

    def look_for_people(self):
        """Every body of every actor. What follows a body (clothes, hair, a face: by leader pose, or
        with its joints in the same places) is part of it. Asked again every second, since people
        arrive, show themselves and part."""
        for actor in unreal.GameplayStatics.get_all_actors_of_class(self.world, unreal.Actor):
            own = actor.get_name()
            comps = actor.get_components_by_class(unreal.SkeletalMeshComponent)
            if comps:
                self.look_at_actor(own, actor, comps)
            if own not in self.scanned and ARGS.get("contacts", True):
                self.scanned.add(own)
                self.look_at_props(actor)
        self.part_ways()
        for person in self.people.values():
            if not person.get("gone"):
                self.look_at_belongings(person)
        if ARGS.get("contacts", True):
            self.watch()

    def look_at_actor(self, own, actor, comps):
        there = self.actors.get(own)
        if there is None:
            # What the level calls it, `Mara` and not `Person_2`; its own name where two share one.
            try:
                label = str(actor.get_actor_label() or own)
            except Exception:
                label = own
            label = own if any(a["label"] == label for a in self.actors.values()) else label
            there = self.actors[own] = {"actor": actor, "label": label, "meshes": {}}
        try:
            hidden = bool(actor.get_editor_property("hidden"))
        except Exception:
            hidden = False
        fresh = []
        for comp in comps:
            key = "%s.%s" % (own, comp.get_name())
            mesh = there["meshes"].get(key)
            if mesh is None:
                mesh = self.read_mesh(key, comp)
                if mesh is None:
                    continue  # nothing in it yet
                there["meshes"][key] = self.meshes[key] = mesh
                fresh.append(mesh)
            try:
                mesh["shown"] = bool(comp.is_visible()) and not hidden
            except Exception:
                mesh["shown"] = False
        for mesh in fresh:
            self.join(there, mesh)
            if len(mesh["bones"]) < JOINTS and ARGS.get("contacts", True):
                self.look_at_prop(mesh["comp"])
        for group in dict((id(m["group"]), m["group"]) for m in there["meshes"].values()).values():
            if group["person"] is None:
                self.add_person(own, there, group)

    @staticmethod
    def read_mesh(key, comp):
        try:
            names = [str(comp.get_bone_name(i)) for i in range(comp.get_num_bones())]
            asset = comp.get_skeletal_mesh_asset()
        except Exception:
            return None
        if not names or not asset:
            return None
        try:
            shapes = [str(n) for n in asset.get_all_morph_target_names()]
        except Exception:
            shapes = []
        try:
            called = str(asset.get_name())
        except Exception:
            called = "?"
        return {"key": key, "comp": comp, "name": key.split(".", 1)[1], "mesh": called, "all": len(names), "shapes": shapes, "shown": False,
                "bones": [b for b in names if KEEP.search(b) and not SKIP.search(b)], "group": None}

    def join(self, there, mesh):
        """The group of meshes that are one body: with its leader's, else with one in the same place."""
        lead, seen = mesh["comp"], []
        for _ in range(8):
            try:
                up = lead.get_editor_property("leader_pose_component")
            except Exception:
                up = None
            if not up or up in seen:
                break
            lead = up
            seen.append(up)
        if seen:
            try:
                key = "%s.%s" % (lead.get_owner().get_name(), lead.get_name())
            except Exception:
                key = "%s.%s" % (mesh["key"].split(".", 1)[0], lead.get_name())
            self.leads.add(key)
            group = self.meshes[key]["group"] if key in self.meshes else None
            group = group or self.groups.setdefault(key, {"root": key, "meshes": [], "person": None})
        else:
            group = self.groups.setdefault(mesh["key"], {"root": mesh["key"], "meshes": [], "person": None})
            if not group["meshes"]:  # nobody follows it so far
                near = [m for a in self.with_parents(there) for m in a["meshes"].values() if m is not mesh and m["group"]]
                same = next((m for m in near if self.together(mesh, m, PLACE)), None)
                if same:
                    del self.groups[mesh["key"]]
                    group = same["group"]
        mesh["group"] = group
        group["meshes"].append(mesh)

    def with_parents(self, there):
        """An actor and those it is attached to: clothes can be an actor of their own."""
        out, actor = [there], there["actor"]
        for _ in range(4):
            try:
                actor = actor.get_attach_parent_actor()
            except Exception:
                actor = None
            if not actor:
                break
            out += [a for k, a in self.actors.items() if k == actor.get_name()]
        return out

    @staticmethod
    def together(a, b, cm):
        """Whether two meshes have one skeleton in one place."""
        other = dict((n.lower(), n) for n in b["bones"])
        both = [(n, other[n.lower()]) for n in a["bones"] if n.lower() in other]
        if len(both) < 3 or 2 * len(both) < min(len(a["bones"]), len(b["bones"])):
            return False
        far = []
        for m, n in both[::max(1, len(both) // 9)]:
            p, q = [c["comp"].get_socket_transform(x, unreal.RelativeTransformSpace.RTS_WORLD).translation for c, x in ((a, m), (b, n))]
            far.append(math.dist((p.x, p.y, p.z), (q.x, q.y, q.z)))
        return middle(far) <= cm

    def part_ways(self):
        """Bodies that only stood in one place, as they do where they are made, are several."""
        for group in dict((id(m["group"]), m["group"]) for m in self.meshes.values()).values():
            first = self.meshes[group["person"]] if group["person"] else group["meshes"][0]
            apart = []
            for mesh in group["meshes"] if len(group["meshes"]) > 1 else []:
                try:
                    if mesh is not first and not self.together(mesh, first, 5 * PLACE):
                        apart.append(mesh)
                except Exception:
                    pass
            if not apart:
                continue
            group["meshes"] = [m for m in group["meshes"] if m not in apart]
            gone = [m["comp"] for m in apart]
            person = self.people.get(group["person"])
            if person:
                person["parts"] = [c for c in person["parts"] if c not in gone]
                person["faces"] = [f for f in person["faces"] if f[0] not in gone]
            if group["root"] != first["key"]:
                self.groups.pop(group["root"], None)
                group["root"] = first["key"]
            self.groups[first["key"]] = group
            for mesh in apart:
                mesh["group"] = None
            for mesh in apart:
                self.join(self.actors[mesh["key"].split(".", 1)[0]], mesh)
            if person and not self.wanted(group):
                del self.people[group["person"]]
                self.passed_over.append(group["person"])
            for mesh in apart:
                if mesh["group"]["person"] is None:
                    self.add_person(mesh["key"].split(".", 1)[0], self.actors[mesh["key"].split(".", 1)[0]], mesh["group"])

    def wanted(self, group):
        """Whether `people` asks for this body: by its actor, or by its own meshes."""
        own = group["person"].split(".", 1)[0]
        there = self.actors[own]
        said = [there["label"], own, there["actor"].get_class().get_name()] + [n for m in group["meshes"] for n in (m["name"], m["mesh"])]
        return not PEOPLE or any(p in " ".join(said).lower() for p in PEOPLE)

    def add_person(self, own, there, group):
        """The mesh of a body with the most joints, the one the others follow before another of as many."""
        shown = any(m["shown"] for m in group["meshes"])
        # An unseen mesh that leads the seen ones, as under a MetaHuman, has the joints of them all.
        can = [m for m in group["meshes"] if len(m["bones"]) >= JOINTS and (m["shown"] or shown and m["key"] in self.leads)]
        if not can:
            return
        best = max(can, key=lambda m: (len(m["bones"]), m["key"] == group["root"]))
        actor, comp, bones = there["actor"], best["comp"], best["bones"]
        kind = actor.get_class().get_name()
        group["person"] = best["key"]
        if not self.wanted(group):
            self.passed_over.append(best["key"])
            return
        faces = [(m["comp"], m["shapes"]) for m in group["meshes"] if m["shapes"] and m["shown"]]
        parts = [m["comp"] for m in group["meshes"]]
        # Small things on it, a head or hair with no skeleton in common, hang on it; with one body in an actor all do.
        alone = sum(len(m["bones"]) >= JOINTS and m["group"] is not group for m in there["meshes"].values()) == 0
        for m in there["meshes"].values():
            if m["group"] is not group and len(m["bones"]) < JOINTS and (alone or self.hangs_on(m["comp"], parts)):
                parts.append(m["comp"])
                m["of"] = best["key"]
                if m["shapes"] and m["shown"]:
                    faces.append((m["comp"], m["shapes"]))
        # A face that joints drive, as a MetaHuman's, has its curves in the animation of one of its meshes.
        for c in parts:
            try:
                curves = [str(n) for n in c.get_anim_instance().get_all_curve_names() if FACE.search(str(n))]
                if curves and not any(set(curves) <= set(shapes) for _, shapes in faces):
                    faces.append((c, curves))
            except Exception:
                pass
        person = {"actor": actor, "own": own, "comp": comp, "group": group, "parts": parts, "faces": faces, "class": kind, "bones": bones,
                  "parent": dict((b, self.kept_parent(comp, b, set(bones))) for b in bones),
                  "from": len(self.camera), "at": [], "turn": [], "screen": [], "face": {}, "gap": {}, "items": {}, "named": {}, "watch": {}, "own_near": set()}
        person["chains"] = self.chains(person)
        person["sole"] = self.soles(comp, bones)
        self.people[best["key"]] = person
        self.look_at_belongings(person)

    @staticmethod
    def hangs_on(part, bodies):
        for _ in range(8):
            part = part.get_attach_parent()
            if not part:
                return False
            if part in bodies:
                return True
        return False

    def called(self, key):
        """A body's name: its actor's, and which of them it is where the actor has several."""
        own = key.split(".", 1)[0]
        there = self.actors.get(own)
        if not there:
            return key
        bodies = set(m["group"]["person"] or m["key"] for m in there["meshes"].values() if len(m["bones"]) >= JOINTS and m is self.head(m["group"]))
        return "%s %s" % (there["label"], self.meshes[key]["name"]) if len(bodies) > 1 and key in self.meshes else there["label"]

    @staticmethod
    def head(group):
        """The mesh a group is counted by, whether it is seen or not."""
        return max(group["meshes"], key=lambda m: (len(m["bones"]), m["key"] == group["root"]))

    def settle(self):
        """Two bodies of one actor whose joints were in the same places all along were one: a copied
        pose comes a frame late, or began after the film did."""
        for key in sorted(self.people, key=lambda k: len(self.people[k]["bones"])):
            p = self.people[key]
            for other in list(self.people):
                q = self.people[other]
                if other == key or not p["at"] or not q["at"] or p["own"] != q["own"] and q["actor"] not in self.up_from(p["actor"]) and p["actor"] not in self.up_from(q["actor"]):
                    continue
                index = dict((b.lower(), i) for i, b in enumerate(q["bones"]))
                both = [(i, index[b.lower()]) for i, b in enumerate(p["bones"]) if b.lower() in index]
                first, last = max(p["from"], q["from"]), min(p["from"] + len(p["at"]), q["from"] + len(q["at"]))
                if len(both) < 3 or 2 * len(both) < len(p["bones"]) or last <= first:
                    continue
                far = [middle([math.dist(p["at"][k - p["from"]][i], q["at"][k - q["from"]][j]) for i, j in both]) for k in range(first, last, max(1, (last - first) // 60))]
                if middle(far) > PLACE:
                    continue
                for shape, line in p["face"].items():
                    q["face"].setdefault(shape, ([0.0] * (p["from"] - q["from"]) + line)[max(0, q["from"] - p["from"]):])
                q["parts"] += p["parts"]
                q["group"]["meshes"] += [m for m in p["group"]["meshes"] if m not in q["group"]["meshes"]]
                for m in p["group"]["meshes"]:
                    m["group"] = q["group"]
                del self.people[key]
                self.touches = [t for t in self.touches if t[1] != key]
                break

    @staticmethod
    def up_from(actor):
        out = []
        for _ in range(4):
            try:
                actor = actor.get_attach_parent_actor()
            except Exception:
                actor = None
            if not actor:
                break
            out.append(actor)
        return out

    @staticmethod
    def kept_parent(comp, bone, kept):
        """The nearest joint above it that is recorded too."""
        for _ in range(64):
            bone = str(comp.get_parent_bone(bone))
            if bone in ("None", ""):
                return None
            if bone in kept:
                return bone
        return None

    def on_screen(self, v):
        """As shares of the picture; None behind the camera. Asked of the engine, so a camera with
        bars or its own shape is right too."""
        p = unreal.GameplayStatics.project_world_to_screen(self.player, v, False)
        if p is None:
            return None
        return [round(p.x / self.view[0], 4), round(p.y / self.view[1], 4)]

    @staticmethod
    def chains(person):
        """Each limb's end: a hand with its fingers as chains of joints, or a foot."""
        up, out = person["parent"], []
        kids = {}
        for b in person["bones"]:
            kids.setdefault(up[b], []).append(b)
        for b in person["bones"]:
            if FINGER.search(b) or not LIMB_END.search(b) or not up[b]:
                continue
            fingers = []
            for first in [k for k in kids.get(b, []) if FINGER.search(k)]:
                line = [first]
                while kids.get(line[-1]):
                    line.append(kids[line[-1]][0])
                fingers.append(line)
            out.append({"bone": b, "fingers": fingers, "foot": not re.search("hand", b, re.I), "last": None, "seen": [], "was": None})
        # What stands on the floor is the ball, where there is one.
        for c in out:
            c["stands"] = c["foot"] and not any(FOOT_END.search(k) for k in kids.get(c["bone"], []))
        return out

    @staticmethod
    def soles(comp, bones):
        """How high each foot's joint is over the floor it was made to stand on: the body's zero."""
        out = {}
        try:
            size = abs(comp.get_world_transform().scale3d.z)
            names = [str(comp.get_bone_name(i)) for i in range(comp.get_num_bones())]
            index = dict((n, i) for i, n in enumerate(names))
            for bone in bones:
                if not FOOT_END.search(bone) and not re.search("foot", bone, re.I):
                    continue
                at, b = (0.0, 0.0, 0.0), bone
                while b in index:
                    m = comp.get_ref_pose_transform(index[b])
                    q, v, k = m.rotation, m.translation, m.scale3d
                    at = turned((q.x, q.y, q.z, q.w), (at[0] * k.x, at[1] * k.y, at[2] * k.z))
                    at = (at[0] + v.x, at[1] + v.y, at[2] + v.z)
                    b = str(comp.get_parent_bone(b))
                out[bone] = round(at[2] * size, 2)
        except Exception:
            pass
        return out

    # -- what they hold

    @staticmethod
    def sizes(part):
        """`[name, ends of its long side, half its middle side, its corners]` in its own space."""
        mesh = part.get_skeletal_mesh_asset() if isinstance(part, unreal.SkeletalMeshComponent) else part.get_editor_property("static_mesh")
        box = mesh.get_bounds()
        mid, half = (box.origin.x, box.origin.y, box.origin.z), (box.box_extent.x, box.box_extent.y, box.box_extent.z)
        long = max(range(3), key=lambda i: half[i])
        end = [half[i] if i == long else 0.0 for i in range(3)]
        corners = [tuple(m + k * h for m, h, k in zip(mid, half, (x, y, z))) for x in (-1, 1) for y in (-1, 1) for z in (-1, 1)]
        return mesh.get_name(), [tuple(m + k * e for m, e in zip(mid, end)) for k in (-1, 1)], sorted(half)[1], corners

    @staticmethod
    def spot(part):
        m = part.get_world_transform()
        q, v, k = m.rotation, m.translation, m.scale3d
        return (v.x, v.y, v.z), (q.x, q.y, q.z, q.w), (k.x, k.y, k.z)

    @staticmethod
    def item_name(person, key, name):
        """Two cups of one mesh are two things."""
        if key not in person["named"]:
            many = sum(n == name or n.startswith(name + " ") for n in person["named"].values())
            person["named"][key] = "%s %d" % (name, many + 1) if many else name
        return person["named"][key]

    def look_at_belongings(self, person):
        """What hangs on a person is no obstacle to it; what hangs on a hand is held."""
        person["ignore"], hung = [person["actor"]], []
        try:
            person["ignore"] += [a for a in person["actor"].get_attached_actors(True, True) or [] if a]
        except Exception:
            pass
        for actor in person["ignore"]:
            for cls in (unreal.StaticMeshComponent, unreal.SkeletalMeshComponent):
                try:
                    hung += [c for c in actor.get_components_by_class(cls) if c not in person["parts"]]
                except Exception:
                    pass
        person["held"], person["worn"] = [], set()
        for part in hung:
            try:
                link, socket = part, str(part.get_attach_socket_name())
                for _ in range(8):  # up to the body: a scope on a gun in a hand
                    up = link.get_attach_parent()
                    if up is None or up in person["parts"]:
                        break
                    link, socket = up, str(up.get_attach_socket_name())
                if up is None:
                    # Only in the same actor: whoever wrote the scene may move it with a hand.
                    self.look_at_prop(part)
                    continue
                person["worn"].add(part.get_path_name())
                bone = str(up.get_socket_bone_name(socket)) if socket not in ("", "None") else ""
                if not re.search("hand|thumb|index|middle|ring|pinky", bone, re.I) or not part.is_visible():
                    continue
                name, ends, thick, _ = self.sizes(part)
                if thick <= 0:
                    self.boundless.add(name)
                person["held"].append((self.item_name(person, part.get_path_name(), name), part, bone, ends, thick))
            except Exception:
                continue

    def look_at_props(self, actor):
        for part in actor.get_components_by_class(unreal.StaticMeshComponent) or []:
            self.look_at_prop(part)

    def look_at_prop(self, part):
        """Keeps what can move, since a hand may take it up, and what has no collision, since nothing meets it."""
        key = None
        try:
            key = part.get_path_name()
            if key in self.props or isinstance(part, unreal.SkeletalMeshComponent) and self.a_body(part):
                return
            if len(self.props) >= 20000:
                self.too_many = True
                return
            self.props[key] = prop = {"key": key, "part": part, "moves": False, "solid": True}
            many = getattr(unreal, "InstancedStaticMeshComponent", None)
            if many and isinstance(part, many):
                return
            prop["solid"] = "NO_COLLISION" not in str(part.get_collision_enabled())
            prop["moves"] = "MOVABLE" in str(part.get_editor_property("mobility"))
            if not (prop["moves"] or not prop["solid"]):
                return
            prop["name"], prop["ends"], prop["thick"], prop["corners"] = self.sizes(part)
            if prop["thick"] <= 0:
                self.boundless.add(prop["name"])
                prop["moves"] = False
            # A part of a larger thing, a handle on its door, goes where that goes.
            up = part.get_attach_parent()
            while up and prop["moves"]:
                prop["moves"] = not isinstance(up, unreal.MeshComponent)
                up = up.get_attach_parent()
            prop["owner"] = part.get_owner()
        except Exception:
            self.props.get(key, {}).update(moves=False, solid=True)

    def a_body(self, part):
        return any(m["comp"] == part and len(m["bones"]) >= JOINTS for m in self.meshes.values())

    def watch(self):
        """Which things near each hand may be taken up in the next second."""
        near = []
        for prop in self.props.values():
            if not prop["moves"] and prop["solid"]:
                continue
            try:
                if not prop["part"].is_visible():
                    continue
                mid, half, _ = unreal.SystemLibrary.get_component_bounds(prop["part"])
                near.append((prop, (mid.x, mid.y, mid.z), (half.x, half.y, half.z)))
            except Exception:
                prop["moves"], prop["solid"] = False, True  # it is gone
        for key, person in self.people.items():
            if person.get("gone") or not person["at"]:
                continue
            spots = dict(zip(person["bones"], person["at"][-1]))
            ends = [(c["foot"], spots[c["bone"]]) for c in person["chains"]]
            found = []
            for prop, mid, half in near:
                if prop["key"] in person["worn"]:
                    continue
                away = [(foot, math.sqrt(sum(max(0.0, abs(p - m) - h) ** 2 for p, m, h in zip(at, mid, half)))) for foot, at in ends]
                if not prop["solid"] and min([d for _, d in away] or [999]) < 15.0:
                    self.hollow.add(prop["name"])
                hands = [d for foot, d in away if not foot]
                if prop["moves"] and hands and min(hands) < REACH and prop["thick"] < HOLD_SIZE:
                    found.append((min(hands), prop["key"], prop))
                    if min(hands) < 15.0 and prop["owner"] == person["actor"]:
                        person["own_near"].add(prop["name"])
            found.sort(key=lambda f: f[:2])
            if len(found) > WATCHED:
                self.crowded[key] = max(self.crowded.get(key, 0), len(found) - WATCHED)
            old = person["watch"]
            person["watch"] = dict((k, old.get(k) or {"prop": prop, "seen": collections.deque(maxlen=int(2 * FPS) + 1), "grips": {}}) for _, k, prop in found[:WATCHED])
            person["watch"].update((k, w) for k, w in old.items() if any(g.held for g in w["grips"].values()))

    def carried(self, key, person, where):
        """What moves with a hand is held, attached to it or not: by the scene's own code, or by physics."""
        frame, k = len(self.camera) - 1, len(person["at"]) - 1
        if k < 1:
            return
        hands = []
        for limb in person["chains"]:
            if not limb["foot"]:
                i = person["bones"].index(limb["bone"])
                fingers = [where[b] for line in limb["fingers"] for b in line]
                wrist, elbow = where[limb["bone"]], where[person["parent"][limb["bone"]]]
                long = math.dist(wrist, elbow) or 1.0
                # Without fingers, where they would be.
                fingers = fingers or [tuple(w + 9.0 * (w - e) / long for w, e in zip(wrist, elbow))]
                hands.append((limb["bone"], elbow, [(tuple(person["at"][n][i]), tuple(person["turn"][n][i])) for n in (k, k - 1)], wrist, fingers))
        for name, watched in list(person["watch"].items()):
            prop = watched["prop"]
            try:
                thing = self.spot(prop["part"])
            except Exception:
                del person["watch"][name]
                continue
            watched["seen"].append((k, thing))
            a, b = [placed(thing, e) for e in prop["ends"]]
            thick = prop["thick"] * abs(thing[2][0])
            by = []
            for bone, elbow, both, wrist, fingers in hands:
                grip = watched["grips"].setdefault(bone, Grip())
                nearest = min(from_line(f, a, b) for f in fingers)
                # Nearer the forearm than any finger it is a cuff or a watch; a long thing is asked of its nearest place.
                mid = [(x + y) / 2 for x, y in zip(a, b)]
                worn = min(math.dist(f, mid) for f in fingers) > from_line(mid, elbow, wrist) if math.dist(a, b) < 30 else nearest > from_line(wrist, a, b)
                near = nearest - thick < HOLD_NEAR and not worn
                if grip.look(k, both, thing, prop["ends"], prop["corners"], near):
                    by.append((bone, grip))
            if not by:
                continue
            item = self.item_name(person, name, prop["name"])
            line = person["items"].get(item)
            since = min(g.first[0] for _, g in by)
            # From where it began to move with the hand, not from where that was sure.
            missing = [s for s in watched["seen"] if s[0] >= max(since, len(line["ends"]) if line else 0)]
            for n, then in missing:
                self.hold(key, person, item, [h for h, _ in by], prop["ends"], prop["thick"], then, n, [prop["owner"]] if prop["owner"] else [])

    def hold(self, key, person, thing, hands, ends, thick, at, k, ignore=()):
        """One frame of a held thing: where its long side is, and what that goes through."""
        a, b = [placed(at, e) for e in ends]
        line = person["items"].setdefault(thing, {"bone": hands[0], "hands": [], "thick": round(thick * abs(at[2][0]), 2), "ends": []})
        line["hands"] += [h for h in hands if h not in line["hands"]]
        line["ends"].extend([None] * (k - len(line["ends"])))
        line["ends"].append(rnd(a + b))
        # A little short of its ends, or a cup that stands on a table is in it.
        wrist = dict(zip(person["bones"], person["at"][k])).get(hands[0], a)
        a, b = sorted([tuple(0.95 * p + 0.05 * r for p, r in pair) for pair in (zip(a, b), zip(b, a))], key=lambda e: math.dist(e, wrist))
        got = self.crosses(person, a, b, ignore)
        if got:
            self.touches.append([person["from"] + k, key, "item:" + thing] + got)

    def thing(self, fact):
        other, part = fact.get("hit_actor"), fact.get("hit_component")
        name = other.get_name() if other else "?"
        there = self.actors.get(name)
        if there:
            # A body, by the mesh that was met or the only one there; its name is given when the film is over.
            bodies = [k for k, p in self.people.items() if p["own"] == name]
            name = next((k for k in bodies if part in self.people[k]["parts"]), bodies[0] if bodies else there["label"])
        try:
            name = part.get_editor_property("static_mesh").get_name()
        except Exception:
            pass
        return name

    def trace(self, a, b, radius, person, ignore=()):
        """What a ball of this radius meets first from one place to another, on the real triangles.
        The person and what they hold are left out; a thing without collision is not seen."""
        hit = unreal.SystemLibrary.sphere_trace_single(self.world, unreal.Vector(*a), unreal.Vector(*b), radius, VISIBLE, True,
                                                       person["ignore"] + list(ignore), unreal.DrawDebugTrace.NONE, True)
        return hit.to_dict() if hit is not None else None  # blocking, inside from the start, …, impact point, impact normal, …, actor, component

    def crosses(self, person, a, b, ignore=()):
        """`[thing, how far the end inside it lies under its surface, the way out]` where a line
        crosses a surface; both ways, since a surface is only met from its front. Through a
        whole thing, the way out is the way it came in: at the side of `a`."""
        for start, end in ((a, b), (b, a)):
            fact = self.trace(start, end, THIN, person, ignore)
            point = fact and fact.get("impact_point")
            if point:
                n = fact.get("impact_normal") or fact.get("normal")
                n = (n.x, n.y, n.z) if n else (0.0, 0.0, 0.0)
                deep = sum((p - e) * w for p, e, w in zip((point.x, point.y, point.z), end, n))
                return [self.thing(fact), round(max(deep, 0.0), 2)] + rnd(n)
        return None

    def under(self, person, bone, at, lift):
        """How high a point is over what lies under it, kept beside the joints."""
        fact = self.trace(down(at, -lift), down(at, UNDER), THIN, person)
        point, line = fact and fact.get("impact_point"), person["gap"].setdefault(bone, [])
        line.extend([None] * (len(person["at"]) - 1 - len(line)))
        line.append([round(at[2] - point.z, 2), self.number(self.thing(fact))] if point else None)

    def number(self, name):
        if name not in self.thing_no:
            self.thing_no[name] = len(self.things)
            self.things.append(name)
        return self.thing_no[name]

    def contacts(self, name, person, at):
        frame, where = len(self.camera) - 1, dict(zip(person["bones"], at))
        for limb in person["chains"]:
            bone = limb["bone"]
            found = [[bone] + c for c in [self.crosses(person, where[person["parent"][bone]], where[bone])] if c]
            if limb["foot"]:
                if limb["stands"]:
                    self.under(person, bone, where[bone], 10.0)
            else:
                found += self.hand(person, limb, where)
            self.touches += [[frame, name] + c for c in found]
        for thing, part, bone, ends, thick in person.get("held") or []:
            try:
                at = self.spot(part)
            except Exception:
                continue
            self.hold(name, person, thing, [bone], ends, thick, at, len(person["at"]) - 1)
        self.carried(name, person, where)

    def hand(self, person, limb, where):
        lines = []
        for finger in limb["fingers"]:
            line = [(b, where[b]) for b in finger]
            if len(line) > 1:
                (_, a), (last, b) = line[-2:]
                line.append((last, tuple(q + TIP * (q - p) for p, q in zip(a, b))))
            lines.append(line)
        wrist = where[limb["bone"]]
        spots = [wrist] + [p for line in lines for _, p in line]
        was, limb["was"] = limb["was"], wrist
        # Resting hands hardly move, and most others have nothing near them.
        if limb["last"] is None or max(math.dist(p, q) for p, q in zip(spots, limb["last"])) > SAME:
            limb["last"], limb["seen"], limb["near"] = spots, [], True
            if lines:
                far = max((line[-1][1] for line in lines), key=lambda p: math.dist(p, wrist))
                limb["near"] = bool(self.trace(wrist, far, NEAR, person) or self.trace(far, wrist, NEAR, person))
            for line in lines if limb["near"] else []:
                for (_, a), (bone, b) in zip([(None, wrist)] + line, line):
                    got = self.crosses(person, a, b)
                    if got:
                        limb["seen"].append([bone] + got)
        if limb["near"] and was and math.dist(was, wrist) * FPS < SLOW:
            self.under(person, limb["bone"], wrist, 0.0)
            for line in lines:
                self.under(person, line[-1][0], line[-1][1], 2.0)
        return limb["seen"]

    def look_at_loose_things(self):
        """Small things near a person that hang in the air: once a second, from five places under each."""
        kinds, seen = [], set()
        for n in ("1", "2"):  # what stands and what can move
            kind = getattr(unreal.ObjectTypeQuery, "OBJECT_TYPE_QUERY" + n, None)
            kinds += [kind] if kind is not None else []
        for person in self.people.values():
            if person.get("gone") or not person["at"]:
                continue
            spots = dict(zip(person["bones"], person["at"][-1]))
            for hand in [c["bone"] for c in person["chains"] if not c["foot"]]:
                for part in unreal.SystemLibrary.sphere_overlap_components(self.world, unreal.Vector(*spots[hand]), 60.0, kinds, unreal.StaticMeshComponent, person["ignore"]) or []:
                    if part.get_path_name() in seen:
                        continue
                    if len(seen) > 60:
                        self.crowded["loose"] = max(self.crowded.get("loose", 0), 1)
                        continue
                    seen.add(part.get_path_name())
                    mid, half, _ = unreal.SystemLibrary.get_component_bounds(part)
                    if max(half.x, half.y, half.z) > 40 or max(half.x, half.y, half.z) < 1:
                        continue
                    gaps = []
                    for x, y in ((0, 0), (.7, .7), (.7, -.7), (-.7, .7), (-.7, -.7)):
                        low = (mid.x + x * half.x, mid.y + y * half.y, mid.z - half.z)
                        fact = self.trace(down(low, -1.0), down(low, UNDER), THIN, person)
                        point = fact and fact.get("impact_point")
                        gaps.append((low[2] - point.z, self.thing(fact)) if point else (UNDER, None))
                    gap, on = min(gaps, key=lambda g: g[0])
                    if on:
                        self.loose.append([len(self.camera) - 1, part.get_editor_property("static_mesh").get_name(), round(gap, 2), on] + rnd([mid.x, mid.y, mid.z]))

    def record(self):
        manager = unreal.GameplayStatics.get_player_camera_manager(self.world, 0)
        loc, rot = manager.get_camera_location(), manager.get_camera_rotation()
        self.camera.append(rnd([loc.x, loc.y, loc.z]) + rnd([rot.pitch, rot.yaw, rot.roll], 3) + [round(manager.get_fov_angle(), 3)])
        size = self.player.get_viewport_size()
        self.view = [max(size[0], 1), max(size[1], 1)]
        for name, person in self.people.items():
            if person.get("gone"):
                continue
            at, turn, screen = [], [], []
            try:
                for bone in person["bones"]:
                    m = person["comp"].get_socket_transform(bone, unreal.RelativeTransformSpace.RTS_WORLD)
                    v, q = m.translation, m.rotation
                    at.append(rnd([v.x, v.y, v.z]))
                    turn.append(rnd([q.x, q.y, q.z, q.w], 5))
                    screen.append(self.on_screen(v))
            except Exception:
                person["gone"] = True
                self.notes.append("%s left after %.2f s" % (self.called(name), float(ARGS["from"]) + len(self.camera) / FPS))
                continue
            n = len(person["at"])
            person["at"].append(at)
            person["turn"].append(turn)
            person["screen"].append(screen)
            for comp, shapes in person["faces"]:
                anim = comp.get_anim_instance()
                for shape in shapes:
                    # Set by the game, or driven by a curve of the animation.
                    value = comp.get_morph_target(shape) or (anim.get_curve_value(shape) if anim else 0.0)
                    if value or shape in person["face"]:
                        line = person["face"].setdefault(shape, [])
                        line.extend([0.0] * (n - len(line)))
                        line.append(round(value, 3))
            if ARGS.get("contacts", True):
                began = time.perf_counter()
                self.contacts(name, person, at)
                self.looked += time.perf_counter() - began
        if ARGS.get("contacts", True) and len(self.camera) % int(round(FPS)) == 1 and self.loose is not None:
            try:
                self.look_at_loose_things()
            except Exception as error:
                self.loose, _ = None, self.notes.append("things that hang in the air were not looked for: %s" % error)

    def tick(self, _delta):
        try:
            self.step()
        except Exception:
            self.finish(traceback.format_exc())

    def step(self):
        if self.state in ("done", "closing"):
            return
        if self.state == "ending":
            # The last pictures and the sound are written in the background.
            self.tick_no += 1
            if self.tick_no > LAST + FPS:
                self.finish(None)
            return
        # Asked every frame: the world changes when the game travels to another map.
        self.world, self.player = self.find_world()
        if self.world is None:
            return
        # At the first frame, and at the last one before the film, for what came with another map.
        first = max(FIRST, 1) - 1
        if self.state in ("waiting", "before") and self.tick_no + 1 in (0, first) and hasattr(unreal, "GroomComponent"):
            try:
                if self.hold_for_hair():
                    return
            except Exception as error:
                self.notes.append("hair by the strand was not waited for, and may be missing from the first frames: %s" % error)
        self.tick_no += 1
        n = self.tick_no
        if self.state == "waiting":
            self.state = "before"
            for command in ARGS.get("console") or []:
                self.console(command)
        # This runs after a frame was drawn, so what is switched on now is on from the next one.
        if n == first:
            self.quick = self.room_for_quick()
            if self.quick:
                os.makedirs(os.path.join(OUT, "frames"), exist_ok=True)
                self.console("DisableAllScreenMessages")  # as the dump does by itself
                self.picture(0)
            else:
                self.console("r.DumpingMovie -1")
            if SOUND:
                try:
                    unreal.AudioMixerLibrary.start_recording_output(self.world, (LAST - FIRST) / FPS + 1.0)
                    self.recording = True
                except Exception as error:
                    self.notes.append("no sound was recorded: %s" % error)
            self.state = "filming"
        elif self.state == "filming":
            if len(self.camera) % int(round(FPS)) == 0:
                self.look_for_people()
            elif len(self.camera) in (2, 5, 10):
                self.part_ways()
                # Nobody had been anywhere at the first look.
                if len(self.camera) == 2 and ARGS.get("contacts", True):
                    self.watch()
            self.record()
            if n >= LAST - 1:
                self.cut()
                self.state = "ending"
            else:
                self.picture(len(self.camera))

    def room_for_quick(self):
        """Whether every frame can be on the disk as it is, twice over, and 5 GB left."""
        try:
            return shutil.disk_usage(OUT).free > 2 * (LAST - FIRST + 1) * SIZE[0] * SIZE[1] * 4 + 5e9
        except Exception:
            return False

    def picture(self, k):
        """Asks for the next frame drawn. The engine's own dump packs each into a PNG while the game waits, which
        took most of a film. A picture asked for by name has the format of its name, and a bitmap is only
        written down; while the dump is on, names are not heard."""
        if self.quick and k == 3 and not os.path.isfile(os.path.join(OUT, "frames", "MovieFrame00000.bmp")):
            self.quick = False
            self.notes.append("the engine did not write its frames as bitmaps, so it packs them, which is slower; the first %d are missing" % k)
            self.console("r.DumpingMovie -1")
        if self.quick:
            self.console('Shot filename="%s" -nosuffix' % os.path.join(OUT, "frames", "MovieFrame%05d.bmp" % k))

    def cut(self):
        self.console("r.DumpingMovie 0")
        if self.recording:
            unreal.AudioMixerLibrary.stop_recording_output(self.world, unreal.AudioRecordingExportType.WAV_FILE, ARGS["sound_name"], "")
        self.write()

    def write(self):
        self.settle()
        names = dict((k, self.called(k)) for k in self.people)
        people = {}
        for key, p in self.people.items():
            if p["at"]:
                people[names[key]] = dict((k, p[k]) for k in ("class", "bones", "parent", "from", "at", "turn", "screen", "face", "gap", "sole", "items"))
                people[names[key]]["meshes"] = sorted(set(m["mesh"] for m in self.meshes.values() if m["group"] is p["group"] or m.get("of") == key))
        self.touches = [t for t in self.touches if t[1] in names]
        for touch in self.touches:
            touch[1], touch[3] = names.get(touch[1], touch[1]), names.get(touch[3], touch[3])
        self.things = [names.get(t, t) for t in self.things]
        for loose in self.loose or []:
            loose[3] = names.get(loose[3], loose[3])
        with open(os.path.join(OUT, "joints.json"), "w", encoding="utf-8") as f:
            json.dump({"fps": FPS, "from": float(ARGS["from"]), "size": SIZE, "shots": shots(self.camera), "camera": self.camera, "people": people,
                       "through": self.touches, "things": self.things, "loose": self.loose or [], "unchecked": self.unchecked(), "looked_s": round(self.looked, 2),
                       "passed_over": sorted(set(self.called(k) for k in self.passed_over))}, f, separators=(",", ":"))

    def unchecked(self):
        """What nobody looked at, and why: silence about it is not approval."""
        some = lambda names: ", ".join(sorted(names)[:6]) + (" and %d more" % (len(names) - 6) if len(names) > 6 else "")
        out = []
        heads = [(m, self.head(m["group"])) for m in self.meshes.values()]
        bodies = [m for m, head in heads if m is head and not m.get("of")]
        left = lambda want: set(self.called(m["key"]) for m in bodies if m["group"]["person"] is None and want(m))
        for names, why in [
            (set(self.called(k) for k in self.passed_over), "left out by `people`"),
            (left(lambda m: len(m["bones"]) >= JOINTS), "bodies that were never visible"),
            (set("%s (%d of %d)" % (m["mesh"], len(m["bones"]), m["all"]) for m in bodies if m["group"]["person"] is None and len(m["bones"]) < JOINTS and m["shown"] and not self.held_mesh(m)), "bodies with fewer than %d joints of a known name" % JOINTS),
        ]:
            if names:
                out.append("%s: %s" % (why, some(names)))
        if self.people:
            out.append("skin through clothes: art_build's poke and the pictures show it")
        if not ARGS.get("contacts", True):
            return out + ["what hands, feet and held things touch or hold: contacts was false"]
        holds = set(i for p in self.people.values() for i in p["items"])
        if holds:
            out.append("fingers on what they hold (%s): see the close-ups" % some(holds))
        for own, there in self.actors.items():
            mine = [p for p in self.people.values() if p["own"] == own]
            inside = set(self.called(k) for k, p in self.people.items() if p["own"] == own) if len(mine) > 1 else set()
            inside |= set(n for p in mine for n in p["own_near"]) - holds
            if inside:
                out.append("touches between parts of the one actor %s: %s" % (there["label"], some(inside)))
        if self.hollow - holds:
            out.append("what goes into things without collision: %s" % some(self.hollow - holds))
        if self.boundless:
            out.append("held things without a size: %s" % some(self.boundless))
        for key, more in self.crowded.items():
            out.append("small things near hands past the first 60" if key == "loose" else "%d things near %s's hands past the nearest %d" % (more, self.called(key), WATCHED))
        if self.too_many:
            out.append("props past the first 20000 of the level")
        return out

    def held_mesh(self, mesh):
        return any(part == mesh["comp"] for p in self.people.values() for _, part, _, _, _ in p.get("held") or [])

    def closing(self):
        """The game quit before the film was over."""
        if self.state == "filming":
            self.state = "closing"
            self.notes.append("the game ended by itself after %.2f s; the film stops there and has no sound" % (float(ARGS["from"]) + len(self.camera) / FPS))
            try:
                self.write()
                self.finish(None)
            except Exception:
                self.finish(traceback.format_exc())
        elif self.state in ("waiting", "before"):
            self.finish("the game ended before the film began (%d frames in)" % (self.tick_no + 1))
        elif self.state == "ending":
            self.finish(None)

    def gather(self):
        """This run's pictures, when the engine put them among the project's screenshots after all."""
        mine, shared = os.path.join(OUT, "frames"), unreal.Paths.convert_relative_path_to_full(unreal.Paths.screen_shot_dir())
        if os.path.isdir(mine) and os.listdir(mine) or not os.path.isdir(shared):
            return
        os.makedirs(mine, exist_ok=True)
        for name in os.listdir(shared):
            path = os.path.join(shared, name)
            if name.startswith("MovieFrame") and os.path.getmtime(path) >= self.began:
                shutil.move(path, os.path.join(mine, name))

    def finish(self, error):
        if self.state == "done":
            return
        closing, self.state = self.state == "closing", "done"
        try:
            self.gather()
        except Exception:
            error = error or traceback.format_exc()
        leave({"error": error, "frames": len(self.camera), "notes": self.notes, "peak_gb": peak_gb()})
        if not closing:
            unreal.SystemLibrary.execute_console_command(self.world, "quit")


def peak_gb():
    """The most memory this game has held, what was swapped out included; None where it is not told."""
    try:
        kb = dict((k, float(v.split()[0])) for k, _, v in (line.partition(":") for line in open("/proc/self/status")) if k in ("VmHWM", "VmRSS", "VmSwap"))
        return round(max(kb["VmHWM"], kb.get("VmRSS", 0) + kb.get("VmSwap", 0)) / 1048576, 2)
    except Exception:
        return None


def leave(done):
    with open(os.path.join(OUT, "done.part"), "w", encoding="utf-8") as f:
        json.dump(done, f)
    os.replace(os.path.join(OUT, "done.part"), os.path.join(OUT, "done.json"))


if not ARGS.get("test"):
    try:
        RELAY_FILM = Film()
    except Exception:
        # A game nobody films would run on until its time is up, and others wait for its turn.
        leave({"error": traceback.format_exc(), "frames": 0, "notes": []})
        unreal.SystemLibrary.execute_console_command(None, "quit")
