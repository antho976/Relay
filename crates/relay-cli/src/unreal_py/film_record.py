# ue_film's recorder. It runs inside the game itself (the editor program with `-game`, no window),
# started by `py`, and needs no game code. At every filmed frame it writes down the camera and, for
# every person, where each joint is in the world and on the screen, how the face stands, and which
# bones pass through something. The pictures are the engine's own frame dump (`r.DumpingMovie`) and
# the sound is the mixer's recording, both switched on and off from here, so picture, sound and
# joints are of the same frames of the same run.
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
# Degrees a second, as in motion_check.py: below the first one joint counts as still, or below the
# second the whole body, on average, as frozen.
STILL, FROZEN = 1.5, 2.0
THIN = 0.3  # cm: a line inside the finger, so that a finger resting on a thing touches nothing


def rnd(values, n=2):
    return [round(float(v), n) for v in values]


# ---- what the numbers say, without the engine

def quat_angle(a, b):
    dot = abs(sum(x * y for x, y in zip(a, b)))
    return math.degrees(2.0 * math.acos(min(1.0, dot)))


def in_parent(parent, child):
    """A joint's turn as its parent sees it."""
    x, y, z, w = -parent[0], -parent[1], -parent[2], parent[3]
    a, b, c, d = child
    return (w * a + x * d + y * c - z * b, w * b - x * c + y * d + z * a, w * c + x * b - y * a + z * d, w * d - x * a - y * b - z * c)


def smooth(values, n=5):
    half = n // 2
    return [sum(values[max(0, i - half):i + half + 1]) / len(values[max(0, i - half):i + half + 1]) for i in range(len(values))]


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


def runs(frames):
    """Frames in a row, as `[first, last]`; a gap of two frames does not end one."""
    out = []
    for k in sorted(frames):
        if out and k - out[-1][1] <= 3:
            out[-1][1] = k
        else:
            out.append([k, k])
    return out


def judge(people, cuts, touches):
    """Who stands still for too long, what jumps, and what passes through what."""
    t = lambda k: round(k / FPS + float(ARGS["from"]), 2)
    stills, jumps, through = [], [], []
    cut_at = set(a for a, _ in cuts)
    for name, p in people.items():
        body = [i for i, b in enumerate(p["bones"]) if not FINGER.search(b) and not b.lower().startswith("ball")]
        index = dict((b, i) for i, b in enumerate(p["bones"]))
        local = {}
        for i in body:
            up = index.get(p["parent"].get(p["bones"][i]))
            local[i] = [turn[i] if up is None else in_parent(turn[up], turn[i]) for turn in p["turn"]]
        step = dict((i, [quat_angle(a, b) for a, b in zip(q, q[1:])]) for i, q in local.items())
        for i, s in step.items():
            for k in range(len(s)):
                beside = max([s[j] for j in (k - 1, k + 1) if 0 <= j < len(s)] or [0.0])
                if s[k] > 10.0 and s[k] > 4.0 * beside and k + 1 + p["from"] not in cut_at:
                    jumps.append({"person": name, "joint": p["bones"][i], "at_s": t(k + 1 + p["from"]), "degrees": round(s[k], 1)})
        for number, (a, b) in enumerate(cuts, 1):
            a, b = max(a - p["from"], 0), min(b - p["from"], len(p["turn"]) - 1)
            if b - a < FPS / 2:
                continue
            seen = sum(1 for at in p["screen"][a:b + 1] if any(s and 0 <= s[0] <= 1 and 0 <= s[1] <= 1 for s in (at[i] for i in body)))
            speed = [smooth([v * FPS for v in step[i][a:b]]) for i in body]
            if not speed:
                continue
            whole = [sum(v) / len(v) for v in zip(*speed)]
            best, best_at, hold = 0, 0, 0
            for k, v in enumerate(whole):
                hold = hold + 1 if v < FROZEN else 0
                if hold > best:
                    best, best_at = hold, k - hold + 1
            stills.append({"person": name, "shot": number, "on_screen": seen * 2 > b - a,
                           "still_pct": round(100.0 * sum(v < STILL for s in speed for v in s) / (len(speed) * len(whole))),
                           "longest_freeze_s": round(best / FPS, 2), "freeze_at_s": t(a + best_at + p["from"])})
    by = {}
    for frame, name, bone, thing, deep in touches:
        by.setdefault((name, bone, thing), {})[frame] = deep
    for (name, bone, thing), frames in by.items():
        for a, b in runs(frames):
            through.append({"person": name, "joint": bone, "thing": thing, "from_s": t(a), "to_s": t(b),
                            "deepest_cm": max(frames[k] for k in range(a, b + 1) if k in frames)})
    through.sort(key=lambda c: -c["deepest_cm"])
    jumps.sort(key=lambda j: -j["degrees"])
    return {"shots": [{"shot": n, "from_s": t(a), "to_s": t(b + 1), "frames": [a, b]} for n, (a, b) in enumerate(cuts, 1)],
            "motion": stills, "jumps": jumps[:40], "jumps_in_all": len(jumps), "through": through[:60], "through_in_all": len(through)}


# ---- in the game

class Film(object):
    def __init__(self):
        self.tick_no = -1  # frames since the game had a player
        self.world = None
        self.player = None
        self.people = {}
        self.camera = []
        self.touches = []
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
            name = actor.get_name()
            if name in self.people:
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
            label = "%s %s" % (name, actor.get_class().get_name())
            if PEOPLE and not any(p in label.lower() for p in PEOPLE):
                continue
            self.people[name] = {"actor": actor, "comp": comp, "faces": faces, "class": actor.get_class().get_name(), "bones": bones,
                                 "parent": dict((b, self.kept_parent(comp, b, set(bones))) for b in bones),
                                 "from": len(self.camera), "at": [], "turn": [], "screen": [], "face": {}}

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

    def pass_through(self, name, person, at):
        """Bones of the hands and feet that cross a surface: a thin line from each joint to the next,
        against the real triangles, both ways since a surface is only met from its front. The
        person and what they hold are left out; a thing without collision is not seen."""
        ignore = [person["actor"]]
        try:
            ignore += [a for a in person["actor"].get_attached_actors(True, True) or [] if a]
        except Exception:
            pass
        where = dict(zip(person["bones"], at))
        channels = unreal.TraceTypeQuery
        visible = channels.ECC_VISIBILITY if hasattr(channels, "ECC_VISIBILITY") else channels.TRACE_TYPE_QUERY1  # renamed in 5.9
        for bone in person["bones"]:
            up = person["parent"].get(bone)
            if up is None or not LIMB_END.search(bone):
                continue
            a, b = unreal.Vector(*where[up]), unreal.Vector(*where[bone])
            for start, end in ((a, b), (b, a)):
                hit = unreal.SystemLibrary.sphere_trace_single(self.world, start, end, THIN, visible, True,
                                                               ignore, unreal.DrawDebugTrace.NONE, True)
                if hit is None:
                    continue
                # blocking, inside from the start, …, location, impact point, …, actor, component
                fact = hit.to_dict()
                other, part, point = fact.get("hit_actor"), fact.get("hit_component"), fact.get("impact_point")
                thing = other.get_name() if other else "?"
                try:
                    thing = part.get_editor_property("static_mesh").get_name()
                except Exception:
                    pass
                deep = min(math.dist((point.x, point.y, point.z), where[up]), math.dist((point.x, point.y, point.z), where[bone])) if point else 0.0
                self.touches.append([len(self.camera) - 1, name, bone, thing, round(deep, 2)])
                break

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
                self.pass_through(name, person, at)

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
                people[name] = dict((k, p[k]) for k in ("class", "bones", "parent", "from", "at", "turn", "screen", "face"))
        cuts = shots(self.camera)
        self.report = judge(people, cuts, self.touches)
        with open(os.path.join(OUT, "joints.json"), "w", encoding="utf-8") as f:
            json.dump({"fps": FPS, "from": float(ARGS["from"]), "size": SIZE, "shots": cuts, "camera": self.camera, "people": people,
                       "through": self.touches}, f, separators=(",", ":"))
        self.report["people"] = dict((n, {"class": p["class"], "joints": len(p["bones"]), "face_shapes": len(p["face"])}) for n, p in people.items())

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
        leave(dict(getattr(self, "report", {}), error=error, frames=len(self.camera), notes=self.notes))
        if not closing:
            unreal.SystemLibrary.execute_console_command(self.world, "quit")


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
