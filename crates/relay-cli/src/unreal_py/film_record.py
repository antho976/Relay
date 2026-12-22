# ue_film's recorder. It runs inside the game itself (the editor program with `-game`, no window),
# started by `py`, and needs no game code. At every filmed frame it writes down the camera and, for
# every person, where each joint is in the world and on the screen, how the face stands, which bones
# and held things pass through something, and what is under hands and feet. What that means is said
# afterwards by `unreal_motion.rs`, when the game is gone. The pictures are the engine's own frame
# dump (`r.DumpingMovie`) and the sound is the mixer's recording, both switched on and off from
# here, so picture, sound and joints are of the same frames of the same run.
#
# ARGS (a dict) comes before this file. Writes <out>/joints.json, then <out>/done.json last of all.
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
FINGER = re.compile(r"thumb|index|middle|ring|pinky", re.I)
LIMB_END = re.compile(r"hand|thumb|index|middle|ring|pinky|foot|ball", re.I)
FOOT_END = re.compile(r"ball|toe", re.I)
THIN = 0.3  # cm: a line inside the finger, so that a finger resting on a thing touches nothing
TIP = 0.85  # the last joint of a finger is not its end: that is so much of its bone before it further on
NEAR = float(os.environ.get("RELAY_FILM_NEAR") or 11.0)  # cm round a hand: with nothing there, its fingers are not looked at one by one
SAME = 0.15  # cm: a hand that has moved less since it was looked at touches what it touched
UNDER = 15.0  # cm looked down from a hand or a foot
SLOW = 10.0  # cm a second: a hand slower than this may be resting on something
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


# ---- in the game

if not ARGS.get("test"):
    # Renamed in 5.9.
    VISIBLE = unreal.TraceTypeQuery.ECC_VISIBILITY if hasattr(unreal.TraceTypeQuery, "ECC_VISIBILITY") else unreal.TraceTypeQuery.TRACE_TYPE_QUERY1


class Film(object):
    def __init__(self):
        self.tick_no = -1  # frames since the game had a player
        self.world = None
        self.player = None
        self.people, self.called = {}, {}
        self.camera = []
        self.touches = []
        self.things, self.thing_no, self.loose, self.looked = [], {}, [], 0.0
        self.state = "waiting"
        self.recording = False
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

    def look_for_people(self):
        """One mesh for each actor: the one with the most joints (clothes, hair and the face follow
        it). Asked again every second, since people arrive."""
        for actor in unreal.GameplayStatics.get_all_actors_of_class(self.world, unreal.Actor):
            own = actor.get_name()
            if own in self.called:
                continue
            best, faces = None, []
            for comp in actor.get_components_by_class(unreal.SkeletalMeshComponent):
                try:
                    if not comp.is_visible():
                        continue
                    bones = [str(comp.get_bone_name(i)) for i in range(comp.get_num_bones())]
                except Exception:
                    continue
                try:
                    shapes = [str(n) for n in comp.get_skeletal_mesh_asset().get_all_morph_target_names()]
                except Exception:
                    shapes = []
                if shapes:
                    faces.append((comp, shapes))
                bones = [b for b in bones if KEEP.search(b) and not SKIP.search(b)]
                if len(bones) >= 12 and (best is None or len(bones) > len(best[1])):
                    best = (comp, bones)
            if best is None:
                continue
            comp, bones = best
            # What the level calls it, `Mara` and not `Person_2`; its own name where two share one.
            try:
                name = str(actor.get_actor_label() or own)
            except Exception:
                name = own
            name = own if name in self.people else name
            label = "%s %s %s" % (name, own, actor.get_class().get_name())
            if PEOPLE and not any(p in label.lower() for p in PEOPLE):
                continue
            # A face that joints drive, as a MetaHuman's, has its curves in the animation of one of its meshes.
            for c in actor.get_components_by_class(unreal.SkeletalMeshComponent):
                try:
                    curves = [str(n) for n in c.get_anim_instance().get_all_curve_names() if FACE.search(str(n))]
                    if curves and not any(set(curves) <= set(shapes) for _, shapes in faces):
                        faces.append((c, curves))
                except Exception:
                    pass
            person = {"actor": actor, "comp": comp, "faces": faces, "class": actor.get_class().get_name(), "bones": bones,
                      "parent": dict((b, self.kept_parent(comp, b, set(bones))) for b in bones),
                      "from": len(self.camera), "at": [], "turn": [], "screen": [], "face": {}, "gap": {}, "items": {}}
            person["chains"] = self.chains(person)
            person["sole"] = self.soles(comp, bones)
            self.people[name], self.called[own] = person, name
        for person in self.people.values():
            if not person.get("gone"):
                self.look_at_belongings(person)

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
                    hung += [c for c in actor.get_components_by_class(cls) if c != person["comp"]]
                except Exception:
                    pass
        person["held"] = []
        for part in hung:
            try:
                if not part.is_visible():
                    continue
                link, socket = part, str(part.get_attach_socket_name())
                for _ in range(8):  # up to the body: a scope on a gun in a hand
                    up = link.get_attach_parent()
                    if up is None or up == person["comp"]:
                        break
                    link, socket = up, str(up.get_attach_socket_name())
                bone = str(person["comp"].get_socket_bone_name(socket)) if socket not in ("", "None") else ""
                if not re.search("hand|thumb|index|middle|ring|pinky", bone, re.I):
                    continue
                mesh = part.get_skeletal_mesh_asset() if isinstance(part, unreal.SkeletalMeshComponent) else part.get_editor_property("static_mesh")
                box = mesh.get_bounds()
                mid, half = (box.origin.x, box.origin.y, box.origin.z), (box.box_extent.x, box.box_extent.y, box.box_extent.z)
                long = max(range(3), key=lambda i: half[i])
                end = [half[i] if i == long else 0.0 for i in range(3)]
                person["held"].append((mesh.get_name(), part, bone, [tuple(m + k * e for m, e in zip(mid, end)) for k in (-1, 1)], sorted(half)[1]))
            except Exception:
                continue

    def thing(self, fact):
        other, part = fact.get("hit_actor"), fact.get("hit_component")
        name = other.get_name() if other else "?"
        name = self.called.get(name, name)
        try:
            name = part.get_editor_property("static_mesh").get_name()
        except Exception:
            pass
        return name

    def trace(self, a, b, radius, person):
        """What a ball of this radius meets first from one place to another, on the real triangles.
        The person and what they hold are left out; a thing without collision is not seen."""
        hit = unreal.SystemLibrary.sphere_trace_single(self.world, unreal.Vector(*a), unreal.Vector(*b), radius, VISIBLE, True,
                                                       person["ignore"], unreal.DrawDebugTrace.NONE, True)
        return hit.to_dict() if hit is not None else None  # blocking, inside from the start, …, impact point, impact normal, …, actor, component

    def crosses(self, person, a, b):
        """`[thing, how far the end inside it lies under its surface, the way out]` where a line
        crosses a surface; both ways, since a surface is only met from its front. Through a
        whole thing, the way out is the way it came in: at the side of `a`."""
        for start, end in ((a, b), (b, a)):
            fact = self.trace(start, end, THIN, person)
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
                m = part.get_world_transform()
            except Exception:
                continue
            q, v, k = m.rotation, m.translation, m.scale3d
            a, b = [tuple(p + r for p, r in zip((v.x, v.y, v.z), turned((q.x, q.y, q.z, q.w), (e[0] * k.x, e[1] * k.y, e[2] * k.z)))) for e in ends]
            line = person["items"].setdefault(thing, {"bone": bone, "thick": round(thick * abs(k.x), 2), "ends": []})
            line["ends"].extend([None] * (len(person["at"]) - 1 - len(line["ends"])))
            line["ends"].append(rnd(a + b))
            # A little short of its ends, or a cup that stands on a table is in it.
            a, b = sorted([tuple(0.95 * p + 0.05 * r for p, r in pair) for pair in (zip(a, b), zip(b, a))], key=lambda e: math.dist(e, where.get(bone, e)))
            got = self.crosses(person, a, b)
            if got:
                self.touches.append([frame, name, "item:" + thing] + got)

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
                    if part.get_path_name() in seen or len(seen) > 60:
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
                self.notes.append("%s left after %.2f s" % (name, float(ARGS["from"]) + len(self.camera) / FPS))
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
        self.tick_no += 1
        n = self.tick_no
        if self.state == "waiting":
            self.state = "before"
            for command in ARGS.get("console") or []:
                self.console(command)
        # This runs after a frame was drawn, so what is switched on now is on from the next one.
        if n == max(FIRST, 1) - 1:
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
            self.record()
            if n >= LAST - 1:
                self.cut()
                self.state = "ending"

    def cut(self):
        self.console("r.DumpingMovie 0")
        if self.recording:
            unreal.AudioMixerLibrary.stop_recording_output(self.world, unreal.AudioRecordingExportType.WAV_FILE, ARGS["sound_name"], "")
        self.write()

    def write(self):
        people = {}
        for name, p in self.people.items():
            if p["at"]:
                people[name] = dict((k, p[k]) for k in ("class", "bones", "parent", "from", "at", "turn", "screen", "face", "gap", "sole", "items"))
        with open(os.path.join(OUT, "joints.json"), "w", encoding="utf-8") as f:
            json.dump({"fps": FPS, "from": float(ARGS["from"]), "size": SIZE, "shots": shots(self.camera), "camera": self.camera, "people": people,
                       "through": self.touches, "things": self.things, "loose": self.loose or [], "looked_s": round(self.looked, 2)}, f, separators=(",", ":"))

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
        if os.path.isdir(mine) or not os.path.isdir(shared):
            return
        os.mkdir(mine)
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
