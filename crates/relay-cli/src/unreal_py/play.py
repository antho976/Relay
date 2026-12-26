# ue_play and ue_profile: drive a play session. Actions: start, status, stop, shot, console,
# prepare_outside, cleanup_outside, outside_capture, drive, drive_report.

import base64, os, time

les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
TAG = "RelayPlayCapture"
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)


def in_play():
    return bool(les.is_in_play_in_editor())


def game_world():
    world = ues.get_game_world()
    if world is None:
        raise RuntimeError("no play session is running")
    return world


def player_pawn():
    """What the player is: a DefaultPawn says the level's game mode did not give its own."""
    pawn = unreal.GameplayStatics.get_player_pawn(ues.get_game_world(), 0) if ues.get_game_world() else None
    return pawn.get_class().get_name() if pawn else None


def perf_settings():
    return unreal.get_default_object(unreal.EditorPerformanceSettings)


def frame_count():
    try:
        return int(unreal.SystemLibrary.get_frame_count())
    except Exception:
        return None


def toolset(owner, tool, **args):
    """One of Epic's tools (UE 5.9): its result object, complete at once or some frames later."""
    registry = getattr(unreal, "ToolsetRegistry", None)
    if registry is None or not registry.is_toolset_registered(owner):
        raise RuntimeError("this needs the engine's %s (UE 5.9+, on by default there)" % owner.split(".")[-1])
    return registry.execute_tool(owner, tool, json.dumps(args))


def returned(result):
    if result.error:
        raise RuntimeError(str(result.error)[:600])
    return json.loads(result.value or "{}").get("returnValue") or {}


def shown(widget):
    """Whether a UMG widget is on the player's screen: it and everything that holds it."""
    while widget is not None:
        if not widget.is_visible():
            return False
        parent = widget.get_parent()
        if parent is None:
            holder = widget.get_outer().get_outer() if isinstance(widget.get_outer(), unreal.WidgetTree) else None
            if isinstance(widget, unreal.UserWidget) and widget.is_in_viewport():
                return True
            parent = holder if isinstance(holder, unreal.UserWidget) else None
        widget = parent
    return False


def screen(world):
    """The texts the player can read now, as one string."""
    blocks = [t for t in unreal.ObjectIterator(unreal.TextBlock) if t.get_world() == world and shown(t)]
    return " | ".join(str(t.get_text()) for t in blocks)


FINDER = "WidgetFinder.WidgetFinderSubsystem"


class Absent(RuntimeError):
    """What to click is not on the screen, which it may be a moment later."""


def click(what):
    """Click what shows this text or has this name (or a WidgetFinder query) in the game's window."""
    returned(toolset(FINDER, "StartService"))
    query = what if "(" in what else "or(text(%s),name(%s))" % (what, what)
    found = returned(toolset(FINDER, "Query", request={"query": "and(%s,visible(true),under(type(SPIEViewport)))" % query, "limit": 5}))
    if found.get("errorMessage"):
        raise RuntimeError(found["errorMessage"])
    if not found.get("results"):
        raise Absent("nothing on screen has the text or name %r; the texts are: %s" % (what, screen(game_world())[:400] or "none"))
    return toolset("WidgetExecutor.WidgetExecutorSubsystem", "Click", request={"ref": found["results"][0]["ref"]})


def brief(value):
    return float("%.5g" % value) if isinstance(value, float) and math.isfinite(value) else value


def game_actor(world, want):
    actors = list(unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Actor))
    return next((a for a in actors if want in (a.get_actor_label(), a.get_name())), None) or next((a for a in actors if want.lower() in a.get_class().get_name().lower()), None)


def shoot(args):
    """Ask for a picture, which lands in args["dir"] some frames later. HighResShot draws no
    widgets, so the player's view comes from the engine's viewport capture where there is one."""
    world = game_world()
    if args.get("width") is None:
        try:
            result = toolset("SceneCaptureToolset.SceneCaptureToolset", "CaptureGameViewport", world={"refPath": world.get_path_name()}, maxResolution=1280)
        except RuntimeError:
            result = None
        if result is not None:
            def save(_delta=0.0):
                if not result.is_complete:
                    return
                unreal.unregister_slate_post_tick_callback(handle[0])
                try:
                    image = returned(result).get("image") or {}
                    os.makedirs(args["dir"], exist_ok=True)
                    file = "%s/Play%d.png" % (args["dir"], int(time.time() * 1000))
                    with open(file + ".part", "wb") as f:
                        f.write(base64.b64decode(image["data"]))
                    os.replace(file + ".part", file)
                except Exception as e:
                    unreal.log_error("ue_play: no picture: %s" % e)
            handle = [unreal.register_slate_post_tick_callback(save)]
            return "the player's view, with UI"
    # Its picture is put together over many frames: of the four it waits by itself every slanting edge comes out as dots.
    if unreal.SystemLibrary.get_console_variable_int_value("r.HighResScreenshotDelay") < 32:
        unreal.SystemLibrary.execute_console_command(world, "r.HighResScreenshotDelay 32")
    unreal.SystemLibrary.execute_console_command(world, "HighResShot %dx%d" % (int(args.get("width") or 1280), int(args.get("height") or 720)))
    return "the scene, without UI"


def expression(text, where):
    try:
        return compile(str(text).strip(), where, "eval")
    except SyntaxError as e:
        raise RuntimeError("%s is not one Python expression: %s in %r (for more than that use probe)" % (where, e.msg, text)) from None


def check_input(items):
    """Refuse a key the engine does not have before anything is played: a press of it did nothing."""
    for item in items or []:
        keys = item.get("key") or []
        for name in [keys] if isinstance(keys, str) else keys:
            key = unreal.Key()
            key.set_editor_property("key_name", str(name))
            if not unreal.InputLibrary.key_is_valid(key):
                raise RuntimeError("input: there is no key %r. Keys are named as in EKeys: W, One, SpaceBar, LeftShift, Enter, Escape, Up, LeftMouseButton, MouseX, Gamepad_FaceButton_Bottom, Gamepad_LeftX" % name)
        if item.get("action"):
            load(item["action"], "Input Action")
        if not keys and not item.get("action") and not item.get("click"):
            raise RuntimeError("input: an entry needs key, action or click: %s" % json.dumps(item))


def named(item):
    return item.get("key") or item.get("action") or "click " + str(item.get("click"))


class Drive:
    """A playtest inside the game: presses keys at their times, samples named values every few
    frames, and judges the expectations. It runs on the editor's tick, so nothing waits for a
    round trip and a press lands on the frame it was asked for."""

    def __init__(self, args):
        self.world = game_world()
        self.inputs = sorted((dict(i) for i in args.get("input") or []), key=lambda i: float(i.get("at", 0)))
        self.track = dict(args.get("track") or {})
        if not self.track:
            self.track = {"x": "pawn.get_actor_location().x", "y": "pawn.get_actor_location().y", "z": "pawn.get_actor_location().z", "speed": "pawn.get_velocity().length()"}
        self.code = {k: expression(v, "track." + k) for k, v in self.track.items()}
        self.expect = [dict(e) for e in args.get("expect") or []]
        for e in self.expect:
            e["code"] = expression(e["that"], "expect")
        self.every = float(args["every"])
        self.before, self.at, self.travels, self.stalls = 0.0, 0.0, [], []
        self.next, self.rows, self.pending, self.sent, self.errors, self.last, self.found = 0.0, [], [], [], {}, {}, {}
        self.handle = unreal.register_slate_post_tick_callback(self.tick)

    def now(self):
        """Seconds of play. A level the game opens is a new world, whose own clock starts again."""
        world = ues.get_game_world()
        if world is not None and world != self.world:
            self.before, self.world, self.found = self.at, world, {}
            self.travels.append([round(self.at, 2), world.get_name()])
        self.at = self.before + float(unreal.GameplayStatics.get_real_time_seconds(self.world))
        return self.at

    def press(self, item):
        if item.get("click"):
            return click(item["click"])
        value = item.get("value", 1.0)
        value = [float(v) for v in value] if isinstance(value, (list, tuple)) else [float(value)]
        value = dict(zip("xyz", value + [0.0, 0.0]))
        keys = item.get("key") or []
        entries = [{"key": {"keyName": k}, "value": value} for k in ([keys] if isinstance(keys, str) else keys)]
        if item.get("action"):
            entries.append({"action": {"refPath": load(item["action"], "Input Action").get_path_name()}, "value": value})
        return toolset("InputToolset.InputToolset", "ApplyInput", request={"entries": entries, "durationSeconds": float(item.get("hold", 0.0))})

    def actor(self, name):
        """An actor of the running game by its label, its name or part of its class; kept once found."""
        hit = self.found.get(name)
        if hit is None or not unreal.SystemLibrary.is_valid(hit):
            hit = game_actor(self.world, name)
            if hit is None:
                raise RuntimeError("no actor %r in the running game" % name)
            self.found[name] = hit
        return hit

    def values(self):
        scope = {"unreal": unreal, "world": self.world, "math": math, "screen": lambda: screen(self.world), "actor": self.actor, "pc": unreal.GameplayStatics.get_player_controller(self.world, 0), "pawn": unreal.GameplayStatics.get_player_pawn(self.world, 0)}
        for name, code in self.code.items():
            try:
                got = eval(code, scope)
                scope[name] = got if isinstance(got, (int, float, bool, str, type(None))) else str(got)
            except Exception as e:
                scope[name] = None
                self.errors.setdefault(name, str(e)[:300])
        return scope

    def judge(self, t, scope):
        for e in self.expect:
            if "ok" in e and e.get("when") != "always":
                continue
            at, by = e.get("at"), e.get("by")
            if at is not None and t < float(at):
                continue
            try:
                held = bool(eval(e["code"], scope))
            except Exception as error:
                held, e["error"] = False, str(error)[:300]
            seen = {k: brief(scope[k]) for k in self.code}
            if e.get("when") == "always":
                if not held and "ok" not in e:
                    e.update(ok=False, t=round(t, 2), values=seen)
            elif held or at is not None or (by is not None and t > float(by)):
                e.update(ok=held, t=round(t, 2), values=seen)

    def tick(self, _delta=0.0):
        try:
            if not les.is_in_play_in_editor():
                return self.stop()
            before, t = self.at, self.now()
            if before > 0.0 and t - before > 1.0:
                self.stalls.append("%.1f s at %.2f" % (t - before, before))
            while self.inputs and float(self.inputs[0].get("at", 0)) <= t:
                item = self.inputs.pop(0)
                try:
                    self.pending.append((item, round(t, 2), self.press(item)))
                except Absent as e:
                    # A person waits for the button too. Its time stays the one asked for.
                    if t - float(item.setdefault("asked", item.get("at", 0))) < 1.0:
                        self.inputs.append(dict(item, at=t + 0.1))
                        self.inputs.sort(key=lambda i: float(i.get("at", 0)))
                    else:
                        self.sent.append({"t": round(t, 2), "pressed": named(item), "error": str(e)[:600]})
                except Exception as e:
                    self.sent.append({"t": round(t, 2), "pressed": named(item), "error": str(e)[:600]})
            for entry in [p for p in self.pending if p[2].is_complete]:
                self.pending.remove(entry)
                self.sent.append(self.told(*entry))
            scope = self.values()
            self.judge(t, scope)
            self.last = {k: brief(scope[k]) for k in self.code}
            if t >= self.next:
                self.next = t + self.every
                self.rows.append([round(t, 2)] + list(self.last.values()))
        except Exception as e:
            self.errors["drive"] = str(e)[:600]
            self.stop()

    def told(self, item, t, result):
        """One press as the game saw it: what it was mapped to, and whether anything handled it."""
        out = {"t": t, "pressed": named(item)}
        if result.error:
            return dict(out, error=str(result.error)[:600])
        got = returned(result)
        if item.get("click"):
            if got.get("result") == "Handled":
                return dict(out, handled_by=(got.get("handler") or {}).get("description"))
            return dict(out, error="%s: %s" % (got.get("result"), got.get("errorMessage") or "no widget took the click"))
        entries = got.get("entries") or []
        out["held_ticks"] = max([e.get("heldTicks", 0) for e in entries] or [0])
        mapped = sorted({m for e in entries for m in e.get("mappedTo", [])})
        if mapped:
            out["mapped_to"] = mapped
        if not any(e.get("handledTicks") for e in entries):
            out["unhandled"] = "nothing in the game reacted" + ("" if any(e.get("bHasHandler") for e in entries) else ": no handler is bound to it")
        return out

    def stop(self):
        if self.handle is not None:
            unreal.unregister_slate_post_tick_callback(self.handle)
            self.handle = None

    def report(self):
        self.stop()
        for e in self.expect:
            e.pop("code", None)
            if "ok" not in e:
                e.update(ok=e.get("when") == "always")
                if not e["ok"]:
                    e["values"] = self.last
        for item in self.inputs:
            self.sent.append({"pressed": named(item), "error": "the session ended before its time (%ss)" % item.get("at", 0)})
        for item, t, _ in self.pending:
            self.sent.append({"t": t, "pressed": named(item), "note": "still held when the session ended"})
        step = max(1, len(self.rows) // 60 + 1)
        out = {"samples": {"columns": ["t"] + list(self.code), "rows": self.rows[::step]}}
        if self.travels:
            out["levels_opened"] = self.travels
        if self.stalls:
            out["stood_still"] = "%s: one frame took that long (a first play compiles shaders, or something loaded). Keys and checks due then came late: play again before you trust them" % ", ".join(self.stalls)
        if not self.rows or self.at < 0.2:
            out["error"] = "the game did not run: its clock stood at %.2f s. What was expected of it was not tested" % self.at
        if self.sent:
            out["input"] = self.sent
        if self.expect:
            out["expect"] = self.expect
            out["passed"] = all(e["ok"] for e in self.expect) and not any("error" in s for s in self.sent)
        if self.errors:
            out["track_errors"] = self.errors
        return out


action = ARGS["action"]
if action == "drive":
    relay_state().drive = Drive(ARGS)
    emit({"driving": True})
elif action == "drive_report":
    emit(relay_state().drive.report())
elif action == "start":
    if in_play():
        raise RuntimeError("a play session is already running; stop it first (ue_play with stop_existing=true)")
    # An unfocused editor throttles itself to a few frames per second, which silently ruins
    # timed play sessions and profiles. Turn that off for the session; `stop` restores it.
    if ARGS.get("mark"):
        unreal.log(ARGS["mark"])  # the session's log starts here
    check_input(ARGS.get("input"))
    for name, text in (ARGS.get("track") or {}).items():
        expression(text, "track." + name)
    for wanted in ARGS.get("expect") or []:
        expression(wanted["that"], "expect")
    if any(i.get("click") for i in ARGS.get("input") or []):
        try:
            returned(toolset(FINDER, "StartService"))  # it takes a moment to know the widgets
        except RuntimeError:
            pass
    finish_compiling()
    throttled = None
    try:
        settings = perf_settings()
        throttled = bool(settings.get_editor_property("throttle_cpu_when_not_foreground"))
        settings.set_editor_property("throttle_cpu_when_not_foreground", False)
        # Keep it off in the user's editor settings when this engine exposes save_config, so
        # it stays off after a restart; then there is nothing to restore at the end.
        if ARGS.get("persist", True) and hasattr(settings, "save_config"):
            settings.save_config()
            throttled = False
    except Exception:
        pass
    # While it thinks a person is dragging in its windows (a game that takes the mouse is enough), the
    # editor does not tick the game: with nobody there, for the whole session.
    relay_state().throttling = unreal.SystemLibrary.get_console_variable_int_value("Slate.bAllowThrottling")
    unreal.SystemLibrary.execute_console_command(editor_world(), "Slate.bAllowThrottling 0")
    mode = ARGS.get("mode", "pie")
    place = ARGS.get("from")
    if ARGS.get("window") or place:
        # The engine's own request takes a place to start from, and a window of the game's own:
        # in the level viewport another editor window may lie over the widget to click.
        options = {"playMode": "PlayMode_InEditorFloating" if ARGS.get("window") else "PlayMode_InViewPort", "bSimulate": mode == "simulate"}
        if place:
            options["startTransform"] = {"translation": dict(zip("xyz", [float(c) for c in place])), "rotation": {"pitch": 0, "yaw": float(place[3]) if len(place) > 3 else 0, "roll": 0}, "scale3D": {"x": 1, "y": 1, "z": 1}}
        relay_state().starting = toolset("EditorToolset.EditorAppToolset", "StartPIE", options=options)
        if relay_state().starting.error:
            raise RuntimeError(str(relay_state().starting.error))
        used = mode
    elif mode == "simulate":
        les.editor_play_simulate()
        used = "simulate"
    else:
        begin = getattr(les, "editor_request_begin_play", None)
        if begin is None:
            les.editor_play_simulate()
            used = "simulate (this engine version exposes no play-in-editor request to Python)"
        else:
            begin()
            used = "pie"
    emit({"requested": used, "was_throttled": throttled})
elif action == "status":
    emit({"in_play": in_play(), "frame": frame_count(), "seconds": unreal.SystemLibrary.get_game_time_in_seconds(ues.get_game_world()) if in_play() else None,
          "pawn": player_pawn() if in_play() else None})
elif action == "stop":
    if in_play():
        les.editor_request_end_play()
    if ARGS.get("restore_throttle") is not None:
        try:
            perf_settings().set_editor_property("throttle_cpu_when_not_foreground", bool(ARGS["restore_throttle"]))
        except Exception:
            pass
    if getattr(relay_state(), "throttling", None):
        unreal.SystemLibrary.execute_console_command(ues.get_game_world() or editor_world(), "Slate.bAllowThrottling 1")
        relay_state().throttling = None
    emit({"stopped": True})
elif action == "shot":
    emit({"requested": shoot(ARGS)})
elif action == "console":
    world = game_world() if in_play() else editor_world()
    for command in ARGS.get("commands", []):
        unreal.SystemLibrary.execute_console_command(world, command)
    emit({"ran": ARGS.get("commands", [])})
elif action == "prepare_outside":
    # Python cannot spawn into a running game, but the game world is a copy of the level: a
    # capture placed in the level before play exists in the game, found by its tag. It cannot be
    # transient (transient actors are not copied into play), so it does mark the level modified;
    # a level that had no unsaved changes before is noted, and ue_editor_quit names it if its
    # save then rewrites it.
    level = editor_map_package()
    if level and level not in dirty_map_packages():
        relay_state().maps_clean_before_relay.add(level)
    for old in actor_subsystem().get_all_level_actors():
        if TAG in [str(t) for t in old.get_editor_property("tags")]:
            actor_subsystem().destroy_actor(old)
    loc, rot = ues.get_level_viewport_camera_info()
    cam = actor_subsystem().spawn_actor_from_class(unreal.SceneCapture2D, loc, rot)
    cam.set_actor_label("RelayPlayCapture")
    cam.set_folder_path("RelayPreview")
    cam.set_editor_property("tags", [unreal.Name(TAG)])
    comp = cam.get_editor_property("capture_component2d")
    comp.set_editor_property("capture_every_frame", False)
    comp.set_editor_property("capture_on_movement", False)
    emit({"prepared": cam.get_path_name()})
elif action == "cleanup_outside":
    gone = [a for a in actor_subsystem().get_all_level_actors() if TAG in [str(t) for t in a.get_editor_property("tags")]]
    for a in gone:
        actor_subsystem().destroy_actor(a)
    emit({"removed": len(gone)})
elif action == "outside_capture":
    world = game_world()
    caps = unreal.GameplayStatics.get_all_actors_with_tag(world, unreal.Name(TAG))
    if not caps:
        raise RuntimeError("no play capture in the game world; ue_play places it before play starts")
    cam = caps[0]
    comp = cam.get_editor_property("capture_component2d")
    width, height = int(ARGS.get("width", 960)), int(ARGS.get("height", 540))
    fov = float(ARGS.get("fov", 60.0))
    rt = picture_target(world, comp, width, height, fov)
    # The target: the player's pawn, or an actor named by label, name or class fragment.
    want = ARGS.get("target") or "player"
    if want == "player":
        target = unreal.GameplayStatics.get_player_pawn(world, 0)
    else:
        target = game_actor(world, want)
    if target is None:
        raise RuntimeError("no target %r in the game world" % want)
    # Where to look from, in the target's own frame: [forward, right, up] cm from its origin.
    base = vec(target.get_actor_location())
    fwd = vec(target.get_actor_forward_vector())
    fwd = normalize((fwd[0], fwd[1], 0.0)) if abs(fwd[2]) < 0.99 else (1.0, 0.0, 0.0)
    right = normalize(cross((0.0, 0.0, 1.0), fwd))
    up = (0.0, 0.0, 1.0)

    def along(o):
        return add(add(mul(fwd, o[0]), mul(right, o[1])), mul(up, o[2]))

    # Offsets and views are measured from the point looked at, in the target's [forward, right, up]
    # frame. The player's is ahead of the chest, where first-person hands and guns sit; anything
    # else is looked at in its middle, from where all of it fits.
    distance = 150.0
    if ARGS.get("look_at") or want == "player":
        look = add(base, along([float(c) for c in (ARGS.get("look_at") or [30.0, 0.0, 50.0])]))
    else:
        look, half = shown_box(target)
        wide, side = math.tan(math.radians(fov) / 2), math.hypot(half[0], half[1])
        distance = max(30.0, side + max(side / wide, half[2] * width / (wide * height)))
    d = float(ARGS.get("distance") or distance)
    presets = {"front": [d, 0.0, 15.0], "back": [-d, 0.0, 30.0], "right": [0.0, d, 10.0], "left": [0.0, -d, 10.0],
               "three_quarter": [d * 0.7, d * 0.7, 25.0], "three_quarter_left": [d * 0.7, -d * 0.7, 25.0], "top": [1.0, 0.0, d * 1.5]}
    shots = []
    if ARGS.get("offset"):
        shots.append(("offset", [float(c) for c in ARGS["offset"]]))
    for name in ARGS.get("views") or ([] if ARGS.get("offset") else ["right", "front"]):
        if name not in presets:
            raise RuntimeError("unknown view %r; use %s" % (name, ", ".join(sorted(presets))))
        shots.append((name, presets[name]))
    # First-person arms and guns are usually "only owner see": hidden from any other view.
    # Show them for the capture, then put the flags back.
    flipped = []
    for c in target.get_components_by_class(unreal.PrimitiveComponent):
        try:
            if c.get_editor_property("only_owner_see"):
                c.set_only_owner_see(False)
                flipped.append((c, "only_owner_see"))
            if ARGS.get("show_owner_hidden", True) and c.get_editor_property("owner_no_see"):
                c.set_owner_no_see(False)
                flipped.append((c, "owner_no_see"))
        except Exception:
            pass
    files = []
    try:
        for name, o in shots:
            eye = add(look, along(o))
            d = sub(look, eye)
            rot = unreal.Rotator(roll=0.0, pitch=math.degrees(math.atan2(d[2], math.sqrt(d[0] * d[0] + d[1] * d[1]))), yaw=math.degrees(math.atan2(d[1], d[0])))
            cam.set_actor_location_and_rotation(unreal.Vector(*eye), rot, False, True)
            settled_capture(comp)
            file_name = "%s_%s.png" % (ARGS.get("prefix", "outside"), name)
            unreal.RenderingLibrary.export_render_target(world, rt, ARGS["out_dir"], file_name)
            files.append({"view": "outside " + name, "file": ARGS["out_dir"] + "/" + file_name, "eye": rnd(eye)})
    finally:
        for c, flag in flipped:
            try:
                (c.set_only_owner_see if flag == "only_owner_see" else c.set_owner_no_see)(True)
            except Exception:
                pass
    emit({"files": files, "target": target.get_name(), "shown_for_capture": len(flipped)})
else:
    raise RuntimeError("unknown action %r" % action)
