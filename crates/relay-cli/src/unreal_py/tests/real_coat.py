# An export of a figure's in a real editor, and pictures of it: a coat as strips and, where the export has strands, by the strand.
# The test `what_a_real_editor_shows_of_a_coat` of unreal_art_tests.rs starts an editor without a window on it and sets
#   RELAY_ART_STEPS   a folder with the import's plan.json; pictures and result.json go there
#   RELAY_ART_PY      unreal_py
#   RELAY_ART_CAMS    [{"name", "from": [x, y, z], "to": [x, y, z], "lens", "sun"}], metres, Z up, as relay-art's own cameras; sun: how far round it stands, 60 degrees if not said
import contextlib, io, json, os, traceback
import unreal

STEPS, SRC = os.environ["RELAY_ART_STEPS"], os.environ["RELAY_ART_PY"]
told = {"engine": unreal.SystemLibrary.get_engine_version(), "pictures": []}


def write():
    with open(os.path.join(STEPS, "result.json"), "w") as out:
        json.dump(told, out, indent=1)


def imported():
    with open(os.path.join(SRC, "..", "unreal_art.rs")) as rust:
        line = next(l for l in rust if l.startswith("const PY_IMPORT_ART"))
    own = [(piece.split("/")[-1],) for piece in line.split('"') if piece.endswith(".py")]
    with open(os.path.join(STEPS, "plan.json")) as plan:
        plan = plan.read()
    code = "ARGS_JSON = %r\n%s" % (plan, "\n".join(open(os.path.join(SRC, *at)).read() for at in [("common.py",), ("..", "rig_frame.py")] + own))
    out = io.StringIO()
    with contextlib.redirect_stdout(out):
        exec(compile(code, "import_art.py", "exec"), {"__name__": "__main__"})
    return json.loads([l for l in out.getvalue().splitlines() if l.startswith("RELAY_JSON:")][-1][len("RELAY_JSON:"):])


class Shots:
    """Each thing by itself before each camera, some frames for its shaders and pictures to come, then what is seen."""
    WAITS = 90

    def __init__(self):
        # Python goes on between the frames, and the editor stays open for as long.
        unreal.EditorPythonScripting.set_keep_python_script_alive(True)
        levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
        levels.new_level(next(at for at in ("/Game/Maps/Look%d" % k for k in range(1000)) if not unreal.EditorAssetLibrary.does_asset_exist(at)))
        self.actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
        self.world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
        # A camera that is no player's asks for no finer pictures: all of them are there from the start.
        unreal.SystemLibrary.execute_console_command(self.world, "r.TextureStreaming 0")
        sun = self.actors.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 300), unreal.Rotator(roll=0, pitch=-48, yaw=60))
        sun.light_component.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
        sun.light_component.set_intensity(1.1)
        self.sun = sun
        sky = self.actors.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0, 0, 300))
        part = sky.light_component
        part.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
        part.set_editor_property("source_type", unreal.SkyLightSourceType.SLS_SPECIFIED_CUBEMAP)
        part.set_editor_property("cubemap", unreal.load_asset("/Engine/EngineResources/GrayLightTextureCube"))
        part.set_editor_property("intensity", 0.5)
        for at, size in (((0, 400, 0), (40, 0.1, 40)), ((-400, 0, 0), (0.1, 40, 40)), ((0, 0, -300), (40, 40, 0.1)), ((0, -900, 0), (40, 0.1, 40)), ((900, 0, 0), (0.1, 40, 40))):
            wall = self.actors.spawn_actor_from_object(unreal.load_asset("/Engine/BasicShapes/Cube"), unreal.Vector(*at))
            wall.set_actor_scale3d(unreal.Vector(*size))
            wall.static_mesh_component.set_cast_shadow(False)
            wall.static_mesh_component.set_material(0, unreal.load_asset("/Engine/BasicShapes/BasicShapeMaterial"))
        registry = unreal.AssetRegistryHelpers.get_asset_registry()
        found = [(str(a.package_name), str(a.asset_class_path.asset_name)) for a in registry.get_assets_by_path("/Game/Coat", recursive=True)]
        told["assets"] = sorted(path for path, _ in found)
        self.things = sorted(path for path, of in found if of in ("SkeletalMesh", "StaticMesh", "Blueprint") and not path.endswith("_Guides"))
        with open(os.environ["RELAY_ART_CAMS"]) as cams:
            self.cams = json.load(cams)
        self.todo = [(thing, cam) for thing in self.things for cam in self.cams]
        self.actor, self.thing, self.frames = None, None, 0
        eye = self.actors.spawn_actor_from_class(unreal.SceneCapture2D, unreal.Vector(0, 0, 0))
        self.eye, self.comp = eye, eye.capture_component2d
        self.rt = unreal.RenderingLibrary.create_render_target2d(self.world, 1080, 1080, unreal.TextureRenderTargetFormat.RTF_RGBA8_SRGB)
        self.comp.set_editor_property("texture_target", self.rt)
        self.comp.set_editor_property("capture_source", unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR)
        self.comp.set_editor_property("always_persist_rendering_state", True)
        self.comp.set_editor_property("capture_every_frame", False)
        self.comp.set_editor_property("capture_on_movement", False)
        # What a game shows is smoothed over the frames before it (TSR), and hair finer than a pixel is made for that: a capture has it only when told.
        smooth = unreal.EngineShowFlagsSetting()
        smooth.set_editor_property("show_flag_name", "TemporalAA")
        smooth.set_editor_property("enabled", True)
        self.comp.set_editor_property("show_flag_settings", [smooth])
        look = self.comp.get_editor_property("post_process_settings")
        for name, value in (("override_auto_exposure_method", True), ("auto_exposure_method", unreal.AutoExposureMethod.AEM_MANUAL), ("override_auto_exposure_apply_physical_camera_exposure", True), ("auto_exposure_apply_physical_camera_exposure", False), ("override_auto_exposure_bias", True), ("auto_exposure_bias", 0.0)):
            look.set_editor_property(name, value)
        self.comp.set_editor_property("post_process_settings", look)
        self.handle = unreal.register_slate_post_tick_callback(self.tick)

    def place(self, v):
        return unreal.Vector(v[0] * 100, -v[1] * 100, v[2] * 100)

    def tick(self, _):
        try:
            self.step()
        except Exception:
            told["failed"] = traceback.format_exc()
            self.over()

    def step(self):
        if not self.todo:
            return self.over()
        thing, cam = self.todo[0]
        if self.thing != thing:
            if self.actor:
                self.actors.destroy_actor(self.actor)
            self.actor, self.thing, self.frames = self.actors.spawn_actor_from_object(unreal.load_asset(thing), unreal.Vector(0, 0, 0)), thing, -3 * self.WAITS
            origin, extent = self.actor.get_actor_bounds(False)
            told.setdefault("bounds", {})[thing] = [[origin.x, origin.y, origin.z], [extent.x, extent.y, extent.z]]
        if self.frames in (0, -3 * self.WAITS):
            a, b = self.place(cam["from"]), self.place(cam["to"])
            self.eye.set_actor_location_and_rotation(a, unreal.MathLibrary.find_look_at_rotation(a, b), False, True)
            # A lens is of a film 36 mm wide.
            self.sun.set_actor_rotation(unreal.Rotator(roll=0, pitch=-48, yaw=cam.get("sun", 60)), False)
            self.comp.set_editor_property("fov_angle", 2 * unreal.MathLibrary.deg_atan(18.0 / cam.get("lens", 50)))
        self.comp.capture_scene()
        self.frames += 1
        if self.frames < self.WAITS:
            return
        name = "%s.%s.png" % (thing.split("/")[-1], cam["name"])
        unreal.RenderingLibrary.export_render_target(self.world, self.rt, STEPS, name)
        told["pictures"].append(name)
        write()
        self.todo.pop(0)
        self.frames = 0

    def over(self):
        unreal.unregister_slate_post_tick_callback(self.handle)
        unreal.EditorPythonScripting.set_keep_python_script_alive(False)
        end()


def end():
    told["done"] = True
    write()
    unreal.SystemLibrary.quit_editor()


try:
    # In a project that has it already it is only looked at again.
    told["import"] = {"ok": True, "there": True} if unreal.EditorAssetLibrary.does_directory_exist("/Game/Coat") else imported()
    write()
    shots = Shots()
except Exception:
    told["failed"] = traceback.format_exc()
    end()
